/**
 * @file    stm32f4_os_time_provider.h
 * @brief   STM32F446RE TIM5 hardware timebase provider.
 * @ingroup platform_stm32f4
 *
 * Implements the injected bare-metal Time source (D-039, D-041) with TIM5 as a
 * 32-bit free-running 1 MHz up-counter whose 32-bit update overflow extends the
 * time to 64-bit microseconds. TIM5 is reserved for the platform timebase;
 * M6 TIM HAL and products must not allocate it. TIM2, TIM6, TIM7, and the
 * capture/PWM timers remain available subject to their own allocation rules.
 *
 * This is a platform-private provider header for the composition root and
 * platform code; upper layers use OS Interface Time. It never includes
 * Framework OS Interface public headers, Hardware HAL Interface contracts, or
 * RTOS/SDK headers.
 *
 * References (RM0390 Rev 9, February 2026):
 * - Section 6.3.25 RCC_DCKCFGR (pp. 165-166): TIMPRE bit 24 and timer clock
 *   selection; section 6.2 clock tree notes (pp. 118-119) give the same rule.
 * - Section 6.3.3 RCC_CFGR (pp. 130-132): PPRE1 bits 12:10 encoding (0xx /1,
 *   100 /2, 101 /4, 110 /8, 111 /16).
 * - Sections 17.1-17.2 (p. 510): TIM2/TIM5 are 32-bit counters and the
 *   prescaler is 16-bit (1..65536 division).
 * - Section 17.4.5 TIMx_SR (pp. 554-555): UIF is set on counter overflow and
 *   cleared by software; section 17.4.6 TIMx_EGR (p. 556): UG generates an
 *   update and reinitializes the counter.
 * - Section 10.1.3 Table 38 (p. 237): TIM5 global interrupt vector entry.
 * - Section 33.16.4 DBGMCU_APB1_FZ (pp. 1299-1300): POR value 0x0000 0000;
 *   DBG_TIMx_STOP bits 8:0 default 0 (timer clock is fed while the core is
 *   halted), and TIM5 is controlled by DBG_TIM5_STOP bit 3.
 *
 * Interrupt-masking/debugger bound: DBGMCU_APB1_FZ resets to 0, so TIM5 keeps
 * counting while the core is halted unless a debugger sets DBG_TIM5_STOP
 * (bit 3), which freezes TIM5 during the halt. The timer has a single hardware
 * UIF bit, so a halt with TIM5 running or an interrupt-masked interval longer
 * than one 32-bit counter wrap (~71.58 min at 1 MHz) cannot recover missed
 * wraps; reads service at most one pending overflow per call. Normal task/ISR
 * operation and bounded critical sections stay far below this limit.
 */

#ifndef STM32F4_OS_TIME_PROVIDER_H
#define STM32F4_OS_TIME_PROVIDER_H

#include <stdbool.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_types.h"

#include "os_time_baremetal.h"
#include "stm32f446xx_tim_driver.h"

/*
 * @STM32F4_OS_TIME_CONTEXT_T
 * Caller-owned provider context for the TIM5 timebase. Declare it as static
 * storage in the composition root (zero-initialized is valid before init) and
 * keep it alive for the lifetime of the bound instance. Fields are provider
 * private state; callers only provide storage.
 */
typedef struct
{
	TIM_Handle_t tim_handle; /**< TIM5 driver handle owned by the provider after init. */
	uint32_t overflow_count; /**< 32-bit CNT overflow extension; ISR and read protected. */
	bool is_initialized; /**< True after a successful init; false otherwise. */
	uint8_t reserved[3]; /**< Explicit alignment padding. */
} STM32F4_OsTime_Context_t;

/*
 * @STM32F4_OS_TIME_OPS
 * Exported injected time-source ops table implemented on TIM5. Bind it into an
 * OS_BareMetal_Time_Source_Ops_t slot of OS_BareMetal_Time_Context_t at the
 * composition root.
 */
extern const OS_BareMetal_Time_Source_Ops_t STM32F4_OsTime_Ops;

/**
 * @brief Initialize the TIM5 timebase and establish the millisecond origin.
 *
 * Atomically reserves the documented singleton active-context slot before any
 * TIM5 register access, then reads back HCLK, PCLK1, the RCC_CFGR APB1
 * prescaler field, and the RCC_DCKCFGR.TIMPRE bit, derives the APB1 timer
 * clock per RM0390, and computes the prescaler that yields an exact 1 MHz
 * counter clock. Configures TIM5 through the TIM driver as a 32-bit
 * free-running up-counter (derived PSC, ARR 0xFFFFFFFF), clears the counter
 * and stale update flag, registers the update callback, enables the update
 * interrupt, configures the TIM5 NVIC priority, enables the TIM5 NVIC line,
 * and starts the counter.
 *
 * @param[in,out] context Caller-owned STM32F4_OsTime_Context_t; must not be
 *                        NULL and must outlive every read.
 *
 * @return FW_STATUS_OK on success; the time origin is 0.
 * @retval FW_STATUS_INVALID_PARAM if @p context is NULL.
 * @retval FW_STATUS_BUSY if another context is active or @p context is already
 *         initialized; the active timebase and TIM5 registers are not
 *         disturbed.
 * @retval FW_STATUS_ERROR if the running clock/TIMPRE combination cannot
 *         provide an exact 1 MHz tick; TIM5 is not started and @p context
 *         stays uninitialized.
 * @retval Other mapped driver status otherwise; TIM5 is rolled back.
 *
 * @pre Task context only, called once after STM32F4_ClockInit() and before any
 *      read. Do not call concurrently with reads or another initialization.
 * @post On success TIM5 is active as the platform timebase and the context
 *       persists until reset. On failure after TIM5 access, interrupts,
 *       counter, and pending flags are cleared, the active pointer is
 *       released, and @p context is reset and safe to retry; an unsupported
 *       clock releases the reserved slot without touching TIM5.
 *
 * @note Task context only. Not ISR-safe. Not reentrant.
 */
FW_Status_t STM32F4_OsTime_Init(void *context);

/**
 * @brief Read the monotonic millisecond time since successful initialization.
 *
 * Forms the 64-bit microsecond time from the 32-bit overflow extension word and
 * the 1 MHz TIM5 counter and returns it as 32-bit milliseconds wrapping modulo
 * 2^32. The snapshot runs under the driver critical section and services any
 * pending update flag so an overflow crossing the counter read is neither lost
 * nor double counted.
 *
 * @param[in,out] context Caller-owned STM32F4_OsTime_Context_t bound at init.
 * @param[out]    now_ms  Filled with the current time in milliseconds only when
 *                        the return status is FW_STATUS_OK.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p context or @p now_ms is NULL.
 * @retval FW_STATUS_ERROR if the provider is not initialized or is not the
 *         active timebase; @p now_ms is not modified.
 * @retval Other mapped driver status if clearing the pending update flag
 *         fails; @p now_ms is not modified.
 *
 * @pre The timebase was initialized successfully.
 * @note Task- and ISR-safe, non-blocking, and read-reentrant. Briefly masks
 *       interrupts to snapshot coherent overflow/counter state.
 */
FW_Status_t STM32F4_OsTime_GetMs(void *context, uint32_t *now_ms);

/**
 * @brief Read the active platform timebase in milliseconds without a context.
 *
 * Platform-private helper for STM32F4 HAL backends that need a monotonic
 * millisecond reference for `timeout_ms` without including OS Interface or
 * RTOS headers. It snapshots the single active provider context under the
 * provider critical section and reads it through the same coherent path as
 * STM32F4_OsTime_GetMs().
 *
 * @param[out] now_ms Filled with the active monotonic time in milliseconds
 *                    only when the return status is FW_STATUS_OK.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p now_ms is NULL.
 * @retval FW_STATUS_ERROR if no timebase provider is initialized and active;
 *         @p now_ms is not modified.
 * @retval Other mapped driver status if clearing the pending update flag
 *         fails; @p now_ms is not modified.
 *
 * @pre A STM32F4_OsTime_Init() call has completed successfully and remains
 *      active (or the OS Time handle bound to it is initialized).
 * @note Task- and ISR-safe, non-blocking, and read-reentrant. Briefly masks
 *       interrupts to snapshot coherent overflow/counter state. Platform
 *       HAL backends own the finite-timeout decision and must return an error
 *       rather than substituting a fixed poll budget when this helper fails.
 */
FW_Status_t STM32F4_OsTime_GetActiveMs(uint32_t *now_ms);

/**
 * @brief TIM5 update interrupt handler for the timebase overflow extension.
 *
 * Acknowledges the update interrupt flag (RM0390 section 17.4.5 pp. 554-555)
 * through the TIM driver and extends the 64-bit microsecond time when the
 * 32-bit counter wraps. The fixed vector maps to TIM5 global interrupt
 * (RM0390 section 10.1.3 Table 38 p. 237). No application work runs here.
 *
 * @note ISR context only, generated by the fixed TIM5 vector. Does nothing when
 *       no active provider context is published.
 */
void TIM5_IRQHandler(void);

/**
 * @brief Derive the APB1 timer clock from read-back clock tree values.
 *
 * Applies the RM0390 Rev 9 timer clock rule (section 6.3.25 pp. 165-166;
 * section 6.2 clock tree notes pp. 118-119): with TIMPRE = 0 the timer clock
 * is PCLK1 when the APB1 prescaler is 1 and 2 x PCLK1 otherwise; with
 * TIMPRE = 1 the timer clock is HCLK when the APB1 prescaler is 1, 2, or 4
 * and 4 x PCLK1 otherwise. The PPRE1 field encoding is RM0390 section 6.3.3
 * (p. 132).
 *
 * @param[in]  hclk_hz         Read-back HCLK in Hz; must not be 0.
 * @param[in]  pclk1_hz        Read-back PCLK1 in Hz; must not be 0.
 * @param[in]  apb1_ppre1      RCC_CFGR PPRE1 field value, 0..7 (0..3 = /1,
 *                             4 = /2, 5 = /4, 6 = /8, 7 = /16).
 * @param[in]  timpre          RCC_DCKCFGR.TIMPRE bit value.
 * @param[out] timer_clock_hz  Derived APB1 timer clock in Hz; written only on
 *                             success.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p timer_clock_hz is NULL, a clock value
 *         is 0, or @p apb1_ppre1 is above 7.
 * @retval FW_STATUS_ERROR if the derived clock exceeds the 32-bit range.
 *
 * @note Pure arithmetic helper with no register access; task- and ISR-safe,
 *       non-blocking, and reentrant.
 */
FW_Status_t STM32F4_OsTime_ComputeTimerClock(uint32_t hclk_hz,
	uint32_t pclk1_hz,
	uint32_t apb1_ppre1,
	bool timpre,
	uint32_t *timer_clock_hz);

/**
 * @brief Compute the TIM5 prescaler for an exact 1 MHz counter clock.
 *
 * Requires @p timer_clock_hz to be an exact integer multiple of 1 MHz and the
 * resulting 16-bit prescaler value (clock / 1 MHz - 1) to fit in 0..0xFFFF.
 *
 * @param[in]  timer_clock_hz APB1 timer clock in Hz; must not be 0.
 * @param[out] prescaler      TIM5 PSC value (0..0xFFFF); written only on
 *                            success.
 *
 * @return FW_STATUS_OK on success; for example 84000000 Hz yields 83.
 * @retval FW_STATUS_INVALID_PARAM if @p prescaler is NULL or
 *         @p timer_clock_hz is 0.
 * @retval FW_STATUS_ERROR if @p timer_clock_hz is not an exact multiple of
 *         1 MHz or the prescaler does not fit in 16 bits.
 *
 * @note Pure arithmetic helper with no register access; task- and ISR-safe,
 *       non-blocking, and reentrant.
 */
FW_Status_t STM32F4_OsTime_ComputePrescaler(uint32_t timer_clock_hz, uint32_t *prescaler);

/**
 * @brief Convert the extended 1 MHz counter value to 32-bit milliseconds.
 *
 * Forms the 64-bit microsecond time
 * `((uint64_t)overflow_count << 32) | counter_us` and returns
 * `(uint32_t)(time_us / 1000U)`, which wraps modulo 2^32 ms. A single UIF
 * pending bit extends at most one missed counter wrap per call (RM0390
 * section 17.4.5 p. 555); see the provider-level interrupt-masking/debugger
 * bound at the top of this header.
 *
 * @param[in] overflow_count Number of 32-bit counter overflows since init.
 * @param[in] counter_us     Current 1 MHz TIM5 counter value in microseconds.
 *
 * @return Monotonic time in milliseconds modulo 2^32.
 *
 * @note Pure arithmetic helper with no register access; task- and ISR-safe,
 *       non-blocking, and reentrant.
 */
uint32_t STM32F4_OsTime_ComposeMs(uint32_t overflow_count, uint32_t counter_us);

#endif /* STM32F4_OS_TIME_PROVIDER_H */
