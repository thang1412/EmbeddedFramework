/**
 * @file    bsp_nucleo_f446re.c
 * @brief   NUCLEO-F446RE board clock configuration.
 * @ingroup bsp_nucleo_f446re
 */

#include "bsp_nucleo_f446re.h"

#include <stdbool.h>

static const STM32F4_ClockConfig_t bsp_nucleo_f446re_clock_config =
{
	.hse_hz = BSP_NUCLEO_F446RE_HSE_HZ,
	.pll_m = BSP_NUCLEO_F446RE_PLL_M,
	.pll_n = BSP_NUCLEO_F446RE_PLL_N,
	.pll_p = BSP_NUCLEO_F446RE_PLL_P,
	.pll_q = BSP_NUCLEO_F446RE_PLL_Q,
	.ahb_div = BSP_NUCLEO_F446RE_AHB_DIV,
	.apb1_div = BSP_NUCLEO_F446RE_APB1_DIV,
	.apb2_div = BSP_NUCLEO_F446RE_APB2_DIV,
	.flash_latency = BSP_NUCLEO_F446RE_FLASH_LATENCY,
	.hse_bypass = true,
	.reserved = { 0U, 0U, 0U },
};

const STM32F4_ClockConfig_t *BSP_NUCLEO_F446RE_GetClockConfig(void)
{
	return &bsp_nucleo_f446re_clock_config;
}
