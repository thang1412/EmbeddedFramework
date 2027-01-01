/**
 * @file    test_os_time_baremetal.c
 * @brief   Host tests for the generic bare-metal OS Time adapter.
 * @ingroup tests_unit
 *
 * Exercises OS_BareMetal_Time_Ops with a deterministic fake injected source:
 * handle/context validation, missing callback NOT_SUPPORTED, source status
 * propagation, failed-init rollback, active re-init BUSY, before-init ERROR
 * with unchanged output, output written only on success, deterministic time,
 * and per-instance source context isolation.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_types.h"

#include "os/os_time.h"
#include "os_time_baremetal.h"

/*
 * @TEST_SOURCE_CONSTANTS
 * Sentinel output values and deterministic fake time values.
 */

#define TEST_SOURCE_SENTINEL_MS		0xDEADBEEFU
#define TEST_SOURCE_GARBAGE_MS		0x0BADF00DU
#define TEST_SOURCE_ORIGIN_MS		0U
#define TEST_SOURCE_FIRST_MS		500U
#define TEST_SOURCE_WRAP_MS			0xFFFFFFFFU
#define TEST_SOURCE_ALT_MS			0xCAFEBABEU

/*
 * @TEST_SOURCE_T
 * Caller-owned fake injected time source with deterministic controls and
 * observation fields.
 */
typedef struct
{
	uint32_t now_ms; /**< Time returned by get_ms while initialized. */
	bool is_initialized; /**< True after a successful fake source init. */
	FW_Status_t init_status; /**< Status returned by fake source init. */
	FW_Status_t get_ms_status; /**< Status returned by fake source get_ms. */
	bool write_output_on_error; /**< Misbehave by writing output before returning error. */
	uint32_t init_call_count; /**< Number of source init invocations. */
	uint32_t get_ms_call_count; /**< Number of source get_ms invocations. */
	void *last_init_context; /**< Context passed to the last source init. */
	void *last_get_ms_context; /**< Context passed to the last source get_ms. */
	uint32_t *last_get_ms_output; /**< Output pointer passed to the last source get_ms. */
} test_source_t;

/* @brief Fake source init: records the call and establishes origin 0 on success. */
static FW_Status_t test_source_op_init(void *context)
{
	test_source_t *source = (test_source_t *)context;

	if (source == NULL)
	{
		return FW_STATUS_ERROR;
	}

	source->init_call_count++;
	source->last_init_context = context;

	if (source->init_status == FW_STATUS_OK)
	{
		source->is_initialized = true;
		source->now_ms = TEST_SOURCE_ORIGIN_MS;
	}
	else
	{
		source->is_initialized = false;
	}

	return source->init_status;
}

/* @brief Fake source get_ms: records the call, propagates status, and writes output only on success. */
static FW_Status_t test_source_op_get_ms(void *context, uint32_t *now_ms)
{
	test_source_t *source = (test_source_t *)context;

	if (source == NULL)
	{
		return FW_STATUS_ERROR;
	}

	source->get_ms_call_count++;
	source->last_get_ms_context = context;
	source->last_get_ms_output = now_ms;

	if (source->get_ms_status != FW_STATUS_OK)
	{
		if (source->write_output_on_error && (now_ms != NULL))
		{
			*now_ms = TEST_SOURCE_GARBAGE_MS;
		}
		return source->get_ms_status;
	}

	if (now_ms == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!source->is_initialized)
	{
		return FW_STATUS_ERROR;
	}

	*now_ms = source->now_ms;
	return FW_STATUS_OK;
}

static const OS_BareMetal_Time_Source_Ops_t sValidSourceOps =
{
	.init = test_source_op_init,
	.get_ms = test_source_op_get_ms,
};

static const OS_BareMetal_Time_Source_Ops_t sNullInitSourceOps =
{
	.init = NULL,
	.get_ms = test_source_op_get_ms,
};

static const OS_BareMetal_Time_Source_Ops_t sNullGetMsSourceOps =
{
	.init = test_source_op_init,
	.get_ms = NULL,
};

/* @brief Restores the fake source to its default deterministic state. */
static void test_source_reset(test_source_t *source)
{
	source->now_ms = 0U;
	source->is_initialized = false;
	source->init_status = FW_STATUS_OK;
	source->get_ms_status = FW_STATUS_OK;
	source->write_output_on_error = false;
	source->init_call_count = 0U;
	source->get_ms_call_count = 0U;
	source->last_init_context = NULL;
	source->last_get_ms_context = NULL;
	source->last_get_ms_output = NULL;
}

/* @brief Binds an adapter context and OS Time handle to an injected source ops table. */
static void test_bind(OS_BareMetal_Time_Context_t *adapter,
	OS_Time_Handle_t *handle,
	const OS_BareMetal_Time_Source_Ops_t *source_ops,
	void *source_context)
{
	adapter->source_ops = source_ops;
	adapter->source_context = source_context;
	adapter->is_initialized = false;
	handle->ops = &OS_BareMetal_Time_Ops;
	handle->context = adapter;
}

static int test_dispatch_validation(void)
{
	test_source_t source;
	OS_BareMetal_Time_Context_t adapter;
	OS_Time_Handle_t handle;
	OS_Time_Handle_t null_handle = { NULL, NULL };
	OS_Time_Handle_t null_context_handle = { &OS_BareMetal_Time_Ops, NULL };
	uint32_t now_ms = TEST_SOURCE_SENTINEL_MS;
	FW_Status_t st;

	test_source_reset(&source);
	test_bind(&adapter, &handle, &sValidSourceOps, &source);

	if (OS_Time_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 1;
	}
	if (OS_Time_GetMs(NULL, &now_ms) != FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (OS_Time_Init(&null_handle) != FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	if (OS_Time_GetMs(&null_handle, &now_ms) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}
	if (OS_Time_Init(&null_context_handle) != FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	if (OS_Time_GetMs(&null_context_handle, &now_ms) != FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	if (OS_Time_GetMs(&handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	if (OS_BareMetal_Time_Ops.init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	if (OS_BareMetal_Time_Ops.get_ms(NULL, &now_ms) != FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	if (OS_BareMetal_Time_Ops.get_ms(&adapter, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}

	/* Missing injected source binding is an invalid adapter context. */
	adapter.source_ops = NULL;
	st = OS_Time_Init(&handle);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 11;
	}
	st = OS_Time_GetMs(&handle, &now_ms);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 12;
	}

	/* Missing injected source context is an invalid adapter binding. */
	test_bind(&adapter, &handle, &sValidSourceOps, NULL);
	if (OS_Time_Init(&handle) != FW_STATUS_INVALID_PARAM)
	{
		return 13;
	}
	if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_INVALID_PARAM)
	{
		return 14;
	}

	if (source.init_call_count != 0U)
	{
		return 15;
	}
	if (source.get_ms_call_count != 0U)
	{
		return 16;
	}
	if (now_ms != TEST_SOURCE_SENTINEL_MS)
	{
		return 17;
	}

	return 0;
}

static int test_missing_source_callbacks(void)
{
	test_source_t source;
	OS_BareMetal_Time_Context_t adapter;
	OS_Time_Handle_t handle;
	uint32_t now_ms = TEST_SOURCE_SENTINEL_MS;

	test_source_reset(&source);
	test_bind(&adapter, &handle, &sNullInitSourceOps, &source);
	if (OS_Time_Init(&handle) != FW_STATUS_NOT_SUPPORTED)
	{
		return 1;
	}
	if (source.init_call_count != 0U)
	{
		return 2;
	}
	if (adapter.is_initialized != false)
	{
		return 3;
	}

	test_source_reset(&source);
	test_bind(&adapter, &handle, &sNullGetMsSourceOps, &source);
	if (OS_Time_Init(&handle) != FW_STATUS_NOT_SUPPORTED)
	{
		return 4;
	}
	if (source.init_call_count != 0U)
	{
		return 5;
	}
	if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_NOT_SUPPORTED)
	{
		return 6;
	}
	if (source.get_ms_call_count != 0U)
	{
		return 7;
	}
	if (now_ms != TEST_SOURCE_SENTINEL_MS)
	{
		return 8;
	}

	return 0;
}

static int test_before_init_error(void)
{
	test_source_t source;
	OS_BareMetal_Time_Context_t adapter;
	OS_Time_Handle_t handle;
	uint32_t now_ms = TEST_SOURCE_SENTINEL_MS;

	test_source_reset(&source);
	source.now_ms = 1234U;
	test_bind(&adapter, &handle, &sValidSourceOps, &source);

	if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_ERROR)
	{
		return 1;
	}
	if (now_ms != TEST_SOURCE_SENTINEL_MS)
	{
		return 2;
	}
	if (source.get_ms_call_count != 0U)
	{
		return 3;
	}
	if (source.init_call_count != 0U)
	{
		return 4;
	}

	return 0;
}

static int test_init_failure_propagation_and_rollback(void)
{
	const FW_Status_t statuses[] =
	{
		FW_STATUS_ERROR,
		FW_STATUS_BUSY,
		FW_STATUS_TIMEOUT,
		FW_STATUS_NOT_SUPPORTED,
		FW_STATUS_INVALID_PARAM,
	};
	test_source_t source;
	OS_BareMetal_Time_Context_t adapter;
	OS_Time_Handle_t handle;
	uint32_t now_ms = TEST_SOURCE_SENTINEL_MS;
	size_t i;
	FW_Status_t st;

	for (i = 0U; i < (sizeof(statuses) / sizeof(statuses[0])); i++)
	{
		test_source_reset(&source);
		source.init_status = statuses[i];
		source.now_ms = TEST_SOURCE_FIRST_MS;
		test_bind(&adapter, &handle, &sValidSourceOps, &source);

		st = OS_Time_Init(&handle);
		if (st != statuses[i])
		{
			return 1;
		}
		if (source.init_call_count != 1U)
		{
			return 2;
		}
		if (source.last_init_context != &source)
		{
			return 3;
		}
		if ((source.is_initialized != false) || (adapter.is_initialized != false))
		{
			return 4;
		}

		/* Any failed init leaves the adapter inactive and output untouched. */
		now_ms = TEST_SOURCE_SENTINEL_MS;
		if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_ERROR)
		{
			return 5;
		}
		if (now_ms != TEST_SOURCE_SENTINEL_MS)
		{
			return 6;
		}
		if (source.get_ms_call_count != 0U)
		{
			return 7;
		}
	}

	/* A failed source is safe to retry once it can initialize. */
	test_source_reset(&source);
	test_bind(&adapter, &handle, &sValidSourceOps, &source);
	source.init_status = FW_STATUS_ERROR;
	if (OS_Time_Init(&handle) != FW_STATUS_ERROR)
	{
		return 8;
	}
	source.init_status = FW_STATUS_OK;
	if (OS_Time_Init(&handle) != FW_STATUS_OK)
	{
		return 9;
	}
	if ((adapter.is_initialized != true) || (source.is_initialized != true))
	{
		return 10;
	}
	if (source.init_call_count != 2U)
	{
		return 11;
	}
	now_ms = TEST_SOURCE_SENTINEL_MS;
	if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_OK)
	{
		return 12;
	}
	if (now_ms != TEST_SOURCE_ORIGIN_MS)
	{
		return 13;
	}
	if (source.last_get_ms_context != &source)
	{
		return 14;
	}
	if (source.last_get_ms_output == NULL)
	{
		return 15;
	}

	return 0;
}

static int test_init_reinit_busy_and_time(void)
{
	test_source_t source;
	OS_BareMetal_Time_Context_t adapter;
	OS_Time_Handle_t handle;
	uint32_t now_ms = 0U;

	test_source_reset(&source);
	source.now_ms = 777U;
	test_bind(&adapter, &handle, &sValidSourceOps, &source);

	if (handle.ops != &OS_BareMetal_Time_Ops)
	{
		return 1;
	}
	if (handle.context != &adapter)
	{
		return 2;
	}
	if (OS_Time_Init(&handle) != FW_STATUS_OK)
	{
		return 3;
	}
	if ((adapter.is_initialized != true) || (source.is_initialized != true))
	{
		return 4;
	}
	if (source.init_call_count != 1U)
	{
		return 5;
	}
	if (source.last_init_context != &source)
	{
		return 6;
	}

	/* Source init establishes origin 0. */
	if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_OK)
	{
		return 7;
	}
	if (now_ms != TEST_SOURCE_ORIGIN_MS)
	{
		return 8;
	}

	source.now_ms = TEST_SOURCE_FIRST_MS;
	if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_OK)
	{
		return 9;
	}
	if (now_ms != TEST_SOURCE_FIRST_MS)
	{
		return 10;
	}

	/* Active re-init returns BUSY, keeps state, and does not recall source init. */
	source.now_ms = TEST_SOURCE_WRAP_MS;
	if (OS_Time_Init(&handle) != FW_STATUS_BUSY)
	{
		return 11;
	}
	if (source.init_call_count != 1U)
	{
		return 12;
	}
	if ((adapter.is_initialized != true) || (source.is_initialized != true))
	{
		return 13;
	}
	if (OS_Time_GetMs(&handle, &now_ms) != FW_STATUS_OK)
	{
		return 14;
	}
	if (now_ms != TEST_SOURCE_WRAP_MS)
	{
		return 15;
	}
	if (source.get_ms_call_count != 3U)
	{
		return 16;
	}
	if (source.last_get_ms_context != &source)
	{
		return 17;
	}

	return 0;
}

static int test_get_status_propagation_and_output(void)
{
	const FW_Status_t statuses[] =
	{
		FW_STATUS_ERROR,
		FW_STATUS_BUSY,
		FW_STATUS_TIMEOUT,
		FW_STATUS_NOT_SUPPORTED,
		FW_STATUS_INVALID_PARAM,
	};
	test_source_t source;
	OS_BareMetal_Time_Context_t adapter;
	OS_Time_Handle_t handle;
	uint32_t now_ms;
	size_t i;
	FW_Status_t st;

	test_source_reset(&source);
	test_bind(&adapter, &handle, &sValidSourceOps, &source);
	if (OS_Time_Init(&handle) != FW_STATUS_OK)
	{
		return 1;
	}

	source.write_output_on_error = true;
	for (i = 0U; i < (sizeof(statuses) / sizeof(statuses[0])); i++)
	{
		now_ms = TEST_SOURCE_SENTINEL_MS;
		source.get_ms_status = statuses[i];
		st = OS_Time_GetMs(&handle, &now_ms);
		if (st != statuses[i])
		{
			return 2;
		}
		if (now_ms != TEST_SOURCE_SENTINEL_MS)
		{
			return 3;
		}
		if (source.last_get_ms_context != &source)
		{
			return 4;
		}
		if (source.last_get_ms_output == NULL)
		{
			return 5;
		}
	}

	/* Restore OK: output is written only now and only through the staged value. */
	source.get_ms_status = FW_STATUS_OK;
	source.now_ms = TEST_SOURCE_ALT_MS;
	now_ms = TEST_SOURCE_SENTINEL_MS;
	st = OS_Time_GetMs(&handle, &now_ms);
	if (st != FW_STATUS_OK)
	{
		return 6;
	}
	if (now_ms != TEST_SOURCE_ALT_MS)
	{
		return 7;
	}
	if (source.get_ms_call_count != 6U)
	{
		return 8;
	}

	return 0;
}

static int test_two_instances_context_isolation(void)
{
	test_source_t source_a;
	test_source_t source_b;
	OS_BareMetal_Time_Context_t adapter_a;
	OS_BareMetal_Time_Context_t adapter_b;
	OS_Time_Handle_t handle_a;
	OS_Time_Handle_t handle_b;
	uint32_t now_a = 0U;
	uint32_t now_b = 0U;

	test_source_reset(&source_a);
	test_source_reset(&source_b);
	test_bind(&adapter_a, &handle_a, &sValidSourceOps, &source_a);
	test_bind(&adapter_b, &handle_b, &sValidSourceOps, &source_b);

	if (OS_Time_Init(&handle_a) != FW_STATUS_OK)
	{
		return 1;
	}
	if (OS_Time_Init(&handle_b) != FW_STATUS_OK)
	{
		return 2;
	}

	source_a.now_ms = 100U;
	source_b.now_ms = 200U;
	if (OS_Time_GetMs(&handle_a, &now_a) != FW_STATUS_OK)
	{
		return 3;
	}
	if (source_b.get_ms_call_count != 0U)
	{
		return 4;
	}
	if (OS_Time_GetMs(&handle_b, &now_b) != FW_STATUS_OK)
	{
		return 5;
	}
	if (now_a != 100U)
	{
		return 6;
	}
	if (now_b != 200U)
	{
		return 7;
	}
	if (source_a.last_get_ms_context != &source_a)
	{
		return 8;
	}
	if (source_b.last_get_ms_context != &source_b)
	{
		return 9;
	}
	if ((source_a.get_ms_call_count != 1U) || (source_b.get_ms_call_count != 1U))
	{
		return 10;
	}
	if ((source_a.init_call_count != 1U) || (source_b.init_call_count != 1U))
	{
		return 11;
	}

	return 0;
}

int main(void)
{
	if (test_dispatch_validation() != 0)
	{
		return 1;
	}
	if (test_missing_source_callbacks() != 0)
	{
		return 2;
	}
	if (test_before_init_error() != 0)
	{
		return 3;
	}
	if (test_init_failure_propagation_and_rollback() != 0)
	{
		return 4;
	}
	if (test_init_reinit_busy_and_time() != 0)
	{
		return 5;
	}
	if (test_get_status_propagation_and_output() != 0)
	{
		return 6;
	}
	if (test_two_instances_context_isolation() != 0)
	{
		return 7;
	}

	return 0;
}
