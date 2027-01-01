/**
 * @file    stm32f4_hal_uart.c
 * @brief   STM32F446RE platform UART HAL backend implementation.
 * @ingroup platform_stm32f4
 *
 * Synchronous, task-context UART backend over the STM32F446RE USART driver.
 * Waiting loops poll the driver's non-blocking primitives and enforce
 * timeout_ms with the platform-private active TIM5 helper and Common
 * wrap-safe time helpers; the driver's fixed USART_TIMEOUT_LOOPS budget is
 * never used on this path.
 */

#include "stm32f4_hal_uart.h"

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
 * @sUartInstanceTable
 * Maps portable instance IDs to STM32F446RE USART/UART base addresses.
 */
static USART_RegDef_t *const sUartInstanceTable[STM32F4_UART_INSTANCE_COUNT] =
{
	USART1, USART2, USART3, UART4, UART5, USART6
};

/* @brief Returns whether an instance ID is valid and maps to the expected base. */
static bool stm32f4_uart_instance_valid(STM32F4_UART_Instance_t instance)
{
	return ((uint32_t)instance < (uint32_t)STM32F4_UART_INSTANCE_COUNT);
}

/* @brief Validates the instance binding and context base address. */
static bool stm32f4_uart_context_valid(const STM32F4_UART_Context_t *ctx)
{
	if ((ctx == NULL) || !stm32f4_uart_instance_valid(ctx->instance))
	{
		return false;
	}

	return (ctx->usart_handle.usart_regs == sUartInstanceTable[ctx->instance]);
}

/* @brief Resets the driver handle fields owned by this backend to the idle state. */
static void stm32f4_uart_reset_driver_handle(STM32F4_UART_Context_t *ctx)
{
	USART_Handle_t *driver_handle = &ctx->usart_handle;

	driver_handle->usart_regs = sUartInstanceTable[ctx->instance];
	driver_handle->config.mode = 0U;
	driver_handle->config.reserved_0[0] = 0U;
	driver_handle->config.reserved_0[1] = 0U;
	driver_handle->config.reserved_0[2] = 0U;
	driver_handle->config.baud = 0U;
	driver_handle->config.stop_bits = 0U;
	driver_handle->config.word_length = 0U;
	driver_handle->config.parity_control = 0U;
	driver_handle->config.hw_flow_control = 0U;
	driver_handle->tx_buffer = NULL;
	driver_handle->rx_buffer = NULL;
	driver_handle->tx_len = 0U;
	driver_handle->rx_len = 0U;
	driver_handle->event_callback = NULL;
	driver_handle->user_context = NULL;
	driver_handle->tx_busy_state = USART_READY;
	driver_handle->rx_busy_state = USART_READY;
	driver_handle->reserved_1[0] = 0U;
	driver_handle->reserved_1[1] = 0U;
}

/* @brief Maps a portable configuration to the USART driver config, validating every field. */
static bool stm32f4_uart_map_config(const HAL_UART_Config_t *config,
									USART_Config_t *driver_config)
{
	if ((config == NULL) || (driver_config == NULL) || (config->baud_rate == 0U))
	{
		return false;
	}
	if ((config->mode != HAL_UART_MODE_RX) &&
		(config->mode != HAL_UART_MODE_TX) &&
		(config->mode != HAL_UART_MODE_TX_RX))
	{
		return false;
	}
	if (config->data_bits != HAL_UART_DATA_BITS_8)
	{
		return false;
	}
	if ((config->parity != HAL_UART_PARITY_NONE) &&
		(config->parity != HAL_UART_PARITY_EVEN) &&
		(config->parity != HAL_UART_PARITY_ODD))
	{
		return false;
	}
	if ((config->stop_bits != HAL_UART_STOP_BITS_1) &&
		(config->stop_bits != HAL_UART_STOP_BITS_2))
	{
		return false;
	}
	if ((config->flow_control != HAL_UART_FLOW_CONTROL_NONE) &&
		(config->flow_control != HAL_UART_FLOW_CONTROL_CTS) &&
		(config->flow_control != HAL_UART_FLOW_CONTROL_RTS) &&
		(config->flow_control != HAL_UART_FLOW_CONTROL_CTS_RTS))
	{
		return false;
	}

	driver_config->reserved_0[0] = 0U;
	driver_config->reserved_0[1] = 0U;
	driver_config->reserved_0[2] = 0U;
	driver_config->baud = config->baud_rate;

	switch (config->mode)
	{
		case HAL_UART_MODE_RX:
			driver_config->mode = USART_MODE_ONLY_RX;
			break;
		case HAL_UART_MODE_TX:
			driver_config->mode = USART_MODE_ONLY_TX;
			break;
		case HAL_UART_MODE_TX_RX:
			driver_config->mode = USART_MODE_TXRX;
			break;
	}

	switch (config->stop_bits)
	{
		case HAL_UART_STOP_BITS_1:
			driver_config->stop_bits = USART_STOPBITS_1;
			break;
		case HAL_UART_STOP_BITS_2:
			driver_config->stop_bits = USART_STOPBITS_2;
			break;
	}

	// HAL data bits are 8: no parity uses an 8-bit hardware word; with parity the
	// parity bit occupies the top bit, so the hardware word is 9 bits (8 data + parity)
	if (config->parity == HAL_UART_PARITY_NONE)
	{
		driver_config->word_length = USART_WORDLEN_8BITS;
		driver_config->parity_control = USART_PARITY_DISABLE;
	}
	else
	{
		driver_config->word_length = USART_WORDLEN_9BITS;
		driver_config->parity_control = (config->parity == HAL_UART_PARITY_EVEN) ?
			USART_PARITY_EN_EVEN : USART_PARITY_EN_ODD;
	}

	switch (config->flow_control)
	{
		case HAL_UART_FLOW_CONTROL_NONE:
			driver_config->hw_flow_control = USART_HW_FLOW_CTRL_NONE;
			break;
		case HAL_UART_FLOW_CONTROL_CTS:
			driver_config->hw_flow_control = USART_HW_FLOW_CTRL_CTS;
			break;
		case HAL_UART_FLOW_CONTROL_RTS:
			driver_config->hw_flow_control = USART_HW_FLOW_CTRL_RTS;
			break;
		case HAL_UART_FLOW_CONTROL_CTS_RTS:
			driver_config->hw_flow_control = USART_HW_FLOW_CTRL_CTS_RTS;
			break;
	}

	return true;
}

/* @brief Returns whether the configured/requested mode has a transmitter. */
static bool stm32f4_uart_mode_has_tx(HAL_UART_Mode_t mode)
{
	return ((mode == HAL_UART_MODE_TX) || (mode == HAL_UART_MODE_TX_RX));
}

/* @brief Returns whether the configured mode has a receiver. */
static bool stm32f4_uart_mode_has_rx(HAL_UART_Mode_t mode)
{
	return ((mode == HAL_UART_MODE_RX) || (mode == HAL_UART_MODE_TX_RX));
}

/* @brief Atomically claims the per-context operation slot; returns BUSY if held. */
static FW_Status_t stm32f4_uart_acquire(STM32F4_UART_Context_t *ctx)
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
static void stm32f4_uart_release(STM32F4_UART_Context_t *ctx)
{
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	ctx->is_busy = false;
	Driver_ExitCriticalSection(primask);
}

/* @brief Starts a finite deadline and requires an active platform timebase. */
static FW_Status_t stm32f4_uart_deadline_start(uint32_t timeout_ms,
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
static FW_Status_t stm32f4_uart_deadline_reached(uint32_t start_ms,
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

/* @brief Pre-validates baud representability without touching USART hardware. */
static FW_Status_t stm32f4_uart_prevalidate_baud(const STM32F4_UART_Context_t *ctx,
	uint32_t baud_rate)
{
	uint32_t pclk;
	uint32_t brr;

	if ((ctx->instance == STM32F4_UART_INSTANCE_USART1) ||
		(ctx->instance == STM32F4_UART_INSTANCE_USART6))
	{
		pclk = RCC_GetPCLK2Value();
	}
	else
	{
		pclk = RCC_GetPCLK1Value();
	}
	if (pclk == 0U)
	{
		return FW_STATUS_ERROR;
	}
	if (USART_ComputeBRR(pclk, baud_rate, 0U, &brr) != STATUS_OK)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	return FW_STATUS_OK;
}

/* @brief Backend init: validates the binding and enables the USART peripheral clock. */
static FW_Status_t stm32f4_uart_init(void *context)
{
	STM32F4_UART_Context_t *ctx = (STM32F4_UART_Context_t *)context;
	Status_t driver_status;
	uint32_t primask;

	if (!stm32f4_uart_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	if (ctx->is_initialized)
	{
		Driver_ExitCriticalSection(primask);
		return FW_STATUS_BUSY;
	}
	if (ctx->is_busy)
	{
		Driver_ExitCriticalSection(primask);
		return FW_STATUS_BUSY;
	}
	ctx->is_busy = true;
	Driver_ExitCriticalSection(primask);

	driver_status = USART_PeripheralClockControl(ctx->usart_handle.usart_regs, ENABLE);
	if (driver_status != STATUS_OK)
	{
		stm32f4_uart_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	stm32f4_uart_reset_driver_handle(ctx);
	ctx->mode = HAL_UART_MODE_TX_RX;
	ctx->is_configured = false;
	ctx->is_initialized = true;

	primask = Driver_EnterCriticalSection();
	ctx->is_busy = false;
	Driver_ExitCriticalSection(primask);
	return FW_STATUS_OK;
}

/* @brief Backend configure: validates portable config, programs the driver, and enables UE. */
static FW_Status_t stm32f4_uart_configure(void *context,
											const HAL_UART_Config_t *config)
{
	STM32F4_UART_Context_t *ctx = (STM32F4_UART_Context_t *)context;
	USART_Config_t driver_config;
	Status_t driver_status;
	FW_Status_t status;

	if ((ctx == NULL) || (config == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_uart_context_valid(ctx))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!ctx->is_initialized)
	{
		return FW_STATUS_ERROR;
	}
	if (!stm32f4_uart_map_config(config, &driver_config))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	// reject unrepresentable baud/config and busy before mutating the active configuration
	status = stm32f4_uart_prevalidate_baud(ctx, config->baud_rate);
	if (status != FW_STATUS_OK)
	{
		return status;
	}
	if (stm32f4_uart_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}

	// from here on the hardware is mutated; an apply-stage failure leaves it disabled/unconfigured
	ctx->is_configured = false;
	ctx->usart_handle.usart_regs = sUartInstanceTable[ctx->instance];
	ctx->usart_handle.config = driver_config;

	driver_status = USART_Init(&ctx->usart_handle);
	if (driver_status != STATUS_OK)
	{
		// best-effort rollback: keep the peripheral disabled and the handle idle
		(void)USART_PeripheralControl(ctx->usart_handle.usart_regs, DISABLE);
		(void)USART_CloseTransmission(&ctx->usart_handle);
		(void)USART_CloseReception(&ctx->usart_handle);
		stm32f4_uart_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	driver_status = USART_PeripheralControl(ctx->usart_handle.usart_regs, ENABLE);
	if (driver_status != STATUS_OK)
	{
		(void)USART_PeripheralControl(ctx->usart_handle.usart_regs, DISABLE);
		stm32f4_uart_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	ctx->mode = config->mode;
	ctx->is_configured = true;
	stm32f4_uart_release(ctx);
	return FW_STATUS_OK;
}

/* @brief Backend write: polls non-blocking frames until complete or deadline. */
static FW_Status_t stm32f4_uart_write(void *context,
										const uint8_t *data,
										size_t length,
										uint32_t timeout_ms,
										size_t *transferred)
{
	STM32F4_UART_Context_t *ctx = (STM32F4_UART_Context_t *)context;
	size_t sent = 0U;
	size_t remaining;
	uint32_t consumed;
	uint32_t start_ms = 0U;
	bool use_deadline = false;
	bool reached = false;
	FW_Status_t status;
	Status_t driver_status;

	if ((ctx == NULL) || (transferred == NULL) ||
		((data == NULL) && (length > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_uart_context_valid(ctx))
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
	if (!stm32f4_uart_mode_has_tx(ctx->mode))
	{
		return FW_STATUS_NOT_SUPPORTED;
	}
	if (stm32f4_uart_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}

	if (length == 0U)
	{
		*transferred = 0U;
		stm32f4_uart_release(ctx);
		return FW_STATUS_OK;
	}

	status = stm32f4_uart_deadline_start(timeout_ms, &start_ms, &use_deadline);
	if (status != FW_STATUS_OK)
	{
		stm32f4_uart_release(ctx);
		return status;
	}

	// clear any stale TC before the transfer so completion reflects this write
	driver_status = USART_ClearFlag(ctx->usart_handle.usart_regs, USART_FLAG_TC);
	if (driver_status != STATUS_OK)
	{
		stm32f4_uart_release(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	while (sent < length)
	{
		remaining = length - sent;
		consumed = 0U;
		driver_status = USART_TryWriteFrame(&ctx->usart_handle, data + sent,
			(uint32_t)remaining, &consumed);
		if (driver_status == STATUS_OK)
		{
			if ((consumed == 0U) || ((size_t)consumed > remaining))
			{
				stm32f4_uart_release(ctx);
				return FW_STATUS_ERROR;
			}
			sent += (size_t)consumed;
			continue;
		}
		if (driver_status != STATUS_BUSY)
		{
			stm32f4_uart_release(ctx);
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}

		if (timeout_ms == 0U)
		{
			*transferred = sent;
			stm32f4_uart_release(ctx);
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_uart_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				stm32f4_uart_release(ctx);
				return status;
			}
			if (reached)
			{
				*transferred = sent;
				stm32f4_uart_release(ctx);
				return FW_STATUS_TIMEOUT;
			}
		}
	}

	for (;;)
	{
		if (USART_GetFlagStatus(ctx->usart_handle.usart_regs, USART_FLAG_TC) ==
			(uint8_t)FLAG_SET)
		{
			*transferred = length;
			stm32f4_uart_release(ctx);
			return FW_STATUS_OK;
		}

		if (timeout_ms == 0U)
		{
			*transferred = sent;
			stm32f4_uart_release(ctx);
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_uart_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				stm32f4_uart_release(ctx);
				return status;
			}
			if (reached)
			{
				*transferred = sent;
				stm32f4_uart_release(ctx);
				return FW_STATUS_TIMEOUT;
			}
		}
	}
}

/* @brief Backend read: polls non-blocking frames until capacity or deadline. */
static FW_Status_t stm32f4_uart_read(void *context,
										uint8_t *data,
										size_t capacity,
										uint32_t timeout_ms,
										size_t *received)
{
	STM32F4_UART_Context_t *ctx = (STM32F4_UART_Context_t *)context;
	size_t got_total = 0U;
	size_t remaining;
	uint32_t got;
	uint32_t start_ms = 0U;
	bool use_deadline = false;
	bool reached = false;
	FW_Status_t status;
	Status_t driver_status;

	if ((ctx == NULL) || (received == NULL) ||
		((data == NULL) && (capacity > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!stm32f4_uart_context_valid(ctx))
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
	if (!stm32f4_uart_mode_has_rx(ctx->mode))
	{
		return FW_STATUS_NOT_SUPPORTED;
	}
	if (stm32f4_uart_acquire(ctx) != FW_STATUS_OK)
	{
		return FW_STATUS_BUSY;
	}

	if (capacity == 0U)
	{
		*received = 0U;
		stm32f4_uart_release(ctx);
		return FW_STATUS_OK;
	}

	status = stm32f4_uart_deadline_start(timeout_ms, &start_ms, &use_deadline);
	if (status != FW_STATUS_OK)
	{
		stm32f4_uart_release(ctx);
		return status;
	}

	while (got_total < capacity)
	{
		remaining = capacity - got_total;
		got = 0U;
		driver_status = USART_TryReadFrame(&ctx->usart_handle, data + got_total,
			(uint32_t)remaining, &got);
		if (driver_status == STATUS_OK)
		{
			if ((got == 0U) || ((size_t)got > remaining))
			{
				stm32f4_uart_release(ctx);
				return FW_STATUS_ERROR;
			}
			got_total += (size_t)got;
			continue;
		}
		if (driver_status != STATUS_BUSY)
		{
			// line errors and driver failures abort without publishing a partial count
			stm32f4_uart_release(ctx);
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}

		if (timeout_ms == 0U)
		{
			*received = got_total;
			stm32f4_uart_release(ctx);
			return FW_STATUS_TIMEOUT;
		}
		if (use_deadline)
		{
			status = stm32f4_uart_deadline_reached(start_ms, timeout_ms, &reached);
			if (status != FW_STATUS_OK)
			{
				stm32f4_uart_release(ctx);
				return status;
			}
			if (reached)
			{
				*received = got_total;
				stm32f4_uart_release(ctx);
				return FW_STATUS_TIMEOUT;
			}
		}
	}

	*received = capacity;
	stm32f4_uart_release(ctx);
	return FW_STATUS_OK;
}

/*
 * STM32F4_UART_OPS
 * Exported const ops table.
 */
const HAL_UART_Ops_t STM32F4_UART_Ops =
{
	.init = stm32f4_uart_init,
	.configure = stm32f4_uart_configure,
	.write = stm32f4_uart_write,
	.read = stm32f4_uart_read,
};

/*
 * STM32F4_UART_ContextInit
 */
FW_Status_t STM32F4_UART_ContextInit(STM32F4_UART_Context_t *ctx,
										STM32F4_UART_Instance_t instance)
{
	USART_Handle_t *driver_handle;

	if ((ctx == NULL) || !stm32f4_uart_instance_valid(instance))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx->instance = instance;
	ctx->mode = HAL_UART_MODE_TX_RX;
	ctx->is_initialized = false;
	ctx->is_configured = false;
	ctx->is_busy = false;
	ctx->reserved[0] = 0U;
	ctx->reserved[1] = 0U;
	ctx->reserved[2] = 0U;
	stm32f4_uart_reset_driver_handle(ctx);
	driver_handle = &ctx->usart_handle;
	driver_handle->usart_regs = sUartInstanceTable[instance];

	return FW_STATUS_OK;
}
