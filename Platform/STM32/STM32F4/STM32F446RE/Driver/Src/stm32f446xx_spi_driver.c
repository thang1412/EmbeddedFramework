/**
 * @file    stm32f446xx_spi_driver.c
 * @brief   STM32F446RE SPI driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_spi_driver.h"

static void spi_txe_interrupt_handle(SPI_Handle_t *pSPIHandle);
static void spi_rxne_interrupt_handle(SPI_Handle_t *pSPIHandle);
static void spi_ovr_err_interrupt_handle(SPI_Handle_t *pSPIHandle);
static uint32_t spi_frame_bytes(SPI_RegDef_t *pSPIx);
static void spi_write_frame(SPI_RegDef_t *pSPIx, const uint8_t *pBuffer, uint32_t Width);
static void spi_read_frame(SPI_RegDef_t *pSPIx, uint8_t *pBuffer, uint32_t Width);

/* One entry per instance: SPI1 and SPI4 hang on APB2, SPI2 and SPI3 on APB1 */

static const PeriClock_t SPI_ClockTable[] =
{
	{ SPI1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_SPI1EN, RCC_APB2RSTR_SPI1RST },
	{ SPI2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_SPI2EN, RCC_APB1RSTR_SPI2RST },
	{ SPI3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_SPI3EN, RCC_APB1RSTR_SPI3RST },
	{ SPI4, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_SPI4EN, RCC_APB2RSTR_SPI4RST },
};

Status_t SPI_PeriClockControl(SPI_RegDef_t *pSPIx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	return PERIPH_CLOCK_CONTROL(SPI_ClockTable, pSPIx, EnorDi);
}

Status_t SPI_Init(SPI_Handle_t *pSPIHandle)
{
	uint32_t cr1 = 0U;
	Status_t ret;

	// input validation: nothing is configured on an invalid request. Every config field is
	// range-checked against its macro group, so an out-of-range value cannot silently become
	// a different configuration through the bit masks below
	if ((pSPIHandle == NULL) || (pSPIHandle->pSPIx == NULL) ||
			(pSPIHandle->SPIConfig.SPI_DeviceMode > SPI_DEVICE_MODE_MASTER) ||
			(pSPIHandle->SPIConfig.SPI_BusConfig > SPI_BUS_CONFIG_SIMPLEX_RXONLY) ||
			(pSPIHandle->SPIConfig.SPI_SclkSpeed > SPI_SCLK_SPEED_DIV256) ||
			(pSPIHandle->SPIConfig.SPI_DFF > SPI_DFF_16BITS) ||
			(pSPIHandle->SPIConfig.SPI_CPOL > SPI_CPOL_HIGH) ||
			(pSPIHandle->SPIConfig.SPI_CPHA > SPI_CPHA_HIGH) ||
			(pSPIHandle->SPIConfig.SPI_SSM > SPI_SSM_EN))
	{
		return STATUS_ERROR;
	}

	// peripheral clock enable

	if (SPI_PeriClockControl(pSPIHandle->pSPIx, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// A frame that is still on the wire would be truncated by SPE going low, so the running
	// frame is drained first. BSY is already low while SPE = 0, so a fresh peripheral does not
	// wait here at all. The poll budget lives in SPI_TIMEOUT_LOOPS, so a bus that never
	// releases BSY reports instead of hanging the CPU
	if (WaitForFlagReset(&pSPIHandle->pSPIx->SR, SPI_BUSY_FLAG, SPI_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	//1. Drop what a previous configuration and a previous session left behind: SPE, with which
	// BR, CPOL, CPHA and DFF cannot change at all, the buffers and the busy states of an
	// interrupted IT transfer (a still-busy TxState would refuse every later SPI_SendDataIT),
	// plus I2SMOD, which would hand the register file of this driver to the I2S block
	ret = PeriEnable(&pSPIHandle->pSPIx->CR1, SPI_CR1_SPE, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	(void)SPI_CloseTransmission(pSPIHandle);
	(void)SPI_CloseReception(pSPIHandle);

	// CR2 as a whole and not only the TXEIE, RXNEIE and ERRIE of the transfer logic: RXDMAEN,
	// TXDMAEN, SSOE and FRF are configuration this driver never sets, and a leftover FRF = 1
	// (TI mode) or an armed DMA request would silently change what the new configuration does
	(void)ClearBits(&pSPIHandle->pSPIx->CR2, 0xFFFFFFFFU);

	ret = ClearBits(&pSPIHandle->pSPIx->I2SCFGR, (1U << SPI_I2SCFGR_I2SMOD));
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// SPI_ClearOVRFlag reads DR and then SR, which does double duty here: it clears OVR, which
	// SPI_IRQHandling would otherwise report as SPI_EVENT_OVR_ERR as soon as the application
	// arms ERRIE, and it discards the byte a previous session received but never read, which
	// the first SPI_ReceiveData of the new session would have returned
	(void)SPI_ClearOVRFlag(pSPIHandle->pSPIx);

	//2. Build the whole CR1 image from zero, so a bit a previous configuration left behind
	// (BIDIMODE, BIDIOE, RXONLY, LSBFIRST, CRCEN, CRCNEXT) cannot survive into this one. SPE
	// stays 0: the peripheral is enabled by SPI_PeripheralControl once the pins are ready.
	if (pSPIHandle->SPIConfig.SPI_DeviceMode == SPI_DEVICE_MODE_MASTER)
	{
		cr1 |= (1U << SPI_CR1_MSTR);
	}

	if (pSPIHandle->SPIConfig.SPI_BusConfig == SPI_BUS_CONFIG_HD_RX)
	{
		// BIDIMODE = 1 with BIDIOE = 0: the single data line is an input
		cr1 |= (1U << SPI_CR1_BIDIMODE);
	}
	else if (pSPIHandle->SPIConfig.SPI_BusConfig == SPI_BUS_CONFIG_HD_TX)
	{
		// BIDIMODE = 1 with BIDIOE = 1: the single data line is an output
		cr1 |= (1U << SPI_CR1_BIDIMODE) | (1U << SPI_CR1_BIDIOE);
	}
	else if (pSPIHandle->SPIConfig.SPI_BusConfig == SPI_BUS_CONFIG_SIMPLEX_RXONLY)
	{
		// BIDIMODE = 0 with RXONLY = 1
		cr1 |= (1U << SPI_CR1_RXONLY);
	}

	//3. Serial clock speed, frame size, clock polarity and phase
	cr1 |= ((uint32_t)pSPIHandle->SPIConfig.SPI_SclkSpeed & 0x07) << SPI_CR1_BR;

	if (pSPIHandle->SPIConfig.SPI_DFF == SPI_DFF_16BITS)
	{
		cr1 |= (1U << SPI_CR1_DFF);
	}

	if (pSPIHandle->SPIConfig.SPI_CPOL == SPI_CPOL_HIGH)
	{
		cr1 |= (1U << SPI_CR1_CPOL);
	}

	if (pSPIHandle->SPIConfig.SPI_CPHA == SPI_CPHA_HIGH)
	{
		cr1 |= (1U << SPI_CR1_CPHA);
	}

	//4. NSS management: SSM = 1 drives NSS from SSI. A master must keep the internal NSS high,
	// otherwise it detects a mode fault (MODF) and the hardware clears SPE; a slave is selected
	// by a low internal NSS, so SSI stays clear and the application drives SPI_SlaveSelect
	if (pSPIHandle->SPIConfig.SPI_SSM == SPI_SSM_EN)
	{
		cr1 |= (1U << SPI_CR1_SSM);

		if (pSPIHandle->SPIConfig.SPI_DeviceMode == SPI_DEVICE_MODE_MASTER)
		{
			cr1 |= (1U << SPI_CR1_SSI);
		}
	}

	//5. One store, so the peripheral never runs on a half-built CR1 image
	pSPIHandle->pSPIx->CR1 = cr1;

	return STATUS_OK;
}

Status_t SPI_DeInit(SPI_RegDef_t *pSPIx)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	// the reset leaves every register of the instance at its reset value; the clock enable is
	// left as the application set it, see SPI_PeriClockControl
	return PERIPH_RESET(SPI_ClockTable, pSPIx);
}

Status_t SPI_PeripheralControl(SPI_RegDef_t *pSPIx, uint8_t EnOrDi)
{
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pSPIx->CR1, SPI_CR1_SPE, EnOrDi);
	return STATUS_OK;
}

Status_t SPI_SSOEConfig(SPI_RegDef_t *pSPIx, uint8_t EnOrDi)
{
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pSPIx->CR2, SPI_CR2_SSOE, EnOrDi);
	return STATUS_OK;
}

Status_t SPI_SlaveSelect(SPI_RegDef_t *pSPIx, uint8_t EnorDi)
{
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pSPIx->CR1, SPI_CR1_SSI, EnorDi);

	return STATUS_OK;
}

Status_t SPI_SendData(SPI_RegDef_t *pSPIx, uint8_t *pTxBuffer, uint32_t Len)
{
	uint32_t width;

	// a NULL port or buffer, or an odd Len with DFF = 1, is refused
	uint8_t len_valid = ((pSPIx != NULL) && (pTxBuffer != NULL) &&
			(((pSPIx->CR1 & (1U << SPI_CR1_DFF)) == 0U) || ((Len % 2) == 0U)));

	if (!len_valid)
	{
		return STATUS_ERROR;
	}

	// DFF decides how many buffer bytes one DR store takes, and it cannot change mid-transfer
	width = spi_frame_bytes(pSPIx);

	while(Len > 0)
	{
		//1. wait until TXE is set; a peripheral that never empties DR reports instead of hanging
		if (WaitForFlagSet(&pSPIx->SR, SPI_TXE_FLAG, SPI_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		//2. hand the next 8- or 16-bit frame to DR
		spi_write_frame(pSPIx, pTxBuffer, width);
		pTxBuffer += width;
		Len -= width;
	}

	return STATUS_OK;
}

Status_t SPI_ReceiveData(SPI_RegDef_t *pSPIx, uint8_t *pRxBuffer, uint32_t Len)
{
	uint32_t width;

	// a NULL port or buffer, or an odd Len with DFF = 1, is refused
	uint8_t len_valid = ((pSPIx != NULL) && (pRxBuffer != NULL) &&
			(((pSPIx->CR1 & (1U << SPI_CR1_DFF)) == 0U) || ((Len % 2) == 0U)));

	if (!len_valid)
	{
		return STATUS_ERROR;
	}

	width = spi_frame_bytes(pSPIx);

	while(Len > 0)
	{
		//1. wait until RXNE is set; without a clock the flag never comes, so the wait is bounded
		if (WaitForFlagSet(&pSPIx->SR, SPI_RXNE_FLAG, SPI_TIMEOUT_LOOPS) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}

		//2. unpack the frame from DR into the buffer
		spi_read_frame(pSPIx, pRxBuffer, width);
		pRxBuffer += width;
		Len -= width;
	}

	return STATUS_OK;
}

uint8_t SPI_SendDataIT(SPI_Handle_t *pSPIHandle, uint8_t *pTxBuffer, uint32_t Len)
{
	Status_t ret;

	// a NULL handle or port is refused the way a busy one is, before anything is dereferenced
	if ((pSPIHandle == NULL) || (pSPIHandle->pSPIx == NULL))
	{
		return SPI_BUSY_IN_TX;
	}

	uint8_t state = pSPIHandle->TxState;

	// A start is refused when the buffer is NULL, when there is nothing to send (Len == 0 would
	// underflow TxLen in the ISR) or when Len cannot be split into whole frames: with DFF = 1 a
	// frame is two bytes, so an odd Len would read past the buffer and wrap TxLen around instead
	// of reaching 0
	uint8_t len_valid = ((Len > 0) && (pTxBuffer != NULL) &&
			(((pSPIHandle->pSPIx->CR1 & (1U << SPI_CR1_DFF)) == 0U) || ((Len % 2) == 0U)));

	if ((state != SPI_BUSY_IN_TX) && len_valid)
	{
	//1. remember the buffer and its length in the handle, the ISR moves the bytes from here
	pSPIHandle->pTxBuffer = pTxBuffer;
	pSPIHandle->TxLen = Len;

	//2. Mark the state busy in transmission, so no other code can take over the same SPI
	// peripheral until the transmission is over
	pSPIHandle->TxState = SPI_BUSY_IN_TX;

	//3. Enable TXEIE to get an interrupt whenever TXE is set in SR
	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_TXEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		return SPI_BUSY_IN_TX;
	}
	}

	return state;
}

uint8_t SPI_ReceiveDataIT(SPI_Handle_t *pSPIHandle, uint8_t *pRxBuffer, uint32_t Len)
{
	Status_t ret;

	// a NULL handle or port is refused the way a busy one is, before anything is dereferenced
	if ((pSPIHandle == NULL) || (pSPIHandle->pSPIx == NULL))
	{
		return SPI_BUSY_IN_RX;
	}

	uint8_t state = pSPIHandle->RxState;

	// A start is refused when the buffer is NULL, when there is nothing to receive (Len == 0
	// would underflow RxLen in the ISR) or when Len cannot be split into whole frames: with
	// DFF = 1 a frame is two bytes, so an odd Len would write past the buffer and wrap RxLen
	// around instead of reaching 0
	uint8_t len_valid = ((Len > 0) && (pRxBuffer != NULL) &&
			(((pSPIHandle->pSPIx->CR1 & (1U << SPI_CR1_DFF)) == 0U) || ((Len % 2) == 0U)));

	if ((state != SPI_BUSY_IN_RX) && len_valid)
	{
	//1. remember the buffer and its length in the handle, the ISR fills it from here
	pSPIHandle->pRxBuffer = pRxBuffer;
	pSPIHandle->RxLen = Len;

	//2. Mark the state busy in reception, so no other code can take over the same SPI
	// peripheral until the reception is over
	pSPIHandle->RxState = SPI_BUSY_IN_RX;

	//3. Enable RXNEIE to get an interrupt whenever RXNE is set in SR. ERRIE stays with the
	// application: the driver arms no error interrupt, so a still-set MODF, CRCERR or FRE
	// cannot hold the interrupt line asserted
	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_RXNEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		return SPI_BUSY_IN_RX;
	}
	}

	return state;
}

Status_t SPI_Transfer(SPI_Handle_t *pSPIHandle, uint8_t *pTxBuffer, uint8_t *pRxBuffer, uint32_t Len)
{
	Status_t ret;

	// validate before touching anything; a call with both buffers NULL has nothing to move
	if ((pSPIHandle == NULL) || (pSPIHandle->pSPIx == NULL) || (Len == 0U) ||
		((pTxBuffer == NULL) && (pRxBuffer == NULL)))
	{
		return STATUS_ERROR;
	}

	if ((pSPIHandle->TxState == SPI_BUSY_IN_TX) || (pSPIHandle->RxState == SPI_BUSY_IN_RX))
	{
		return STATUS_ERROR;
	}

	// frame alignment: 16-bit DFF needs an even byte count, otherwise a frame
	// would split across two ISR visits and corrupt the count
	if (((pSPIHandle->pSPIx->CR1 & (1U << SPI_CR1_DFF)) != 0U) && ((Len % 2) != 0U))
	{
		return STATUS_ERROR;
	}

	// start the transmit direction (if any)
	if (pTxBuffer != NULL)
	{
		pSPIHandle->pTxBuffer = pTxBuffer;
		pSPIHandle->TxLen = Len;
		pSPIHandle->TxState = SPI_BUSY_IN_TX;
		ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_TXEIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}
	else
	{
		pSPIHandle->pTxBuffer = NULL;
		pSPIHandle->TxLen = 0U;
		pSPIHandle->TxState = SPI_READY;
	}

	// start the receive direction (if any)
	if (pRxBuffer != NULL)
	{
		pSPIHandle->pRxBuffer = pRxBuffer;
		pSPIHandle->RxLen = Len;
		pSPIHandle->RxState = SPI_BUSY_IN_RX;
		ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_RXNEIE, ENABLE);
		if (ret != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}
	else
	{
		pSPIHandle->pRxBuffer = NULL;
		pSPIHandle->RxLen = 0U;
		pSPIHandle->RxState = SPI_READY;
	}

	return STATUS_OK;
}

Status_t SPI_CloseTransmission(SPI_Handle_t *pSPIHandle)
{
	Status_t ret;

	// a NULL handle or port would fault on the first write to CR2, so the close is refused
	if ((pSPIHandle == NULL) || (pSPIHandle->pSPIx == NULL))
	{
		return STATUS_ERROR;
	}

	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_TXEIE, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	pSPIHandle->pTxBuffer = NULL;
	pSPIHandle->TxLen = 0;
	pSPIHandle->TxState = SPI_READY;

	return STATUS_OK;
}

Status_t SPI_CloseReception(SPI_Handle_t *pSPIHandle)
{
	Status_t ret;

	// a NULL handle or port would fault on the first write to CR2, so the close is refused
	if ((pSPIHandle == NULL) || (pSPIHandle->pSPIx == NULL))
	{
		return STATUS_ERROR;
	}

	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_RXNEIE, DISABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	pSPIHandle->pRxBuffer = NULL;
	pSPIHandle->RxLen = 0;
	pSPIHandle->RxState = SPI_READY;

	return STATUS_OK;
}

Status_t SPI_DMAEnable(SPI_RegDef_t *pSPIx, uint8_t RxOrDi, uint8_t TxOrDi)
{
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pSPIx->CR2, SPI_CR2_RXDMAEN, RxOrDi);
	(void)PeriEnable(&pSPIx->CR2, SPI_CR2_TXDMAEN, TxOrDi);

	return STATUS_OK;
}

Status_t SPI_SetCRCPolynomial(SPI_RegDef_t *pSPIx, uint32_t Polynomial)
{
	if ((pSPIx == NULL) || (Polynomial > 0xFFFF))
	{
		return STATUS_ERROR;
	}

	// CRCPR is 16 bits wide; a longer value would be truncated into a different polynomial
	pSPIx->CRCPR = Polynomial;

	return STATUS_OK;
}

Status_t SPI_CRCConfig(SPI_RegDef_t *pSPIx, uint8_t EnorDi, uint8_t NextFrameAsCRC)
{
	Status_t ret;

	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	// CRCEN and CRCNEXT are CR1 bits on the F446; CR2 carries no CRC control on this family
	ret = PeriEnable(&pSPIx->CR1, SPI_CR1_CRCEN, EnorDi);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return PeriEnable(&pSPIx->CR1, SPI_CR1_CRCNEXT, NextFrameAsCRC);
}

Status_t SPI_TIMode(SPI_RegDef_t *pSPIx, uint8_t EnorDi)
{
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	(void)PeriEnable(&pSPIx->CR2, SPI_CR2_FRF, EnorDi);

	return STATUS_OK;
}

void SPI_IRQHandling(SPI_Handle_t *pHandle)
{
	uint32_t temp1, temp2;

	// a NULL handle or port would fault on the first read of SR, so the interrupt is ignored
	if ((pHandle == NULL) || (pHandle->pSPIx == NULL))
	{
		return;
	}

	// TXE is only serviced while TXEIE is set, so a stray flag cannot start a transfer
	temp1 = pHandle->pSPIx->SR & SPI_TXE_FLAG;
	temp2 = pHandle->pSPIx->CR2 & (1U << SPI_CR2_TXEIE);

	if (temp1 && temp2)
	{
		// handle TXE
		spi_txe_interrupt_handle(pHandle);
	}

	// check for RXNE
	temp1 = pHandle->pSPIx->SR & SPI_RXNE_FLAG;
	temp2 = pHandle->pSPIx->CR2 & (1U << SPI_CR2_RXNEIE);

	if (temp1 && temp2)
	{
		// handle RXNE
		spi_rxne_interrupt_handle(pHandle);
	}

	// check for ovr flag, only acted upon when the application has armed ERRIE itself: the
	// driver arms no error interrupt, so the OVR of a transmit-only transfer is not reported
	temp1 = pHandle->pSPIx->SR & SPI_OVR_FLAG;
	temp2 = pHandle->pSPIx->CR2 & (1U << SPI_CR2_ERRIE);

	if (temp1 && temp2)
	{
		// handle ovr error
		spi_ovr_err_interrupt_handle(pHandle);
	}
}

__weak void SPI_ApplicationEventCallback(SPI_Handle_t *pSPIHandle, uint8_t AppEv)
{
	// The weak default implementation: the application may override this function. Both
	// parameters are unused here, so they are discarded to keep -Wunused-parameter clean
	(void)pSPIHandle;
	(void)AppEv;
}

Status_t SPI_ClearFlag(SPI_RegDef_t *pSPIx, uint32_t Flag)
{
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	// OVR is not rc_w0: it clears on a read of DR followed by a read of SR, SPI_ClearOVRFlag
	return ClearFlag(&pSPIx->SR, Flag & ~SPI_OVR_FLAG);
}

Status_t SPI_ClearOVRFlag(SPI_RegDef_t *pSPIx)
{
	if (pSPIx == NULL)
	{
		return STATUS_ERROR;
	}

	// A read of DR followed by a read of SR is the sequence the RM requires, both values are
	// discarded
	(void)pSPIx->DR;
	(void)pSPIx->SR;
	return STATUS_OK;
}

/* @brief Handles TXE: moves the next byte/half-word to DR, closes the transfer at TxLen = 0. */
static void spi_txe_interrupt_handle(SPI_Handle_t *pSPIHandle)
{
	uint32_t width = spi_frame_bytes(pSPIHandle->pSPIx);

	spi_write_frame(pSPIHandle->pSPIx, pSPIHandle->pTxBuffer, width);
	pSPIHandle->pTxBuffer += width;
	pSPIHandle->TxLen -= width;

	if (!pSPIHandle->TxLen)
	{
		// TxLen reached zero: close the transfer, which clears TXEIE so the still-set TXE
		// flag cannot re-enter this handler, and report SPI_EVENT_TX_CMPLT. The handle was
		// validated by the caller, so the close cannot refuse it
		(void)SPI_CloseTransmission(pSPIHandle);
		SPI_ApplicationEventCallback(pSPIHandle, SPI_EVENT_TX_CMPLT);
	}
}

/* @brief Handles RXNE: reads DR into the RX buffer, closes the reception at RxLen = 0. */
static void spi_rxne_interrupt_handle(SPI_Handle_t *pSPIHandle)
{
	uint32_t width = spi_frame_bytes(pSPIHandle->pSPIx);

	spi_read_frame(pSPIHandle->pSPIx, pSPIHandle->pRxBuffer, width);
	pSPIHandle->pRxBuffer += width;
	pSPIHandle->RxLen -= width;

	if (!pSPIHandle->RxLen)
	{
		// RxLen reached zero: close the reception, which clears RXNEIE so a further byte
		// cannot re-enter this handler, and report SPI_EVENT_RX_CMPLT. The handle was
		// validated by the caller, so the close cannot refuse it
		(void)SPI_CloseReception(pSPIHandle);
		SPI_ApplicationEventCallback(pSPIHandle, SPI_EVENT_RX_CMPLT);
	}
}

/* @brief Handles OVR: clears the overrun flag and reports SPI_EVENT_OVR_ERR to the app. */
static void spi_ovr_err_interrupt_handle(SPI_Handle_t *pSPIHandle)
{
	//1. Clear OVR with the sequence the RM requires. It is safe while a transmit is running,
	// because OVR means the received byte is already lost and reading DR does not touch the
	// transmit shift register. Clearing it unconditionally keeps a still-set OVR from
	// re-entering this handler forever
	(void)SPI_ClearOVRFlag(pSPIHandle->pSPIx);

	//2. Inform the application
	SPI_ApplicationEventCallback(pSPIHandle, SPI_EVENT_OVR_ERR);
}

/* @brief Returns how many buffer bytes one DR access takes: 1 for DFF = 0, 2 for DFF = 1. */
static uint32_t spi_frame_bytes(SPI_RegDef_t *pSPIx)
{
	return ((pSPIx->CR1 & (1U << SPI_CR1_DFF)) != 0U) ? 2U : 1U;
}

/* @brief Loads one frame into DR: one byte for DFF = 0, two bytes for DFF = 1. */
static void spi_write_frame(SPI_RegDef_t *pSPIx, const uint8_t *pBuffer, uint32_t Width)
{
	if (Width == 2U)
	{
		// the frame is composed from the two bytes instead of being loaded through a uint16_t
		// pointer: the buffer carries no alignment guarantee, and that cast (with the aliasing
		// it implies) is undefined behaviour, even though the CPU accepts an unaligned store
		pSPIx->DR = (uint32_t)pBuffer[0] | ((uint32_t)pBuffer[1] << 8);
	}
	else
	{
		pSPIx->DR = *pBuffer;
	}
}

/* @brief Unpacks one frame from DR: one byte for DFF = 0, two bytes for DFF = 1. */
static void spi_read_frame(SPI_RegDef_t *pSPIx, uint8_t *pBuffer, uint32_t Width)
{
	if (Width == 2U)
	{
		// DR is read once into a local, because an immediate second read would return what the
		// receive buffer holds instead of the frame
		uint32_t frame = pSPIx->DR;

		pBuffer[0] = (uint8_t)frame;
		pBuffer[1] = (uint8_t)(frame >> 8);
	}
	else
	{
		*pBuffer = (uint8_t)pSPIx->DR;
	}
}
