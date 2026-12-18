/**
 * @file    stm32f446xx_dma_driver.c
 * @brief   STM32F446RE DMA driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_dma_driver.h"

/* One entry per DMA instance: DMA1 on AHB1, DMA2 on AHB1 */

static const PeriClock_t DMA_ClockTable[] =
{
	{ DMA1, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_DMA1EN, RCC_AHB1RSTR_DMA1RST },
	{ DMA2, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_DMA2EN, RCC_AHB1RSTR_DMA2RST },
};

Status_t DMA_PeriClockControl(DMA_RegDef_t *pDMAx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pDMAx == NULL)
	{
		return STATUS_ERROR;
	}

	return PERIPH_CLOCK_CONTROL(DMA_ClockTable, pDMAx, EnorDi);
}

/* Which status register holds a given stream's flags: 0 = LISR, 1 = HISR */

static const uint8_t DMA_StreamISR[8] = { 0, 0, 0, 0, 1, 1, 1, 1 };

/* Flag bit positions inside LISR/HISR per stream */

static const uint32_t DMA_TCIF[8] = { DMA_FLAG_TCIF0, DMA_FLAG_TCIF1, DMA_FLAG_TCIF2, DMA_FLAG_TCIF3,
										DMA_FLAG_TCIF4, DMA_FLAG_TCIF5, DMA_FLAG_TCIF6, DMA_FLAG_TCIF7 };

static const uint32_t DMA_HTIF[8] = { DMA_FLAG_HTIF0, DMA_FLAG_HTIF1, DMA_FLAG_HTIF2, DMA_FLAG_HTIF3,
										DMA_FLAG_HTIF4, DMA_FLAG_HTIF5, DMA_FLAG_HTIF6, DMA_FLAG_HTIF7 };

static const uint32_t DMA_TEIF[8] = { DMA_FLAG_TEIF0, DMA_FLAG_TEIF1, DMA_FLAG_TEIF2, DMA_FLAG_TEIF3,
										DMA_FLAG_TEIF4, DMA_FLAG_TEIF5, DMA_FLAG_TEIF6, DMA_FLAG_TEIF7 };

static const uint32_t DMA_DMEIF[8] = { DMA_FLAG_DMEIF0, DMA_FLAG_DMEIF1, DMA_FLAG_DMEIF2, DMA_FLAG_DMEIF3,
										DMA_FLAG_DMEIF4, DMA_FLAG_DMEIF5, DMA_FLAG_DMEIF6, DMA_FLAG_DMEIF7 };

static const uint32_t DMA_FEIF[8] = { DMA_FLAG_FEIF0, DMA_FLAG_FEIF1, DMA_FLAG_FEIF2, DMA_FLAG_FEIF3,
										DMA_FLAG_FEIF4, DMA_FLAG_FEIF5, DMA_FLAG_FEIF6, DMA_FLAG_FEIF7 };

Status_t DMA_Init(DMA_Handle_t *pDMAHandle)
{
	if ((pDMAHandle == NULL) || (pDMAHandle->pDMAx == NULL) ||
		(pDMAHandle->pStream == NULL) || (pDMAHandle->StreamNumber > DMA_STREAM_7))
	{
		return STATUS_ERROR;
	}

	if (DMA_PeriClockControl(pDMAHandle->pDMAx, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return DMA_Config(pDMAHandle);
}

Status_t DMA_DeInit(DMA_Handle_t *pDMAHandle)
{
	if ((pDMAHandle == NULL) || (pDMAHandle->pDMAx == NULL) ||
		(pDMAHandle->pStream == NULL) || (pDMAHandle->StreamNumber > DMA_STREAM_7))
	{
		return STATUS_ERROR;
	}

	//1. disable and wait for the hardware is the bounded sequence DMA_Stop already owns, and it
	// clears the stream flags as well, so it is not repeated here

	if (DMA_Stop(pDMAHandle) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. every control and config register of the stream goes back to zero

	pDMAHandle->pStream->CR = 0;
	pDMAHandle->pStream->NDTR = 0;
	pDMAHandle->pStream->PAR = 0;
	pDMAHandle->pStream->M0AR = 0;
	pDMAHandle->pStream->M1AR = 0;
	pDMAHandle->pStream->FCR = 0;

	return STATUS_OK;
}

Status_t DMA_Config(DMA_Handle_t *pDMAHandle)
{
	const DMA_InitConfig_t *cfg;
	Status_t ret;
	DMA_StreamRegDef_t *pStream;

	if ((pDMAHandle == NULL) || (pDMAHandle->pStream == NULL) ||
		(pDMAHandle->StreamNumber > DMA_STREAM_7))
	{
		return STATUS_ERROR;
	}

	pStream = pDMAHandle->pStream;
	cfg = &pDMAHandle->DMA_InitConfig;

	// every field is range-checked against its macro group before a register is touched, so an
	// out-of-range value cannot silently select a different request or transfer width
	if ((cfg->DMA_Channel > DMA_CHANNEL_7) ||
		(cfg->DMA_PeripheralDataSize > DMA_PDATAALIGN_WORD) ||
		(cfg->DMA_MemoryDataSize > DMA_MDATAALIGN_WORD) ||
		(cfg->DMA_PeripheralInc > DMA_PINC_ENABLE) ||
		(cfg->DMA_MemoryInc > DMA_MINC_ENABLE) ||
		(cfg->DMA_Mode > DMA_CIRCULAR_ENABLE) ||
		(cfg->DMA_Priority > DMA_PRIORITY_VERY_HIGH) ||
		(cfg->DMA_FIFOMode > DMA_FIFO_ENABLE) ||
		(cfg->DMA_FIFOThreshold > DMA_FIFO_THRESHOLD_FULL) ||
		(cfg->DMA_DIR > DMA_DIR_MEM_TO_MEM) ||
		(cfg->DMA_PeripheralBurst > DMA_BURST_INCR16) ||
		(cfg->DMA_MemoryBurst > DMA_BURST_INCR16))
	{
		return STATUS_ERROR;
	}

	// memory-to-memory does not allow direct mode (FIFO off) or circular mode (RM0090)
	if ((cfg->DMA_DIR == DMA_DIR_MEM_TO_MEM) &&
		((cfg->DMA_FIFOMode == DMA_FIFO_DISABLE) || (cfg->DMA_Mode == DMA_CIRCULAR_ENABLE)))
	{
		return STATUS_ERROR;
	}

	// the stream carries the settings of the previous configuration until it is disabled, and a
	// half programmed stream would start with the wrong direction or sizes
	if ((pStream->CR & (1U << DMA_SxCR_EN)) != 0U)
	{
		return STATUS_ERROR;
	}

	//1. both images are cleared first: DBM, PFCTRL, EN and FEIE are bits no field write below
	// touches, and a leftover DBM would turn the new single-bank configuration into bank mode
	pStream->CR = 0;
	pStream->FCR = 0;

	//2. every SxCR setting is one field write: CHSEL, MBURST, PBURST, PL, PSIZE, MSIZE and DIR
	// are the multi-bit fields, CIRC, MINC and PINC are the single bits

	ret = ModifyField(&pStream->CR, DMA_SxCR_CHSEL, 3U, cfg->DMA_Channel);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pStream->CR, DMA_SxCR_MBURST, 2U, cfg->DMA_MemoryBurst);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pStream->CR, DMA_SxCR_PBURST, 2U, cfg->DMA_PeripheralBurst);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pStream->CR, DMA_SxCR_PL, 2U, cfg->DMA_Priority);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pStream->CR, DMA_SxCR_PSIZE, 2U, cfg->DMA_PeripheralDataSize);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pStream->CR, DMA_SxCR_MSIZE, 2U, cfg->DMA_MemoryDataSize);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pStream->CR, DMA_SxCR_DIR, 2U, cfg->DMA_DIR);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pStream->CR, DMA_SxCR_CIRC, (uint8_t)cfg->DMA_Mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pStream->CR, DMA_SxCR_MINC, (uint8_t)cfg->DMA_MemoryInc);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pStream->CR, DMA_SxCR_PINC, (uint8_t)cfg->DMA_PeripheralInc);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. the four serviced interrupt enables are independent bits, not a field

	ret = InsertBits(&pStream->CR, DMA_IT_TCIE | DMA_IT_HTIE | DMA_IT_TEIE | DMA_IT_DMEIE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//4. SxFCR holds the FIFO threshold in FTH and the FIFO mode in DMDIS

	ret = ModifyField(&pStream->FCR, DMA_SxFCR_FTH, 2U, cfg->DMA_FIFOThreshold);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pStream->FCR, DMA_SxFCR_DMDIS, (uint8_t)cfg->DMA_FIFOMode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//5. A FIFO error can only occur while the FIFO is enabled, so FEIE follows DMDIS
	return PeriEnable(&pStream->FCR, DMA_SxFCR_FEIE,
		(cfg->DMA_FIFOMode == DMA_FIFO_ENABLE) ? ENABLE : DISABLE);
}

Status_t DMA_Start(DMA_Handle_t *pDMAHandle, uint32_t SrcAddress, uint32_t DstAddress, uint32_t DataLength)
{
	if ((pDMAHandle == NULL) || (pDMAHandle->pStream == NULL) ||
		(pDMAHandle->StreamNumber > DMA_STREAM_7) || (DataLength == 0U))
	{
		return STATUS_ERROR;
	}

	DMA_StreamRegDef_t *pStream = pDMAHandle->pStream;

	// the addresses and the length can only be programmed while the stream is disabled
	if ((pStream->CR & (1U << DMA_SxCR_EN)) != 0U)
	{
		return STATUS_ERROR;
	}

	pStream->PAR = SrcAddress;
	pStream->M0AR = DstAddress;
	pStream->NDTR = DataLength;

	// a flag left over from the previous transfer would look like a completion of this one
	if (DMA_ClearFlag(pDMAHandle->pDMAx, (uint8_t)pDMAHandle->StreamNumber, DMA_FLAG_ALL) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// EN, the stream serves the request of its peripheral from here on
	return PeriEnable(&pStream->CR, DMA_SxCR_EN, ENABLE);
}

Status_t DMA_Stop(DMA_Handle_t *pDMAHandle)
{
	if ((pDMAHandle == NULL) || (pDMAHandle->pStream == NULL) ||
		(pDMAHandle->StreamNumber > DMA_STREAM_7))
	{
		return STATUS_ERROR;
	}

	// disable the stream, then wait for the hardware to acknowledge with a bounded budget
	if (PeriEnable(&pDMAHandle->pStream->CR, DMA_SxCR_EN, DISABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// the stream is off once the hardware drops EN, which it does after the transfer in flight
	if (WaitForFlagReset(&pDMAHandle->pStream->CR, (1U << DMA_SxCR_EN),
			DMA_STREAM_DISABLE_TIMEOUT_LOOPS) != STATUS_OK)
	{
		return STATUS_TIMEOUT;
	}

	return DMA_ClearFlag(pDMAHandle->pDMAx, (uint8_t)pDMAHandle->StreamNumber, DMA_FLAG_ALL);
}

Status_t DMA_PeripheralTransfer(DMA_Handle_t *pDMAHandle, uint32_t PeriphAddr, uint32_t MemAddr, uint32_t Length)
{
	// A peripheral transfer is the same three writes as DMA_Start, the argument names are the
	// only difference, so the body and its checks live in one place
	return DMA_Start(pDMAHandle, PeriphAddr, MemAddr, Length);
}

void DMA_IRQHandling(DMA_Handle_t *pDMAHandle)
{
	if ((pDMAHandle == NULL) || (pDMAHandle->pDMAx == NULL) ||
		(pDMAHandle->pStream == NULL) || (pDMAHandle->StreamNumber > DMA_STREAM_7))
	{
		return;
	}

	uint8_t isrIndex = DMA_StreamISR[pDMAHandle->StreamNumber];
	__vo uint32_t *pISR = (isrIndex == 0) ? &pDMAHandle->pDMAx->LISR : &pDMAHandle->pDMAx->HISR;

	// One snapshot of the status register, so the three tests below read the same instant and a
	// flag that goes up during the handler is serviced on the next interrupt
	uint32_t isr = *pISR;

	// half transfer
	if ((isr & DMA_HTIF[pDMAHandle->StreamNumber]) != 0U)
	{
		(void)DMA_ClearFlag(pDMAHandle->pDMAx, (uint8_t)pDMAHandle->StreamNumber,
			DMA_HTIF[pDMAHandle->StreamNumber]);
		DMA_TransferHalfCompleteCallback(pDMAHandle);
	}

	// transfer complete
	if ((isr & DMA_TCIF[pDMAHandle->StreamNumber]) != 0U)
	{
		(void)DMA_ClearFlag(pDMAHandle->pDMAx, (uint8_t)pDMAHandle->StreamNumber,
			DMA_TCIF[pDMAHandle->StreamNumber]);
		DMA_TransferCompleteCallback(pDMAHandle);
	}

	// transfer error
	if ((isr & DMA_TEIF[pDMAHandle->StreamNumber]) != 0U)
	{
		(void)DMA_ClearFlag(pDMAHandle->pDMAx, (uint8_t)pDMAHandle->StreamNumber,
			DMA_TEIF[pDMAHandle->StreamNumber]);
		DMA_TransferErrorCallback(pDMAHandle);
	}

	// direct-mode error
	if ((isr & DMA_DMEIF[pDMAHandle->StreamNumber]) != 0U)
	{
		(void)DMA_ClearFlag(pDMAHandle->pDMAx, (uint8_t)pDMAHandle->StreamNumber,
			DMA_DMEIF[pDMAHandle->StreamNumber]);
		DMA_TransferErrorCallback(pDMAHandle);
	}

	// FIFO error, armed only while the FIFO is enabled
	if ((isr & DMA_FEIF[pDMAHandle->StreamNumber]) != 0U)
	{
		(void)DMA_ClearFlag(pDMAHandle->pDMAx, (uint8_t)pDMAHandle->StreamNumber,
			DMA_FEIF[pDMAHandle->StreamNumber]);
		DMA_TransferErrorCallback(pDMAHandle);
	}
}

__weak void DMA_TransferCompleteCallback(DMA_Handle_t *pDMAHandle)
{
	(void)pDMAHandle;
}

__weak void DMA_TransferHalfCompleteCallback(DMA_Handle_t *pDMAHandle)
{
	(void)pDMAHandle;
}

__weak void DMA_TransferErrorCallback(DMA_Handle_t *pDMAHandle)
{
	(void)pDMAHandle;
}

uint8_t DMA_GetFlagStatus(DMA_RegDef_t *pDMAx, uint8_t StreamNumber, uint32_t Flag)
{
	__vo uint32_t *pISR;

	if ((pDMAx == NULL) || (StreamNumber > DMA_STREAM_7))
	{
		return (uint8_t)FLAG_RESET;
	}

	// streams 0-3 report in LISR, streams 4-7 in HISR
	pISR = (StreamNumber < 4U) ? &pDMAx->LISR : &pDMAx->HISR;

	return GetFlagStatus(pISR, Flag);
}

Status_t DMA_ClearFlag(DMA_RegDef_t *pDMAx, uint8_t StreamNumber, uint32_t Flag)
{
	__vo uint32_t *pIFCR;

	if ((pDMAx == NULL) || (StreamNumber > DMA_STREAM_7))
	{
		return STATUS_ERROR;
	}

	// LIFCR and HIFCR are rc_w1: the mask has to reach the register as a 1, which is InsertBits
	pIFCR = (StreamNumber < 4U) ? &pDMAx->LIFCR : &pDMAx->HIFCR;

	return InsertBits(pIFCR, Flag);
}
