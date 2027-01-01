/**
 * @file    os_time.h
 * @brief   Portable OS Interface Time contract: ops table, handle, dispatch.
 * @ingroup os_time
 *
 * Defines the MCU- and OS-independent monotonic time contract used by
 * Application, Manager, and Device code. Each backend exports a const ops
 * table and a caller-owned context bound through an { ops, context } handle;
 * the composition root performs the binding before initialization.
 *
 * Time semantics:
 * - Unit is 1 ms in a 32-bit unsigned value.
 * - Origin 0 is established by a successful OS_Time_Init() call, not by
 *   platform or OS lifecycle preparation.
 * - Time is monotonic modulo 2^32 ms and wraps from 0xFFFFFFFF to 0 after
 *   about 49.7 days; it is not an epoch timestamp.
 * - Callers compare timestamps with wrap-safe unsigned arithmetic using
 *   FW_TimeElapsedMs() and FW_TimeReached() from common/common_time.h.
 *
 * Timeout convention (timeout_ms): 0 attempts or checks once without waiting
 * (non-blocking), FW_WAIT_FOREVER (UINT32_MAX) waits indefinitely, and finite
 * timeouts below UINT32_MAX use the wrap-safe helpers above.
 *
 * Framework code includes only Common headers; no platform, MCU, vendor, or
 * RTOS types appear here.
 */

#ifndef OS_TIME_H
#define OS_TIME_H

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"

/*
 * @OS_TIME_OPS_T
 * Function-pointer ops table exported as a const by each OS Time backend.
 * Every entry receives the bound backend context as its first parameter; the
 * handle is never passed to the backend.
 *
 * init: task context only. Called once during ordered initialization after
 * platform clock initialization and OS lifecycle preparation. Establishes the
 * time origin 0 on success. Calling init while the backend is already active
 * returns FW_STATUS_BUSY without disturbing the active origin or time source.
 * A failed initialization rolls back to the uninitialized state.
 *
 * get_ms: task- and ISR-safe, non-blocking, and read-reentrant; the backend
 * may briefly mask interrupts to snapshot its time source. Writes @c *now_ms
 * only on FW_STATUS_OK. Before successful initialization, or after a failed
 * initialization, returns FW_STATUS_ERROR without modifying @c *now_ms.
 */
typedef struct OS_Time_Ops_t OS_Time_Ops_t;

struct OS_Time_Ops_t
{
	FW_Status_t (*init)(void *context); /**< Initialize source; task context only. */
	FW_Status_t (*get_ms)(void *context, uint32_t *now_ms); /**< Read monotonic ms; task/ISR-safe. */
};

/*
 * @OS_TIME_HANDLE_T
 * { ops, context } handle bound once at the composition root before
 * initialization. The handle and the backend context are caller-owned and must
 * outlive every use; the handle is never rebound while live.
 */
typedef struct
{
	const OS_Time_Ops_t *ops; /**< Backend ops table; immutable after binding. */
	void *context; /**< Backend-private state; opaque to callers. */
} OS_Time_Handle_t;

/**
 * @brief Initialize the OS Time backend and establish the millisecond origin.
 *
 * Dispatches to handle->ops->init(handle->context). Must be called from task
 * context once during ordered initialization, after platform clock
 * initialization and OS lifecycle preparation and before any OS_Time_GetMs()
 * use.
 *
 * @param[in,out] handle Bound OS Time handle; must not be NULL.
 *
 * @return FW_STATUS_OK on success; the time origin is 0.
 * @retval FW_STATUS_INVALID_PARAM if @p handle or its ops table is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the init op entry is NULL.
 * @retval FW_STATUS_BUSY if the backend is already active (re-initialization
 *         semantics are documented per backend; the active source is kept).
 * @retval FW_STATUS_ERROR if backend initialization fails or the time source
 *         is unsupported; the backend rolls back to its uninitialized state.
 * @retval Other backend status otherwise, returned unchanged.
 *
 * @note Task context only. Not ISR-safe. Do not call concurrently with
 *       OS_Time_GetMs() from another context.
 * @note The handle and backend context are caller-owned and must outlive all
 *       uses. A failed initialization must not leave the handle initialized.
 */
static inline FW_Status_t OS_Time_Init(OS_Time_Handle_t *handle)
{
	if ((handle == NULL) || (handle->ops == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->init == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->init(handle->context);
}

/**
 * @brief Read the monotonic millisecond time since successful initialization.
 *
 * Dispatches to handle->ops->get_ms(handle->context, now_ms). The backend
 * returns 1 ms units with origin 0 at successful initialization, monotonic
 * modulo 2^32 ms (0xFFFFFFFF wraps to 0 after about 49.7 days). Callers
 * compare timestamps with FW_TimeElapsedMs()/FW_TimeReached() and follow the
 * timeout convention: 0 is a non-blocking check-once deadline, FW_WAIT_FOREVER
 * waits indefinitely, and finite timeouts are below UINT32_MAX.
 *
 * @param[in,out] handle Bound OS Time handle; must not be NULL.
 * @param[out]    now_ms Filled with the current time in milliseconds; written
 *                       only when the return status is FW_STATUS_OK.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, or @p now_ms is
 *         NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the get_ms op entry is NULL.
 * @retval FW_STATUS_ERROR if the backend has not been initialized successfully
 *         or its time source is unavailable; @p now_ms is not modified.
 * @retval Other backend status otherwise, returned unchanged; @p now_ms is
 *         not modified on failure.
 *
 * @note Task- and ISR-safe, non-blocking, and read-reentrant. The backend may
 *       briefly mask interrupts to snapshot its time source.
 * @note @p now_ms is written only on success; failure leaves it unchanged.
 */
static inline FW_Status_t OS_Time_GetMs(OS_Time_Handle_t *handle, uint32_t *now_ms)
{
	if ((handle == NULL) || (handle->ops == NULL) || (now_ms == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->get_ms == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->get_ms(handle->context, now_ms);
}

#endif /* OS_TIME_H */
