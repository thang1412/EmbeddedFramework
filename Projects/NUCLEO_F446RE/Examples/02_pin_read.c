/**
 * @file    02_pin_read.c
 * @brief   Pin read example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include "stm32f446xx.h"

static void delay(void)
{
	for (uint32_t i = 0; i < 250000U; i++)
	{
	}
}

int main(void)
{
	GPIO_Handle_t led_gpio;
	GPIO_Handle_t button_gpio;

	led_gpio.gpio_port = GPIOA;
	led_gpio.pin_config.pin_number = GPIO_PIN_NO_5;
	led_gpio.pin_config.mode = GPIO_MODE_OUT;
	led_gpio.pin_config.speed = GPIO_SPEED_FAST;
	led_gpio.pin_config.output_type = GPIO_OP_TYPE_PP;
	led_gpio.pin_config.pull = GPIO_NO_PUPD;

	(void)GPIO_Init(&led_gpio);

	button_gpio.gpio_port = GPIOC;
	button_gpio.pin_config.pin_number = GPIO_PIN_NO_13;
	button_gpio.pin_config.mode = GPIO_MODE_IN;
	button_gpio.pin_config.speed = GPIO_SPEED_FAST;
	button_gpio.pin_config.pull = GPIO_PIN_PU;

	(void)GPIO_Init(&button_gpio);

	while(1)
	{
		if(GPIO_PinRead(GPIOC, GPIO_PIN_NO_13) == GPIO_PIN_RESET)
		{
			delay();
			(void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
		}
	}
}
