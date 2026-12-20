/**
 * @file    test_baseline.c
 * @brief   NUCLEO-F446RE baseline integration test for the driver set.
 * @ingroup tests_nucleo_f446re
 *
 * The test runs in thread context, initializes the NUCLEO-F446RE platform clock
 * before any peripheral clock, uses the platform driver API and the Cortex-M4
 * DWT cycle counter for timing measurements, and does not depend on the
 * framework HAL contracts.
 *
 * Expected board setup:
 *   PA5  LD2 green LED, push-pull output
 *   PC13 B1 user button, active-low, external pull-up on the board
 *   PA9  USART1 TX, 115200 8N1, optional USB-to-TTL
 *   PA10 USART1 RX, optional
 *   HSE 8 MHz from ST-LINK MCO in bypass mode (MB1136 C-02 or later)
 *
 * UART output format:
 *   T1 version: actual=0x00010000 expected=0x00010000 [PASS]
 *   T2 systick: reload=167999 delay10ms_cycles=1680000 delay100us_cycles=16800 [PASS]
 *   T3 clock: init=ok sysclk=168000000 hclk=168000000 pclk1=42000000 pclk2=84000000 [PASS]
 *   T4 gpio: toggles=4 readback=ok timing=ok elapsed_cycles=... [PASS]
 *   T5 button: optional; press/release, or SKIP when not pressed
 *   T6 uart: info USART1 115200 8N1 (host log is the check)
 *   T7 fpu: 1.5*2.5+0.5=4.25 [PASS]
 *   SUMMARY: 5/5 mandatory checks passed
 *   OPTIONAL: T5 button=SKIP/PASS/FAIL
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_assert.h"
#include "common/common_compiler.h"
#include "common/common_status.h"
#include "common/common_types.h"
#include "model_defines.h"
#include "model_features.h"

#include "bsp_nucleo_f446re.h"
#include "stm32f4_hal_clock.h"
#include "stm32f446xx.h"

FW_STATIC_ASSERT(sizeof(uint32_t) == 4U, "uint32_t must be 4 bytes");

#define EXPECTED_SYSCLK_HZ			BSP_NUCLEO_F446RE_SYSCLK_HZ
#define EXPECTED_HCLK_HZ			BSP_NUCLEO_F446RE_HCLK_HZ
#define EXPECTED_PCLK1_HZ			BSP_NUCLEO_F446RE_PCLK1_HZ
#define EXPECTED_PCLK2_HZ			BSP_NUCLEO_F446RE_PCLK2_HZ
#define EXPECTED_VERSION			((1U << 16) | (0U << 8) | 0U)
#define BUTTON_TIMEOUT_MS			10000U
#define BUTTON_STABLE_SAMPLES		3U
#define BUTTON_SAMPLE_MS			25U
#define LED_PASS_HALF_MS			500U
#define LED_FAIL_HALF_MS			100U
#define T5_LEAD_OFF_MS				1000U
#define UART_BAUD					115200U
#define UART_SETTLE_MS				10U
#define TEST_DELAY_MS				10U
#define TEST_DELAY_US				100U
#define DWT_DEMCR					(*(volatile uint32_t *)0xE000EDFCU)
#define DWT_CTRL					(*(volatile uint32_t *)0xE0001000U)
#define DWT_CYCCNT					(*(volatile uint32_t *)0xE0001004U)
#define DEMCR_TRCENA				(1U << 24)
#define DWT_CYCCNTENA				(1U << 0)

typedef struct
{
	USART_Handle_t	uart;
	uint32_t		passed;
	uint32_t		total;
	uint32_t		fail_mask;
	uint32_t		systick_reload;
	uint32_t		delay_cycles;
	uint32_t		delay_us_cycles;
	uint32_t		sysclk;
	uint32_t		hclk;
	uint32_t		pclk1;
	uint32_t		pclk2;
	uint32_t		clock_status;
	bool			uart_ok;
	bool			systick_ok;
	bool			dwt_ok;
	uint8_t button_state; /* 0 = skipped, 1 = passed, 2 = failed */
} TestContext_t;

static void busy_delay_ms(uint32_t ms)
{
	volatile uint32_t loops = ms * 4000U;

	while (loops > 0U)
	{
		loops--;
	}
}

static void delay_ms(TestContext_t *ctx, uint32_t ms)
{
	if (ctx->systick_ok)
	{
		SysTick_DelayMs(ms);
	}
	else
	{
		busy_delay_ms(ms);
	}
}

static void send_char(TestContext_t *ctx, char ch)
{
	uint8_t byte = (uint8_t)ch;

	if (!ctx->uart_ok)
	{
		return;
	}

	if (USART_SendData(&ctx->uart, &byte, 1U) != STATUS_OK)
	{
		ctx->uart_ok = false;
	}
}

static void send_text(TestContext_t *ctx, const char *text)
{
	while ((text != NULL) && (*text != '\0'))
	{
		send_char(ctx, *text);
		text++;
	}
}

static void send_line(TestContext_t *ctx, const char *text)
{
	send_text(ctx, text);
	send_char(ctx, '\r');
	send_char(ctx, '\n');
}

static void send_u32(TestContext_t *ctx, uint32_t value)
{
	char digits[10];
	uint8_t count = 0U;

	if (value == 0U)
	{
		send_char(ctx, '0');
		return;
	}

	while ((value > 0U) && (count < sizeof(digits)))
	{
		digits[count] = (char)('0' + (value % 10U));
		count++;
		value /= 10U;
	}

	while (count > 0U)
	{
		count--;
		send_char(ctx, digits[count]);
	}
}

static void send_hex32(TestContext_t *ctx, uint32_t value)
{
	static const char hex[] = "0123456789ABCDEF";

	send_text(ctx, "0x");
	for (uint32_t nibble = 0U; nibble < 8U; nibble++)
	{
		uint32_t shift = (7U - nibble) * 4U;
		send_char(ctx, hex[(value >> shift) & 0x0FU]);
	}
}

static void record_status(TestContext_t *ctx, uint32_t bit, bool passed)
{
	ctx->total++;
	if (passed)
	{
		ctx->passed++;
		send_line(ctx, " [PASS]");
	}
	else
	{
		ctx->fail_mask |= (1U << bit);
		send_line(ctx, " [FAIL]");
	}
}

static bool uart_init(TestContext_t *ctx)
{
	GPIO_Handle_t pins = {0};

	pins.pGPIOx = GPIOA;
	pins.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_ALTFN;
	pins.GPIO_PinConfig.GPIO_PinAltFunMode = 7U;
	pins.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	pins.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;
	pins.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;

	pins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_9;
	if (GPIO_Init(&pins) != STATUS_OK)
	{
		return false;
	}

	pins.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_10;
	if (GPIO_Init(&pins) != STATUS_OK)
	{
		return false;
	}

	ctx->uart.pUSARTx = USART1;
	ctx->uart.USART_Config.USART_Baud = UART_BAUD;
	ctx->uart.USART_Config.USART_Mode = USART_MODE_TXRX;
	ctx->uart.USART_Config.USART_NoOfStopBits = USART_STOPBITS_1;
	ctx->uart.USART_Config.USART_WordLength = USART_WORDLEN_8BITS;
	ctx->uart.USART_Config.USART_ParityControl = USART_PARITY_DISABLE;
	ctx->uart.USART_Config.USART_HWFlowControl = USART_HW_FLOW_CTRL_NONE;

	if (USART_Init(&ctx->uart) != STATUS_OK)
	{
		return false;
	}

	if (USART_PeripheralControl(USART1, ENABLE) != STATUS_OK)
	{
		return false;
	}

	return true;
}

static bool led_init(void)
{
	GPIO_Handle_t led = {0};

	led.pGPIOx = GPIOA;
	led.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_5;
	led.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_OUT;
	led.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
	led.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	led.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;

	return GPIO_Init(&led) == STATUS_OK;
}

static bool button_init(void)
{
	GPIO_Handle_t button = {0};

	button.pGPIOx = GPIOC;
	button.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_13;
	button.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_IN;
	button.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
	button.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;

	return GPIO_Init(&button) == STATUS_OK;
}

static bool dwt_init(void)
{
	DWT_DEMCR |= DEMCR_TRCENA;
	DWT_CYCCNT = 0U;
	DWT_CTRL |= DWT_CYCCNTENA;
	return (DWT_CTRL & DWT_CYCCNTENA) != 0U;
}

static uint32_t dwt_elapsed(uint32_t start)
{
	return DWT_CYCCNT - start;
}

static bool wait_for_button(TestContext_t *ctx, uint8_t expected, uint32_t timeout_ms)
{
	uint32_t elapsed_ms = 0U;
	uint8_t stable = 0U;

	while (elapsed_ms < timeout_ms)
	{
		if (GPIO_PinRead(GPIOC, GPIO_PIN_NO_13) == expected)
		{
			stable++;
			if (stable >= BUTTON_STABLE_SAMPLES)
			{
				return true;
			}
		}
		else
		{
			stable = 0U;
		}

		delay_ms(ctx, BUTTON_SAMPLE_MS);
		elapsed_ms += BUTTON_SAMPLE_MS;
	}

	return false;
}

static bool wait_for_press(TestContext_t *ctx, uint32_t timeout_ms)
{
	uint32_t elapsed_ms = 0U;
	uint8_t stable = 0U;

	while (elapsed_ms < timeout_ms)
	{
		if (GPIO_PinRead(GPIOC, GPIO_PIN_NO_13) == GPIO_PIN_RESET)
		{
			stable++;
			if (stable >= BUTTON_STABLE_SAMPLES)
			{
				return true;
			}
		}
		else
		{
			stable = 0U;
		}

		delay_ms(ctx, BUTTON_SAMPLE_MS);
		elapsed_ms += BUTTON_SAMPLE_MS;
	}

	return false;
}

static void blink_led(TestContext_t *ctx, uint32_t half_ms)
{
	(void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
	delay_ms(ctx, half_ms);
}

static void run_systick_test(TestContext_t *ctx, uint32_t bit)
{
	bool passed = ctx->systick_ok;

	ctx->delay_cycles = 0U;
	ctx->delay_us_cycles = 0U;
	send_text(ctx, "T2 systick: reload=");
	send_u32(ctx, ctx->systick_reload);

	if (ctx->systick_ok)
	{
		uint32_t expected_ms = (ctx->hclk / 1000U) * TEST_DELAY_MS;
		uint32_t expected_us = (ctx->hclk / 1000000U) * TEST_DELAY_US;

		if (ctx->dwt_ok)
		{
			uint32_t start_ms = DWT_CYCCNT;
			SysTick_DelayMs(TEST_DELAY_MS);
			ctx->delay_cycles = dwt_elapsed(start_ms);

			uint32_t start_us = DWT_CYCCNT;
			SysTick_DelayUs(TEST_DELAY_US);
			ctx->delay_us_cycles = dwt_elapsed(start_us);

			send_text(ctx, " delay10ms_cycles=");
			send_u32(ctx, ctx->delay_cycles);
			send_text(ctx, " delay100us_cycles=");
			send_u32(ctx, ctx->delay_us_cycles);

			bool ms_ok = (ctx->delay_cycles >= (expected_ms - (expected_ms / 10U))) &&
							(ctx->delay_cycles <= (expected_ms + (expected_ms / 10U)));
			bool us_ok = (ctx->delay_us_cycles >= (expected_us - (expected_us / 2U))) &&
							(ctx->delay_us_cycles <= (expected_us + (expected_us / 2U)));
			passed = ms_ok && us_ok;
		}
		else
		{
			SysTick_DelayMs(TEST_DELAY_MS);
			SysTick_DelayUs(TEST_DELAY_US);
			send_text(ctx, " delay10ms_cycles=unavailable delay100us_cycles=unavailable");
			passed = true;
		}
	}

	record_status(ctx, bit, passed);
}

static void run_gpio_test(TestContext_t *ctx, uint32_t bit)
{
	bool readback_ok = true;
	bool timing_ok = true;
	uint32_t elapsed = 0U;

	(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_RESET);
	uint32_t start = ctx->dwt_ok ? DWT_CYCCNT : 0U;

	for (uint32_t toggle = 0U; toggle < 4U; toggle++)
	{
		uint8_t expected_state = ((toggle % 2U) == 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;
		Status_t status = GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
		delay_ms(ctx, LED_PASS_HALF_MS);

		if ((status != STATUS_OK) ||
			(GPIO_PinGetOutputState(GPIOA, GPIO_PIN_NO_5) != expected_state))
		{
			readback_ok = false;
			break;
		}
	}

	if (ctx->dwt_ok)
	{
		elapsed = dwt_elapsed(start);
		uint32_t expected = (ctx->hclk / 1000U) * (4U * LED_PASS_HALF_MS);
		if (expected > 0U)
		{
			timing_ok = (elapsed >= (expected - (expected / 10U))) &&
						(elapsed <= (expected + (expected / 10U)));
		}
	}

	send_text(ctx, "T4 gpio: toggles=4 readback=");
	send_text(ctx, readback_ok ? "ok" : "bad");
	send_text(ctx, " timing=");
	if (!ctx->dwt_ok)
	{
		send_text(ctx, "unavailable");
	}
	else
	{
		send_text(ctx, timing_ok ? "ok" : "bad");
		send_text(ctx, " elapsed_cycles=");
		send_u32(ctx, elapsed);
	}

	record_status(ctx, bit, readback_ok && timing_ok);
}

static void run_fpu_test(TestContext_t *ctx, uint32_t bit)
{
	volatile float left = 1.5f;
	volatile float right = 2.5f;
	volatile float result;

	result = (left * right) + 0.5f;

	send_text(ctx, "T7 fpu: 1.5*2.5+0.5=");
	if ((result > 4.24f) && (result < 4.26f))
	{
		send_text(ctx, "4.25");
		record_status(ctx, bit, true);
	}
	else
	{
		send_text(ctx, "bad");
		record_status(ctx, bit, false);
	}
}

static void run_button_test(TestContext_t *ctx, uint32_t bit)
{
	uint8_t idle;

	ctx->button_state = 0U;
	(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_RESET);

	if (!button_init())
	{
		send_line(ctx, "T5 button: init failed (optional) [SKIP]");
		return;
	}

	idle = GPIO_PinRead(GPIOC, GPIO_PIN_NO_13);
	send_text(ctx, "T5 button: idle=");
	send_char(ctx, (idle == GPIO_PIN_SET) ? '1' : '0');
	send_line(ctx, " expected=1 (optional)");

	if (idle != GPIO_PIN_SET)
	{
		send_line(ctx, "T5 button: skipped because idle is not 1 [SKIP]");
		return;
	}

	/* Keep PA5 dark briefly so the T5 prompt is separated from the T4 pattern. */
	(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_RESET);
	delay_ms(ctx, T5_LEAD_OFF_MS);

	send_line(ctx, "T5 button (optional): press B1 within 10 s; skip otherwise");
	send_line(ctx, "T5 button: LED on while waiting");
	(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_SET);

	if (!wait_for_press(ctx, BUTTON_TIMEOUT_MS))
	{
		(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_RESET);
		send_line(ctx, "T5 button: no press within 10 s [SKIP]");
		return;
	}

	(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_SET);
	if (!wait_for_button(ctx, GPIO_PIN_SET, BUTTON_TIMEOUT_MS))
	{
		(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_RESET);
		ctx->fail_mask |= (1U << bit);
		ctx->button_state = 2U;
		send_line(ctx, "T5 button: pressed=0 released=timeout [FAIL]");
		return;
	}

	(void)GPIO_PinWrite(GPIOA, GPIO_PIN_NO_5, GPIO_PIN_RESET);
	ctx->button_state = 1U;
	send_line(ctx, "T5 button: pressed=0 released=1 [PASS]");
}

int main(void)
{
	TestContext_t ctx = {0};
	FW_Status_t clock_status;
	uint32_t version;
	uint32_t half_ms;

	clock_status = STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig());
	ctx.clock_status = (uint32_t)clock_status;

	if (!led_init())
	{
	/* Without the LED the test cannot report a result. */
		return 0;
	}

	ctx.sysclk = RCC_GetSYSCLKValue();
	ctx.hclk = RCC_GetHCLKValue();
	ctx.pclk1 = RCC_GetPCLK1Value();
	ctx.pclk2 = RCC_GetPCLK2Value();
	ctx.systick_reload = (ctx.hclk > 0U) ? ((ctx.hclk / 1000U) - 1U) : 0U;
	ctx.systick_ok = (ctx.systick_reload > 0U) &&
						(SysTick_Init(0U) == STATUS_INVALID_PARAM) &&
						(SysTick_Init(SYSTICK_LOAD_MAX + 1U) == STATUS_INVALID_PARAM) &&
						(SysTick_Init(ctx.systick_reload) == STATUS_OK);
	ctx.dwt_ok = dwt_init();

	ctx.uart_ok = uart_init(&ctx);
	delay_ms(&ctx, UART_SETTLE_MS);

	send_line(&ctx, "NUCLEO-F446RE baseline test");

	version = Driver_GetVersion();
	send_text(&ctx, "T1 version: actual=");
	send_hex32(&ctx, version);
	send_text(&ctx, " expected=");
	send_hex32(&ctx, EXPECTED_VERSION);
	record_status(&ctx, 0U, version == EXPECTED_VERSION);

	run_systick_test(&ctx, 1U);
	send_text(&ctx, "T3 clock: init=");
	send_text(&ctx, (ctx.clock_status == (uint32_t)FW_STATUS_OK) ? "ok" : "fail");
	send_text(&ctx, " sysclk=");
	send_u32(&ctx, ctx.sysclk);
	send_text(&ctx, " hclk=");
	send_u32(&ctx, ctx.hclk);
	send_text(&ctx, " pclk1=");
	send_u32(&ctx, ctx.pclk1);
	send_text(&ctx, " pclk2=");
	send_u32(&ctx, ctx.pclk2);
	record_status(&ctx, 2U,
					(ctx.clock_status == (uint32_t)FW_STATUS_OK) &&
					(ctx.sysclk == EXPECTED_SYSCLK_HZ) &&
					(ctx.hclk == EXPECTED_HCLK_HZ) &&
					(ctx.pclk1 == EXPECTED_PCLK1_HZ) &&
					(ctx.pclk2 == EXPECTED_PCLK2_HZ));

	run_gpio_test(&ctx, 3U);
	run_button_test(&ctx, 4U);

	if (ctx.uart_ok)
	{
		send_line(&ctx, "T6 uart: info USART1 115200 8N1 (host log is the check)");
	}

	run_fpu_test(&ctx, 5U);

	send_text(&ctx, "SUMMARY: ");
	send_u32(&ctx, ctx.passed);
	send_char(&ctx, '/');
	send_u32(&ctx, ctx.total);
	send_line(&ctx, " mandatory checks passed");

	send_text(&ctx, "OPTIONAL: T5 button=");
	if (ctx.button_state == 1U)
	{
		send_line(&ctx, "PASS");
	}
	else if (ctx.button_state == 2U)
	{
		send_line(&ctx, "FAIL");
	}
	else
	{
		send_line(&ctx, "SKIP");
	}

	if (ctx.fail_mask == 0U)
	{
		send_line(&ctx, "RESULT: PASS");
		half_ms = LED_PASS_HALF_MS;
	}
	else
	{
		send_text(&ctx, "RESULT: FAIL mask=");
		send_hex32(&ctx, ctx.fail_mask);
		send_line(&ctx, "");
		half_ms = LED_FAIL_HALF_MS;
	}

	while (true)
	{
		blink_led(&ctx, half_ms);
	}
}
