/**
 * @file    system_stm32f446re.c
 * @brief   System initialization for the STM32F446RE platform.
 * @ingroup platform_stm32f4
 *
 * The platform keeps the reset clock tree unchanged: HSI at 16 MHz and the PLL
 * disabled. Clock-tree configuration is added separately.
 */

#include "stm32f446xx.h"

void SystemInit(void);

void SystemInit(void)
{
	/* Intentionally empty: preserve the reset clock configuration. */
}
