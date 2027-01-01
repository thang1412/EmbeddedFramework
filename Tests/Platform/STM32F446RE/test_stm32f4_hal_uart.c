/**
 * @file    test_stm32f4_hal_uart.c
 * @brief   Host tests for STM32F446RE UART HAL backend logic with driver stubs.
 * @ingroup tests_unit
 *
 * Compiles the backend with stubbed USART driver, critical-section, and
 * platform-time helper symbols. Exercises context init, instance/state
 * validation, configuration mapping and rollback, write/read polling and
 * partial counts, timeout 0/forever/finite semantics, inactive-timebase
 * failure, line-error propagation, and per-handle busy rejection without
 * hardware.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"

#include "stm32f4_hal_uart.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_rcc_driver.h"
#include "stm32f446xx_usart_driver.h"

/* Stub control state for one test scenario. */
typedef struct
{
	Status_t	clock_status;
	Status_t	init_status;
	Status_t	enable_status;
	Status_t	clear_tc_status;
	Status_t	read_status_override;
	Status_t	compute_brr_status;
	uint8_t		tc_flag;
	uint32_t	write_accept_remaining;
	uint32_t	write_busy_responses;
	uint32_t	read_available_remaining;
	uint32_t	read_busy_responses;
	uint32_t	read_busy_forever;
	uint8_t		read_fill_byte;
	FW_Status_t	time_status;
	uint32_t	now_ms;
	uint32_t	time_step_ms;

	uint32_t		clock_calls;
	uint32_t		init_calls;
	uint32_t		enable_calls;
	uint32_t		disable_calls;
	uint32_t		close_tx_calls;
	uint32_t		close_rx_calls;
	uint32_t		clear_tc_calls;
	uint32_t		compute_brr_calls;
	uint32_t		try_write_calls;
	uint32_t		try_read_calls;
	uint32_t		tc_poll_calls;
	uint32_t		time_calls;
	USART_Config_t	last_config;
	USART_RegDef_t	*last_regs;
} stub_state_t;

static stub_state_t sStub;

static void stub_reset(void)
{
	sStub.clock_status = STATUS_OK;
	sStub.init_status = STATUS_OK;
	sStub.enable_status = STATUS_OK;
	sStub.clear_tc_status = STATUS_OK;
	sStub.read_status_override = STATUS_OK;
	sStub.compute_brr_status = STATUS_OK;
	sStub.tc_flag = (uint8_t)FLAG_SET;
	sStub.write_accept_remaining = 0U;
	sStub.write_busy_responses = 0U;
	sStub.read_available_remaining = 0U;
	sStub.read_busy_responses = 0U;
	sStub.read_busy_forever = 0U;
	sStub.read_fill_byte = 0x55U;
	sStub.time_status = FW_STATUS_OK;
	sStub.now_ms = 0U;
	sStub.time_step_ms = 0U;
	sStub.clock_calls = 0U;
	sStub.init_calls = 0U;
	sStub.enable_calls = 0U;
	sStub.disable_calls = 0U;
	sStub.close_tx_calls = 0U;
	sStub.close_rx_calls = 0U;
	sStub.clear_tc_calls = 0U;
	sStub.compute_brr_calls = 0U;
	sStub.try_write_calls = 0U;
	sStub.try_read_calls = 0U;
	sStub.tc_poll_calls = 0U;
	sStub.time_calls = 0U;
	sStub.last_regs = NULL;
}

static HAL_UART_Config_t make_config(void)
{
	HAL_UART_Config_t config =
	{
		.baud_rate = 115200U,
		.mode = HAL_UART_MODE_TX_RX,
		.data_bits = HAL_UART_DATA_BITS_8,
		.parity = HAL_UART_PARITY_NONE,
		.stop_bits = HAL_UART_STOP_BITS_1,
		.flow_control = HAL_UART_FLOW_CONTROL_NONE,
	};

	return config;
}

static FW_Status_t setup_ready(STM32F4_UART_Context_t *ctx, HAL_UART_Handle_t *handle,
	const HAL_UART_Config_t *config)
{
	if (STM32F4_UART_ContextInit(ctx, STM32F4_UART_INSTANCE_USART2) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	handle->ops = &STM32F4_UART_Ops;
	handle->context = ctx;
	if (HAL_UART_Init(handle) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	if (HAL_UART_Configure(handle, config) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	return FW_STATUS_OK;
}

static int test_context_init(void)
{
	STM32F4_UART_Context_t ctx;

	if (STM32F4_UART_ContextInit(NULL, STM32F4_UART_INSTANCE_USART2) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 1;
	}
	if (STM32F4_UART_ContextInit(&ctx, STM32F4_UART_INSTANCE_COUNT) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (STM32F4_UART_ContextInit(&ctx, (STM32F4_UART_Instance_t)99) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	if (STM32F4_UART_ContextInit(&ctx, STM32F4_UART_INSTANCE_USART2) !=
		FW_STATUS_OK)
	{
		return 4;
	}
	if ((ctx.usart_handle.usart_regs != USART2) ||
		(ctx.instance != STM32F4_UART_INSTANCE_USART2) ||
		ctx.is_initialized || ctx.is_configured || ctx.is_busy)
	{
		return 5;
	}
	if (ctx.usart_handle.tx_buffer != NULL ||
		ctx.usart_handle.rx_buffer != NULL ||
		ctx.usart_handle.event_callback != NULL ||
		(ctx.usart_handle.tx_busy_state != USART_READY) ||
		(ctx.usart_handle.rx_busy_state != USART_READY))
	{
		return 6;
	}

	return 0;
}

static int test_init_lifecycle(void)
{
	STM32F4_UART_Context_t ctx;
	HAL_UART_Handle_t handle;
	FW_Status_t st;

	stub_reset();
	if (STM32F4_UART_ContextInit(&ctx, STM32F4_UART_INSTANCE_USART2) != FW_STATUS_OK)
	{
		return 1;
	}
	handle.ops = &STM32F4_UART_Ops;
	handle.context = &ctx;

	if (HAL_UART_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (STM32F4_UART_Ops.init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	/* Corrupted binding is rejected before touching the driver. */
	ctx.usart_handle.usart_regs = USART1;
	if (STM32F4_UART_Ops.init(&ctx) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}
	ctx.usart_handle.usart_regs = USART2;

	sStub.clock_status = STATUS_ERROR;
	st = HAL_UART_Init(&handle);
	if (st != FW_STATUS_ERROR)
	{
		return 5;
	}
	if (ctx.is_initialized)
	{
		return 6;
	}
	if (ctx.is_busy)
	{
		return 7;
	}

	sStub.clock_status = STATUS_OK;
	st = HAL_UART_Init(&handle);
	if ((st != FW_STATUS_OK) || !ctx.is_initialized)
	{
		return 8;
	}
	st = HAL_UART_Init(&handle);
	if (st != FW_STATUS_BUSY)
	{
		return 9;
	}
	if (sStub.clock_calls != 2U)
	{
		return 10;
	}

	/* Manual busy state rejects init without touching hardware. */
	ctx.is_initialized = false;
	ctx.is_busy = true;
	st = STM32F4_UART_Ops.init(&ctx);
	if (st != FW_STATUS_BUSY)
	{
		return 11;
	}
	ctx.is_busy = false;

	return 0;
}

static int test_configure_mapping_and_rollback(void)
{
	STM32F4_UART_Context_t ctx;
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = make_config();
	FW_Status_t st;
	uint32_t init_calls_before;
	uint32_t enable_calls_before;
	uint32_t disable_calls_before;

	stub_reset();
	if (STM32F4_UART_ContextInit(&ctx, STM32F4_UART_INSTANCE_USART2) != FW_STATUS_OK)
	{
		return 1;
	}
	handle.ops = &STM32F4_UART_Ops;
	handle.context = &ctx;

	/* Uninitialized configure returns ERROR. */
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_ERROR)
	{
		return 2;
	}
	if (HAL_UART_Init(&handle) != FW_STATUS_OK)
	{
		return 3;
	}
	if (HAL_UART_Configure(&handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}

	/* Invalid field values are rejected before USART_Init. */
	config.baud_rate = 0U;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	config = make_config();
	config.mode = (HAL_UART_Mode_t)9;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	config = make_config();
	config.data_bits = (HAL_UART_DataBits_t)5;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	config = make_config();
	config.parity = (HAL_UART_Parity_t)7;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	config = make_config();
	config.stop_bits = (HAL_UART_StopBits_t)3;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	config = make_config();
	config.flow_control = (HAL_UART_FlowControl_t)9;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	if (sStub.init_calls != 0U)
	{
		return 11;
	}

	/* 8N1 RX-only mapping. */
	config = make_config();
	config.mode = HAL_UART_MODE_RX;
	st = HAL_UART_Configure(&handle, &config);
	if ((st != FW_STATUS_OK) || !ctx.is_configured ||
		(ctx.mode != HAL_UART_MODE_RX) || (sStub.init_calls != 1U) ||
		(sStub.enable_calls != 1U))
	{
		return 12;
	}
	if ((sStub.last_config.mode != USART_MODE_ONLY_RX) ||
		(sStub.last_config.baud != 115200U) ||
		(sStub.last_config.stop_bits != USART_STOPBITS_1) ||
		(sStub.last_config.word_length != USART_WORDLEN_8BITS) ||
		(sStub.last_config.parity_control != USART_PARITY_DISABLE) ||
		(sStub.last_config.hw_flow_control != USART_HW_FLOW_CTRL_NONE))
	{
		return 13;
	}

	/* 8E2 TX-only with CTS_RTS maps to 9-bit hardware word + even parity. */
	config = make_config();
	config.mode = HAL_UART_MODE_TX;
	config.parity = HAL_UART_PARITY_EVEN;
	config.stop_bits = HAL_UART_STOP_BITS_2;
	config.flow_control = HAL_UART_FLOW_CONTROL_CTS_RTS;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 14;
	}
	if ((sStub.last_config.mode != USART_MODE_ONLY_TX) ||
		(sStub.last_config.stop_bits != USART_STOPBITS_2) ||
		(sStub.last_config.word_length != USART_WORDLEN_9BITS) ||
		(sStub.last_config.parity_control != USART_PARITY_EN_EVEN) ||
		(sStub.last_config.hw_flow_control != USART_HW_FLOW_CTRL_CTS_RTS))
	{
		return 15;
	}

	/* 8O1 TX_RX explains odd parity and RTS flow control. */
	config = make_config();
	config.mode = HAL_UART_MODE_TX_RX;
	config.parity = HAL_UART_PARITY_ODD;
	config.flow_control = HAL_UART_FLOW_CONTROL_RTS;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 16;
	}
	if ((sStub.last_config.mode != USART_MODE_TXRX) ||
		(sStub.last_config.parity_control != USART_PARITY_EN_ODD) ||
		(sStub.last_config.hw_flow_control != USART_HW_FLOW_CTRL_RTS))
	{
		return 17;
	}

	/* USART_Init failure rolls back to unconfigured and disables UE. */
	config = make_config();
	sStub.init_status = STATUS_ERROR;
	sStub.init_calls = 0U;
	sStub.enable_calls = 0U;
	sStub.disable_calls = 0U;
	sStub.close_tx_calls = 0U;
	sStub.close_rx_calls = 0U;
	st = HAL_UART_Configure(&handle, &config);
	if ((st != FW_STATUS_ERROR) || ctx.is_configured || ctx.is_busy ||
		(sStub.disable_calls != 1U) || (sStub.close_tx_calls != 1U) ||
		(sStub.close_rx_calls != 1U) || (sStub.enable_calls != 0U))
	{
		return 18;
	}

	/* UE enable failure rolls back and reports mapped status. */
	sStub.init_status = STATUS_OK;
	sStub.enable_status = STATUS_BUSY;
	sStub.enable_calls = 0U;
	sStub.disable_calls = 0U;
	st = HAL_UART_Configure(&handle, &config);
	if ((st != FW_STATUS_BUSY) || ctx.is_configured || ctx.is_busy ||
		(sStub.enable_calls != 1U) || (sStub.disable_calls != 1U))
	{
		return 19;
	}

	/* Failed configure is retryable. */
	sStub.enable_status = STATUS_OK;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 20;
	}

	/* Pre-apply validation failure keeps the active configuration untouched. */
	init_calls_before = sStub.init_calls;
	enable_calls_before = sStub.enable_calls;
	disable_calls_before = sStub.disable_calls;
	config.baud_rate = 0U;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 21;
	}
	if (!ctx.is_configured || (ctx.mode != HAL_UART_MODE_TX_RX) ||
		(sStub.init_calls != init_calls_before) ||
		(sStub.enable_calls != enable_calls_before) ||
		(sStub.disable_calls != disable_calls_before))
	{
		return 22;
	}

	/* Unrepresentable baud is rejected before USART_Init/disable. */
	config = make_config();
	sStub.compute_brr_status = STATUS_INVALID_PARAM;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 23;
	}
	if (!ctx.is_configured || (ctx.mode != HAL_UART_MODE_TX_RX) ||
		(sStub.init_calls != init_calls_before) ||
		(sStub.enable_calls != enable_calls_before) ||
		(sStub.disable_calls != disable_calls_before) ||
		(sStub.compute_brr_calls == 0U))
	{
		return 24;
	}
	sStub.compute_brr_status = STATUS_OK;

	/* Busy context rejects configure and keeps the active configuration. */
	ctx.is_busy = true;
	init_calls_before = sStub.init_calls;
	enable_calls_before = sStub.enable_calls;
	disable_calls_before = sStub.disable_calls;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_BUSY)
	{
		return 25;
	}
	if (!ctx.is_configured || (ctx.mode != HAL_UART_MODE_TX_RX) ||
		(sStub.init_calls != init_calls_before) ||
		(sStub.enable_calls != enable_calls_before) ||
		(sStub.disable_calls != disable_calls_before))
	{
		return 26;
	}
	ctx.is_busy = false;

	return 0;
}

static int test_write_basic_and_modes(void)
{
	STM32F4_UART_Context_t ctx;
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = make_config();
	uint8_t tx[3] = { 0x11U, 0x22U, 0x33U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}
	sStub.write_accept_remaining = 10U;
	sStub.tc_flag = (uint8_t)FLAG_SET;

	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(tx)) ||
		(sStub.try_write_calls != 3U) || (sStub.clear_tc_calls != 1U) ||
		(sStub.time_calls != 0U))
	{
		return 2;
	}

	count = 0xDEADU;
	st = HAL_UART_Write(&handle, NULL, 0U, 5U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U) ||
		(sStub.try_write_calls != 3U) || (sStub.time_calls != 0U))
	{
		return 3;
	}

	/* TX-only context rejects read; RX-only context rejects write. */
	config.mode = HAL_UART_MODE_TX;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 4;
	}
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(tx)))
	{
		return 5;
	}
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_NOT_SUPPORTED) || (count != 0xDEADU))
	{
		return 6;
	}

	config.mode = HAL_UART_MODE_RX;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 7;
	}
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_NOT_SUPPORTED) || (count != 0xDEADU))
	{
		return 8;
	}

	config.mode = HAL_UART_MODE_TX_RX;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 9;
	}

	/* Unconfigured/reinitialized context returns ERROR. */
	ctx.is_configured = false;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU))
	{
		return 10;
	}

	/* Boundary validation. */
	ctx.is_configured = true;
	if (HAL_UART_Write(NULL, tx, sizeof(tx), 0U, &count) != FW_STATUS_INVALID_PARAM)
	{
		return 11;
	}
	if (STM32F4_UART_Ops.write(&ctx, tx, sizeof(tx), 0U, NULL) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 12;
	}
	if (HAL_UART_Write(&handle, NULL, 1U, 0U, &count) != FW_STATUS_INVALID_PARAM)
	{
		return 13;
	}
#if defined(SIZE_MAX) && (SIZE_MAX > 0xFFFFFFFFU)
	if (HAL_UART_Write(&handle, tx, (size_t)0xFFFFFFFFU + 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 14;
	}
#endif

	/* Busy context rejects write. */
	ctx.is_busy = true;
	count = 0xDEADU;
	if (HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count) != FW_STATUS_BUSY)
	{
		return 15;
	}
	ctx.is_busy = false;

	/* Driver error propagation leaves count unchanged. */
	sStub.write_accept_remaining = 0U;
	sStub.clear_tc_status = STATUS_INVALID_PARAM;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_INVALID_PARAM) || (count != 0xDEADU))
	{
		return 16;
	}

	return 0;
}

static int test_write_timeouts(void)
{
	STM32F4_UART_Context_t ctx;
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = make_config();
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	/* Timeout 0 with no TXE returns TIMEOUT without time reads. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}
	sStub.write_accept_remaining = 0U;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) || (sStub.time_calls != 0U))
	{
		return 2;
	}

	/* Timeout 0 accepts one frame then reports partial count. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 3;
	}
	sStub.write_accept_remaining = 1U;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 1U) || (sStub.time_calls != 0U))
	{
		return 4;
	}

	/* Timeout 0 with all frames accepted but TC not set reports length accepted. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 5;
	}
	sStub.write_accept_remaining = 10U;
	sStub.tc_flag = (uint8_t)FLAG_RESET;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != sizeof(tx)) ||
		(sStub.time_calls != 0U))
	{
		return 6;
	}

	/* Finite timeout reached reports 0/partial and uses only active timebase. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 7;
	}
	sStub.write_accept_remaining = 0U;
	sStub.time_step_ms = 3U;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) || (sStub.time_calls < 2U))
	{
		return 8;
	}

	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 9;
	}
	sStub.write_accept_remaining = 2U;
	sStub.time_step_ms = 2U;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U) || (sStub.time_calls < 2U))
	{
		return 10;
	}

	/* Finite timeout with all frames accepted but TC never set reports length. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 11;
	}
	sStub.write_accept_remaining = 10U;
	sStub.tc_flag = (uint8_t)FLAG_RESET;
	sStub.time_step_ms = 3U;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != sizeof(tx)) ||
		(sStub.tc_poll_calls < 2U))
	{
		return 12;
	}

	/* Inactive timebase on finite timeout fails before touching TX/DR. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 13;
	}
	sStub.write_accept_remaining = 10U;
	sStub.time_status = FW_STATUS_ERROR;
	sStub.try_write_calls = 0U;
	sStub.clear_tc_calls = 0U;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) ||
		(sStub.try_write_calls != 0U) || (sStub.clear_tc_calls != 0U))
	{
		return 14;
	}

	/* FW_WAIT_FOREVER retries BUSY until success without reading timebase. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 15;
	}
	sStub.write_accept_remaining = 4U;
	sStub.write_busy_responses = 2U;
	sStub.tc_flag = (uint8_t)FLAG_SET;
	count = 0xDEADU;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), FW_WAIT_FOREVER, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(tx)) ||
		(sStub.time_calls != 0U))
	{
		return 16;
	}

	return 0;
}

static int test_read_basic_timeouts_errors(void)
{
	STM32F4_UART_Context_t ctx;
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = make_config();
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	/* Basic read success with timeout 0 and no timebase calls. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}
	sStub.read_available_remaining = 3U;
	sStub.read_fill_byte = 0xA5U;
	st = HAL_UART_Read(&handle, rx, 3U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 3U) || (sStub.time_calls != 0U) ||
		(rx[0] != 0xA5U) || (rx[1] != 0xA5U) || (rx[2] != 0xA5U))
	{
		return 2;
	}

	/* Zero-capacity read succeeds without touching RX. */
	count = 0xDEADU;
	sStub.try_read_calls = 0U;
	st = HAL_UART_Read(&handle, NULL, 0U, 5U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U) || (sStub.try_read_calls != 0U))
	{
		return 3;
	}

	/* Timeout 0 with no data returns TIMEOUT with received 0. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 4;
	}
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, rx, sizeof(rx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) || (sStub.time_calls != 0U))
	{
		return 5;
	}

	/* Timeout 0 partial read reports stored bytes. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 6;
	}
	sStub.read_available_remaining = 2U;
	sStub.read_fill_byte = 0x3CU;
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, rx, sizeof(rx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U) || (sStub.time_calls != 0U) ||
		(rx[0] != 0x3CU) || (rx[1] != 0x3CU))
	{
		return 7;
	}

	/* Finite timeout partial read. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 8;
	}
	sStub.read_available_remaining = 1U;
	sStub.time_step_ms = 3U;
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, rx, sizeof(rx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 1U) || (sStub.time_calls < 2U))
	{
		return 9;
	}

	/* Finite timeout with inactive timebase returns ERROR untouched. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 10;
	}
	sStub.time_status = FW_STATUS_ERROR;
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, rx, sizeof(rx), 5U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) ||
		(sStub.try_read_calls != 0U))
	{
		return 11;
	}

	/* Line/parity error maps to ERROR and leaves received output unchanged. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 12;
	}
	sStub.read_status_override = STATUS_ERROR;
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, rx, sizeof(rx), 0U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU))
	{
		return 13;
	}

	/* FW_WAIT_FOREVER retries BUSY until available without reading timebase. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 14;
	}
	sStub.read_available_remaining = 2U;
	sStub.read_busy_responses = 2U;
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, rx, 2U, FW_WAIT_FOREVER, &count);
	if ((st != FW_STATUS_OK) || (count != 2U) || (sStub.time_calls != 0U))
	{
		return 15;
	}

	/* Busy context rejects read. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 16;
	}
	ctx.is_busy = true;
	count = 0xDEADU;
	if (HAL_UART_Read(&handle, rx, sizeof(rx), 0U, &count) != FW_STATUS_BUSY)
	{
		return 17;
	}
	ctx.is_busy = false;

	/* Capacity above the 32-bit transfer range is rejected on 64-bit hosts. */
#if defined(SIZE_MAX) && (SIZE_MAX > 0xFFFFFFFFU)
	if (HAL_UART_Read(&handle, rx, (size_t)0xFFFFFFFFU + 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 18;
	}
#endif

	return 0;
}

/*
 * Stubbed driver and platform symbols used by the backend under test.
 */

Status_t USART_ComputeBRR(uint32_t pclk_hz, uint32_t baud_rate, uint8_t over8,
	uint32_t *brr_reg)
{
	sStub.compute_brr_calls++;
	if ((pclk_hz == 0U) || (baud_rate == 0U) || (brr_reg == NULL) ||
		(over8 > 1U))
	{
		return STATUS_INVALID_PARAM;
	}
	if (sStub.compute_brr_status != STATUS_OK)
	{
		return sStub.compute_brr_status;
	}
	*brr_reg = 0x016CU;
	return STATUS_OK;
}

uint32_t RCC_GetPCLK1Value(void)
{
	return 42000000U;
}

uint32_t RCC_GetPCLK2Value(void)
{
	return 84000000U;
}

Status_t USART_PeripheralClockControl(USART_RegDef_t *usart_regs, uint8_t enable)
{
	sStub.clock_calls++;
	sStub.last_regs = usart_regs;
	(void)enable;
	return sStub.clock_status;
}

Status_t USART_Init(USART_Handle_t *usart_handle)
{
	sStub.init_calls++;
	if (usart_handle != NULL)
	{
		sStub.last_config = usart_handle->config;
		sStub.last_regs = usart_handle->usart_regs;
	}
	return sStub.init_status;
}

Status_t USART_PeripheralControl(USART_RegDef_t *usart_regs, uint8_t enable)
{
	sStub.last_regs = usart_regs;
	if (enable == ENABLE)
	{
		sStub.enable_calls++;
		return sStub.enable_status;
	}
	sStub.disable_calls++;
	return STATUS_OK;
}

Status_t USART_CloseTransmission(USART_Handle_t *usart_handle)
{
	(void)usart_handle;
	sStub.close_tx_calls++;
	return STATUS_OK;
}

Status_t USART_CloseReception(USART_Handle_t *usart_handle)
{
	(void)usart_handle;
	sStub.close_rx_calls++;
	return STATUS_OK;
}

Status_t USART_ClearFlag(USART_RegDef_t *usart_regs, uint32_t flag)
{
	(void)usart_regs;
	(void)flag;
	sStub.clear_tc_calls++;
	return sStub.clear_tc_status;
}

uint8_t USART_GetFlagStatus(USART_RegDef_t *usart_regs, uint32_t flag)
{
	(void)usart_regs;
	if (flag == USART_FLAG_TC)
	{
		sStub.tc_poll_calls++;
		return sStub.tc_flag;
	}
	return (uint8_t)FLAG_RESET;
}

Status_t USART_TryWriteFrame(USART_Handle_t *usart_handle, const uint8_t *data,
	uint32_t length, uint32_t *consumed)
{
	sStub.try_write_calls++;
	if ((usart_handle == NULL) || (data == NULL) || (consumed == NULL) ||
		(length == 0U))
	{
		return STATUS_INVALID_PARAM;
	}
	if (sStub.write_busy_responses > 0U)
	{
		sStub.write_busy_responses--;
		return STATUS_BUSY;
	}
	if (sStub.write_accept_remaining == 0U)
	{
		return STATUS_BUSY;
	}
	sStub.write_accept_remaining--;
	*consumed = 1U;
	return STATUS_OK;
}

Status_t USART_TryReadFrame(USART_Handle_t *usart_handle, uint8_t *data,
	uint32_t capacity, uint32_t *received)
{
	sStub.try_read_calls++;
	if ((usart_handle == NULL) || (data == NULL) || (received == NULL) ||
		(capacity == 0U))
	{
		return STATUS_INVALID_PARAM;
	}
	if (sStub.read_status_override != STATUS_OK)
	{
		return sStub.read_status_override;
	}
	if (sStub.read_busy_responses > 0U)
	{
		sStub.read_busy_responses--;
		return STATUS_BUSY;
	}
	if (sStub.read_available_remaining == 0U)
	{
		return STATUS_BUSY;
	}
	sStub.read_available_remaining--;
	data[0] = sStub.read_fill_byte;
	*received = 1U;
	return STATUS_OK;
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
	sStub.time_calls++;
	if (now_ms == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (sStub.time_status != FW_STATUS_OK)
	{
		return sStub.time_status;
	}
	sStub.now_ms += sStub.time_step_ms;
	*now_ms = sStub.now_ms;
	return FW_STATUS_OK;
}

int main(void)
{
	if (test_context_init() != 0)
	{
		return 1;
	}
	if (test_init_lifecycle() != 0)
	{
		return 2;
	}
	if (test_configure_mapping_and_rollback() != 0)
	{
		return 3;
	}
	if (test_write_basic_and_modes() != 0)
	{
		return 4;
	}
	if (test_write_timeouts() != 0)
	{
		return 5;
	}
	if (test_read_basic_timeouts_errors() != 0)
	{
		return 6;
	}

	return 0;
}
