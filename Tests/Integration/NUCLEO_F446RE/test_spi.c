/**
 * @file    test_spi.c
 * @brief   NUCLEO-F446RE SPI HAL integration test over SPI2 with a loopback jumper.
 * @ingroup tests_nucleo_f446re
 *
 * Runs in task context on the target board with a jumper wire between SPI2
 * MISO (PB14) and MOSI (PB15). The test initializes the platform clock,
 * SysTick, the TIM5 timebase through OS Time, binds LD2 and SPI2 GPIO pins
 * through the GPIO HAL/BSP (PB13 SCK/PB14 MISO/PB15 MOSI AF5, PB12 software
 * chip-select idle high), and checks:
 *   - configure/transfer before init ERROR paths with output unchanged;
 *   - init success, active re-init BUSY, invalid configuration rejection, and
 *     1 MHz mode 0 configure success;
 *   - a non-blocking timeout_ms=0 transfer reports TIMEOUT with partial count;
 *   - with the loopback jumper, known TX bytes return identically on RX in
 *     mode 0 (1 byte and 8-byte patterns), NULL tx clocks dummy 0xFF bytes,
 *     and NULL rx discards received bytes;
 *   - reconfiguration to mode 3 (CPOL high, CPHA second edge, 2 MHz) passes a
 *     4-byte loopback transfer;
 *   - LD2 indicates PASS (500 ms on/off) or FAIL (100 ms on/off).
 *
 * The host procedure is documented in Tests/Integration/NUCLEO_F446RE/README.md.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"
#include "dev/dev_led.h"
#include "hal/hal_gpio.h"
#include "hal/hal_spi.h"

#include "os/os_time.h"

#include "bsp_nucleo_f446re.h"
#include "os_time_baremetal.h"
#include "stm32f4_hal_clock.h"
#include "stm32f4_hal_gpio.h"
#include "stm32f4_hal_spi.h"
#include "stm32f4_os_time_provider.h"
#include "stm32f446xx.h"
#include "stm32f446xx_common_driver.h"

#define TEST_SPI_BAUD_CLOCK_HZ		1000000U
#define TEST_SPI_MODE3_CLOCK_HZ		2000000U
#define TEST_SPI_TIMEOUT_MS			1000U
#define TEST_SPI_SETTLE_MS			1U
#define TEST_SPI_PASS_HALF_MS		500U
#define TEST_SPI_FAIL_HALF_MS		100U
#define TEST_SPI_SENTINEL_SIZE		0xDEADU

static const uint8_t sTestSpiSingle[] = { 0xA5U };
static const uint8_t sTestSpiPattern[] =
{
	0x00U, 0xFFU, 0x55U, 0xAAU, 0x01U, 0x80U, 0x7EU, 0xC3U
};
static const uint8_t sTestSpiMode3Pattern[] = { 0x12U, 0x34U, 0x56U, 0x78U };

/*
 * @TestSpiContext_t
 * Test-owned timebase, GPIO handles, LED, and SPI backend/handle bound at the
 * composition level of this test.
 */
typedef struct
{
	STM32F4_OsTime_Context_t	provider;
	OS_BareMetal_Time_Context_t	adapter;
	OS_Time_Handle_t			time_handle;
	STM32F4_GPIO_Context_t		gpioa_ctx;
	HAL_GPIO_Handle_t			gpioa_handle;
	STM32F4_GPIO_Context_t		gpiob_ctx;
	HAL_GPIO_Handle_t			gpiob_handle;
	HAL_GPIO_Pin_t				led_pin;
	HAL_GPIO_Pin_t				cs_pin;
	Dev_LED_t					led;
	STM32F4_SPI_Context_t		spi_ctx;
	HAL_SPI_Handle_t			spi_handle;
} TestSpiContext_t;

/* @brief Bind LD2 on GPIOA and configure it as push-pull output off. */
static bool test_spi_bind_led(TestSpiContext_t *ctx)
{
	HAL_GPIO_Config_t led_config =
	{
		.mode = HAL_GPIO_MODE_OUTPUT,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_LOW,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = 0U,
	};

	if (STM32F4_GPIO_ContextInit(&ctx->gpioa_ctx,
		BSP_NUCLEO_F446RE_LED_LD2_PORT) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->gpioa_handle.ops = &STM32F4_GPIO_Ops;
	ctx->gpioa_handle.context = &ctx->gpioa_ctx;
	ctx->led_pin = BSP_NUCLEO_F446RE_LED_LD2_Pin();

	if (HAL_GPIO_Init(&ctx->gpioa_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpioa_handle, ctx->led_pin, &led_config) !=
		FW_STATUS_OK)
	{
		return false;
	}
	if (Dev_LED_Init(&ctx->led, &ctx->gpioa_handle, ctx->led_pin,
		BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_OK)
	{
		return false;
	}

	return Dev_LED_Off(&ctx->led) == FW_STATUS_OK;
}

/* @brief Configure SPI2 SCK/MISO/MOSI as AF5 and PB12 as software CS idle high. */
static bool test_spi_configure_pins(TestSpiContext_t *ctx)
{
	HAL_GPIO_Config_t af_config =
	{
		.mode = HAL_GPIO_MODE_ALTERNATE,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_HIGH,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = BSP_NUCLEO_F446RE_SPI2_AlternateFunction(),
	};
	HAL_GPIO_Config_t cs_config =
	{
		.mode = HAL_GPIO_MODE_OUTPUT,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_LOW,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = 0U,
	};

	if (STM32F4_GPIO_ContextInit(&ctx->gpiob_ctx,
		BSP_NUCLEO_F446RE_SPI2_SCK_PORT) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->gpiob_handle.ops = &STM32F4_GPIO_Ops;
	ctx->gpiob_handle.context = &ctx->gpiob_ctx;
	ctx->cs_pin = BSP_NUCLEO_F446RE_SPI2_CS_Pin();

	if (HAL_GPIO_Init(&ctx->gpiob_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_SPI2_SCK_Pin(), &af_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_SPI2_MISO_Pin(), &af_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_SPI2_MOSI_Pin(), &af_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpiob_handle, ctx->cs_pin, &cs_config) !=
		FW_STATUS_OK)
	{
		return false;
	}

	return HAL_GPIO_Write(&ctx->gpiob_handle, ctx->cs_pin, HAL_GPIO_HIGH) ==
		FW_STATUS_OK;
}

/* @brief Bind TIM5 provider, bare-metal adapter, and OS Time handle. */
static void test_spi_bind_timebase(TestSpiContext_t *ctx)
{
	ctx->adapter.source_ops = &STM32F4_OsTime_Ops;
	ctx->adapter.source_context = &ctx->provider;
	ctx->adapter.is_initialized = false;
	ctx->time_handle.ops = &OS_BareMetal_Time_Ops;
	ctx->time_handle.context = &ctx->adapter;
}

/* @brief Bind STM32F4 SPI2 backend context and HAL handle. */
static bool test_spi_bind_backend(TestSpiContext_t *ctx)
{
	STM32F4_SPI_ContextInit(&ctx->spi_ctx, BSP_NUCLEO_F446RE_SPI2_Instance());
	ctx->spi_handle.ops = &STM32F4_SPI_Ops;
	ctx->spi_handle.context = &ctx->spi_ctx;

	return ctx->spi_ctx.spi_handle.spi_regs == SPI2;
}

/* @brief Select the software chip-select line (active low). */
static void test_spi_cs(TestSpiContext_t *ctx, bool select)
{
	HAL_GPIO_State_t level = select ? HAL_GPIO_LOW : HAL_GPIO_HIGH;
	(void)HAL_GPIO_Write(&ctx->gpiob_handle, ctx->cs_pin, level);
}

/* @brief Compare two byte buffers without pulling a libc memcmp dependency. */
static bool test_spi_bytes_equal(const uint8_t *a, const uint8_t *b, size_t length)
{
	size_t i;

	for (i = 0U; i < length; i++)
	{
		if (a[i] != b[i])
		{
			return false;
		}
	}
	return true;
}

/* @brief Make one mode-0 configuration for SPI2. */
static HAL_SPI_Config_t test_spi_mode0_config(void)
{
	HAL_SPI_Config_t config =
	{
		.clock_hz = TEST_SPI_BAUD_CLOCK_HZ,
		.role = HAL_SPI_ROLE_MASTER,
		.data_bits = HAL_SPI_DATA_BITS_8,
		.bit_order = HAL_SPI_BIT_ORDER_MSB_FIRST,
		.cpol = HAL_SPI_CPOL_LOW,
		.cpha = HAL_SPI_CPHA_FIRST_EDGE,
	};

	return config;
}

/* @brief Verify pre-init, init/busy, invalid-config, and mode-0 configure paths. */
static bool test_spi_preinit_and_configure(TestSpiContext_t *ctx)
{
	HAL_SPI_Config_t config = test_spi_mode0_config();
	uint8_t tx = 0U;
	uint8_t rx = 0U;
	size_t count = TEST_SPI_SENTINEL_SIZE;

	if (HAL_SPI_Configure(&ctx->spi_handle, &config) != FW_STATUS_ERROR)
	{
		return false;
	}
	if (HAL_SPI_Transfer(&ctx->spi_handle, &tx, &rx, 1U, 0U, &count) !=
		FW_STATUS_ERROR)
	{
		return false;
	}
	if (count != TEST_SPI_SENTINEL_SIZE)
	{
		return false;
	}
	if (HAL_SPI_Init(&ctx->spi_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_SPI_Init(&ctx->spi_handle) != FW_STATUS_BUSY)
	{
		return false;
	}

	config.clock_hz = 0U;
	if (HAL_SPI_Configure(&ctx->spi_handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (ctx->spi_ctx.is_configured)
	{
		return false;
	}
	config = test_spi_mode0_config();
	if (HAL_SPI_Configure(&ctx->spi_handle, &config) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/* @brief Verify a nonblocking transfer attempt reports TIMEOUT with a partial count. */
static bool test_spi_nonblocking_timeout(TestSpiContext_t *ctx)
{
	uint8_t tx[8];
	uint8_t rx[8];
	size_t count = TEST_SPI_SENTINEL_SIZE;
	uint32_t i;
	FW_Status_t st;

	for (i = 0U; i < sizeof(tx); i++)
	{
		tx[i] = (uint8_t)(0x10U + i);
		rx[i] = 0U;
	}
	test_spi_cs(ctx, true);
	st = HAL_SPI_Transfer(&ctx->spi_handle, tx, rx, sizeof(tx), 0U, &count);
	test_spi_cs(ctx, false);
	if (st != FW_STATUS_TIMEOUT)
	{
		return false;
	}
	if (count >= sizeof(tx))
	{
		return false;
	}

	// let any in-flight frame finish, then reconfigure to restore clean idle state
	SysTick_DelayMs(TEST_SPI_SETTLE_MS);
	return HAL_SPI_Configure(&ctx->spi_handle, &(HAL_SPI_Config_t){
		.clock_hz = TEST_SPI_BAUD_CLOCK_HZ,
		.role = HAL_SPI_ROLE_MASTER,
		.data_bits = HAL_SPI_DATA_BITS_8,
		.bit_order = HAL_SPI_BIT_ORDER_MSB_FIRST,
		.cpol = HAL_SPI_CPOL_LOW,
		.cpha = HAL_SPI_CPHA_FIRST_EDGE,
	}) == FW_STATUS_OK;
}

/* @brief Run mode-0 loopback patterns over the SPI2 MISO/MOSI jumper. */
static bool test_spi_mode0_loopback(TestSpiContext_t *ctx)
{
	uint8_t rx[sizeof(sTestSpiPattern)];
	uint8_t dummy_rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0U;

	test_spi_cs(ctx, true);
	if (HAL_SPI_Transfer(&ctx->spi_handle, sTestSpiSingle, rx,
		sizeof(sTestSpiSingle), TEST_SPI_TIMEOUT_MS, &count) != FW_STATUS_OK)
	{
		test_spi_cs(ctx, false);
		return false;
	}
	test_spi_cs(ctx, false);
	if ((count != sizeof(sTestSpiSingle)) ||
		!test_spi_bytes_equal(rx, sTestSpiSingle, sizeof(sTestSpiSingle)))
	{
		return false;
	}

	test_spi_cs(ctx, true);
	if (HAL_SPI_Transfer(&ctx->spi_handle, sTestSpiPattern, rx,
		sizeof(sTestSpiPattern), TEST_SPI_TIMEOUT_MS, &count) != FW_STATUS_OK)
	{
		test_spi_cs(ctx, false);
		return false;
	}
	test_spi_cs(ctx, false);
	if ((count != sizeof(sTestSpiPattern)) ||
		!test_spi_bytes_equal(rx, sTestSpiPattern, sizeof(sTestSpiPattern)))
	{
		return false;
	}

	// NULL tx clocks dummy 0xFF bytes through the loopback jumper
	test_spi_cs(ctx, true);
	if (HAL_SPI_Transfer(&ctx->spi_handle, NULL, dummy_rx, sizeof(dummy_rx),
		TEST_SPI_TIMEOUT_MS, &count) != FW_STATUS_OK)
	{
		test_spi_cs(ctx, false);
		return false;
	}
	test_spi_cs(ctx, false);
	if ((count != sizeof(dummy_rx)) ||
		(dummy_rx[0] != 0xFFU) || (dummy_rx[1] != 0xFFU) ||
		(dummy_rx[2] != 0xFFU) || (dummy_rx[3] != 0xFFU))
	{
		return false;
	}

	// NULL rx discards the looped-back bytes
	test_spi_cs(ctx, true);
	if (HAL_SPI_Transfer(&ctx->spi_handle, sTestSpiMode3Pattern, NULL,
		sizeof(sTestSpiMode3Pattern), TEST_SPI_TIMEOUT_MS, &count) !=
		FW_STATUS_OK)
	{
		test_spi_cs(ctx, false);
		return false;
	}
	test_spi_cs(ctx, false);
	if (count != sizeof(sTestSpiMode3Pattern))
	{
		return false;
	}

	return true;
}

/* @brief Reconfigure mode 3 (CPOL high, CPHA second edge, 2 MHz) and verify loopback. */
static bool test_spi_mode3_loopback(TestSpiContext_t *ctx)
{
	HAL_SPI_Config_t config =
	{
		.clock_hz = TEST_SPI_MODE3_CLOCK_HZ,
		.role = HAL_SPI_ROLE_MASTER,
		.data_bits = HAL_SPI_DATA_BITS_8,
		.bit_order = HAL_SPI_BIT_ORDER_MSB_FIRST,
		.cpol = HAL_SPI_CPOL_HIGH,
		.cpha = HAL_SPI_CPHA_SECOND_EDGE,
	};
	uint8_t rx[sizeof(sTestSpiMode3Pattern)];
	size_t count = 0U;

	if (HAL_SPI_Configure(&ctx->spi_handle, &config) != FW_STATUS_OK)
	{
		return false;
	}
	test_spi_cs(ctx, true);
	if (HAL_SPI_Transfer(&ctx->spi_handle, sTestSpiMode3Pattern, rx,
		sizeof(sTestSpiMode3Pattern), TEST_SPI_TIMEOUT_MS, &count) !=
		FW_STATUS_OK)
	{
		test_spi_cs(ctx, false);
		return false;
	}
	test_spi_cs(ctx, false);
	if ((count != sizeof(sTestSpiMode3Pattern)) ||
		!test_spi_bytes_equal(rx, sTestSpiMode3Pattern,
			sizeof(sTestSpiMode3Pattern)))
	{
		return false;
	}

	return true;
}

/* @brief Drive one LD2 on/off indication cycle with SysTick timing. */
static void test_spi_blink_once(Dev_LED_t *led, uint32_t half_period_ms)
{
	(void)Dev_LED_On(led);
	SysTick_DelayMs(half_period_ms);
	(void)Dev_LED_Off(led);
	SysTick_DelayMs(half_period_ms);
}

int main(void)
{
	TestSpiContext_t ctx = { 0 };
	bool passed = true;
	uint32_t half_period_ms = TEST_SPI_PASS_HALF_MS;

	if (STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig()) != FW_STATUS_OK)
	{
		passed = false;
	}
	if (SysTick_Init((BSP_NUCLEO_F446RE_HCLK_HZ / 1000U) - 1U) != STATUS_OK)
	{
		passed = false;
	}
	if (!test_spi_bind_led(&ctx))
	{
		return 0;
	}

	test_spi_bind_timebase(&ctx);
	if (passed && (OS_Time_Init(&ctx.time_handle) != FW_STATUS_OK))
	{
		passed = false;
	}
	if (passed && !test_spi_configure_pins(&ctx))
	{
		passed = false;
	}
	if (passed && !test_spi_bind_backend(&ctx))
	{
		passed = false;
	}
	if (passed && !test_spi_preinit_and_configure(&ctx))
	{
		passed = false;
	}
	if (passed && !test_spi_nonblocking_timeout(&ctx))
	{
		passed = false;
	}
	if (passed && !test_spi_mode0_loopback(&ctx))
	{
		passed = false;
	}
	if (passed && !test_spi_mode3_loopback(&ctx))
	{
		passed = false;
	}
	if (passed && (Dev_LED_Off(&ctx.led) != FW_STATUS_OK))
	{
		passed = false;
	}
	if (passed)
	{
		SysTick_DelayMs(TEST_SPI_SETTLE_MS);
	}
	if (!passed)
	{
		half_period_ms = TEST_SPI_FAIL_HALF_MS;
	}

	while (true)
	{
		test_spi_blink_once(&ctx.led, half_period_ms);
	}
}
