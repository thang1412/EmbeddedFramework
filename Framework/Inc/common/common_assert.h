/**
 * @file    common_assert.h
 * @brief   Framework assertion macro and panic hook contract.
 * @ingroup common_core
 *
 * Assertions check internal programming invariants. Public API parameters are
 * still validated and reported with FW_Status_t. A platform or project
 * provides FW_Panic() without calling stdio or abort() from framework code.
 */

#ifndef COMMON_ASSERT_H
#define COMMON_ASSERT_H

#include "common/common_types.h"

/*
 * @FW_ASSERTION_CONFIG
 * Compile-time assertion switch: 0 disables assertion checks and 1 enables
 * them. A build target may define FW_ASSERT_ENABLED as a documented target
 * option; otherwise assertions remain enabled. NDEBUG and DEBUG are not used.
 */

#ifndef FW_ASSERT_ENABLED
#define FW_ASSERT_ENABLED		1U
#endif

#if (FW_ASSERT_ENABLED != 0U) && (FW_ASSERT_ENABLED != 1U)
#error "common_assert.h: FW_ASSERT_ENABLED must be 0 or 1"
#endif

/**
 * @brief Handle a failed framework assertion.
 *
 * Implemented by the platform or project because the framework cannot decide
 * how to halt or report a fatal configuration error. A production implementation
 * typically resets, halts, or triggers a platform fault; a host test may record
 * the call and return.
 *
 * @param[in] file source file containing the failed assertion. Never NULL.
 * @param[in] line source line containing the failed assertion.
 *
 * @note Task or ISR context depends on the caller. The hook must not call
 *       stdio, allocate memory, or return normally in production unless the
 *       caller can safely continue after a failed invariant.
 */
void FW_Panic(const char *file, uint32_t line);

#if (FW_ASSERT_ENABLED == 1U)
/*
 * @FW_ASSERT
 * Evaluates condition once and invokes FW_Panic() when it is false. Disabled
 * builds compile to a no-op and do not evaluate condition; condition must not
 * rely on side effects.
 */

#define FW_ASSERT(condition)		((condition) ? (void)0 : FW_Panic(__FILE__, (uint32_t)__LINE__))
#else
#define FW_ASSERT(condition)		((void)0)
#endif

#endif /* COMMON_ASSERT_H */
