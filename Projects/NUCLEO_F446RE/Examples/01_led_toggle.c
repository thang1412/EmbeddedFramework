/**
 * @file    01_led_toggle.c
 * @brief   LED toggle example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include "stm32f446xx.h"

static void delay(void)
{
	for (uint32_t i = 0; i < 500000U; i++)
	{
	}
}

int main(void)
{
	GPIO_Handle_t led_gpio;

	led_gpio.gpio_port = GPIOA;
	led_gpio.pin_config.pin_number = GPIO_PIN_NO_5;
	led_gpio.pin_config.mode = GPIO_MODE_OUT;
	led_gpio.pin_config.speed = GPIO_SPEED_FAST;
	led_gpio.pin_config.output_type = GPIO_OP_TYPE_PP;
	led_gpio.pin_config.pull = GPIO_NO_PUPD;

	(void)GPIO_Init(&led_gpio);

	while(1)
	{
		(void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
		delay();
	}
}
