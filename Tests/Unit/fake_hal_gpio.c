/**
 * @file    fake_hal_gpio.c
 * @brief   Fake GPIO ops table implementation for host unit tests.
 * @ingroup tests_unit
 */

#include "fake_hal_gpio.h"

#include <stddef.h>
#include <string.h>

/*
 * @fake_gpio_dispatch_init
 */
static FW_Status_t fake_gpio_dispatch_init(HAL_GPIO_Handle_t *handle)
{
	fake_gpio_t *fake = (fake_gpio_t *)handle->context;
	fake_gpio_call_t *call;

	if ((fake == NULL) || (fake->call_count >= FAKE_GPIO_MAX_CALLS))
	{
		return FW_STATUS_ERROR;
	}

	call = &fake->calls[fake->call_count++];
	call->op = 0U;
	call->pin = (HAL_GPIO_Pin_t){ 0U, 0U };
	call->config_valid = false;

	return fake->init_status;
}

/*
 * @fake_gpio_dispatch_configure
 */
static FW_Status_t fake_gpio_dispatch_configure(HAL_GPIO_Handle_t *handle,
												HAL_GPIO_Pin_t pin,
												const HAL_GPIO_Config_t *config)
{
	fake_gpio_t *fake = (fake_gpio_t *)handle->context;
	fake_gpio_call_t *call;

	if ((fake == NULL) || (fake->call_count >= FAKE_GPIO_MAX_CALLS))
	{
		return FW_STATUS_ERROR;
	}

	call = &fake->calls[fake->call_count++];
	call->op = 1U;
	call->pin = pin;
	if (config != NULL)
	{
		call->config = *config;
		call->config_valid = true;
	}
	else
	{
		call->config_valid = false;
	}

	return fake->configure_status;
}

/*
 * @fake_gpio_dispatch_write
 */
static FW_Status_t fake_gpio_dispatch_write(HAL_GPIO_Handle_t *handle,
											HAL_GPIO_Pin_t pin,
											HAL_GPIO_State_t state)
{
	fake_gpio_t *fake = (fake_gpio_t *)handle->context;
	fake_gpio_call_t *call;

	if ((fake == NULL) || (fake->call_count >= FAKE_GPIO_MAX_CALLS))
	{
		return FW_STATUS_ERROR;
	}

	call = &fake->calls[fake->call_count++];
	call->op = 2U;
	call->pin = pin;
	call->config_valid = false;

	/* Track the last written state for toggle verification. */
	fake->last_write_state = state;

	return fake->write_status;
}

/*
 * @fake_gpio_dispatch_read
 */
static FW_Status_t fake_gpio_dispatch_read(HAL_GPIO_Handle_t *handle,
											HAL_GPIO_Pin_t pin,
											HAL_GPIO_State_t *state)
{
	fake_gpio_t *fake = (fake_gpio_t *)handle->context;
	fake_gpio_call_t *call;

	if ((fake == NULL) || (state == NULL) ||
		(fake->call_count >= FAKE_GPIO_MAX_CALLS))
	{
		return FW_STATUS_ERROR;
	}

	call = &fake->calls[fake->call_count++];
	call->op = 3U;
	call->pin = pin;
	call->config_valid = false;

	/* Output-only-on-success: only write the state when the op will return OK. */
	if (fake->read_status == FW_STATUS_OK)
	{
	*state = fake->last_read_state;
	}
	return fake->read_status;
}

/*
 * @fake_gpio_dispatch_toggle
 */
static FW_Status_t fake_gpio_dispatch_toggle(HAL_GPIO_Handle_t *handle,
												HAL_GPIO_Pin_t pin)
{
	fake_gpio_t *fake = (fake_gpio_t *)handle->context;
	fake_gpio_call_t *call;

	if ((fake == NULL) || (fake->call_count >= FAKE_GPIO_MAX_CALLS))
	{
		return FW_STATUS_ERROR;
	}

	call = &fake->calls[fake->call_count++];
	call->op = 4U;
	call->pin = pin;
	call->config_valid = false;

	return fake->toggle_status;
}

/*
 * fake_gpio_init
 */
FW_Status_t fake_gpio_init(fake_gpio_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	memset(fake, 0, sizeof(*fake));

	fake->handle.ops = &fake->ops;
	fake->handle.context = fake;

	fake->ops.init = fake_gpio_dispatch_init;
	fake->ops.configure = fake_gpio_dispatch_configure;
	fake->ops.write = fake_gpio_dispatch_write;
	fake->ops.read = fake_gpio_dispatch_read;
	fake->ops.toggle = fake_gpio_dispatch_toggle;

	fake->init_status = FW_STATUS_OK;
	fake->configure_status = FW_STATUS_OK;
	fake->write_status = FW_STATUS_OK;
	fake->read_status = FW_STATUS_OK;
	fake->toggle_status = FW_STATUS_OK;
	fake->last_read_state = HAL_GPIO_LOW;
	fake->last_write_state = HAL_GPIO_LOW;

	return FW_STATUS_OK;
}

/*
 * fake_gpio_reset
 */
FW_Status_t fake_gpio_reset(fake_gpio_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake->call_count = 0U;
	fake->init_status = FW_STATUS_OK;
	fake->configure_status = FW_STATUS_OK;
	fake->write_status = FW_STATUS_OK;
	fake->read_status = FW_STATUS_OK;
	fake->toggle_status = FW_STATUS_OK;
	fake->last_read_state = HAL_GPIO_LOW;
	fake->last_write_state = HAL_GPIO_LOW;
	fake->ops.init = fake_gpio_dispatch_init;
	fake->ops.configure = fake_gpio_dispatch_configure;
	fake->ops.write = fake_gpio_dispatch_write;
	fake->ops.read = fake_gpio_dispatch_read;
	fake->ops.toggle = fake_gpio_dispatch_toggle;

	return FW_STATUS_OK;
}

/*
 * fake_gpio_set_status
 */
FW_Status_t fake_gpio_set_status(fake_gpio_t *fake, uint8_t op,
									FW_Status_t status)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (op > 4U)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	switch (op)
	{
		case 0U: fake->init_status = status; break;
		case 1U: fake->configure_status = status; break;
		case 2U: fake->write_status = status; break;
		case 3U: fake->read_status = status; break;
		case 4U: fake->toggle_status = status; break;
		default: break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_gpio_set_null_op
 */
FW_Status_t fake_gpio_set_null_op(fake_gpio_t *fake, uint8_t op)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (op > 4U)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	switch (op)
	{
		case 0U: fake->ops.init = NULL; break;
		case 1U: fake->ops.configure = NULL; break;
		case 2U: fake->ops.write = NULL; break;
		case 3U: fake->ops.read = NULL; break;
		case 4U: fake->ops.toggle = NULL; break;
		default: break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_gpio_get_handle
 */
FW_Status_t fake_gpio_get_handle(const fake_gpio_t *fake,
									HAL_GPIO_Handle_t *handle)
{
	if ((fake == NULL) || (handle == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*handle = fake->handle;
	return FW_STATUS_OK;
}

/*
 * fake_gpio_get_call_count
 */
FW_Status_t fake_gpio_get_call_count(const fake_gpio_t *fake, uint32_t *count)
{
	if ((fake == NULL) || (count == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*count = fake->call_count;
	return FW_STATUS_OK;
}

/*
 * fake_gpio_get_call
 */
FW_Status_t fake_gpio_get_call(const fake_gpio_t *fake, uint32_t index,
								fake_gpio_call_t *call)
{
	if ((fake == NULL) || (call == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (index >= fake->call_count)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*call = fake->calls[index];
	return FW_STATUS_OK;
}

/*
 * fake_gpio_get_last_write_state
 */
FW_Status_t fake_gpio_get_last_write_state(const fake_gpio_t *fake,
											HAL_GPIO_State_t *state)
{
	if ((fake == NULL) || (state == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*state = fake->last_write_state;
	return FW_STATUS_OK;
}
