/**
 * @file    stm32f446xx_tim_driver.c
 * @brief   STM32F446RE TIM driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_tim_driver.h"

#include <stdbool.h>

#define TIM_INSTANCE_WIDTH32_MAX		0xFFFFFFFFU
#define TIM_INSTANCE_WIDTH16_MAX		0xFFFFU
#define TIM_PRESCALER_MAX				0xFFFFU
#define TIM_REPETITION_MAX				0xFFU
#define TIM_DEADTIME_MAX				0xFFU
#define TIM_OC_MODE_RESERVED_4			4U
#define TIM_OC_MODE_RESERVED_5			5U

static __vo uint32_t *tim_ccr_ptr(TIM_RegDef_t *pTIMx, uint8_t Channel);
static bool tim_instance_valid(const TIM_RegDef_t *pTIMx);
static bool tim_is_advanced(const TIM_RegDef_t *pTIMx);
static uint32_t tim_period_max(const TIM_RegDef_t *pTIMx);
static void tim_notify(TIM_Handle_t *pTIMHandle, uint8_t Event, uint8_t Channel);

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
	if (!tim_instance_valid(pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_CLOCK_CONTROL(TIM_ClockTable, pTIMx, EnorDi);
}

Status_t TIM_Init(TIM_Handle_t *pTIMHandle)
{
	Status_t ret;
	uint32_t tempreg = 0U;
	TIM_RegDef_t *pTIMx;

	if ((pTIMHandle == NULL) || !tim_instance_valid(pTIMHandle->pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	pTIMx = pTIMHandle->pTIMx;
	if ((pTIMHandle->TIM_Config.TIM_CounterMode > TIM_COUNTER_MODE_CENTER3) ||
			(pTIMHandle->TIM_Config.TIM_ClockDivision > TIM_CLOCK_DIVISION_DIV4) ||
			(pTIMHandle->TIM_Config.TIM_Prescaler > TIM_PRESCALER_MAX) ||
			(pTIMHandle->TIM_Config.TIM_Period > tim_period_max(pTIMx)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. the timer must be clocked before any of its registers is written
	ret = TIM_PeriClockControl(pTIMx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. stop the counter and drop configuration a previous session left behind
	pTIMx->CR1 = 0U;
	pTIMx->CR2 = 0U;
	pTIMx->SMCR = 0U;
	pTIMx->DIER = 0U;
	pTIMx->CCER = 0U;
	pTIMx->CCMR1 = 0U;
	pTIMx->CCMR2 = 0U;
	if (tim_is_advanced(pTIMx))
	{
		pTIMx->RCR = 0U;
		pTIMx->BDTR = 0U;
	}

	//3. prescaler and auto-reload are written before the update event loads them
	pTIMx->PSC = pTIMHandle->TIM_Config.TIM_Prescaler;
	pTIMx->ARR = pTIMHandle->TIM_Config.TIM_Period;

	//4. counter mode, clock division and ARPE; CEN stays clear
	tempreg |= (pTIMHandle->TIM_Config.TIM_CounterMode & 0x03U) << TIM_CR1_CMS;
	tempreg |= (pTIMHandle->TIM_Config.TIM_ClockDivision & 0x03U) << TIM_CR1_CKD;
	tempreg |= (1U << TIM_CR1_ARPE);
	pTIMx->CR1 = tempreg;

	//5. force an update so PSC and ARR take effect, then clear the generated UIF
	pTIMx->EGR = (1U << TIM_EGR_UG);
	pTIMx->SR = 0U;

	return STATUS_OK;
}

Status_t TIM_DeInit(TIM_RegDef_t *pTIMx)
{
	if (!tim_instance_valid(pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_RESET(TIM_ClockTable, pTIMx);
}

Status_t TIM_SetPrescaler(TIM_RegDef_t *pTIMx, uint32_t Prescaler)
{
	if (!tim_instance_valid(pTIMx) || (Prescaler > TIM_PRESCALER_MAX))
	{
		return STATUS_INVALID_PARAM;
	}

	pTIMx->PSC = Prescaler;
	return STATUS_OK;
}

Status_t TIM_SetAutoReload(TIM_RegDef_t *pTIMx, uint32_t AutoReload)
{
	if (!tim_instance_valid(pTIMx) || (AutoReload > tim_period_max(pTIMx)))
	{
		return STATUS_INVALID_PARAM;
	}

	pTIMx->ARR = AutoReload;
	return STATUS_OK;
}

Status_t TIM_GenerateUpdateEvent(TIM_RegDef_t *pTIMx)
{
	if (!tim_instance_valid(pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pTIMx->EGR, TIM_EGR_UG, ENABLE);
}

Status_t TIM_CounterControl(TIM_RegDef_t *pTIMx, uint8_t EnorDi)
{
	if (!tim_instance_valid(pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pTIMx->CR1, TIM_CR1_CEN, EnorDi);
}

Status_t TIM_RepetitionCounterConfig(TIM_RegDef_t *pTIMx, uint32_t Repetition)
{
	if (!tim_instance_valid(pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	if (!tim_is_advanced(pTIMx))
	{
		return STATUS_NOT_SUPPORTED;
	}

	if (Repetition > TIM_REPETITION_MAX)
	{
		return STATUS_INVALID_PARAM;
	}

	pTIMx->RCR = Repetition;
	return STATUS_OK;
}

Status_t TIM_BreakDeadTimeConfig(TIM_RegDef_t *pTIMx, uint32_t DeadTime, uint8_t BreakEnable,
	uint8_t AutomaticOutput)
{
	Status_t ret;

	if (!tim_instance_valid(pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	if (!tim_is_advanced(pTIMx))
	{
		return STATUS_NOT_SUPPORTED;
	}

	if ((DeadTime > TIM_DEADTIME_MAX) ||
			((BreakEnable != ENABLE) && (BreakEnable != DISABLE)) ||
			((AutomaticOutput != ENABLE) && (AutomaticOutput != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. DTG is the 8-bit dead-time field; MOE and the break bits are not touched by this write
	ret = ModifyField(&pTIMx->BDTR, TIM_BDTR_DTG, 8U, DeadTime);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. BKE arms the break input, AOE decides whether MOE comes back after a break
	ret = PeriEnable(&pTIMx->BDTR, TIM_BDTR_BKE, BreakEnable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeriEnable(&pTIMx->BDTR, TIM_BDTR_AOE, AutomaticOutput);
}

Status_t TIM_OC_Init(TIM_RegDef_t *pTIMx, uint8_t Channel, uint8_t Mode, uint32_t Pulse)
{
	__vo uint32_t *pCCMR;
	__vo uint32_t *pCCR;
	uint32_t posMode, posPE, posEnable;
	Status_t ret;

	if (!tim_instance_valid(pTIMx) || (Channel > TIM_CHANNEL_4) ||
			(Mode > TIM_OC_MODE_PWM2) ||
			(Mode == TIM_OC_MODE_RESERVED_4) || (Mode == TIM_OC_MODE_RESERVED_5) ||
			(Pulse > tim_period_max(pTIMx)))
	{
		return STATUS_INVALID_PARAM;
	}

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

	ret = ModifyField(pCCMR, posMode, 3U, (uint32_t)Mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Load the initial compare value while preload is still disabled so the first
	// PWM period does not start with the reset CCR value; later updates go through
	// the preload path enabled below.
	*pCCR = Pulse;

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

	return STATUS_OK;
}

Status_t TIM_OC_SetPulse(TIM_RegDef_t *pTIMx, uint8_t Channel, uint32_t Pulse)
{
	if (!tim_instance_valid(pTIMx) || (Channel > TIM_CHANNEL_4) ||
			(Pulse > tim_period_max(pTIMx)))
	{
		return STATUS_INVALID_PARAM;
	}

	*tim_ccr_ptr(pTIMx, Channel) = Pulse;
	return STATUS_OK;
}

Status_t TIM_PWM_Init(TIM_Handle_t *pTIMHandle, uint8_t Channel, uint8_t Mode, uint32_t Pulse)
{
	Status_t ret;

	if ((pTIMHandle == NULL) || !tim_instance_valid(pTIMHandle->pTIMx) ||
			(Channel > TIM_CHANNEL_4) || ((Mode != TIM_OC_MODE_PWM1) && (Mode != TIM_OC_MODE_PWM2)) ||
			(Pulse > tim_period_max(pTIMHandle->pTIMx)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = TIM_Init(pTIMHandle);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = TIM_OC_Init(pTIMHandle->pTIMx, Channel, Mode, Pulse);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	if (tim_is_advanced(pTIMHandle->pTIMx))
	{
		ret = PeriEnable(&pTIMHandle->pTIMx->BDTR, TIM_BDTR_MOE, ENABLE);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t TIM_IC_Init(TIM_RegDef_t *pTIMx, uint8_t Channel, uint8_t Polarity, uint8_t Prescaler, uint8_t Filter)
{
	__vo uint32_t *pCCMR;
	uint32_t posSelect, posPSC, posFilter, posPolarity, posEnable;
	Status_t ret;

	if (!tim_instance_valid(pTIMx) || (Channel > TIM_CHANNEL_4) ||
			(Polarity > TIM_IC_POLARITY_FALLING) || (Prescaler > 3U) || (Filter > 15U))
	{
		return STATUS_INVALID_PARAM;
	}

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

	ret = PeriEnable(&pTIMx->CCER, posPolarity, Polarity);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeriEnable(&pTIMx->CCER, posEnable, ENABLE);
}

uint32_t TIM_IC_GetCapture(TIM_RegDef_t *pTIMx, uint8_t Channel)
{
	if (!tim_instance_valid(pTIMx) || (Channel > TIM_CHANNEL_4))
	{
		return 0U;
	}

	return *tim_ccr_ptr(pTIMx, Channel);
}

Status_t TIM_EncoderInterface(TIM_RegDef_t *pTIMx, uint8_t Mode)
{
	Status_t ret;

	if (!tim_instance_valid(pTIMx) || (Mode < TIM_ENCODER_MODE_TI1) || (Mode > TIM_ENCODER_MODE_TI12))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = ModifyField(&pTIMx->SMCR, TIM_SMCR_SMS, 3U, (uint32_t)Mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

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

	return PeriEnable(&pTIMx->CCER, TIM_CCER_CC2P, DISABLE);
}

Status_t TIM_InterruptControl(TIM_RegDef_t *pTIMx, uint32_t Interrupt, uint8_t EnorDi)
{
	if (!tim_instance_valid(pTIMx) || (Interrupt == 0U) ||
			((Interrupt & ~(TIM_IT_UPDATE | TIM_IT_CC1 | TIM_IT_CC2 | TIM_IT_CC3 | TIM_IT_CC4)) != 0U) ||
			((EnorDi != ENABLE) && (EnorDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriControlMask(&pTIMx->DIER, Interrupt, EnorDi);
}

uint8_t TIM_GetFlagStatus(TIM_RegDef_t *pTIMx, uint32_t Flag)
{
	if (!tim_instance_valid(pTIMx))
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&pTIMx->SR, Flag);
}

Status_t TIM_ClearFlag(TIM_RegDef_t *pTIMx, uint32_t Flag)
{
	if (!tim_instance_valid(pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	return ClearFlag(&pTIMx->SR, Flag);
}

void TIM_CCInterruptHandler(TIM_Handle_t *pTIMHandle, uint8_t Channel)
{
	TIM_RegDef_t *pTIMx;
	uint32_t flag;
	uint32_t enable;
	Status_t ret;

	if ((pTIMHandle == NULL) || !tim_instance_valid(pTIMHandle->pTIMx) ||
			(Channel > TIM_CHANNEL_4))
	{
		return;
	}

	pTIMx = pTIMHandle->pTIMx;
	switch (Channel)
	{
	case TIM_CHANNEL_1:
		flag = TIM_FLAG_CC1;
		enable = TIM_IT_CC1;
		break;
	case TIM_CHANNEL_2:
		flag = TIM_FLAG_CC2;
		enable = TIM_IT_CC2;
		break;
	case TIM_CHANNEL_3:
		flag = TIM_FLAG_CC3;
		enable = TIM_IT_CC3;
		break;
	default:
		flag = TIM_FLAG_CC4;
		enable = TIM_IT_CC4;
		break;
	}

	if ((pTIMx->SR & flag) == 0U)
	{
		return;
	}

	if ((pTIMx->DIER & enable) == 0U)
	{
		return;
	}

	ret = ClearFlag(&pTIMx->SR, flag);
	if (ret != STATUS_OK)
	{
		return;
	}

	tim_notify(pTIMHandle, TIM_EVENT_CAPTURE_COMPARE, Channel);
}

void TIM_UpdateInterruptHandler(TIM_Handle_t *pTIMHandle)
{
	TIM_RegDef_t *pTIMx;
	Status_t ret;

	if ((pTIMHandle == NULL) || !tim_instance_valid(pTIMHandle->pTIMx))
	{
		return;
	}

	pTIMx = pTIMHandle->pTIMx;
	if (((pTIMx->SR & TIM_FLAG_UPDATE) == 0U) || ((pTIMx->DIER & TIM_IT_UPDATE) == 0U))
	{
		return;
	}

	ret = ClearFlag(&pTIMx->SR, TIM_FLAG_UPDATE);
	if (ret != STATUS_OK)
	{
		return;
	}

	tim_notify(pTIMHandle, TIM_EVENT_UPDATE, 0U);
}

Status_t TIM_RegisterCallback(TIM_Handle_t *pTIMHandle, TIM_Callback_t pCallback,
	void *pUserContext)
{
	uint32_t primask;

	if ((pTIMHandle == NULL) || !tim_instance_valid(pTIMHandle->pTIMx))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	pTIMHandle->callback = pCallback;
	pTIMHandle->user_context = (pCallback != NULL) ? pUserContext : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

__weak void TIM_UpdateEventCallback(TIM_Handle_t *pTIMHandle)
{
	(void)pTIMHandle;
}

__weak void TIM_CaptureCompareCallback(TIM_Handle_t *pTIMHandle, uint8_t Channel)
{
	(void)pTIMHandle;
	(void)Channel;
}

/* @brief Returns the CCRx register of a channel. */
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
	default:
		return &pTIMx->CCR4;
	}
}

/* @brief Reports whether pTIMx names one of the TIM1..TIM14 instances. */
static bool tim_instance_valid(const TIM_RegDef_t *pTIMx)
{
	uint32_t i;

	if (pTIMx == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(TIM_ClockTable) / sizeof(TIM_ClockTable[0])); i++)
	{
		if (pTIMx == (const TIM_RegDef_t *)TIM_ClockTable[i].pPeriph)
		{
			return true;
		}
	}

	return false;
}

/* @brief TIM1 and TIM8 are the two advanced-control instances with BDTR/RCR. */
static bool tim_is_advanced(const TIM_RegDef_t *pTIMx)
{
	return (pTIMx == TIM1) || (pTIMx == TIM8);
}

/* @brief TIM2 and TIM5 have 32-bit ARR/CCR registers; all others are 16-bit. */
static uint32_t tim_period_max(const TIM_RegDef_t *pTIMx)
{
	return ((pTIMx == TIM2) || (pTIMx == TIM5)) ? TIM_INSTANCE_WIDTH32_MAX : TIM_INSTANCE_WIDTH16_MAX;
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void tim_notify(TIM_Handle_t *pTIMHandle, uint8_t Event, uint8_t Channel)
{
	if (pTIMHandle->callback != NULL)
	{
		pTIMHandle->callback(pTIMHandle->user_context, pTIMHandle, Event, Channel);
	}
	else if (Event == TIM_EVENT_UPDATE)
	{
		TIM_UpdateEventCallback(pTIMHandle);
	}
	else
	{
		TIM_CaptureCompareCallback(pTIMHandle, Channel);
	}
}
