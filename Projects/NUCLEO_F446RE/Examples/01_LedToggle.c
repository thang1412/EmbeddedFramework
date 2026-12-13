/*
 * 01_LedToggle.c
 *
 *  Created on: Mar 15, 2026
 *      Author: cttat
 */

#include "stm32f446xx.h"

void delay(void)
{
    for(uint32_t i = 0; i < 500000U; i++);
}

int main(void)
{
    GPIO_Handle_t GpioLed;

    GpioLed.pGPIOx = GPIOA;
    GpioLed.GPIO_PinConfig.GPIO_PinNumber = GPIO_PIN_NO_5;
    GpioLed.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_OUT;
    GpioLed.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
    GpioLed.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_PP;
    GpioLed.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_NO_PUPD;
    // GpioLed.GPIO_PinConfig.GPIO_PinOPType = GPIO_OP_TYPE_OD;
    // GpioLed.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;

    (void)GPIO_Init(&GpioLed);

    while(1)
    {
        (void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
        delay();
    }

    return 0;
}
