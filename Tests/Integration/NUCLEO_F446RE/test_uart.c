/**
 * @file    test_uart.c
 * @brief   NUCLEO-F446RE UART HAL integration test over the ST-LINK VCP (USART2).
 * @ingroup tests_nucleo_f446re
 *
 * Runs in task context on the target board. The test initializes the platform
 * clock, SysTick, and the TIM5 timebase (through OS Time), configures the BSP
 * USART2 VCP pins (PA2/PA3 AF7) through the GPIO HAL, binds the STM32F4 UART
 * HAL backend, and checks:
 *   - uninitialized configure/write ERROR paths with output unchanged;
 *   - init success, active re-init BUSY, invalid configuration rejection, and
 *     115200 8N1 TX_RX configure success;
 *   - non-blocking read TIMEOUT with timeout_ms=0 and received count 0;
 *   - finite 20 ms read TIMEOUT measured through the active OS Time timebase;
 *   - host handshake over the ST-LINK VCP: periodic READY banner until the
 *     host sends 'S', then "GO\r\n", a fixed 16-byte payload received from the
 *     host and echoed back byte-for-byte.
 *
 * Result indication on LD2:
 *   PASS: 500 ms on / 500 ms off (host handshake and echo verified)
 *   FAIL: 100 ms on / 100 ms off (self-check, timeout, or host exchange failed)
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
#include "hal/hal_uart.h"

#include "os/os_time.h"

#include "bsp_nucleo_f446re.h"
#include "os_time_baremetal.h"
#include "stm32f4_hal_clock.h"
#include "stm32f4_hal_gpio.h"
#include "stm32f4_hal_uart.h"
#include "stm32f4_os_time_provider.h"
#include "stm32f446xx.h"
#include "stm32f446xx_common_driver.h"

/*
 * @TEST_UART_TIMING
 * Board test timing constants in milliseconds.
 */
#define TEST_UART_READ_TIMEOUT_MS				20U
#define TEST_UART_READ_TOLERANCE_LOW_MS			19U
#define TEST_UART_READ_TOLERANCE_HIGH_MS		100U
#define TEST_UART_HOST_WAIT_MS					15000U
#define TEST_UART_PROMPT_DELAY_MS				100U
#define TEST_UART_BANNER_TIMEOUT_MS				200U
#define TEST_UART_GO_TIMEOUT_MS					200U
#define TEST_UART_PAYLOAD_TIMEOUT_MS			5000U
#define TEST_UART_ECHO_TIMEOUT_MS				1000U
#define TEST_UART_SETTLE_MS						1U
#define TEST_UART_PASS_HALF_MS					500U
#define TEST_UART_FAIL_HALF_MS					100U
#define TEST_UART_DRAIN_LIMIT					64U
#define TEST_UART_HOST_START_BYTE				0x53U /**< 'S' */
#define TEST_UART_SENTINEL_SIZE					0xDEADU
#define TEST_UART_INVALID_BAUD					0U

static const uint8_t sTestUartBanner[] = "NUCLEO-F446RE UART HAL READY\r\n";
static const uint8_t sTestUartGo[] = "GO\r\n";
static const uint8_t sTestUartPayload[] = "NUCLEO-UART-ECHO";

#define TEST_UART_BANNER_LEN		(sizeof(sTestUartBanner) - 1U)
#define TEST_UART_GO_LEN			(sizeof(sTestUartGo) - 1U)
#define TEST_UART_PAYLOAD_LEN		(sizeof(sTestUartPayload) - 1U)

/*
 * @TestUartContext_t
 * Test-owned provider/adapter/time handle, GPIO port handle, LED device, and
 * UART backend/handle bound at the composition level of this test.
 */
typedef struct
{
	STM32F4_OsTime_Context_t	provider;
	OS_BareMetal_Time_Context_t	adapter;
	OS_Time_Handle_t			time_handle;
	STM32F4_GPIO_Context_t		gpio_ctx;
	HAL_GPIO_Handle_t			gpio_handle;
	HAL_GPIO_Pin_t				led_pin;
	Dev_LED_t					led;
	STM32F4_UART_Context_t		uart_ctx;
	HAL_UART_Handle_t			uart_handle;
} TestUartContext_t;

/* @brief Bind the LD2 LED and port A GPIO handle. */
static bool test_uart_bind_led(TestUartContext_t *ctx)
{
	HAL_GPIO_Config_t led_config =
	{
		.mode = HAL_GPIO_MODE_OUTPUT,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_LOW,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = 0U,
	};

	if (STM32F4_GPIO_ContextInit(&ctx->gpio_ctx,
		BSP_NUCLEO_F446RE_LED_LD2_PORT) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->gpio_handle.ops = &STM32F4_GPIO_Ops;
	ctx->gpio_handle.context = &ctx->gpio_ctx;
	ctx->led_pin = BSP_NUCLEO_F446RE_LED_LD2_Pin();

	if (HAL_GPIO_Init(&ctx->gpio_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpio_handle, ctx->led_pin, &led_config) !=
		FW_STATUS_OK)
	{
		return false;
	}
	if (Dev_LED_Init(&ctx->led, &ctx->gpio_handle, ctx->led_pin,
		BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_OK)
	{
		return false;
	}
	if (Dev_LED_Off(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/* @brief Configure the BSP USART2 VCP TX/RX pins for AF7 through the GPIO HAL. */
static bool test_uart_configure_pins(TestUartContext_t *ctx)
{
	HAL_GPIO_Config_t pin_config =
	{
		.mode = HAL_GPIO_MODE_ALTERNATE,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_HIGH,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = BSP_NUCLEO_F446RE_UART2_AlternateFunction(),
	};

	if (HAL_GPIO_Configure(&ctx->gpio_handle,
		BSP_NUCLEO_F446RE_UART2_TX_Pin(), &pin_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpio_handle,
		BSP_NUCLEO_F446RE_UART2_RX_Pin(), &pin_config) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/* @brief Bind the TIM5 provider, bare-metal adapter, and OS Time handle. */
static void test_uart_bind_timebase(TestUartContext_t *ctx)
{
	ctx->adapter.source_ops = &STM32F4_OsTime_Ops;
	ctx->adapter.source_context = &ctx->provider;
	ctx->adapter.is_initialized = false;
	ctx->time_handle.ops = &OS_BareMetal_Time_Ops;
	ctx->time_handle.context = &ctx->adapter;
}

/* @brief Bind the STM32F4 UART backend instance to the probe handle. */
static bool test_uart_bind_backend(TestUartContext_t *ctx)
{
	if (STM32F4_UART_ContextInit(&ctx->uart_ctx,
		BSP_NUCLEO_F446RE_UART2_Instance()) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->uart_handle.ops = &STM32F4_UART_Ops;
	ctx->uart_handle.context = &ctx->uart_ctx;

	return true;
}

/* @brief Verify pre-init, init/busy, invalid-config, and configure paths. */
static bool test_uart_preinit_and_configure(TestUartContext_t *ctx)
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
	uint8_t probe = 0U;
	size_t count = TEST_UART_SENTINEL_SIZE;

	/* Uninitialized handle: configure/write return ERROR and leave output unchanged. */
	if (HAL_UART_Configure(&ctx->uart_handle, &config) != FW_STATUS_ERROR)
	{
		return false;
	}
	if (HAL_UART_Write(&ctx->uart_handle, &probe, 1U, 0U, &count) !=
		FW_STATUS_ERROR)
	{
		return false;
	}
	if (count != TEST_UART_SENTINEL_SIZE)
	{
		return false;
	}

	if (HAL_UART_Init(&ctx->uart_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_UART_Init(&ctx->uart_handle) != FW_STATUS_BUSY)
	{
		return false;
	}

	config.baud_rate = TEST_UART_INVALID_BAUD;
	if (HAL_UART_Configure(&ctx->uart_handle, &config) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	config.baud_rate = 115200U;
	if (ctx->uart_ctx.is_configured)
	{
		return false;
	}
	if (HAL_UART_Configure(&ctx->uart_handle, &config) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/* @brief Drain stale VCP bytes and verify timeout_ms=0 and finite read timeouts. */
static bool test_uart_timeout_paths(TestUartContext_t *ctx)
{
	uint8_t byte = 0U;
	size_t count = TEST_UART_SENTINEL_SIZE;
	uint32_t guard;
	uint32_t start_ms = 0U;
	uint32_t end_ms = 0U;
	uint32_t elapsed_ms;
	FW_Status_t st;

	for (guard = 0U; guard < TEST_UART_DRAIN_LIMIT; guard++)
	{
		count = TEST_UART_SENTINEL_SIZE;
		st = HAL_UART_Read(&ctx->uart_handle, &byte, 1U, 0U, &count);
		if (st == FW_STATUS_OK)
		{
			continue;
		}
		if (st != FW_STATUS_TIMEOUT)
		{
			return false;
		}
		break;
	}
	if (guard == TEST_UART_DRAIN_LIMIT)
	{
		return false;
	}

	/* timeout_ms=0 on an idle line: one immediate attempt, zero bytes, TIMEOUT. */
	count = TEST_UART_SENTINEL_SIZE;
	st = HAL_UART_Read(&ctx->uart_handle, &byte, 1U, 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U))
	{
		return false;
	}

	/* Finite 20 ms timeout uses the active TIM5 timebase and stores zero bytes. */
	if (OS_Time_Get(&ctx->time_handle, &start_ms) != FW_STATUS_OK)
	{
		return false;
	}
	count = TEST_UART_SENTINEL_SIZE;
	st = HAL_UART_Read(&ctx->uart_handle, &byte, 1U,
		TEST_UART_READ_TIMEOUT_MS, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U))
	{
		return false;
	}
	if (OS_Time_Get(&ctx->time_handle, &end_ms) != FW_STATUS_OK)
	{
		return false;
	}
	elapsed_ms = FW_TimeElapsedMs(start_ms, end_ms);
	if ((elapsed_ms < TEST_UART_READ_TOLERANCE_LOW_MS) ||
		(elapsed_ms > TEST_UART_READ_TOLERANCE_HIGH_MS))
	{
		return false;
	}

	return true;
}

/* @brief Wait for the host start byte while periodically sending the READY banner. */
static bool test_uart_wait_host(TestUartContext_t *ctx)
{
	uint32_t start_ms = 0U;
	uint32_t now_ms = 0U;
	uint8_t byte = 0U;
	size_t count;
	FW_Status_t st;

	if (OS_Time_Get(&ctx->time_handle, &start_ms) != FW_STATUS_OK)
	{
		return false;
	}

	for (;;)
	{
		count = 0U;
		st = HAL_UART_Write(&ctx->uart_handle, sTestUartBanner,
			TEST_UART_BANNER_LEN, TEST_UART_BANNER_TIMEOUT_MS, &count);
		if ((st != FW_STATUS_OK) || (count != TEST_UART_BANNER_LEN))
		{
			return false;
		}

		count = 0U;
		st = HAL_UART_Read(&ctx->uart_handle, &byte, 1U, 0U, &count);
		if (st == FW_STATUS_OK)
		{
			if ((count == 1U) && (byte == TEST_UART_HOST_START_BYTE))
			{
				return true;
			}
		}
		else if (st != FW_STATUS_TIMEOUT)
		{
			return false;
		}

		if (OS_Time_Get(&ctx->time_handle, &now_ms) != FW_STATUS_OK)
		{
			return false;
		}
		if (FW_TimeElapsedMs(start_ms, now_ms) >= TEST_UART_HOST_WAIT_MS)
		{
			return false;
		}
		SysTick_DelayMs(TEST_UART_PROMPT_DELAY_MS);
	}
}

/* @brief Send GO, receive the fixed payload from the host, and echo it back. */
static bool test_uart_host_exchange(TestUartContext_t *ctx)
{
	uint8_t rx_buffer[TEST_UART_PAYLOAD_LEN];
	size_t count = 0U;
	uint32_t i;

	count = 0U;
	if (HAL_UART_Write(&ctx->uart_handle, sTestUartGo, TEST_UART_GO_LEN,
		TEST_UART_GO_TIMEOUT_MS, &count) != FW_STATUS_OK)
	{
		return false;
	}
	if (count != TEST_UART_GO_LEN)
	{
		return false;
	}

	count = 0U;
	if (HAL_UART_Read(&ctx->uart_handle, rx_buffer, TEST_UART_PAYLOAD_LEN,
		TEST_UART_PAYLOAD_TIMEOUT_MS, &count) != FW_STATUS_OK)
	{
		return false;
	}
	if (count != TEST_UART_PAYLOAD_LEN)
	{
		return false;
	}
	for (i = 0U; i < TEST_UART_PAYLOAD_LEN; i++)
	{
		if (rx_buffer[i] != sTestUartPayload[i])
		{
			return false;
		}
	}

	count = 0U;
	if (HAL_UART_Write(&ctx->uart_handle, rx_buffer, TEST_UART_PAYLOAD_LEN,
		TEST_UART_ECHO_TIMEOUT_MS, &count) != FW_STATUS_OK)
	{
		return false;
	}
	if (count != TEST_UART_PAYLOAD_LEN)
	{
		return false;
	}

	return true;
}

/* @brief Drive one LD2 on/off indication cycle with SysTick timing. */
static void test_uart_blink_once(Dev_LED_t *led, uint32_t half_period_ms)
{
	/* Best-effort indication: a failure here leaves the LED unchanged. */
	(void)Dev_LED_On(led);
	SysTick_DelayMs(half_period_ms);
	(void)Dev_LED_Off(led);
	SysTick_DelayMs(half_period_ms);
}

int main(void)
{
	TestUartContext_t ctx = { 0 };
	bool passed = true;
	uint32_t half_period_ms = TEST_UART_PASS_HALF_MS;

	if (STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig()) != FW_STATUS_OK)
	{
		passed = false;
	}
	if (SysTick_Init((BSP_NUCLEO_F446RE_HCLK_HZ / 1000U) - 1U) != STATUS_OK)
	{
		passed = false;
	}

	if (!test_uart_bind_led(&ctx))
	{
		return 0;
	}

	test_uart_bind_timebase(&ctx);
	if (passed && (OS_Time_Init(&ctx.time_handle) != FW_STATUS_OK))
	{
		passed = false;
	}

	if (passed && !test_uart_configure_pins(&ctx))
	{
		passed = false;
	}
	if (passed && !test_uart_bind_backend(&ctx))
	{
		passed = false;
	}
	if (passed && !test_uart_preinit_and_configure(&ctx))
	{
		passed = false;
	}
	if (passed && !test_uart_timeout_paths(&ctx))
	{
		passed = false;
	}
	if (passed && !test_uart_wait_host(&ctx))
	{
		passed = false;
	}
	if (passed && !test_uart_host_exchange(&ctx))
	{
		passed = false;
	}
	if (passed && (Dev_LED_Off(&ctx.led) != FW_STATUS_OK))
	{
		passed = false;
	}
	if (passed)
	{
		SysTick_DelayMs(TEST_UART_SETTLE_MS);
	}

	if (!passed)
	{
		half_period_ms = TEST_UART_FAIL_HALF_MS;
	}

	while (true)
	{
		test_uart_blink_once(&ctx.led, half_period_ms);
	}
}
