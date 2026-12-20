/**
 * @file    stm32f446xx_usart_driver.c
 * @brief   STM32F446RE USART driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_usart_driver.h"

#include <stdbool.h>

static void usart_txe_interrupt_handle(USART_Handle_t *pUSARTHandle);
static void usart_tc_interrupt_handle(USART_Handle_t *pUSARTHandle);
static bool usart_rxne_interrupt_handle(USART_Handle_t *pUSARTHandle);
static uint32_t usart_frame_bytes(const USART_Handle_t *pUSARTHandle);
static bool usart_instance_valid(const USART_RegDef_t *pUSARTx);
static void usart_notify(USART_Handle_t *pUSARTHandle, uint8_t AppEv);
static void usart_write_frame(USART_Handle_t *pUSARTHandle, const uint8_t *pBuffer);
static void usart_read_frame(USART_Handle_t *pUSARTHandle, uint8_t *pBuffer);

/* One entry per instance: USART1 and USART6 hang on APB2, the rest on APB1 */

static const PeriClock_t sUsartClockTable[] =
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
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_CLOCK_CONTROL(sUsartClockTable, pUSARTx, EnorDi);
}

Status_t USART_Init(USART_Handle_t *pUSARTHandle)
{
	Status_t ret;

	// input validation: nothing is configured on an invalid request. Every config field is
	// range-checked against its macro group, so an out-of-range value cannot silently become
	// a different configuration through the masks and if-chains below; a baud rate of 0 is
	// refused by USART_SetBaudRate and would leave BRR unprogrammed
	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx) ||
			(pUSARTHandle->USART_Config.USART_Baud == 0U) ||
			(pUSARTHandle->USART_Config.USART_Mode > USART_MODE_TXRX) ||
			(pUSARTHandle->USART_Config.USART_NoOfStopBits > USART_STOPBITS_1_5) ||
			(pUSARTHandle->USART_Config.USART_WordLength > USART_WORDLEN_9BITS) ||
			(pUSARTHandle->USART_Config.USART_ParityControl > USART_PARITY_EN_ODD) ||
			(pUSARTHandle->USART_Config.USART_HWFlowControl > USART_HW_FLOW_CTRL_CTS_RTS))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. The clock has to run before any register of the peripheral is written
	ret = USART_PeriClockControl(pUSARTHandle->pUSARTx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. Disable the peripheral first: UE gates the write access to CR1 (word length, parity),
	// CR2, CR3 and BRR, and a frame still in progress would otherwise be truncated halfway
	// through the reconfiguration
	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_UE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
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
		return ret;
	}

	//8. CR3: hardware flow control. CTSE gates the transmitter, RTSE drives nRTS
	ret = ModifyField(&pUSARTHandle->pUSARTx->CR3, USART_CR3_CTSE, 1U,
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_CTS) ||
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_CTS_RTS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pUSARTHandle->pUSARTx->CR3, USART_CR3_RTSE, 1U,
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_RTS) ||
		(pUSARTHandle->USART_Config.USART_HWFlowControl == USART_HW_FLOW_CTRL_CTS_RTS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//9. BRR: program the baud rate from the current OVER8 setting (0 by default). UE is already
	// clear from the CR1 store above, which is what the RM requires before BRR is written
	return USART_SetBaudRate(pUSARTHandle->pUSARTx, pUSARTHandle->USART_Config.USART_Baud);
}

Status_t USART_DeInit(USART_RegDef_t *pUSARTx)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	// the reset leaves every register of the instance at its reset value; the clock enable is
	// left as the application set it, see USART_PeriClockControl
	return PERIPH_RESET(sUsartClockTable, pUSARTx);
}

Status_t USART_ComputeBRR(uint32_t PclkHz, uint32_t BaudRate, uint8_t OVER8, uint32_t *pBRR)
{
	uint64_t usartdiv_x100;
	uint64_t mantissa;
	uint64_t fraction;
	uint8_t over8;

	if ((PclkHz == 0U) || (BaudRate == 0U) || (pBRR == NULL) ||
			((OVER8 != 0U) && (OVER8 != 1U)))
	{
		return STATUS_INVALID_PARAM;
	}

	over8 = (OVER8 != 0U) ? 1U : 0U;

	// USARTDIV is computed in hundredths with 64-bit intermediate math:
	// OVER8=0: USARTDIV = fCK / (16 * baud) -> x100 = 25 * fCK / (4 * baud)
	// OVER8=1: USARTDIV = fCK / ( 8 * baud) -> x100 = 25 * fCK / (2 * baud)
	if (over8 != 0U)
	{
		usartdiv_x100 = ((uint64_t)PclkHz * 25U) / ((uint64_t)BaudRate * 2U);
	}
	else
	{
		usartdiv_x100 = ((uint64_t)PclkHz * 25U) / ((uint64_t)BaudRate * 4U);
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

	*pBRR = ((uint32_t)mantissa << USART_BRR_DIV_MANTISSA) | (uint32_t)fraction;
	return STATUS_OK;
}

Status_t USART_SetBaudRate(USART_RegDef_t *pUSARTx, uint32_t BaudRate)
{
	uint32_t pclk;
	uint32_t brr;
	uint8_t over8;
	Status_t ret;

	if (!usart_instance_valid(pUSARTx) || (BaudRate == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// BRR may only be written while the peripheral is disabled (UE = 0).
	if ((pUSARTx->CR1 & (1U << USART_CR1_UE)) != 0U)
	{
		return STATUS_BUSY;
	}

	if ((pUSARTx == USART1) || (pUSARTx == USART6))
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

	over8 = ((pUSARTx->CR1 & (1U << USART_CR1_OVER8)) != 0U) ? 1U : 0U;
	ret = USART_ComputeBRR(pclk, BaudRate, over8, &brr);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	pUSARTx->BRR = brr;
	return STATUS_OK;
}

Status_t USART_PeripheralControl(USART_RegDef_t *pUSARTx, uint8_t EnOrDi)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pUSARTx->CR1, USART_CR1_UE, EnOrDi);
}

Status_t USART_SendData(USART_Handle_t *pUSARTHandle, uint8_t *pTxBuffer, uint32_t Len)
{
	uint32_t width;

	// a NULL handle, port or buffer or Len 0 is refused: the final TC wait would never end
	// without a frame
	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx) ||
			(pTxBuffer == NULL) || (Len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// a 9-bit frame without parity takes two buffer bytes, so an odd Len leaves half a frame
	width = usart_frame_bytes(pUSARTHandle);
	if ((Len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	while (Len > 0U)
	{
		//1. wait until TXE is set; a peripheral that never empties DR reports instead of hanging
		Status_t ret = WaitForFlagSet(&pUSARTHandle->pUSARTx->SR, USART_FLAG_TXE,
			USART_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//2. hand the next frame to DR
		usart_write_frame(pUSARTHandle, pTxBuffer);
		pTxBuffer += width;
		Len -= width;
	}

	//3. wait until TC is set, so the last frame has fully left the shift register
	return WaitForFlagSet(&pUSARTHandle->pUSARTx->SR, USART_FLAG_TC, USART_TIMEOUT_LOOPS);
}

Status_t USART_ReceiveData(USART_Handle_t *pUSARTHandle, uint8_t *pRxBuffer, uint32_t Len)
{
	uint32_t width;

	// a NULL handle, port or buffer or Len 0 is refused
	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx) ||
			(pRxBuffer == NULL) || (Len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(pUSARTHandle);
	if ((Len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	while (Len > 0U)
	{
		//1. wait until RXNE is set; a silent line never flags, so the wait is bounded
		Status_t ret = WaitForFlagSet(&pUSARTHandle->pUSARTx->SR, USART_FLAG_RXNE, USART_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//2. unpack the frame from DR into the buffer
		usart_read_frame(pUSARTHandle, pRxBuffer);
		pRxBuffer += width;
		Len -= width;
	}

	return STATUS_OK;
}

Status_t USART_SendDataIT(USART_Handle_t *pUSARTHandle, uint8_t *pTxBuffer, uint32_t Len)
{
	uint32_t width;
	uint32_t primask;
	Status_t ret;

	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx) ||
			(pTxBuffer == NULL) || (Len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(pUSARTHandle);
	if ((Len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (pUSARTHandle->TxBusyState == USART_BUSY_IN_TX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	//1. stage the transfer in the handle before any interrupt can see it
	pUSARTHandle->pTxBuffer = pTxBuffer;
	pUSARTHandle->TxLen = Len;
	pUSARTHandle->TxBusyState = USART_BUSY_IN_TX;

	//2. enable TXEIE and TCIE; roll the staged transfer back if either write fails
	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TXEIE, ENABLE);
	if (ret == STATUS_OK)
	{
		ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TCIE, ENABLE);
	}
	if (ret != STATUS_OK)
	{
		(void)PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TXEIE, DISABLE);
		(void)PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TCIE, DISABLE);
		pUSARTHandle->TxBusyState = USART_READY;
		pUSARTHandle->pTxBuffer = NULL;
		pUSARTHandle->TxLen = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t USART_ReceiveDataIT(USART_Handle_t *pUSARTHandle, uint8_t *pRxBuffer, uint32_t Len)
{
	uint32_t width;
	uint32_t primask;
	Status_t ret;

	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx) ||
			(pRxBuffer == NULL) || (Len == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = usart_frame_bytes(pUSARTHandle);
	if ((Len % width) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (pUSARTHandle->RxBusyState == USART_BUSY_IN_RX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	pUSARTHandle->pRxBuffer = pRxBuffer;
	pUSARTHandle->RxLen = Len;
	pUSARTHandle->RxBusyState = USART_BUSY_IN_RX;

	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_RXNEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		pUSARTHandle->RxBusyState = USART_READY;
		pUSARTHandle->pRxBuffer = NULL;
		pUSARTHandle->RxLen = 0U;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t USART_SendReceive(USART_Handle_t *pUSARTHandle, uint8_t *pTxBuffer, uint8_t *pRxBuffer,
	uint32_t Len)
{
	Status_t ret;

	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx) ||
			(Len == 0U) || ((pTxBuffer == NULL) && (pRxBuffer == NULL)))
	{
		return STATUS_INVALID_PARAM;
	}

	if ((Len % usart_frame_bytes(pUSARTHandle)) != 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	if (pTxBuffer != NULL)
	{
		ret = USART_SendDataIT(pUSARTHandle, pTxBuffer, Len);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	if (pRxBuffer != NULL)
	{
		ret = USART_ReceiveDataIT(pUSARTHandle, pRxBuffer, Len);
		if (ret != STATUS_OK)
		{
			if (pTxBuffer != NULL)
			{
				(void)USART_CloseTransmission(pUSARTHandle);
			}
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t USART_CloseTransmission(USART_Handle_t *pUSARTHandle)
{
	uint32_t primask;
	Status_t ret;
	Status_t ret2;

	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TXEIE, DISABLE);
	ret2 = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_TCIE, DISABLE);
	pUSARTHandle->TxBusyState = USART_READY;
	pUSARTHandle->pTxBuffer = NULL;
	pUSARTHandle->TxLen = 0U;
	Driver_ExitCriticalSection(primask);

	if (ret == STATUS_OK)
	{
		ret = ret2;
	}
	return ret;
}

Status_t USART_CloseReception(USART_Handle_t *pUSARTHandle)
{
	uint32_t primask;
	Status_t ret;

	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeriEnable(&pUSARTHandle->pUSARTx->CR1, USART_CR1_RXNEIE, DISABLE);
	pUSARTHandle->RxBusyState = USART_READY;
	pUSARTHandle->pRxBuffer = NULL;
	pUSARTHandle->RxLen = 0U;
	Driver_ExitCriticalSection(primask);

	return ret;
}

Status_t USART_DMAEnable(USART_RegDef_t *pUSARTx, uint8_t RxOrDi, uint8_t TxOrDi)
{
	Status_t ret;

	if (!usart_instance_valid(pUSARTx) ||
			((RxOrDi != ENABLE) && (RxOrDi != DISABLE)) ||
			((TxOrDi != ENABLE) && (TxOrDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeriEnable(&pUSARTx->CR3, USART_CR3_DMAR, RxOrDi);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pUSARTx->CR3, USART_CR3_DMAT, TxOrDi);
	if (ret != STATUS_OK)
	{
		(void)PeriEnable(&pUSARTx->CR3, USART_CR3_DMAR,
			(RxOrDi == ENABLE) ? DISABLE : ENABLE);
	}

	return ret;
}

Status_t USART_AdvancedConfig(USART_RegDef_t *pUSARTx, uint8_t Mode)
{
	Status_t ret;

	if (!usart_instance_valid(pUSARTx) || (Mode > USART_ADVANCE_IRDA))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeriEnable(&pUSARTx->CR2, USART_CR2_LINEN, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = USART_SmartCardMode(pUSARTx, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = USART_IRDAMode(pUSARTx, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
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
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pUSARTx->CR2, USART_CR2_LBDIE, EnorDi);
}

Status_t USART_SmartCardMode(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pUSARTx->CR3, USART_CR3_SCEN, EnorDi);
}

Status_t USART_IRDAMode(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pUSARTx->CR3, USART_CR3_IREN, EnorDi);
}

Status_t USART_MultiprocessorWakeup(USART_RegDef_t *pUSARTx, uint8_t EnorDi)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pUSARTx->CR1, USART_CR1_RWU, EnorDi);
}

Status_t USART_LINBreakLengthConfig(USART_RegDef_t *pUSARTx, uint8_t Length)
{
	if (!usart_instance_valid(pUSARTx) || (Length > 1U))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pUSARTx->CR2, USART_CR2_LBDL, (Length != 0U) ? ENABLE : DISABLE);
}

Status_t USART_GuardTimeConfig(USART_RegDef_t *pUSARTx, uint8_t GuardTime)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return ModifyField(&pUSARTx->GTPR, USART_GTPR_GT, 8U, GuardTime);
}

Status_t USART_PrescalerConfig(USART_RegDef_t *pUSARTx, uint8_t Prescaler)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	return ModifyField(&pUSARTx->GTPR, USART_GTPR_PSC, 8U, Prescaler);
}

void USART_IRQHandling(USART_Handle_t *pUSARTHandle)
{
	USART_RegDef_t *pUSARTx;
	uint32_t sr;
	uint32_t cr1;
	uint32_t cr2;
	uint32_t cr3;
	uint32_t errors;
	bool dr_read = false;

	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx))
	{
		return;
	}

	pUSARTx = pUSARTHandle->pUSARTx;
	sr = pUSARTx->SR;
	cr1 = pUSARTx->CR1;
	cr2 = pUSARTx->CR2;
	cr3 = pUSARTx->CR3;

	//1. Report errors from the SR snapshot before any DR read clears PE/FE/NE/ORE.
	// RXNEIE enables ORE; EIE enables PE/FE/NE and ORE when RXNEIE is clear.
	errors = sr & (USART_FLAG_PE | USART_FLAG_FE | USART_FLAG_NE | USART_FLAG_ORE);
	if ((sr & USART_FLAG_ORE) != 0U)
	{
		if (((cr1 & (1U << USART_CR1_RXNEIE)) != 0U) || ((cr3 & (1U << USART_CR3_EIE)) != 0U))
		{
			usart_notify(pUSARTHandle, USART_ERR_ORE);
		}
	}

	if ((cr3 & (1U << USART_CR3_EIE)) != 0U)
	{
		if ((sr & USART_FLAG_PE) != 0U)
		{
			usart_notify(pUSARTHandle, USART_EVENT_PE);
		}

		if ((sr & USART_FLAG_FE) != 0U)
		{
			usart_notify(pUSARTHandle, USART_ERR_FE);
		}

		if ((sr & USART_FLAG_NE) != 0U)
		{
			usart_notify(pUSARTHandle, USART_ERR_NE);
		}
	}

	//2. TC: only serviced while TCIE is set, closes the interrupt transmit
	if (((sr & USART_FLAG_TC) != 0U) && ((cr1 & (1U << USART_CR1_TCIE)) != 0U))
	{
		usart_tc_interrupt_handle(pUSARTHandle);
	}

	//3. TXE: only serviced while TXEIE is set, feeds the next frame
	if (((sr & USART_FLAG_TXE) != 0U) && ((cr1 & (1U << USART_CR1_TXEIE)) != 0U))
	{
		usart_txe_interrupt_handle(pUSARTHandle);
	}

	//4. RXNE: the DR read clears RXNE and, after the SR read above, the error flags
	if (((sr & USART_FLAG_RXNE) != 0U) && ((cr1 & (1U << USART_CR1_RXNEIE)) != 0U))
	{
		dr_read = usart_rxne_interrupt_handle(pUSARTHandle);
	}

	//5. If no DR read happened, clear error flags with the SR-then-DR sequence so an
	// EIE-only error cannot re-enter the ISR forever.
	if ((errors != 0U) && !dr_read)
	{
		(void)USART_ClearOREFlag(pUSARTx);
	}

	//6. IDLE is cleared by reading SR then DR. If RXNE did not consume DR, clear it here.
	if (((sr & USART_FLAG_IDLE) != 0U) && ((cr1 & (1U << USART_CR1_IDLEIE)) != 0U))
	{
		if (!dr_read)
		{
			(void)USART_ClearOREFlag(pUSARTx);
		}
		usart_notify(pUSARTHandle, USART_EVENT_IDLE);
	}

	//7. CTS: reported when the CTSE flow control is armed. Not applicable to UART4 and UART5
	if (((sr & USART_FLAG_CTS) != 0U) && ((cr3 & (1U << USART_CR3_CTSE)) != 0U))
	{
		(void)USART_ClearFlag(pUSARTx, USART_FLAG_CTS);
		usart_notify(pUSARTHandle, USART_EVENT_CTS);
	}

	//8. LBD: line break detected; report once and clear the flag
	if (((cr2 & (1U << USART_CR2_LBDIE)) != 0U) && ((sr & USART_FLAG_LBD) != 0U))
	{
		(void)USART_ClearFlag(pUSARTx, USART_FLAG_LBD);
		usart_notify(pUSARTHandle, USART_EVENT_LBD);
	}
}

__weak void USART_ApplicationEventCallback(USART_Handle_t *pUSARTHandle, uint8_t AppEv)
{
	// The weak default implementation: the application may override this function. Both
	// parameters are unused here, so they are discarded to keep -Wunused-parameter clean
	(void)pUSARTHandle;
	(void)AppEv;
}

Status_t USART_RegisterEventCallback(USART_Handle_t *pUSARTHandle,
	USART_EventCallback_t pCallback, void *pUserContext)
{
	uint32_t primask;

	if ((pUSARTHandle == NULL) || !usart_instance_valid(pUSARTHandle->pUSARTx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	pUSARTHandle->EventCallback = pCallback;
	pUSARTHandle->UserContext = (pCallback != NULL) ? pUserContext : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

Status_t USART_ClearFlag(USART_RegDef_t *pUSARTx, uint32_t Flag)
{
	uint32_t writable;

	if (!usart_instance_valid(pUSARTx) || (Flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// RXNE and TXE clear on a DR access; writing 0 to them has no effect, so they are masked out
	writable = Flag & ~(USART_FLAG_RXNE | USART_FLAG_TXE);
	if (writable == 0U)
	{
		return STATUS_OK;
	}

	return ClearFlag(&pUSARTx->SR, writable);
}

Status_t USART_ClearOREFlag(USART_RegDef_t *pUSARTx)
{
	if (!usart_instance_valid(pUSARTx))
	{
		return STATUS_INVALID_PARAM;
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
			usart_notify(pUSARTHandle, USART_EVENT_TX_CMPLT);
		}
	}
}

/* @brief Handles RXNE: reads DR into the RX buffer, closes the reception at RxLen = 0. */
static bool usart_rxne_interrupt_handle(USART_Handle_t *pUSARTHandle)
{
	bool dr_read = false;

	if (pUSARTHandle->RxBusyState != USART_BUSY_IN_RX)
	{
		return false;
	}

	if (pUSARTHandle->RxLen > 0U)
	{
		uint32_t width = usart_frame_bytes(pUSARTHandle);

		usart_read_frame(pUSARTHandle, pUSARTHandle->pRxBuffer);
		pUSARTHandle->pRxBuffer += width;
		pUSARTHandle->RxLen -= width;
		dr_read = true;
	}

	if (pUSARTHandle->RxLen == 0U)
	{
		//1. stop RXNEIE so a further byte cannot re-enter this handler, and reset the handle
		(void)USART_CloseReception(pUSARTHandle);

		//2. report the end of the reception
		usart_notify(pUSARTHandle, USART_EVENT_RX_CMPLT);
	}

	return dr_read;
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

/* @brief Reports whether pUSARTx names one of the six STM32F446 USART/UART instances. */
static bool usart_instance_valid(const USART_RegDef_t *pUSARTx)
{
	uint32_t i;

	if (pUSARTx == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sUsartClockTable) / sizeof(sUsartClockTable[0])); i++)
	{
		if (pUSARTx == (const USART_RegDef_t *)sUsartClockTable[i].pPeriph)
		{
			return true;
		}
	}

	return false;
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void usart_notify(USART_Handle_t *pUSARTHandle, uint8_t AppEv)
{
	if (pUSARTHandle->EventCallback != NULL)
	{
		pUSARTHandle->EventCallback(pUSARTHandle->UserContext, pUSARTHandle, AppEv);
	}
	else
	{
		USART_ApplicationEventCallback(pUSARTHandle, AppEv);
	}
}
