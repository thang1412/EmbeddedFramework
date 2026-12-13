/**
 * @file    system_stm32f446re.c
 * @brief   Minimal system initialization for the M1 STM32F446RE baseline.
 *
 * The M1 baseline keeps the reset clock tree unchanged: HSI at 16 MHz and the
 * PLL disabled. Clock-tree configuration is added only after the baseline is
 * verified.
 */

#include "stm32f446xx.h"

void SystemInit(void);

void SystemInit(void)
{
    /* Intentionally empty: preserve the reset clock configuration. */
}
