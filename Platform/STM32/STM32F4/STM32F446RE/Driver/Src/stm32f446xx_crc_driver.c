/**
 * @file    stm32f446xx_crc_driver.c
 * @brief   STM32F446RE CRC driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_crc_driver.h"

/* Fixed STM32F446 CRC polynomial and reset seed (CRC-32/MPEG-2, RM0390). */
#define CRC_POLYNOMIAL			0x04C11DB7U
#define CRC_INITIAL_VALUE		0xFFFFFFFFU

/* One entry for CRC: hangs on AHB1 */

static const PeripheralClock_t sCrcClockTable[] =
{
	{ CRC, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_CRCEN, RCC_AHB1RSTR_CRCRST },
};

Status_t CRC_PeripheralClockControl(uint8_t enable)
{
	// CRC hangs on AHB1, CRCEN is RCC_AHB1ENR bit 12
	return PERIPHERAL_CLOCK_CONTROL(sCrcClockTable, CRC, enable);
}

Status_t CRC_Reset(void)
{
	// RESET is CRC_CR bit 0, writing it back to 0 is what the hardware does on its own, so the
	// single bit is set through the shared helper
	return PeripheralEnable(&CRC->CR, CRC_CR_RESET, ENABLE);
}

Status_t CRC_Config(uint8_t poly_size, uint8_t rev_in, uint8_t rev_out)
{
	Status_t ret;

	if ((poly_size > CRC_POLYSIZE_7BIT) || (rev_in > CRC_REV_IN_WORD) || (rev_out > CRC_REV_OUT_ENABLE))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. the reset comes first, so the data register starts from 0xFFFFFFFF and the fields below
	// are written into a settled control image
	ret = CRC_Reset();
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. POLYSIZE is CRC_CR [4:3], REV_IN [6:5] and REV_OUT [8]. The polynomial itself is fixed
	// at 0x04C11DB7 on the F446 and has no register, only its width is selectable
	ret = ModifyField(&CRC->CR, CRC_CR_POLYSIZE, 2U, poly_size);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&CRC->CR, CRC_CR_REV_IN, 2U, rev_in);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return ModifyField(&CRC->CR, CRC_CR_REV_OUT, 1U, rev_out);
}

uint32_t CRC_Calculate(uint32_t data)
{
	CRC->DR = data;
	return CRC->DR;
}

uint32_t CRC_CalculateBuffer(const uint32_t *buffer, uint32_t length)
{
	uint32_t i;
	uint32_t crc;

	if (buffer == NULL)
	{
		return 0U;
	}

	// every word goes through CRC_Calculate, so the data register is written in one place
	crc = CRC->DR;

	for (i = 0U; i < length; i++)
	{
		crc = CRC_Calculate(buffer[i]);
	}

	return crc;
}

uint32_t CRC_CalculateBuffer8(const uint8_t *buffer, uint32_t length)
{
	uint32_t i;
	uint32_t bit;
	uint32_t crc = CRC_INITIAL_VALUE;

	if (buffer == NULL)
	{
		return 0U;
	}

	// The F446 CRC data register accepts 32-bit words only; writing each byte as a
	// 32-bit word would absorb 24 trailing zero bits. Compute the byte stream in software
	// using the fixed CRC-32/MPEG-2 polynomial, MSB-first, reset seed 0xFFFFFFFF.
	for (i = 0U; i < length; i++)
	{
		crc ^= ((uint32_t)buffer[i]) << 24;
		for (bit = 0U; bit < 8U; bit++)
		{
			if ((crc & 0x80000000U) != 0U)
			{
				crc = (crc << 1) ^ CRC_POLYNOMIAL;
			}
			else
			{
				crc <<= 1;
			}
		}
	}

	return crc;
}

uint32_t CRC_ReadIDR(void)
{
	return CRC->IDR;
}
