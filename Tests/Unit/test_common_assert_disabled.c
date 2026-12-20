/**
 * @file    test_common_assert_disabled.c
 * @brief   Host test for disabled framework assertion behavior.
 * @ingroup tests_unit
 */

#include "common/common_assert.h"
#include "common/common_types.h"

static uint32_t sPanicCalls = 0U;

/* @brief Records a panic call so the disabled assertion path can be checked. */
void FW_Panic(const char *file, uint32_t line)
{
	(void)file;
	(void)line;
	sPanicCalls++;
}

/* @brief Sets the side-effect flag and returns true to prove the condition is skipped. */
static bool mark_evaluated(bool *evaluated)
{
	*evaluated = true;
	return true;
}

int main(void)
{
	bool evaluated = false;

	/* Keep the helper linked while the disabled macro drops the call. */
	(void)mark_evaluated;

	FW_ASSERT(mark_evaluated(&evaluated));

	if (evaluated || (sPanicCalls != 0U))
	{
		return 1;
	}

	return 0;
}
