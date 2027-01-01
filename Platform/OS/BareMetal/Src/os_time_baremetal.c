/**
 * @file    os_time_baremetal.c
 * @brief   Generic bare-metal OS Time adapter implementation.
 * @ingroup platform_os_baremetal
 *
 * Implements OS_Time_Ops_t on top of an injected platform time source. The
 * adapter owns only validation, initialization state, and status/output rules;
 * units, origin resets, and monotonic reads come from the injected source.
 */

#include "os_time_baremetal.h"

#include <stddef.h>

#include "common/common_status.h"
#include "common/common_types.h"

#include "os/os_time.h"

/* @brief Validates the adapter context and injected source callbacks for init. */
static FW_Status_t os_baremetal_time_validate_source(const OS_BareMetal_Time_Context_t *ctx)
{
	if (ctx == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if ((ctx->source_ops == NULL) || (ctx->source_context == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if ((ctx->source_ops->init == NULL) || (ctx->source_ops->get_ms == NULL))
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return FW_STATUS_OK;
}

/* @brief Adapter init op: validates the source, initializes it once, and tracks state. */
static FW_Status_t os_baremetal_time_op_init(void *context)
{
	OS_BareMetal_Time_Context_t *ctx = (OS_BareMetal_Time_Context_t *)context;
	FW_Status_t status;

	status = os_baremetal_time_validate_source(ctx);
	if (status != FW_STATUS_OK)
	{
		return status;
	}

	if (ctx->is_initialized)
	{
		return FW_STATUS_BUSY;
	}

	status = ctx->source_ops->init(ctx->source_context);
	if (status != FW_STATUS_OK)
	{
		// Source failed; keep the adapter uninitialized so a retry is safe.
		return status;
	}

	ctx->is_initialized = true;
	return FW_STATUS_OK;
}

/* @brief Adapter get_ms op: requires initialized state, stages output, and propagates source status. */
static FW_Status_t os_baremetal_time_op_get_ms(void *context, uint32_t *now_ms)
{
	OS_BareMetal_Time_Context_t *ctx = (OS_BareMetal_Time_Context_t *)context;
	uint32_t value = 0U;
	FW_Status_t status;

	if ((ctx == NULL) || (now_ms == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if ((ctx->source_ops == NULL) || (ctx->source_context == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (ctx->source_ops->get_ms == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	if (!ctx->is_initialized)
	{
		return FW_STATUS_ERROR;
	}

	status = ctx->source_ops->get_ms(ctx->source_context, &value);
	if (status != FW_STATUS_OK)
	{
		// Stage the value locally so a failing source never modifies caller output.
		return status;
	}

	*now_ms = value;
	return FW_STATUS_OK;
}

const OS_Time_Ops_t OS_BareMetal_Time_Ops =
{
	.init = os_baremetal_time_op_init,
	.get_ms = os_baremetal_time_op_get_ms,
};
