/**
 * @file    03_isr.c
 * @brief   External interrupt example for NUCLEO-F446RE.
 * @ingroup project_nucleo_f446re_examples
 */

#include "stm32f446xx.h"
#include <stdio.h>

// shared with the EXTI ISR, so it has to be volatile
static uint8_t volatile g_button_pressed = 0;

static uint32_t g_button_press_count =0;

static void delay(void)
{
	for (uint32_t i = 0; i < 250000U; i++);
}
void EXTI15_10_IRQHandler(void);

int main(void)
{
	GPIO_Handle_t GpioLed;
	GPIO_Handle_t GpioBtn;

	GpioLed.pGPIOx = GPIOA;
	GpioLed.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_5;
	GpioLed.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_OUT;
	GpioLed.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
	GpioLed.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	GpioLed.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;

	(void)GPIO_Init(&GpioLed);

	GpioBtn.pGPIOx = GPIOC;
	GpioBtn.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_13;
	GpioBtn.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_IT_FT;
	GpioBtn.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
	GpioBtn.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;

	(void)GPIO_Init(&GpioBtn);

	(void)NVIC_IRQPriorityConfig(IRQ_NO_EXTI15_10,NVIC_IRQ_PRI15);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,ENABLE);

	(void)GPIO_PinWrite(GPIOA,GPIO_PIN_NO_5,GPIO_PIN_RESET);
	while (1)
	{
		if (g_button_pressed)
		{
			(void)GPIO_PinToggle(GPIOA,GPIO_PIN_NO_5);
			g_button_press_count++;
			printf("Button is pressed : %lu\n", (unsigned long)g_button_press_count);
			g_button_pressed = 0;
			// re-arm the line only after the flag is cleared, so one press gives one toggle
			(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,ENABLE);
		}
	}

}

void EXTI15_10_IRQHandler(void)
{
	delay();	// 200 ms: let the contact bounce settle before the pending edge is read
	GPIO_IRQHandling(GPIO_PIN_NO_13);	// acknowledge EXTI, or the same edge re-enters at once
	g_button_pressed = 1;
	// mask the line until main has served this press, so a bounce cannot queue another
	(void)NVIC_IRQInterruptConfig(IRQ_NO_EXTI15_10,DISABLE);
}
