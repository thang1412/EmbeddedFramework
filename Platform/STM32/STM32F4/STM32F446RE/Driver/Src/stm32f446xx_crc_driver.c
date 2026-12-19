/**
 * @file    stm32f446xx_crc_driver.c
 * @brief   STM32F446RE CRC driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_crc_driver.h"

/* One entry for CRC: hangs on AHB1 */

static const PeriClock_t CRC_ClockTable[] =
{
	{ CRC, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_CRCEN, RCC_AHB1RSTR_CRCRST },
};

Status_t CRC_PeriClockControl(uint8_t EnorDi)
{
	// CRC hangs on AHB1, CRCEN is RCC_AHB1ENR bit 12
	return PERIPH_CLOCK_CONTROL(CRC_ClockTable, CRC, EnorDi);
}

Status_t CRC_Reset(void)
{
	// RESET is CRC_CR bit 0, writing it back to 0 is what the hardware does on its own, so the
	// single bit is set through the shared helper
	return PeriEnable(&CRC->CR, CRC_CR_RESET, ENABLE);
}

Status_t CRC_Config(uint8_t PolySize, uint8_t RevIn, uint8_t RevOut)
{
	if ((PolySize > CRC_POLYSIZE_7BIT) || (RevIn > CRC_REV_IN_WORD) || (RevOut > CRC_REV_OUT_ENABLE))
	{
		return STATUS_ERROR;
	}

	//1. the reset comes first, so the data register starts from 0xFFFFFFFF and the fields below
	// are written into a settled control image
	(void)CRC_Reset();

	//2. POLYSIZE is CRC_CR [4:3], REV_IN [6:5] and REV_OUT [8]. The polynomial itself is fixed
	// at 0x04C11DB7 on the F446 and has no register, only its width is selectable
	Status_t ret;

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
	uint32_t crc;

	if (pBuffer == NULL)
	{
		return 0U;
	}

	// the peripheral absorbs the low byte of each write, so one byte per call is enough
	crc = CRC->DR;

	for (i = 0U; i < Length; i++)
	{
		crc = CRC_Calculate((uint32_t)pBuffer[i]);
	}

	return crc;
}

uint32_t CRC_ReadIDR(void)
{
	return CRC->IDR;
}
