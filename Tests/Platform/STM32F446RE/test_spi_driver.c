/**
 * @file    test_spi_driver.c
 * @brief   Host tests for STM32F446RE SPI driver validation paths.
 * @ingroup tests_unit
 */

#include <stdint.h>

#include "stm32f446xx_spi_driver.h"

uint32_t RCC_GetHCLKValue(void)
{
	return 16000000U;
}

uint32_t RCC_GetPCLK1Value(void)
{
	return 45000000U;
}

uint32_t RCC_GetPCLK2Value(void)
{
	return 90000000U;
}

static void init_handle(SPI_Handle_t *handle, SPI_RegDef_t *regs)
{
	handle->spi_regs = regs;
	handle->config.device_mode = SPI_DEVICE_MODE_MASTER;
	handle->config.bus_config = SPI_BUS_CONFIG_FD;
	handle->config.sclk_speed = SPI_SCLK_SPEED_DIV16;
	handle->config.data_frame_format = SPI_DFF_8BITS;
	handle->config.clock_polarity = SPI_CPOL_LOW;
	handle->config.clock_phase = SPI_CPHA_LOW;
	handle->config.software_slave_management = SPI_SSM_EN;
	handle->tx_buffer = NULL;
	handle->rx_buffer = NULL;
	handle->tx_len = 0U;
	handle->rx_len = 0U;
	handle->tx_state = SPI_READY;
	handle->rx_state = SPI_READY;
	handle->event_callback = NULL;
	handle->user_context = NULL;
}

int main(void)
{
	SPI_Handle_t handle;
	uint8_t data[4] = { 1U, 2U, 3U, 4U };
	uint32_t count = 0xDEADU;

	/* Invalid flags/ports return FLAG_RESET without touching hardware. */
	if (SPI_GetFlagStatus(NULL, SPI_TXE_FLAG) != (uint8_t)FLAG_RESET)
	{
		return 1;
	}
	if (SPI_GetFlagStatus(SPI1, 0U) != (uint8_t)FLAG_RESET)
	{
		return 2;
	}

	/* NULL/invalid configuration is rejected before clock/register access. */
	if (SPI_TryInit(NULL) != STATUS_INVALID_PARAM)
	{
		return 3;
	}
	init_handle(&handle, NULL);
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 4;
	}
	init_handle(&handle, SPI1);
	handle.config.device_mode = 9U;
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 5;
	}
	init_handle(&handle, SPI1);
	handle.config.bus_config = 9U;
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 6;
	}
	init_handle(&handle, SPI1);
	handle.config.sclk_speed = 9U;
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 7;
	}
	init_handle(&handle, SPI1);
	handle.config.data_frame_format = 9U;
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 8;
	}
	init_handle(&handle, SPI1);
	handle.config.clock_polarity = 9U;
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 9;
	}
	init_handle(&handle, SPI1);
	handle.config.clock_phase = 9U;
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 10;
	}
	init_handle(&handle, SPI1);
	handle.config.software_slave_management = 9U;
	if (SPI_TryInit(&handle) != STATUS_INVALID_PARAM)
	{
		return 11;
	}

	/* Non-blocking frame primitives reject invalid inputs before MMIO. */
	if (SPI_TryWriteFrame(NULL, data, sizeof(data), &count) != STATUS_INVALID_PARAM)
	{
		return 12;
	}
	init_handle(&handle, NULL);
	if (SPI_TryWriteFrame(&handle, data, sizeof(data), &count) != STATUS_INVALID_PARAM)
	{
		return 13;
	}
	init_handle(&handle, SPI1);
	if (SPI_TryWriteFrame(&handle, NULL, sizeof(data), &count) != STATUS_INVALID_PARAM)
	{
		return 14;
	}
	if (SPI_TryWriteFrame(&handle, data, sizeof(data), NULL) != STATUS_INVALID_PARAM)
	{
		return 15;
	}
	if (SPI_TryWriteFrame(&handle, data, 0U, &count) != STATUS_INVALID_PARAM)
	{
		return 16;
	}

	if (SPI_TryReadFrame(NULL, data, sizeof(data), &count) != STATUS_INVALID_PARAM)
	{
		return 17;
	}
	init_handle(&handle, NULL);
	if (SPI_TryReadFrame(&handle, data, sizeof(data), &count) != STATUS_INVALID_PARAM)
	{
		return 18;
	}
	init_handle(&handle, SPI1);
	if (SPI_TryReadFrame(&handle, NULL, sizeof(data), &count) != STATUS_INVALID_PARAM)
	{
		return 19;
	}
	if (SPI_TryReadFrame(&handle, data, sizeof(data), NULL) != STATUS_INVALID_PARAM)
	{
		return 20;
	}
	if (SPI_TryReadFrame(&handle, data, 0U, &count) != STATUS_INVALID_PARAM)
	{
		return 21;
	}
	if (count != 0xDEADU)
	{
		return 22;
	}

	return 0;
}
