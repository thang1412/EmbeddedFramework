/**
 * @file    test_stm32f4_hal_i2c.c
 * @brief   Host tests for STM32F446RE I2C HAL backend logic with driver stubs.
 * @ingroup tests_unit
 *
 * Compiles the backend with stubbed I2C driver, critical-section, and
 * platform-time helper symbols. Exercises context/instance validation,
 * configuration mapping and rollback, write/read/write_read counts and
 * deadline polling, timeout-0 pre-start behavior, inactive-timebase failure,
 * NACK/error abort and reconfigure recovery, partial counts, and busy checks.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"

#include "stm32f4_hal_i2c.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_i2c_driver.h"

#define STUB_ERROR_FLAGS		(I2C_FLAG_BERR | I2C_FLAG_ARLO | I2C_FLAG_AF | \
								I2C_FLAG_OVR | I2C_FLAG_TIMEOUT)

typedef struct
{
	Status_t	clock_status;
	Status_t	validate_status;
	Status_t	init_status;
	Status_t	enable_status;
	Status_t	disable_status;
	Status_t	clear_flag_status;
	Status_t	ack_enable_status;
	Status_t	ack_disable_status;
	Status_t	stop_status;
	Status_t	start_status;
	Status_t	send_address_status;
	Status_t	abort_status;
	Status_t	read_status;
	Status_t	write_status;

	uint32_t	sr1;
	uint8_t		bus_busy;
	uint8_t		rx_ready;
	uint8_t		stop_clears_busy;
	uint8_t		nack_on_write;
	uint8_t		nack_on_read;
	uint8_t		auto_rx_ready;

	uint32_t	write_busy_after;
	uint32_t	write_error_after;
	uint32_t	read_limit;
	uint8_t		read_default;
	uint8_t		read_queue[32];
	uint32_t	read_queue_len;
	uint32_t	read_bytes;
	uint32_t	tx_count;
	uint8_t		tx_data[32];

	uint32_t	start_calls;
	uint32_t	address_calls;
	uint32_t	stop_calls;
	uint32_t	abort_calls;
	uint32_t	clear_addr_calls;
	uint32_t	ack_enable_calls;
	uint32_t	ack_disable_calls;
	uint32_t	write_calls;
	uint32_t	read_calls;
	uint32_t	clear_flag_calls;
	uint32_t	time_calls;
	uint32_t	clock_calls;
	uint32_t	init_calls;
	uint32_t	validate_calls;
	uint32_t	enable_calls;
	uint32_t	disable_calls;

	uint8_t			last_address;
	uint8_t			last_is_read;
	I2C_Config_t	last_driver_config;
	I2C_Config_t	last_init_config;
	FW_Status_t		time_status;
	uint32_t		now_ms;
	uint32_t		time_step_ms;
} stub_state_t;

static stub_state_t sStub;

static void stub_reset(void)
{
	memset(&sStub, 0, sizeof(sStub));
	sStub.clock_status = STATUS_OK;
	sStub.validate_status = STATUS_OK;
	sStub.init_status = STATUS_OK;
	sStub.enable_status = STATUS_OK;
	sStub.disable_status = STATUS_OK;
	sStub.clear_flag_status = STATUS_OK;
	sStub.ack_enable_status = STATUS_OK;
	sStub.ack_disable_status = STATUS_OK;
	sStub.stop_status = STATUS_OK;
	sStub.start_status = STATUS_OK;
	sStub.send_address_status = STATUS_OK;
	sStub.abort_status = STATUS_OK;
	sStub.read_status = STATUS_OK;
	sStub.write_status = STATUS_OK;
	sStub.stop_clears_busy = 1U;
	sStub.auto_rx_ready = 1U;
	sStub.read_default = 0xA5U;
	sStub.time_status = FW_STATUS_OK;
}

static void stub_begin_op(void)
{
	sStub.sr1 = 0U;
	sStub.bus_busy = 0U;
	sStub.rx_ready = 0U;
	sStub.stop_clears_busy = 1U;
	sStub.nack_on_write = 0U;
	sStub.nack_on_read = 0U;
	sStub.auto_rx_ready = 1U;
	sStub.write_busy_after = 0U;
	sStub.write_error_after = 0U;
	sStub.read_limit = 0U;
	sStub.read_default = 0xA5U;
	sStub.read_queue_len = 0U;
	sStub.read_bytes = 0U;
	sStub.tx_count = 0U;
	sStub.start_calls = 0U;
	sStub.address_calls = 0U;
	sStub.stop_calls = 0U;
	sStub.abort_calls = 0U;
	sStub.clear_addr_calls = 0U;
	sStub.ack_enable_calls = 0U;
	sStub.ack_disable_calls = 0U;
	sStub.write_calls = 0U;
	sStub.read_calls = 0U;
	sStub.clear_flag_calls = 0U;
	sStub.time_calls = 0U;
	sStub.stop_status = STATUS_OK;
	sStub.start_status = STATUS_OK;
	sStub.send_address_status = STATUS_OK;
	sStub.abort_status = STATUS_OK;
	sStub.ack_enable_status = STATUS_OK;
	sStub.ack_disable_status = STATUS_OK;
	sStub.read_status = STATUS_OK;
	sStub.write_status = STATUS_OK;
	sStub.time_status = FW_STATUS_OK;
	sStub.now_ms = 0U;
	sStub.time_step_ms = 0U;
}

uint32_t Driver_EnterCriticalSection(void)
{
	return 0U;
}

void Driver_ExitCriticalSection(uint32_t primask)
{
	(void)primask;
}

FW_Status_t STM32F4_OsTime_GetActiveMs(uint32_t *now_ms)
{
	FW_Status_t status;

	sStub.time_calls++;
	status = sStub.time_status;
	if ((status == FW_STATUS_OK) && (now_ms != NULL))
	{
		*now_ms = sStub.now_ms;
		sStub.now_ms += sStub.time_step_ms;
	}
	return status;
}

Status_t I2C_PeripheralClockControl(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	(void)i2c_regs;
	(void)enable;
	sStub.clock_calls++;
	return sStub.clock_status;
}

Status_t I2C_ValidateConfig(const I2C_Config_t *config)
{
	sStub.validate_calls++;
	if (config != NULL)
	{
		sStub.last_driver_config = *config;
	}
	return sStub.validate_status;
}

Status_t I2C_Init(I2C_Handle_t *i2c_handle)
{
	sStub.init_calls++;
	if (i2c_handle != NULL)
	{
		sStub.last_init_config = i2c_handle->config;
	}
	return sStub.init_status;
}

Status_t I2C_PeripheralControl(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	(void)i2c_regs;
	if (enable == ENABLE)
	{
		sStub.enable_calls++;
		return sStub.enable_status;
	}
	sStub.disable_calls++;
	return sStub.disable_status;
}

Status_t I2C_ManageAcking(I2C_RegDef_t *i2c_regs, uint8_t enable)
{
	(void)i2c_regs;
	if (enable == I2C_ACK_ENABLE)
	{
		sStub.ack_enable_calls++;
		return sStub.ack_enable_status;
	}
	sStub.ack_disable_calls++;
	return sStub.ack_disable_status;
}

Status_t I2C_GenerateStopCondition(I2C_RegDef_t *i2c_regs)
{
	(void)i2c_regs;
	sStub.stop_calls++;
	if (sStub.stop_status != STATUS_OK)
	{
		return sStub.stop_status;
	}
	if (sStub.stop_clears_busy != 0U)
	{
		sStub.bus_busy = 0U;
	}
	return STATUS_OK;
}

Status_t I2C_GenerateStartCondition(I2C_RegDef_t *i2c_regs)
{
	(void)i2c_regs;
	sStub.start_calls++;
	if (sStub.start_status != STATUS_OK)
	{
		return sStub.start_status;
	}
	sStub.sr1 |= I2C_FLAG_SB;
	sStub.bus_busy = 1U;
	return STATUS_OK;
}

Status_t I2C_SendAddress(I2C_RegDef_t *i2c_regs, uint8_t slave_addr, uint8_t is_read)
{
	(void)i2c_regs;
	sStub.address_calls++;
	sStub.last_address = slave_addr;
	sStub.last_is_read = is_read;
	if (sStub.send_address_status != STATUS_OK)
	{
		return sStub.send_address_status;
	}
	sStub.sr1 &= ~I2C_FLAG_SB;
	if (((is_read == 0U) && (sStub.nack_on_write != 0U)) ||
		((is_read != 0U) && (sStub.nack_on_read != 0U)))
	{
		sStub.sr1 |= I2C_FLAG_AF;
		return STATUS_OK;
	}
	sStub.sr1 |= I2C_FLAG_ADDR | I2C_FLAG_TXE;
	if ((is_read != 0U) && (sStub.auto_rx_ready != 0U))
	{
		sStub.rx_ready = 1U;
	}
	return STATUS_OK;
}

Status_t I2C_ClearAddrFlag(I2C_RegDef_t *i2c_regs)
{
	(void)i2c_regs;
	sStub.clear_addr_calls++;
	sStub.sr1 &= ~I2C_FLAG_ADDR;
	return STATUS_OK;
}

Status_t I2C_TryWriteByte(I2C_RegDef_t *i2c_regs, uint8_t data)
{
	(void)i2c_regs;
	sStub.write_calls++;
	if ((sStub.write_error_after != 0U) &&
		(sStub.tx_count >= sStub.write_error_after))
	{
		return STATUS_ERROR;
	}
	if ((sStub.write_busy_after != 0U) &&
		(sStub.tx_count >= sStub.write_busy_after))
	{
		return STATUS_BUSY;
	}
	if ((sStub.sr1 & I2C_FLAG_TXE) == 0U)
	{
		return STATUS_BUSY;
	}
	if (sStub.tx_count < (uint32_t)sizeof(sStub.tx_data))
	{
		sStub.tx_data[sStub.tx_count] = data;
	}
	sStub.tx_count++;
	sStub.sr1 |= I2C_FLAG_BTF;
	return STATUS_OK;
}

Status_t I2C_TryReadByte(I2C_RegDef_t *i2c_regs, uint8_t *data)
{
	uint32_t idx;

	(void)i2c_regs;
	sStub.read_calls++;
	if ((sStub.rx_ready == 0U) ||
		((sStub.read_limit != 0U) && (sStub.read_bytes >= sStub.read_limit)))
	{
		return STATUS_BUSY;
	}
	if ((sStub.sr1 & STUB_ERROR_FLAGS) != 0U)
	{
		return STATUS_ERROR;
	}
	idx = sStub.read_bytes;
	if (idx < sStub.read_queue_len)
	{
		*data = sStub.read_queue[idx];
	}
	else
	{
		*data = sStub.read_default;
	}
	sStub.read_bytes++;
	return STATUS_OK;
}

Status_t I2C_AbortMaster(I2C_Handle_t *i2c_handle)
{
	(void)i2c_handle;
	sStub.abort_calls++;
	sStub.sr1 &= ~STUB_ERROR_FLAGS;
	if (sStub.stop_clears_busy != 0U)
	{
		sStub.bus_busy = 0U;
		sStub.rx_ready = 0U;
	}
	return sStub.abort_status;
}

Status_t I2C_ClearFlag(I2C_RegDef_t *i2c_regs, uint32_t flag)
{
	(void)i2c_regs;
	sStub.clear_flag_calls++;
	if (sStub.clear_flag_status != STATUS_OK)
	{
		return sStub.clear_flag_status;
	}
	sStub.sr1 &= ~flag;
	return STATUS_OK;
}

uint8_t I2C_GetFlagStatus(I2C_RegDef_t *i2c_regs, uint32_t flag)
{
	(void)i2c_regs;
	if (flag == 0U)
	{
		return (uint8_t)FLAG_RESET;
	}
	if (flag == I2C_FLAG_RXNE)
	{
		if ((sStub.rx_ready != 0U) &&
			((sStub.read_limit == 0U) || (sStub.read_bytes < sStub.read_limit)))
		{
			return (uint8_t)FLAG_SET;
		}
		return (uint8_t)FLAG_RESET;
	}
	if ((sStub.sr1 & flag) != 0U)
	{
		return (uint8_t)FLAG_SET;
	}
	return (uint8_t)FLAG_RESET;
}

uint8_t I2C_IsBusBusy(I2C_RegDef_t *i2c_regs)
{
	(void)i2c_regs;
	if (sStub.bus_busy != 0U)
	{
		return (uint8_t)FLAG_SET;
	}
	return (uint8_t)FLAG_RESET;
}

static HAL_I2C_Config_t make_config_speed(uint32_t clock_hz)
{
	HAL_I2C_Config_t config =
	{
		.clock_hz = clock_hz,
		.role = HAL_I2C_ROLE_MASTER,
		.addressing = HAL_I2C_ADDRESSING_7BIT,
	};

	return config;
}

static FW_Status_t setup_ready(STM32F4_I2C_Context_t *ctx,
	HAL_I2C_Handle_t *handle,
	const HAL_I2C_Config_t *config)
{
	stub_reset();
	if (STM32F4_I2C_ContextInit(ctx, STM32F4_I2C_INSTANCE_I2C2) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	handle->ops = &STM32F4_I2C_Ops;
	handle->context = ctx;
	if (HAL_I2C_Init(handle) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	if (HAL_I2C_Configure(handle, config) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	stub_begin_op();
	return FW_STATUS_OK;
}

static int test_context_init_and_init_lifecycle(void)
{
	STM32F4_I2C_Context_t ctx;
	HAL_I2C_Handle_t handle;
	FW_Status_t st;

	if (STM32F4_I2C_ContextInit(NULL, STM32F4_I2C_INSTANCE_I2C1) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 1;
	}
	if (STM32F4_I2C_ContextInit(&ctx, STM32F4_I2C_INSTANCE_COUNT) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (STM32F4_I2C_ContextInit(&ctx, STM32F4_I2C_INSTANCE_I2C2) != FW_STATUS_OK)
	{
		return 3;
	}
	if ((ctx.i2c_handle.i2c_regs != I2C2) ||
		(ctx.instance != STM32F4_I2C_INSTANCE_I2C2) ||
		ctx.is_initialized || ctx.is_configured || ctx.is_busy)
	{
		return 4;
	}

	stub_reset();
	handle.ops = &STM32F4_I2C_Ops;
	handle.context = &ctx;
	if (HAL_I2C_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	if (STM32F4_I2C_Ops.init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	ctx.i2c_handle.i2c_regs = I2C1;
	if (STM32F4_I2C_Ops.init(&ctx) != FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	ctx.i2c_handle.i2c_regs = I2C2;

	sStub.clock_status = STATUS_ERROR;
	st = HAL_I2C_Init(&handle);
	if ((st != FW_STATUS_ERROR) || ctx.is_initialized || ctx.is_busy)
	{
		return 8;
	}
	sStub.clock_status = STATUS_OK;
	if (HAL_I2C_Init(&handle) != FW_STATUS_OK)
	{
		return 9;
	}
	if (!ctx.is_initialized)
	{
		return 10;
	}
	if (HAL_I2C_Init(&handle) != FW_STATUS_BUSY)
	{
		return 11;
	}
	if (sStub.clock_calls != 2U)
	{
		return 12;
	}
	return 0;
}

static int test_configure_mapping_and_rollback(void)
{
	STM32F4_I2C_Context_t ctx;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config_speed(100000U);
	I2C_Config_t old_config;
	FW_Status_t st;
	uint32_t init_before;
	uint32_t enable_before;
	uint32_t disable_before;

	stub_reset();
	if (STM32F4_I2C_ContextInit(&ctx, STM32F4_I2C_INSTANCE_I2C2) != FW_STATUS_OK)
	{
		return 1;
	}
	handle.ops = &STM32F4_I2C_Ops;
	handle.context = &ctx;
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_ERROR)
	{
		return 2;
	}
	if (HAL_I2C_Init(&handle) != FW_STATUS_OK)
	{
		return 3;
	}
	if (HAL_I2C_Configure(&handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}

	config = make_config_speed(0U);
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	config = make_config_speed(100000U);
	config.role = (HAL_I2C_Role_t)7;
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	config = make_config_speed(100000U);
	config.addressing = (HAL_I2C_Addressing_t)7;
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	config = make_config_speed(99999U);
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	if ((sStub.validate_calls != 0U) || (sStub.init_calls != 0U))
	{
		return 9;
	}

	sStub.validate_status = STATUS_INVALID_PARAM;
	config = make_config_speed(100000U);
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	sStub.validate_status = STATUS_ERROR;
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_ERROR)
	{
		return 11;
	}
	sStub.validate_status = STATUS_OK;
	if ((sStub.init_calls != 0U) || ctx.is_configured)
	{
		return 12;
	}

	/* Highest supported speed <= request: 100/200/400 kHz. */
	config = make_config_speed(100000U);
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 13;
	}
	if ((sStub.last_init_config.scl_speed != I2C_SCL_SPEED_SM) ||
		(sStub.last_init_config.ack_control != I2C_ACK_ENABLE) ||
		(sStub.last_init_config.fm_duty_cycle != I2C_FM_DUTY_2) ||
		(sStub.last_init_config.device_address != 0U))
	{
		return 14;
	}
	config = make_config_speed(150000U);
	if ((HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK) ||
		(sStub.last_init_config.scl_speed != I2C_SCL_SPEED_SM))
	{
		return 15;
	}
	config = make_config_speed(200000U);
	if ((HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK) ||
		(sStub.last_init_config.scl_speed != I2C_SCL_SPEED_FM2K))
	{
		return 16;
	}
	config = make_config_speed(399999U);
	if ((HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK) ||
		(sStub.last_init_config.scl_speed != I2C_SCL_SPEED_FM2K))
	{
		return 17;
	}
	config = make_config_speed(400000U);
	if ((HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK) ||
		(sStub.last_init_config.scl_speed != I2C_SCL_SPEED_FM4K))
	{
		return 18;
	}
	config = make_config_speed(800000U);
	if ((HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK) ||
		(sStub.last_init_config.scl_speed != I2C_SCL_SPEED_FM4K) ||
		!ctx.is_configured ||
		(sStub.ack_enable_calls < 1U))
	{
		return 19;
	}

	old_config = ctx.i2c_handle.config;
	init_before = sStub.init_calls;
	enable_before = sStub.enable_calls;
	disable_before = sStub.disable_calls;

	/* Prevalidate failure keeps old config and touches nothing. */
	config = make_config_speed(50000U);
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 20;
	}
	if (!ctx.is_configured ||
		(ctx.i2c_handle.config.scl_speed != old_config.scl_speed) ||
		(sStub.init_calls != init_before))
	{
		return 21;
	}
	sStub.validate_status = STATUS_ERROR;
	config = make_config_speed(100000U);
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_ERROR)
	{
		return 22;
	}
	sStub.validate_status = STATUS_OK;
	if (!ctx.is_configured ||
		(ctx.i2c_handle.config.scl_speed != old_config.scl_speed) ||
		(sStub.init_calls != init_before))
	{
		return 23;
	}

	/* Bus busy or busy context keeps old config. */
	sStub.bus_busy = 1U;
	config = make_config_speed(100000U);
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_BUSY)
	{
		return 24;
	}
	sStub.bus_busy = 0U;
	if (!ctx.is_configured ||
		(ctx.i2c_handle.config.scl_speed != old_config.scl_speed) ||
		(sStub.init_calls != init_before) || ctx.is_busy)
	{
		return 25;
	}
	ctx.is_busy = true;
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_BUSY)
	{
		return 26;
	}
	ctx.is_busy = false;
	if (!ctx.is_configured ||
		(ctx.i2c_handle.config.scl_speed != old_config.scl_speed))
	{
		return 27;
	}

	/* Apply-stage failures disable and leave unconfigured, retryable. */
	enable_before = sStub.enable_calls;
	disable_before = sStub.disable_calls;
	sStub.init_status = STATUS_ERROR;
	st = HAL_I2C_Configure(&handle, &config);
	if ((st != FW_STATUS_ERROR) || ctx.is_configured || ctx.is_busy ||
		(sStub.disable_calls != disable_before + 1U))
	{
		return 28;
	}
	sStub.init_status = STATUS_OK;
	sStub.clear_flag_status = STATUS_ERROR;
	st = HAL_I2C_Configure(&handle, &config);
	if ((st != FW_STATUS_ERROR) || ctx.is_configured ||
		(sStub.disable_calls != disable_before + 2U))
	{
		return 29;
	}
	sStub.clear_flag_status = STATUS_OK;
	sStub.enable_status = STATUS_BUSY;
	st = HAL_I2C_Configure(&handle, &config);
	if ((st != FW_STATUS_BUSY) || ctx.is_configured ||
		(sStub.disable_calls != disable_before + 3U))
	{
		return 30;
	}
	sStub.enable_status = STATUS_OK;
	sStub.ack_enable_status = STATUS_ERROR;
	st = HAL_I2C_Configure(&handle, &config);
	if ((st != FW_STATUS_ERROR) || ctx.is_configured ||
		(sStub.disable_calls != disable_before + 4U))
	{
		return 31;
	}
	sStub.ack_enable_status = STATUS_OK;
	if ((HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK) ||
		!ctx.is_configured)
	{
		return 32;
	}
	enable_before = sStub.enable_calls;
	(void)enable_before;
	return 0;
}

static int test_write_paths(void)
{
	STM32F4_I2C_Context_t ctx;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config_speed(100000U);
	uint8_t data[3] = { 0x11U, 0x22U, 0x33U };
	size_t count;
	FW_Status_t st;

	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 100U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(data)))
	{
		return 2;
	}
	if ((sStub.start_calls != 1U) || (sStub.address_calls != 1U) ||
		(sStub.last_address != 0x3CU) || (sStub.last_is_read != 0U) ||
		(sStub.tx_count != 3U) || (sStub.tx_data[0] != 0x11U) ||
		(sStub.tx_data[1] != 0x22U) || (sStub.tx_data[2] != 0x33U) ||
		(sStub.stop_calls != 1U) || (sStub.abort_calls != 0U) ||
		!ctx.is_configured || ctx.is_busy)
	{
		return 3;
	}

	/* Zero-length write is a no-op even with NULL data. */
	stub_begin_op();
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, NULL, 0U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U) || (sStub.start_calls != 0U) ||
		(sStub.tx_count != 0U) || !ctx.is_configured)
	{
		return 4;
	}

	/* timeout_ms == 0 is a pre-start TIMEOUT with count 0, config stays active. */
	stub_begin_op();
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) ||
		(sStub.start_calls != 0U) || (sStub.abort_calls != 0U) ||
		!ctx.is_configured)
	{
		return 5;
	}

	/* Bus busy before START is BUSY and leaves count/config untouched. */
	stub_begin_op();
	sStub.bus_busy = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 100U, &count);
	if ((st != FW_STATUS_BUSY) || (count != 0xDEADU) ||
		(sStub.start_calls != 0U) || !ctx.is_configured)
	{
		return 6;
	}

	/* Inactive timebase for finite timeout fails before bus access. */
	stub_begin_op();
	sStub.time_status = FW_STATUS_ERROR;
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 10U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) ||
		(sStub.start_calls != 0U) || !ctx.is_configured)
	{
		return 7;
	}

	/* Address NACK aborts, marks unconfigured, count unchanged; reconfigure recovers. */
	stub_begin_op();
	sStub.nack_on_write = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 100U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) ||
		(sStub.abort_calls != 1U) || ctx.is_configured || ctx.is_busy)
	{
		return 8;
	}
	sStub.nack_on_write = 0U;
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 9;
	}
	stub_begin_op();
	count = 0U;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 100U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(data)))
	{
		return 10;
	}

	/* Timeout during data phase publishes accepted count and aborts. */
	stub_begin_op();
	sStub.write_busy_after = 1U;
	sStub.time_step_ms = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 1U) ||
		(sStub.abort_calls != 1U) || ctx.is_configured)
	{
		return 11;
	}
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 12;
	}

	/* Timeout waiting for STOP/bus-free keeps all bytes accepted and aborts. */
	stub_begin_op();
	sStub.stop_clears_busy = 0U;
	sStub.time_step_ms = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, data, sizeof(data), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != sizeof(data)) ||
		(sStub.abort_calls != 1U) || ctx.is_configured)
	{
		return 13;
	}
	return 0;
}

static int test_read_paths(void)
{
	STM32F4_I2C_Context_t ctx;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config_speed(100000U);
	uint8_t data[4] = { 0U, 0U, 0U, 0U };
	size_t count;
	FW_Status_t st;

	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}

	/* Single-byte receive uses EV6 ordering and returns the byte. */
	stub_begin_op();
	sStub.read_queue[0] = 0x5AU;
	sStub.read_queue_len = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, data, 1U, 100U, &count);
	if ((st != FW_STATUS_OK) || (count != 1U) || (data[0] != 0x5AU) ||
		(sStub.ack_disable_calls != 1U) || (sStub.stop_calls != 1U) ||
		(sStub.read_calls != 1U) || !ctx.is_configured || ctx.is_busy)
	{
		return 2;
	}

	/* Multi-byte receive (2 and 3 bytes) handles EV7_1 STOP/ACK enable. */
	stub_begin_op();
	sStub.read_queue[0] = 0x21U;
	sStub.read_queue[1] = 0x22U;
	sStub.read_queue_len = 2U;
	count = 0U;
	st = HAL_I2C_Read(&handle, 0x3CU, data, 2U, 100U, &count);
	if ((st != FW_STATUS_OK) || (count != 2U) || (data[0] != 0x21U) ||
		(data[1] != 0x22U) || (sStub.ack_disable_calls != 1U) ||
		(sStub.stop_calls != 1U) || (sStub.ack_enable_calls != 1U))
	{
		return 3;
	}
	stub_begin_op();
	sStub.read_queue[0] = 0x31U;
	sStub.read_queue[1] = 0x32U;
	sStub.read_queue[2] = 0x33U;
	sStub.read_queue_len = 3U;
	count = 0U;
	st = HAL_I2C_Read(&handle, 0x3CU, data, 3U, 100U, &count);
	if ((st != FW_STATUS_OK) || (count != 3U) || (data[0] != 0x31U) ||
		(data[1] != 0x32U) || (data[2] != 0x33U) ||
		(sStub.ack_disable_calls != 1U) || (sStub.stop_calls != 1U))
	{
		return 4;
	}

	/* Zero-length read no-op; timeout 0 pre-start. */
	stub_begin_op();
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, NULL, 0U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U) || (sStub.start_calls != 0U))
	{
		return 5;
	}
	stub_begin_op();
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, data, 2U, 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) ||
		(sStub.start_calls != 0U) || !ctx.is_configured)
	{
		return 6;
	}

	/* Address NACK aborts/unconfigured, count unchanged. */
	stub_begin_op();
	sStub.nack_on_read = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, data, 2U, 100U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) ||
		(sStub.abort_calls != 1U) || ctx.is_configured)
	{
		return 7;
	}
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 8;
	}

	/* Receive timeout publishes partial stored count and aborts. */
	stub_begin_op();
	sStub.read_queue[0] = 0x41U;
	sStub.read_queue[1] = 0x42U;
	sStub.read_queue[2] = 0x43U;
	sStub.read_queue_len = 3U;
	sStub.read_limit = 1U;
	sStub.time_step_ms = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, data, 3U, 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 1U) || (data[0] != 0x41U) ||
		(sStub.abort_calls != 1U) || ctx.is_configured)
	{
		return 9;
	}
	return 0;
}

static int test_write_read_paths(void)
{
	STM32F4_I2C_Context_t ctx;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config_speed(100000U);
	const uint8_t tx[2] = { 0x10U, 0x20U };
	uint8_t rx[3] = { 0U, 0U, 0U };
	size_t count;
	FW_Status_t st;

	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}

	/* Successful repeated-START write_read. */
	stub_begin_op();
	sStub.read_queue[0] = 0x61U;
	sStub.read_queue[1] = 0x62U;
	sStub.read_queue_len = 2U;
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 2U, rx, 2U, 100U, &count);
	if ((st != FW_STATUS_OK) || (count != 2U) || (rx[0] != 0x61U) ||
		(rx[1] != 0x62U) || (sStub.start_calls != 2U) ||
		(sStub.address_calls != 2U) || (sStub.last_is_read != 1U) ||
		(sStub.tx_count != 2U) || (sStub.tx_data[0] != 0x10U) ||
		(sStub.stop_calls != 1U) || (sStub.abort_calls != 0U) ||
		!ctx.is_configured || ctx.is_busy)
	{
		return 2;
	}

	/* Direct validation for nonzero segments and pointers. */
	stub_begin_op();
	count = 0xDEADU;
	if (HAL_I2C_WriteRead(&handle, 0x3CU, tx, 0U, rx, 2U, 100U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	if (HAL_I2C_WriteRead(&handle, 0x3CU, tx, 2U, rx, 0U, 100U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}
	if ((sStub.start_calls != 0U) || (count != 0xDEADU))
	{
		return 5;
	}

	/* timeout_ms == 0 pre-start TIMEOUT with received 0. */
	stub_begin_op();
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 2U, rx, 2U, 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) ||
		(sStub.start_calls != 0U) || !ctx.is_configured)
	{
		return 6;
	}

	/* NACK during read-address phase aborts/unconfigured. */
	stub_begin_op();
	sStub.nack_on_read = 1U;
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 2U, rx, 2U, 100U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) ||
		(sStub.abort_calls != 1U) || ctx.is_configured)
	{
		return 7;
	}
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 8;
	}

	/* Timeout during write segment reports received == 0. */
	stub_begin_op();
	sStub.write_busy_after = 1U;
	sStub.time_step_ms = 1U;
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 2U, rx, 2U, 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) ||
		(sStub.abort_calls != 1U) || ctx.is_configured)
	{
		return 9;
	}
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 10;
	}

	/* Timeout during read segment publishes partial rx count. */
	stub_begin_op();
	sStub.read_queue[0] = 0x71U;
	sStub.read_queue[1] = 0x72U;
	sStub.read_queue_len = 2U;
	sStub.read_limit = 1U;
	sStub.time_step_ms = 1U;
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 2U, rx, 2U, 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 1U) || (rx[0] != 0x71U) ||
		(sStub.abort_calls != 1U) || ctx.is_configured)
	{
		return 11;
	}
	return 0;
}

static int test_busy_unconfigured_and_direct_validation(void)
{
	STM32F4_I2C_Context_t ctx;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config_speed(100000U);
	uint8_t data[2] = { 1U, 2U };
	size_t count;
	FW_Status_t st;

	stub_reset();
	if (STM32F4_I2C_ContextInit(&ctx, STM32F4_I2C_INSTANCE_I2C2) != FW_STATUS_OK)
	{
		return 1;
	}
	handle.ops = &STM32F4_I2C_Ops;
	handle.context = &ctx;
	if (HAL_I2C_Write(&handle, 0x3CU, data, 2U, 100U, &count) !=
		FW_STATUS_ERROR)
	{
		return 2;
	}

	if ((HAL_I2C_Init(&handle) != FW_STATUS_OK) ||
		(HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK))
	{
		return 3;
	}
	stub_begin_op();
	ctx.is_busy = true;
	count = 0xDEADU;
	if (HAL_I2C_Write(&handle, 0x3CU, data, 2U, 100U, &count) !=
		FW_STATUS_BUSY)
	{
		return 4;
	}
	if ((HAL_I2C_Read(&handle, 0x3CU, data, 2U, 100U, &count) !=
		FW_STATUS_BUSY) ||
		(HAL_I2C_WriteRead(&handle, 0x3CU, data, 1U, data, 1U, 100U,
			&count) != FW_STATUS_BUSY))
	{
		return 5;
	}
	ctx.is_busy = false;

	/* Direct backend validation reaches the same boundary errors. */
	if (STM32F4_I2C_Ops.write(NULL, 0x3CU, data, 2U, 100U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	if (STM32F4_I2C_Ops.write(&ctx, 0x80U, data, 2U, 100U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	if (STM32F4_I2C_Ops.write(&ctx, 0x3CU, NULL, 2U, 100U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	if (STM32F4_I2C_Ops.write(&ctx, 0x3CU, data, 2U, 100U, NULL) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	if (STM32F4_I2C_Ops.read(&ctx, 0x3CU, NULL, 2U, 100U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	if (STM32F4_I2C_Ops.write_read(&ctx, 0x3CU, NULL, 1U, data, 1U, 100U,
		&count) != FW_STATUS_INVALID_PARAM)
	{
		return 11;
	}
	st = STM32F4_I2C_Ops.write_read(&ctx, 0x3CU, data, 1U, data, 1U, 100U,
		NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 12;
	}
	if ((sStub.start_calls != 0U) || (sStub.abort_calls != 0U))
	{
		return 13;
	}
	return 0;
}

int main(void)
{
	int result;

	result = test_context_init_and_init_lifecycle();
	if (result != 0)
	{
		return 10 + result;
	}
	result = test_configure_mapping_and_rollback();
	if (result != 0)
	{
		return 100 + result;
	}
	result = test_write_paths();
	if (result != 0)
	{
		return 200 + result;
	}
	result = test_read_paths();
	if (result != 0)
	{
		return 300 + result;
	}
	result = test_write_read_paths();
	if (result != 0)
	{
		return 400 + result;
	}
	result = test_busy_unconfigured_and_direct_validation();
	if (result != 0)
	{
		return 500 + result;
	}
	return 0;
}
