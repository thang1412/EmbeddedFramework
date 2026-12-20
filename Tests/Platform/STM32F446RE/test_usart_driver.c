/**
 * @file    test_usart_driver.c
 * @brief   Host tests for STM32F446RE USART BRR computation.
 * @ingroup tests_unit
 */

#include <stdint.h>

#include "stm32f446xx_usart_driver.h"

uint32_t RCC_GetHCLKValue(void)
{
	return 16000000U;
}

uint32_t RCC_GetPCLK1Value(void)
{
	return 45000000U;
}

uint32_t RCC_GetPCLK2Value(void)
{
	return 90000000U;
}

static int check_brr(uint32_t pclk, uint32_t baud, uint8_t over8, uint32_t expected)
{
	uint32_t brr = 0U;

	if (USART_ComputeBRR(pclk, baud, over8, &brr) != STATUS_OK)
	{
		return 1;
	}
	return (brr == expected) ? 0 : 1;
}

int main(void)
{
	uint32_t brr = 0U;

	/* 45 MHz / 115200: USARTDIV=24.4140625 -> BRR=0x187. */
	if (check_brr(45000000U, 115200U, 0U, 0x0187U) != 0)
	{
		return 1;
	}
	/* over8: USARTDIV=48.828125 -> BRR=0x307. */
	if (check_brr(45000000U, 115200U, 1U, 0x0307U) != 0)
	{
		return 2;
	}
	/* 45 MHz / 1 MHz: mantissa 2, fraction rounds to 13 -> BRR=0x02D. */
	if (check_brr(45000000U, 1000000U, 0U, 0x002DU) != 0)
	{
		return 3;
	}
	/* Rounding carry into the mantissa: 45 MHz / 1239 gives fraction 97/100. */
	if (check_brr(45000000U, 1239U, 0U, 0x8DE0U) != 0)
	{
		return 4;
	}
	/* Standard 16 MHz / 9600: USARTDIV=104.1666 -> BRR=0x683. */
	if (check_brr(16000000U, 9600U, 0U, 0x0683U) != 0)
	{
		return 5;
	}

	if (USART_ComputeBRR(0U, 115200U, 0U, &brr) != STATUS_INVALID_PARAM)
	{
		return 6;
	}
	if (USART_ComputeBRR(45000000U, 0U, 0U, &brr) != STATUS_INVALID_PARAM)
	{
		return 7;
	}
	if (USART_ComputeBRR(45000000U, 115200U, 2U, &brr) != STATUS_INVALID_PARAM)
	{
		return 8;
	}
	if (USART_ComputeBRR(45000000U, 115200U, 0U, NULL) != STATUS_INVALID_PARAM)
	{
		return 9;
	}
	if (USART_ComputeBRR(45000000U, 100000000U, 0U, &brr) != STATUS_INVALID_PARAM)
	{
		return 10;
	}
	if (USART_ComputeBRR(45000000U, 1U, 0U, &brr) != STATUS_INVALID_PARAM)
	{
		return 11;
	}
	return 0;
}
