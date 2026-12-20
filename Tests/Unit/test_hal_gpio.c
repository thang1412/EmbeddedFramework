/**
 * @file    test_hal_gpio.c
 * @brief   Host unit tests for the portable GPIO HAL contract.
 * @ingroup tests_unit
 *
 * Exercises the inline dispatch helpers in hal_gpio.h against a fake GPIO
 * ops table: validation, NOT_SUPPORTED for missing ops, configure/write/read/
 * toggle forwarding, and status propagation.
 */

#include "common/common_status.h"
#include "hal/hal_gpio.h"

#include "fake_hal_gpio.h"

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

static int test_dispatch_validation(void)
{
	fake_gpio_t fake;
	HAL_GPIO_Handle_t handle;
	HAL_GPIO_Pin_t pin = { 0U, 5U };
	HAL_GPIO_Config_t config = { 0 };
	HAL_GPIO_State_t state = HAL_GPIO_LOW;
	FW_Status_t st;

	if (fake_gpio_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_init");
	}
	if (fake_gpio_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_handle");
	}

	/* NULL handle -> INVALID_PARAM for every dispatcher. */
	st = HAL_GPIO_Init(NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null handle");
	}

	st = HAL_GPIO_Configure(NULL, pin, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null handle");
	}

	st = HAL_GPIO_Configure(&handle, pin, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null config");
	}

	st = HAL_GPIO_Write(NULL, pin, HAL_GPIO_HIGH);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null handle");
	}

	st = HAL_GPIO_Read(NULL, pin, &state);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null handle");
	}

	st = HAL_GPIO_Read(&handle, pin, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null state");
	}

	st = HAL_GPIO_Toggle(NULL, pin);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("toggle null handle");
	}

	return 0;
}

static int test_invalid_handle_missing_ops(void)
{
	HAL_GPIO_Handle_t handle = { NULL, NULL };
	HAL_GPIO_Pin_t pin = { 0U, 5U };
	HAL_GPIO_Config_t config = { 0 };
	HAL_GPIO_State_t state = HAL_GPIO_LOW;
	FW_Status_t st;

	/* ops NULL -> INVALID_PARAM for all dispatchers. */
	st = HAL_GPIO_Init(&handle);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null ops");
	}

	st = HAL_GPIO_Configure(&handle, pin, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null ops");
	}

	st = HAL_GPIO_Write(&handle, pin, HAL_GPIO_HIGH);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null ops");
	}

	st = HAL_GPIO_Read(&handle, pin, &state);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null ops");
	}

	st = HAL_GPIO_Toggle(&handle, pin);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("toggle null ops");
	}

	return 0;
}

static int test_not_supported_null_op_fn(void)
{
	fake_gpio_t fake;
	HAL_GPIO_Handle_t handle;
	HAL_GPIO_Pin_t pin = { 0U, 5U };
	HAL_GPIO_Config_t config = { 0 };
	HAL_GPIO_State_t state = HAL_GPIO_LOW;
	FW_Status_t st;

	if (fake_gpio_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_init");
	}
	if (fake_gpio_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_handle");
	}

	/* Make each op NULL in turn; dispatch must return NOT_SUPPORTED. */
	if (fake_gpio_set_null_op(&fake, 0U) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_null_op init");
	}
	st = HAL_GPIO_Init(&handle);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("init null op fn");
	}
	if (fake_gpio_reset(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_reset");
	}

	if (fake_gpio_set_null_op(&fake, 1U) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_null_op configure");
	}
	st = HAL_GPIO_Configure(&handle, pin, &config);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("configure null op fn");
	}
	if (fake_gpio_reset(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_reset");
	}

	if (fake_gpio_set_null_op(&fake, 2U) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_null_op write");
	}
	st = HAL_GPIO_Write(&handle, pin, HAL_GPIO_HIGH);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("write null op fn");
	}
	if (fake_gpio_reset(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_reset");
	}

	if (fake_gpio_set_null_op(&fake, 3U) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_null_op read");
	}
	st = HAL_GPIO_Read(&handle, pin, &state);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("read null op fn");
	}
	if (fake_gpio_reset(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_reset");
	}

	if (fake_gpio_set_null_op(&fake, 4U) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_null_op toggle");
	}
	st = HAL_GPIO_Toggle(&handle, pin);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("toggle null op fn");
	}

	return 0;
}

static int test_configure_write_read_toggle(void)
{
	fake_gpio_t fake;
	HAL_GPIO_Handle_t handle;
	HAL_GPIO_Pin_t pin = { 0U, 5U };
	HAL_GPIO_Config_t config =
	{
		.mode = HAL_GPIO_MODE_OUTPUT,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_MEDIUM,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = 0U,
	};
	HAL_GPIO_State_t state = HAL_GPIO_LOW;
	FW_Status_t st;
	uint32_t count = 0U;

	if (fake_gpio_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_init");
	}
	if (fake_gpio_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_handle");
	}

	/* configure */
	st = HAL_GPIO_Configure(&handle, pin, &config);
	if (st != FW_STATUS_OK)
	{
		return report_fail("configure ok");
	}

	/* write */
	st = HAL_GPIO_Write(&handle, pin, HAL_GPIO_HIGH);
	if (st != FW_STATUS_OK)
	{
		return report_fail("write high");
	}

	st = HAL_GPIO_Write(&handle, pin, HAL_GPIO_LOW);
	if (st != FW_STATUS_OK)
	{
		return report_fail("write low");
	}

	/* read */
	if (fake_gpio_set_status(&fake, 3U, FW_STATUS_OK) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_status read");
	}
	fake.last_read_state = HAL_GPIO_HIGH;
	st = HAL_GPIO_Read(&handle, pin, &state);
	if (st != FW_STATUS_OK)
	{
		return report_fail("read ok");
	}
	if (state != HAL_GPIO_HIGH)
	{
		return report_fail("read state high");
	}

	/* toggle */
	st = HAL_GPIO_Toggle(&handle, pin);
	if (st != FW_STATUS_OK)
	{
		return report_fail("toggle ok");
	}

	if (fake_gpio_get_call_count(&fake, &count) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_call_count");
	}
	if (count != 5U)
	{
		return report_fail("call count");
	}

	return 0;
}

static int test_status_propagation(void)
{
	fake_gpio_t fake;
	HAL_GPIO_Handle_t handle;
	HAL_GPIO_Pin_t pin = { 0U, 5U };
	HAL_GPIO_Config_t config = { 0 };
	HAL_GPIO_State_t state = HAL_GPIO_LOW;
	FW_Status_t st;

	if (fake_gpio_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_init");
	}
	if (fake_gpio_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_handle");
	}

	/* configure returns ERROR -> dispatcher propagates ERROR. */
	if (fake_gpio_set_status(&fake, 1U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_status configure");
	}
	st = HAL_GPIO_Configure(&handle, pin, &config);
	if (st != FW_STATUS_ERROR)
	{
		return report_fail("configure propagate error");
	}

	/* write returns BUSY -> dispatcher propagates BUSY. */
	if (fake_gpio_set_status(&fake, 2U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_status write");
	}
	st = HAL_GPIO_Write(&handle, pin, HAL_GPIO_HIGH);
	if (st != FW_STATUS_BUSY)
	{
		return report_fail("write propagate busy");
	}

	/* read returns TIMEOUT -> dispatcher propagates TIMEOUT. */
	if (fake_gpio_set_status(&fake, 3U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_status read");
	}
	st = HAL_GPIO_Read(&handle, pin, &state);
	if (st != FW_STATUS_TIMEOUT)
	{
		return report_fail("read propagate timeout");
	}

	/* toggle returns OK. */
	if (fake_gpio_set_status(&fake, 4U, FW_STATUS_OK) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_status toggle");
	}
	st = HAL_GPIO_Toggle(&handle, pin);
	if (st != FW_STATUS_OK)
	{
		return report_fail("toggle ok after reset");
	}

	return 0;
}

static int test_read_output_only_on_success(void)
{
	fake_gpio_t fake;
	HAL_GPIO_Handle_t handle;
	HAL_GPIO_Pin_t pin = { 0U, 5U };
	HAL_GPIO_State_t state = HAL_GPIO_LOW;
	FW_Status_t st;

	if (fake_gpio_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_init");
	}
	if (fake_gpio_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_get_handle");
	}

	/* read returns ERROR -> state must not be written. */
	state = HAL_GPIO_HIGH;
	if (fake_gpio_set_status(&fake, 3U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("fake_gpio_set_status read");
	}
	st = HAL_GPIO_Read(&handle, pin, &state);
	if (st != FW_STATUS_ERROR)
	{
		return report_fail("read error");
	}
	if (state != HAL_GPIO_HIGH)
	{
		return report_fail("read state unchanged on error");
	}

	return 0;
}

int main(void)
{
	if (test_dispatch_validation() != 0)
	{
		return 1;
	}
	if (test_invalid_handle_missing_ops() != 0)
	{
		return 2;
	}
	if (test_not_supported_null_op_fn() != 0)
	{
		return 3;
	}
	if (test_configure_write_read_toggle() != 0)
	{
		return 4;
	}
	if (test_status_propagation() != 0)
	{
		return 5;
	}
	if (test_read_output_only_on_success() != 0)
	{
		return 6;
	}

	return 0;
}
