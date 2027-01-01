/**
 * @file    test_stm32f4_hal_spi.c
 * @brief   Host tests for STM32F446RE SPI HAL backend logic with driver stubs.
 * @ingroup tests_unit
 *
 * Compiles the backend with stubbed SPI driver, critical-section, RCC, and
 * platform-time helper symbols. Exercises context/instance validation,
 * configuration mapping and rollback, blocking/partial transfer counts,
 * timeout 0/forever/finite semantics, inactive-timebase failure, overrun
 * propagation, and per-handle busy rejection without hardware.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"

#include "stm32f4_hal_spi.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_rcc_driver.h"
#include "stm32f446xx_spi_driver.h"

/* Stub control state for one test scenario. */
typedef struct
{
	Status_t	clock_status;
	Status_t	tryinit_status;
	Status_t	enable_status;
	Status_t	write_status_override;
	Status_t	read_status_override;
	uint8_t		busy_flag;
	uint32_t	write_limit;
	uint32_t	read_limit;
	uint32_t	write_busy_responses;
	uint32_t	read_busy_responses;
	uint8_t		read_override_enable;
	uint8_t		read_override_byte;
	uint8_t		tx_queue[64];
	uint32_t	tx_head;
	uint32_t	tx_tail;
	uint32_t	queue_count;
	uint32_t	write_count;
	uint32_t	read_count;
	FW_Status_t	time_status;
	uint32_t	now_ms;
	uint32_t	time_step_ms;

	uint32_t		clock_calls;
	uint32_t		tryinit_calls;
	uint32_t		enable_calls;
	uint32_t		disable_calls;
	uint32_t		close_tx_calls;
	uint32_t		close_rx_calls;
	uint32_t		try_write_calls;
	uint32_t		try_read_calls;
	uint32_t		time_calls;
	SPI_Config_t	last_config;
} stub_state_t;

static stub_state_t sStub;

static void stub_reset(void)
{
	sStub.clock_status = STATUS_OK;
	sStub.tryinit_status = STATUS_OK;
	sStub.enable_status = STATUS_OK;
	sStub.write_status_override = STATUS_OK;
	sStub.read_status_override = STATUS_OK;
	sStub.busy_flag = (uint8_t)FLAG_RESET;
	sStub.write_limit = 0xFFFFFFFFU;
	sStub.read_limit = 0xFFFFFFFFU;
	sStub.write_busy_responses = 0U;
	sStub.read_busy_responses = 0U;
	sStub.read_override_enable = 0U;
	sStub.read_override_byte = 0U;
	sStub.tx_head = 0U;
	sStub.tx_tail = 0U;
	sStub.queue_count = 0U;
	sStub.write_count = 0U;
	sStub.read_count = 0U;
	sStub.time_status = FW_STATUS_OK;
	sStub.now_ms = 0U;
	sStub.time_step_ms = 0U;
	sStub.clock_calls = 0U;
	sStub.tryinit_calls = 0U;
	sStub.enable_calls = 0U;
	sStub.disable_calls = 0U;
	sStub.close_tx_calls = 0U;
	sStub.close_rx_calls = 0U;
	sStub.try_write_calls = 0U;
	sStub.try_read_calls = 0U;
	sStub.time_calls = 0U;
}

static HAL_SPI_Config_t make_config(void)
{
	HAL_SPI_Config_t config =
	{
		.clock_hz = 1000000U,
		.role = HAL_SPI_ROLE_MASTER,
		.data_bits = HAL_SPI_DATA_BITS_8,
		.bit_order = HAL_SPI_BIT_ORDER_MSB_FIRST,
		.cpol = HAL_SPI_CPOL_LOW,
		.cpha = HAL_SPI_CPHA_FIRST_EDGE,
	};

	return config;
}

static FW_Status_t setup_ready(STM32F4_SPI_Context_t *ctx, HAL_SPI_Handle_t *handle,
	const HAL_SPI_Config_t *config)
{
	if (STM32F4_SPI_ContextInit(ctx, STM32F4_SPI_INSTANCE_SPI2) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	handle->ops = &STM32F4_SPI_Ops;
	handle->context = ctx;
	if (HAL_SPI_Init(handle) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	if (HAL_SPI_Configure(handle, config) != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}
	return FW_STATUS_OK;
}

static int test_context_init_and_init_lifecycle(void)
{
	STM32F4_SPI_Context_t ctx;
	HAL_SPI_Handle_t handle;
	FW_Status_t st;

	if (STM32F4_SPI_ContextInit(NULL, STM32F4_SPI_INSTANCE_SPI2) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 1;
	}
	if (STM32F4_SPI_ContextInit(&ctx, STM32F4_SPI_INSTANCE_COUNT) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (STM32F4_SPI_ContextInit(&ctx, STM32F4_SPI_INSTANCE_SPI2) != FW_STATUS_OK)
	{
		return 3;
	}
	if ((ctx.spi_handle.spi_regs != SPI2) ||
		(ctx.instance != STM32F4_SPI_INSTANCE_SPI2) ||
		ctx.is_initialized || ctx.is_configured || ctx.is_busy)
	{
		return 4;
	}

	stub_reset();
	handle.ops = &STM32F4_SPI_Ops;
	handle.context = &ctx;
	if (HAL_SPI_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	if (STM32F4_SPI_Ops.init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	ctx.spi_handle.spi_regs = SPI1;
	if (STM32F4_SPI_Ops.init(&ctx) != FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	ctx.spi_handle.spi_regs = SPI2;

	sStub.clock_status = STATUS_ERROR;
	st = HAL_SPI_Init(&handle);
	if ((st != FW_STATUS_ERROR) || ctx.is_initialized || ctx.is_busy)
	{
		return 8;
	}

	sStub.clock_status = STATUS_OK;
	if (HAL_SPI_Init(&handle) != FW_STATUS_OK)
	{
		return 9;
	}
	if (!ctx.is_initialized)
	{
		return 10;
	}
	if (HAL_SPI_Init(&handle) != FW_STATUS_BUSY)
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
	STM32F4_SPI_Context_t ctx;
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = make_config();
	SPI_Config_t old_config;
	FW_Status_t st;
	uint32_t tryinit_before;
	uint32_t enable_before;
	uint32_t disable_before;

	stub_reset();
	if (STM32F4_SPI_ContextInit(&ctx, STM32F4_SPI_INSTANCE_SPI2) != FW_STATUS_OK)
	{
		return 1;
	}
	handle.ops = &STM32F4_SPI_Ops;
	handle.context = &ctx;

	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_ERROR)
	{
		return 2;
	}
	if (HAL_SPI_Init(&handle) != FW_STATUS_OK)
	{
		return 3;
	}
	if (HAL_SPI_Configure(&handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}

	/* Invalid field values rejected before TryInit. */
	config.clock_hz = 0U;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	config = make_config();
	config.role = (HAL_SPI_Role_t)7;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	config = make_config();
	config.data_bits = (HAL_SPI_DataBits_t)7;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	config = make_config();
	config.bit_order = (HAL_SPI_BitOrder_t)7;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	config = make_config();
	config.cpol = (HAL_SPI_ClockPolarity_t)7;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	config = make_config();
	config.cpha = (HAL_SPI_ClockPhase_t)7;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	config = make_config();
	config.clock_hz = 100000U; /* below PCLK1/256 */
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 11;
	}
	if (sStub.tryinit_calls != 0U)
	{
		return 12;
	}

	/* SPI2 (42 MHz PCLK1): 1 MHz -> DIV64 code 5. */
	config = make_config();
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 13;
	}
	if (!ctx.is_configured || (sStub.tryinit_calls != 1U) ||
		(sStub.enable_calls != 1U))
	{
		return 14;
	}
	if ((sStub.last_config.device_mode != SPI_DEVICE_MODE_MASTER) ||
		(sStub.last_config.bus_config != SPI_BUS_CONFIG_FD) ||
		(sStub.last_config.sclk_speed != 5U) ||
		(sStub.last_config.data_frame_format != SPI_DFF_8BITS) ||
		(sStub.last_config.clock_polarity != SPI_CPOL_LOW) ||
		(sStub.last_config.clock_phase != SPI_CPHA_LOW) ||
		(sStub.last_config.software_slave_management != SPI_SSM_EN))
	{
		return 15;
	}

	/* High requested clock clamps to fastest supported DIV2 code 0; CPOL/CPHA map. */
	config = make_config();
	config.clock_hz = 50000000U;
	config.cpol = HAL_SPI_CPOL_HIGH;
	config.cpha = HAL_SPI_CPHA_SECOND_EDGE;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 16;
	}
	if ((sStub.last_config.sclk_speed != 0U) ||
		(sStub.last_config.clock_polarity != SPI_CPOL_HIGH) ||
		(sStub.last_config.clock_phase != SPI_CPHA_HIGH))
	{
		return 17;
	}

	/* Pre-apply validation/unrepresentable clock keeps active configuration untouched. */
	old_config = ctx.spi_handle.config;
	tryinit_before = sStub.tryinit_calls;
	enable_before = sStub.enable_calls;
	disable_before = sStub.disable_calls;
	config = make_config();
	config.clock_hz = 100000U;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 18;
	}
	if (!ctx.is_configured ||
		(ctx.spi_handle.config.sclk_speed != old_config.sclk_speed) ||
		(ctx.spi_handle.config.clock_polarity != old_config.clock_polarity) ||
		(sStub.tryinit_calls != tryinit_before) ||
		(sStub.enable_calls != enable_before) ||
		(sStub.disable_calls != disable_before))
	{
		return 19;
	}

	/* Non-blocking init BUSY keeps previous configuration active. */
	tryinit_before = sStub.tryinit_calls;
	enable_before = sStub.enable_calls;
	disable_before = sStub.disable_calls;
	config = make_config();
	config.clock_hz = 2000000U;
	sStub.tryinit_status = STATUS_BUSY;
	st = HAL_SPI_Configure(&handle, &config);
	if ((st != FW_STATUS_BUSY) || !ctx.is_configured || ctx.is_busy ||
		(ctx.spi_handle.config.sclk_speed != old_config.sclk_speed) ||
		(ctx.spi_handle.config.clock_polarity != old_config.clock_polarity) ||
		(sStub.tryinit_calls != tryinit_before + 1U) ||
		(sStub.enable_calls != enable_before) ||
		(sStub.disable_calls != disable_before))
	{
		return 20;
	}
	sStub.tryinit_status = STATUS_OK;

	/* Apply-stage TryInit failure disables/clears configured state and is retryable. */
	sStub.tryinit_status = STATUS_ERROR;
	sStub.enable_calls = 0U;
	sStub.disable_calls = 0U;
	sStub.close_tx_calls = 0U;
	sStub.close_rx_calls = 0U;
	st = HAL_SPI_Configure(&handle, &config);
	if ((st != FW_STATUS_ERROR) || ctx.is_configured || ctx.is_busy ||
		(sStub.enable_calls != 0U) || (sStub.disable_calls != 1U) ||
		(sStub.close_tx_calls != 1U) || (sStub.close_rx_calls != 1U))
	{
		return 21;
	}

	/* SPE enable failure rolls back. */
	sStub.tryinit_status = STATUS_OK;
	sStub.enable_status = STATUS_BUSY;
	sStub.enable_calls = 0U;
	sStub.disable_calls = 0U;
	st = HAL_SPI_Configure(&handle, &config);
	if ((st != FW_STATUS_BUSY) || ctx.is_configured || ctx.is_busy ||
		(sStub.enable_calls != 1U) || (sStub.disable_calls != 1U))
	{
		return 22;
	}
	sStub.enable_status = STATUS_OK;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 23;
	}

	/* Busy context rejects configure without touching active config. */
	old_config = ctx.spi_handle.config;
	ctx.is_busy = true;
	tryinit_before = sStub.tryinit_calls;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_BUSY)
	{
		return 24;
	}
	if (!ctx.is_configured ||
		(ctx.spi_handle.config.sclk_speed != old_config.sclk_speed) ||
		(sStub.tryinit_calls != tryinit_before))
	{
		return 25;
	}
	ctx.is_busy = false;

	/* SPI1 uses PCLK2 84 MHz: 5 MHz max -> DIV32 code 4. */
	if (STM32F4_SPI_ContextInit(&ctx, STM32F4_SPI_INSTANCE_SPI1) != FW_STATUS_OK)
	{
		return 26;
	}
	handle.context = &ctx;
	if (HAL_SPI_Init(&handle) != FW_STATUS_OK)
	{
		return 27;
	}
	config = make_config();
	config.clock_hz = 5000000U;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 28;
	}
	if (sStub.last_config.sclk_speed != 4U)
	{
		return 29;
	}

	return 0;
}

static int test_transfer_success_modes(void)
{
	STM32F4_SPI_Context_t ctx;
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = make_config();
	uint8_t tx[4] = { 0x11U, 0x22U, 0x33U, 0x44U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}

	/* Full-duplex loopback via stub. */
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(tx)) ||
		(rx[0] != 0x11U) || (rx[1] != 0x22U) ||
		(rx[2] != 0x33U) || (rx[3] != 0x44U) ||
		(sStub.try_write_calls != 4U) || (sStub.try_read_calls != 4U) ||
		(sStub.time_calls != 0U))
	{
		return 2;
	}

	/* NULL tx clocks dummy 0xFF bytes. */
	memset(rx, 0, sizeof(rx));
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, NULL, rx, 3U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 3U) ||
		(rx[0] != 0xFFU) || (rx[1] != 0xFFU) || (rx[2] != 0xFFU))
	{
		return 3;
	}

	/* NULL rx discards received bytes. */
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, NULL, 3U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 3U))
	{
		return 4;
	}

	/* Zero length succeeds without hardware access. */
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, NULL, NULL, 0U, 5U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U) || (sStub.time_calls != 0U))
	{
		return 5;
	}

	/* Unconfigured/error and busy paths. */
	ctx.is_configured = false;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU))
	{
		return 6;
	}
	ctx.is_configured = true;
	ctx.is_busy = true;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_BUSY) || (count != 0xDEADU))
	{
		return 7;
	}
	ctx.is_busy = false;

	/* Boundary validation. */
	if (HAL_SPI_Transfer(NULL, tx, rx, sizeof(tx), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	if (STM32F4_SPI_Ops.transfer(&ctx, tx, rx, sizeof(tx), 0U, NULL) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	if (HAL_SPI_Transfer(&handle, NULL, NULL, 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	count = 0xDEADU;
	if (STM32F4_SPI_Ops.transfer(&ctx, NULL, NULL, 2U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 12;
	}
	if (count != 0xDEADU)
	{
		return 13;
	}
#if defined(SIZE_MAX) && (SIZE_MAX > 0xFFFFFFFFU)
	if (HAL_SPI_Transfer(&handle, tx, rx, (size_t)0xFFFFFFFFU + 1U, 0U,
		&count) != FW_STATUS_INVALID_PARAM)
	{
		return 11;
	}
#endif

	return 0;
}

static int test_transfer_timeouts_and_errors(void)
{
	STM32F4_SPI_Context_t ctx;
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = make_config();
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	/* timeout 0 write busy -> TIMEOUT count 0, no timebase read. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 1;
	}
	sStub.write_limit = 0U;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) || (sStub.time_calls != 0U))
	{
		return 2;
	}

	/* A timeout leaves the instance unconfigured; reuse is rejected until configure. */
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU))
	{
		return 21;
	}
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 22;
	}
	sStub.write_limit = 0xFFFFFFFFU;
	count = 0U;
	st = HAL_SPI_Transfer(&handle, tx, rx, 1U, 1000U, &count);
	if ((st != FW_STATUS_OK) || (count != 1U) || (rx[0] != 1U))
	{
		return 23;
	}

	/* timeout 0 partial exchange count 2. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 3;
	}
	sStub.write_limit = 2U;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U) ||
		(rx[0] != 1U) || (rx[1] != 2U) || (rx[2] != 0U) ||
		(sStub.time_calls != 0U))
	{
		return 4;
	}

	/* timeout 0 TX accepted but RXNE never arrives -> count 0. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 5;
	}
	sStub.read_limit = 0U;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U) ||
		(sStub.try_write_calls != 1U) || (sStub.try_read_calls != 1U) ||
		(sStub.time_calls != 0U))
	{
		return 6;
	}

	/* timeout 0 BSY still set after all frames -> TIMEOUT count length. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 7;
	}
	sStub.busy_flag = (uint8_t)FLAG_SET;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != sizeof(tx)) ||
		(sStub.time_calls != 0U))
	{
		return 8;
	}

	/* Finite timeout partial exchange. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 9;
	}
	sStub.write_limit = 2U;
	sStub.time_step_ms = 2U;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U) || (sStub.time_calls < 2U))
	{
		return 10;
	}

	/* Finite timeout BSY. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 11;
	}
	sStub.busy_flag = (uint8_t)FLAG_SET;
	sStub.time_step_ms = 3U;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != sizeof(tx)) ||
		(sStub.time_calls < 2U))
	{
		return 12;
	}

	/* Inactive timebase on finite timeout fails before hardware access. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 13;
	}
	sStub.time_status = FW_STATUS_ERROR;
	sStub.try_write_calls = 0U;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) ||
		(sStub.try_write_calls != 0U) || (sStub.try_read_calls != 0U))
	{
		return 14;
	}

	/* Overrun/read error maps ERROR and leaves count/rx data unchanged. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 15;
	}
	sStub.read_status_override = STATUS_ERROR;
	rx[0] = 0xAAU;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xDEADU) || (rx[0] != 0xAAU))
	{
		return 16;
	}
	count = 0xDEADU;
	if (HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count) !=
		FW_STATUS_ERROR)
	{
		return 24;
	}
	if (count != 0xDEADU)
	{
		return 25;
	}

	/* Write error maps ERROR and leaves count unchanged. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 17;
	}
	sStub.write_status_override = STATUS_INVALID_PARAM;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_INVALID_PARAM) || (count != 0xDEADU))
	{
		return 18;
	}

	/* FW_WAIT_FOREVER retries BUSY until success without timebase reads. */
	stub_reset();
	if (setup_ready(&ctx, &handle, &config) != FW_STATUS_OK)
	{
		return 19;
	}
	sStub.write_busy_responses = 2U;
	sStub.read_busy_responses = 2U;
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, tx, rx, 2U, FW_WAIT_FOREVER, &count);
	if ((st != FW_STATUS_OK) || (count != 2U) || (sStub.time_calls != 0U) ||
		(rx[0] != 1U) || (rx[1] != 2U))
	{
		return 20;
	}

	return 0;
}

/*
 * Stubbed driver and platform symbols used by the backend under test.
 */

uint32_t RCC_GetPCLK1Value(void)
{
	return 42000000U;
}

uint32_t RCC_GetPCLK2Value(void)
{
	return 84000000U;
}

Status_t SPI_PeripheralClockControl(SPI_RegDef_t *spi_regs, uint8_t enable)
{
	(void)spi_regs;
	(void)enable;
	sStub.clock_calls++;
	return sStub.clock_status;
}

Status_t SPI_TryInit(SPI_Handle_t *spi_handle)
{
	sStub.tryinit_calls++;
	if (spi_handle != NULL)
	{
		sStub.last_config = spi_handle->config;
	}
	return sStub.tryinit_status;
}

Status_t SPI_PeripheralControl(SPI_RegDef_t *spi_regs, uint8_t enable)
{
	(void)spi_regs;
	if (enable == ENABLE)
	{
		sStub.enable_calls++;
		return sStub.enable_status;
	}
	sStub.disable_calls++;
	return STATUS_OK;
}

Status_t SPI_CloseTransmission(SPI_Handle_t *spi_handle)
{
	(void)spi_handle;
	sStub.close_tx_calls++;
	return STATUS_OK;
}

Status_t SPI_CloseReception(SPI_Handle_t *spi_handle)
{
	(void)spi_handle;
	sStub.close_rx_calls++;
	return STATUS_OK;
}

uint8_t SPI_GetFlagStatus(SPI_RegDef_t *spi_regs, uint32_t flag)
{
	(void)spi_regs;
	if (flag == SPI_BUSY_FLAG)
	{
		return sStub.busy_flag;
	}
	return (uint8_t)FLAG_RESET;
}

Status_t SPI_TryWriteFrame(SPI_Handle_t *spi_handle, const uint8_t *data,
	uint32_t length, uint32_t *consumed)
{
	sStub.try_write_calls++;
	if ((spi_handle == NULL) || (data == NULL) || (consumed == NULL) ||
		(length == 0U))
	{
		return STATUS_INVALID_PARAM;
	}
	if (sStub.write_status_override != STATUS_OK)
	{
		return sStub.write_status_override;
	}
	if (sStub.write_busy_responses > 0U)
	{
		sStub.write_busy_responses--;
		return STATUS_BUSY;
	}
	if (sStub.write_count >= sStub.write_limit)
	{
		return STATUS_BUSY;
	}
	sStub.tx_queue[sStub.tx_tail] = data[0];
	sStub.tx_tail = (sStub.tx_tail + 1U) % 64U;
	sStub.queue_count++;
	sStub.write_count++;
	*consumed = 1U;
	return STATUS_OK;
}

Status_t SPI_TryReadFrame(SPI_Handle_t *spi_handle, uint8_t *data,
	uint32_t capacity, uint32_t *received)
{
	sStub.try_read_calls++;
	if ((spi_handle == NULL) || (data == NULL) || (received == NULL) ||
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
	if (sStub.read_count >= sStub.read_limit)
	{
		return STATUS_BUSY;
	}
	if (sStub.queue_count == 0U)
	{
		return STATUS_BUSY;
	}
	if (sStub.read_override_enable != 0U)
	{
		data[0] = sStub.read_override_byte;
	}
	else
	{
		data[0] = sStub.tx_queue[sStub.tx_head];
	}
	sStub.tx_head = (sStub.tx_head + 1U) % 64U;
	sStub.queue_count--;
	sStub.read_count++;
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
	if (test_context_init_and_init_lifecycle() != 0)
	{
		return 1;
	}
	if (test_configure_mapping_and_rollback() != 0)
	{
		return 2;
	}
	if (test_transfer_success_modes() != 0)
	{
		return 3;
	}
	if (test_transfer_timeouts_and_errors() != 0)
	{
		return 4;
	}

	return 0;
}
