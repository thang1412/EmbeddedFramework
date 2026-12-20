/**
 * @file    stm32f4_hal_clock.h
 * @brief   STM32F446RE platform clock initialization API.
 * @ingroup platform_stm32f4
 *
 * Initializes the STM32F446RE clock tree from an external HSE clock and the
 * main PLL. The board supplies the clock configuration; the platform validates
 * and applies it. This is a platform-specific API, not a Framework HAL contract.
 */

#ifndef STM32F4_HAL_CLOCK_H
#define STM32F4_HAL_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "common/common_status.h"

/*
 * @STM32F4_CLOCK_LIMITS
 * Non-overdrive STM32F446RE clock limits enforced by the platform clock API.
 */

#define STM32F4_CLOCK_MAX_SYSCLK_HZ		168000000U
#define STM32F4_CLOCK_PCLK1_MAX_HZ		45000000U
#define STM32F4_CLOCK_PCLK2_MAX_HZ		90000000U

/**
 * @brief Clock-tree configuration supplied by a board or BSP.
 */
typedef struct
{
	uint32_t hse_hz; /**< HSE input frequency in Hz; must equal RCC_HSE_FREQUENCY_HZ. */
	uint32_t pll_m; /**< pll_m division factor, 2..63. */
	uint32_t pll_n; /**< pll_n multiplication factor, 50..432. */
	uint32_t pll_p; /**< pll_p division factor, 2, 4, 6, or 8. */
	uint32_t pll_q; /**< pll_q division factor, 2..15. */
	uint32_t ahb_div; /**< AHB prescaler: 1, 2, 4, 8, 16, 64, 128, 256, or 512. */
	uint32_t apb1_div; /**< APB1 prescaler: 1, 2, 4, 8, or 16. */
	uint32_t apb2_div; /**< APB2 prescaler: 1, 2, 4, 8, or 16. */
	uint32_t flash_latency; /**< Flash wait states, 0..5 for VDD 2.7-3.6 V. */
	bool hse_bypass; /**< true selects external clock on OSC_IN; false selects the crystal. */
	uint8_t reserved[3]; /**< reserved, must be zero; explicit layout padding. */
} STM32F4_ClockConfig_t;

/**
 * @brief Initialize the STM32F446RE system clock from HSE and PLL.
 *
 * Validates the configuration (including exact integer PLL/bus division so the
 * read-back frequencies are exact), requires SYSCLK on HSI and no peripheral clock
 * enabled, enables HSE (bypass or oscillator), configures the main PLL and
 * pll_q, programs flash wait states and caches, sets AHB/APB prescalers, switches
 * SYSCLK to PLL, and verifies the read-back frequencies.
 *
 * @param[in] config Board clock configuration. Must not be NULL and must stay
 *                   within the STM32F446RE non-overdrive limits.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p config is NULL or a clock-tree value is
 *         invalid or outside the hardware limits.
 * @retval FW_STATUS_BUSY if SYSCLK is not HSI or a peripheral clock is enabled.
 * @retval FW_STATUS_TIMEOUT if HSE, PLL, or clock-switch readiness exceeds its
 *         poll bound.
 * @retval FW_STATUS_ERROR if a register step or read-back verification fails.
 *
 * @pre Task context, once at startup, before enabling any peripheral clock,
 *      SysTick, or interrupts. SYSCLK must be HSI (reset or a previous failed
 *      initialization). The call is blocking and not reentrant.
 * @post On success, SYSCLK/HCLK/PCLK1/PCLK2 match @p config and flash latency
 *       and caches are active. On failure, the function attempts to restore the
 *       reset safe state: SYSCLK on HSI 16 MHz, PLL and HSE disabled, HSE bypass
 *       cleared, AHB/APB prescalers /1, flash latency 0, caches and prefetch off.
 *       Peripheral clock enables are not changed; PLL configuration registers may
 *       retain programmed values. No automatic retry occurs; the caller may
 *       retry after the safe state is restored.
 *
 * @note NUCLEO-F446RE MB1136 C-02 and later boards supply the 8 MHz HSE from the
 *       ST-LINK MCO in bypass mode; verify the board revision and solder bridges.
 *       Failure is reported explicitly and never silently falls back to HSI.
 */
FW_Status_t STM32F4_ClockInit(const STM32F4_ClockConfig_t *config);

#endif /* STM32F4_HAL_CLOCK_H */
