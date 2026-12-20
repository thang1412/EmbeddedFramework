/**
 * @file    stm32f446xx_spi_driver.c
 * @brief   STM32F446RE SPI driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_spi_driver.h"

#include <stdbool.h>

static void spi_txe_interrupt_handle(SPI_Handle_t *pSPIHandle);
static void spi_rxne_interrupt_handle(SPI_Handle_t *pSPIHandle);
static void spi_ovr_err_interrupt_handle(SPI_Handle_t *pSPIHandle);
static uint32_t spi_frame_bytes(SPI_RegDef_t *pSPIx);
static void spi_write_frame(SPI_RegDef_t *pSPIx, const uint8_t *pBuffer, uint32_t Width);
static void spi_read_frame(SPI_RegDef_t *pSPIx, uint8_t *pBuffer, uint32_t Width);
static bool spi_instance_valid(const SPI_RegDef_t *pSPIx);
static bool spi_frame_aligned(const SPI_Handle_t *pSPIHandle, uint32_t Len);
static void spi_notify(SPI_Handle_t *pSPIHandle, uint8_t AppEv);

/* One entry per instance: SPI1 and SPI4 hang on APB2, SPI2 and SPI3 on APB1 */

static const PeriClock_t sSpiClockTable[] =
{
	{ SPI1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_SPI1EN, RCC_APB2RSTR_SPI1RST },
	{ SPI2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_SPI2EN, RCC_APB1RSTR_SPI2RST },
	{ SPI3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_SPI3EN, RCC_APB1RSTR_SPI3RST },
	{ SPI4, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_SPI4EN, RCC_APB2RSTR_SPI4RST },
};

Status_t SPI_PeriClockControl(SPI_RegDef_t *pSPIx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!spi_instance_valid(pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_CLOCK_CONTROL(sSpiClockTable, pSPIx, EnorDi);
}

Status_t SPI_Init(SPI_Handle_t *pSPIHandle)
{
	uint32_t cr1 = 0U;
	Status_t ret;

	// input validation: nothing is configured on an invalid request. Every config field is
	// range-checked against its macro group, so an out-of-range value cannot silently become
	// a different configuration through the bit masks below
	if ((pSPIHandle == NULL) || !spi_instance_valid(pSPIHandle->pSPIx) ||
			(pSPIHandle->SPIConfig.SPI_DeviceMode > SPI_DEVICE_MODE_MASTER) ||
			(pSPIHandle->SPIConfig.SPI_BusConfig > SPI_BUS_CONFIG_SIMPLEX_RXONLY) ||
			(pSPIHandle->SPIConfig.SPI_SclkSpeed > SPI_SCLK_SPEED_DIV256) ||
			(pSPIHandle->SPIConfig.SPI_DFF > SPI_DFF_16BITS) ||
			(pSPIHandle->SPIConfig.SPI_CPOL > SPI_CPOL_HIGH) ||
			(pSPIHandle->SPIConfig.SPI_CPHA > SPI_CPHA_HIGH) ||
			(pSPIHandle->SPIConfig.SPI_SSM > SPI_SSM_EN))
	{
		return STATUS_INVALID_PARAM;
	}

	// peripheral clock enable

	ret = SPI_PeriClockControl(pSPIHandle->pSPIx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// A frame that is still on the wire would be truncated by SPE going low, so the running
	// frame is drained first. BSY is already low while SPE = 0, so a fresh peripheral does not
	// wait here at all. The poll budget lives in SPI_TIMEOUT_LOOPS, so a bus that never
	// releases BSY reports instead of hanging the CPU
	ret = WaitForFlagReset(&pSPIHandle->pSPIx->SR, SPI_BUSY_FLAG, SPI_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//1. Drop what a previous configuration and a previous session left behind: SPE, with which
	// BR, CPOL, CPHA and DFF cannot change at all, the buffers and the busy states of an
	// interrupted IT transfer (a still-busy TxState would refuse every later SPI_SendDataIT),
	// plus I2SMOD, which would hand the register file of this driver to the I2S block
	ret = PeriEnable(&pSPIHandle->pSPIx->CR1, SPI_CR1_SPE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	(void)SPI_CloseTransmission(pSPIHandle);
	(void)SPI_CloseReception(pSPIHandle);

	// CR2 as a whole and not only the TXEIE, RXNEIE and ERRIE of the transfer logic: RXDMAEN,
	// TXDMAEN, SSOE and FRF are configuration this driver never sets, and a leftover FRF = 1
	// (TI mode) or an armed DMA request would silently change what the new configuration does
	ret = ClearBits(&pSPIHandle->pSPIx->CR2, 0xFFFFFFFFU);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ClearBits(&pSPIHandle->pSPIx->I2SCFGR, (1U << SPI_I2SCFGR_I2SMOD));
	if (ret != STATUS_OK)
	{
		return ret;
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
	if (!spi_instance_valid(pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_RESET(sSpiClockTable, pSPIx);
}

Status_t SPI_PeripheralControl(SPI_RegDef_t *pSPIx, uint8_t EnOrDi)
{
	if (!spi_instance_valid(pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pSPIx->CR1, SPI_CR1_SPE, EnOrDi);
}

Status_t SPI_SSOEConfig(SPI_RegDef_t *pSPIx, uint8_t EnOrDi)
{
	if (!spi_instance_valid(pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pSPIx->CR2, SPI_CR2_SSOE, EnOrDi);
}

Status_t SPI_SlaveSelect(SPI_RegDef_t *pSPIx, uint8_t EnorDi)
{
	if (!spi_instance_valid(pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pSPIx->CR1, SPI_CR1_SSI, EnorDi);
}

Status_t SPI_SendData(SPI_RegDef_t *pSPIx, uint8_t *pTxBuffer, uint32_t Len)
{
	uint32_t width;

	if (!spi_instance_valid(pSPIx) || (pTxBuffer == NULL) || (Len == 0U) ||
			(((pSPIx->CR1 & (1U << SPI_CR1_DFF)) != 0U) && ((Len % 2U) != 0U)))
	{
		return STATUS_INVALID_PARAM;
	}

	// DFF decides how many buffer bytes one DR store takes, and it cannot change mid-transfer
	width = spi_frame_bytes(pSPIx);

	while (Len > 0U)
	{
		//1. wait until TXE is set; a peripheral that never empties DR reports instead of hanging
		Status_t ret = WaitForFlagSet(&pSPIx->SR, SPI_TXE_FLAG, SPI_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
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

	if (!spi_instance_valid(pSPIx) || (pRxBuffer == NULL) || (Len == 0U) ||
			(((pSPIx->CR1 & (1U << SPI_CR1_DFF)) != 0U) && ((Len % 2U) != 0U)))
	{
		return STATUS_INVALID_PARAM;
	}

	width = spi_frame_bytes(pSPIx);

	while (Len > 0U)
	{
		//1. wait until RXNE is set; without a clock the flag never comes, so the wait is bounded
		Status_t ret = WaitForFlagSet(&pSPIx->SR, SPI_RXNE_FLAG, SPI_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//2. unpack the frame from DR into the buffer
		spi_read_frame(pSPIx, pRxBuffer, width);
		pRxBuffer += width;
		Len -= width;
	}

	return STATUS_OK;
}

Status_t SPI_SendDataIT(SPI_Handle_t *pSPIHandle, uint8_t *pTxBuffer, uint32_t Len)
{
	uint32_t primask;
	Status_t ret;

	if ((pSPIHandle == NULL) || !spi_instance_valid(pSPIHandle->pSPIx) ||
			(pTxBuffer == NULL) || (Len == 0U) || !spi_frame_aligned(pSPIHandle, Len))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (pSPIHandle->TxState == SPI_BUSY_IN_TX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	pSPIHandle->pTxBuffer = pTxBuffer;
	pSPIHandle->TxLen = Len;
	pSPIHandle->TxState = SPI_BUSY_IN_TX;

	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_TXEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		pSPIHandle->pTxBuffer = NULL;
		pSPIHandle->TxLen = 0U;
		pSPIHandle->TxState = SPI_READY;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t SPI_ReceiveDataIT(SPI_Handle_t *pSPIHandle, uint8_t *pRxBuffer, uint32_t Len)
{
	uint32_t primask;
	Status_t ret;

	if ((pSPIHandle == NULL) || !spi_instance_valid(pSPIHandle->pSPIx) ||
			(pRxBuffer == NULL) || (Len == 0U) || !spi_frame_aligned(pSPIHandle, Len))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (pSPIHandle->RxState == SPI_BUSY_IN_RX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	pSPIHandle->pRxBuffer = pRxBuffer;
	pSPIHandle->RxLen = Len;
	pSPIHandle->RxState = SPI_BUSY_IN_RX;

	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_RXNEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		pSPIHandle->pRxBuffer = NULL;
		pSPIHandle->RxLen = 0U;
		pSPIHandle->RxState = SPI_READY;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t SPI_Transfer(SPI_Handle_t *pSPIHandle, uint8_t *pTxBuffer, uint8_t *pRxBuffer, uint32_t Len)
{
	Status_t ret;

	if ((pSPIHandle == NULL) || !spi_instance_valid(pSPIHandle->pSPIx) ||
			(Len == 0U) || ((pTxBuffer == NULL) && (pRxBuffer == NULL)) ||
			!spi_frame_aligned(pSPIHandle, Len))
	{
		return STATUS_INVALID_PARAM;
	}

	if (pTxBuffer != NULL)
	{
		ret = SPI_SendDataIT(pSPIHandle, pTxBuffer, Len);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	if (pRxBuffer != NULL)
	{
		ret = SPI_ReceiveDataIT(pSPIHandle, pRxBuffer, Len);
		if (ret != STATUS_OK)
		{
			if (pTxBuffer != NULL)
			{
				(void)SPI_CloseTransmission(pSPIHandle);
			}
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t SPI_CloseTransmission(SPI_Handle_t *pSPIHandle)
{
	uint32_t primask;
	Status_t ret;

	if ((pSPIHandle == NULL) || !spi_instance_valid(pSPIHandle->pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_TXEIE, DISABLE);
	pSPIHandle->pTxBuffer = NULL;
	pSPIHandle->TxLen = 0U;
	pSPIHandle->TxState = SPI_READY;
	Driver_ExitCriticalSection(primask);

	return ret;
}

Status_t SPI_CloseReception(SPI_Handle_t *pSPIHandle)
{
	uint32_t primask;
	Status_t ret;

	if ((pSPIHandle == NULL) || !spi_instance_valid(pSPIHandle->pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeriEnable(&pSPIHandle->pSPIx->CR2, SPI_CR2_RXNEIE, DISABLE);
	pSPIHandle->pRxBuffer = NULL;
	pSPIHandle->RxLen = 0U;
	pSPIHandle->RxState = SPI_READY;
	Driver_ExitCriticalSection(primask);

	return ret;
}

Status_t SPI_DMAEnable(SPI_RegDef_t *pSPIx, uint8_t RxOrDi, uint8_t TxOrDi)
{
	Status_t ret;

	if (!spi_instance_valid(pSPIx) ||
			((RxOrDi != ENABLE) && (RxOrDi != DISABLE)) ||
			((TxOrDi != ENABLE) && (TxOrDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeriEnable(&pSPIx->CR2, SPI_CR2_RXDMAEN, RxOrDi);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pSPIx->CR2, SPI_CR2_TXDMAEN, TxOrDi);
	if (ret != STATUS_OK)
	{
		(void)PeriEnable(&pSPIx->CR2, SPI_CR2_RXDMAEN,
			(RxOrDi == ENABLE) ? DISABLE : ENABLE);
	}

	return ret;
}

Status_t SPI_SetCRCPolynomial(SPI_RegDef_t *pSPIx, uint32_t Polynomial)
{
	if (!spi_instance_valid(pSPIx) || (Polynomial > 0xFFFFU))
	{
		return STATUS_INVALID_PARAM;
	}

	pSPIx->CRCPR = Polynomial;
	return STATUS_OK;
}

Status_t SPI_CRCConfig(SPI_RegDef_t *pSPIx, uint8_t EnorDi, uint8_t NextFrameAsCRC)
{
	Status_t ret;

	if (!spi_instance_valid(pSPIx) ||
			((EnorDi != ENABLE) && (EnorDi != DISABLE)) ||
			((NextFrameAsCRC != ENABLE) && (NextFrameAsCRC != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeriEnable(&pSPIx->CR1, SPI_CR1_CRCEN, EnorDi);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeriEnable(&pSPIx->CR1, SPI_CR1_CRCNEXT, NextFrameAsCRC);
}

Status_t SPI_TIMode(SPI_RegDef_t *pSPIx, uint8_t EnorDi)
{
	if (!spi_instance_valid(pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pSPIx->CR2, SPI_CR2_FRF, EnorDi);
}

void SPI_IRQHandling(SPI_Handle_t *pHandle)
{
	uint32_t sr;
	uint32_t cr2;

	if ((pHandle == NULL) || !spi_instance_valid(pHandle->pSPIx))
	{
		return;
	}

	sr = pHandle->pSPIx->SR;
	cr2 = pHandle->pSPIx->CR2;

	if (((sr & SPI_TXE_FLAG) != 0U) && ((cr2 & (1U << SPI_CR2_TXEIE)) != 0U))
	{
		spi_txe_interrupt_handle(pHandle);
	}

	if (((sr & SPI_RXNE_FLAG) != 0U) && ((cr2 & (1U << SPI_CR2_RXNEIE)) != 0U))
	{
		spi_rxne_interrupt_handle(pHandle);
	}

	if (((sr & SPI_OVR_FLAG) != 0U) && ((cr2 & (1U << SPI_CR2_ERRIE)) != 0U))
	{
		spi_ovr_err_interrupt_handle(pHandle);
	}
}

__weak void SPI_ApplicationEventCallback(SPI_Handle_t *pSPIHandle, uint8_t AppEv)
{
	(void)pSPIHandle;
	(void)AppEv;
}

Status_t SPI_RegisterEventCallback(SPI_Handle_t *pSPIHandle, SPI_EventCallback_t pCallback,
	void *pUserContext)
{
	uint32_t primask;

	if ((pSPIHandle == NULL) || !spi_instance_valid(pSPIHandle->pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	pSPIHandle->EventCallback = pCallback;
	pSPIHandle->UserContext = (pCallback != NULL) ? pUserContext : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

Status_t SPI_ClearFlag(SPI_RegDef_t *pSPIx, uint32_t Flag)
{
	uint32_t writable;

	if (!spi_instance_valid(pSPIx) || (Flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	writable = Flag & ~SPI_OVR_FLAG;
	if (writable == 0U)
	{
		return STATUS_OK;
	}

	return ClearFlag(&pSPIx->SR, writable);
}

Status_t SPI_ClearOVRFlag(SPI_RegDef_t *pSPIx)
{
	if (!spi_instance_valid(pSPIx))
	{
		return STATUS_INVALID_PARAM;
	}

	(void)pSPIx->DR;
	(void)pSPIx->SR;
	return STATUS_OK;
}

/* @brief Handles TXE: moves the next frame to DR and closes at TxLen == 0. */
static void spi_txe_interrupt_handle(SPI_Handle_t *pSPIHandle)
{
	uint32_t width;

	if (pSPIHandle->TxLen == 0U)
	{
		(void)SPI_CloseTransmission(pSPIHandle);
		return;
	}

	width = spi_frame_bytes(pSPIHandle->pSPIx);
	spi_write_frame(pSPIHandle->pSPIx, pSPIHandle->pTxBuffer, width);
	pSPIHandle->pTxBuffer += width;
	pSPIHandle->TxLen -= width;

	if (pSPIHandle->TxLen == 0U)
	{
		(void)SPI_CloseTransmission(pSPIHandle);
		spi_notify(pSPIHandle, SPI_EVENT_TX_CMPLT);
	}
}

/* @brief Handles RXNE: reads DR into the RX buffer and closes at RxLen == 0. */
static void spi_rxne_interrupt_handle(SPI_Handle_t *pSPIHandle)
{
	uint32_t width;

	if (pSPIHandle->RxLen == 0U)
	{
		(void)SPI_CloseReception(pSPIHandle);
		return;
	}

	width = spi_frame_bytes(pSPIHandle->pSPIx);
	spi_read_frame(pSPIHandle->pSPIx, pSPIHandle->pRxBuffer, width);
	pSPIHandle->pRxBuffer += width;
	pSPIHandle->RxLen -= width;

	if (pSPIHandle->RxLen == 0U)
	{
		(void)SPI_CloseReception(pSPIHandle);
		spi_notify(pSPIHandle, SPI_EVENT_RX_CMPLT);
	}
}

/* @brief Handles OVR: clears the overrun flag and reports SPI_EVENT_OVR_ERR. */
static void spi_ovr_err_interrupt_handle(SPI_Handle_t *pSPIHandle)
{
	(void)SPI_ClearOVRFlag(pSPIHandle->pSPIx);
	spi_notify(pSPIHandle, SPI_EVENT_OVR_ERR);
}

/* @brief Returns one frame width in bytes (1 for DFF=0, 2 for DFF=1). */
static uint32_t spi_frame_bytes(SPI_RegDef_t *pSPIx)
{
	return ((pSPIx->CR1 & (1U << SPI_CR1_DFF)) != 0U) ? 2U : 1U;
}

/* @brief Loads one frame into DR. */
static void spi_write_frame(SPI_RegDef_t *pSPIx, const uint8_t *pBuffer, uint32_t Width)
{
	if (Width == 2U)
	{
		pSPIx->DR = (uint32_t)pBuffer[0] | ((uint32_t)pBuffer[1] << 8);
	}
	else
	{
		pSPIx->DR = *pBuffer;
	}
}

/* @brief Unpacks one frame from DR. */
static void spi_read_frame(SPI_RegDef_t *pSPIx, uint8_t *pBuffer, uint32_t Width)
{
	if (Width == 2U)
	{
		uint32_t frame = pSPIx->DR;

		pBuffer[0] = (uint8_t)frame;
		pBuffer[1] = (uint8_t)(frame >> 8);
	}
	else
	{
		*pBuffer = (uint8_t)pSPIx->DR;
	}
}

/* @brief Reports whether pSPIx names one of SPI1..SPI4. */
static bool spi_instance_valid(const SPI_RegDef_t *pSPIx)
{
	uint32_t i;

	if (pSPIx == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sSpiClockTable) / sizeof(sSpiClockTable[0])); i++)
	{
		if (pSPIx == (const SPI_RegDef_t *)sSpiClockTable[i].pPeriph)
		{
			return true;
		}
	}

	return false;
}

/* @brief True when Len fills whole 8- or 16-bit frames for the handle's DFF. */
static bool spi_frame_aligned(const SPI_Handle_t *pSPIHandle, uint32_t Len)
{
	if ((pSPIHandle->pSPIx->CR1 & (1U << SPI_CR1_DFF)) == 0U)
	{
		return true;
	}

	return ((Len % 2U) == 0U);
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void spi_notify(SPI_Handle_t *pSPIHandle, uint8_t AppEv)
{
	if (pSPIHandle->EventCallback != NULL)
	{
		pSPIHandle->EventCallback(pSPIHandle->UserContext, pSPIHandle, AppEv);
	}
	else
	{
		SPI_ApplicationEventCallback(pSPIHandle, AppEv);
	}
}
