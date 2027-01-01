/**
 * @file    fake_os_time.c
 * @brief   Fake OS Interface Time ops table implementation for host unit tests.
 * @ingroup tests_unit
 */

#include "fake_os_time.h"

#include <stddef.h>

/*
 * @fake_os_time_op_init
 * Records the call, rejects an active re-init with BUSY, and establishes
 * origin 0 only when the configured init status is OK.
 */
static FW_Status_t fake_os_time_op_init(void *context)
{
	fake_os_time_t *fake = (fake_os_time_t *)context;

	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake->init_call_count++;
	fake->last_init_context = context;

	if (fake->is_initialized)
	{
		return FW_STATUS_BUSY;
	}

	if (fake->init_status == FW_STATUS_OK)
	{
		fake->is_initialized = true;
		fake->current_ms = 0U;
	}

	return fake->init_status;
}

/*
 * @fake_os_time_op_get_ms
 * Records the call, requires initialization, propagates the configured status,
 * and writes output only on FW_STATUS_OK.
 */
static FW_Status_t fake_os_time_op_get_ms(void *context, uint32_t *now_ms)
{
	fake_os_time_t *fake = (fake_os_time_t *)context;

	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake->get_ms_call_count++;
	fake->last_get_ms_context = context;
	fake->last_get_ms_output = now_ms;

	if (now_ms == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (!fake->is_initialized)
	{
		return FW_STATUS_ERROR;
	}

	if (fake->get_ms_status != FW_STATUS_OK)
	{
		return fake->get_ms_status;
	}

	*now_ms = fake->current_ms;
	return FW_STATUS_OK;
}

const OS_Time_Ops_t OS_Fake_Time_Ops =
{
	.init = fake_os_time_op_init,
	.get_ms = fake_os_time_op_get_ms,
};

/*
 * @fake_os_time_reset_state
 * Restores every fake field to its default and binds the embedded handle.
 */
static void fake_os_time_reset_state(fake_os_time_t *fake)
{
	fake->handle.ops = &OS_Fake_Time_Ops;
	fake->handle.context = fake;
	fake->current_ms = 0U;
	fake->is_initialized = false;
	fake->init_status = FW_STATUS_OK;
	fake->get_ms_status = FW_STATUS_OK;
	fake->init_call_count = 0U;
	fake->get_ms_call_count = 0U;
	fake->last_init_context = NULL;
	fake->last_get_ms_context = NULL;
	fake->last_get_ms_output = NULL;
}

FW_Status_t fake_os_time_init(fake_os_time_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake_os_time_reset_state(fake);
	return FW_STATUS_OK;
}

FW_Status_t fake_os_time_reset(fake_os_time_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake_os_time_reset_state(fake);
	return FW_STATUS_OK;
}

FW_Status_t fake_os_time_get_handle(const fake_os_time_t *fake, OS_Time_Handle_t *handle)
{
	if ((fake == NULL) || (handle == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*handle = fake->handle;
	return FW_STATUS_OK;
}

FW_Status_t fake_os_time_set_ms(fake_os_time_t *fake, uint32_t now_ms)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake->current_ms = now_ms;
	return FW_STATUS_OK;
}

FW_Status_t fake_os_time_advance_ms(fake_os_time_t *fake, uint32_t delta_ms)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake->current_ms = (uint32_t)(fake->current_ms + delta_ms);
	return FW_STATUS_OK;
}
