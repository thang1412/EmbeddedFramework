/**
 * @file    stm32f446xx_dma_driver.c
 * @brief   STM32F446RE DMA driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_dma_driver.h"

#include <stdbool.h>

/* One entry per DMA instance: DMA1 on AHB1, DMA2 on AHB1 */

static const PeripheralClock_t sDmaClockTable[] =
{
	{ DMA1, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_DMA1EN, RCC_AHB1RSTR_DMA1RST },
	{ DMA2, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_DMA2EN, RCC_AHB1RSTR_DMA2RST },
};

static bool dma_instance_valid(const DMA_RegDef_t *dma_regs);
static bool dma_handle_valid(const DMA_Handle_t *dma_handle);
static uint32_t dma_stream_flag_mask(uint8_t stream_number);
static void dma_notify(DMA_Handle_t *dma_handle, uint8_t event);

Status_t DMA_PeripheralClockControl(DMA_RegDef_t *dma_regs, uint8_t enable)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!dma_instance_valid(dma_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_CLOCK_CONTROL(sDmaClockTable, dma_regs, enable);
}

/* Which status register holds a given stream's flags: 0 = LISR, 1 = HISR */

static const uint8_t sDmaStreamIsr[8] = { 0, 0, 0, 0, 1, 1, 1, 1 };

/* flag bit positions inside LISR/HISR per stream */

static const uint32_t sDmaTcFlags[8] = { DMA_FLAG_TCIF0, DMA_FLAG_TCIF1, DMA_FLAG_TCIF2, DMA_FLAG_TCIF3,
										DMA_FLAG_TCIF4, DMA_FLAG_TCIF5, DMA_FLAG_TCIF6, DMA_FLAG_TCIF7 };

static const uint32_t sDmaHtFlags[8] = { DMA_FLAG_HTIF0, DMA_FLAG_HTIF1, DMA_FLAG_HTIF2, DMA_FLAG_HTIF3,
										DMA_FLAG_HTIF4, DMA_FLAG_HTIF5, DMA_FLAG_HTIF6, DMA_FLAG_HTIF7 };

static const uint32_t sDmaTeFlags[8] = { DMA_FLAG_TEIF0, DMA_FLAG_TEIF1, DMA_FLAG_TEIF2, DMA_FLAG_TEIF3,
										DMA_FLAG_TEIF4, DMA_FLAG_TEIF5, DMA_FLAG_TEIF6, DMA_FLAG_TEIF7 };

static const uint32_t sDmaDmeFlags[8] = { DMA_FLAG_DMEIF0, DMA_FLAG_DMEIF1, DMA_FLAG_DMEIF2, DMA_FLAG_DMEIF3,
										DMA_FLAG_DMEIF4, DMA_FLAG_DMEIF5, DMA_FLAG_DMEIF6, DMA_FLAG_DMEIF7 };

static const uint32_t sDmaFeFlags[8] = { DMA_FLAG_FEIF0, DMA_FLAG_FEIF1, DMA_FLAG_FEIF2, DMA_FLAG_FEIF3,
										DMA_FLAG_FEIF4, DMA_FLAG_FEIF5, DMA_FLAG_FEIF6, DMA_FLAG_FEIF7 };

Status_t DMA_Init(DMA_Handle_t *dma_handle)
{
	if (!dma_handle_valid(dma_handle))
	{
		return STATUS_INVALID_PARAM;
	}

	Status_t ret = DMA_PeripheralClockControl(dma_handle->dma_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return DMA_Config(dma_handle);
}

Status_t DMA_DeInit(DMA_Handle_t *dma_handle)
{
	Status_t ret;

	if (!dma_handle_valid(dma_handle))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. disable and wait for the hardware is the bounded sequence DMA_Stop already owns, and it
	// clears the stream flags as well, so it is not repeated here
	ret = DMA_Stop(dma_handle);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. every control and config register of the stream goes back to zero

	dma_handle->stream->CR = 0;
	dma_handle->stream->NDTR = 0;
	dma_handle->stream->PAR = 0;
	dma_handle->stream->M0AR = 0;
	dma_handle->stream->M1AR = 0;
	dma_handle->stream->FCR = 0;

	return STATUS_OK;
}

Status_t DMA_Config(DMA_Handle_t *dma_handle)
{
	const DMA_Config_t *cfg;
	Status_t ret;
	DMA_StreamRegDef_t *stream;

	if (!dma_handle_valid(dma_handle))
	{
		return STATUS_INVALID_PARAM;
	}

	stream = dma_handle->stream;
	cfg = &dma_handle->config;

	// every field is range-checked against its macro group before a register is touched, so an
	// out-of-range value cannot silently select a different request or transfer width
	if ((cfg->channel > DMA_CHANNEL_7) ||
		(cfg->peripheral_data_size > DMA_PDATAALIGN_WORD) ||
		(cfg->memory_data_size > DMA_MDATAALIGN_WORD) ||
		(cfg->peripheral_inc > DMA_PINC_ENABLE) ||
		(cfg->memory_inc > DMA_MINC_ENABLE) ||
		(cfg->mode > DMA_CIRCULAR_ENABLE) ||
		(cfg->priority > DMA_PRIORITY_VERY_HIGH) ||
		(cfg->fifo_mode > DMA_FIFO_ENABLE) ||
		(cfg->fifo_threshold > DMA_FIFO_THRESHOLD_FULL) ||
		(cfg->direction > DMA_DIR_MEM_TO_MEM) ||
		(cfg->peripheral_burst > DMA_BURST_INCR16) ||
		(cfg->memory_burst > DMA_BURST_INCR16))
	{
		return STATUS_INVALID_PARAM;
	}

	// memory-to-memory does not allow direct mode (FIFO off) or circular mode (RM0090)
	if ((cfg->direction == DMA_DIR_MEM_TO_MEM) &&
		((cfg->fifo_mode == DMA_FIFO_DISABLE) || (cfg->mode == DMA_CIRCULAR_ENABLE)))
	{
		return STATUS_NOT_SUPPORTED;
	}

	// the stream carries the settings of the previous configuration until it is disabled, and a
	// half programmed stream would start with the wrong direction or sizes
	if ((stream->CR & (1U << DMA_SXCR_EN)) != 0U)
	{
		return STATUS_BUSY;
	}

	//1. both images are cleared first: DBM, PFCTRL, EN and FEIE are bits no field write below
	// touches, and a leftover DBM would turn the new single-bank configuration into bank mode
	stream->CR = 0;
	stream->FCR = 0;

	//2. every SxCR setting is one field write: CHSEL, MBURST, PBURST, PL, PSIZE, MSIZE and DIR
	// are the multi-bit fields, CIRC, MINC and PINC are the single bits

	ret = ModifyField(&stream->CR, DMA_SXCR_CHSEL, 3U, cfg->channel);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&stream->CR, DMA_SXCR_MBURST, 2U, cfg->memory_burst);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&stream->CR, DMA_SXCR_PBURST, 2U, cfg->peripheral_burst);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&stream->CR, DMA_SXCR_PL, 2U, cfg->priority);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&stream->CR, DMA_SXCR_PSIZE, 2U, cfg->peripheral_data_size);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&stream->CR, DMA_SXCR_MSIZE, 2U, cfg->memory_data_size);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&stream->CR, DMA_SXCR_DIR, 2U, cfg->direction);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&stream->CR, DMA_SXCR_CIRC, (uint8_t)cfg->mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&stream->CR, DMA_SXCR_MINC, (uint8_t)cfg->memory_inc);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&stream->CR, DMA_SXCR_PINC, (uint8_t)cfg->peripheral_inc);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. the four serviced interrupt enables are independent bits, not a field

	ret = InsertBits(&stream->CR, DMA_IT_TCIE | DMA_IT_HTIE | DMA_IT_TEIE | DMA_IT_DMEIE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//4. SxFCR holds the FIFO threshold in FTH and the FIFO mode in DMDIS

	ret = ModifyField(&stream->FCR, DMA_SXFCR_FTH, 2U, cfg->fifo_threshold);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&stream->FCR, DMA_SXFCR_DMDIS, (uint8_t)cfg->fifo_mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//5. A FIFO error can only occur while the FIFO is enabled, so FEIE follows DMDIS
	return PeripheralEnable(&stream->FCR, DMA_SXFCR_FEIE,
		(cfg->fifo_mode == DMA_FIFO_ENABLE) ? ENABLE : DISABLE);
}

Status_t DMA_Start(DMA_Handle_t *dma_handle, uint32_t src_address, uint32_t dst_address, uint32_t data_length)
{
	Status_t ret;
	DMA_StreamRegDef_t *stream;
	uint32_t dir;

	if (!dma_handle_valid(dma_handle) || (data_length == 0U) || (data_length > 0xFFFFU))
	{
		return STATUS_INVALID_PARAM;
	}

	stream = dma_handle->stream;
	dir = dma_handle->config.direction;

	// the addresses and the length can only be programmed while the stream is disabled
	if ((stream->CR & (1U << DMA_SXCR_EN)) != 0U)
	{
		return STATUS_BUSY;
	}

	// src_address/dst_address are logical source/destination pairs. Translate them
	// to the hardware roles: PAR is the peripheral side and M0AR the memory side;
	// for memory-to-memory, PAR holds the source and M0AR the destination.
	if (dir == DMA_DIR_PERIPH_TO_MEM)
	{
		stream->PAR = src_address;
		stream->M0AR = dst_address;
	}
	else if (dir == DMA_DIR_MEM_TO_PERIPH)
	{
		stream->PAR = dst_address;
		stream->M0AR = src_address;
	}
	else if (dir == DMA_DIR_MEM_TO_MEM)
	{
		stream->PAR = src_address;
		stream->M0AR = dst_address;
	}
	else
	{
		return STATUS_NOT_SUPPORTED;
	}

	stream->NDTR = data_length;

	// a flag left over from the previous transfer would look like a completion of this one
	ret = DMA_ClearFlag(dma_handle->dma_regs, (uint8_t)dma_handle->stream_number, DMA_FLAG_ALL);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// EN, the stream serves the request of its peripheral from here on
	return PeripheralEnable(&stream->CR, DMA_SXCR_EN, ENABLE);
}

Status_t DMA_Stop(DMA_Handle_t *dma_handle)
{
	Status_t ret;

	if (!dma_handle_valid(dma_handle))
	{
		return STATUS_INVALID_PARAM;
	}

	// disable the stream, then wait for the hardware to acknowledge with a bounded budget
	ret = PeripheralEnable(&dma_handle->stream->CR, DMA_SXCR_EN, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// the stream is off once the hardware drops EN, which it does after the transfer in flight
	ret = WaitForFlagReset(&dma_handle->stream->CR, (1U << DMA_SXCR_EN),
		DMA_STREAM_DISABLE_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return DMA_ClearFlag(dma_handle->dma_regs, (uint8_t)dma_handle->stream_number, DMA_FLAG_ALL);
}

Status_t DMA_PeripheralTransfer(DMA_Handle_t *dma_handle, uint32_t periph_addr, uint32_t mem_addr, uint32_t length)
{
	if (!dma_handle_valid(dma_handle))
	{
		return STATUS_INVALID_PARAM;
	}

	if (dma_handle->config.direction == DMA_DIR_PERIPH_TO_MEM)
	{
		return DMA_Start(dma_handle, periph_addr, mem_addr, length);
	}

	if (dma_handle->config.direction == DMA_DIR_MEM_TO_PERIPH)
	{
		return DMA_Start(dma_handle, mem_addr, periph_addr, length);
	}

	return STATUS_NOT_SUPPORTED;
}

void DMA_IRQHandling(DMA_Handle_t *dma_handle)
{
	if (!dma_handle_valid(dma_handle))
	{
		return;
	}

	uint8_t isr_index = sDmaStreamIsr[dma_handle->stream_number];
	__vo uint32_t *isr_reg = (isr_index == 0) ? &dma_handle->dma_regs->LISR : &dma_handle->dma_regs->HISR;

	// One snapshot of the status register, so the three tests below read the same instant and a
	// flag that goes up during the handler is serviced on the next interrupt
	uint32_t isr = *isr_reg;

	// half transfer
	if ((isr & sDmaHtFlags[dma_handle->stream_number]) != 0U)
	{
		(void)DMA_ClearFlag(dma_handle->dma_regs, (uint8_t)dma_handle->stream_number,
			sDmaHtFlags[dma_handle->stream_number]);
		dma_notify(dma_handle, DMA_EVENT_HALF_COMPLETE);
	}

	// transfer complete
	if ((isr & sDmaTcFlags[dma_handle->stream_number]) != 0U)
	{
		(void)DMA_ClearFlag(dma_handle->dma_regs, (uint8_t)dma_handle->stream_number,
			sDmaTcFlags[dma_handle->stream_number]);
		dma_notify(dma_handle, DMA_EVENT_COMPLETE);
	}

	// transfer error
	if ((isr & sDmaTeFlags[dma_handle->stream_number]) != 0U)
	{
		(void)DMA_ClearFlag(dma_handle->dma_regs, (uint8_t)dma_handle->stream_number,
			sDmaTeFlags[dma_handle->stream_number]);
		dma_notify(dma_handle, DMA_EVENT_ERROR);
	}

	// direct-mode error
	if ((isr & sDmaDmeFlags[dma_handle->stream_number]) != 0U)
	{
		(void)DMA_ClearFlag(dma_handle->dma_regs, (uint8_t)dma_handle->stream_number,
			sDmaDmeFlags[dma_handle->stream_number]);
		dma_notify(dma_handle, DMA_EVENT_ERROR);
	}

	// FIFO error, armed only while the FIFO is enabled
	if ((isr & sDmaFeFlags[dma_handle->stream_number]) != 0U)
	{
		(void)DMA_ClearFlag(dma_handle->dma_regs, (uint8_t)dma_handle->stream_number,
			sDmaFeFlags[dma_handle->stream_number]);
		dma_notify(dma_handle, DMA_EVENT_ERROR);
	}
}

__weak void DMA_TransferCompleteCallback(DMA_Handle_t *dma_handle)
{
	(void)dma_handle;
}

__weak void DMA_TransferHalfCompleteCallback(DMA_Handle_t *dma_handle)
{
	(void)dma_handle;
}

__weak void DMA_TransferErrorCallback(DMA_Handle_t *dma_handle)
{
	(void)dma_handle;
}

uint8_t DMA_GetFlagStatus(DMA_RegDef_t *dma_regs, uint8_t stream_number, uint32_t flag)
{
	__vo uint32_t *isr_reg;

	if (!dma_instance_valid(dma_regs) || (stream_number > DMA_STREAM_7))
	{
		return (uint8_t)FLAG_RESET;
	}

	// streams 0-3 report in LISR, streams 4-7 in HISR
	isr_reg = (stream_number < 4U) ? &dma_regs->LISR : &dma_regs->HISR;

	return GetFlagStatus(isr_reg, flag);
}

Status_t DMA_ClearFlag(DMA_RegDef_t *dma_regs, uint8_t stream_number, uint32_t flag)
{
	__vo uint32_t *ifcr_reg;
	uint32_t stream_mask;

	if (!dma_instance_valid(dma_regs) || (stream_number > DMA_STREAM_7))
	{
		return STATUS_INVALID_PARAM;
	}

	stream_mask = dma_stream_flag_mask(stream_number);
	if (flag == DMA_FLAG_ALL)
	{
		flag = stream_mask;
	}
	else if ((flag == 0U) || ((flag & ~stream_mask) != 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// LIFCR and HIFCR are rc_w1: the mask has to reach the register as a 1, which is InsertBits
	ifcr_reg = (stream_number < 4U) ? &dma_regs->LIFCR : &dma_regs->HIFCR;

	return InsertBits(ifcr_reg, flag);
}

/* @brief Reports whether dma_regs is one of the two STM32F446 DMA controllers. */
static bool dma_instance_valid(const DMA_RegDef_t *dma_regs)
{
	return (dma_regs == DMA1) || (dma_regs == DMA2);
}

/* @brief Validates a DMA handle, including that stream belongs to dma_regs at stream_number. */
static bool dma_handle_valid(const DMA_Handle_t *dma_handle)
{
	if ((dma_handle == NULL) || !dma_instance_valid(dma_handle->dma_regs) ||
			(dma_handle->stream == NULL) || (dma_handle->stream_number > DMA_STREAM_7))
	{
		return false;
	}

	return dma_handle->stream == &dma_handle->dma_regs->S[dma_handle->stream_number];
}

/* @brief Returns the combined flag bits of one stream inside LISR/HISR. */
static uint32_t dma_stream_flag_mask(uint8_t stream_number)
{
	return sDmaTcFlags[stream_number] | sDmaHtFlags[stream_number] | sDmaTeFlags[stream_number] |
		sDmaDmeFlags[stream_number] | sDmaFeFlags[stream_number];
}

/* @brief Dispatches one DMA event to the registered callback or the weak fallback. */
static void dma_notify(DMA_Handle_t *dma_handle, uint8_t event)
{
	if (dma_handle->callback != NULL)
	{
		dma_handle->callback(dma_handle->user_context, dma_handle, event);
	}
	else if (event == DMA_EVENT_COMPLETE)
	{
		DMA_TransferCompleteCallback(dma_handle);
	}
	else if (event == DMA_EVENT_HALF_COMPLETE)
	{
		DMA_TransferHalfCompleteCallback(dma_handle);
	}
	else
	{
		DMA_TransferErrorCallback(dma_handle);
	}
}

Status_t DMA_RegisterCallback(DMA_Handle_t *dma_handle, DMA_Callback_t callback,
	void *user_context)
{
	uint32_t primask;

	if (!dma_handle_valid(dma_handle))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	dma_handle->callback = callback;
	dma_handle->user_context = (callback != NULL) ? user_context : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}
