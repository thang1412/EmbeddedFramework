/**
 * @file    bsp_nucleo_f446re.h
 * @brief   NUCLEO-F446RE board clock configuration.
 * @ingroup bsp_nucleo_f446re
 *
 * Board clock facts for NUCLEO-F446RE (MB1136 C-02 and later): the 8 MHz HSE
 * is supplied by the on-board ST-LINK MCO in bypass mode, with no populated
 * crystal by default. The PLL produces 168 MHz SYSCLK without overdrive.
 */

#ifndef BSP_NUCLEO_F446RE_H
#define BSP_NUCLEO_F446RE_H

#include "stm32f4_hal_clock.h"

/*
 * @BSP_NUCLEO_F446RE_CLOCK
 * NUCLEO-F446RE clock-tree values: 8 MHz HSE bypass, 168 MHz SYSCLK,
 * HCLK 168 MHz, APB1 42 MHz, APB2 84 MHz, PLLQ 7 for the 48 MHz domain, and
 * 5 flash wait states at VDD 2.7-3.6 V.
 */

#define BSP_NUCLEO_F446RE_HSE_HZ			8000000U
#define BSP_NUCLEO_F446RE_SYSCLK_HZ			168000000U
#define BSP_NUCLEO_F446RE_HCLK_HZ			168000000U
#define BSP_NUCLEO_F446RE_PCLK1_HZ			42000000U
#define BSP_NUCLEO_F446RE_PCLK2_HZ			84000000U
#define BSP_NUCLEO_F446RE_PLL_M				4U
#define BSP_NUCLEO_F446RE_PLL_N				168U
#define BSP_NUCLEO_F446RE_PLL_P				2U
#define BSP_NUCLEO_F446RE_PLL_Q				7U
#define BSP_NUCLEO_F446RE_AHB_DIV			1U
#define BSP_NUCLEO_F446RE_APB1_DIV			4U
#define BSP_NUCLEO_F446RE_APB2_DIV			2U
#define BSP_NUCLEO_F446RE_FLASH_LATENCY		5U

/**
 * @brief Get the NUCLEO-F446RE clock configuration for the platform clock API.
 *
 * @return Pointer to the board clock configuration; valid for the program lifetime.
 *
 * @note Task or ISR context; read-only and non-blocking.
 */
const STM32F4_ClockConfig_t *BSP_NUCLEO_F446RE_GetClockConfig(void);

#endif /* BSP_NUCLEO_F446RE_H */
