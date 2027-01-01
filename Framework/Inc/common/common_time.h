/**
 * @file    common_time.h
 * @brief   Framework timeout convention constant and wrap-safe millisecond helpers.
 * @ingroup common_core
 *
 * Provides the framework-wide timeout convention and pure unsigned-arithmetic
 * helpers for comparing 32-bit millisecond timestamps that wrap modulo 2^32.
 * The helpers are header-only and depend only on Common types; they contain no
 * platform access, no dynamic allocation, and no blocking behavior.
 *
 * Timeout convention (timeout_ms):
 * - 0: attempt or check once without waiting (non-blocking).
 * - FW_WAIT_FOREVER (UINT32_MAX): wait indefinitely.
 * - 0 < timeout_ms < UINT32_MAX: finite timeout bounded below UINT32_MAX ms,
 *   compared with wrap-safe unsigned elapsed time.
 */

#ifndef COMMON_TIME_H
#define COMMON_TIME_H

#include "common/common_types.h"

/*
 * @FW_WAIT_FOREVER
 * Timeout value that waits indefinitely. It equals UINT32_MAX for the 32-bit
 * uint32_t time value and is reserved for infinite waits; it is not a finite
 * deadline, so finite timeouts must be strictly less than FW_WAIT_FOREVER.
 */

#define FW_WAIT_FOREVER		0xFFFFFFFFU

/**
 * @brief Compute elapsed milliseconds between two wrapped timestamps.
 *
 * Uses unsigned modulo-2^32 subtraction, so the result stays correct when
 * @p now_ms is numerically smaller than @p start_ms because the counter
 * wrapped from 0xFFFFFFFF to 0.
 *
 * @param[in] start_ms Earlier timestamp in milliseconds.
 * @param[in] now_ms   Later timestamp in milliseconds.
 *
 * @return Elapsed time in milliseconds modulo 2^32.
 *
 * @pre The measured interval is shorter than the 2^32 ms wrap period
 *      (about 49.7 days).
 * @note Pure arithmetic helper. Task- and ISR-safe, non-blocking, reentrant,
 *       and free of platform dependencies.
 */
static inline uint32_t FW_TimeElapsedMs(uint32_t start_ms, uint32_t now_ms)
{
	return (uint32_t)(now_ms - start_ms);
}

/**
 * @brief Check whether a millisecond deadline has been reached.
 *
 * Compares wrap-safe elapsed time against @p timeout_ms. A timeout of 0 is
 * immediately reached (non-blocking check). FW_WAIT_FOREVER never reports
 * reached. A finite timeout is reached when elapsed time is greater than or
 * equal to @p timeout_ms.
 *
 * @param[in] start_ms   Start timestamp in milliseconds.
 * @param[in] now_ms     Current timestamp in milliseconds.
 * @param[in] timeout_ms Timeout in milliseconds: 0, a finite value below
 *                       UINT32_MAX, or FW_WAIT_FOREVER.
 *
 * @return true when a finite timeout has elapsed (elapsed >= timeout_ms) or
 *         when timeout_ms is 0; false when timeout_ms is FW_WAIT_FOREVER or
 *         the finite timeout has not yet elapsed.
 *
 * @pre The measured interval is shorter than the 2^32 ms wrap period
 *      (about 49.7 days).
 * @note Pure arithmetic helper. Task- and ISR-safe, non-blocking, reentrant,
 *       and free of platform dependencies.
 */
static inline bool FW_TimeReached(uint32_t start_ms, uint32_t now_ms, uint32_t timeout_ms)
{
	if (timeout_ms == FW_WAIT_FOREVER)
	{
		return false;
	}

	return FW_TimeElapsedMs(start_ms, now_ms) >= timeout_ms;
}

#endif /* COMMON_TIME_H */
