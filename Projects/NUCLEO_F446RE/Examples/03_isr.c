/**
 * @file    03_isr.c
 * @brief   External interrupt example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include <stdio.h>

#include "stm32f446xx.h"

// shared with the EXTI ISR, so it has to be volatile
static uint8_t volatile sButtonPressed = 0;

static uint32_t sButtonPressCount = 0U;

static void delay(void)
{
	for (uint32_t i = 0; i < 250000U; i++)
	{
	}
}
void EXTI15_10_IRQHandler(void);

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
	button_gpio.pin_config.mode = GPIO_MODE_IT_FT;
	button_gpio.pin_config.speed = GPIO_SPEED_FAST;
	button_gpio.pin_config.pull = GPIO_PIN_PU;

	(void)GPIO_Init(&button_gpio);

	(void)NVIC_IRQPriorityConfig(IRQ_NO_EXTI15_10,NVIC_IRQ_PRI15);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,ENABLE);

	(void)GPIO_PinWrite(GPIOA,GPIO_PIN_NO_5,GPIO_PIN_RESET);
	while (1)
	{
		if (sButtonPressed)
		{
			(void)GPIO_PinToggle(GPIOA,GPIO_PIN_NO_5);
			sButtonPressCount++;
			printf("Button is pressed : %lu\n", (unsigned long)sButtonPressCount);
			sButtonPressed = 0;
			// re-arm the line only after the flag is cleared, so one press gives one toggle
			(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,ENABLE);
		}
	}
}

void EXTI15_10_IRQHandler(void)
{
	delay();	// 200 ms: let the contact bounce settle before the pending edge is read
	GPIO_IRQHandling(GPIO_PIN_NO_13);	// acknowledge EXTI, or the same edge re-enters at once
	sButtonPressed = 1;
	// mask the line until main has served this press, so a bounce cannot queue another
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,DISABLE);
}
