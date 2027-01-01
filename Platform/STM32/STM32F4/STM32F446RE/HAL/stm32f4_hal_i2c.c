/**
 * @file    stm32f4_hal_i2c.c
 * @brief   STM32F446RE platform I2C HAL backend implementation.
 * @ingroup platform_stm32f4
 *
 * Synchronous, task-context I2C master backend over the STM32F446RE I2C
 * driver. Writing/reading polls the driver's non-blocking primitives and
 * enforces timeout_ms with the platform-private active TIM5 helper and Common
 * wrap-safe time helpers; the driver's fixed I2C_TIMEOUT_LOOPS budget is never
 * used on this path.
 */

#include "stm32f4_hal_i2c.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"

#include "stm32f4_hal_status.h"
#include "stm32f4_hal_time.h"
#include "stm32f446xx_common_driver.h"

/*
 * @sI2cInstanceTable
 * Maps portable instance IDs to STM32F446RE I2C base addresses.
 */
static I2C_RegDef_t *const sI2cInstanceTable[STM32F4_I2C_INSTANCE_COUNT] =
{
	I2C1, I2C2, I2C3
};

/* @brief Returns the SR1 error flags that abort a polling transaction. */
static uint32_t stm32f4_i2c_error_flags(void)
{
	return I2C_FLAG_BERR | I2C_FLAG_ARLO | I2C_FLAG_AF | I2C_FLAG_OVR | I2C_FLAG_TIMEOUT;
}

/* @brief Returns whether an instance ID is valid. */
static bool stm32f4_i2c_instance_valid(STM32F4_I2C_Instance_t instance)
{
	return ((uint32_t)instance < (uint32_t)STM32F4_I2C_INSTANCE_COUNT);
}

/* @brief Validates the instance binding and context base address. */
static bool stm32f4_i2c_context_valid(const STM32F4_I2C_Context_t *ctx)
{
	if ((ctx == NULL) || !stm32f4_i2c_instance_valid(ctx->instance))
	{
		return false;
	}

	return (ctx->i2c_handle.i2c_regs == sI2cInstanceTable[ctx->instance]);
}

/* @brief Resets the driver handle fields owned by this backend to the idle state. */
static void stm32f4_i2c_reset_driver_handle(STM32F4_I2C_Context_t *ctx)
{
	I2C_Handle_t *driver_handle = &ctx->i2c_handle;

	driver_handle->i2c_regs = sI2cInstanceTable[ctx->instance];
	driver_handle->config.scl_speed = 0U;
	driver_handle->config.device_address = 0U;
	driver_handle->config.ack_control = 0U;
	driver_handle->config.fm_duty_cycle = 0U;
	driver_handle->config.reserved = 0U;
	driver_handle->tx_buffer = NULL;
	driver_handle->rx_buffer = NULL;
	driver_handle->tx_len = 0U;
	driver_handle->rx_len = 0U;
	driver_handle->tx_rx_state = I2C_READY;
	driver_handle->dev_addr = 0U;
	driver_handle->reserved_0[0] = 0U;
	driver_handle->reserved_0[1] = 0U;
	driver_handle->rx_size = 0U;
	driver_handle->sr = I2C_DISABLE_SR;
	driver_handle->reserved_1[0] = 0U;
	driver_handle->reserved_1[1] = 0U;
	driver_handle->reserved_1[2] = 0U;
	driver_handle->event_callback = NULL;
	driver_handle->user_context = NULL;
}

/* @brief Maps portable config to the driver config and selects the highest supported speed <= clock_hz. */
static FW_Status_t stm32f4_i2c_map_config(const HAL_I2C_Config_t *config,
	I2C_Config_t *driver_config)
{
	if ((config == NULL) || (driver_config == NULL) || (config->clock_hz == 0U))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (config->role != HAL_I2C_ROLE_MASTER)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (config->addressing != HAL_I2C_ADDRESSING_7BIT)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (config->clock_hz < I2C_SCL_SPEED_SM)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	driver_config->reserved = 0U;
	driver_config->device_address = 0U;
	driver_config->ack_control = I2C_ACK_ENABLE;
	driver_config->fm_duty_cycle = I2C_FM_DUTY_2;
	if (config->clock_hz >= I2C_SCL_SPEED_FM4K)
	{
		driver_config->scl_speed = I2C_SCL_SPEED_FM4K;
	}
	else if (config->clock_hz >= I2C_SCL_SPEED_FM2K)
	{
		driver_config->scl_speed = I2C_SCL_SPEED_FM2K;
	}
	else
	{
		driver_config->scl_speed = I2C_SCL_SPEED_SM;
	}

	return FW_STATUS_OK;
}

/* @brief Atomically claims the per-context operation slot; returns BUSY if held. */
static FW_Status_t stm32f4_i2c_acquire(STM32F4_I2C_Context_t *ctx)
{
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	if (ctx->is_busy)
	{
		Driver_ExitCriticalSection(primask);
		return FW_STATUS_BUSY;
	}
	ctx->is_busy = true;
	Driver_ExitCriticalSection(primask);
	return FW_STATUS_OK;
}

/* @brief Releases the per-context operation slot. */
static void stm32f4_i2c_release(STM32F4_I2C_Context_t *ctx)
{
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	ctx->is_busy = false;
	Driver_ExitCriticalSection(primask);
}

/* @brief Best-effort abort after a started transaction fails; leaves the instance unconfigured. */
static void stm32f4_i2c_fail(STM32F4_I2C_Context_t *ctx)
{
	uint32_t primask;

	(void)I2C_AbortMaster(&ctx->i2c_handle);
	primask = Driver_EnterCriticalSection();
	ctx->is_configured = false;
	ctx->is_busy = false;
	Driver_ExitCriticalSection(primask);
}

/* @brief Starts a finite deadline and requires an active platform timebase. */
static FW_Status_t stm32f4_i2c_deadline_start(uint32_t timeout_ms,
	uint32_t *start_ms,
	bool *use_deadline)
{
	*use_deadline = ((timeout_ms != 0U) && (timeout_ms != FW_WAIT_FOREVER));
	if (!*use_deadline)
	{
		return FW_STATUS_OK;
	}

	return STM32F4_OsTime_GetActiveMs(start_ms);
}

/* @brief Checks whether a finite deadline has elapsed; call only when use_deadline is true. */
static FW_Status_t stm32f4_i2c_deadline_reached(uint32_t start_ms,
	uint32_t timeout_ms,
	bool *reached)
{
	uint32_t now_ms;
	FW_Status_t status;

	status = STM32F4_OsTime_GetActiveMs(&now_ms);
	if (status != FW_STATUS_OK)
	{
		return status;
	}
	*reached = FW_TimeReached(start_ms, now_ms, timeout_ms);
	return FW_STATUS_OK;
}

/* @brief Returns whether any I2C error flag is pending. */
static bool stm32f4_i2c_error_pending(I2C_RegDef_t *i2c_regs)
{
	return (I2C_GetFlagStatus(i2c_regs, stm32f4_i2c_error_flags()) ==
			(uint8_t)FLAG_SET);
}

/* @brief Polls one status flag while checking errors and the total deadline. */
static FW_Status_t stm32f4_i2c_wait_flag(const STM32F4_I2C_Context_t *ctx,
	uint32_t flag,
	uint32_t timeout_ms,
	uint32_t start_ms,
	bool use_deadline)
{
	I2C_RegDef_t *i2c_regs = ctx->i2c_handle.i2c_regs;
	bool reached;
	FW_Status_t status;

	for (;;)
	{
		if (stm32f4_i2c_error_pending(i2c_regs))
		{
			return FW_STATUS_ERROR;
		}
		if (I2C_GetFlagStatus(i2c_regs, flag) == (uint8_t)FLAG_SET)
		{
			return FW_STATUS_OK;
		}
		if (timeout_ms == 0U)
		{
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_i2c_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				return status;
			}
			if (reached)
			{
				return FW_STATUS_TIMEOUT;
			}
		}
	}
}

/* @brief Polls TXE and writes one data byte through the non-blocking driver primitive. */
static FW_Status_t stm32f4_i2c_write_byte(const STM32F4_I2C_Context_t *ctx,
	uint8_t data,
	uint32_t timeout_ms,
	uint32_t start_ms,
	bool use_deadline)
{
	I2C_RegDef_t *i2c_regs = ctx->i2c_handle.i2c_regs;
	Status_t driver_status;
	FW_Status_t status;
	bool reached;

	for (;;)
	{
		if (stm32f4_i2c_error_pending(i2c_regs))
		{
			return FW_STATUS_ERROR;
		}
		driver_status = I2C_TryWriteByte(i2c_regs, data);
		if (driver_status == STATUS_OK)
		{
			return FW_STATUS_OK;
		}
		if (driver_status != STATUS_BUSY)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
		if (timeout_ms == 0U)
		{
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_i2c_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				return status;
			}
			if (reached)
			{
				return FW_STATUS_TIMEOUT;
			}
		}
	}
}

/* @brief Polls RXNE and reads one data byte through the non-blocking driver primitive. */
static FW_Status_t stm32f4_i2c_read_byte(const STM32F4_I2C_Context_t *ctx,
	uint8_t *data,
	uint32_t timeout_ms,
	uint32_t start_ms,
	bool use_deadline)
{
	I2C_RegDef_t *i2c_regs = ctx->i2c_handle.i2c_regs;
	Status_t driver_status;
	FW_Status_t status;
	bool reached;

	for (;;)
	{
		if (stm32f4_i2c_error_pending(i2c_regs))
		{
			return FW_STATUS_ERROR;
		}
		driver_status = I2C_TryReadByte(i2c_regs, data);
		if (driver_status == STATUS_OK)
		{
			return FW_STATUS_OK;
		}
		if (driver_status == STATUS_ERROR)
		{
			return FW_STATUS_ERROR;
		}
		if (driver_status != STATUS_BUSY)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
		if (timeout_ms == 0U)
		{
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_i2c_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				return status;
			}
			if (reached)
			{
				return FW_STATUS_TIMEOUT;
			}
		}
	}
}

/* @brief Waits for BUSY to clear while checking errors and the deadline. */
static FW_Status_t stm32f4_i2c_wait_bus_free(const STM32F4_I2C_Context_t *ctx,
	uint32_t timeout_ms,
	uint32_t start_ms,
	bool use_deadline)
{
	I2C_RegDef_t *i2c_regs = ctx->i2c_handle.i2c_regs;
	bool reached;
	FW_Status_t status;

	for (;;)
	{
		if (stm32f4_i2c_error_pending(i2c_regs))
		{
			return FW_STATUS_ERROR;
		}
		if (I2C_IsBusBusy(i2c_regs) == (uint8_t)FLAG_RESET)
		{
			return FW_STATUS_OK;
		}
		if (timeout_ms == 0U)
		{
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_i2c_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				return status;
			}
			if (reached)
			{
				return FW_STATUS_TIMEOUT;
			}
		}
	}
}

/* @brief Checks the bus is free, generates START, sends address, and waits for ADDR. */
static FW_Status_t stm32f4_i2c_start_address(STM32F4_I2C_Context_t *ctx,
	uint8_t address7,
	bool is_read,
	uint32_t timeout_ms,
	uint32_t start_ms,
	bool use_deadline,
	bool *started)
{
	I2C_RegDef_t *i2c_regs = ctx->i2c_handle.i2c_regs;
	Status_t driver_status;
	FW_Status_t status;

	*started = false;
	if (I2C_IsBusBusy(i2c_regs) == (uint8_t)FLAG_SET)
	{
		return FW_STATUS_BUSY;
	}

	driver_status = I2C_GenerateStartCondition(i2c_regs);
	if (driver_status != STATUS_OK)
	{
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}
	*started = true;

	status = stm32f4_i2c_wait_flag(ctx, I2C_FLAG_SB, timeout_ms, start_ms,
									use_deadline);
	if (status != FW_STATUS_OK)
	{
		return status;
	}

	driver_status = I2C_SendAddress(i2c_regs, address7, is_read ? 1U : 0U);
	if (driver_status != STATUS_OK)
	{
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	return stm32f4_i2c_wait_flag(ctx, I2C_FLAG_ADDR, timeout_ms, start_ms,
									use_deadline);
}

/* @brief Clears ADDR and transmits all bytes, then waits for BTF (EV8_2). */
static FW_Status_t stm32f4_i2c_send_segment(const STM32F4_I2C_Context_t *ctx,
	const uint8_t *data,
	size_t length,
	uint32_t timeout_ms,
	uint32_t start_ms,
	bool use_deadline,
	size_t *sent)
{
	I2C_RegDef_t *i2c_regs = ctx->i2c_handle.i2c_regs;
	Status_t driver_status;
	FW_Status_t status;

	*sent = 0U;
	driver_status = I2C_ClearAddrFlag(i2c_regs);
	if (driver_status != STATUS_OK)
	{
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	while (*sent < length)
	{
		status = stm32f4_i2c_write_byte(ctx, data[*sent], timeout_ms, start_ms,
										use_deadline);
		if (status != FW_STATUS_OK)
		{
			return status;
		}
		(*sent)++;
	}

	return stm32f4_i2c_wait_flag(ctx, I2C_FLAG_BTF, timeout_ms, start_ms,
									use_deadline);
}

/* @brief Receives bytes per RM0390 EV6/EV7_1 sequencing and waits for bus free. */
static FW_Status_t stm32f4_i2c_receive_segment(const STM32F4_I2C_Context_t *ctx,
	uint8_t *data,
	size_t capacity,
	uint32_t timeout_ms,
	uint32_t start_ms,
	bool use_deadline,
	size_t *got)
{
	I2C_RegDef_t *i2c_regs = ctx->i2c_handle.i2c_regs;
	Status_t driver_status;
	FW_Status_t status;
	size_t i;

	*got = 0U;
	if (capacity == 1U)
	{
		// EV6 single-byte sequence: ACK disable before ADDR clear, STOP after ADDR clear.
		driver_status = I2C_ManageAcking(i2c_regs, I2C_ACK_DISABLE);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
		driver_status = I2C_ClearAddrFlag(i2c_regs);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
		driver_status = I2C_GenerateStopCondition(i2c_regs);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
		status = stm32f4_i2c_read_byte(ctx, &data[0], timeout_ms, start_ms,
										use_deadline);
		if (status != FW_STATUS_OK)
		{
			return status;
		}
		*got = 1U;
	}
	else
	{
		driver_status = I2C_ClearAddrFlag(i2c_regs);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}

		for (i = 0U; i < capacity; i++)
		{
			status = stm32f4_i2c_wait_flag(ctx, I2C_FLAG_RXNE, timeout_ms,
											start_ms, use_deadline);
			if (status != FW_STATUS_OK)
			{
				return status;
			}
			if (i == (capacity - 2U))
			{
				// EV7_1: program NACK and STOP for the final byte before reading this byte.
				driver_status = I2C_ManageAcking(i2c_regs, I2C_ACK_DISABLE);
				if (driver_status != STATUS_OK)
				{
					return STM32F4_HAL_StatusFromDriver(driver_status);
				}
				driver_status = I2C_GenerateStopCondition(i2c_regs);
				if (driver_status != STATUS_OK)
				{
					return STM32F4_HAL_StatusFromDriver(driver_status);
				}
			}
			status = stm32f4_i2c_read_byte(ctx, &data[i], timeout_ms, start_ms,
											use_deadline);
			if (status != FW_STATUS_OK)
			{
				return status;
			}
			(*got)++;
		}
	}

	driver_status = I2C_ManageAcking(i2c_regs, I2C_ACK_ENABLE);
	if (driver_status != STATUS_OK)
	{
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	return stm32f4_i2c_wait_bus_free(ctx, timeout_ms, start_ms, use_deadline);
}

/* @brief Pre-start validation for a nonzero I2C master transfer; sets timeout-0 result. */
static FW_Status_t stm32f4_i2c_prestart_timeout0(const STM32F4_I2C_Context_t *ctx,
	uint32_t timeout_ms)
{
	if (timeout_ms != 0U)
	{
		return FW_STATUS_OK;
	}
	if (I2C_IsBusBusy(ctx->i2c_handle.i2c_regs) == (uint8_t)FLAG_SET)
	{
		return FW_STATUS_BUSY;
	}
	return FW_STATUS_TIMEOUT;
}

/* @brief Backend init: validates the binding and enables the I2C peripheral clock. */
static FW_Status_t stm32f4_i2c_init(void *context)
{
	STM32F4_I2C_Context_t *ctx = (STM32F4_I2C_Context_t *)context;
	Status_t driver_status;
	uint32_t primask;

	if (!stm32f4_i2c_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (ctx->is_initialized || ctx->is_busy)
	{
		Driver_ExitCriticalSection(primask);
		return FW_STATUS_BUSY;
	}
	ctx->is_busy = true;
	Driver_ExitCriticalSection(primask);

	driver_status = I2C_PeripheralClockControl(ctx->i2c_handle.i2c_regs, ENABLE);
	if (driver_status != STATUS_OK)
	{
		stm32f4_i2c_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	stm32f4_i2c_reset_driver_handle(ctx);
	ctx->is_configured = false;
	ctx->is_initialized = true;
	stm32f4_i2c_release(ctx);
	return FW_STATUS_OK;
}

/* @brief Backend configure: prevalidates config, programs the driver, and enables PE/ACK. */
static FW_Status_t stm32f4_i2c_configure(void *context,
	const HAL_I2C_Config_t *config)
{
	STM32F4_I2C_Context_t *ctx = (STM32F4_I2C_Context_t *)context;
	I2C_Config_t driver_config;
	Status_t driver_status;
	FW_Status_t status;

	if ((ctx == NULL) || (config == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_i2c_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!ctx->is_initialized)
	{
		return FW_STATUS_ERROR;
	}
	status = stm32f4_i2c_map_config(config, &driver_config);
	if (status != FW_STATUS_OK)
	{
		return status;
	}
	driver_status = I2C_ValidateConfig(&driver_config);
	if (driver_status != STATUS_OK)
	{
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}
	if (stm32f4_i2c_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}
	if (I2C_IsBusBusy(ctx->i2c_handle.i2c_regs) == (uint8_t)FLAG_SET)
	{
		stm32f4_i2c_release(ctx);
		return FW_STATUS_BUSY;
	}

	// From here on the hardware is mutated; an apply-stage failure leaves it disabled/unconfigured.
	ctx->is_configured = false;
	ctx->i2c_handle.i2c_regs = sI2cInstanceTable[ctx->instance];
	ctx->i2c_handle.config = driver_config;

	driver_status = I2C_Init(&ctx->i2c_handle);
	if (driver_status != STATUS_OK)
	{
		(void)I2C_PeripheralControl(ctx->i2c_handle.i2c_regs, DISABLE);
		stm32f4_i2c_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	driver_status = I2C_ClearFlag(ctx->i2c_handle.i2c_regs,
									stm32f4_i2c_error_flags());
	if (driver_status != STATUS_OK)
	{
		(void)I2C_PeripheralControl(ctx->i2c_handle.i2c_regs, DISABLE);
		stm32f4_i2c_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	driver_status = I2C_PeripheralControl(ctx->i2c_handle.i2c_regs, ENABLE);
	if (driver_status != STATUS_OK)
	{
		(void)I2C_PeripheralControl(ctx->i2c_handle.i2c_regs, DISABLE);
		stm32f4_i2c_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	// PE=0 clears the ACK bit in hardware, so enable ACK after PE is set.
	driver_status = I2C_ManageAcking(ctx->i2c_handle.i2c_regs, I2C_ACK_ENABLE);
	if (driver_status != STATUS_OK)
	{
		(void)I2C_PeripheralControl(ctx->i2c_handle.i2c_regs, DISABLE);
		stm32f4_i2c_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	ctx->is_configured = true;
	stm32f4_i2c_release(ctx);
	return FW_STATUS_OK;
}

/* @brief Backend write: START + write address + data + STOP with deadline polling. */
static FW_Status_t stm32f4_i2c_write(void *context,
	uint8_t address7,
	const uint8_t *data,
	size_t length,
	uint32_t timeout_ms,
	size_t *transferred)
{
	STM32F4_I2C_Context_t *ctx = (STM32F4_I2C_Context_t *)context;
	uint32_t start_ms = 0U;
	bool use_deadline = false;
	bool started = false;
	size_t sent = 0U;
	FW_Status_t status;
	Status_t driver_status;

	if ((ctx == NULL) || (transferred == NULL) || (address7 > 0x7FU) ||
		((data == NULL) && (length > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_i2c_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}
#if defined(SIZE_MAX) && (SIZE_MAX > 0xFFFFFFFFU)
	if (length > (size_t)0xFFFFFFFFU)
	{
		return FW_STATUS_INVALID_PARAM;
	}
#endif
	if (!ctx->is_initialized || !ctx->is_configured)
	{
		return FW_STATUS_ERROR;
	}
	if (stm32f4_i2c_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}
	if (length == 0U)
	{
		*transferred = 0U;
		stm32f4_i2c_release(ctx);
		return FW_STATUS_OK;
	}

	status = stm32f4_i2c_deadline_start(timeout_ms, &start_ms, &use_deadline);
	if (status != FW_STATUS_OK)
	{
		stm32f4_i2c_release(ctx);
		return status;
	}
	status = stm32f4_i2c_prestart_timeout0(ctx, timeout_ms);
	if (status != FW_STATUS_OK)
	{
		if (status == FW_STATUS_TIMEOUT)
		{
			*transferred = 0U;
		}
		stm32f4_i2c_release(ctx);
		return status;
	}

	status = stm32f4_i2c_start_address(ctx, address7, false, timeout_ms,
										start_ms, use_deadline, &started);
	if (status != FW_STATUS_OK)
	{
		if (started)
		{
			if (status == FW_STATUS_TIMEOUT)
			{
				*transferred = 0U;
			}
			stm32f4_i2c_fail(ctx);
		}
		else
		{
			stm32f4_i2c_release(ctx);
		}
		return status;
	}

	status = stm32f4_i2c_send_segment(ctx, data, length, timeout_ms, start_ms,
										use_deadline, &sent);
	if (status != FW_STATUS_OK)
	{
		if (status == FW_STATUS_TIMEOUT)
		{
			*transferred = sent;
		}
		stm32f4_i2c_fail(ctx);
		return status;
	}

	driver_status = I2C_GenerateStopCondition(ctx->i2c_handle.i2c_regs);
	if (driver_status != STATUS_OK)
	{
		stm32f4_i2c_fail(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	status = stm32f4_i2c_wait_bus_free(ctx, timeout_ms, start_ms, use_deadline);
	if (status == FW_STATUS_OK)
	{
		*transferred = length;
		stm32f4_i2c_release(ctx);
		return FW_STATUS_OK;
	}
	if (status == FW_STATUS_TIMEOUT)
	{
		*transferred = length;
	}
	stm32f4_i2c_fail(ctx);
	return status;
}

/* @brief Backend read: START + read address + receive + STOP with deadline polling. */
static FW_Status_t stm32f4_i2c_read(void *context,
	uint8_t address7,
	uint8_t *data,
	size_t capacity,
	uint32_t timeout_ms,
	size_t *received)
{
	STM32F4_I2C_Context_t *ctx = (STM32F4_I2C_Context_t *)context;
	uint32_t start_ms = 0U;
	bool use_deadline = false;
	bool started = false;
	size_t got = 0U;
	FW_Status_t status;

	if ((ctx == NULL) || (received == NULL) || (address7 > 0x7FU) ||
		((data == NULL) && (capacity > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_i2c_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}
#if defined(SIZE_MAX) && (SIZE_MAX > 0xFFFFFFFFU)
	if (capacity > (size_t)0xFFFFFFFFU)
	{
		return FW_STATUS_INVALID_PARAM;
	}
#endif
	if (!ctx->is_initialized || !ctx->is_configured)
	{
		return FW_STATUS_ERROR;
	}
	if (stm32f4_i2c_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}
	if (capacity == 0U)
	{
		*received = 0U;
		stm32f4_i2c_release(ctx);
		return FW_STATUS_OK;
	}

	status = stm32f4_i2c_deadline_start(timeout_ms, &start_ms, &use_deadline);
	if (status != FW_STATUS_OK)
	{
		stm32f4_i2c_release(ctx);
		return status;
	}
	status = stm32f4_i2c_prestart_timeout0(ctx, timeout_ms);
	if (status != FW_STATUS_OK)
	{
		if (status == FW_STATUS_TIMEOUT)
		{
			*received = 0U;
		}
		stm32f4_i2c_release(ctx);
		return status;
	}

	status = stm32f4_i2c_start_address(ctx, address7, true, timeout_ms,
										start_ms, use_deadline, &started);
	if (status != FW_STATUS_OK)
	{
		if (started)
		{
			if (status == FW_STATUS_TIMEOUT)
			{
				*received = 0U;
			}
			stm32f4_i2c_fail(ctx);
		}
		else
		{
			stm32f4_i2c_release(ctx);
		}
		return status;
	}

	status = stm32f4_i2c_receive_segment(ctx, data, capacity, timeout_ms,
											start_ms, use_deadline, &got);
	if (status == FW_STATUS_OK)
	{
		*received = got;
		stm32f4_i2c_release(ctx);
		return FW_STATUS_OK;
	}
	if (status == FW_STATUS_TIMEOUT)
	{
		*received = got;
	}
	stm32f4_i2c_fail(ctx);
	return status;
}

/* @brief Backend write_read: write segment + repeated START + read segment. */
static FW_Status_t stm32f4_i2c_write_read(void *context,
	uint8_t address7,
	const uint8_t *tx_data,
	size_t tx_length,
	uint8_t *rx_data,
	size_t rx_capacity,
	uint32_t timeout_ms,
	size_t *received)
{
	STM32F4_I2C_Context_t *ctx = (STM32F4_I2C_Context_t *)context;
	I2C_RegDef_t *i2c_regs;
	uint32_t start_ms = 0U;
	bool use_deadline = false;
	bool started = false;
	size_t sent = 0U;
	size_t got = 0U;
	FW_Status_t status;
	Status_t driver_status;

	if ((ctx == NULL) || (tx_data == NULL) || (rx_data == NULL) ||
		(received == NULL) || (address7 > 0x7FU) || (tx_length == 0U) ||
		(rx_capacity == 0U))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_i2c_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}
#if defined(SIZE_MAX) && (SIZE_MAX > 0xFFFFFFFFU)
	if ((tx_length > (size_t)0xFFFFFFFFU) || (rx_capacity > (size_t)0xFFFFFFFFU))
	{
		return FW_STATUS_INVALID_PARAM;
	}
#endif
	if (!ctx->is_initialized || !ctx->is_configured)
	{
		return FW_STATUS_ERROR;
	}
	if (stm32f4_i2c_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}

	status = stm32f4_i2c_deadline_start(timeout_ms, &start_ms, &use_deadline);
	if (status != FW_STATUS_OK)
	{
		stm32f4_i2c_release(ctx);
		return status;
	}
	status = stm32f4_i2c_prestart_timeout0(ctx, timeout_ms);
	if (status != FW_STATUS_OK)
	{
		if (status == FW_STATUS_TIMEOUT)
		{
			*received = 0U;
		}
		stm32f4_i2c_release(ctx);
		return status;
	}

	status = stm32f4_i2c_start_address(ctx, address7, false, timeout_ms,
										start_ms, use_deadline, &started);
	if (status != FW_STATUS_OK)
	{
		if (started)
		{
			if (status == FW_STATUS_TIMEOUT)
			{
				*received = 0U;
			}
			stm32f4_i2c_fail(ctx);
		}
		else
		{
			stm32f4_i2c_release(ctx);
		}
		return status;
	}

	status = stm32f4_i2c_send_segment(ctx, tx_data, tx_length, timeout_ms,
										start_ms, use_deadline, &sent);
	if (status != FW_STATUS_OK)
	{
		if (status == FW_STATUS_TIMEOUT)
		{
			*received = 0U;
		}
		stm32f4_i2c_fail(ctx);
		return status;
	}

	i2c_regs = ctx->i2c_handle.i2c_regs;
	driver_status = I2C_GenerateStartCondition(i2c_regs);
	if (driver_status != STATUS_OK)
	{
		stm32f4_i2c_fail(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}
	status = stm32f4_i2c_wait_flag(ctx, I2C_FLAG_SB, timeout_ms, start_ms,
									use_deadline);
	if (status != FW_STATUS_OK)
	{
		if (status == FW_STATUS_TIMEOUT)
		{
			*received = 0U;
		}
		stm32f4_i2c_fail(ctx);
		return status;
	}
	driver_status = I2C_SendAddress(i2c_regs, address7, 1U);
	if (driver_status != STATUS_OK)
	{
		stm32f4_i2c_fail(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}
	status = stm32f4_i2c_wait_flag(ctx, I2C_FLAG_ADDR, timeout_ms, start_ms,
									use_deadline);
	if (status != FW_STATUS_OK)
	{
		if (status == FW_STATUS_TIMEOUT)
		{
			*received = 0U;
		}
		stm32f4_i2c_fail(ctx);
		return status;
	}

	status = stm32f4_i2c_receive_segment(ctx, rx_data, rx_capacity, timeout_ms,
											start_ms, use_deadline, &got);
	if (status == FW_STATUS_OK)
	{
		*received = got;
		stm32f4_i2c_release(ctx);
		return FW_STATUS_OK;
	}
	if (status == FW_STATUS_TIMEOUT)
	{
		*received = got;
	}
	stm32f4_i2c_fail(ctx);
	return status;
}

/*
 * STM32F4_I2C_OPS
 * Exported const ops table.
 */
const HAL_I2C_Ops_t STM32F4_I2C_Ops =
{
	.init = stm32f4_i2c_init,
	.configure = stm32f4_i2c_configure,
	.write = stm32f4_i2c_write,
	.read = stm32f4_i2c_read,
	.write_read = stm32f4_i2c_write_read,
};

/*
 * STM32F4_I2C_ContextInit
 */
FW_Status_t STM32F4_I2C_ContextInit(STM32F4_I2C_Context_t *ctx,
	STM32F4_I2C_Instance_t instance)
{
	if ((ctx == NULL) || !stm32f4_i2c_instance_valid(instance))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx->instance = instance;
	ctx->is_initialized = false;
	ctx->is_configured = false;
	ctx->is_busy = false;
	stm32f4_i2c_reset_driver_handle(ctx);

	return FW_STATUS_OK;
}
