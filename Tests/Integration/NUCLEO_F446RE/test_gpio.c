/**
 * @file    test_gpio.c
 * @brief   NUCLEO-F446RE GPIO HAL and device integration test.
 * @ingroup tests_nucleo_f446re
 *
 * Runs in thread context on the target board. The test initializes the
 * platform clock and SysTick, binds the STM32F4 GPIO HAL backend handles,
 * validates the portable GPIO contract on real hardware, and exercises
 * Dev_LED and Dev_Button through the BSP pin map:
 *   PA5  LD2 green LED, active high, push-pull output
 *   PC13 B1 user button, active low, external pull-up
 *
 * Result indication on LD2:
 *   PASS: 500 ms on / 500 ms off
 *   FAIL: 100 ms on / 100 ms off
 *
 * Button procedure:
 *   After the self-checks, LD2 turns on and waits for a debounced button
 *   press. Press B1 when LD2 turns on. Once the press is accepted LD2 turns
 *   off; release B1 then. The PASS or FAIL pattern follows.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_types.h"

#include "bsp_nucleo_f446re.h"
#include "stm32f4_hal_clock.h"
#include "stm32f4_hal_gpio.h"
#include "stm32f446xx_common_driver.h"

#include "dev/dev_button.h"
#include "dev/dev_led.h"

/*
 * @TEST_GPIO_TIMING
 * Superloop tick and result-indication periods in milliseconds.
 */
#define TEST_GPIO_TICK_MS				10U
#define TEST_GPIO_BUTTON_TIMEOUT_MS		10000U
#define TEST_GPIO_PASS_HALF_MS			500U
#define TEST_GPIO_FAIL_HALF_MS			100U
#define TEST_GPIO_SETTLE_MS				1U

/*
 * @TestGpioContext_t
 * Test-owned backend contexts, handles, devices, and injected timestamp.
 */
typedef struct
{
	STM32F4_GPIO_Context_t	ctx_a;
	STM32F4_GPIO_Context_t	ctx_c;
	HAL_GPIO_Handle_t		handle_a;
	HAL_GPIO_Handle_t		handle_c;
	HAL_GPIO_Pin_t			led_pin;
	HAL_GPIO_Pin_t			button_pin;
	HAL_GPIO_Config_t		led_config;
	HAL_GPIO_Config_t		button_config;
	uint8_t config_padding[2]; /**< Explicit alignment padding. */
	Dev_LED_t		led;
	Dev_Button_t	button;
	uint32_t		time_ms;
} TestGpioContext_t;

/*
 * @test_gpio_bind_hal
 * Build the platform GPIO contexts and handles for LED and button.
 */
static bool test_gpio_bind_hal(TestGpioContext_t *ctx)
{
	STM32F4_GPIO_Context_t bad_ctx;

	if (STM32F4_GPIO_ContextInit(NULL, STM32F4_GPIO_PORT_A) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	if (STM32F4_GPIO_ContextInit(&bad_ctx, (STM32F4_GPIO_PortId_t)8U) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	if (STM32F4_GPIO_ContextInit(&ctx->ctx_a, STM32F4_GPIO_PORT_A) !=
		FW_STATUS_OK)
	{
		return false;
	}
	ctx->handle_a.ops = &STM32F4_GPIO_Ops;
	ctx->handle_a.context = &ctx->ctx_a;

	if (STM32F4_GPIO_ContextInit(&ctx->ctx_c, STM32F4_GPIO_PORT_C) !=
		FW_STATUS_OK)
	{
		return false;
	}
	ctx->handle_c.ops = &STM32F4_GPIO_Ops;
	ctx->handle_c.context = &ctx->ctx_c;

	ctx->led_pin = BSP_NUCLEO_F446RE_LED_LD2_Pin();
	ctx->button_pin = BSP_NUCLEO_F446RE_BUTTON_B1_Pin();

	ctx->led_config.mode = HAL_GPIO_MODE_OUTPUT;
	ctx->led_config.pull = HAL_GPIO_PULL_NONE;
	ctx->led_config.speed = HAL_GPIO_SPEED_LOW;
	ctx->led_config.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL;
	ctx->led_config.alternate_function = 0U;

	ctx->button_config.mode = HAL_GPIO_MODE_INPUT;
	ctx->button_config.pull = HAL_GPIO_PULL_UP;
	ctx->button_config.speed = HAL_GPIO_SPEED_LOW;
	ctx->button_config.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL;
	ctx->button_config.alternate_function = 0U;

	if (HAL_GPIO_Init(&ctx->handle_a) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Init(&ctx->handle_c) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->handle_a, ctx->led_pin, &ctx->led_config) !=
		FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->handle_c, ctx->button_pin,
			&ctx->button_config) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/*
 * @test_gpio_check_hal_contract
 * Verify real-backend validation, port ownership, state mapping, and output
 * readback through the portable HAL.
 */
static bool test_gpio_check_hal_contract(TestGpioContext_t *ctx)
{
	HAL_GPIO_Config_t bad_config;
	HAL_GPIO_Pin_t bad_pin;
	HAL_GPIO_State_t state;
	FW_Status_t st;

	/* Configure rejects invalid portable fields at the backend boundary. */
	bad_config = ctx->led_config;
	bad_config.mode = (HAL_GPIO_Mode_t)0x7FU;
	if (HAL_GPIO_Configure(&ctx->handle_a, ctx->led_pin, &bad_config) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	bad_config = ctx->led_config;
	bad_config.pull = (HAL_GPIO_Pull_t)0x07U;
	if (HAL_GPIO_Configure(&ctx->handle_a, ctx->led_pin, &bad_config) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	bad_config = ctx->led_config;
	bad_config.speed = (HAL_GPIO_Speed_t)0x07U;
	if (HAL_GPIO_Configure(&ctx->handle_a, ctx->led_pin, &bad_config) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	bad_config = ctx->led_config;
	bad_config.output_type = (HAL_GPIO_OutputType_t)0x07U;
	if (HAL_GPIO_Configure(&ctx->handle_a, ctx->led_pin, &bad_config) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	bad_config = ctx->led_config;
	bad_config.alternate_function = 16U;
	if (HAL_GPIO_Configure(&ctx->handle_a, ctx->led_pin, &bad_config) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	/* A pin from another port must be rejected by the bound handle. */
	if (HAL_GPIO_Write(&ctx->handle_a, ctx->button_pin, HAL_GPIO_HIGH) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (HAL_GPIO_Toggle(&ctx->handle_a, ctx->button_pin) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	state = HAL_GPIO_HIGH;
	if (HAL_GPIO_Read(&ctx->handle_a, ctx->button_pin, &state) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (state != HAL_GPIO_HIGH)
	{
		return false;
	}

	bad_pin = ctx->led_pin;
	bad_pin.pin = 16U;
	if (HAL_GPIO_Write(&ctx->handle_a, bad_pin, HAL_GPIO_HIGH) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	if (HAL_GPIO_Write(&ctx->handle_a, ctx->led_pin,
			(HAL_GPIO_State_t)0x05U) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	/* Write/read/toggle output through HAL and verify IDR readback. */
	st = HAL_GPIO_Write(&ctx->handle_a, ctx->led_pin, HAL_GPIO_HIGH);
	if (st != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	st = HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state);
	if ((st != FW_STATUS_OK) || (state != HAL_GPIO_HIGH))
	{
		return false;
	}

	st = HAL_GPIO_Write(&ctx->handle_a, ctx->led_pin, HAL_GPIO_LOW);
	if (st != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	st = HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state);
	if ((st != FW_STATUS_OK) || (state != HAL_GPIO_LOW))
	{
		return false;
	}

	st = HAL_GPIO_Toggle(&ctx->handle_a, ctx->led_pin);
	if (st != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	st = HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state);
	if ((st != FW_STATUS_OK) || (state != HAL_GPIO_HIGH))
	{
		return false;
	}

	st = HAL_GPIO_Toggle(&ctx->handle_a, ctx->led_pin);
	if (st != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	st = HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state);
	if ((st != FW_STATUS_OK) || (state != HAL_GPIO_LOW))
	{
		return false;
	}

	return true;
}

/*
 * @test_gpio_check_led_device
 * Exercise Dev_LED init, on/off/toggle, validation, and status propagation.
 */
static bool test_gpio_check_led_device(TestGpioContext_t *ctx)
{
	HAL_GPIO_State_t state;

	if (Dev_LED_Init(NULL, &ctx->handle_a, ctx->led_pin,
			BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (Dev_LED_Init(&ctx->led, NULL, ctx->led_pin,
			BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (Dev_LED_Init(&ctx->led, &ctx->handle_a, ctx->led_pin,
			(HAL_GPIO_State_t)0x05U) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	if (Dev_LED_Init(&ctx->led, &ctx->handle_a, ctx->led_pin,
			BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_OK)
	{
		return false;
	}

	if (Dev_LED_On(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state != BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	if (Dev_LED_Off(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state == BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	if (Dev_LED_Toggle(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state != BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	if (Dev_LED_Toggle(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state == BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	if (Dev_LED_Init(&ctx->led, &ctx->handle_a, ctx->led_pin,
			BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_GPIO_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->handle_a, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state == BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	return true;
}

/*
 * @test_gpio_wait_button_state
 * Poll Dev_Button at the 10 ms test tick until the requested debounced state
 * is reported or the timeout expires.
 */
static bool test_gpio_wait_button_state(TestGpioContext_t *ctx,
	Dev_ButtonState_t wanted, uint32_t timeout_ms)
{
	uint32_t elapsed_ms = 0U;

	while (elapsed_ms < timeout_ms)
	{
		Dev_ButtonState_t state;

		if (Dev_Button_Process(&ctx->button, ctx->time_ms) != FW_STATUS_OK)
		{
			return false;
		}
		if (Dev_Button_GetState(&ctx->button, &state) != FW_STATUS_OK)
		{
			return false;
		}
		if (state == wanted)
		{
			return true;
		}

		SysTick_DelayMs(TEST_GPIO_TICK_MS);
		ctx->time_ms += TEST_GPIO_TICK_MS;
		elapsed_ms += TEST_GPIO_TICK_MS;
	}

	return false;
}

/*
 * @test_gpio_check_button_device
 * Exercise Dev_Button init, real debounce timing, press/release detection,
 * and LED prompt on the board.
 */
static bool test_gpio_check_button_device(TestGpioContext_t *ctx)
{
	if (Dev_Button_Init(NULL, &ctx->handle_c, ctx->button_pin,
			BSP_NUCLEO_F446RE_BUTTON_B1_ActiveState(),
			BSP_NUCLEO_F446RE_BUTTON_DEBOUNCE_MS) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (Dev_Button_Init(&ctx->button, NULL, ctx->button_pin,
			BSP_NUCLEO_F446RE_BUTTON_B1_ActiveState(),
			BSP_NUCLEO_F446RE_BUTTON_DEBOUNCE_MS) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (Dev_Button_Init(&ctx->button, &ctx->handle_c, ctx->button_pin,
			BSP_NUCLEO_F446RE_BUTTON_B1_ActiveState(), 0U) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (Dev_Button_Init(&ctx->button, &ctx->handle_c, ctx->button_pin,
			(HAL_GPIO_State_t)0x05U,
			BSP_NUCLEO_F446RE_BUTTON_DEBOUNCE_MS) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	if (Dev_Button_Init(&ctx->button, &ctx->handle_c, ctx->button_pin,
			BSP_NUCLEO_F446RE_BUTTON_B1_ActiveState(),
			BSP_NUCLEO_F446RE_BUTTON_DEBOUNCE_MS) != FW_STATUS_OK)
	{
		return false;
	}

	if (!test_gpio_wait_button_state(ctx, Dev_ButtonState_RELEASED,
			TEST_GPIO_BUTTON_TIMEOUT_MS))
	{
		return false;
	}

	/* Prompt: LED on while waiting for a debounced press. */
	if (Dev_LED_On(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	if (!test_gpio_wait_button_state(ctx, Dev_ButtonState_PRESSED,
			TEST_GPIO_BUTTON_TIMEOUT_MS))
	{
		return false;
	}

	/* Prompt: LED off while waiting for a debounced release. */
	if (Dev_LED_Off(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	if (!test_gpio_wait_button_state(ctx, Dev_ButtonState_RELEASED,
			TEST_GPIO_BUTTON_TIMEOUT_MS))
	{
		return false;
	}

	if (Dev_LED_Off(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/*
 * @test_gpio_blink_once
 * Drive one LD2 on/off indication cycle.
 */
static void test_gpio_blink_once(Dev_LED_t *led, uint32_t half_period_ms)
{
	/* Best-effort indication: a failure here leaves the LED unchanged. */
	(void)Dev_LED_On(led);
	SysTick_DelayMs(half_period_ms);
	(void)Dev_LED_Off(led);
	SysTick_DelayMs(half_period_ms);
}

int main(void)
{
	TestGpioContext_t ctx = { 0 };
	bool passed = true;
	uint32_t half_period_ms = TEST_GPIO_PASS_HALF_MS;

	if (STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig()) != FW_STATUS_OK)
	{
		passed = false;
	}

	if (SysTick_Init((BSP_NUCLEO_F446RE_HCLK_HZ / 1000U) - 1U) != STATUS_OK)
	{
		passed = false;
	}

	if (passed && !test_gpio_bind_hal(&ctx))
	{
		passed = false;
	}

	if (passed && !test_gpio_check_hal_contract(&ctx))
	{
		passed = false;
	}

	if (passed && !test_gpio_check_led_device(&ctx))
	{
		passed = false;
	}

	if (passed && !test_gpio_check_button_device(&ctx))
	{
		passed = false;
	}

	if (!passed)
	{
		/* The LED may not be initialized; bind the pin directly for FAIL. */
		if (ctx.led.initialized == false)
		{
			(void)Dev_LED_Init(&ctx.led, &ctx.handle_a, ctx.led_pin,
				BSP_NUCLEO_F446RE_LED_LD2_ACTIVE);
		}
		half_period_ms = TEST_GPIO_FAIL_HALF_MS;
	}

	while (true)
	{
		test_gpio_blink_once(&ctx.led, half_period_ms);
	}
}
