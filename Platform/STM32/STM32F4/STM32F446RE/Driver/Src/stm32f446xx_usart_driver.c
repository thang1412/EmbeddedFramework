/**
 * @file    stm32f446xx_usart_driver.c
 * @brief   STM32F446RE USART driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_usart_driver.h"

static void usart_txe_interrupt_handle(USART_Handle_t *pUSARTHandle);
static void usart_tc_interrupt_handle(USART_Handle_t *pUSARTHandle);
static void usart_rxne_interrupt_handle(USART_Handle_t *pUSARTHandle);
static uint32_t usart_frame_bytes(const USART_Handle_t *pUSARTHandle);
static void usart_write_frame(USART_Handle_t *pUSARTHandle, const uint8_t *pBuffer);
static void usart_read_frame(USART_Handle_t *pUSARTHandle, uint8_t *pBuffer);

/* One entry per instance: USART1 and USART6 hang on APB2, the rest on APB1 */

static const PeriClock_t USART_ClockTable[] =
{
	{ USART1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_USART1EN, RCC_APB2RSTR_USART1RST },
	{ USART2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_USART2EN, RCC_APB1RSTR_USART2RST },
	{ USART3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_USART3EN, RCC_APB1RSTR_USART3RST },
	{ UART4, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_UART4EN, RCC_APB1RSTR_UART4RST },
	{ UART5, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_UART5EN, RCC_APB1RSTR_UART5RST },
	{ USART6, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_USART6EN, RCC_APB2RSTR_USART6RST },
};

Status_t USART_PeriClockControl(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	return PERIPH_CLOCK_CONTROL(USART_ClockTable, pUSARTx, EnorDi);
}

Status_t USART_Init(USART_Handle_t *pUSARTHandle)
{
	Status_t ret;

	// input validation: nothing is configured on an invalid request. Every config field is
	// range-checked against its macro group, so an out-of-range value cannot silently become
	// a different configuration through the masks and if-chains below; a baud rate of 0 is
	// refused by USART_SetBaudRate and would leave BRR unprogrammed
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL) ||
			(pUSARTHandle->USART_Config.USART_Baud == 0) ||
			(pUSARTHandle->USART_Config.USART_Mode > USART_MODE_TXRX) ||
			(pUSARTHandle->USART_Config.USART_NoOfStopBits > USART_STOPBITS_1_5) ||
			(pUSARTHandle->USART_Config.USART_WordLength > USART_WORDLEN_9BITS) ||
			(pUSARTHandle->USART_Config.USART_ParityControl > USART_PARITY_EN_ODD) ||
			(pUSARTHandle->USART_Config.USART_HWFlowControl > USART_HW_FLOW_CTRL_CTS_RTS))
	{
		return STATUS_ERROR;
	}

	//1. The clock has to run before any register of the peripheral is written
	if (USART_PeriClockControl(pUSARTHandle->pUSARTx, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. Disable the peripheral first: UE gates the write access to CR1 (word length, parity),
	// CR2, CR3 and BRR, and a frame still in progress would otherwise be truncated halfway
	// through the reconfiguration
	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_UE, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//3. Drop what a previous session left in the handle: a still-busy TxBusyState or RxBusyState
	// would make every later USART_SendDataIT / USART_ReceiveDataIT return busy and never run, the
	// stale buffer pointers would be advanced into by an interrupt that never comes, and a TXEIE,
	// TCIE or RXNEIE a previous session left armed would feed an ISR with no transfer to serve
	// the handle was validated above, so neither close can refuse it
	(void)USART_CloseTransmission(pUSARTHandle);
	(void)USART_CloseReception(pUSARTHandle);

	//4. Clear a leftover RXNE: a byte a previous session received but never read stays in DR and
	// keeps RXNE set. The read of SR followed by the read of DR is the sequence the RM gives, and
	// it also clears PE, FE, NE, ORE and IDLE, so the first ReceiveDataIT does not service a stale
	// byte and hand it to the application as the first received one
	(void)pUSARTHandle->pUSARTx->SR;
	(void)pUSARTHandle->pUSARTx->DR;

	//5. CR1 in one store: mode, word length and parity. Every interrupt enable and UE stay
	// clear, so a TXEIE, TCIE, RXNEIE, IDLEIE or PEIE of a previous session cannot survive into
	// this configuration, and UE is cleared first so CR2, CR3 and BRR are writable
	uint32_t cr1 = 0U;

	if ((pUSARTHandle->USART_Config.USART_Mode == USART_MODE_ONLY_RX) ||
		(pUSARTHandle->USART_Config.USART_Mode == USART_MODE_TXRX))
	{
		cr1 |= (1U << USART_CR1_RE);
	}

	if ((pUSARTHandle->USART_Config.USART_Mode == USART_MODE_ONLY_TX) ||
		(pUSARTHandle->USART_Config.USART_Mode == USART_MODE_TXRX))
	{
		cr1 |= (1U << USART_CR1_TE);
	}

	// M is 0 for 8 bits and 1 for 9 bits per frame; EVEN needs only PCE, ODD needs PCE and PS
	cr1 |= ((uint32_t)pUSARTHandle->USART_Config.USART_WordLength & 0x01) << USART_CR1_M;

	if (pUSARTHandle->USART_Config.USART_ParityControl != USART_PARITY_DISABLE)
	{
		cr1 |= (1U << USART_CR1_PCE);
	}

	if (pUSARTHandle->USART_Config.USART_ParityControl == USART_PARITY_EN_ODD)
	{
		cr1 |= (1U << USART_CR1_PS);
	}

	pUSARTHandle->pUSARTx->CR1 = cr1;

	//6. CR2 and CR3 start from zero: a leftover LBDIE, LINEN, SCEN, IREN or EIE of a previous
	// session would arm an interrupt this configuration does not use
	pUSARTHandle->pUSARTx->CR2 = 0;
	pUSARTHandle->pUSARTx->CR3 = 0;

	//7. CR2: stop bits. STOP[13:12] is written as a whole field
	ret = ModifyField(&pUSARTHandle->pUSARTx->CR2, USART_CR2_STOP, 2U,
		pUSARTHandle->USART_Config.USART_NoOfStopBits & 0x03);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//8. CR3: hardware flow control. CTSE gates the transmitter, RTSE drives nRTS
	ret = ModifyField(&pUSARTHandle->pUSARTx->CR3, USART_CR3_CTSE, 1U,
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_CTS) ||
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_CTS_RTS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	ret = ModifyField(&pUSARTHandle->pUSARTx->CR3, USART_CR3_RTSE, 1U,
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_RTS) ||
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_CTS_RTS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//9. BRR: program the baud rate from the current OVER8 setting (0 by default). UE is already
	// clear from the CR1 store above, which is what the RM requires before BRR is written
	return USART_SetBaudRate(pUSARTHandle->pUSARTx, pUSARTHandle->USART_Config.USART_Baud);
}

Status_t USART_DeInit(USART_RegDef_t *pUSARTx)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	// the reset leaves every register of the instance at its reset value; the clock enable is
	// left as the application set it, see USART_PeriClockControl
	return PERIPH_RESET(USART_ClockTable, pUSARTx);
}

Status_t USART_SetBaudRate(USART_RegDef_t *pUSARTx, uint32_t BaudRate)
{
	uint32_t PCLKx;
	uint32_t usartdiv;
	uint32_t M_part, F_part;
	uint32_t tempreg = 0;

	// input validation: a NULL port or a baud rate of 0 is refused
	if ((pUSARTx == NULL) || (BaudRate == 0))
	{
		return STATUS_ERROR;
	}

	//1. USART1 and USART6 hang on APB2, every other instance on APB1
	if (pUSARTx == USART1 || pUSARTx == USART6)
	{
		PCLKx = RCC_GetPCLK2Value();
	}
	else
	{
		PCLKx = RCC_GetPCLK1Value();
	}

	//2. USARTDIV is computed x100 in integer math, x8 for OVER8 = 1 and x4 for OVER8 = 0, so the
	// fraction can be rounded to whole percent below without any floating point
	if (pUSARTx->CR1 & (1U << USART_CR1_OVER8))
	{
		usartdiv = (25 * PCLKx) / (2 * BaudRate);
	}
	else
	{
		usartdiv = (25 * PCLKx) / (4 * BaudRate);
	}

	//3. The mantissa is the whole part of the x100 divider
	M_part = usartdiv / 100;
	tempreg |= M_part << USART_BRR_DIV_MANTISSA;

	//4. The fraction is the remainder, scaled to the OVER8 sample count and rounded to nearest
	F_part = usartdiv - (M_part * 100);
	if (pUSARTx->CR1 & (1U << USART_CR1_OVER8))
	{
		F_part = (((F_part * 8) + 50) / 100) & 0x07;
	}
	else
	{
		F_part = (((F_part * 16) + 50) / 100) & 0x0F;
	}

	tempreg |= F_part;

	pUSARTx->BRR = tempreg;

	return STATUS_OK;
}

Status_t USART_PeripheralControl(USART_RegDef_t *pUSARTx, uint8_t EnOrDi)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pUSARTx->CR1, USART_CR1_UE, EnOrDi);
	return STATUS_OK;
}

Status_t USART_SendData(USART_Handle_t *pUSARTHandle, uint8_t *pTxBuffer, uint32_t Len)
{
	uint32_t width;

	// a NULL handle, port or buffer or Len 0 is refused: the final TC wait would never end
	// without a frame
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL) || (pTxBuffer == NULL) ||
			(Len == 0U))
	{
		return STATUS_ERROR;
	}

	// a 9-bit frame without parity takes two buffer bytes, so an odd Len leaves half a frame
	width = usart_frame_bytes(pUSARTHandle);
	if ((Len % width) != 0U)
	{
		return STATUS_ERROR;
	}

	while (Len > 0)
	{
		//1. wait until TXE is set; a peripheral that never empties DR reports instead of hanging
		if (WaitForFlagSet(&pUSARTHandle->pUSARTx->SR, USART_FLAG_TXE, USART_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		//2. hand the next frame to DR
		usart_write_frame(pUSARTHandle, pTxBuffer);
		pTxBuffer += width;
		Len -= width;
	}

	//3. wait until TC is set, so the last frame has fully left the shift register; the budget
	// keeps a transmitter that never completes a frame from hanging the CPU
	return WaitForFlagSet(&pUSARTHandle->pUSARTx->SR, USART_FLAG_TC, USART_TIMEOUT_LOOPS);
}

Status_t USART_ReceiveData(USART_Handle_t *pUSARTHandle, uint8_t *pRxBuffer, uint32_t Len)
{
	uint32_t width;

	// a NULL handle, port or buffer or Len 0 is refused
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL) || (pRxBuffer == NULL) ||
			(Len == 0U))
	{
		return STATUS_ERROR;
	}

	width = usart_frame_bytes(pUSARTHandle);
	if ((Len % width) != 0U)
	{
		return STATUS_ERROR;
	}

	while (Len > 0)
	{
		//1. wait until RXNE is set; a silent line never flags, so the wait is bounded
		if (WaitForFlagSet(&pUSARTHandle->pUSARTx->SR, USART_FLAG_RXNE, USART_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		//2. unpack the frame from DR into the buffer
		usart_read_frame(pUSARTHandle, pRxBuffer);
		pRxBuffer += width;
		Len -= width;
	}

	return STATUS_OK;
}

uint8_t USART_SendDataIT(USART_Handle_t *pUSARTHandle, uint8_t *pTxBuffer, uint32_t Len)
{
	uint32_t width;
	uint8_t txstate;
	uint8_t len_valid;
	Status_t ret;

	// a NULL handle or port is refused the way a busy one is, before anything is dereferenced
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL))
	{
		return USART_BUSY_IN_TX;
	}

	txstate = pUSARTHandle->TxBusyState;
	width = usart_frame_bytes(pUSARTHandle);

	// an empty or invalid start is refused: Len 0, a NULL buffer, or a Len that does not fill
	// whole frames
	len_valid = ((Len > 0U) && (pTxBuffer != NULL) && ((Len % width) == 0U));

	if ((txstate != USART_BUSY_IN_TX) && len_valid)
	{
		//1. remember the buffer and its length in the handle, the ISR moves the bytes from here
		pUSARTHandle->pTxBuffer = pTxBuffer;
		pUSARTHandle->TxLen = Len;

		//2. mark the state busy in transmission, so no other code can take over the same USART
		// peripheral until the transmission is over
		pUSARTHandle->TxBusyState = USART_BUSY_IN_TX;

		//3. enable TXEIE and TCIE to get an interrupt when DR is empty and when the last frame
		// has fully left the shift register, which is what closes the transfer
		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TXEIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return txstate;
		}

		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TCIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return txstate;
		}
	}

	return txstate;
}

uint8_t USART_ReceiveDataIT(USART_Handle_t *pUSARTHandle, uint8_t *pRxBuffer, uint32_t Len)
{
	uint32_t width;
	uint8_t rxstate;
	uint8_t len_valid;
	Status_t ret;

	// a NULL handle or port is refused the way a busy one is, before anything is dereferenced
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL))
	{
		return USART_BUSY_IN_RX;
	}

	rxstate = pUSARTHandle->RxBusyState;
	width = usart_frame_bytes(pUSARTHandle);

	// an empty or invalid start is refused, the same way USART_SendDataIT refuses one
	len_valid = ((Len > 0U) && (pRxBuffer != NULL) && ((Len % width) == 0U));

	if ((rxstate != USART_BUSY_IN_RX) && len_valid)
	{
		//1. remember the buffer and its length in the handle, the ISR fills it from here
		pUSARTHandle->pRxBuffer = pRxBuffer;
		pUSARTHandle->RxLen = Len;

		//2. mark the state busy in reception, so no other code can take over the same USART
		// peripheral until the reception is over
		pUSARTHandle->RxBusyState = USART_BUSY_IN_RX;

		//3. enable RXNEIE to get an interrupt whenever RXNE is set in SR
		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_RXNEIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return rxstate;
		}
	}

	return rxstate;
}

Status_t USART_SendReceive(USART_Handle_t *pUSARTHandle, uint8_t *pTxBuffer, uint8_t *pRxBuffer,
	uint32_t Len)
{
	uint32_t width;
	Status_t ret;

	// validate before touching anything
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL) || (Len == 0U) ||
		((pTxBuffer == NULL) && (pRxBuffer == NULL)))
	{
		return STATUS_ERROR;
	}

	if ((pUSARTHandle->TxBusyState == USART_BUSY_IN_TX) ||
		(pUSARTHandle->RxBusyState == USART_BUSY_IN_RX))
	{
		return STATUS_ERROR;
	}

	// 9-bit word length with no parity takes two bytes per frame; an odd count would leave a
	// dangling half-frame
	width = usart_frame_bytes(pUSARTHandle);
	if ((Len % width) != 0U)
	{
		return STATUS_ERROR;
	}

	// start the transmit direction (if any)
	if (pTxBuffer != NULL)
	{
		pUSARTHandle->pTxBuffer = pTxBuffer;
		pUSARTHandle->TxLen = Len;
		pUSARTHandle->TxBusyState = USART_BUSY_IN_TX;

		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TXEIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return STATUS_ERROR;
		}

		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TCIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}
	else
	{
		pUSARTHandle->pTxBuffer = NULL;
		pUSARTHandle->TxLen = 0U;
		pUSARTHandle->TxBusyState = USART_READY;
	}

	// start the receive direction (if any)
	if (pRxBuffer != NULL)
	{
		pUSARTHandle->pRxBuffer = pRxBuffer;
		pUSARTHandle->RxLen = Len;
		pUSARTHandle->RxBusyState = USART_BUSY_IN_RX;

		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_RXNEIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}
	else
	{
		pUSARTHandle->pRxBuffer = NULL;
		pUSARTHandle->RxLen = 0U;
		pUSARTHandle->RxBusyState = USART_READY;
	}

	return STATUS_OK;
}

Status_t USART_CloseTransmission(USART_Handle_t *pUSARTHandle)
{
	Status_t ret;

	// a NULL handle or port would fault on the first write to CR1, so the close is refused
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL))
	{
		return STATUS_ERROR;
	}

	// TXEIE and TCIE together keep the interrupt transmit alive, so both go: a still-set TXE
	// would re-enter the TXE handler and a still-set TC the TC handler with nothing to serve
	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TXEIE, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TCIE, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	pUSARTHandle->TxBusyState = USART_READY;
	pUSARTHandle->pTxBuffer = NULL;
	pUSARTHandle->TxLen = 0;

	return STATUS_OK;
}

Status_t USART_CloseReception(USART_Handle_t *pUSARTHandle)
{
	Status_t ret;

	// a NULL handle or port would fault on the first write to CR1, so the close is refused
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL))
	{
		return STATUS_ERROR;
	}

	// RXNEIE is what keeps a further byte from re-entering the RXNE handler
	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_RXNEIE, DISABLE);
		if (ret != STATUS_OK)
		{
			return STATUS_ERROR;
		}

	pUSARTHandle->RxBusyState = USART_READY;
	pUSARTHandle->pRxBuffer = NULL;
	pUSARTHandle->RxLen = 0;

	return STATUS_OK;
}

Status_t USART_DMAEnable(USART_RegDef_t *pUSARTx, uint8_t RxOrDi, uint8_t TxOrDi)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pUSARTx->CR3, USART_CR3_DMAR, RxOrDi);
	(void)PeriEnable(&pUSARTx->CR3, USART_CR3_DMAT, TxOrDi);

	return STATUS_OK;
}

Status_t USART_AdvancedConfig(USART_RegDef_t *pUSARTx, uint8_t Mode)
{
	Status_t ret;

	if ((pUSARTx == NULL) || (Mode > USART_ADVANCE_IRDA))
	{
		return STATUS_ERROR;
	}

	// only one advanced mode can be active at a time, so every enable starts cleared; the two
	// single-bit modes go through their own wrappers instead of repeating the bit here
	ret = PeriEnable(&pUSARTx->CR2, USART_CR2_LINEN, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	ret = USART_SmartCardMode(pUSARTx, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	ret = USART_IRDAMode(pUSARTx, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	if (Mode == USART_ADVANCE_LIN)
	{
		return PeriEnable(&pUSARTx->CR2, USART_CR2_LINEN, ENABLE);
	}

	if (Mode == USART_ADVANCE_SMARTCARD)
	{
		return USART_SmartCardMode(pUSARTx, ENABLE);
	}

	if (Mode == USART_ADVANCE_IRDA)
	{
		return USART_IRDAMode(pUSARTx, ENABLE);
	}

	return STATUS_OK;
}

Status_t USART_LINBreakDetectEnable(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pUSARTx->CR2, USART_CR2_LBDIE, EnorDi);
	return STATUS_OK;
}

Status_t USART_SmartCardMode(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pUSARTx->CR3, USART_CR3_SCEN, EnorDi);
	return STATUS_OK;
}

Status_t USART_IRDAMode(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pUSARTx->CR3, USART_CR3_IREN, EnorDi);
	return STATUS_OK;
}

Status_t USART_MultiprocessorWakeup(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pUSARTx->CR1, USART_CR1_RWU, EnorDi);
	return STATUS_OK;
}

Status_t USART_LINBreakLengthConfig(USART_RegDef_t *pUSARTx, uint8_t Length)
{
	if ((pUSARTx == NULL) || (Length > 1U))
	{
		return STATUS_ERROR;
	}

	return PeriEnable(&pUSARTx->CR2, USART_CR2_LBDL, (Length != 0U) ? ENABLE : DISABLE);
}

Status_t USART_GuardTimeConfig(USART_RegDef_t *pUSARTx, uint8_t GuardTime)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	return ModifyField(&pUSARTx->GTPR, USART_GTPR_GT, 8U, GuardTime);
}

Status_t USART_PrescalerConfig(USART_RegDef_t *pUSARTx, uint8_t Prescaler)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	return ModifyField(&pUSARTx->GTPR, USART_GTPR_PSC, 8U, Prescaler);
}

void USART_IRQHandling(USART_Handle_t *pUSARTHandle)
{
	uint32_t temp1, temp2;

	// a NULL handle or port would fault on the first read of SR, so the interrupt is ignored
	if ((pUSARTHandle == NULL) || (pUSARTHandle->pUSARTx == NULL))
	{
		return;
	}

	//1. TC: only serviced while TCIE is set, closes the interrupt transmit
	temp1 = pUSARTHandle->pUSARTx->SR & USART_FLAG_TC;
	temp2 = pUSARTHandle->pUSARTx->CR1 & (1U << USART_CR1_TCIE);
	if (temp1 && temp2)
	{
		usart_tc_interrupt_handle(pUSARTHandle);
	}

	//2. TXE: only serviced while TXEIE is set, feeds the next frame of an interrupt transmit
	temp1 = pUSARTHandle->pUSARTx->SR & USART_FLAG_TXE;
	temp2 = pUSARTHandle->pUSARTx->CR1 & (1U << USART_CR1_TXEIE);
	if (temp1 && temp2)
	{
		usart_txe_interrupt_handle(pUSARTHandle);
	}

	//3. RXNE: only serviced while RXNEIE is set, fills the receive buffer
	temp1 = pUSARTHandle->pUSARTx->SR & USART_FLAG_RXNE;
	temp2 = pUSARTHandle->pUSARTx->CR1 & (1U << USART_CR1_RXNEIE);
	if (temp1 && temp2)
	{
		usart_rxne_interrupt_handle(pUSARTHandle);
	}

	//4. CTS: reported when the CTSE flow control is armed. Not applicable to UART4 and UART5
	temp1 = pUSARTHandle->pUSARTx->SR & USART_FLAG_CTS;
	temp2 = pUSARTHandle->pUSARTx->CR3 & (1U << USART_CR3_CTSE);
	if (temp1 && temp2)
	{
		(void)USART_ClearFlag(pUSARTHandle->pUSARTx, USART_FLAG_CTS);
		USART_ApplicationEventCallback(pUSARTHandle, USART_EVENT_CTS);
	}

	//5. IDLE: an idle line was detected. Cleared by a read of SR followed by a read of DR
	temp1 = pUSARTHandle->pUSARTx->SR & USART_FLAG_IDLE;
	temp2 = pUSARTHandle->pUSARTx->CR1 & (1U << USART_CR1_IDLEIE);
	if (temp1 && temp2)
	{
		(void)USART_ClearOREFlag(pUSARTHandle->pUSARTx);
		USART_ApplicationEventCallback(pUSARTHandle, USART_EVENT_IDLE);
	}

	//6. ORE: the previous frame was overwritten before it was read. Reported and left set for the
	// application to clear with USART_ClearOREFlag, a read of DR here would drop a byte it may
	// still want
	temp1 = pUSARTHandle->pUSARTx->SR & USART_FLAG_ORE;
	temp2 = pUSARTHandle->pUSARTx->CR1 & (1U << USART_CR1_RXNEIE);
	if (temp1 && temp2)
	{
		USART_ApplicationEventCallback(pUSARTHandle, USART_ERR_ORE);
	}

	//7. PE, FE, NE: reported when the application has armed the error interrupt (EIE) itself
	temp2 = pUSARTHandle->pUSARTx->CR3 & (1U << USART_CR3_EIE);
	if (temp2)
	{
		temp1 = pUSARTHandle->pUSARTx->SR;
		if (temp1 & USART_FLAG_PE)
		{
			USART_ApplicationEventCallback(pUSARTHandle, USART_EVENT_PE);
		}

		if (temp1 & USART_FLAG_FE)
		{
			USART_ApplicationEventCallback(pUSARTHandle, USART_ERR_FE);
		}

		if (temp1 & USART_FLAG_NE)
		{
			USART_ApplicationEventCallback(pUSARTHandle, USART_ERR_NE);
		}
	}

	//8. LBD: a line break was detected. Reported when the application has armed LBDIE itself,
	// the way PE, FE and NE are reported for EIE. LBD is cleared with the read-SR write-SR
	// sequence the RM requires, which is what ClearFlag does, so it cannot re-enter
	temp2 = pUSARTHandle->pUSARTx->CR2 & (1U << USART_CR2_LBDIE);
	if (temp2)
	{
		temp1 = pUSARTHandle->pUSARTx->SR & USART_FLAG_LBD;
		if (temp1)
		{
			(void)USART_ClearFlag(pUSARTHandle->pUSARTx, USART_FLAG_LBD);
			USART_ApplicationEventCallback(pUSARTHandle, USART_EVENT_LBD);
		}
	}
}

__weak void USART_ApplicationEventCallback(USART_Handle_t *pUSARTHandle, uint8_t AppEv)
{
	// The weak default implementation: the application may override this function. Both
	// parameters are unused here, so they are discarded to keep -Wunused-parameter clean
	(void)pUSARTHandle;
	(void)AppEv;
}

Status_t USART_ClearFlag(USART_RegDef_t *pUSARTx, uint32_t Flag)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	// RXNE and TXE clear on a DR access; writing 0 to them has no effect, so they are masked out
	return ClearFlag(&pUSARTx->SR, Flag & ~(USART_FLAG_RXNE | USART_FLAG_TXE));
}

Status_t USART_ClearOREFlag(USART_RegDef_t *pUSARTx)
{
	if (pUSARTx == NULL)
	{
		return STATUS_ERROR;
	}

	// A read of SR followed by a read of DR is the sequence the RM requires to clear ORE;
	// both values are discarded
	(void)pUSARTx->SR;
	(void)pUSARTx->DR;
	return STATUS_OK;
}

/* @brief Handles TXE: feeds the next frame to DR, disables TXEIE once the buffer is empty. */
static void usart_txe_interrupt_handle(USART_Handle_t *pUSARTHandle)
{
	uint32_t width;
	Status_t ret;

	if (pUSARTHandle->TxLen > 0)
	{
		//1. hand the next frame to DR, one byte or the two bytes of a 9-bit frame
		width = usart_frame_bytes(pUSARTHandle);
		usart_write_frame(pUSARTHandle, pUSARTHandle->pTxBuffer);
		pUSARTHandle->pTxBuffer += width;
		pUSARTHandle->TxLen -= width;
	}

	if (pUSARTHandle->TxLen == 0)
	{
		//2. every byte handed to DR, stop feeding: the still-set TXE flag must not re-enter
		// here, the transfer is finished by the TC interrupt instead
		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TXEIE, DISABLE);
		if (ret != STATUS_OK)
		{
			return;
		}
	}
}

/* @brief Handles TC: closes a finished transmit and reports USART_EVENT_TX_CMPLT to the app. */
static void usart_tc_interrupt_handle(USART_Handle_t *pUSARTHandle)
{
	// TC fires only after the last frame left the shift register, and by then the TXE handler has
	// already drained TxLen to 0, so the whole transfer is over
	if (pUSARTHandle->TxBusyState == USART_BUSY_IN_TX)
	{
		if (pUSARTHandle->TxLen == 0)
		{
			//1. clear the TC flag
			(void)USART_ClearFlag(pUSARTHandle->pUSARTx, USART_FLAG_TC);

			//2. stop the interrupts of this transfer and reset the handle, so a later frame
			// cannot re-enter this handler; the handle was validated by the caller
			(void)USART_CloseTransmission(pUSARTHandle);

			//3. inform the application
			USART_ApplicationEventCallback(pUSARTHandle, USART_EVENT_TX_CMPLT);
		}
	}
}

/* @brief Handles RXNE: reads DR into the RX buffer, closes the reception at RxLen = 0. */
static void usart_rxne_interrupt_handle(USART_Handle_t *pUSARTHandle)
{
	if (pUSARTHandle->RxBusyState == USART_BUSY_IN_RX)
	{
		if (pUSARTHandle->RxLen > 0)
		{
			uint32_t width = usart_frame_bytes(pUSARTHandle);

			usart_read_frame(pUSARTHandle, pUSARTHandle->pRxBuffer);
			pUSARTHandle->pRxBuffer += width;
			pUSARTHandle->RxLen -= width;
		}

		if (pUSARTHandle->RxLen == 0)
		{
			//1. stop RXNEIE so a further byte cannot re-enter this handler, and reset the
			// handle, since the caller validated it
			(void)USART_CloseReception(pUSARTHandle);

			//2. report the end of the reception
			USART_ApplicationEventCallback(pUSARTHandle, USART_EVENT_RX_CMPLT);
		}
	}
}

/* @brief Returns how many buffer bytes one frame takes: two for a 9-bit frame without parity. */
static uint32_t usart_frame_bytes(const USART_Handle_t *pUSARTHandle)
{
	if ((pUSARTHandle->USART_Config.USART_WordLength == USART_WORDLEN_9BITS) &&
		(pUSARTHandle->USART_Config.USART_ParityControl == USART_PARITY_DISABLE))
	{
		return 2U;
	}

	return 1U;
}

/* @brief Loads one frame into DR: one byte, or two for a 9-bit frame without parity. */
static void usart_write_frame(USART_Handle_t *pUSARTHandle, const uint8_t *pBuffer)
{
	if (usart_frame_bytes(pUSARTHandle) == 2U)
	{
		// 9-bit frame composed from two bytes by hand, the layout a little-endian 16-bit access
		// to that pair would produce; a uint16_t * cast of the buffer has no alignment guarantee
		pUSARTHandle->pUSARTx->DR = (uint32_t)pBuffer[0] | ((uint32_t)pBuffer[1] << 8);
	}
	else if (pUSARTHandle->USART_Config.USART_WordLength == USART_WORDLEN_9BITS)
	{
		// parity enabled: the hardware computes the 9th bit, so only the 8 data bits are loaded
		pUSARTHandle->pUSARTx->DR = (uint32_t)pBuffer[0];
	}
	else
	{
		pUSARTHandle->pUSARTx->DR = (uint32_t)(pBuffer[0] & 0xFF);
	}
}

/* @brief Unpacks one frame from DR: one byte, or two for a 9-bit frame without parity. */
static void usart_read_frame(USART_Handle_t *pUSARTHandle, uint8_t *pBuffer)
{
	if (usart_frame_bytes(pUSARTHandle) == 2U)
	{
		// 9-bit frame split into two bytes by hand, a uint16_t * write of the buffer would be
		// undefined behaviour, since the buffer carries no alignment guarantee
		uint16_t frame = (uint16_t)(pUSARTHandle->pUSARTx->DR & 0x01FF);

		pBuffer[0] = (uint8_t)frame;
		pBuffer[1] = (uint8_t)(frame >> 8);
	}
	else if (pUSARTHandle->USART_Config.USART_WordLength == USART_WORDLEN_9BITS)
	{
		// parity occupies the 9th bit, so 8 data bits reach the buffer
		pBuffer[0] = (uint8_t)(pUSARTHandle->pUSARTx->DR & 0xFF);
	}
	else if (pUSARTHandle->USART_Config.USART_ParityControl != USART_PARITY_DISABLE)
	{
		// parity occupies the MSB of an 8-bit frame, so 7 data bits reach the buffer
		pBuffer[0] = (uint8_t)(pUSARTHandle->pUSARTx->DR & 0x7F);
	}
	else
	{
		pBuffer[0] = (uint8_t)(pUSARTHandle->pUSARTx->DR & 0xFF);
	}
}
