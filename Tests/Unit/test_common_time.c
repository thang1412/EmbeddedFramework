/**
 * @file    test_common_time.c
 * @brief   Host unit tests for Common timeout helpers.
 * @ingroup tests_unit
 *
 * Covers FW_WAIT_FOREVER, wrap-safe elapsed arithmetic, and reached checks
 * for zero, finite, forever, boundary, and 0xFFFFFFFF -> 0 wrap cases.
 */

#include "common/common_time.h"
#include "common/common_types.h"

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

static int test_wait_forever_constant(void)
{
	if (FW_WAIT_FOREVER != 0xFFFFFFFFU)
	{
		return report_fail("FW_WAIT_FOREVER value");
	}

	return 0;
}

static int test_elapsed_normal(void)
{
	if (FW_TimeElapsedMs(0U, 0U) != 0U)
	{
		return report_fail("elapsed zero");
	}

	if (FW_TimeElapsedMs(100U, 250U) != 150U)
	{
		return report_fail("elapsed 150");
	}

	if (FW_TimeElapsedMs(1U, 0xFFFFFFFFU) != 0xFFFFFFFEU)
	{
		return report_fail("elapsed large");
	}

	if (FW_TimeElapsedMs(0x80000000U, 0x7FFFFFFFU) != 0xFFFFFFFFU)
	{
		return report_fail("elapsed modulo");
	}

	return 0;
}

static int test_elapsed_wrap(void)
{
	if (FW_TimeElapsedMs(0xFFFFFFF0U, 0x10U) != 0x20U)
	{
		return report_fail("elapsed wrap 0x20");
	}

	if (FW_TimeElapsedMs(0xFFFFFFFFU, 0U) != 1U)
	{
		return report_fail("elapsed wrap one");
	}

	if (FW_TimeElapsedMs(0xFFFFFFFFU, 0xFFFFFFFFU) != 0U)
	{
		return report_fail("elapsed same at max");
	}

	if (FW_TimeElapsedMs(0xFFFFFFFEU, 1U) != 3U)
	{
		return report_fail("elapsed wrap three");
	}

	if (FW_TimeElapsedMs(0xFFFFFFFFU, 0xFFFFFFFEU) != 0xFFFFFFFFU)
	{
		return report_fail("elapsed full period");
	}

	return 0;
}

static int test_reached_zero_timeout(void)
{
	if (FW_TimeReached(100U, 100U, 0U) != true)
	{
		return report_fail("reached zero same time");
	}

	if (FW_TimeReached(100U, 1000U, 0U) != true)
	{
		return report_fail("reached zero later");
	}

	if (FW_TimeReached(100U, 99U, 0U) != true)
	{
		return report_fail("reached zero wrapped elapsed");
	}

	if (FW_TimeReached(0xFFFFFFFFU, 0U, 0U) != true)
	{
		return report_fail("reached zero at wrap");
	}

	return 0;
}

static int test_reached_one_and_finite(void)
{
	if (FW_TimeReached(1000U, 1000U, 1U) != false)
	{
		return report_fail("reached one not elapsed");
	}

	if (FW_TimeReached(1000U, 1001U, 1U) != true)
	{
		return report_fail("reached one elapsed");
	}

	if (FW_TimeReached(1000U, 1000U, 500U) != false)
	{
		return report_fail("reached finite start");
	}

	if (FW_TimeReached(1000U, 1499U, 500U) != false)
	{
		return report_fail("reached finite before boundary");
	}

	if (FW_TimeReached(1000U, 1500U, 500U) != true)
	{
		return report_fail("reached finite boundary");
	}

	if (FW_TimeReached(1000U, 1501U, 500U) != true)
	{
		return report_fail("reached finite after boundary");
	}

	if (FW_TimeReached(0U, 0xFFFFFFFDU, 0xFFFFFFFEU) != false)
	{
		return report_fail("reached max finite before boundary");
	}

	if (FW_TimeReached(0U, 0xFFFFFFFEU, 0xFFFFFFFEU) != true)
	{
		return report_fail("reached max finite boundary");
	}

	if (FW_TimeReached(0U, 0xFFFFFFFFU, 0xFFFFFFFEU) != true)
	{
		return report_fail("reached max finite past boundary");
	}

	return 0;
}

static int test_reached_wait_forever(void)
{
	if (FW_TimeReached(0U, 0U, FW_WAIT_FOREVER) != false)
	{
		return report_fail("forever same time");
	}

	if (FW_TimeReached(0U, 0xFFFFFFFFU, FW_WAIT_FOREVER) != false)
	{
		return report_fail("forever huge elapsed");
	}

	if (FW_TimeReached(0xFFFFFFFFU, 0U, FW_WAIT_FOREVER) != false)
	{
		return report_fail("forever wrap elapsed");
	}

	if (FW_TimeReached(0xFFFFFFF0U, 0x10U, FW_WAIT_FOREVER) != false)
	{
		return report_fail("forever wrap");
	}

	if (FW_TimeReached(0x80000000U, 0x7FFFFFFFU, FW_WAIT_FOREVER) != false)
	{
		return report_fail("forever max elapsed");
	}

	return 0;
}

static int test_reached_wrap(void)
{
	if (FW_TimeReached(0xFFFFFFF0U, 0xFFFFFFF0U, 0x20U) != false)
	{
		return report_fail("wrap elapsed zero");
	}

	if (FW_TimeReached(0xFFFFFFF0U, 0xFFFFFFFFU, 0x20U) != false)
	{
		return report_fail("wrap elapsed 15");
	}

	if (FW_TimeReached(0xFFFFFFF0U, 0U, 0x20U) != false)
	{
		return report_fail("wrap elapsed 16");
	}

	if (FW_TimeReached(0xFFFFFFF0U, 0x0FU, 0x20U) != false)
	{
		return report_fail("wrap elapsed 31");
	}

	if (FW_TimeReached(0xFFFFFFF0U, 0x10U, 0x20U) != true)
	{
		return report_fail("wrap elapsed 32 boundary");
	}

	if (FW_TimeReached(0xFFFFFFF0U, 0x11U, 0x20U) != true)
	{
		return report_fail("wrap elapsed 33");
	}

	if (FW_TimeReached(0xFFFFFFFFU, 0xFFFFFFFFU, 1U) != false)
	{
		return report_fail("wrap one not elapsed");
	}

	if (FW_TimeReached(0xFFFFFFFFU, 0U, 1U) != true)
	{
		return report_fail("wrap one elapsed");
	}

	if (FW_TimeReached(0xFFFFFFFFU, 0xFFFFFFFEU, 0xFFFFFFFEU) != true)
	{
		return report_fail("wrap max finite deadline");
	}

	return 0;
}

int main(void)
{
	if (test_wait_forever_constant() != 0)
	{
		return 1;
	}
	if (test_elapsed_normal() != 0)
	{
		return 2;
	}
	if (test_elapsed_wrap() != 0)
	{
		return 3;
	}
	if (test_reached_zero_timeout() != 0)
	{
		return 4;
	}
	if (test_reached_one_and_finite() != 0)
	{
		return 5;
	}
	if (test_reached_wait_forever() != 0)
	{
		return 6;
	}
	if (test_reached_wrap() != 0)
	{
		return 7;
	}

	return 0;
}
