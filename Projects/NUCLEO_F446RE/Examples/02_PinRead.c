/*
 * 02_PinRead.c
 *
 *  Created on: Mar 16, 2026
 *      Author: cttat
 */

#include "stm32f446xx.h"

void delay(void)
{
    for(uint32_t i = 0; i < 250000U; i++);
}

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
    GpioBtn.GPIO_PinConfig.GPIO_PinMode = GPIO_MODE_IN;
    GpioBtn.GPIO_PinConfig.GPIO_PinSpeed = GPIO_SPEED_FAST;
    GpioBtn.GPIO_PinConfig.GPIO_PinPuPdControl = GPIO_PIN_PU;

    (void)GPIO_Init(&GpioBtn);

    while(1)
    {
        if(GPIO_PinRead(GPIOC, GPIO_PIN_NO_13) == GPIO_PIN_RESET)
        {
            delay();
            (void)GPIO_PinToggle(GPIOA, GPIO_PIN_NO_5);
        }
    }

    return 0;
}
