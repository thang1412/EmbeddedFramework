/**
 * @file    stm32f446xx_rcc_driver.c
 * @brief   STM32F446RE RCC driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_rcc_driver.h"

static uint32_t rcc_get_apb_hz(uint8_t PrescalerPos);
static Status_t rcc_mco_config(uint32_t SourcePos, uint32_t PrescalerPos, uint8_t Source,
	uint8_t Prescaler);

/* @brief Returns the APB clock in Hz for one bus: HCLK divided by the PPRE prescaler. */
static uint32_t rcc_get_apb_hz(uint8_t PrescalerPos)
{
	// PPRE is 3 bits; 0xx means HCLK is not divided and 100..111 select /2, /4, /8, /16
	static const uint16_t apb_divider[8] = { 1, 1, 1, 1, 2, 4, 8, 16 };

	uint32_t ppre = (RCC->CFGR >> PrescalerPos) & 0x07;

	return RCC_GetHCLKValue() / apb_divider[ppre];
}

/* @brief Programs source and prescaler of one MCO output, both fields of RCC_CFGR. */
static Status_t rcc_mco_config(uint32_t SourcePos, uint32_t PrescalerPos, uint8_t Source,
	uint8_t Prescaler)
{
	// Source and prescaler share RCC_CFGR, so both writes are read-modify-writes of the same
	// word and every other field of the register keeps its value
	if (ModifyField(&RCC->CFGR, SourcePos, 2U, Source) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	if (ModifyField(&RCC->CFGR, PrescalerPos, 3U, Prescaler) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

/* Oscillators */

Status_t RCC_HSEConfig(uint8_t EnorDi)
{
	if ((EnorDi != ENABLE) && (EnorDi != DISABLE))
	{
		return STATUS_ERROR;
	}

	// HSEON is a plain read-write bit, so the set and the clear are one primitive call each
	if (PeriEnable(&RCC->CR, RCC_CR_HSEON, EnorDi) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// HSERDY proves the oscillator is stable on enable and that it stopped on disable
	if (EnorDi == ENABLE)
	{
		if (WaitForFlagSet(&RCC->CR, (1U << RCC_CR_HSERDY), RCC_HSE_READY_POLL_LIMIT) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}
	}
	else
	{
		if (WaitForFlagReset(&RCC->CR, (1U << RCC_CR_HSERDY), RCC_HSE_READY_POLL_LIMIT) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}
	}

	return STATUS_OK;
}

Status_t RCC_HSEBypassConfig(uint8_t EnorDi)
{
	if ((EnorDi != ENABLE) && (EnorDi != DISABLE))
	{
		return STATUS_ERROR;
	}

	// HSEBYP is writable only while HSE is disabled (RM0390 RCC_CR)
	if ((RCC->CR & (1U << RCC_CR_HSEON)) != 0U)
	{
		return STATUS_ERROR;
	}

	if (ModifyField(&RCC->CR, RCC_CR_HSEBYP, 1U, (EnorDi == ENABLE) ? 1U : 0U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t RCC_LSEConfig(uint8_t EnorDi)
{
	// LSEON only takes a write once the backup domain is unprotected (PWR_CR DBP), which is
	// the caller's job; this driver leaves the protection alone
	if (PeriEnable(&RCC->BDCR, RCC_BDCR_LSEON, EnorDi) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	if ((EnorDi == ENABLE) &&
		(WaitForFlagSet(&RCC->BDCR, (1U << RCC_BDCR_LSERDY), RCC_LSE_READY_POLL_LIMIT) != STATUS_OK))
	{
		return STATUS_TIMEOUT;
	}

	return STATUS_OK;
}

Status_t RCC_LSIConfig(uint8_t EnorDi)
{
	// LSION lives in RCC_CSR, so the enable and the ready flag share one register
	if (PeriEnable(&RCC->CSR, RCC_CSR_LSION, EnorDi) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	if ((EnorDi == ENABLE) &&
		(WaitForFlagSet(&RCC->CSR, (1U << RCC_CSR_LSIRDY), RCC_LSI_READY_POLL_LIMIT) != STATUS_OK))
	{
		return STATUS_TIMEOUT;
	}

	return STATUS_OK;
}

/* Clock Security System (CSS) */

Status_t RCC_ClockSecuritySystemEnable(void)
{
	// CSSON is a plain read-write bit in RCC_CR: the hardware then switches SYSCLK to HSI and
	// raises an NMI on its own when HSE stops
	if (PeriEnable(&RCC->CR, RCC_CR_CSSON, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t RCC_ClockSecuritySystemDisable(void)
{
	if (PeriEnable(&RCC->CR, RCC_CR_CSSON, DISABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

uint8_t RCC_GetClockSecuritySystemFlag(void)
{
	uint8_t flag = GetFlagStatus(&RCC->CIR, (1U << RCC_CIR_CSSC));

	// CSSC is rc_w1: it clears on a write of 1 and not through ClearFlag's read-modify-write
	// AND, so the acknowledge is the primitive that only writes the 1. The caller asked for
	// the flag state, not for the write status, so the write result is not propagated
	(void)InsertBits(&RCC->CIR, (1U << RCC_CIR_CSSC));

	return flag;
}

/* PLL */

Status_t RCC_PLLConfig(uint8_t PLLSRC, uint32_t PLLM, uint32_t PLLN, uint32_t PLLP)
{
	uint32_t source_hz;
	uint32_t vco_input_hz;
	uint32_t vco_output_hz;
	uint32_t sysclk_hz;

	if ((PLLSRC > 1U) || (PLLM < 2U) || (PLLM > 63U) || (PLLN < 50U) || (PLLN > 432U) ||
		((PLLP != 2U) && (PLLP != 4U) && (PLLP != 6U) && (PLLP != 8U)))
	{
		return STATUS_ERROR;
	}

	if ((RCC->CR & (1U << RCC_CR_PLLON)) != 0U)
	{
		return STATUS_ERROR;
	}

	source_hz = (PLLSRC == 1U) ? RCC_HSE_FREQUENCY_HZ : RCC_HSI_FREQUENCY_HZ;
	if ((source_hz % PLLM) != 0U)
	{
		return STATUS_ERROR;
	}

	vco_input_hz = source_hz / PLLM;
	if ((vco_input_hz < RCC_PLL_VCO_INPUT_MIN_HZ) || (vco_input_hz > RCC_PLL_VCO_INPUT_MAX_HZ))
	{
		return STATUS_ERROR;
	}

	vco_output_hz = vco_input_hz * PLLN;
	if ((vco_output_hz < RCC_PLL_VCO_OUTPUT_MIN_HZ) || (vco_output_hz > RCC_PLL_VCO_OUTPUT_MAX_HZ))
	{
		return STATUS_ERROR;
	}

	if ((vco_output_hz % PLLP) != 0U)
	{
		return STATUS_ERROR;
	}

	sysclk_hz = vco_output_hz / PLLP;
	if (sysclk_hz > RCC_PLL_SYSCLK_MAX_HZ)
	{
		return STATUS_ERROR;
	}

	// PLLCFGR is written one field at a time so the unconfigured PLLR and I2S fields keep
	// their value instead of being overwritten by a whole-register store
	if (ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLM, 6U, PLLM) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	if (ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLN, 9U, PLLN) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// PLLP is encoded as 2 * (PLLP + 1), so the 2, 4, 6 and 8 the caller passes become 0..3
	if (ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLP, 2U, (PLLP / 2) - 1) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// PLLSRC is a single bit: 0 takes the VCO input from HSI, 1 from HSE
	if (ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLSRC, 1U, PLLSRC) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t RCC_PLLQConfig(uint32_t PLLQ)
{
	if ((PLLQ < 2U) || (PLLQ > 15U))
	{
		return STATUS_ERROR;
	}

	if ((RCC->CR & (1U << RCC_CR_PLLON)) != 0U)
	{
		return STATUS_ERROR;
	}

	if (ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLQ, 4U, PLLQ) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t RCC_PLLCmd(uint8_t EnorDi)
{
	if ((EnorDi != ENABLE) && (EnorDi != DISABLE))
	{
		return STATUS_ERROR;
	}

	// PLLON is a plain read-write bit, so the set and the clear are one primitive call each
	if (PeriEnable(&RCC->CR, RCC_CR_PLLON, EnorDi) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// PLLRDY is the lock indication on enable and reports the stopped PLL on disable
	if (EnorDi == ENABLE)
	{
		if (WaitForFlagSet(&RCC->CR, (1U << RCC_CR_PLLRDY), RCC_PLL_READY_POLL_LIMIT) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}
	}
	else
	{
		if (WaitForFlagReset(&RCC->CR, (1U << RCC_CR_PLLRDY), RCC_PLL_READY_POLL_LIMIT) != STATUS_OK)
		{
			return STATUS_TIMEOUT;
		}
	}

	return STATUS_OK;
}

/* System clock */

Status_t RCC_SysClkConfig(uint8_t ClockSrc)
{
	uint32_t timeout;

	if ((ClockSrc != RCC_SYSCLK_SOURCE_HSI) && (ClockSrc != RCC_SYSCLK_SOURCE_HSE) &&
		(ClockSrc != RCC_SYSCLK_SOURCE_PLL))
	{
		return STATUS_ERROR;
	}

	// SW is the CFGR[1:0] field; SWS below is read back directly because it is a field and
	// not a flag, so no primitive covers the comparison
	if (ModifyField(&RCC->CFGR, RCC_CFGR_SW, 2U, ClockSrc) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// the budget is checked before it is spent, which keeps a real timeout from wrapping
	timeout = RCC_CLOCK_SWITCH_POLL_LIMIT;
	while (((RCC->CFGR >> RCC_CFGR_SWS) & 0x03) != ClockSrc)
	{
		if (timeout == 0U)
		{
			return STATUS_TIMEOUT;
		}

		timeout--;
	}

	return STATUS_OK;
}

/* MCO (Microcontroller Clock Output) */

Status_t RCC_MCO1Config(uint8_t Source, uint8_t Prescaler)
{
	if ((Source > RCC_MCO1SOURCE_PLL) || (Prescaler > RCC_MCO_PRE_DIV5))
	{
		return STATUS_ERROR;
	}

	// MCO1 source is CFGR[22:21] and its prescaler CFGR[26:24]
	return rcc_mco_config(RCC_CFGR_MCO1, RCC_CFGR_MCO1PRE, Source, Prescaler);
}

Status_t RCC_MCO1Disable(void)
{
	// Clearing the source field stops the output; the prescaler is left where the caller put it
	if (ModifyField(&RCC->CFGR, RCC_CFGR_MCO1, 2U, 0U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t RCC_MCO2Config(uint8_t Source, uint8_t Prescaler)
{
	if ((Source > RCC_MCO2SOURCE_PLL) || (Prescaler > RCC_MCO_PRE_DIV5))
	{
		return STATUS_ERROR;
	}

	// MCO2 source is CFGR[31:30] and its prescaler CFGR[29:27]
	return rcc_mco_config(RCC_CFGR_MCO2, RCC_CFGR_MCO2PRE, Source, Prescaler);
}

Status_t RCC_MCO2Disable(void)
{
	// Clearing the source field stops the output; the prescaler is left where the caller put it
	if (ModifyField(&RCC->CFGR, RCC_CFGR_MCO2, 2U, 0U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

/* Clock tree read-back */

uint32_t RCC_GetSYSCLKValue(void)
{
	// SWS reports the source that switched successfully, so a switch still in flight cannot
	// make this read a source the core is not running on
	switch ((RCC->CFGR >> RCC_CFGR_SWS) & 0x03)
	{
		case 0x01:
			return RCC_HSE_FREQUENCY_HZ;

		case 0x02:
		{
			// PLL path: the VCO input is HSI or HSE divided by PLLM, multiplied by PLLN, and
			// the main output divides the VCO by PLLP, which is encoded as 2 * (PLLP + 1)
			uint32_t source = RCC_HSI_FREQUENCY_HZ;

			if ((RCC->PLLCFGR >> RCC_PLLCFGR_PLLSRC) & 0x01)
			{
				source = RCC_HSE_FREQUENCY_HZ;
			}

			uint32_t pllm = (RCC->PLLCFGR & 0x3F) >> RCC_PLLCFGR_PLLM;
			uint32_t plln = (RCC->PLLCFGR >> RCC_PLLCFGR_PLLN) & 0x01FF;
			uint32_t pllp = 2 * (((RCC->PLLCFGR >> RCC_PLLCFGR_PLLP) & 0x03) + 1);

			// PLLM is the division factor itself on this family (RM0390: 2 <= PLLM <= 63), so
			// the raw field value divides here; 0 cannot be met because the PLL cannot be
			// running when SWS reports the PLL branch
			return ((source / pllm) * plln) / pllp;
		}

		case 0x00:
		default:
			return RCC_HSI_FREQUENCY_HZ;
	}
}

uint32_t RCC_GetHCLKValue(void)
{
	// HPRE is 4 bits; 0xxx means the system clock is not divided and 1000..1111 select the
	// dividers, which skip from /16 to /64
	static const uint16_t ahb_divider[16] = {
		1, 1, 1, 1, 1, 1, 1, 1,
		2, 4, 8, 16, 64, 128, 256, 512
	};

	uint32_t hpre = (RCC->CFGR >> RCC_CFGR_HPRE) & 0x0F;

	return RCC_GetSYSCLKValue() / ahb_divider[hpre];
}

uint32_t RCC_GetPCLK1Value(void)
{
	return rcc_get_apb_hz(RCC_CFGR_PPRE1);
}

uint32_t RCC_GetPCLK2Value(void)
{
	return rcc_get_apb_hz(RCC_CFGR_PPRE2);
}
