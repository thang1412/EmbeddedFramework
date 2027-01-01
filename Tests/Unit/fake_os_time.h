/**
 * @file    fake_os_time.h
 * @brief   Fake OS Interface Time ops table and context for host unit tests.
 * @ingroup tests_unit
 *
 * Provides a deterministic, caller-owned OS Time backend with no hardware,
 * target headers, sleeps, or dynamic allocation. Tests control the current
 * millisecond value, inject init/get_ms statuses, and inspect call counts and
 * last arguments. OS_Fake_Time_Ops is a const ops table; tests that need NULL
 * ops entries define their own local ops table.
 */

#ifndef FAKE_OS_TIME_H
#define FAKE_OS_TIME_H

#include "common/common_status.h"
#include "common/common_types.h"

#include "os/os_time.h"

/*
 * @FAKE_OS_TIME_T
 * Caller-owned fake OS Time context and bound handle. Public fields are test
 * controls and observation points, not part of the production contract.
 */
typedef struct
{
	OS_Time_Handle_t handle; /**< Handle bound to OS_Fake_Time_Ops and this context. */
	uint32_t current_ms; /**< Time returned by get_ms; wraps modulo 2^32. */
	bool is_initialized; /**< True after a successful fake init; false otherwise. */
	FW_Status_t init_status; /**< Status returned by init while inactive. */
	FW_Status_t get_ms_status; /**< Status returned by get_ms once initialized. */
	uint32_t init_call_count; /**< Number of init op invocations. */
	uint32_t get_ms_call_count; /**< Number of get_ms op invocations. */
	void *last_init_context; /**< Context passed to the last init call. */
	void *last_get_ms_context; /**< Context passed to the last get_ms call. */
	uint32_t *last_get_ms_output; /**< Output pointer passed to the last get_ms call. */
} fake_os_time_t;

/*
 * @OS_Fake_Time_Ops
 * Const fake ops table exported for host tests. Every handle bound to this
 * table must use a caller-owned fake_os_time_t as its context.
 */
extern const OS_Time_Ops_t OS_Fake_Time_Ops;

/**
 * @brief Initialize a fake OS Time context and bind its handle.
 *
 * Sets current_ms to 0, is_initialized to false, both statuses to
 * FW_STATUS_OK, clears call counts and last-argument fields, and binds the
 * embedded handle to OS_Fake_Time_Ops and this fake context.
 *
 * @param[out] fake Fake context to initialize; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_os_time_init(fake_os_time_t *fake);

/**
 * @brief Restore a fake OS Time context to its default state.
 *
 * Clears current_ms, is_initialized, call counts, last-argument fields, and
 * statuses, and rebinds the embedded handle.
 *
 * @param[in,out] fake Fake context to reset; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_os_time_reset(fake_os_time_t *fake);

/**
 * @brief Copy the fake's bound handle to the caller.
 *
 * @param[in]  fake   Fake context; must not be NULL.
 * @param[out] handle Filled with the fake's handle.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p handle is NULL.
 */
FW_Status_t fake_os_time_get_handle(const fake_os_time_t *fake, OS_Time_Handle_t *handle);

/**
 * @brief Set the current fake time directly.
 *
 * Does not require initialization and does not change is_initialized. Use
 * after OS_Time_Init() to reach arbitrary values including wrap boundaries.
 *
 * @param[in,out] fake   Fake context; must not be NULL.
 * @param[in]     now_ms New current millisecond value.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_os_time_set_ms(fake_os_time_t *fake, uint32_t now_ms);

/**
 * @brief Advance the current fake time with modulo-2^32 addition.
 *
 * Does not require initialization and does not change is_initialized.
 *
 * @param[in,out] fake     Fake context; must not be NULL.
 * @param[in]     delta_ms Milliseconds to add; wraps 0xFFFFFFFF to 0.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_os_time_advance_ms(fake_os_time_t *fake, uint32_t delta_ms);

#endif /* FAKE_OS_TIME_H */
