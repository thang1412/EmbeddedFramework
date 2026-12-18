/**
 * @file    stm32f446xx_tim_driver.c
 * @brief   STM32F446RE TIM driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_tim_driver.h"

static __vo uint32_t *tim_ccr_ptr(TIM_RegDef_t *pTIMx, uint8_t Channel);

/* One entry per instance: TIM1 and TIM8 to TIM11 hang on APB2, the rest on APB1 */

static const PeriClock_t TIM_ClockTable[] =
{
	{ TIM1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_TIM1EN, RCC_APB2RSTR_TIM1RST },
	{ TIM2, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM2EN, RCC_APB1RSTR_TIM2RST },
	{ TIM3, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM3EN, RCC_APB1RSTR_TIM3RST },
	{ TIM4, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM4EN, RCC_APB1RSTR_TIM4RST },
	{ TIM5, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM5EN, RCC_APB1RSTR_TIM5RST },
	{ TIM6, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM6EN, RCC_APB1RSTR_TIM6RST },
	{ TIM7, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM7EN, RCC_APB1RSTR_TIM7RST },
	{ TIM8, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_TIM8EN, RCC_APB2RSTR_TIM8RST },
	{ TIM9, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_TIM9EN, RCC_APB2RSTR_TIM9RST },
	{ TIM10, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_TIM10EN, RCC_APB2RSTR_TIM10RST },
	{ TIM11, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_TIM11EN, RCC_APB2RSTR_TIM11RST },
	{ TIM12, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM12EN, RCC_APB1RSTR_TIM12RST },
	{ TIM13, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM13EN, RCC_APB1RSTR_TIM13RST },
	{ TIM14, &RCC->APB1ENR, &RCC->APB1RSTR, RCC_APB1ENR_TIM14EN, RCC_APB1RSTR_TIM14RST },
};

Status_t TIM_PeriClockControl(TIM_RegDef_t *pTIMx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pTIMx == NULL)
	{
		return STATUS_ERROR;
	}

	return PERIPH_CLOCK_CONTROL(TIM_ClockTable, pTIMx, EnorDi);
}

Status_t TIM_Init(TIM_Handle_t *pTIMHandle)
{
	// input validation: nothing is configured on an invalid request. Every config field is
	// range-checked against its macro group; the period is a full 32-bit value on every
	// timer so it needs no bound of its own
	if ((pTIMHandle == NULL) || (pTIMHandle->pTIMx == NULL) ||
			(pTIMHandle->TIM_Config.TIM_CounterMode > TIM_COUNTER_MODE_CENTER3) ||
			(pTIMHandle->TIM_Config.TIM_ClockDivision > TIM_CLOCK_DIVISION_DIV4) ||
			(pTIMHandle->TIM_Config.TIM_Prescaler > 0xFFFF))
	{
		return STATUS_ERROR;
	}

	//1. the timer must be clocked before any of its registers is written
	if (TIM_PeriClockControl(pTIMHandle->pTIMx, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. prescaler and auto-reload are preloaded: both are transferred to their active
	// register at the next update event, not on this write
	pTIMHandle->pTIMx->PSC = pTIMHandle->TIM_Config.TIM_Prescaler;
	pTIMHandle->pTIMx->ARR = pTIMHandle->TIM_Config.TIM_Period;

	// CR1 is built from zero, so a UDIS, URS or OPM a previous configuration left behind
	// cannot freeze the counter or stop it after the first update
	uint32_t tempreg = 0U;

	//3. counter mode: CMS selects edge-aligned (0) or centre-aligned (1..3) counting and
	// the mode value maps straight onto the CMS field; DIR stays 0 for up-counting and is
	// driven by hardware in the centre modes
	tempreg |= (pTIMHandle->TIM_Config.TIM_CounterMode & 0x03) << TIM_CR1_CMS;

	//4. clock division: CKD divides the timer clock used by the dead time and the sampling
	tempreg |= (pTIMHandle->TIM_Config.TIM_ClockDivision & 0x03) << TIM_CR1_CKD;

	//5. auto-reload preload so TIM_SetAutoReload lands at an update event, and leave the
	// counter disabled (CEN = 0 is its reset value) until TIM_CounterControl
	tempreg |= (1U << TIM_CR1_ARPE);

	pTIMHandle->pTIMx->CR1 = tempreg;

	return STATUS_OK;
}

Status_t TIM_DeInit(TIM_RegDef_t *pTIMx)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pTIMx == NULL)
	{
		return STATUS_ERROR;
	}

	// the reset leaves every register of the instance at its reset value; the clock enable is
	// left as the application set it, see TIM_PeriClockControl
	return PERIPH_RESET(TIM_ClockTable, pTIMx);
}

Status_t TIM_SetPrescaler(TIM_RegDef_t *pTIMx, uint32_t Prescaler)
{
	// PSC is a 16-bit field; a larger value is refused rather than silently truncated
	if ((pTIMx == NULL) || (Prescaler > 0xFFFF))
	{
		return STATUS_ERROR;
	}

	pTIMx->PSC = Prescaler;

	return STATUS_OK;
}

Status_t TIM_SetAutoReload(TIM_RegDef_t *pTIMx, uint32_t AutoReload)
{
	// ARR is preloaded (ARPE set by TIM_Init), so this is applied at the next update event
	if (pTIMx == NULL)
	{
		return STATUS_ERROR;
	}

	pTIMx->ARR = AutoReload;

	return STATUS_OK;
}

Status_t TIM_GenerateUpdateEvent(TIM_RegDef_t *pTIMx)
{
	Status_t ret;

	if (pTIMx == NULL)
	{
		return STATUS_ERROR;
	}

	// UG in EGR forces an update event, which loads PSC and ARR immediately
	ret = PeriEnable(&pTIMx->EGR, TIM_EGR_UG, ENABLE);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t TIM_CounterControl(TIM_RegDef_t *pTIMx, uint8_t EnorDi)
{
	if (pTIMx == NULL)
	{
		return STATUS_ERROR;
	}

	// CEN in CR1: set starts the counter on the next update, cleared stops it after the
	// current cycle
	return PeriEnable(&pTIMx->CR1, TIM_CR1_CEN, EnorDi);
}

Status_t TIM_RepetitionCounterConfig(TIM_RegDef_t *pTIMx, uint32_t Repetition)
{
	// RCR is implemented on the advanced timers only
	if ((pTIMx == NULL) || ((pTIMx != TIM1) && (pTIMx != TIM8)) || (Repetition > 0xFF))
	{
		return STATUS_ERROR;
	}

	pTIMx->RCR = Repetition;

	return STATUS_OK;
}

Status_t TIM_BreakDeadTimeConfig(TIM_RegDef_t *pTIMx, uint32_t DeadTime, uint8_t BreakEnable,
	uint8_t AutomaticOutput)
{
	Status_t ret;

	// BDTR is implemented on the advanced timers only
	if ((pTIMx == NULL) || ((pTIMx != TIM1) && (pTIMx != TIM8)) || (DeadTime > 0xFF))
	{
		return STATUS_ERROR;
	}

	//1. DTG is the 8-bit dead-time field; MOE and the break bits are not touched by this write
	ret = ModifyField(&pTIMx->BDTR, TIM_BDTR_DTG, 8U, DeadTime);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. BKE arms the break input, AOE decides whether MOE comes back after a break
	ret = PeriEnable(&pTIMx->BDTR, TIM_BDTR_BKE, BreakEnable);
	if (ret != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return PeriEnable(&pTIMx->BDTR, TIM_BDTR_AOE, AutomaticOutput);
}

Status_t TIM_OC_Init(TIM_RegDef_t *pTIMx, uint8_t Channel, uint8_t Mode, uint32_t Pulse)
{
	__vo uint32_t *pCCMR;
	__vo uint32_t *pCCR;
	uint32_t posMode, posPE, posEnable;
	Status_t ret;

	if ((pTIMx == NULL) || (Channel > TIM_CHANNEL_4) || (Mode > TIM_OC_MODE_PWM2))
	{
		return STATUS_ERROR;
	}

	// the four channels only differ in which register and which field of it they own, so the
	// register, the compare register and the three field positions are selected once here

	if (Channel == TIM_CHANNEL_1)
	{
		pCCMR = &pTIMx->CCMR1;
		pCCR = &pTIMx->CCR1;
		posMode = TIM_CCMR1_OC1M;
		posPE = TIM_CCMR1_OC1PE;
		posEnable = TIM_CCER_CC1E;
	}
	else if (Channel == TIM_CHANNEL_2)
	{
		pCCMR = &pTIMx->CCMR1;
		pCCR = &pTIMx->CCR2;
		posMode = TIM_CCMR1_OC2M;
		posPE = TIM_CCMR1_OC2PE;
		posEnable = TIM_CCER_CC2E;
	}
	else if (Channel == TIM_CHANNEL_3)
	{
		pCCMR = &pTIMx->CCMR2;
		pCCR = &pTIMx->CCR3;
		posMode = TIM_CCMR2_OC3M;
		posPE = TIM_CCMR2_OC3PE;
		posEnable = TIM_CCER_CC3E;
	}
	else
	{
		pCCMR = &pTIMx->CCMR2;
		pCCR = &pTIMx->CCR4;
		posMode = TIM_CCMR2_OC4M;
		posPE = TIM_CCMR2_OC4PE;
		posEnable = TIM_CCER_CC4E;
	}

	//1. OCxM selects the mode, OCxPE makes CCRx take effect on the next update event and
	// CCxE drives the output pin, so the channel is complete after this function

	ret = ModifyField(pCCMR, posMode, 3U, (uint32_t)Mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(pCCMR, posPE, 1U, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pTIMx->CCER, posEnable, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. the compare value is a whole register, so it is written directly

	*pCCR = Pulse;

	return STATUS_OK;
}

Status_t TIM_OC_SetPulse(TIM_RegDef_t *pTIMx, uint8_t Channel, uint32_t Pulse)
{
	if ((pTIMx == NULL) || (Channel > TIM_CHANNEL_4))
	{
		return STATUS_ERROR;
	}

	// the compare and the capture register of a channel are the same CCRx
	*tim_ccr_ptr(pTIMx, Channel) = Pulse;

	return STATUS_OK;
}

Status_t TIM_PWM_Init(TIM_Handle_t *pTIMHandle, uint8_t Channel, uint8_t Mode, uint32_t Pulse)
{
	Status_t ret;

	if ((pTIMHandle == NULL) || (pTIMHandle->pTIMx == NULL) ||
		(Channel > TIM_CHANNEL_4) || ((Mode != TIM_OC_MODE_PWM1) && (Mode != TIM_OC_MODE_PWM2)))
	{
		return STATUS_ERROR;
	}

	TIM_RegDef_t *pTIMx = pTIMHandle->pTIMx;

	// Timer base: up-counting, prescaler, period, clock division from the handle
	if (TIM_Init(pTIMHandle) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// Output compare channel in PWM mode, preload enabled, output driven
	if (TIM_OC_Init(pTIMx, Channel, Mode, Pulse) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// Master output enable (MOE) exists only on the advanced timers TIM1 and TIM8; the other
	// instances have no BDTR register, so the write is skipped instead of touching reserved space
	if ((pTIMx == TIM1) || (pTIMx == TIM8))
	{
		ret = PeriEnable(&pTIMx->BDTR, TIM_BDTR_MOE, ENABLE);
		if (ret != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}

	return STATUS_OK;
}

Status_t TIM_IC_Init(TIM_RegDef_t *pTIMx, uint8_t Channel, uint8_t Polarity, uint8_t Prescaler, uint8_t Filter)
{
	__vo uint32_t *pCCMR;
	uint32_t posSelect, posPSC, posFilter, posPolarity, posEnable;
	Status_t ret;

	if ((pTIMx == NULL) || (Channel > TIM_CHANNEL_4))
	{
		return STATUS_ERROR;
	}

	if ((Polarity > TIM_IC_POLARITY_FALLING) || (Prescaler > 3U) || (Filter > 15U))
	{
		return STATUS_ERROR;
	}

	// the four channels only differ in which register and which field of it they own, so the
	// register and the five field positions are selected once here

	if (Channel == TIM_CHANNEL_1)
	{
		pCCMR = &pTIMx->CCMR1;
		posSelect = TIM_CCMR1_CC1S;
		posPSC = TIM_CCMR1_IC1PSC;
		posFilter = TIM_CCMR1_IC1F;
		posPolarity = TIM_CCER_CC1P;
		posEnable = TIM_CCER_CC1E;
	}
	else if (Channel == TIM_CHANNEL_2)
	{
		pCCMR = &pTIMx->CCMR1;
		posSelect = TIM_CCMR1_CC2S;
		posPSC = TIM_CCMR1_IC2PSC;
		posFilter = TIM_CCMR1_IC2F;
		posPolarity = TIM_CCER_CC2P;
		posEnable = TIM_CCER_CC2E;
	}
	else if (Channel == TIM_CHANNEL_3)
	{
		pCCMR = &pTIMx->CCMR2;
		posSelect = TIM_CCMR2_CC3S;
		posPSC = TIM_CCMR2_IC3PSC;
		posFilter = TIM_CCMR2_IC3F;
		posPolarity = TIM_CCER_CC3P;
		posEnable = TIM_CCER_CC3E;
	}
	else
	{
		pCCMR = &pTIMx->CCMR2;
		posSelect = TIM_CCMR2_CC4S;
		posPSC = TIM_CCMR2_IC4PSC;
		posFilter = TIM_CCMR2_IC4F;
		posPolarity = TIM_CCER_CC4P;
		posEnable = TIM_CCER_CC4E;
	}

	//1. CCxS = 01 maps the channel onto its own input, ICxPSC divides it and ICxF filters it

	ret = ModifyField(pCCMR, posSelect, 2U, TIM_IC_MODE_DIRECT);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(pCCMR, posPSC, 2U, (uint32_t)Prescaler);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(pCCMR, posFilter, 4U, (uint32_t)Filter);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. CCxP selects the edge that latches CCRx and CCxE enables the capture on that input

	ret = PeriEnable(&pTIMx->CCER, posPolarity, Polarity);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pTIMx->CCER, posEnable, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return STATUS_OK;
}

uint32_t TIM_IC_GetCapture(TIM_RegDef_t *pTIMx, uint8_t Channel)
{
	if ((pTIMx == NULL) || (Channel > TIM_CHANNEL_4))
	{
		return 0U;
	}

	return *tim_ccr_ptr(pTIMx, Channel);
}

Status_t TIM_EncoderInterface(TIM_RegDef_t *pTIMx, uint8_t Mode)
{
	Status_t ret;

	if ((pTIMx == NULL) || (Mode < TIM_ENCODER_MODE_TI1) || (Mode > TIM_ENCODER_MODE_TI12))
	{
		return STATUS_ERROR;
	}

	//1. SMS selects the encoder mode, one mode value per counting edge combination

	ret = ModifyField(&pTIMx->SMCR, TIM_SMCR_SMS, 3U, (uint32_t)Mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. both channels become inputs (CCxS = 01) with a rising edge polarity, which is what
	// the encoder mode needs on TI1 and TI2

	ret = ModifyField(&pTIMx->CCMR1, TIM_CCMR1_CC1S, 2U, TIM_IC_MODE_DIRECT);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pTIMx->CCMR1, TIM_CCMR1_CC2S, 2U, TIM_IC_MODE_DIRECT);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pTIMx->CCER, TIM_CCER_CC1P, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeriEnable(&pTIMx->CCER, TIM_CCER_CC2P, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return STATUS_OK;
}

Status_t TIM_InterruptControl(TIM_RegDef_t *pTIMx, uint32_t Interrupt, uint8_t EnorDi)
{
	// an unknown bit would arm or drop an unrelated DIER line, so the mask is checked first
	if ((pTIMx == NULL) ||
		((Interrupt & ~(TIM_IT_UPDATE | TIM_IT_CC1 | TIM_IT_CC2 | TIM_IT_CC3 | TIM_IT_CC4)) != 0U))
	{
		return STATUS_ERROR;
	}

	// the enable is a group of DIER bits, so it goes through the mask helper and not PeriEnable
	return PeriControlMask(&pTIMx->DIER, Interrupt, EnorDi);
}

uint8_t TIM_GetFlagStatus(TIM_RegDef_t *pTIMx, uint32_t Flag)
{
	if (pTIMx == NULL)
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&pTIMx->SR, Flag);
}

Status_t TIM_ClearFlag(TIM_RegDef_t *pTIMx, uint32_t Flag)
{
	if (pTIMx == NULL)
	{
		return STATUS_ERROR;
	}

	return ClearFlag(&pTIMx->SR, Flag);
}

void TIM_CCInterruptHandler(TIM_Handle_t *pTIMHandle, uint8_t Channel)
{
	TIM_RegDef_t *pTIMx;
	uint32_t flag;

	if ((pTIMHandle == NULL) || (pTIMHandle->pTIMx == NULL) || (Channel > TIM_CHANNEL_4))
	{
		return;
	}

	pTIMx = pTIMHandle->pTIMx;

	// CC1IF to CC4IF are consecutive bits, so the channel selects one of the four flag macros
	switch (Channel)
	{
	case TIM_CHANNEL_1:
		flag = TIM_FLAG_CC1;
		break;
	case TIM_CHANNEL_2:
		flag = TIM_FLAG_CC2;
		break;
	case TIM_CHANNEL_3:
		flag = TIM_FLAG_CC3;
		break;
	default: /* TIM_CHANNEL_4, the only value the guard leaves */
		flag = TIM_FLAG_CC4;
		break;
	}

	// CCxIF is cleared here, otherwise the level interrupt re-enters immediately
	if (TIM_GetFlagStatus(pTIMx, flag) == (uint8_t)FLAG_SET)
	{
		(void)TIM_ClearFlag(pTIMx, flag);

		TIM_CaptureCompareCallback(pTIMHandle, Channel);
	}
}

__weak void TIM_UpdateEventCallback(TIM_Handle_t *pTIMHandle)
{
	// The weak default implementation: the application may override this function.
	// The parameter is unused here, so it is discarded to keep -Wunused-parameter clean
	(void)pTIMHandle;
}

__weak void TIM_CaptureCompareCallback(TIM_Handle_t *pTIMHandle, uint8_t Channel)
{
	(void)pTIMHandle;
	(void)Channel;
}

/* @brief Returns the CCRx register of a channel, the compare and capture register of that channel. */
static __vo uint32_t *tim_ccr_ptr(TIM_RegDef_t *pTIMx, uint8_t Channel)
{
	switch (Channel)
	{
	case TIM_CHANNEL_1:
		return &pTIMx->CCR1;
	case TIM_CHANNEL_2:
		return &pTIMx->CCR2;
	case TIM_CHANNEL_3:
		return &pTIMx->CCR3;
	default: /* TIM_CHANNEL_4, the only value the callers leave */
		return &pTIMx->CCR4;
	}
}
