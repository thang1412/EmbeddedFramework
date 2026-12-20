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

static const PeriClock_t sCrcClockTable[] =
{
	{ CRC, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_CRCEN, RCC_AHB1RSTR_CRCRST },
};

Status_t CRC_PeriClockControl(uint8_t EnorDi)
{
	// CRC hangs on AHB1, CRCEN is RCC_AHB1ENR bit 12
	return PERIPH_CLOCK_CONTROL(sCrcClockTable, CRC, EnorDi);
}

Status_t CRC_Reset(void)
{
	// RESET is CRC_CR bit 0, writing it back to 0 is what the hardware does on its own, so the
	// single bit is set through the shared helper
	return PeriEnable(&CRC->CR, CRC_CR_RESET, ENABLE);
}

Status_t CRC_Config(uint8_t PolySize, uint8_t RevIn, uint8_t RevOut)
{
	Status_t ret;

	if ((PolySize > CRC_POLYSIZE_7BIT) || (RevIn > CRC_REV_IN_WORD) || (RevOut > CRC_REV_OUT_ENABLE))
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
	ret = ModifyField(&CRC->CR, CRC_CR_POLYSIZE, 2U, PolySize);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&CRC->CR, CRC_CR_REV_IN, 2U, RevIn);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return ModifyField(&CRC->CR, CRC_CR_REV_OUT, 1U, RevOut);
}

uint32_t CRC_Calculate(uint32_t Data)
{
	CRC->DR = Data;
	return CRC->DR;
}

uint32_t CRC_CalculateBuffer(const uint32_t *pBuffer, uint32_t Length)
{
	uint32_t i;
	uint32_t crc;

	if (pBuffer == NULL)
	{
		return 0U;
	}

	// every word goes through CRC_Calculate, so the data register is written in one place
	crc = CRC->DR;

	for (i = 0U; i < Length; i++)
	{
		crc = CRC_Calculate(pBuffer[i]);
	}

	return crc;
}

uint32_t CRC_CalculateBuffer8(const uint8_t *pBuffer, uint32_t Length)
{
	uint32_t i;
	uint32_t bit;
	uint32_t crc = CRC_INITIAL_VALUE;

	if (pBuffer == NULL)
	{
		return 0U;
	}

	// The F446 CRC data register accepts 32-bit words only; writing each byte as a
	// 32-bit word would absorb 24 trailing zero bits. Compute the byte stream in software
	// using the fixed CRC-32/MPEG-2 polynomial, MSB-first, reset seed 0xFFFFFFFF.
	for (i = 0U; i < Length; i++)
	{
		crc ^= ((uint32_t)pBuffer[i]) << 24;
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
