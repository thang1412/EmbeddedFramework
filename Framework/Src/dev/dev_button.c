/**
 * @file    dev_button.c
 * @brief   Portable push-button device with deterministic debounce over GPIO.
 * @ingroup dev_button
 */

#include "dev/dev_button.h"

#include <stddef.h>

/*
 * Elapsed milliseconds between two timestamps, handling uint32_t wrap.
 */
static uint32_t elapsed_ms(uint32_t earlier, uint32_t now)
{
	return (now >= earlier) ? (now - earlier) : (0xFFFFFFFFU - earlier + 1U + now);
}

/*
 * Dev_Button_Init
 */
FW_Status_t Dev_Button_Init(Dev_Button_t *button,
							HAL_GPIO_Handle_t *gpio,
							HAL_GPIO_Pin_t pin,
							HAL_GPIO_State_t active_state,
							uint32_t debounce_ms)
{
	HAL_GPIO_State_t level;
	FW_Status_t st;

	if ((button == NULL) || (gpio == NULL) || (debounce_ms == 0U))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if ((active_state != HAL_GPIO_LOW) && (active_state != HAL_GPIO_HIGH))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	/* Mark invalid until initialization fully succeeds, so a failed init on a
	 * previously initialized object disables it instead of leaving stale state. */
	button->initialized = false;

	/* Sample the initial pin level before committing the configuration. */
	st = HAL_GPIO_Read(gpio, pin, &level);
	if (st != FW_STATUS_OK)
	{
		return st;
	}

	button->gpio = gpio;
	button->pin = pin;
	button->active_state = active_state;
	button->debounce_ms = debounce_ms;
	button->stable_state = (level == active_state) ?
		Dev_ButtonState_PRESSED : Dev_ButtonState_RELEASED;
	button->current_state = button->stable_state;
	button->last_change_time_ms = 0U;
	button->change_pending = false;
	button->initialized = true;

	return FW_STATUS_OK;
}

/*
 * Dev_Button_Process
 */
FW_Status_t Dev_Button_Process(Dev_Button_t *button, uint32_t current_time_ms)
{
	HAL_GPIO_State_t level;
	Dev_ButtonState_t raw_state;
	FW_Status_t st;

	if ((button == NULL) || (!button->initialized))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	/* Sample the physical pin level. */
	st = HAL_GPIO_Read(button->gpio, button->pin, &level);
	if (st != FW_STATUS_OK)
	{
		return st;
	}

	raw_state = (level == button->active_state) ?
		Dev_ButtonState_PRESSED : Dev_ButtonState_RELEASED;

	/* If the raw level changed, start/restart the debounce window. */
	if (raw_state != button->current_state)
	{
		button->current_state = raw_state;
		button->last_change_time_ms = current_time_ms;
		button->change_pending = true;
	}

	/* If a change is pending and the debounce window has elapsed, commit it. */
	if (button->change_pending &&
		elapsed_ms(button->last_change_time_ms, current_time_ms) >=
			button->debounce_ms)
	{
		button->stable_state = button->current_state;
		button->change_pending = false;
	}

	return FW_STATUS_OK;
}

/*
 * Dev_Button_GetState
 */
FW_Status_t Dev_Button_GetState(const Dev_Button_t *button,
								Dev_ButtonState_t *state)
{
	if ((button == NULL) || (state == NULL) || (!button->initialized))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*state = button->stable_state;
	return FW_STATUS_OK;
}
