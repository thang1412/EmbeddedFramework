/**
 * @file    stm32f446xx_usart_driver.c
 * @brief   STM32F446RE USART driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_usart_driver.h"

#include <stdbool.h>

static void usart_txe_interrupt_handle(USART_Handle_t *usart_handle);
static void usart_tc_interrupt_handle(USART_Handle_t *usart_handle);
static bool usart_rxne_interrupt_handle(USART_Handle_t *usart_handle);
static uint32_t usart_frame_bytes(const USART_Handle_t *usart_handle);
static bool usart_instance_valid(const USART_RegDef_t *usart_regs);
static void usart_notify(USART_Handle_t *usart_handle, uint8_t event);
static void usart_write_frame(USART_Handle_t *usart_handle, const uint8_t *buffer);
static void usart_read_frame(USART_Handle_t *usart_handle, uint8_t *buffer);

/* One entry per instance: USART1 and USART6 hang on APB2, the rest on APB1 */

static const PeripheralClock_t sUsartClockTable[] =
{
	{ USART1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_USART1EN, RCC_APB2RSTR_USART1RST },
	{ USART2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_USART2EN, RCC_APB1RSTR_USART2RST },
	{ USART3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_USART3EN, RCC_APB1RSTR_USART3RST },
	{ UART4, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_UART4EN, RCC_APB1RSTR_UART4RST },
	{ UART5, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_UART5EN, RCC_APB1RSTR_UART5RST },
	{ USART6, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_USART6EN, RCC_APB2RSTR_USART6RST },
};

Status_t USART_PeripheralClockControl(USART_RegDef_t *usart_regs, uint8_t enable)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_CLOCK_CONTROL(sUsartClockTable, usart_regs, enable);
}

Status_t USART_Init(USART_Handle_t *usart_handle)
{
	Status_t ret;

	// input validation: nothing is configured on an invalid request. Every config field is
	// range-checked against its macro group, so an out-of-range value cannot silently become
	// a different configuration through the masks and if-chains below; a baud rate of 0 is
	// refused by USART_SetBaudRate and would leave BRR unprogrammed
	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
			(usart_handle->config.baud == 0U) ||
			(usart_handle->config.mode > USART_MODE_TXRX) ||
			(usart_handle->config.stop_bits > USART_STOPBITS_1_5) ||
			(usart_handle->config.word_length > USART_WORDLEN_9BITS) ||
			(usart_handle->config.parity_control > USART_PARITY_EN_ODD) ||
			(usart_handle->config.hw_flow_control > USART_HW_FLOW_CTRL_CTS_RTS))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. The clock has to run before any register of the peripheral is written
	ret = USART_PeripheralClockControl(usart_handle->usart_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. Disable the peripheral first: UE gates the write access to CR1 (word length, parity),
	// CR2, CR3 and BRR, and a frame still in progress would otherwise be truncated halfway
	// through the reconfiguration
	ret = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_UE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. Drop what a previous session left in the handle: a still-busy tx_busy_state or rx_busy_state
	// would make every later USART_SendDataIT / USART_ReceiveDataIT return busy and never run, the
	// stale buffer pointers would be advanced into by an interrupt that never comes, and a TXEIE,
	// TCIE or RXNEIE a previous session left armed would feed an ISR with no transfer to serve
	// the handle was validated above, so neither close can refuse it
	(void)USART_CloseTransmission(usart_handle);
	(void)USART_CloseReception(usart_handle);

	//4. Clear a leftover RXNE: a byte a previous session received but never read stays in DR and
	// keeps RXNE set. The read of SR followed by the read of DR is the sequence the RM gives, and
	// it also clears PE, FE, NE, ORE and IDLE, so the first ReceiveDataIT does not service a stale
	// byte and hand it to the application as the first received one
	(void)usart_handle->usart_regs->SR;
	(void)usart_handle->usart_regs->DR;

	//5. CR1 in one store: mode, word length and parity. Every interrupt enable and UE stay
	// clear, so a TXEIE, TCIE, RXNEIE, IDLEIE or PEIE of a previous session cannot survive into
	// this configuration, and UE is cleared first so CR2, CR3 and BRR are writable
	uint32_t cr1 = 0U;

	if ((usart_handle->config.mode == USART_MODE_ONLY_RX) ||
		(usart_handle->config.mode == USART_MODE_TXRX))
	{
		cr1 |= (1U << USART_CR1_RE);
	}

	if ((usart_handle->config.mode == USART_MODE_ONLY_TX) ||
		(usart_handle->config.mode == USART_MODE_TXRX))
	{
		cr1 |= (1U << USART_CR1_TE);
	}

	// M is 0 for 8 bits and 1 for 9 bits per frame; EVEN needs only PCE, ODD needs PCE and PS
	cr1 |= ((uint32_t)usart_handle->config.word_length & 0x01) << USART_CR1_M;

	if (usart_handle->config.parity_control != USART_PARITY_DISABLE)
	{
		cr1 |= (1U << USART_CR1_PCE);
	}

	if (usart_handle->config.parity_control == USART_PARITY_EN_ODD)
	{
		cr1 |= (1U << USART_CR1_PS);
	}

	usart_handle->usart_regs->CR1 = cr1;

	//6. CR2 and CR3 start from zero: a leftover LBDIE, LINEN, SCEN, IREN or EIE of a previous
	// session would arm an interrupt this configuration does not use
	usart_handle->usart_regs->CR2 = 0;
	usart_handle->usart_regs->CR3 = 0;

	//7. CR2: stop bits. STOP[13:12] is written as a whole field
	ret = ModifyField(&usart_handle->usart_regs->CR2, USART_CR2_STOP, 2U,
		usart_handle->config.stop_bits & 0x03);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//8. CR3: hardware flow control. CTSE gates the transmitter, RTSE drives nRTS
	ret = ModifyField(&usart_handle->usart_regs->CR3, USART_CR3_CTSE, 1U,
		(usart_handle->config.hw_flow_control == USART_HW_FLOW_CTRL_CTS) ||
		(usart_handle->config.hw_flow_control == USART_HW_FLOW_CTRL_CTS_RTS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&usart_handle->usart_regs->CR3, USART_CR3_RTSE, 1U,
		(usart_handle->config.hw_flow_control == USART_HW_FLOW_CTRL_RTS) ||
		(usart_handle->config.hw_flow_control == USART_HW_FLOW_CTRL_CTS_RTS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//9. BRR: program the baud rate from the current over8 setting (0 by default). UE is already
	// clear from the CR1 store above, which is what the RM requires before BRR is written
	return USART_SetBaudRate(usart_handle->usart_regs, usart_handle->config.baud);
}

Status_t USART_DeInit(USART_RegDef_t *usart_regs)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	// the reset leaves every register of the instance at its reset value; the clock enable is
	// left as the application set it, see USART_PeripheralClockControl
	return PERIPHERAL_RESET(sUsartClockTable, usart_regs);
}

Status_t USART_ComputeBRR(uint32_t pclk_hz, uint32_t baud_rate, uint8_t over8, uint32_t *brr_reg)
{
	uint64_t usartdiv_x100;
	uint64_t mantissa;
	uint64_t fraction;

	if ((pclk_hz == 0U) || (baud_rate == 0U) || (brr_reg == NULL) ||
			((over8 != 0U) && (over8 != 1U)))
	{
		return STATUS_INVALID_PARAM;
	}

	// USARTDIV is computed in hundredths with 64-bit intermediate math:
	// over8=0: USARTDIV = fCK / (16 * baud) -> x100 = 25 * fCK / (4 * baud)
	// over8=1: USARTDIV = fCK / ( 8 * baud) -> x100 = 25 * fCK / (2 * baud)
	if (over8 != 0U)
	{
		usartdiv_x100 = ((uint64_t)pclk_hz * 25U) / ((uint64_t)baud_rate * 2U);
	}
	else
	{
		usartdiv_x100 = ((uint64_t)pclk_hz * 25U) / ((uint64_t)baud_rate * 4U);
	}

	// Whole and fractional parts, rounded to nearest with carry into the mantissa.
	mantissa = usartdiv_x100 / 100U;
	fraction = usartdiv_x100 % 100U;
	if (over8 != 0U)
	{
		fraction = ((fraction * 8U) + 50U) / 100U;
		if (fraction >= 8U)
		{
			mantissa++;
			fraction = 0U;
		}
	}
	else
	{
		fraction = ((fraction * 16U) + 50U) / 100U;
		if (fraction >= 16U)
		{
			mantissa++;
			fraction = 0U;
		}
	}

	if ((mantissa == 0U) || (mantissa > 0x0FFFU))
	{
		return STATUS_INVALID_PARAM;
	}

	*brr_reg = ((uint32_t)mantissa << USART_BRR_DIV_MANTISSA) | (uint32_t)fraction;
	return STATUS_OK;
}

Status_t USART_SetBaudRate(USART_RegDef_t *usart_regs, uint32_t baud_rate)
{
	uint32_t pclk;
	uint32_t brr;
	uint8_t over8;
	Status_t ret;

	if (!usart_instance_valid(usart_regs) || (baud_rate == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// BRR may only be written while the peripheral is disabled (UE = 0).
	if ((usart_regs->CR1 & (1U << USART_CR1_UE)) != 0U)
	{
		return STATUS_BUSY;
	}

	if ((usart_regs == USART1) || (usart_regs == USART6))
	{
		pclk = RCC_GetPCLK2Value();
	}
	else
	{
		pclk = RCC_GetPCLK1Value();
	}

	if (pclk == 0U)
	{
		return STATUS_ERROR;
	}

	over8 = ((usart_regs->CR1 & (1U << USART_CR1_OVER8)) != 0U) ? 1U : 0U;
	ret = USART_ComputeBRR(pclk, baud_rate, over8, &brr);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	usart_regs->BRR = brr;
	return STATUS_OK;
}

Status_t USART_PeripheralControl(USART_RegDef_t *usart_regs, uint8_t enable)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&usart_regs->CR1, USART_CR1_UE, enable);
}

Status_t USART_SendData(USART_Handle_t *usart_handle, uint8_t *tx_buffer, uint32_t len)
{
	uint32_t width;

	// a NULL handle, port or buffer or len 0 is refused: the final TC wait would never end
	// without a frame
	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
			(tx_buffer == NULL) || (len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// a 9-bit frame without parity takes two buffer bytes, so an odd len leaves half a frame
	width = usart_frame_bytes(usart_handle);
	if ((len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	while (len > 0U)
	{
		//1. wait until TXE is set; a peripheral that never empties DR reports instead of hanging
		Status_t ret = WaitForFlagSet(&usart_handle->usart_regs->SR, USART_FLAG_TXE,
			USART_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//2. hand the next frame to DR
		usart_write_frame(usart_handle, tx_buffer);
		tx_buffer += width;
		len -= width;
	}

	//3. wait until TC is set, so the last frame has fully left the shift register
	return WaitForFlagSet(&usart_handle->usart_regs->SR, USART_FLAG_TC, USART_TIMEOUT_LOOPS);
}

Status_t USART_ReceiveData(USART_Handle_t *usart_handle, uint8_t *rx_buffer, uint32_t len)
{
	uint32_t width;

	// a NULL handle, port or buffer or len 0 is refused
	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
			(rx_buffer == NULL) || (len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(usart_handle);
	if ((len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	while (len > 0U)
	{
		//1. wait until RXNE is set; a silent line never flags, so the wait is bounded
		Status_t ret = WaitForFlagSet(&usart_handle->usart_regs->SR, USART_FLAG_RXNE, USART_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//2. unpack the frame from DR into the buffer
		usart_read_frame(usart_handle, rx_buffer);
		rx_buffer += width;
		len -= width;
	}

	return STATUS_OK;
}

uint8_t USART_GetFlagStatus(USART_RegDef_t *usart_regs, uint32_t flag)
{
	if (!usart_instance_valid(usart_regs) || (flag == 0U))
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&usart_regs->SR, flag);
}

Status_t USART_TryWriteFrame(USART_Handle_t *usart_handle, const uint8_t *data,
	uint32_t length, uint32_t *consumed)
{
	uint32_t width;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
		(data == NULL) || (consumed == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(usart_handle);
	if (length < width)
	{
		return STATUS_INVALID_PARAM;
	}

	// non-blocking attempt: TXE must already be set, otherwise the frame is not consumed
	if (USART_GetFlagStatus(usart_handle->usart_regs, USART_FLAG_TXE) !=
		(uint8_t)FLAG_SET)
	{
		return STATUS_BUSY;
	}

	usart_write_frame(usart_handle, data);
	*consumed = width;
	return STATUS_OK;
}

Status_t USART_TryReadFrame(USART_Handle_t *usart_handle, uint8_t *data,
	uint32_t capacity, uint32_t *received)
{
	uint32_t width;
	uint32_t sr;
	uint32_t i;
	uint8_t frame[2] = { 0U, 0U };

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
		(data == NULL) || (received == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(usart_handle);
	if (capacity < width)
	{
		return STATUS_INVALID_PARAM;
	}

	// non-blocking attempt: RXNE must already be set, otherwise DR is not read
	if (USART_GetFlagStatus(usart_handle->usart_regs, USART_FLAG_RXNE) !=
		(uint8_t)FLAG_SET)
	{
		return STATUS_BUSY;
	}

	// read SR before DR: the DR read clears RXNE and the SR-then-DR sequence clears
	// PE, FE, NE and ORE; unpack into a local frame so an errored frame never
	// overwrites the caller's buffer
	sr = usart_handle->usart_regs->SR;
	usart_read_frame(usart_handle, frame);
	if ((sr & (USART_FLAG_PE | USART_FLAG_FE | USART_FLAG_NE | USART_FLAG_ORE)) != 0U)
	{
		return STATUS_ERROR;
	}

	for (i = 0U; i < width; i++)
	{
		data[i] = frame[i];
	}
	*received = width;
	return STATUS_OK;
}

Status_t USART_SendDataIT(USART_Handle_t *usart_handle, uint8_t *tx_buffer, uint32_t len)
{
	uint32_t width;
	uint32_t primask;
	Status_t ret;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
			(tx_buffer == NULL) || (len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(usart_handle);
	if ((len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (usart_handle->tx_busy_state == USART_BUSY_IN_TX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	//1. stage the transfer in the handle before any interrupt can see it
	usart_handle->tx_buffer = tx_buffer;
	usart_handle->tx_len = len;
	usart_handle->tx_busy_state = USART_BUSY_IN_TX;

	//2. enable TXEIE and TCIE; roll the staged transfer back if either write fails
	ret = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_TXEIE, ENABLE);
	if (ret == STATUS_OK)
	{
		ret = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_TCIE, ENABLE);
	}
	if (ret != STATUS_OK)
	{
		(void)PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_TXEIE, DISABLE);
		(void)PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_TCIE, DISABLE);
		usart_handle->tx_busy_state = USART_READY;
		usart_handle->tx_buffer = NULL;
		usart_handle->tx_len = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t USART_ReceiveDataIT(USART_Handle_t *usart_handle, uint8_t *rx_buffer, uint32_t len)
{
	uint32_t width;
	uint32_t primask;
	Status_t ret;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
			(rx_buffer == NULL) || (len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(usart_handle);
	if ((len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (usart_handle->rx_busy_state == USART_BUSY_IN_RX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	usart_handle->rx_buffer = rx_buffer;
	usart_handle->rx_len = len;
	usart_handle->rx_busy_state = USART_BUSY_IN_RX;

	ret = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_RXNEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		usart_handle->rx_busy_state = USART_READY;
		usart_handle->rx_buffer = NULL;
		usart_handle->rx_len = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t USART_SendReceive(USART_Handle_t *usart_handle, uint8_t *tx_buffer, uint8_t *rx_buffer,
	uint32_t len)
{
	Status_t ret;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs) ||
			(len == 0U) || ((tx_buffer == NULL) && (rx_buffer == NULL)))
	{
		return STATUS_INVALID_PARAM;
	}

	if ((len % usart_frame_bytes(usart_handle)) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	if (tx_buffer != NULL)
	{
		ret = USART_SendDataIT(usart_handle, tx_buffer, len);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	if (rx_buffer != NULL)
	{
		ret = USART_ReceiveDataIT(usart_handle, rx_buffer, len);
		if (ret != STATUS_OK)
		{
			if (tx_buffer != NULL)
			{
				(void)USART_CloseTransmission(usart_handle);
			}
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t USART_CloseTransmission(USART_Handle_t *usart_handle)
{
	uint32_t primask;
	Status_t ret;
	Status_t ret2;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_TXEIE, DISABLE);
	ret2 = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_TCIE, DISABLE);
	usart_handle->tx_busy_state = USART_READY;
	usart_handle->tx_buffer = NULL;
	usart_handle->tx_len = 0U;
	Driver_ExitCriticalSection(primask);

	if (ret == STATUS_OK)
	{
		ret = ret2;
	}
	return ret;
}

Status_t USART_CloseReception(USART_Handle_t *usart_handle)
{
	uint32_t primask;
	Status_t ret;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_RXNEIE, DISABLE);
	usart_handle->rx_busy_state = USART_READY;
	usart_handle->rx_buffer = NULL;
	usart_handle->rx_len = 0U;
	Driver_ExitCriticalSection(primask);

	return ret;
}

Status_t USART_DMAEnable(USART_RegDef_t *usart_regs, uint8_t rx_enable, uint8_t tx_enable)
{
	Status_t ret;

	if (!usart_instance_valid(usart_regs) ||
			((rx_enable != ENABLE) && (rx_enable != DISABLE)) ||
			((tx_enable != ENABLE) && (tx_enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeripheralEnable(&usart_regs->CR3, USART_CR3_DMAR, rx_enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&usart_regs->CR3, USART_CR3_DMAT, tx_enable);
	if (ret != STATUS_OK)
	{
		(void)PeripheralEnable(&usart_regs->CR3, USART_CR3_DMAR,
			(rx_enable == ENABLE) ? DISABLE : ENABLE);
	}

	return ret;
}

Status_t USART_AdvancedConfig(USART_RegDef_t *usart_regs, uint8_t mode)
{
	Status_t ret;

	if (!usart_instance_valid(usart_regs) || (mode > USART_ADVANCE_IRDA))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeripheralEnable(&usart_regs->CR2, USART_CR2_LINEN, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = USART_SmartCardMode(usart_regs, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = USART_IRDAMode(usart_regs, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	if (mode == USART_ADVANCE_LIN)
	{
		return PeripheralEnable(&usart_regs->CR2, USART_CR2_LINEN, ENABLE);
	}

	if (mode == USART_ADVANCE_SMARTCARD)
	{
		return USART_SmartCardMode(usart_regs, ENABLE);
	}

	if (mode == USART_ADVANCE_IRDA)
	{
		return USART_IRDAMode(usart_regs, ENABLE);
	}

	return STATUS_OK;
}

Status_t USART_LINBreakDetectEnable(USART_RegDef_t *usart_regs, uint8_t enable)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&usart_regs->CR2, USART_CR2_LBDIE, enable);
}

Status_t USART_SmartCardMode(USART_RegDef_t *usart_regs, uint8_t enable)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&usart_regs->CR3, USART_CR3_SCEN, enable);
}

Status_t USART_IRDAMode(USART_RegDef_t *usart_regs, uint8_t enable)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&usart_regs->CR3, USART_CR3_IREN, enable);
}

Status_t USART_MultiprocessorWakeup(USART_RegDef_t *usart_regs, uint8_t enable)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&usart_regs->CR1, USART_CR1_RWU, enable);
}

Status_t USART_LINBreakLengthConfig(USART_RegDef_t *usart_regs, uint8_t length)
{
	if (!usart_instance_valid(usart_regs) || (length > 1U))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&usart_regs->CR2, USART_CR2_LBDL, (length != 0U) ? ENABLE : DISABLE);
}

Status_t USART_GuardTimeConfig(USART_RegDef_t *usart_regs, uint8_t guard_time)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return ModifyField(&usart_regs->GTPR, USART_GTPR_GT, 8U, guard_time);
}

Status_t USART_PrescalerConfig(USART_RegDef_t *usart_regs, uint8_t prescaler)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return ModifyField(&usart_regs->GTPR, USART_GTPR_PSC, 8U, prescaler);
}

void USART_IRQHandling(USART_Handle_t *usart_handle)
{
	USART_RegDef_t *usart_regs;
	uint32_t sr;
	uint32_t cr1;
	uint32_t cr2;
	uint32_t cr3;
	uint32_t errors;
	bool dr_read = false;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs))
	{
		return;
	}

	usart_regs = usart_handle->usart_regs;
	sr = usart_regs->SR;
	cr1 = usart_regs->CR1;
	cr2 = usart_regs->CR2;
	cr3 = usart_regs->CR3;

	//1. Report errors from the SR snapshot before any DR read clears PE/FE/NE/ORE.
	// RXNEIE enables ORE; EIE enables PE/FE/NE and ORE when RXNEIE is clear.
	errors = sr & (USART_FLAG_PE | USART_FLAG_FE | USART_FLAG_NE | USART_FLAG_ORE);
	if ((sr & USART_FLAG_ORE) != 0U)
	{
		if (((cr1 & (1U << USART_CR1_RXNEIE)) != 0U) || ((cr3 & (1U << USART_CR3_EIE)) != 0U))
		{
			usart_notify(usart_handle, USART_ERR_ORE);
		}
	}

	if ((cr3 & (1U << USART_CR3_EIE)) != 0U)
	{
		if ((sr & USART_FLAG_PE) != 0U)
		{
			usart_notify(usart_handle, USART_EVENT_PE);
		}

		if ((sr & USART_FLAG_FE) != 0U)
		{
			usart_notify(usart_handle, USART_ERR_FE);
		}

		if ((sr & USART_FLAG_NE) != 0U)
		{
			usart_notify(usart_handle, USART_ERR_NE);
		}
	}

	//2. TC: only serviced while TCIE is set, closes the interrupt transmit
	if (((sr & USART_FLAG_TC) != 0U) && ((cr1 & (1U << USART_CR1_TCIE)) != 0U))
	{
		usart_tc_interrupt_handle(usart_handle);
	}

	//3. TXE: only serviced while TXEIE is set, feeds the next frame
	if (((sr & USART_FLAG_TXE) != 0U) && ((cr1 & (1U << USART_CR1_TXEIE)) != 0U))
	{
		usart_txe_interrupt_handle(usart_handle);
	}

	//4. RXNE: the DR read clears RXNE and, after the SR read above, the error flags
	if (((sr & USART_FLAG_RXNE) != 0U) && ((cr1 & (1U << USART_CR1_RXNEIE)) != 0U))
	{
		dr_read = usart_rxne_interrupt_handle(usart_handle);
	}

	//5. If no DR read happened, clear error flags with the SR-then-DR sequence so an
	// EIE-only error cannot re-enter the ISR forever.
	if ((errors != 0U) && !dr_read)
	{
		(void)USART_ClearOREFlag(usart_regs);
	}

	//6. IDLE is cleared by reading SR then DR. If RXNE did not consume DR, clear it here.
	if (((sr & USART_FLAG_IDLE) != 0U) && ((cr1 & (1U << USART_CR1_IDLEIE)) != 0U))
	{
		if (!dr_read)
		{
			(void)USART_ClearOREFlag(usart_regs);
		}
		usart_notify(usart_handle, USART_EVENT_IDLE);
	}

	//7. CTS: reported when the CTSE flow control is armed. Not applicable to UART4 and UART5
	if (((sr & USART_FLAG_CTS) != 0U) && ((cr3 & (1U << USART_CR3_CTSE)) != 0U))
	{
		(void)USART_ClearFlag(usart_regs, USART_FLAG_CTS);
		usart_notify(usart_handle, USART_EVENT_CTS);
	}

	//8. LBD: line break detected; report once and clear the flag
	if (((cr2 & (1U << USART_CR2_LBDIE)) != 0U) && ((sr & USART_FLAG_LBD) != 0U))
	{
		(void)USART_ClearFlag(usart_regs, USART_FLAG_LBD);
		usart_notify(usart_handle, USART_EVENT_LBD);
	}
}

__weak void USART_ApplicationEventCallback(USART_Handle_t *usart_handle, uint8_t event)
{
	// The weak default implementation: the application may override this function. Both
	// parameters are unused here, so they are discarded to keep -Wunused-parameter clean
	(void)usart_handle;
	(void)event;
}

Status_t USART_RegisterEventCallback(USART_Handle_t *usart_handle,
	USART_EventCallback_t callback, void *user_context)
{
	uint32_t primask;

	if ((usart_handle == NULL) || !usart_instance_valid(usart_handle->usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	usart_handle->event_callback = callback;
	usart_handle->user_context = (callback != NULL) ? user_context : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

Status_t USART_ClearFlag(USART_RegDef_t *usart_regs, uint32_t flag)
{
	uint32_t writable;

	if (!usart_instance_valid(usart_regs) || (flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// RXNE and TXE clear on a DR access; writing 0 to them has no effect, so they are masked out
	writable = flag & ~(USART_FLAG_RXNE | USART_FLAG_TXE);
	if (writable == 0U)
	{
		return STATUS_OK;
	}

	return ClearFlag(&usart_regs->SR, writable);
}

Status_t USART_ClearOREFlag(USART_RegDef_t *usart_regs)
{
	if (!usart_instance_valid(usart_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	// A read of SR followed by a read of DR is the sequence the RM requires to clear ORE;
	// both values are discarded
	(void)usart_regs->SR;
	(void)usart_regs->DR;
	return STATUS_OK;
}

/* @brief Handles TXE: feeds the next frame to DR, disables TXEIE once the buffer is empty. */
static void usart_txe_interrupt_handle(USART_Handle_t *usart_handle)
{
	uint32_t width;
	Status_t ret;

	if (usart_handle->tx_len > 0)
	{
		//1. hand the next frame to DR, one byte or the two bytes of a 9-bit frame
		width = usart_frame_bytes(usart_handle);
		usart_write_frame(usart_handle, usart_handle->tx_buffer);
		usart_handle->tx_buffer += width;
		usart_handle->tx_len -= width;
	}

	if (usart_handle->tx_len == 0)
	{
		//2. every byte handed to DR, stop feeding: the still-set TXE flag must not re-enter
		// here, the transfer is finished by the TC interrupt instead
		ret = PeripheralEnable(&usart_handle->usart_regs->CR1, USART_CR1_TXEIE, DISABLE);
		if (ret != STATUS_OK)
		{
			return;
		}
	}
}

/* @brief Handles TC: closes a finished transmit and reports USART_EVENT_TX_CMPLT to the app. */
static void usart_tc_interrupt_handle(USART_Handle_t *usart_handle)
{
	// TC fires only after the last frame left the shift register, and by then the TXE handler has
	// already drained tx_len to 0, so the whole transfer is over
	if (usart_handle->tx_busy_state == USART_BUSY_IN_TX)
	{
		if (usart_handle->tx_len == 0)
		{
			//1. clear the TC flag
			(void)USART_ClearFlag(usart_handle->usart_regs, USART_FLAG_TC);

			//2. stop the interrupts of this transfer and reset the handle, so a later frame
			// cannot re-enter this handler; the handle was validated by the caller
			(void)USART_CloseTransmission(usart_handle);

			//3. inform the application
			usart_notify(usart_handle, USART_EVENT_TX_CMPLT);
		}
	}
}

/* @brief Handles RXNE: reads DR into the RX buffer, closes the reception at rx_len = 0. */
static bool usart_rxne_interrupt_handle(USART_Handle_t *usart_handle)
{
	bool dr_read = false;

	if (usart_handle->rx_busy_state != USART_BUSY_IN_RX)
	{
		return false;
	}

	if (usart_handle->rx_len > 0U)
	{
		uint32_t width = usart_frame_bytes(usart_handle);

		usart_read_frame(usart_handle, usart_handle->rx_buffer);
		usart_handle->rx_buffer += width;
		usart_handle->rx_len -= width;
		dr_read = true;
	}

	if (usart_handle->rx_len == 0U)
	{
		//1. stop RXNEIE so a further byte cannot re-enter this handler, and reset the handle
		(void)USART_CloseReception(usart_handle);

		//2. report the end of the reception
		usart_notify(usart_handle, USART_EVENT_RX_CMPLT);
	}

	return dr_read;
}

/* @brief Returns how many buffer bytes one frame takes: two for a 9-bit frame without parity. */
static uint32_t usart_frame_bytes(const USART_Handle_t *usart_handle)
{
	if ((usart_handle->config.word_length == USART_WORDLEN_9BITS) &&
		(usart_handle->config.parity_control == USART_PARITY_DISABLE))
	{
		return 2U;
	}

	return 1U;
}

/* @brief Loads one frame into DR: one byte, or two for a 9-bit frame without parity. */
static void usart_write_frame(USART_Handle_t *usart_handle, const uint8_t *buffer)
{
	if (usart_frame_bytes(usart_handle) == 2U)
	{
		// 9-bit frame composed from two bytes by hand, the layout a little-endian 16-bit access
		// to that pair would produce; a uint16_t * cast of the buffer has no alignment guarantee
		usart_handle->usart_regs->DR = (uint32_t)buffer[0] | ((uint32_t)buffer[1] << 8);
	}
	else if (usart_handle->config.word_length == USART_WORDLEN_9BITS)
	{
		// parity enabled: the hardware computes the 9th bit, so only the 8 data bits are loaded
		usart_handle->usart_regs->DR = (uint32_t)buffer[0];
	}
	else if (usart_handle->config.parity_control != USART_PARITY_DISABLE)
	{
		// parity occupies the MSB of an 8-bit frame, so only the 7 data bits are loaded
		usart_handle->usart_regs->DR = (uint32_t)(buffer[0] & 0x7F);
	}
	else
	{
		usart_handle->usart_regs->DR = (uint32_t)(buffer[0] & 0xFF);
	}
}

/* @brief Unpacks one frame from DR: one byte, or two for a 9-bit frame without parity. */
static void usart_read_frame(USART_Handle_t *usart_handle, uint8_t *buffer)
{
	if (usart_frame_bytes(usart_handle) == 2U)
	{
		// 9-bit frame split into two bytes by hand, a uint16_t * write of the buffer would be
		// undefined behaviour, since the buffer carries no alignment guarantee
		uint16_t frame = (uint16_t)(usart_handle->usart_regs->DR & 0x01FF);

		buffer[0] = (uint8_t)frame;
		buffer[1] = (uint8_t)(frame >> 8);
	}
	else if (usart_handle->config.word_length == USART_WORDLEN_9BITS)
	{
		// parity occupies the 9th bit, so 8 data bits reach the buffer
		buffer[0] = (uint8_t)(usart_handle->usart_regs->DR & 0xFF);
	}
	else if (usart_handle->config.parity_control != USART_PARITY_DISABLE)
	{
		// parity occupies the MSB of an 8-bit frame, so 7 data bits reach the buffer
		buffer[0] = (uint8_t)(usart_handle->usart_regs->DR & 0x7F);
	}
	else
	{
		buffer[0] = (uint8_t)(usart_handle->usart_regs->DR & 0xFF);
	}
}

/* @brief Reports whether usart_regs names one of the six STM32F446 USART/UART instances. */
static bool usart_instance_valid(const USART_RegDef_t *usart_regs)
{
	uint32_t i;

	if (usart_regs == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sUsartClockTable) / sizeof(sUsartClockTable[0])); i++)
	{
		if (usart_regs == (const USART_RegDef_t *)sUsartClockTable[i].peripheral)
		{
			return true;
		}
	}

	return false;
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void usart_notify(USART_Handle_t *usart_handle, uint8_t event)
{
	if (usart_handle->event_callback != NULL)
	{
		usart_handle->event_callback(usart_handle->user_context, usart_handle, event);
	}
	else
	{
		USART_ApplicationEventCallback(usart_handle, event);
	}
}
