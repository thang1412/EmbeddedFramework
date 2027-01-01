/**
 * @file    test_i2c_driver.c
 * @brief   Host tests for STM32F446RE I2C driver validation paths.
 * @ingroup tests_unit
 *
 * Compiles the I2C driver and common driver with stubbed RCC helpers and
 * exercises invalid-instance/invalid-argument paths of the new non-blocking
 * primitives and existing init validation without touching peripheral memory.
 */

#include <stddef.h>
#include <stdint.h>

#include "stm32f446xx_i2c_driver.h"

static uint32_t sPclk1 = 42000000U;

uint32_t RCC_GetHCLKValue(void)
{
	return 16000000U;
}

uint32_t RCC_GetPCLK1Value(void)
{
	return sPclk1;
}

static void init_config(I2C_Config_t *config)
{
	config->scl_speed = I2C_SCL_SPEED_SM;
	config->device_address = 0x61U;
	config->ack_control = I2C_ACK_ENABLE;
	config->fm_duty_cycle = I2C_FM_DUTY_2;
	config->reserved = 0U;
}

static void init_handle(I2C_Handle_t *handle, I2C_RegDef_t *regs)
{
	handle->i2c_regs = regs;
	init_config(&handle->config);
	handle->tx_buffer = NULL;
	handle->rx_buffer = NULL;
	handle->tx_len = 0U;
	handle->rx_len = 0U;
	handle->tx_rx_state = I2C_READY;
	handle->dev_addr = 0U;
	handle->rx_size = 0U;
	handle->sr = I2C_DISABLE_SR;
	handle->event_callback = NULL;
	handle->user_context = NULL;
}

int main(void)
{
	I2C_Handle_t handle;
	I2C_Handle_t invalid_handle;
	I2C_RegDef_t invalid_regs;
	I2C_Config_t config;
	uint8_t value = 0x5AU;

	/* I2C_Init validation rejects bad handles/instances/config before MMIO. */
	if (I2C_Init(NULL) != STATUS_INVALID_PARAM)
	{
		return 1;
	}
	init_handle(&handle, NULL);
	if (I2C_Init(&handle) != STATUS_INVALID_PARAM)
	{
		return 2;
	}
	init_handle(&handle, &invalid_regs);
	if (I2C_Init(&handle) != STATUS_INVALID_PARAM)
	{
		return 3;
	}

	init_handle(&handle, I2C1);
	handle.config.scl_speed = 12345U;
	if (I2C_Init(&handle) != STATUS_INVALID_PARAM)
	{
		return 4;
	}
	init_handle(&handle, I2C1);
	handle.config.device_address = 0x80U;
	if (I2C_Init(&handle) != STATUS_INVALID_PARAM)
	{
		return 5;
	}
	init_handle(&handle, I2C1);
	handle.config.ack_control = 2U;
	if (I2C_Init(&handle) != STATUS_INVALID_PARAM)
	{
		return 6;
	}
	init_handle(&handle, I2C1);
	handle.config.fm_duty_cycle = 2U;
	if (I2C_Init(&handle) != STATUS_INVALID_PARAM)
	{
		return 7;
	}
	init_handle(&handle, I2C1);
	sPclk1 = 0U;
	if (I2C_Init(&handle) != STATUS_ERROR)
	{
		return 8;
	}
	sPclk1 = 42000000U;

	/* Invalid instance/flag arguments never read peripheral registers. */
	if (I2C_GetFlagStatus(NULL, I2C_FLAG_TXE) != (uint8_t)FLAG_RESET)
	{
		return 9;
	}
	if (I2C_GetFlagStatus(I2C1, 0U) != (uint8_t)FLAG_RESET)
	{
		return 10;
	}
	if (I2C_GetFlagStatus(&invalid_regs, I2C_FLAG_TXE) != (uint8_t)FLAG_RESET)
	{
		return 11;
	}

	/* START/ADDR/byte primitives validate before MMIO. */
	if (I2C_GenerateStartCondition(NULL) != STATUS_INVALID_PARAM)
	{
		return 12;
	}
	if (I2C_GenerateStartCondition(&invalid_regs) != STATUS_INVALID_PARAM)
	{
		return 13;
	}
	if (I2C_ClearAddrFlag(NULL) != STATUS_INVALID_PARAM)
	{
		return 14;
	}
	if (I2C_ClearAddrFlag(&invalid_regs) != STATUS_INVALID_PARAM)
	{
		return 15;
	}
	if (I2C_TryWriteByte(NULL, 0xA5U) != STATUS_INVALID_PARAM)
	{
		return 16;
	}
	if (I2C_TryWriteByte(&invalid_regs, 0xA5U) != STATUS_INVALID_PARAM)
	{
		return 17;
	}
	if (I2C_TryReadByte(NULL, &value) != STATUS_INVALID_PARAM)
	{
		return 18;
	}
	if (I2C_TryReadByte(&invalid_regs, &value) != STATUS_INVALID_PARAM)
	{
		return 19;
	}
	if (I2C_TryReadByte(I2C1, NULL) != STATUS_INVALID_PARAM)
	{
		return 20;
	}
	if (value != 0x5AU)
	{
		return 21;
	}

	/* Abort validation: NULL handle or invalid bound instance. */
	if (I2C_AbortMaster(NULL) != STATUS_INVALID_PARAM)
	{
		return 22;
	}
	init_handle(&invalid_handle, &invalid_regs);
	if (I2C_AbortMaster(&invalid_handle) != STATUS_INVALID_PARAM)
	{
		return 23;
	}
	init_handle(&invalid_handle, NULL);
	if (I2C_AbortMaster(&invalid_handle) != STATUS_INVALID_PARAM)
	{
		return 24;
	}

	/* Existing boundary validation remains safe. */
	if (I2C_GenerateStopCondition(NULL) != STATUS_INVALID_PARAM)
	{
		return 25;
	}
	if (I2C_IsBusBusy(NULL) != (uint8_t)FLAG_RESET)
	{
		return 26;
	}

	/* Non-hardware config prevalidation accepts representable configs. */
	if (I2C_ValidateConfig(NULL) != STATUS_INVALID_PARAM)
	{
		return 27;
	}
	init_config(&config);
	if (I2C_ValidateConfig(&config) != STATUS_OK)
	{
		return 28;
	}
	config.scl_speed = I2C_SCL_SPEED_FM2K;
	if (I2C_ValidateConfig(&config) != STATUS_OK)
	{
		return 29;
	}
	config.scl_speed = I2C_SCL_SPEED_FM4K;
	if (I2C_ValidateConfig(&config) != STATUS_OK)
	{
		return 30;
	}
	init_config(&config);
	config.scl_speed = 12345U;
	if (I2C_ValidateConfig(&config) != STATUS_INVALID_PARAM)
	{
		return 31;
	}
	init_config(&config);
	config.device_address = 0x80U;
	if (I2C_ValidateConfig(&config) != STATUS_INVALID_PARAM)
	{
		return 32;
	}
	init_config(&config);
	config.ack_control = 2U;
	if (I2C_ValidateConfig(&config) != STATUS_INVALID_PARAM)
	{
		return 33;
	}
	init_config(&config);
	config.fm_duty_cycle = 2U;
	if (I2C_ValidateConfig(&config) != STATUS_INVALID_PARAM)
	{
		return 34;
	}
	init_config(&config);
	sPclk1 = 0U;
	if (I2C_ValidateConfig(&config) != STATUS_ERROR)
	{
		return 35;
	}
	sPclk1 = 100000U;
	config.scl_speed = I2C_SCL_SPEED_FM4K;
	if (I2C_ValidateConfig(&config) != STATUS_INVALID_PARAM)
	{
		return 36;
	}
	sPclk1 = 0xFFFFFFFFU;
	init_config(&config);
	if (I2C_ValidateConfig(&config) != STATUS_INVALID_PARAM)
	{
		return 37;
	}
	sPclk1 = 42000000U;

	/* Address primitive rejects invalid arguments before MMIO. */
	if (I2C_SendAddress(NULL, 0x3CU, 0U) != STATUS_INVALID_PARAM)
	{
		return 38;
	}
	if (I2C_SendAddress(&invalid_regs, 0x3CU, 0U) != STATUS_INVALID_PARAM)
	{
		return 39;
	}
	if (I2C_SendAddress(I2C1, 0x80U, 0U) != STATUS_INVALID_PARAM)
	{
		return 40;
	}
	if (I2C_SendAddress(I2C1, 0x3CU, 2U) != STATUS_INVALID_PARAM)
	{
		return 41;
	}

	return 0;
}
