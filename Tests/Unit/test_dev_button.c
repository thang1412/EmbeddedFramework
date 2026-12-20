/**
 * @file    test_dev_button.c
 * @brief   Host unit tests for Dev_Button device using fake GPIO ops.
 * @ingroup tests_unit
 *
 * Tests deterministic debounce with injected timestamps: bounce, press,
 * hold, release, invalid params, and long time gaps / time wrap.
 */

#include "common/common_status.h"
#include "dev/dev_button.h"
#include "hal/hal_gpio.h"

#include "fake_hal_gpio.h"

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

/*
 * Helper: simulate a pin level change at a given timestamp, then process.
 * The fake GPIO's last_read_state controls what HAL_GPIO_Read returns.
 */
static int set_level_and_process(fake_gpio_t *fake, Dev_Button_t *button,
									HAL_GPIO_State_t level, uint32_t time_ms)
{
	FW_Status_t st;

	fake->last_read_state = level;
	st = Dev_Button_Process(button, time_ms);
	if (st != FW_STATUS_OK)
	{
		return report_fail("process");
	}

	return 0;
}

int main(void)
{
	fake_gpio_t fake;
	HAL_GPIO_Handle_t handle;
	HAL_GPIO_Pin_t pin = { 0U, 13U };
	Dev_Button_t button;
	Dev_ButtonState_t state;
	FW_Status_t st;

	/* Invalid params. */
	if (Dev_Button_Init(NULL, &handle, pin, HAL_GPIO_LOW, 50U)
		!= FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null button");
	}
	if (Dev_Button_Init(&button, NULL, pin, HAL_GPIO_LOW, 50U)
		!= FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null gpio");
	}
	if (Dev_Button_Init(&button, &handle, pin, HAL_GPIO_LOW, 0U)
		!= FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init zero debounce");
	}
	if (Dev_Button_Init(&button, &handle, pin, (HAL_GPIO_State_t)0x05U, 50U)
		!= FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init invalid active state");
	}

	/* Set up fake GPIO: B1 active low, so pressed = LOW. */
	if (fake_gpio_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_init");
	}
	if (fake_gpio_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_handle");
	}

	/* Init button: starts released (pin reads HIGH = inactive). */
	fake.last_read_state = HAL_GPIO_HIGH;
	st = Dev_Button_Init(&button, &handle, pin, HAL_GPIO_LOW, 50U);
	if (st != FW_STATUS_OK)
	{
		return report_fail("init");
	}

	/* Should report released initially. */
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_RELEASED)
	{
		return report_fail("initial state released");
	}

	/* --- Press: pin goes LOW (active), debounce 50 ms. --- */
	/* Time 0: level changes to pressed, but debounce not elapsed yet. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 0U) != 0)
	{
		return report_fail("press t0");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_RELEASED)
	{
		return report_fail("still released t0");
	}

	/* Time 30: still within debounce window. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 30U) != 0)
	{
		return report_fail("press t30");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_RELEASED)
	{
		return report_fail("still released t30");
	}

	/* Time 50: debounce elapsed -> now pressed. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 50U) != 0)
	{
		return report_fail("press t50");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_PRESSED)
	{
		return report_fail("pressed t50");
	}

	/* --- Hold: stays pressed. --- */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 100U) != 0)
	{
		return report_fail("hold t100");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_PRESSED)
	{
		return report_fail("still pressed t100");
	}

	/* --- Release: pin goes HIGH (inactive). --- */
	/* Time 150: level changes to released. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_HIGH, 150U) != 0)
	{
		return report_fail("release t150");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_PRESSED)
	{
		return report_fail("still pressed t150");
	}

	/* Time 200: debounce elapsed -> released. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_HIGH, 200U) != 0)
	{
		return report_fail("release t200");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_RELEASED)
	{
		return report_fail("released t200");
	}

	/* --- Bounce rejected: rapid changes within debounce window. --- */
	/* Time 250: pressed. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 250U) != 0)
	{
		return report_fail("bounce press t250");
	}
	/* Time 260: released (bounce) - resets debounce window. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_HIGH, 260U) != 0)
	{
		return report_fail("bounce release t260");
	}
	/* Time 270: pressed again - resets debounce window again. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 270U) != 0)
	{
		return report_fail("bounce press t270");
	}
	/* Time 290: still within 50ms of last change (t270). */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 290U) != 0)
	{
		return report_fail("bounce t290");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_RELEASED)
	{
		return report_fail("bounce rejected");
	}

	/* Time 320: 50ms after last change -> pressed. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_LOW, 320U) != 0)
	{
		return report_fail("bounce settle t320");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_PRESSED)
	{
		return report_fail("pressed after bounce");
	}

	/* --- Time wrap: near uint32_t max. --- */
	/* Release at near-max time. */
	fake.last_read_state = HAL_GPIO_HIGH;
	if (set_level_and_process(&fake, &button, HAL_GPIO_HIGH, 0xFFFFFFF0U) != 0)
	{
		return report_fail("wrap release");
	}
	/* 60ms later, wrapped around. */
	if (set_level_and_process(&fake, &button, HAL_GPIO_HIGH, 0x00000030U) != 0)
	{
		return report_fail("wrap after");
	}
	st = Dev_Button_GetState(&button, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get state");
	}
	if (state != Dev_ButtonState_RELEASED)
	{
		return report_fail("released after wrap");
	}

	/* --- Process propagates the HAL read status. --- */
	if (fake_gpio_set_status(&fake, 3U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("fake set read status");
	}
	st = Dev_Button_Process(&button, 400U);
	if (st != FW_STATUS_TIMEOUT)
	{
		return report_fail("process propagates timeout");
	}
	if (fake_gpio_set_status(&fake, 3U, FW_STATUS_OK) != FW_STATUS_OK)
	{
		return report_fail("fake restore read status");
	}

	/* --- NULL ops table -> init fails because HAL_GPIO_Read returns INVALID_PARAM. --- */
	{
		HAL_GPIO_Handle_t null_handle = { NULL, NULL };
		Dev_Button_t button2 = { 0 };
		FW_Status_t st = Dev_Button_Init(&button2, &null_handle, pin, HAL_GPIO_LOW, 50U);
		if (st != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("init button2 null ops");
		}

		/* Failed init must leave device uninitialized: Process returns INVALID_PARAM. */
		st = Dev_Button_Process(&button2, 100U);
		if (st != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("process after failed init");
		}

		st = Dev_Button_GetState(&button2, &state);
		if (st != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("get state after failed init");
		}
	}

	/* --- Failed re-init must disable an already-initialized device. --- */
	{
		HAL_GPIO_Handle_t null_handle = { NULL, NULL };
		st = Dev_Button_Init(&button, &null_handle, pin, HAL_GPIO_LOW, 50U);
		if (st != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("re-init null ops");
		}
		st = Dev_Button_Process(&button, 500U);
		if (st != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("process after failed re-init");
		}
		st = Dev_Button_GetState(&button, &state);
		if (st != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("get state after failed re-init");
		}
	}

	return 0;
}
