/**
 * @file    test_os_time.c
 * @brief   Host unit tests for the portable OS Interface Time contract.
 * @ingroup tests_unit
 *
 * Exercises the inline dispatch helpers in os_time.h against the fake OS Time
 * ops table: validation, NOT_SUPPORTED for missing ops, status propagation,
 * output-only-on-success, origin/re-init semantics, deterministic monotonic
 * progression, 0xFFFFFFFF -> 0 wrap, and per-instance context isolation.
 */

#include "common/common_status.h"
#include "common/common_types.h"

#include "os/os_time.h"

#include "fake_os_time.h"

static FW_Status_t alt_init_ok(void *context)
{
	(void)context;
	return FW_STATUS_OK;
}

static FW_Status_t alt_get_ms_ok(void *context, uint32_t *now_ms)
{
	(void)context;
	if (now_ms != NULL)
	{
		*now_ms = 42U;
	}
	return FW_STATUS_OK;
}

static const OS_Time_Ops_t sTimeOpsNullInit =
{
	.init = NULL,
	.get_ms = alt_get_ms_ok,
};

static const OS_Time_Ops_t sTimeOpsNullGetMs =
{
	.init = alt_init_ok,
	.get_ms = NULL,
};

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

static int check_read_ms(fake_os_time_t *fake, OS_Time_Handle_t *handle, uint32_t expected_ms)
{
	uint32_t now_ms = 0U;
	FW_Status_t st;

	st = OS_Time_GetMs(handle, &now_ms);
	if (st != FW_STATUS_OK)
	{
		return report_fail("read ok");
	}
	if (now_ms != expected_ms)
	{
		return report_fail("read value");
	}
	if (fake->last_get_ms_context != fake)
	{
		return report_fail("read context");
	}
	if (fake->last_get_ms_output != &now_ms)
	{
		return report_fail("read output pointer");
	}

	return 0;
}

static int test_dispatch_validation(void)
{
	fake_os_time_t fake;
	OS_Time_Handle_t handle;
	OS_Time_Handle_t null_handle = { NULL, NULL };
	uint32_t now_ms = 0x12345678U;
	FW_Status_t st;

	if (fake_os_time_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init");
	}
	if (fake_os_time_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_get_handle");
	}

	st = OS_Time_Init(NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null handle");
	}

	st = OS_Time_GetMs(NULL, &now_ms);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("get null handle");
	}

	st = OS_Time_Init(&null_handle);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null ops");
	}

	st = OS_Time_GetMs(&null_handle, &now_ms);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("get null ops");
	}

	st = OS_Time_GetMs(&handle, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("get null output");
	}

	if (now_ms != 0x12345678U)
	{
		return report_fail("validation modified output");
	}
	if (fake.init_call_count != 0U)
	{
		return report_fail("validation called init backend");
	}
	if (fake.get_ms_call_count != 0U)
	{
		return report_fail("validation called get backend");
	}

	return 0;
}

static int test_not_supported_null_ops(void)
{
	fake_os_time_t fake;
	OS_Time_Handle_t handle;
	uint32_t now_ms = 0xAAAAAAAAU;
	FW_Status_t st;

	if (fake_os_time_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init");
	}

	handle.ops = &sTimeOpsNullInit;
	handle.context = &fake;
	st = OS_Time_Init(&handle);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("init null op");
	}
	if (fake.init_call_count != 0U)
	{
		return report_fail("init null op called backend");
	}

	handle.ops = &sTimeOpsNullGetMs;
	handle.context = &fake;
	st = OS_Time_GetMs(&handle, &now_ms);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("get null op");
	}
	if (now_ms != 0xAAAAAAAAU)
	{
		return report_fail("get null op modified output");
	}
	if (fake.get_ms_call_count != 0U)
	{
		return report_fail("get null op called backend");
	}

	return 0;
}

static int test_before_init_and_failed_init(void)
{
	fake_os_time_t fake;
	OS_Time_Handle_t handle;
	uint32_t now_ms = 0xDEADBEEFU;
	FW_Status_t st;

	if (fake_os_time_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init");
	}
	if (fake_os_time_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_get_handle");
	}

	/* Before init: ERROR and output unchanged, even with another status set. */
	fake.get_ms_status = FW_STATUS_BUSY;
	st = OS_Time_GetMs(&handle, &now_ms);
	if (st != FW_STATUS_ERROR)
	{
		return report_fail("get before init");
	}
	if (now_ms != 0xDEADBEEFU)
	{
		return report_fail("before init modified output");
	}
	if (fake.get_ms_call_count != 1U)
	{
		return report_fail("before init call count");
	}
	if (fake.last_get_ms_context != &fake)
	{
		return report_fail("before init context");
	}
	if (fake.last_get_ms_output != &now_ms)
	{
		return report_fail("before init output pointer");
	}

	/* Failed init propagates its status and leaves the backend inactive. */
	fake.get_ms_status = FW_STATUS_OK;
	fake.init_status = FW_STATUS_ERROR;
	st = OS_Time_Init(&handle);
	if (st != FW_STATUS_ERROR)
	{
		return report_fail("failed init propagate error");
	}
	if (fake.is_initialized != false)
	{
		return report_fail("failed init marked initialized");
	}
	if (fake.init_call_count != 1U)
	{
		return report_fail("failed init call count");
	}
	if (fake.last_init_context != &fake)
	{
		return report_fail("failed init context");
	}

	/* A failed init still rejects get_ms with ERROR and unchanged output. */
	now_ms = 0xDEADBEEFU;
	st = OS_Time_GetMs(&handle, &now_ms);
	if (st != FW_STATUS_ERROR)
	{
		return report_fail("get after failed init");
	}
	if (now_ms != 0xDEADBEEFU)
	{
		return report_fail("failed init get modified output");
	}

	/* Another init failure status propagates unchanged. */
	fake.init_status = FW_STATUS_NOT_SUPPORTED;
	st = OS_Time_Init(&handle);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("failed init propagate not supported");
	}
	if (fake.is_initialized != false)
	{
		return report_fail("failed init not supported marked initialized");
	}

	return 0;
}

static int test_init_reinit_and_origin(void)
{
	fake_os_time_t fake;
	OS_Time_Handle_t handle;
	FW_Status_t st;

	if (fake_os_time_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init");
	}
	if (fake_os_time_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_get_handle");
	}
	if (handle.ops != &OS_Fake_Time_Ops)
	{
		return report_fail("handle ops binding");
	}
	if (handle.context != &fake)
	{
		return report_fail("handle context binding");
	}

	if (fake_os_time_set_ms(&fake, 777U) != FW_STATUS_OK)
	{
		return report_fail("set ms before init");
	}

	st = OS_Time_Init(&handle);
	if (st != FW_STATUS_OK)
	{
		return report_fail("init ok");
	}
	if (fake.is_initialized != true)
	{
		return report_fail("init state");
	}
	if (fake.init_call_count != 1U)
	{
		return report_fail("init call count");
	}
	if (fake.last_init_context != &fake)
	{
		return report_fail("init context");
	}
	if (check_read_ms(&fake, &handle, 0U) != 0)
	{
		return report_fail("origin zero");
	}

	if (fake_os_time_advance_ms(&fake, 500U) != FW_STATUS_OK)
	{
		return report_fail("advance 500");
	}
	if (check_read_ms(&fake, &handle, 500U) != 0)
	{
		return report_fail("read after advance");
	}

	/* Active re-init returns BUSY and keeps the active origin and time. */
	st = OS_Time_Init(&handle);
	if (st != FW_STATUS_BUSY)
	{
		return report_fail("active re-init busy");
	}
	if (fake.is_initialized != true)
	{
		return report_fail("active re-init state");
	}
	if (fake.init_call_count != 2U)
	{
		return report_fail("active re-init call count");
	}
	if (check_read_ms(&fake, &handle, 500U) != 0)
	{
		return report_fail("active re-init preserved time");
	}

	return 0;
}

static int test_get_status_propagation_and_output_unchanged(void)
{
	fake_os_time_t fake;
	OS_Time_Handle_t handle;
	const FW_Status_t statuses[] =
	{
		FW_STATUS_ERROR,
		FW_STATUS_BUSY,
		FW_STATUS_TIMEOUT,
		FW_STATUS_NOT_SUPPORTED,
		FW_STATUS_INVALID_PARAM,
	};
	uint32_t now_ms;
	size_t i;
	FW_Status_t st;

	if (fake_os_time_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init");
	}
	if (fake_os_time_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_get_handle");
	}
	if (OS_Time_Init(&handle) != FW_STATUS_OK)
	{
		return report_fail("init ok");
	}
	if (fake_os_time_set_ms(&fake, 0xCAFEBABEU) != FW_STATUS_OK)
	{
		return report_fail("set ms");
	}

	for (i = 0U; i < (sizeof(statuses) / sizeof(statuses[0])); i++)
	{
		now_ms = 0x0BADF00DU;
		fake.get_ms_status = statuses[i];
		st = OS_Time_GetMs(&handle, &now_ms);
		if (st != statuses[i])
		{
			return report_fail("get status propagation");
		}
		if (now_ms != 0x0BADF00DU)
		{
			return report_fail("get failure modified output");
		}
	}

	if (fake.get_ms_call_count != (uint32_t)(sizeof(statuses) / sizeof(statuses[0])))
	{
		return report_fail("get status call count");
	}

	/* Restore OK: output is written only now. */
	fake.get_ms_status = FW_STATUS_OK;
	now_ms = 0U;
	st = OS_Time_GetMs(&handle, &now_ms);
	if (st != FW_STATUS_OK)
	{
		return report_fail("get ok after errors");
	}
	if (now_ms != 0xCAFEBABEU)
	{
		return report_fail("get ok value");
	}
	if (fake.get_ms_call_count != 6U)
	{
		return report_fail("get ok call count");
	}

	return 0;
}

static int test_monotonic_progression_and_wrap(void)
{
	fake_os_time_t fake;
	OS_Time_Handle_t handle;

	if (fake_os_time_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init");
	}
	if (fake_os_time_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_get_handle");
	}
	if (OS_Time_Init(&handle) != FW_STATUS_OK)
	{
		return report_fail("init ok");
	}

	if (check_read_ms(&fake, &handle, 0U) != 0)
	{
		return report_fail("read 0");
	}

	if (fake_os_time_advance_ms(&fake, 1U) != FW_STATUS_OK)
	{
		return report_fail("advance 1");
	}
	if (check_read_ms(&fake, &handle, 1U) != 0)
	{
		return report_fail("read 1");
	}

	if (fake_os_time_advance_ms(&fake, 999U) != FW_STATUS_OK)
	{
		return report_fail("advance 999");
	}
	if (check_read_ms(&fake, &handle, 1000U) != 0)
	{
		return report_fail("read 1000");
	}

	/* Zero delta keeps time deterministic and unchanged. */
	if (fake_os_time_advance_ms(&fake, 0U) != FW_STATUS_OK)
	{
		return report_fail("advance 0");
	}
	if (check_read_ms(&fake, &handle, 1000U) != 0)
	{
		return report_fail("read unchanged");
	}

	/* Cross the 0xFFFFFFFF -> 0 wrap in single-millisecond steps. */
	if (fake_os_time_set_ms(&fake, 0xFFFFFFFEU) != FW_STATUS_OK)
	{
		return report_fail("set 0xFFFFFFFE");
	}
	if (check_read_ms(&fake, &handle, 0xFFFFFFFEU) != 0)
	{
		return report_fail("read 0xFFFFFFFE");
	}

	if (fake_os_time_advance_ms(&fake, 1U) != FW_STATUS_OK)
	{
		return report_fail("advance to max");
	}
	if (check_read_ms(&fake, &handle, 0xFFFFFFFFU) != 0)
	{
		return report_fail("read 0xFFFFFFFF");
	}

	if (fake_os_time_advance_ms(&fake, 1U) != FW_STATUS_OK)
	{
		return report_fail("advance across wrap");
	}
	if (check_read_ms(&fake, &handle, 0U) != 0)
	{
		return report_fail("read wrapped 0");
	}

	if (fake_os_time_advance_ms(&fake, 5U) != FW_STATUS_OK)
	{
		return report_fail("advance after wrap");
	}
	if (check_read_ms(&fake, &handle, 5U) != 0)
	{
		return report_fail("read 5 after wrap");
	}

	if (fake_os_time_set_ms(&fake, 0xFFFFFFFFU) != FW_STATUS_OK)
	{
		return report_fail("set 0xFFFFFFFF");
	}
	if (fake_os_time_advance_ms(&fake, 1U) != FW_STATUS_OK)
	{
		return report_fail("advance max by 1");
	}
	if (check_read_ms(&fake, &handle, 0U) != 0)
	{
		return report_fail("read max wrap 0");
	}

	if (fake.get_ms_call_count != 9U)
	{
		return report_fail("progression call count");
	}

	return 0;
}

static int test_context_isolation_two_instances(void)
{
	fake_os_time_t fake_a;
	fake_os_time_t fake_b;
	OS_Time_Handle_t handle_a;
	OS_Time_Handle_t handle_b;

	if (fake_os_time_init(&fake_a) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init a");
	}
	if (fake_os_time_init(&fake_b) != FW_STATUS_OK)
	{
		return report_fail("fake_os_time_init b");
	}
	if (fake_os_time_get_handle(&fake_a, &handle_a) != FW_STATUS_OK)
	{
		return report_fail("get handle a");
	}
	if (fake_os_time_get_handle(&fake_b, &handle_b) != FW_STATUS_OK)
	{
		return report_fail("get handle b");
	}
	if (OS_Time_Init(&handle_a) != FW_STATUS_OK)
	{
		return report_fail("init a");
	}
	if (OS_Time_Init(&handle_b) != FW_STATUS_OK)
	{
		return report_fail("init b");
	}

	if (fake_os_time_set_ms(&fake_a, 100U) != FW_STATUS_OK)
	{
		return report_fail("set a");
	}
	if (fake_os_time_set_ms(&fake_b, 200U) != FW_STATUS_OK)
	{
		return report_fail("set b");
	}

	if (check_read_ms(&fake_a, &handle_a, 100U) != 0)
	{
		return report_fail("read a");
	}
	if (fake_b.get_ms_call_count != 0U)
	{
		return report_fail("b called during read a");
	}

	if (check_read_ms(&fake_b, &handle_b, 200U) != 0)
	{
		return report_fail("read b");
	}

	if (fake_a.get_ms_call_count != 1U)
	{
		return report_fail("a read call count");
	}
	if (fake_b.get_ms_call_count != 1U)
	{
		return report_fail("b read call count");
	}
	if (fake_b.last_get_ms_context != &fake_b)
	{
		return report_fail("b context");
	}

	return 0;
}

int main(void)
{
	if (test_dispatch_validation() != 0)
	{
		return 1;
	}
	if (test_not_supported_null_ops() != 0)
	{
		return 2;
	}
	if (test_before_init_and_failed_init() != 0)
	{
		return 3;
	}
	if (test_init_reinit_and_origin() != 0)
	{
		return 4;
	}
	if (test_get_status_propagation_and_output_unchanged() != 0)
	{
		return 5;
	}
	if (test_monotonic_progression_and_wrap() != 0)
	{
		return 6;
	}
	if (test_context_isolation_two_instances() != 0)
	{
		return 7;
	}

	return 0;
}
