/**
 * @file    test_common.c
 * @brief   Host tests for Common status, types, compiler helpers, and assertion hook.
 * @ingroup tests_unit
 */

#include "common/common_assert.h"
#include "common/common_compiler.h"
#include "common/common_status.h"
#include "common/common_types.h"

FW_STATIC_ASSERT(sizeof(uint32_t) == 4U, "uint32_t must be 4 bytes");
FW_STATIC_ASSERT(sizeof(uint16_t) == 2U, "uint16_t must be 2 bytes");

static uint32_t panic_calls = 0U;
static const char *panic_file = NULL;
static uint32_t panic_line = 0U;

void FW_Panic(const char *file, uint32_t line)
{
	panic_calls++;
	panic_file = file;
	panic_line = line;
}

int main(void)
{
	bool is_ready = true;

	if ((FW_STATUS_OK != 0) || (FW_STATUS_ERROR != 1) || (FW_STATUS_INVALID_PARAM != 2) ||
		(FW_STATUS_NOT_SUPPORTED != 3) || (FW_STATUS_BUSY != 4) || (FW_STATUS_TIMEOUT != 5))
	{
		return 1;
	}

	if (!is_ready || (sizeof(uint8_t) != 1U) || (sizeof(uint32_t) != 4U))
	{
		return 2;
	}

	FW_ASSERT(true);
	if (panic_calls != 0U)
	{
		return 3;
	}

	FW_ASSERT(false);
	if (panic_calls != 1U)
	{
		return 4;
	}

	if ((panic_file == NULL) || (panic_line == 0U))
	{
		return 5;
	}

	return 0;
}
