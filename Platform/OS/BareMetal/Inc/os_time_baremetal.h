/**
 * @file    os_time_baremetal.h
 * @brief   Bare-metal OS Time adapter injected source contract and ops table.
 * @ingroup platform_os_baremetal
 *
 * Defines the minimal adapter contract between the generic bare-metal OS Time
 * backend and an injected platform time source (D-040, D-041). The composition
 * root binds a caller-owned OS_BareMetal_Time_Context_t and OS_Time_Handle_t
 * pair before OS_Time_Init(); source activation happens only through the
 * adapter init op.
 *
 * This header includes only Common types. It has no Hardware HAL, MCU,
 * register, RTOS, or SDK dependency; platform providers include it directly
 * for the injected source callback contract.
 */

#ifndef OS_TIME_BAREMETAL_H
#define OS_TIME_BAREMETAL_H

#include "common/common_status.h"
#include "common/common_types.h"

/*
 * Forward declaration of the OS Interface Time ops structure from
 * Framework/Inc/os/os_time.h. Keeping the tag opaque here lets platform
 * providers include this injected contract without pulling the public OS
 * Interface header into platform code.
 */
struct OS_Time_Ops_t;

/*
 * @OS_BAREMETAL_TIME_SOURCE_OPS_T
 * Injected platform time source callbacks.
 *
 * init: task context only. Initializes or activates the source and resets its
 * time origin to 0. On failure the source leaves itself uninitialized and safe
 * to retry.
 * get_ms: task- and ISR-safe, non-blocking, read-reentrant. Returns 1 ms units
 * wrapping modulo 2^32 and writes @c *now_ms only on FW_STATUS_OK.
 */
typedef struct
{
	FW_Status_t (*init)(void *context); /**< Initialize the source; task context only. */
	FW_Status_t (*get_ms)(void *context, uint32_t *now_ms); /**< Read monotonic ms; task/ISR-safe. */
} OS_BareMetal_Time_Source_Ops_t;

/*
 * @OS_BAREMETAL_TIME_CONTEXT_T
 * Caller-owned context for the generic bare-metal OS Time adapter.
 *
 * source_ops and source_context are bound by the composition root before
 * initialization and must stay valid for the context lifetime; the handle and
 * context must outlive every use. is_initialized is maintained by the adapter
 * init op and must not be modified by callers. Storage is static or
 * caller-owned; no dynamic allocation is performed.
 */
typedef struct
{
	const OS_BareMetal_Time_Source_Ops_t *source_ops; /**< Injected source callbacks; bound before init. */
	void *source_context; /**< Caller-owned non-NULL source context forwarded to the callbacks. */
	bool is_initialized; /**< True after a successful adapter init; false otherwise. */
	uint8_t reserved[3]; /**< Explicit alignment padding. */
} OS_BareMetal_Time_Context_t;

/*
 * @OS_BAREMETAL_TIME_OPS
 * Exported const OS Time ops table implemented by the generic bare-metal
 * adapter. Bind it in an OS_Time_Handle_t with a caller-owned
 * OS_BareMetal_Time_Context_t at the composition root.
 */
extern const struct OS_Time_Ops_t OS_BareMetal_Time_Ops;

#endif /* OS_TIME_BAREMETAL_H */
