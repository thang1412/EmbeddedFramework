/**
 * @file    stm32f4_hal_spi.c
 * @brief   STM32F446RE platform SPI HAL backend implementation.
 * @ingroup platform_stm32f4
 *
 * Synchronous, task-context SPI master backend over the STM32F446RE SPI
 * driver. Full-duplex byte exchanges poll the driver's non-blocking frame
 * primitives and enforce timeout_ms with the platform-private active TIM5
 * helper and Common wrap-safe time helpers; the driver's fixed
 * SPI_TIMEOUT_LOOPS budget is never used on this path.
 */

#include "stm32f4_hal_spi.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"

#include "stm32f4_hal_status.h"
#include "stm32f4_hal_time.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_rcc_driver.h"

/*
 * @sSpiInstanceTable
 * Maps portable instance IDs to STM32F446RE SPI base addresses.
 */
static SPI_RegDef_t *const sSpiInstanceTable[STM32F4_SPI_INSTANCE_COUNT] =
{
	SPI1, SPI2, SPI3, SPI4
};

/* @brief Returns whether an instance ID is valid. */
static bool stm32f4_spi_instance_valid(STM32F4_SPI_Instance_t instance)
{
	return ((uint32_t)instance < (uint32_t)STM32F4_SPI_INSTANCE_COUNT);
}

/* @brief Validates the instance binding and context base address. */
static bool stm32f4_spi_context_valid(const STM32F4_SPI_Context_t *ctx)
{
	if ((ctx == NULL) || !stm32f4_spi_instance_valid(ctx->instance))
	{
		return false;
	}

	return (ctx->spi_handle.spi_regs == sSpiInstanceTable[ctx->instance]);
}

/* @brief Resets the driver handle fields owned by this backend to the idle state. */
static void stm32f4_spi_reset_driver_handle(STM32F4_SPI_Context_t *ctx)
{
	SPI_Handle_t *driver_handle = &ctx->spi_handle;

	driver_handle->spi_regs = sSpiInstanceTable[ctx->instance];
	driver_handle->config.device_mode = 0U;
	driver_handle->config.bus_config = 0U;
	driver_handle->config.sclk_speed = 0U;
	driver_handle->config.data_frame_format = 0U;
	driver_handle->config.clock_polarity = 0U;
	driver_handle->config.clock_phase = 0U;
	driver_handle->config.software_slave_management = 0U;
	driver_handle->reserved_0 = 0U;
	driver_handle->tx_buffer = NULL;
	driver_handle->rx_buffer = NULL;
	driver_handle->tx_len = 0U;
	driver_handle->rx_len = 0U;
	driver_handle->tx_state = SPI_READY;
	driver_handle->rx_state = SPI_READY;
	driver_handle->reserved_1[0] = 0U;
	driver_handle->reserved_1[1] = 0U;
	driver_handle->event_callback = NULL;
	driver_handle->user_context = NULL;
}

/* @brief Reads the SPI bus peripheral clock in Hz for the context instance. */
static uint32_t stm32f4_spi_pclk_hz(const STM32F4_SPI_Context_t *ctx)
{
	if ((ctx->instance == STM32F4_SPI_INSTANCE_SPI1) ||
		(ctx->instance == STM32F4_SPI_INSTANCE_SPI4))
	{
		return RCC_GetPCLK2Value();
	}

	return RCC_GetPCLK1Value();
}

/* @brief Maps portable config and selects the highest SCLK <= clock_hz without touching hardware. */
static FW_Status_t stm32f4_spi_map_config(const STM32F4_SPI_Context_t *ctx,
	const HAL_SPI_Config_t *config,
	SPI_Config_t *driver_config)
{
	uint32_t pclk;
	uint32_t exponent;
	uint8_t divider_code = 0U;
	bool found = false;

	if ((ctx == NULL) || (config == NULL) || (driver_config == NULL) ||
		(config->clock_hz == 0U))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (config->role != HAL_SPI_ROLE_MASTER)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (config->data_bits != HAL_SPI_DATA_BITS_8)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (config->bit_order != HAL_SPI_BIT_ORDER_MSB_FIRST)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if ((config->cpol != HAL_SPI_CPOL_LOW) &&
		(config->cpol != HAL_SPI_CPOL_HIGH))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if ((config->cpha != HAL_SPI_CPHA_FIRST_EDGE) &&
		(config->cpha != HAL_SPI_CPHA_SECOND_EDGE))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	pclk = stm32f4_spi_pclk_hz(ctx);
	if (pclk == 0U)
	{
		return FW_STATUS_ERROR;
	}

	// SCLK = PCLK / 2^exponent, exponent 1..8 maps to BR codes 0..7;
	// choose the largest SCLK that does not exceed the requested maximum.
	for (exponent = 1U; exponent <= 8U; exponent++)
	{
		if ((uint64_t)pclk <= ((uint64_t)config->clock_hz << exponent))
		{
			divider_code = (uint8_t)(exponent - 1U);
			found = true;
			break;
		}
	}
	if (!found)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	driver_config->device_mode = SPI_DEVICE_MODE_MASTER;
	driver_config->bus_config = SPI_BUS_CONFIG_FD;
	driver_config->sclk_speed = divider_code;
	driver_config->data_frame_format = SPI_DFF_8BITS;
	driver_config->clock_polarity = (config->cpol == HAL_SPI_CPOL_HIGH) ?
		SPI_CPOL_HIGH : SPI_CPOL_LOW;
	driver_config->clock_phase = (config->cpha == HAL_SPI_CPHA_SECOND_EDGE) ?
		SPI_CPHA_HIGH : SPI_CPHA_LOW;
	driver_config->software_slave_management = SPI_SSM_EN;

	return FW_STATUS_OK;
}

/* @brief Atomically claims the per-context operation slot; returns BUSY if held. */
static FW_Status_t stm32f4_spi_acquire(STM32F4_SPI_Context_t *ctx)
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
static void stm32f4_spi_release(STM32F4_SPI_Context_t *ctx)
{
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	ctx->is_busy = false;
	Driver_ExitCriticalSection(primask);
}

/* @brief Marks the instance unconfigured and releases the operation slot after a failed exchange. */
static void stm32f4_spi_abort(STM32F4_SPI_Context_t *ctx)
{
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	ctx->is_configured = false;
	ctx->is_busy = false;
	Driver_ExitCriticalSection(primask);
}

/* @brief Starts a finite deadline and requires an active platform timebase. */
static FW_Status_t stm32f4_spi_deadline_start(uint32_t timeout_ms,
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
static FW_Status_t stm32f4_spi_deadline_reached(uint32_t start_ms,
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

/* @brief Backend init: validates the binding and enables the SPI peripheral clock. */
static FW_Status_t stm32f4_spi_init(void *context)
{
	STM32F4_SPI_Context_t *ctx = (STM32F4_SPI_Context_t *)context;
	Status_t driver_status;
	uint32_t primask;

	if (!stm32f4_spi_context_valid(ctx))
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

	driver_status = SPI_PeripheralClockControl(ctx->spi_handle.spi_regs, ENABLE);
	if (driver_status != STATUS_OK)
	{
		stm32f4_spi_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	stm32f4_spi_reset_driver_handle(ctx);
	ctx->is_configured = false;
	ctx->is_initialized = true;

	primask = Driver_EnterCriticalSection();
	ctx->is_busy = false;
	Driver_ExitCriticalSection(primask);
	return FW_STATUS_OK;
}

/* @brief Backend configure: validates portable config, applies nonblocking init, enables SPE. */
static FW_Status_t stm32f4_spi_configure(void *context,
	const HAL_SPI_Config_t *config)
{
	STM32F4_SPI_Context_t *ctx = (STM32F4_SPI_Context_t *)context;
	SPI_Config_t driver_config;
	SPI_Config_t previous_config;
	Status_t driver_status;
	FW_Status_t status;

	if ((ctx == NULL) || (config == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_spi_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!ctx->is_initialized)
	{
		return FW_STATUS_ERROR;
	}
	status = stm32f4_spi_map_config(ctx, config, &driver_config);
	if (status != FW_STATUS_OK)
	{
		return status;
	}
	if (stm32f4_spi_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}

	previous_config = ctx->spi_handle.config;
	ctx->spi_handle.spi_regs = sSpiInstanceTable[ctx->instance];
	ctx->spi_handle.config = driver_config;

	driver_status = SPI_TryInit(&ctx->spi_handle);
	if (driver_status == STATUS_BUSY)
	{
		// nonblocking init rejected a busy bus before touching registers; keep old config
		ctx->spi_handle.config = previous_config;
		stm32f4_spi_release(ctx);
		return FW_STATUS_BUSY;
	}
	if (driver_status != STATUS_OK)
	{
		// apply-stage failure: leave peripheral disabled/unconfigured and safe to retry
		ctx->is_configured = false;
		(void)SPI_PeripheralControl(ctx->spi_handle.spi_regs, DISABLE);
		(void)SPI_CloseTransmission(&ctx->spi_handle);
		(void)SPI_CloseReception(&ctx->spi_handle);
		stm32f4_spi_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	driver_status = SPI_PeripheralControl(ctx->spi_handle.spi_regs, ENABLE);
	if (driver_status != STATUS_OK)
	{
		(void)SPI_PeripheralControl(ctx->spi_handle.spi_regs, DISABLE);
		ctx->is_configured = false;
		stm32f4_spi_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	ctx->is_configured = true;
	stm32f4_spi_release(ctx);
	return FW_STATUS_OK;
}

/* @brief Backend transfer: per-frame full-duplex polling until completion or deadline. */
static FW_Status_t stm32f4_spi_transfer(void *context,
	const uint8_t *tx_data,
	uint8_t *rx_data,
	size_t length,
	uint32_t timeout_ms,
	size_t *transferred)
{
	STM32F4_SPI_Context_t *ctx = (STM32F4_SPI_Context_t *)context;
	uint8_t tx_dummy[2] = { 0xFFU, 0xFFU };
	uint8_t rx_dummy[2] = { 0U, 0U };
	size_t completed = 0U;
	size_t remaining;
	uint32_t write_units;
	uint32_t read_units;
	uint32_t capacity;
	uint32_t start_ms = 0U;
	bool use_deadline = false;
	bool reached = false;
	FW_Status_t status;
	Status_t driver_status;
	const uint8_t *src;
	uint8_t *dst;

	if ((ctx == NULL) || (transferred == NULL) ||
		((length > 0U) && (tx_data == NULL) && (rx_data == NULL)))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_spi_context_valid(ctx))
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
	if (stm32f4_spi_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}

	if (length == 0U)
	{
		*transferred = 0U;
		stm32f4_spi_release(ctx);
		return FW_STATUS_OK;
	}

	status = stm32f4_spi_deadline_start(timeout_ms, &start_ms, &use_deadline);
	if (status != FW_STATUS_OK)
	{
		stm32f4_spi_release(ctx);
		return status;
	}

	while (completed < length)
	{
		remaining = length - completed;
		src = (tx_data != NULL) ? (tx_data + completed) : tx_dummy;
		write_units = 0U;
		for (;;)
		{
			driver_status = SPI_TryWriteFrame(&ctx->spi_handle, src,
				(uint32_t)remaining, &write_units);
			if (driver_status == STATUS_OK)
			{
				if ((write_units == 0U) || ((size_t)write_units > remaining))
				{
					stm32f4_spi_abort(ctx);
					return FW_STATUS_ERROR;
				}
				break;
			}
			if (driver_status != STATUS_BUSY)
			{
				stm32f4_spi_abort(ctx);
				return STM32F4_HAL_StatusFromDriver(driver_status);
			}
			if (timeout_ms == 0U)
			{
				*transferred = completed;
				stm32f4_spi_abort(ctx);
				return FW_STATUS_TIMEOUT;
			}
			if (use_deadline)
			{
				status = stm32f4_spi_deadline_reached(start_ms, timeout_ms, &reached);
				if (status != FW_STATUS_OK)
				{
					stm32f4_spi_abort(ctx);
					return status;
				}
				if (reached)
				{
					*transferred = completed;
					stm32f4_spi_abort(ctx);
					return FW_STATUS_TIMEOUT;
				}
			}
		}

		dst = (rx_data != NULL) ? (rx_data + completed) : rx_dummy;
		capacity = (rx_data != NULL) ? (uint32_t)remaining : 1U;
		read_units = 0U;
		for (;;)
		{
			driver_status = SPI_TryReadFrame(&ctx->spi_handle, dst, capacity,
				&read_units);
			if (driver_status == STATUS_OK)
			{
				if ((read_units == 0U) || ((size_t)read_units > remaining))
				{
					stm32f4_spi_abort(ctx);
					return FW_STATUS_ERROR;
				}
				break;
			}
			if (driver_status != STATUS_BUSY)
			{
				stm32f4_spi_abort(ctx);
				return STM32F4_HAL_StatusFromDriver(driver_status);
			}
			if (timeout_ms == 0U)
			{
				*transferred = completed;
				stm32f4_spi_abort(ctx);
				return FW_STATUS_TIMEOUT;
			}
			if (use_deadline)
			{
				status = stm32f4_spi_deadline_reached(start_ms, timeout_ms, &reached);
				if (status != FW_STATUS_OK)
				{
					stm32f4_spi_abort(ctx);
					return status;
				}
				if (reached)
				{
					*transferred = completed;
					stm32f4_spi_abort(ctx);
					return FW_STATUS_TIMEOUT;
				}
			}
		}

		if (read_units != write_units)
		{
			stm32f4_spi_abort(ctx);
			return FW_STATUS_ERROR;
		}
		completed += (size_t)read_units;
	}

	// wait for BSY to fall so the last frame has left the shift register (D-031)
	for (;;)
	{
		if (SPI_GetFlagStatus(ctx->spi_handle.spi_regs, SPI_BUSY_FLAG) !=
			(uint8_t)FLAG_SET)
		{
			*transferred = length;
			stm32f4_spi_release(ctx);
			return FW_STATUS_OK;
		}
		if (timeout_ms == 0U)
		{
			*transferred = length;
			stm32f4_spi_abort(ctx);
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_spi_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				stm32f4_spi_abort(ctx);
				return status;
			}
			if (reached)
			{
				*transferred = length;
				stm32f4_spi_abort(ctx);
				return FW_STATUS_TIMEOUT;
			}
		}
	}
}

/*
 * STM32F4_SPI_OPS
 * Exported const ops table.
 */
const HAL_SPI_Ops_t STM32F4_SPI_Ops =
{
	.init = stm32f4_spi_init,
	.configure = stm32f4_spi_configure,
	.transfer = stm32f4_spi_transfer,
};

/*
 * STM32F4_SPI_ContextInit
 */
FW_Status_t STM32F4_SPI_ContextInit(STM32F4_SPI_Context_t *ctx,
	STM32F4_SPI_Instance_t instance)
{
	if ((ctx == NULL) || !stm32f4_spi_instance_valid(instance))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx->instance = instance;
	ctx->is_initialized = false;
	ctx->is_configured = false;
	ctx->is_busy = false;
	stm32f4_spi_reset_driver_handle(ctx);

	return FW_STATUS_OK;
}
