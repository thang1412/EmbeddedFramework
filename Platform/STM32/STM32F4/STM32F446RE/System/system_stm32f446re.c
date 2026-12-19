/**
 * @file    system_stm32f446re.c
 * @brief   System initialization for the STM32F446RE platform.
 * @ingroup platform_stm32f4
 *
 * The startup keeps the reset clock tree unchanged: HSI at 16 MHz and the PLL
 * disabled. The composition root or target test calls STM32F4_ClockInit() from
 * the platform HAL explicitly so the returned status can be handled.
 */

#include "stm32f446xx.h"

void SystemInit(void);

void SystemInit(void)
{
	/* Intentionally empty: preserve the reset clock configuration. */
}
