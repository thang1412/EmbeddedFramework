/**
 * @file    test_crc_driver.c
 * @brief   Host tests for the STM32F446RE CRC byte helper.
 * @ingroup tests_unit
 */

#include <stdint.h>

#include "stm32f446xx_crc_driver.h"

/* The link includes the common driver for PeripheralEnable/ModifyField; this stub resolves its
 * SysTick helper dependency without touching hardware. */
uint32_t RCC_GetHCLKValue(void)
{
	return 16000000U;
}

static int verify(const uint8_t *data, uint32_t len, uint32_t expected)
{
	if (CRC_CalculateBuffer8(data, len) != expected)
	{
		return 1;
	}
	return 0;
}

int main(void)
{
	static const uint8_t vector[] = "123456789";
	static const uint8_t zero[] = { 0x00U };
	static const uint8_t ff[] = { 0xFFU };

	/* CRC-32/MPEG-2 check vector and simple edge vectors. */
	if (verify(vector, 9U, 0x0376E6E7U) != 0)
	{
		return 1;
	}
	if (CRC_CalculateBuffer8(NULL, 1U) != 0U)
	{
		return 2;
	}
	if (CRC_CalculateBuffer8(zero, 0U) != 0xFFFFFFFFU)
	{
		return 3;
	}
	if (CRC_CalculateBuffer8(zero, 1U) != 0x4E08BFB4U)
	{
		return 4;
	}
	if (CRC_CalculateBuffer8(ff, 1U) != 0xFFFFFF00U)
	{
		return 5;
	}
	return 0;
}
