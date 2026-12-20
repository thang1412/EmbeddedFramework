/**
 * @file    test_common_driver.c
 * @brief   Host tests for STM32F446RE common driver helpers.
 * @ingroup tests_unit
 *
 * Compiles the common driver natively and exercises its pure register
 * helpers with local variables. Hardware-register-only helpers (NVIC,
 * SysTick, RCC reset) are covered by target integration tests.
 */

#include <stdint.h>

#include "stm32f446xx_common_driver.h"

/*
 * SysTick_DelayMs/Us call the RCC driver for HCLK. The host test does not call
 * them, but the linker needs the symbol; return a fixed nominal clock.
 */
uint32_t RCC_GetHCLKValue(void)
{
	return 16000000U;
}

static int fail(const char *what)
{
	(void)what;
	return 1;
}

static int test_version(void)
{
	if (Driver_GetVersion() != (uint32_t)STM32F446XX_DRIVER_VERSION)
	{
		return fail("Driver_GetVersion");
	}
	return 0;
}

static int test_bit_helpers(void)
{
	uint32_t reg = 0U;
	uint32_t mask = 0x15U;

	if (InsertBits(NULL, 1U) != STATUS_INVALID_PARAM)
	{
		return fail("InsertBits null");
	}
	if (ClearBits(NULL, 1U) != STATUS_INVALID_PARAM)
	{
		return fail("ClearBits null");
	}
	if (InsertBits(&reg, mask) != STATUS_OK)
	{
		return fail("InsertBits ok");
	}
	if (reg != mask)
	{
		return fail("InsertBits value");
	}
	if (ClearBits(&reg, 0x05U) != STATUS_OK)
	{
		return fail("ClearBits ok");
	}
	if (reg != 0x10U)
	{
		return fail("ClearBits value");
	}
	return 0;
}

static int test_modify_field(void)
{
	uint32_t reg = 0xA5A5A5A5U;

	if (ModifyField(NULL, 0U, 1U, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("ModifyField null");
	}
	if (ModifyField(&reg, 32U, 1U, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("ModifyField bit_pos 32");
	}
	if (ModifyField(&reg, 30U, 4U, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("ModifyField overflow");
	}
	if (ModifyField(&reg, 0U, 0U, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("ModifyField width 0");
	}
	if (ModifyField(&reg, 0U, 33U, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("ModifyField width 33");
	}
	if (ModifyField(&reg, 4U, 4U, 0x10U) != STATUS_INVALID_PARAM)
	{
		return fail("ModifyField value too wide");
	}
	if (ModifyField(&reg, 0U, 32U, 0x12345678U) != STATUS_OK)
	{
		return fail("ModifyField width 32 ok");
	}
	if (reg != 0x12345678U)
	{
		return fail("ModifyField width 32 value");
	}
	return 0;
}

static int test_flag_helpers(void)
{
	uint32_t sr = 0U;
	Status_t st;

	if (GetFlagStatus(NULL, 1U) != (uint8_t)FLAG_RESET)
	{
		return fail("GetFlag null");
	}
	if (ClearFlag(NULL, 1U) != STATUS_INVALID_PARAM)
	{
		return fail("ClearFlag null");
	}
	if (ClearFlag(&sr, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("ClearFlag zero");
	}
	if (WaitForFlagSet(NULL, 1U, 1U) != STATUS_INVALID_PARAM)
	{
		return fail("WaitSet null");
	}
	if (WaitForFlagSet(&sr, 0U, 1U) != STATUS_INVALID_PARAM)
	{
		return fail("WaitSet zero mask");
	}
	if (WaitForFlagSet(&sr, 1U, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("WaitSet zero timeout");
	}
	if (WaitForFlagReset(&sr, 1U, 0U) != STATUS_INVALID_PARAM)
	{
		return fail("WaitReset zero timeout");
	}
	if (WaitForFlagSet(&sr, 1U, 2U) != STATUS_TIMEOUT)
	{
		return fail("WaitSet timeout");
	}
	sr = 0x02U;
	if (WaitForFlagSet(&sr, 0x02U, 2U) != STATUS_OK)
	{
		return fail("WaitSet ok");
	}
	if (WaitForFlagReset(&sr, 0x02U, 2U) != STATUS_TIMEOUT)
	{
		return fail("WaitReset timeout");
	}
	if (WaitForFlagReset(&sr, 0x01U, 2U) != STATUS_OK)
	{
		return fail("WaitReset ok");
	}
	st = ClearFlag(&sr, 0x02U);
	if ((st != STATUS_OK) || (sr != 0U))
	{
		return fail("ClearFlag ok");
	}
	return 0;
}

static int test_peripheral_helpers(void)
{
	uint32_t periph = 0U;
	uint32_t enr = 0U;
	uint32_t rstr = 0U;
	const PeripheralClock_t table[] =
	{
		{ &periph, &enr, &rstr, 3U, 5U },
	};
	const PeripheralClock_t bad_table[] =
	{
		{ &periph, &enr, &rstr, 32U, 5U },
	};

	if (PeripheralClockControl(NULL, 1U, &periph, ENABLE) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralClockControl null table");
	}
	if (PeripheralClockControl(table, 1U, NULL, ENABLE) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralClockControl null periph");
	}
	if (PeripheralClockControl(table, 1U, &periph, 2U) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralClockControl bad enable");
	}
	if (PeripheralClockControl(table, 1U, &periph, ENABLE) != STATUS_OK)
	{
		return fail("clock enable");
	}
	if (enr != (1U << 3))
	{
		return fail("clock enable bit");
	}
	if (PeripheralIsClockEnabled(table, 1U, &periph) != 1U)
	{
		return fail("clock is enabled");
	}
	if (PeripheralClockControl(table, 1U, &periph, DISABLE) != STATUS_OK)
	{
		return fail("clock disable");
	}
	if (enr != 0U)
	{
		return fail("clock disable bit");
	}
	if (PeripheralIsClockEnabled(table, 1U, &periph) != 0U)
	{
		return fail("clock is disabled");
	}
	if (PeripheralClockControl(table, 1U, (const void *)0x1234U, ENABLE) != STATUS_INVALID_PARAM)
	{
		return fail("clock unknown instance");
	}
	if (PeripheralClockControl(bad_table, 1U, &periph, ENABLE) != STATUS_ERROR)
	{
		return fail("clock bad table position");
	}
	if (PeripheralReset(table, 1U, &periph) != STATUS_OK)
	{
		return fail("reset ok");
	}
	if (rstr != 0U)
	{
		return fail("reset leaves bit released");
	}
	if (PeripheralReset(NULL, 1U, &periph) != STATUS_INVALID_PARAM)
	{
		return fail("reset null");
	}
	return 0;
}

static int test_enable_helpers(void)
{
	uint32_t reg = 0U;

	if (PeripheralEnable(NULL, 0U, ENABLE) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralEnable null");
	}
	if (PeripheralEnable(&reg, 32U, ENABLE) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralEnable bit_pos 32");
	}
	if (PeripheralEnable(&reg, 1U, 2U) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralEnable bad enable");
	}
	if (PeripheralEnable(&reg, 1U, ENABLE) != STATUS_OK)
	{
		return fail("PeripheralEnable ok");
	}
	if (reg != 0x02U)
	{
		return fail("PeripheralEnable bit");
	}
	if (PeripheralEnable(&reg, 1U, DISABLE) != STATUS_OK)
	{
		return fail("PeripheralEnable disable");
	}
	if (reg != 0U)
	{
		return fail("PeripheralEnable clear");
	}
	if (PeripheralControlMask(NULL, 1U, ENABLE) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralControlMask null");
	}
	if (PeripheralControlMask(&reg, 0U, ENABLE) != STATUS_INVALID_PARAM)
	{
		return fail("PeripheralControlMask zero");
	}
	if (PeripheralControlMask(&reg, 0x03U, ENABLE) != STATUS_OK)
	{
		return fail("PeripheralControlMask ok");
	}
	if (reg != 0x03U)
	{
		return fail("PeripheralControlMask value");
	}
	if (PeripheralControlMask(&reg, 0x03U, DISABLE) != STATUS_OK)
	{
		return fail("PeripheralControlMask disable");
	}
	if (reg != 0U)
	{
		return fail("PeripheralControlMask clear");
	}
	return 0;
}

static int test_critical_sections(void)
{
	uint32_t outer;
	uint32_t inner;

	outer = Driver_EnterCriticalSection();
	if (outer != 0U)
	{
		return fail("outer enter primask");
	}
	inner = Driver_EnterCriticalSection();
	if (inner != 1U)
	{
		return fail("inner enter primask");
	}
	Driver_ExitCriticalSection(inner);
	Driver_ExitCriticalSection(outer);
	if (Driver_EnterCriticalSection() != 0U)
	{
		return fail("re-enter after exit");
	}
	Driver_ExitCriticalSection(0U);
	return 0;
}

int main(void)
{
	if (test_version() != 0)
	{
		return 1;
	}
	if (test_bit_helpers() != 0)
	{
		return 2;
	}
	if (test_modify_field() != 0)
	{
		return 3;
	}
	if (test_flag_helpers() != 0)
	{
		return 4;
	}
	if (test_peripheral_helpers() != 0)
	{
		return 5;
	}
	if (test_enable_helpers() != 0)
	{
		return 6;
	}
	if (test_critical_sections() != 0)
	{
		return 7;
	}
	return 0;
}
