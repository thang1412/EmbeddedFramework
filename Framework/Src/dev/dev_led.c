/**
 * @file    dev_led.c
 * @brief   Portable LED device implementation over the GPIO HAL contract.
 * @ingroup dev_led
 */

#include "dev/dev_led.h"

#include <stddef.h>

/*
 * Dev_LED_Init
 */
FW_Status_t Dev_LED_Init(Dev_LED_t *led,
							HAL_GPIO_Handle_t *gpio,
							HAL_GPIO_Pin_t pin,
							HAL_GPIO_State_t active_state)
{
	if ((led == NULL) || (gpio == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if ((active_state != HAL_GPIO_LOW) && (active_state != HAL_GPIO_HIGH))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	led->gpio = gpio;
	led->pin = pin;
	led->active_state = active_state;
	led->initialized = true;

	return FW_STATUS_OK;
}

/*
 * Dev_LED_On
 */
FW_Status_t Dev_LED_On(Dev_LED_t *led)
{
	if ((led == NULL) || (!led->initialized))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	return HAL_GPIO_Write(led->gpio, led->pin, led->active_state);
}

/*
 * Dev_LED_Off
 */
FW_Status_t Dev_LED_Off(Dev_LED_t *led)
{
	HAL_GPIO_State_t inactive;

	if ((led == NULL) || (!led->initialized))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	inactive = (led->active_state == HAL_GPIO_HIGH) ? HAL_GPIO_LOW : HAL_GPIO_HIGH;

	return HAL_GPIO_Write(led->gpio, led->pin, inactive);
}

/*
 * Dev_LED_Toggle
 */
FW_Status_t Dev_LED_Toggle(Dev_LED_t *led)
{
	if ((led == NULL) || (!led->initialized))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	return HAL_GPIO_Toggle(led->gpio, led->pin);
}
