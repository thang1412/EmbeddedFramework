/**
 * @file    test_dev_led.c
 * @brief   Host unit tests for Dev_LED device using fake GPIO ops.
 * @ingroup tests_unit
 */

#include "common/common_status.h"
#include "dev/dev_led.h"
#include "hal/hal_gpio.h"

#include "fake_hal_gpio.h"

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

int main(void)
{
	fake_gpio_t fake;
	HAL_GPIO_Handle_t handle;
	HAL_GPIO_Pin_t pin = { 0U, 5U };
	Dev_LED_t led;
	HAL_GPIO_Config_t config = { 0 };
	FW_Status_t st;
	uint32_t count = 0U;
	HAL_GPIO_State_t last_write = HAL_GPIO_LOW;
	fake_gpio_call_t call;

	/* Set up fake GPIO with the LED pin configured as output. */
	if (fake_gpio_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_init");
	}
	if (fake_gpio_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_handle");
	}

	config.mode = HAL_GPIO_MODE_OUTPUT;
	config.pull = HAL_GPIO_PULL_NONE;
	config.speed = HAL_GPIO_SPEED_LOW;
	config.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL;
	config.alternate_function = 0U;

	st = HAL_GPIO_Configure(&handle, pin, &config);
	if (st != FW_STATUS_OK)
	{
		return report_fail("configure");
	}

	/* Invalid params. */
	if (Dev_LED_Init(NULL, &handle, pin, HAL_GPIO_HIGH) != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null led");
	}
	if (Dev_LED_Init(&led, NULL, pin, HAL_GPIO_HIGH) != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null gpio");
	}
	if (Dev_LED_Init(&led, &handle, pin, (HAL_GPIO_State_t)0x05U)
		!= FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init invalid active state");
	}

	/* Init LED active high. */
	if (Dev_LED_Init(&led, &handle, pin, HAL_GPIO_HIGH) != FW_STATUS_OK)
	{
		return report_fail("init");
	}

	/* Turn on -> write HIGH. */
	if (Dev_LED_On(&led) != FW_STATUS_OK)
	{
		return report_fail("on");
	}
	if (fake_gpio_get_last_write_state(&fake, &last_write) != FW_STATUS_OK)
	{
		return report_fail("get last write");
	}
	if (last_write != HAL_GPIO_HIGH)
	{
		return report_fail("on writes HIGH");
	}
	if (fake_gpio_get_call_count(&fake, &count) != FW_STATUS_OK)
	{
		return report_fail("get call count");
	}
	/* configure + on = 2 calls. */
	if (count != 2U)
	{
		return report_fail("call count after on");
	}

	/* Turn off -> write LOW (inactive = !active). */
	if (Dev_LED_Off(&led) != FW_STATUS_OK)
	{
		return report_fail("off");
	}
	if (fake_gpio_get_last_write_state(&fake, &last_write) != FW_STATUS_OK)
	{
		return report_fail("get last write off");
	}
	if (last_write != HAL_GPIO_LOW)
	{
		return report_fail("off writes LOW");
	}

	/* Toggle -> HAL toggle called once; call count increases by 1. */
	if (fake_gpio_get_call_count(&fake, &count) != FW_STATUS_OK)
	{
		return report_fail("get call count before toggle");
	}
	if (Dev_LED_Toggle(&led) != FW_STATUS_OK)
	{
		return report_fail("toggle");
	}
	if (fake_gpio_get_call_count(&fake, &count) != FW_STATUS_OK)
	{
		return report_fail("get call count after toggle");
	}
	/* configure + on + off + toggle = 4 calls. */
	if (count != 4U)
	{
		return report_fail("call count after toggle");
	}
	if (fake_gpio_get_call(&fake, 3U, &call) != FW_STATUS_OK)
	{
		return report_fail("get toggle call");
	}
	if (call.op != 4U)
	{
		return report_fail("toggle op recorded");
	}
	if (call.pin.pin != pin.pin)
	{
		return report_fail("toggle pin recorded");
	}

	/* Not initialized -> invalid param. */
	{
		Dev_LED_t fresh = { 0 };
		if (Dev_LED_On(&fresh) != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("on uninit");
		}
		if (Dev_LED_Off(&fresh) != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("off uninit");
		}
		if (Dev_LED_Toggle(&fresh) != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("toggle uninit");
		}
	}

	/* NULL ops table -> INVALID_PARAM propagates. */
	{
		HAL_GPIO_Handle_t null_handle = { NULL, NULL };
		Dev_LED_t led2;
		if (Dev_LED_Init(&led2, &null_handle, pin, HAL_GPIO_HIGH) != FW_STATUS_OK)
		{
			return report_fail("init led2");
		}
		if (Dev_LED_On(&led2) != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("on not supported");
		}
		if (Dev_LED_Toggle(&led2) != FW_STATUS_INVALID_PARAM)
		{
			return report_fail("toggle not supported");
		}
	}

	return 0;
}
