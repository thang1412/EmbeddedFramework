/**
 * @file    stm32f446xx_spi_driver.c
 * @brief   STM32F446RE SPI driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_spi_driver.h"

#include <stdbool.h>

static void spi_txe_interrupt_handle(SPI_Handle_t *spi_handle);
static void spi_rxne_interrupt_handle(SPI_Handle_t *spi_handle);
static void spi_ovr_err_interrupt_handle(SPI_Handle_t *spi_handle);
static uint32_t spi_frame_bytes(SPI_RegDef_t *spi_regs);
static void spi_write_frame(SPI_RegDef_t *spi_regs, const uint8_t *buffer, uint32_t width);
static void spi_read_frame(SPI_RegDef_t *spi_regs, uint8_t *buffer, uint32_t width);
static bool spi_instance_valid(const SPI_RegDef_t *spi_regs);
static bool spi_frame_aligned(const SPI_Handle_t *spi_handle, uint32_t len);
static void spi_notify(SPI_Handle_t *spi_handle, uint8_t event);

/* One entry per instance: SPI1 and SPI4 hang on APB2, SPI2 and SPI3 on APB1 */

static const PeripheralClock_t sSpiClockTable[] =
{
	{ SPI1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_SPI1EN, RCC_APB2RSTR_SPI1RST },
	{ SPI2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_SPI2EN, RCC_APB1RSTR_SPI2RST },
	{ SPI3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_SPI3EN, RCC_APB1RSTR_SPI3RST },
	{ SPI4, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_SPI4EN, RCC_APB2RSTR_SPI4RST },
};

Status_t SPI_PeripheralClockControl(SPI_RegDef_t *spi_regs, uint8_t enable)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!spi_instance_valid(spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_CLOCK_CONTROL(sSpiClockTable, spi_regs, enable);
}

/* @brief Validates handle, port and every configuration field without touching hardware. */
static Status_t spi_validate_config(const SPI_Handle_t *spi_handle)
{
	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs) ||
			(spi_handle->config.device_mode > SPI_DEVICE_MODE_MASTER) ||
			(spi_handle->config.bus_config > SPI_BUS_CONFIG_SIMPLEX_RXONLY) ||
			(spi_handle->config.sclk_speed > SPI_SCLK_SPEED_DIV256) ||
			(spi_handle->config.data_frame_format > SPI_DFF_16BITS) ||
			(spi_handle->config.clock_polarity > SPI_CPOL_HIGH) ||
			(spi_handle->config.clock_phase > SPI_CPHA_HIGH) ||
			(spi_handle->config.software_slave_management > SPI_SSM_EN))
	{
		return STATUS_INVALID_PARAM;
	}

	return STATUS_OK;
}

/* @brief Applies the validated configuration after clock enable and BSY check. */
static Status_t spi_apply_config(SPI_Handle_t *spi_handle)
{
	uint32_t cr1 = 0U;
	Status_t ret;

	//1. Drop what a previous configuration and a previous session left behind: SPE, with which
	// BR, CPOL, CPHA and DFF cannot change at all, the buffers and the busy states of an
	// interrupted IT transfer (a still-busy tx_state would refuse every later SPI_SendDataIT),
	// plus I2SMOD, which would hand the register file of this driver to the I2S block
	ret = PeripheralEnable(&spi_handle->spi_regs->CR1, SPI_CR1_SPE, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	(void)SPI_CloseTransmission(spi_handle);
	(void)SPI_CloseReception(spi_handle);

	// CR2 as a whole and not only the TXEIE, RXNEIE and ERRIE of the transfer logic: RXDMAEN,
	// TXDMAEN, SSOE and FRF are configuration this driver never sets, and a leftover FRF = 1
	// (TI mode) or an armed DMA request would silently change what the new configuration does
	ret = ClearBits(&spi_handle->spi_regs->CR2, 0xFFFFFFFFU);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ClearBits(&spi_handle->spi_regs->I2SCFGR, (1U << SPI_I2SCFGR_I2SMOD));
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// SPI_ClearOVRFlag reads DR and then SR, which does double duty here: it clears OVR, which
	// SPI_IRQHandling would otherwise report as SPI_EVENT_OVR_ERR as soon as the application
	// arms ERRIE, and it discards the byte a previous session received but never read, which
	// the first SPI_ReceiveData of the new session would have returned
	(void)SPI_ClearOVRFlag(spi_handle->spi_regs);

	//2. Build the whole CR1 image from zero, so a bit a previous configuration left behind
	// (BIDIMODE, BIDIOE, RXONLY, LSBFIRST, CRCEN, CRCNEXT) cannot survive into this one. SPE
	// stays 0: the peripheral is enabled by SPI_PeripheralControl once the pins are ready.
	if (spi_handle->config.device_mode == SPI_DEVICE_MODE_MASTER)
	{
		cr1 |= (1U << SPI_CR1_MSTR);
	}

	if (spi_handle->config.bus_config == SPI_BUS_CONFIG_HD_RX)
	{
		// BIDIMODE = 1 with BIDIOE = 0: the single data line is an input
		cr1 |= (1U << SPI_CR1_BIDIMODE);
	}
	else if (spi_handle->config.bus_config == SPI_BUS_CONFIG_HD_TX)
	{
		// BIDIMODE = 1 with BIDIOE = 1: the single data line is an output
		cr1 |= (1U << SPI_CR1_BIDIMODE) | (1U << SPI_CR1_BIDIOE);
	}
	else if (spi_handle->config.bus_config == SPI_BUS_CONFIG_SIMPLEX_RXONLY)
	{
		// BIDIMODE = 0 with RXONLY = 1
		cr1 |= (1U << SPI_CR1_RXONLY);
	}

	//3. Serial clock speed, frame size, clock polarity and phase
	cr1 |= ((uint32_t)spi_handle->config.sclk_speed & 0x07) << SPI_CR1_BR;

	if (spi_handle->config.data_frame_format == SPI_DFF_16BITS)
	{
		cr1 |= (1U << SPI_CR1_DFF);
	}

	if (spi_handle->config.clock_polarity == SPI_CPOL_HIGH)
	{
		cr1 |= (1U << SPI_CR1_CPOL);
	}

	if (spi_handle->config.clock_phase == SPI_CPHA_HIGH)
	{
		cr1 |= (1U << SPI_CR1_CPHA);
	}

	//4. NSS management: SSM = 1 drives NSS from SSI. A master must keep the internal NSS high,
	// otherwise it detects a mode fault (MODF) and the hardware clears SPE; a slave is selected
	// by a low internal NSS, so SSI stays clear and the application drives SPI_SlaveSelect
	if (spi_handle->config.software_slave_management == SPI_SSM_EN)
	{
		cr1 |= (1U << SPI_CR1_SSM);

		if (spi_handle->config.device_mode == SPI_DEVICE_MODE_MASTER)
		{
			cr1 |= (1U << SPI_CR1_SSI);
		}
	}

	//5. One store, so the peripheral never runs on a half-built CR1 image
	spi_handle->spi_regs->CR1 = cr1;

	return STATUS_OK;
}

Status_t SPI_Init(SPI_Handle_t *spi_handle)
{
	Status_t ret;

	// input validation: nothing is configured on an invalid request. Every config field is
	// range-checked against its macro group, so an out-of-range value cannot silently become
	// a different configuration through the bit masks below
	ret = spi_validate_config(spi_handle);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// peripheral clock enable
	ret = SPI_PeripheralClockControl(spi_handle->spi_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// A frame that is still on the wire would be truncated by SPE going low, so the running
	// frame is drained first. BSY is already low while SPE = 0, so a fresh peripheral does not
	// wait here at all. The poll budget lives in SPI_TIMEOUT_LOOPS, so a bus that never
	// releases BSY reports instead of hanging the CPU
	ret = WaitForFlagReset(&spi_handle->spi_regs->SR, SPI_BUSY_FLAG, SPI_TIMEOUT_LOOPS);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return spi_apply_config(spi_handle);
}

Status_t SPI_TryInit(SPI_Handle_t *spi_handle)
{
	Status_t ret;

	ret = spi_validate_config(spi_handle);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = SPI_PeripheralClockControl(spi_handle->spi_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// non-blocking replacement for SPI_Init's drain: report BUSY without modifying registers
	if (SPI_GetFlagStatus(spi_handle->spi_regs, SPI_BUSY_FLAG) == (uint8_t)FLAG_SET)
	{
		return STATUS_BUSY;
	}

	return spi_apply_config(spi_handle);
}

Status_t SPI_DeInit(SPI_RegDef_t *spi_regs)
{
	if (!spi_instance_valid(spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_RESET(sSpiClockTable, spi_regs);
}

Status_t SPI_PeripheralControl(SPI_RegDef_t *spi_regs, uint8_t enable)
{
	if (!spi_instance_valid(spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&spi_regs->CR1, SPI_CR1_SPE, enable);
}

Status_t SPI_SSOEConfig(SPI_RegDef_t *spi_regs, uint8_t enable)
{
	if (!spi_instance_valid(spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&spi_regs->CR2, SPI_CR2_SSOE, enable);
}

Status_t SPI_SlaveSelect(SPI_RegDef_t *spi_regs, uint8_t enable)
{
	if (!spi_instance_valid(spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&spi_regs->CR1, SPI_CR1_SSI, enable);
}

Status_t SPI_SendData(SPI_RegDef_t *spi_regs, uint8_t *tx_buffer, uint32_t len)
{
	uint32_t width;

	if (!spi_instance_valid(spi_regs) || (tx_buffer == NULL) || (len == 0U) ||
			(((spi_regs->CR1 & (1U << SPI_CR1_DFF)) != 0U) && ((len % 2U) != 0U)))
	{
		return STATUS_INVALID_PARAM;
	}

	// DFF decides how many buffer bytes one DR store takes, and it cannot change mid-transfer
	width = spi_frame_bytes(spi_regs);

	while (len > 0U)
	{
		//1. wait until TXE is set; a peripheral that never empties DR reports instead of hanging
		Status_t ret = WaitForFlagSet(&spi_regs->SR, SPI_TXE_FLAG, SPI_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//2. hand the next 8- or 16-bit frame to DR
		spi_write_frame(spi_regs, tx_buffer, width);
		tx_buffer += width;
		len -= width;
	}

	return STATUS_OK;
}

Status_t SPI_ReceiveData(SPI_RegDef_t *spi_regs, uint8_t *rx_buffer, uint32_t len)
{
	uint32_t width;

	if (!spi_instance_valid(spi_regs) || (rx_buffer == NULL) || (len == 0U) ||
			(((spi_regs->CR1 & (1U << SPI_CR1_DFF)) != 0U) && ((len % 2U) != 0U)))
	{
		return STATUS_INVALID_PARAM;
	}

	width = spi_frame_bytes(spi_regs);

	while (len > 0U)
	{
		//1. wait until RXNE is set; without a clock the flag never comes, so the wait is bounded
		Status_t ret = WaitForFlagSet(&spi_regs->SR, SPI_RXNE_FLAG, SPI_TIMEOUT_LOOPS);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//2. unpack the frame from DR into the buffer
		spi_read_frame(spi_regs, rx_buffer, width);
		rx_buffer += width;
		len -= width;
	}

	return STATUS_OK;
}

uint8_t SPI_GetFlagStatus(SPI_RegDef_t *spi_regs, uint32_t flag)
{
	if (!spi_instance_valid(spi_regs) || (flag == 0U))
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&spi_regs->SR, flag);
}

Status_t SPI_TryWriteFrame(SPI_Handle_t *spi_handle, const uint8_t *data,
	uint32_t length, uint32_t *consumed)
{
	uint32_t width;

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs) ||
		(data == NULL) || (consumed == NULL) || (length == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = spi_frame_bytes(spi_handle->spi_regs);
	if (length < width)
	{
		return STATUS_INVALID_PARAM;
	}

	if (SPI_GetFlagStatus(spi_handle->spi_regs, SPI_TXE_FLAG) != (uint8_t)FLAG_SET)
	{
		return STATUS_BUSY;
	}

	spi_write_frame(spi_handle->spi_regs, data, width);
	*consumed = width;
	return STATUS_OK;
}

Status_t SPI_TryReadFrame(SPI_Handle_t *spi_handle, uint8_t *data,
	uint32_t capacity, uint32_t *received)
{
	uint32_t width;
	uint32_t sr;
	uint32_t i;
	uint8_t frame[2] = { 0U, 0U };

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs) ||
		(data == NULL) || (received == NULL) || (capacity == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	width = spi_frame_bytes(spi_handle->spi_regs);
	if (capacity < width)
	{
		return STATUS_INVALID_PARAM;
	}

	if (SPI_GetFlagStatus(spi_handle->spi_regs, SPI_RXNE_FLAG) != (uint8_t)FLAG_SET)
	{
		return STATUS_BUSY;
	}

	// snapshot SR before DR; DR read followed by SR read clears OVR, and local unpack keeps
	// caller data untouched when OVR is reported
	sr = spi_handle->spi_regs->SR;
	spi_read_frame(spi_handle->spi_regs, frame, width);
	(void)spi_handle->spi_regs->SR;
	if ((sr & SPI_OVR_FLAG) != 0U)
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

Status_t SPI_SendDataIT(SPI_Handle_t *spi_handle, uint8_t *tx_buffer, uint32_t len)
{
	uint32_t primask;
	Status_t ret;

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs) ||
			(tx_buffer == NULL) || (len == 0U) || !spi_frame_aligned(spi_handle, len))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (spi_handle->tx_state == SPI_BUSY_IN_TX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	spi_handle->tx_buffer = tx_buffer;
	spi_handle->tx_len = len;
	spi_handle->tx_state = SPI_BUSY_IN_TX;

	ret = PeripheralEnable(&spi_handle->spi_regs->CR2, SPI_CR2_TXEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		spi_handle->tx_buffer = NULL;
		spi_handle->tx_len = 0U;
		spi_handle->tx_state = SPI_READY;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t SPI_ReceiveDataIT(SPI_Handle_t *spi_handle, uint8_t *rx_buffer, uint32_t len)
{
	uint32_t primask;
	Status_t ret;

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs) ||
			(rx_buffer == NULL) || (len == 0U) || !spi_frame_aligned(spi_handle, len))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (spi_handle->rx_state == SPI_BUSY_IN_RX)
	{
		Driver_ExitCriticalSection(primask);
		return STATUS_BUSY;
	}

	spi_handle->rx_buffer = rx_buffer;
	spi_handle->rx_len = len;
	spi_handle->rx_state = SPI_BUSY_IN_RX;

	ret = PeripheralEnable(&spi_handle->spi_regs->CR2, SPI_CR2_RXNEIE, ENABLE);
	if (ret != STATUS_OK)
	{
		spi_handle->rx_buffer = NULL;
		spi_handle->rx_len = 0U;
		spi_handle->rx_state = SPI_READY;
	}

	Driver_ExitCriticalSection(primask);
	return ret;
}

Status_t SPI_Transfer(SPI_Handle_t *spi_handle, uint8_t *tx_buffer, uint8_t *rx_buffer, uint32_t len)
{
	Status_t ret;

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs) ||
			(len == 0U) || ((tx_buffer == NULL) && (rx_buffer == NULL)) ||
			!spi_frame_aligned(spi_handle, len))
	{
		return STATUS_INVALID_PARAM;
	}

	if (tx_buffer != NULL)
	{
		ret = SPI_SendDataIT(spi_handle, tx_buffer, len);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	if (rx_buffer != NULL)
	{
		ret = SPI_ReceiveDataIT(spi_handle, rx_buffer, len);
		if (ret != STATUS_OK)
		{
			if (tx_buffer != NULL)
			{
				(void)SPI_CloseTransmission(spi_handle);
			}
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t SPI_CloseTransmission(SPI_Handle_t *spi_handle)
{
	uint32_t primask;
	Status_t ret;

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeripheralEnable(&spi_handle->spi_regs->CR2, SPI_CR2_TXEIE, DISABLE);
	spi_handle->tx_buffer = NULL;
	spi_handle->tx_len = 0U;
	spi_handle->tx_state = SPI_READY;
	Driver_ExitCriticalSection(primask);

	return ret;
}

Status_t SPI_CloseReception(SPI_Handle_t *spi_handle)
{
	uint32_t primask;
	Status_t ret;

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	ret = PeripheralEnable(&spi_handle->spi_regs->CR2, SPI_CR2_RXNEIE, DISABLE);
	spi_handle->rx_buffer = NULL;
	spi_handle->rx_len = 0U;
	spi_handle->rx_state = SPI_READY;
	Driver_ExitCriticalSection(primask);

	return ret;
}

Status_t SPI_DMAEnable(SPI_RegDef_t *spi_regs, uint8_t rx_enable, uint8_t tx_enable)
{
	Status_t ret;

	if (!spi_instance_valid(spi_regs) ||
			((rx_enable != ENABLE) && (rx_enable != DISABLE)) ||
			((tx_enable != ENABLE) && (tx_enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeripheralEnable(&spi_regs->CR2, SPI_CR2_RXDMAEN, rx_enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&spi_regs->CR2, SPI_CR2_TXDMAEN, tx_enable);
	if (ret != STATUS_OK)
	{
		(void)PeripheralEnable(&spi_regs->CR2, SPI_CR2_RXDMAEN,
			(rx_enable == ENABLE) ? DISABLE : ENABLE);
	}

	return ret;
}

Status_t SPI_SetCRCPolynomial(SPI_RegDef_t *spi_regs, uint32_t polynomial)
{
	if (!spi_instance_valid(spi_regs) || (polynomial > 0xFFFFU))
	{
		return STATUS_INVALID_PARAM;
	}

	spi_regs->CRCPR = polynomial;
	return STATUS_OK;
}

Status_t SPI_CRCConfig(SPI_RegDef_t *spi_regs, uint8_t enable, uint8_t next_frame_as_crc)
{
	Status_t ret;

	if (!spi_instance_valid(spi_regs) ||
			((enable != ENABLE) && (enable != DISABLE)) ||
			((next_frame_as_crc != ENABLE) && (next_frame_as_crc != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeripheralEnable(&spi_regs->CR1, SPI_CR1_CRCEN, enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeripheralEnable(&spi_regs->CR1, SPI_CR1_CRCNEXT, next_frame_as_crc);
}

Status_t SPI_TIMode(SPI_RegDef_t *spi_regs, uint8_t enable)
{
	if (!spi_instance_valid(spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&spi_regs->CR2, SPI_CR2_FRF, enable);
}

void SPI_IRQHandling(SPI_Handle_t *handle)
{
	uint32_t sr;
	uint32_t cr2;

	if ((handle == NULL) || !spi_instance_valid(handle->spi_regs))
	{
		return;
	}

	sr = handle->spi_regs->SR;
	cr2 = handle->spi_regs->CR2;

	if (((sr & SPI_TXE_FLAG) != 0U) && ((cr2 & (1U << SPI_CR2_TXEIE)) != 0U))
	{
		spi_txe_interrupt_handle(handle);
	}

	if (((sr & SPI_RXNE_FLAG) != 0U) && ((cr2 & (1U << SPI_CR2_RXNEIE)) != 0U))
	{
		spi_rxne_interrupt_handle(handle);
	}

	if (((sr & SPI_OVR_FLAG) != 0U) && ((cr2 & (1U << SPI_CR2_ERRIE)) != 0U))
	{
		spi_ovr_err_interrupt_handle(handle);
	}
}

__weak void SPI_ApplicationEventCallback(SPI_Handle_t *spi_handle, uint8_t event)
{
	(void)spi_handle;
	(void)event;
}

Status_t SPI_RegisterEventCallback(SPI_Handle_t *spi_handle, SPI_EventCallback_t callback,
	void *user_context)
{
	uint32_t primask;

	if ((spi_handle == NULL) || !spi_instance_valid(spi_handle->spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	spi_handle->event_callback = callback;
	spi_handle->user_context = (callback != NULL) ? user_context : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

Status_t SPI_ClearFlag(SPI_RegDef_t *spi_regs, uint32_t flag)
{
	uint32_t writable;

	if (!spi_instance_valid(spi_regs) || (flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	writable = flag & ~SPI_OVR_FLAG;
	if (writable == 0U)
	{
		return STATUS_OK;
	}

	return ClearFlag(&spi_regs->SR, writable);
}

Status_t SPI_ClearOVRFlag(SPI_RegDef_t *spi_regs)
{
	if (!spi_instance_valid(spi_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	(void)spi_regs->DR;
	(void)spi_regs->SR;
	return STATUS_OK;
}

/* @brief Handles TXE: moves the next frame to DR and closes at tx_len == 0. */
static void spi_txe_interrupt_handle(SPI_Handle_t *spi_handle)
{
	uint32_t width;

	if (spi_handle->tx_len == 0U)
	{
		(void)SPI_CloseTransmission(spi_handle);
		return;
	}

	width = spi_frame_bytes(spi_handle->spi_regs);
	spi_write_frame(spi_handle->spi_regs, spi_handle->tx_buffer, width);
	spi_handle->tx_buffer += width;
	spi_handle->tx_len -= width;

	if (spi_handle->tx_len == 0U)
	{
		(void)SPI_CloseTransmission(spi_handle);
		spi_notify(spi_handle, SPI_EVENT_TX_CMPLT);
	}
}

/* @brief Handles RXNE: reads DR into the RX buffer and closes at rx_len == 0. */
static void spi_rxne_interrupt_handle(SPI_Handle_t *spi_handle)
{
	uint32_t width;

	if (spi_handle->rx_len == 0U)
	{
		(void)SPI_CloseReception(spi_handle);
		return;
	}

	width = spi_frame_bytes(spi_handle->spi_regs);
	spi_read_frame(spi_handle->spi_regs, spi_handle->rx_buffer, width);
	spi_handle->rx_buffer += width;
	spi_handle->rx_len -= width;

	if (spi_handle->rx_len == 0U)
	{
		(void)SPI_CloseReception(spi_handle);
		spi_notify(spi_handle, SPI_EVENT_RX_CMPLT);
	}
}

/* @brief Handles OVR: clears the overrun flag and reports SPI_EVENT_OVR_ERR. */
static void spi_ovr_err_interrupt_handle(SPI_Handle_t *spi_handle)
{
	(void)SPI_ClearOVRFlag(spi_handle->spi_regs);
	spi_notify(spi_handle, SPI_EVENT_OVR_ERR);
}

/* @brief Returns one frame width in bytes (1 for DFF=0, 2 for DFF=1). */
static uint32_t spi_frame_bytes(SPI_RegDef_t *spi_regs)
{
	return ((spi_regs->CR1 & (1U << SPI_CR1_DFF)) != 0U) ? 2U : 1U;
}

/* @brief Loads one frame into DR. */
static void spi_write_frame(SPI_RegDef_t *spi_regs, const uint8_t *buffer, uint32_t width)
{
	if (width == 2U)
	{
		spi_regs->DR = (uint32_t)buffer[0] | ((uint32_t)buffer[1] << 8);
	}
	else
	{
		spi_regs->DR = *buffer;
	}
}

/* @brief Unpacks one frame from DR. */
static void spi_read_frame(SPI_RegDef_t *spi_regs, uint8_t *buffer, uint32_t width)
{
	if (width == 2U)
	{
		uint32_t frame = spi_regs->DR;

		buffer[0] = (uint8_t)frame;
		buffer[1] = (uint8_t)(frame >> 8);
	}
	else
	{
		*buffer = (uint8_t)spi_regs->DR;
	}
}

/* @brief Reports whether spi_regs names one of SPI1..SPI4. */
static bool spi_instance_valid(const SPI_RegDef_t *spi_regs)
{
	uint32_t i;

	if (spi_regs == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sSpiClockTable) / sizeof(sSpiClockTable[0])); i++)
	{
		if (spi_regs == (const SPI_RegDef_t *)sSpiClockTable[i].peripheral)
		{
			return true;
		}
	}

	return false;
}

/* @brief True when len fills whole 8- or 16-bit frames for the handle's DFF. */
static bool spi_frame_aligned(const SPI_Handle_t *spi_handle, uint32_t len)
{
	if ((spi_handle->spi_regs->CR1 & (1U << SPI_CR1_DFF)) == 0U)
	{
		return true;
	}

	return ((len % 2U) == 0U);
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void spi_notify(SPI_Handle_t *spi_handle, uint8_t event)
{
	if (spi_handle->event_callback != NULL)
	{
		spi_handle->event_callback(spi_handle->user_context, spi_handle, event);
	}
	else
	{
		SPI_ApplicationEventCallback(spi_handle, event);
	}
}
