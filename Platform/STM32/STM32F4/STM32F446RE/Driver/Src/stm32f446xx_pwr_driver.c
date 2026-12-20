/**
 * @file    stm32f446xx_pwr_driver.c
 * @brief   STM32F446RE PWR driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_pwr_driver.h"

/* One entry for PWR: hangs on APB1 */

static const PeripheralClock_t sPwrClockTable[] =
{
	{ PWR, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_PWR, RCC_APB1RSTR_PWRRST },
};

Status_t PWR_PeripheralClockControl(uint8_t enable)
{
	// PWR hangs on APB1. PWREN is RCC_APB1ENR bit 28.
	return PERIPHERAL_CLOCK_CONTROL(sPwrClockTable, PWR, enable);
}

/* regulator control */

Status_t PWR_RegulatorLowPowerConfig(uint8_t regulator)
{
	if ((regulator != PWR_REGULATOR_ON) && (regulator != PWR_REGULATOR_LOWPOWER))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&PWR->CR, PWR_CR_LPDS,
		(regulator == PWR_REGULATOR_LOWPOWER) ? ENABLE : DISABLE);
}

/* PVD (Programmable Voltage Detector) */

Status_t PWR_PVDConfig(uint8_t level)
{
	if (level > PWR_PVD_LEVEL_7)
	{
		return STATUS_INVALID_PARAM;
	}

	// PLS is PWR_CR [7:5]. PVDE is left alone, so programming a new threshold does not switch a
	// running detector off and on again
	return ModifyField(&PWR->CR, PWR_CR_PLS, 3U, level);
}

Status_t PWR_PVDCmd(uint8_t enable)
{
	return PeripheralEnable(&PWR->CR, PWR_CR_PVDE, enable);
}

uint8_t PWR_GetPVDOutputLevel(void)
{
	// PVDO is driven by the hardware comparison, so this reads CSR and writes nothing
	return GetFlagStatus(&PWR->CSR, PWR_FLAG_PVDO);
}

/* Wakeup pin */

Status_t PWR_WakeupPinCmd(uint8_t enable)
{
	// EWUP1 is PWR_CSR bit 8: the WKUP1 pin on PA0 as a Standby wakeup source
	return PeripheralEnable(&PWR->CSR, PWR_CSR_EWUP1, enable);
}

/* Brown-out reset (BOR) */

Status_t PWR_BORConfig(uint8_t enable)
{
	// BRE is PWR_CSR bit 9. The threshold comes from the option bytes, this bit only decides
	// whether a BOR event resets the MCU
	return PeripheralEnable(&PWR->CSR, PWR_CSR_BRE, enable);
}

/* flag helpers */

uint8_t PWR_GetFlagStatus(uint32_t flag)
{
	// PWR is one fixed instance and CSR is read only, so only the flag mask reaches the primitive
	return GetFlagStatus(&PWR->CSR, flag);
}

Status_t PWR_ClearFlag(uint32_t flag)
{
	uint32_t clear_bits = 0U;
	uint32_t cr;

	if ((flag == 0U) || ((flag & ~(PWR_FLAG_WUF | PWR_FLAG_SBF)) != 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	if ((flag & PWR_FLAG_WUF) != 0U)
	{
		clear_bits |= (1U << PWR_CR_CWUF);
	}
	if ((flag & PWR_FLAG_SBF) != 0U)
	{
		clear_bits |= (1U << PWR_CR_CSBF);
	}

	// CWUF and CSBF are rc_w1 in the same register as configuration fields. Write the
	// preserved configuration bits, write 1 only to the requested clear bits, and write 0
	// to the other rc_w1 bits so an unrelated pending flag is not acknowledged by accident.
	cr = PWR->CR;
	cr &= ~((1U << PWR_CR_CWUF) | (1U << PWR_CR_CSBF));
	cr |= clear_bits;
	PWR->CR = cr;
	return STATUS_OK;
}

/* Low-power mode entry */

Status_t PWR_EnterSleepMode(uint8_t regulator)
{
	Status_t ret;

	(void)regulator;
	ret = PeripheralEnable(&PWR->CR, PWR_CR_PDDS, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PWR_RegulatorLowPowerConfig(PWR_REGULATOR_ON);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// SLEEPDEEP = 0 keeps WFI in Sleep: the clocks stay on and any interrupt wakes the core
	ret = PeripheralEnable(scb_scr(), SCB_SCR_SLEEPDEEP, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	STM32F446_ASM_WFI();
	return STATUS_OK;
}

Status_t PWR_EnterStopMode(uint8_t regulator, uint8_t sleep_on_exit)
{
	Status_t ret;
	uint32_t old_scr;
	uint32_t new_scr;
	const uint32_t mask = (1U << SCB_SCR_SLEEPONEXIT) | (1U << SCB_SCR_SLEEPDEEP);

	if (((regulator != PWR_REGULATOR_ON) && (regulator != PWR_REGULATOR_LOWPOWER)) ||
			((sleep_on_exit != ENABLE) && (sleep_on_exit != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	// sleep_on_exit would re-enter Stop on exception return before the restore code below runs.
	if (sleep_on_exit == ENABLE)
	{
		return STATUS_NOT_SUPPORTED;
	}

	//1. the regulator is the one thing Stop mode latches on entry
	ret = PWR_RegulatorLowPowerConfig(regulator);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. PDDS = 0 selects Stop over Standby
	ret = PeripheralEnable(&PWR->CR, PWR_CR_PDDS, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. Clear a wakeup flag a previous wakeup left set, so entry is not judged by stale state
	ret = PWR_ClearFlag(PWR_FLAG_WUF);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//4. Save the core sleep bits, clear sleep_on_exit and set SLEEPDEEP for this Stop entry
	old_scr = *scb_scr();
	new_scr = old_scr & ~mask;
	new_scr |= (1U << SCB_SCR_SLEEPDEEP);
	*scb_scr() = new_scr;

	STM32F446_ASM_WFI();

	//5. Restore the SLEEPDEEP/sleep_on_exit bits changed for this entry so a later WFI returns
	// to Sleep mode unless the caller configures them again.
	new_scr = *scb_scr();
	new_scr = (new_scr & ~mask) | (old_scr & mask);
	*scb_scr() = new_scr;
	return STATUS_OK;
}

Status_t PWR_EnterStandbyMode(void)
{
	Status_t ret;

	// Standby switches the regulator off, so there is no regulator choice to make here
	ret = PeripheralEnable(&PWR->CR, PWR_CR_PDDS, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// CWUF is rc_w1 and a leftover wakeup flag would end the entry immediately
	ret = PWR_ClearFlag(PWR_FLAG_WUF);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// waking from Standby restarts the MCU, so the return below is never observed
	ret = PeripheralEnable(scb_scr(), SCB_SCR_SLEEPDEEP, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	STM32F446_ASM_WFI();
	return STATUS_OK;
}
