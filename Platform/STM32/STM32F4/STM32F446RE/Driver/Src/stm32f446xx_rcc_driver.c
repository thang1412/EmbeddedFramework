/**
 * @file    stm32f446xx_rcc_driver.c
 * @brief   STM32F446RE RCC driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_rcc_driver.h"

static uint32_t rcc_get_apb_hz(uint8_t prescaler_pos);
static Status_t rcc_mco_config(uint32_t source_pos, uint32_t prescaler_pos, uint8_t source,
	uint8_t prescaler);

/* @brief Returns the APB clock in Hz for one bus: HCLK divided by the PPRE prescaler. */
static uint32_t rcc_get_apb_hz(uint8_t prescaler_pos)
{
	// PPRE is 3 bits; 0xx means HCLK is not divided and 100..111 select /2, /4, /8, /16
	static const uint16_t apb_divider[8] = { 1, 1, 1, 1, 2, 4, 8, 16 };

	uint32_t ppre = (RCC->CFGR >> prescaler_pos) & 0x07;

	return RCC_GetHCLKValue() / apb_divider[ppre];
}

/* @brief Programs source and prescaler of one MCO output, both fields of RCC_CFGR. */
static Status_t rcc_mco_config(uint32_t source_pos, uint32_t prescaler_pos, uint8_t source,
	uint8_t prescaler)
{
	// source and prescaler share RCC_CFGR, so both writes are read-modify-writes of the same
	// word and every other field of the register keeps its value
	Status_t ret;

	ret = ModifyField(&RCC->CFGR, source_pos, 2U, source);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return ModifyField(&RCC->CFGR, prescaler_pos, 3U, prescaler);
}

/* Oscillators */

Status_t RCC_HSEConfig(uint8_t enable)
{
	if ((enable != ENABLE) && (enable != DISABLE))
	{
		return STATUS_INVALID_PARAM;
	}

	// HSEON is a plain read-write bit, so the set and the clear are one primitive call each
	Status_t ret;

	ret = PeripheralEnable(&RCC->CR, RCC_CR_HSEON, enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// HSERDY proves the oscillator is stable on enable and that it stopped on disable
	if (enable == ENABLE)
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

Status_t RCC_HSEBypassConfig(uint8_t enable)
{
	if ((enable != ENABLE) && (enable != DISABLE))
	{
		return STATUS_INVALID_PARAM;
	}

	// HSEBYP is writable only while HSE is disabled (RM0390 RCC_CR)
	if ((RCC->CR & (1U << RCC_CR_HSEON)) != 0U)
	{
		return STATUS_BUSY;
	}

	return ModifyField(&RCC->CR, RCC_CR_HSEBYP, 1U, (enable == ENABLE) ? 1U : 0U);
}

Status_t RCC_LSEConfig(uint8_t enable)
{
	Status_t ret;

	if ((enable != ENABLE) && (enable != DISABLE))
	{
		return STATUS_INVALID_PARAM;
	}

	// LSEON only takes a write once the backup domain is unprotected (PWR_CR DBP).
	ret = PeripheralEnable(&RCC->BDCR, RCC_BDCR_LSEON, enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	if (enable == ENABLE)
	{
		ret = WaitForFlagSet(&RCC->BDCR, (1U << RCC_BDCR_LSERDY), RCC_LSE_READY_POLL_LIMIT);
	}
	else
	{
		ret = WaitForFlagReset(&RCC->BDCR, (1U << RCC_BDCR_LSERDY), RCC_LSE_READY_POLL_LIMIT);
	}

	return (ret == STATUS_OK) ? STATUS_OK : STATUS_TIMEOUT;
}

Status_t RCC_LSIConfig(uint8_t enable)
{
	Status_t ret;

	if ((enable != ENABLE) && (enable != DISABLE))
	{
		return STATUS_INVALID_PARAM;
	}

	// LSION lives in RCC_CSR, so the enable and the ready flag share one register.
	ret = PeripheralEnable(&RCC->CSR, RCC_CSR_LSION, enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	if (enable == ENABLE)
	{
		ret = WaitForFlagSet(&RCC->CSR, (1U << RCC_CSR_LSIRDY), RCC_LSI_READY_POLL_LIMIT);
	}
	else
	{
		ret = WaitForFlagReset(&RCC->CSR, (1U << RCC_CSR_LSIRDY), RCC_LSI_READY_POLL_LIMIT);
	}

	return (ret == STATUS_OK) ? STATUS_OK : STATUS_TIMEOUT;
}

/* Clock Security System (CSS) */

Status_t RCC_ClockSecuritySystemEnable(void)
{
	// CSSON is a plain read-write bit in RCC_CR: the hardware then switches SYSCLK to HSI and
	// raises an NMI on its own when HSE stops
	return PeripheralEnable(&RCC->CR, RCC_CR_CSSON, ENABLE);
}

Status_t RCC_ClockSecuritySystemDisable(void)
{
	return PeripheralEnable(&RCC->CR, RCC_CR_CSSON, DISABLE);
}

uint8_t RCC_GetClockSecuritySystemFlag(void)
{
	uint8_t flag = GetFlagStatus(&RCC->CIR, (1U << RCC_CIR_CSSF));

	// CSSF is read-only status; CSSC is the rc_w1 acknowledge. Write CSSC only when the
	// flag was actually set so an unrelated flag is never acknowledged by accident.
	if (flag != 0U)
	{
		(void)InsertBits(&RCC->CIR, (1U << RCC_CIR_CSSC));
	}

	return flag;
}

/* PLL */

Status_t RCC_PLLConfig(uint8_t pll_source, uint32_t pll_m, uint32_t pll_n, uint32_t pll_p)
{
	uint32_t source_hz;
	uint32_t vco_input_hz;
	uint32_t vco_output_hz;
	uint32_t sysclk_hz;

	Status_t ret;

	if ((pll_source > 1U) || (pll_m < 2U) || (pll_m > 63U) || (pll_n < 50U) || (pll_n > 432U) ||
		((pll_p != 2U) && (pll_p != 4U) && (pll_p != 6U) && (pll_p != 8U)))
	{
		return STATUS_INVALID_PARAM;
	}

	if ((RCC->CR & (1U << RCC_CR_PLLON)) != 0U)
	{
		return STATUS_BUSY;
	}

	source_hz = (pll_source == 1U) ? RCC_HSE_FREQUENCY_HZ : RCC_HSI_FREQUENCY_HZ;

	// Hardware uses integer dividers; exact source/pll_m and VCO/pll_p divisibility is not
	// required by RM0390. Compare floors against the published VCO and SYSCLK ranges.
	vco_input_hz = source_hz / pll_m;
	if ((vco_input_hz < RCC_PLL_VCO_INPUT_MIN_HZ) || (vco_input_hz > RCC_PLL_VCO_INPUT_MAX_HZ))
	{
		return STATUS_INVALID_PARAM;
	}

	vco_output_hz = vco_input_hz * pll_n;
	if ((vco_output_hz < RCC_PLL_VCO_OUTPUT_MIN_HZ) || (vco_output_hz > RCC_PLL_VCO_OUTPUT_MAX_HZ))
	{
		return STATUS_INVALID_PARAM;
	}

	sysclk_hz = vco_output_hz / pll_p;
	if (sysclk_hz > RCC_PLL_SYSCLK_MAX_HZ)
	{
		return STATUS_INVALID_PARAM;
	}

	ret = ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLM, 6U, pll_m);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLN, 9U, pll_n);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// pll_p is encoded as 2 * (pll_p + 1), so the 2, 4, 6 and 8 the caller passes become 0..3
	ret = ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLP, 2U, (pll_p / 2U) - 1U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// pll_source is a single bit: 0 takes the VCO input from HSI, 1 from HSE
	return ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLSRC, 1U, pll_source);
}

Status_t RCC_PLLQConfig(uint32_t pll_q)
{
	if ((pll_q < 2U) || (pll_q > 15U))
	{
		return STATUS_INVALID_PARAM;
	}

	if ((RCC->CR & (1U << RCC_CR_PLLON)) != 0U)
	{
		return STATUS_BUSY;
	}

	return ModifyField(&RCC->PLLCFGR, RCC_PLLCFGR_PLLQ, 4U, pll_q);
}

Status_t RCC_PLLCmd(uint8_t enable)
{
	if ((enable != ENABLE) && (enable != DISABLE))
	{
		return STATUS_INVALID_PARAM;
	}

	// PLLON is a plain read-write bit, so the set and the clear are one primitive call each
	Status_t ret;

	ret = PeripheralEnable(&RCC->CR, RCC_CR_PLLON, enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// PLLRDY is the lock indication on enable and reports the stopped PLL on disable
	if (enable == ENABLE)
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

Status_t RCC_SysClkConfig(uint8_t clock_src)
{
	uint32_t timeout;

	Status_t ret;

	if ((clock_src != RCC_SYSCLK_SOURCE_HSI) && (clock_src != RCC_SYSCLK_SOURCE_HSE) &&
		(clock_src != RCC_SYSCLK_SOURCE_PLL))
	{
		return STATUS_INVALID_PARAM;
	}

	// SW is the CFGR[1:0] field; SWS below is read back directly because it is a field and
	// not a flag, so no primitive covers the comparison
	ret = ModifyField(&RCC->CFGR, RCC_CFGR_SW, 2U, clock_src);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// the budget is checked before it is spent, which keeps a real timeout from wrapping
	timeout = RCC_CLOCK_SWITCH_POLL_LIMIT;
	while (((RCC->CFGR >> RCC_CFGR_SWS) & 0x03) != clock_src)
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

Status_t RCC_MCO1Config(uint8_t source, uint8_t prescaler)
{
	if ((source > RCC_MCO1SOURCE_PLL) || (prescaler > RCC_MCO_PRE_DIV5))
	{
		return STATUS_INVALID_PARAM;
	}

	// MCO1 source is CFGR[22:21] and its prescaler CFGR[26:24]
	return rcc_mco_config(RCC_CFGR_MCO1, RCC_CFGR_MCO1PRE, source, prescaler);
}

Status_t RCC_MCO1Disable(void)
{
	// Clearing the source field stops the output; the prescaler is left where the caller put it
	return ModifyField(&RCC->CFGR, RCC_CFGR_MCO1, 2U, 0U);
}

Status_t RCC_MCO2Config(uint8_t source, uint8_t prescaler)
{
	if ((source > RCC_MCO2SOURCE_PLL) || (prescaler > RCC_MCO_PRE_DIV5))
	{
		return STATUS_INVALID_PARAM;
	}

	// MCO2 source is CFGR[31:30] and its prescaler CFGR[29:27]
	return rcc_mco_config(RCC_CFGR_MCO2, RCC_CFGR_MCO2PRE, source, prescaler);
}

Status_t RCC_MCO2Disable(void)
{
	// Clearing the source field stops the output; the prescaler is left where the caller put it
	return ModifyField(&RCC->CFGR, RCC_CFGR_MCO2, 2U, 0U);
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
			// PLL path: the VCO input is HSI or HSE divided by pll_m, multiplied by pll_n, and
			// the main output divides the VCO by pll_p, which is encoded as 2 * (pll_p + 1)
			uint32_t source = RCC_HSI_FREQUENCY_HZ;

			if ((RCC->PLLCFGR >> RCC_PLLCFGR_PLLSRC) & 0x01)
			{
				source = RCC_HSE_FREQUENCY_HZ;
			}

			uint32_t pllm = (RCC->PLLCFGR & 0x3F) >> RCC_PLLCFGR_PLLM;
			uint32_t plln = (RCC->PLLCFGR >> RCC_PLLCFGR_PLLN) & 0x01FF;
			uint32_t pllp = 2 * (((RCC->PLLCFGR >> RCC_PLLCFGR_PLLP) & 0x03) + 1);

			// pll_m is the division factor itself on this family (RM0390: 2 <= pll_m <= 63).
			// A zero field is an invalid clock configuration; return 0 instead of dividing by zero.
			if (pllm == 0U)
			{
				return 0U;
			}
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
