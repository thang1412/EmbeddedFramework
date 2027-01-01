/**
 * @file    test_os_time_contract.c
 * @brief   Shared OS Interface Time contract tests for host-runnable backends.
 * @ingroup tests_contract
 *
 * Runs the same contract suite against two backend implementations:
 * - a deterministic fake OS Time ops table bound directly to a fake context;
 * - the generic bare-metal adapter (OS_BareMetal_Time_Ops) with an injected
 *   fake time source.
 *
 * The suite checks dispatch validation, NULL context/output, missing ops,
 * before-init ERROR with unchanged output, initialization origin 0, active
 * re-init BUSY, monotonic/wrap/timeout semantics, failure propagation with
 * unchanged output, failed-init rollback/retry, and per-instance isolation.
 * Capability-bit versus ops verification arrives with the OS capability
 * module (D-040/D-044); this suite currently checks the Time ops contract.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"

#include "os/os_time.h"
#include "os_time_baremetal.h"

/*
 * @TEST_CONTRACT_CONSTANTS
 * Sentinels, deterministic time values, and wrap test values.
 */

#define TEST_CONTRACT_SENTINEL_MS		0xDEADBEEFU
#define TEST_CONTRACT_GARBAGE_MS		0x0BADF00DU
#define TEST_CONTRACT_FIRST_MS			500U
#define TEST_CONTRACT_WRAP_MS			0xFFFFFFFFU
#define TEST_CONTRACT_START_MS			0xFFFFFF00U
#define TEST_CONTRACT_END_MS			0x00000100U
#define TEST_CONTRACT_TIMEOUT_MS		0x0200U

/*
 * @contract_time_source_t
 * Caller-owned controllable time source used directly as the fake backend
 * context or as the injected source behind the bare-metal adapter.
 */
typedef struct
{
	uint32_t now_ms; /**< Value returned by a successful read. */
	bool is_initialized; /**< True after a successful init. */
	FW_Status_t init_status; /**< Status returned by init while inactive. */
	FW_Status_t get_status; /**< Status returned by get_ms. */
	uint32_t init_calls; /**< Number of init invocations. */
	uint32_t get_calls; /**< Number of get_ms invocations. */
} contract_time_source_t;

/*
 * @contract_fixture_t
 * One bound fixture for a backend kind: source state, optional bare-metal
 * adapter state, and the public OS Time handle under test.
 */
typedef struct
{
	contract_time_source_t		source;
	OS_BareMetal_Time_Context_t	adapter;
	OS_Time_Handle_t			handle;
} contract_fixture_t;

/* @brief Fake source init: rejects active re-init and establishes origin 0 on success. */
static FW_Status_t contract_source_init(void *context)
{
	contract_time_source_t *source = (contract_time_source_t *)context;

	if (source == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (source->is_initialized)
	{
		return FW_STATUS_BUSY;
	}

	source->init_calls++;
	if (source->init_status != FW_STATUS_OK)
	{
		source->is_initialized = false;
		return source->init_status;
	}

	source->is_initialized = true;
	source->now_ms = 0U;
	return FW_STATUS_OK;
}

/* @brief Fake source read: requires init, propagates status, and writes output only on success. */
static FW_Status_t contract_source_get_ms(void *context, uint32_t *now_ms)
{
	contract_time_source_t *source = (contract_time_source_t *)context;

	if (source == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	source->get_calls++;
	if (now_ms == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!source->is_initialized)
	{
		return FW_STATUS_ERROR;
	}
	if (source->get_status != FW_STATUS_OK)
	{
		return source->get_status;
	}

	*now_ms = source->now_ms;
	return FW_STATUS_OK;
}

static const OS_Time_Ops_t sFakeTimeOps =
{
	.init = contract_source_init,
	.get_ms = contract_source_get_ms,
};

static const OS_BareMetal_Time_Source_Ops_t sInjectedSourceOps =
{
	.init = contract_source_init,
	.get_ms = contract_source_get_ms,
};

static const OS_Time_Ops_t sNullInitOps =
{
	.init = NULL,
	.get_ms = contract_source_get_ms,
};

static const OS_Time_Ops_t sNullGetOps =
{
	.init = contract_source_init,
	.get_ms = NULL,
};

/* @brief Resets the fixture for one backend kind: direct fake ops or bare-metal adapter. */
static void contract_fixture_reset(contract_fixture_t *fixture, bool use_baremetal)
{
	fixture->source.now_ms = TEST_CONTRACT_GARBAGE_MS;
	fixture->source.is_initialized = false;
	fixture->source.init_status = FW_STATUS_OK;
	fixture->source.get_status = FW_STATUS_OK;
	fixture->source.init_calls = 0U;
	fixture->source.get_calls = 0U;

	fixture->adapter.source_ops = NULL;
	fixture->adapter.source_context = NULL;
	fixture->adapter.is_initialized = false;
	fixture->handle.ops = NULL;
	fixture->handle.context = NULL;

	if (use_baremetal)
	{
		fixture->adapter.source_ops = &sInjectedSourceOps;
		fixture->adapter.source_context = &fixture->source;
		fixture->handle.ops = &OS_BareMetal_Time_Ops;
		fixture->handle.context = &fixture->adapter;
	}
	else
	{
		fixture->handle.ops = &sFakeTimeOps;
		fixture->handle.context = &fixture->source;
	}
}

/* @brief Checks dispatch validation, NULL context, and missing-op semantics on any backend. */
static int contract_check_validation(contract_fixture_t *fixture)
{
	OS_Time_Handle_t null_ops = { NULL, NULL };
	OS_Time_Handle_t null_context = { fixture->handle.ops, NULL };
	OS_Time_Handle_t missing_init = { &sNullInitOps, &fixture->source };
	OS_Time_Handle_t missing_get = { &sNullGetOps, &fixture->source };
	uint32_t now_ms = TEST_CONTRACT_SENTINEL_MS;
	FW_Status_t st;

	st = OS_Time_Init(NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 1;
	}
	st = OS_Time_Get(NULL, &now_ms);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	st = OS_Time_Init(&null_ops);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	st = OS_Time_Get(&null_ops, &now_ms);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}
	st = OS_Time_Get(&fixture->handle, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	st = OS_Time_Init(&null_context);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	st = OS_Time_Get(&null_context, &now_ms);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	st = OS_Time_Init(&missing_init);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return 8;
	}
	st = OS_Time_Get(&missing_get, &now_ms);
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return 9;
	}
	if (now_ms != TEST_CONTRACT_SENTINEL_MS)
	{
		return 10;
	}
	if ((fixture->source.init_calls != 0U) || (fixture->source.get_calls != 0U))
	{
		return 11;
	}

	return 0;
}

/* @brief Checks before-init ERROR, origin 0, monotonic/wrap semantics, and active re-init BUSY. */
static int contract_check_lifecycle(contract_fixture_t *fixture)
{
	uint32_t now_ms = TEST_CONTRACT_SENTINEL_MS;
	uint32_t start_ms;
	uint32_t end_ms;
	FW_Status_t st;

	st = OS_Time_Get(&fixture->handle, &now_ms);
	if (st != FW_STATUS_ERROR)
	{
		return 1;
	}
	if (now_ms != TEST_CONTRACT_SENTINEL_MS)
	{
		return 2;
	}

	st = OS_Time_Init(&fixture->handle);
	if (st != FW_STATUS_OK)
	{
		return 3;
	}
	if ((fixture->source.init_calls != 1U) || !fixture->source.is_initialized)
	{
		return 4;
	}

	st = OS_Time_Get(&fixture->handle, &now_ms);
	if (st != FW_STATUS_OK)
	{
		return 5;
	}
	if (now_ms != 0U)
	{
		return 6;
	}

	st = OS_Time_Init(&fixture->handle);
	if (st != FW_STATUS_BUSY)
	{
		return 7;
	}
	if (fixture->source.init_calls != 1U)
	{
		return 8;
	}

	fixture->source.now_ms = TEST_CONTRACT_FIRST_MS;
	st = OS_Time_Get(&fixture->handle, &now_ms);
	if ((st != FW_STATUS_OK) || (now_ms != TEST_CONTRACT_FIRST_MS))
	{
		return 9;
	}

	fixture->source.now_ms = TEST_CONTRACT_WRAP_MS;
	st = OS_Time_Get(&fixture->handle, &now_ms);
	if ((st != FW_STATUS_OK) || (now_ms != TEST_CONTRACT_WRAP_MS))
	{
		return 10;
	}
	start_ms = now_ms;
	fixture->source.now_ms = 1U;
	st = OS_Time_Get(&fixture->handle, &now_ms);
	if ((st != FW_STATUS_OK) || (now_ms != 1U))
	{
		return 11;
	}
	if (FW_TimeElapsedMs(start_ms, now_ms) != 2U)
	{
		return 12;
	}
	fixture->source.now_ms = TEST_CONTRACT_START_MS;
	st = OS_Time_Get(&fixture->handle, &start_ms);
	if (st != FW_STATUS_OK)
	{
		return 13;
	}
	fixture->source.now_ms = TEST_CONTRACT_END_MS;
	st = OS_Time_Get(&fixture->handle, &end_ms);
	if (st != FW_STATUS_OK)
	{
		return 14;
	}
	if (FW_TimeElapsedMs(start_ms, end_ms) != TEST_CONTRACT_TIMEOUT_MS)
	{
		return 15;
	}
	if ((FW_TimeElapsedMs(start_ms, start_ms) != 0U) ||
		!FW_TimeReached(start_ms, end_ms, TEST_CONTRACT_TIMEOUT_MS) ||
		FW_TimeReached(start_ms, end_ms, FW_WAIT_FOREVER))
	{
		return 16;
	}

	/* Failed read propagates status and leaves caller output unchanged. */
	now_ms = TEST_CONTRACT_SENTINEL_MS;
	fixture->source.get_status = FW_STATUS_ERROR;
	st = OS_Time_Get(&fixture->handle, &now_ms);
	if ((st != FW_STATUS_ERROR) || (now_ms != TEST_CONTRACT_SENTINEL_MS))
	{
		return 17;
	}
	fixture->source.get_status = FW_STATUS_OK;
	fixture->source.now_ms = TEST_CONTRACT_FIRST_MS;
	st = OS_Time_Get(&fixture->handle, &now_ms);
	if ((st != FW_STATUS_OK) || (now_ms != TEST_CONTRACT_FIRST_MS))
	{
		return 18;
	}

	return 0;
}

/* @brief Checks failed-init propagation, disabled reads, and a clean retry on a fresh fixture. */
static int contract_check_failed_init(contract_fixture_t *fixture)
{
	uint32_t now_ms = TEST_CONTRACT_SENTINEL_MS;
	FW_Status_t st;

	fixture->source.init_status = FW_STATUS_ERROR;
	st = OS_Time_Init(&fixture->handle);
	if (st != FW_STATUS_ERROR)
	{
		return 1;
	}
	if ((fixture->source.init_calls != 1U) || fixture->source.is_initialized)
	{
		return 2;
	}

	st = OS_Time_Get(&fixture->handle, &now_ms);
	if ((st != FW_STATUS_ERROR) || (now_ms != TEST_CONTRACT_SENTINEL_MS))
	{
		return 3;
	}

	fixture->source.init_status = FW_STATUS_OK;
	st = OS_Time_Init(&fixture->handle);
	if (st != FW_STATUS_OK)
	{
		return 4;
	}
	st = OS_Time_Get(&fixture->handle, &now_ms);
	if ((st != FW_STATUS_OK) || (now_ms != 0U))
	{
		return 5;
	}

	return 0;
}

/* @brief Checks two independently initialized instances keep their own handles and time state. */
static int contract_check_isolation(bool use_baremetal)
{
	contract_fixture_t a;
	contract_fixture_t b;
	uint32_t now_a = 0U;
	uint32_t now_b = 0U;
	FW_Status_t st;

	contract_fixture_reset(&a, use_baremetal);
	contract_fixture_reset(&b, use_baremetal);

	st = OS_Time_Init(&a.handle);
	if (st != FW_STATUS_OK)
	{
		return 1;
	}
	st = OS_Time_Init(&b.handle);
	if (st != FW_STATUS_OK)
	{
		return 2;
	}

	a.source.now_ms = 100U;
	b.source.now_ms = 200U;
	st = OS_Time_Get(&a.handle, &now_a);
	if ((st != FW_STATUS_OK) || (now_a != 100U))
	{
		return 3;
	}
	st = OS_Time_Get(&b.handle, &now_b);
	if ((st != FW_STATUS_OK) || (now_b != 200U))
	{
		return 4;
	}

	st = OS_Time_Init(&a.handle);
	if (st != FW_STATUS_BUSY)
	{
		return 5;
	}
	st = OS_Time_Get(&b.handle, &now_b);
	if ((st != FW_STATUS_OK) || (now_b != 200U))
	{
		return 6;
	}

	return 0;
}

/* @brief Runs the shared contract suite for one backend kind; returns 0 on pass. */
static int contract_run_backend(bool use_baremetal)
{
	contract_fixture_t fixture;
	int result;

	contract_fixture_reset(&fixture, use_baremetal);
	result = contract_check_validation(&fixture);
	if (result != 0)
	{
		return 100 + result;
	}

	contract_fixture_reset(&fixture, use_baremetal);
	result = contract_check_lifecycle(&fixture);
	if (result != 0)
	{
		return 200 + result;
	}

	contract_fixture_reset(&fixture, use_baremetal);
	result = contract_check_failed_init(&fixture);
	if (result != 0)
	{
		return 300 + result;
	}

	result = contract_check_isolation(use_baremetal);
	if (result != 0)
	{
		return 400 + result;
	}

	return 0;
}

int main(void)
{
	int result;

	result = contract_run_backend(false);
	if (result != 0)
	{
		return result;
	}
	result = contract_run_backend(true);
	if (result != 0)
	{
		return result;
	}

	return 0;
}
