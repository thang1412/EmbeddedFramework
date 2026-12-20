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

static __vo uint32_t *tim_ccr_ptr(TIM_RegDef_t *tim_regs, uint8_t channel);
static bool tim_instance_valid(const TIM_RegDef_t *tim_regs);
static bool tim_is_advanced(const TIM_RegDef_t *tim_regs);
static uint32_t tim_period_max(const TIM_RegDef_t *tim_regs);
static void tim_notify(TIM_Handle_t *tim_handle, uint8_t event, uint8_t channel);

/* One entry per instance: TIM1 and TIM8 to TIM11 hang on APB2, the rest on APB1 */
static const PeripheralClock_t sTimClockTable[] =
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

Status_t TIM_PeripheralClockControl(TIM_RegDef_t *tim_regs, uint8_t enable)
{
	if (!tim_instance_valid(tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_CLOCK_CONTROL(sTimClockTable, tim_regs, enable);
}

Status_t TIM_Init(TIM_Handle_t *tim_handle)
{
	Status_t ret;
	uint32_t tempreg = 0U;
	TIM_RegDef_t *tim_regs;

	if ((tim_handle == NULL) || !tim_instance_valid(tim_handle->tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	tim_regs = tim_handle->tim_regs;
	if ((tim_handle->config.counter_mode > TIM_COUNTER_MODE_CENTER3) ||
			(tim_handle->config.clock_division > TIM_CLOCK_DIVISION_DIV4) ||
			(tim_handle->config.prescaler > TIM_PRESCALER_MAX) ||
			(tim_handle->config.period > tim_period_max(tim_regs)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. the timer must be clocked before any of its registers is written
	ret = TIM_PeripheralClockControl(tim_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. stop the counter and drop configuration a previous session left behind
	tim_regs->CR1 = 0U;
	tim_regs->CR2 = 0U;
	tim_regs->SMCR = 0U;
	tim_regs->DIER = 0U;
	tim_regs->CCER = 0U;
	tim_regs->CCMR1 = 0U;
	tim_regs->CCMR2 = 0U;
	if (tim_is_advanced(tim_regs))
	{
		tim_regs->RCR = 0U;
		tim_regs->BDTR = 0U;
	}

	//3. prescaler and auto-reload are written before the update event loads them
	tim_regs->PSC = tim_handle->config.prescaler;
	tim_regs->ARR = tim_handle->config.period;

	//4. counter mode, clock division and ARPE; CEN stays clear
	tempreg |= (tim_handle->config.counter_mode & 0x03U) << TIM_CR1_CMS;
	tempreg |= (tim_handle->config.clock_division & 0x03U) << TIM_CR1_CKD;
	tempreg |= (1U << TIM_CR1_ARPE);
	tim_regs->CR1 = tempreg;

	//5. force an update so PSC and ARR take effect, then clear the generated UIF
	tim_regs->EGR = (1U << TIM_EGR_UG);
	tim_regs->SR = 0U;

	return STATUS_OK;
}

Status_t TIM_DeInit(TIM_RegDef_t *tim_regs)
{
	if (!tim_instance_valid(tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_RESET(sTimClockTable, tim_regs);
}

Status_t TIM_SetPrescaler(TIM_RegDef_t *tim_regs, uint32_t prescaler)
{
	if (!tim_instance_valid(tim_regs) || (prescaler > TIM_PRESCALER_MAX))
	{
		return STATUS_INVALID_PARAM;
	}

	tim_regs->PSC = prescaler;
	return STATUS_OK;
}

Status_t TIM_SetAutoReload(TIM_RegDef_t *tim_regs, uint32_t auto_reload)
{
	if (!tim_instance_valid(tim_regs) || (auto_reload > tim_period_max(tim_regs)))
	{
		return STATUS_INVALID_PARAM;
	}

	tim_regs->ARR = auto_reload;
	return STATUS_OK;
}

Status_t TIM_GenerateUpdateEvent(TIM_RegDef_t *tim_regs)
{
	if (!tim_instance_valid(tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&tim_regs->EGR, TIM_EGR_UG, ENABLE);
}

Status_t TIM_CounterControl(TIM_RegDef_t *tim_regs, uint8_t enable)
{
	if (!tim_instance_valid(tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&tim_regs->CR1, TIM_CR1_CEN, enable);
}

Status_t TIM_RepetitionCounterConfig(TIM_RegDef_t *tim_regs, uint32_t repetition)
{
	if (!tim_instance_valid(tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	if (!tim_is_advanced(tim_regs))
	{
		return STATUS_NOT_SUPPORTED;
	}

	if (repetition > TIM_REPETITION_MAX)
	{
		return STATUS_INVALID_PARAM;
	}

	tim_regs->RCR = repetition;
	return STATUS_OK;
}

Status_t TIM_BreakDeadTimeConfig(TIM_RegDef_t *tim_regs, uint32_t dead_time, uint8_t break_enable,
	uint8_t automatic_output)
{
	Status_t ret;

	if (!tim_instance_valid(tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	if (!tim_is_advanced(tim_regs))
	{
		return STATUS_NOT_SUPPORTED;
	}

	if ((dead_time > TIM_DEADTIME_MAX) ||
			((break_enable != ENABLE) && (break_enable != DISABLE)) ||
			((automatic_output != ENABLE) && (automatic_output != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. DTG is the 8-bit dead-time field; MOE and the break bits are not touched by this write
	ret = ModifyField(&tim_regs->BDTR, TIM_BDTR_DTG, 8U, dead_time);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. BKE arms the break input, AOE decides whether MOE comes back after a break
	ret = PeripheralEnable(&tim_regs->BDTR, TIM_BDTR_BKE, break_enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeripheralEnable(&tim_regs->BDTR, TIM_BDTR_AOE, automatic_output);
}

Status_t TIM_OC_Init(TIM_RegDef_t *tim_regs, uint8_t channel, uint8_t mode, uint32_t pulse)
{
	__vo uint32_t *ccmr_reg;
	__vo uint32_t *ccr_reg;
	uint32_t pos_mode;
	uint32_t pos_pe;
	uint32_t pos_enable;
	Status_t ret;

	if (!tim_instance_valid(tim_regs) || (channel > TIM_CHANNEL_4) ||
			(mode > TIM_OC_MODE_PWM2) ||
			(mode == TIM_OC_MODE_RESERVED_4) || (mode == TIM_OC_MODE_RESERVED_5) ||
			(pulse > tim_period_max(tim_regs)))
	{
		return STATUS_INVALID_PARAM;
	}

	if (channel == TIM_CHANNEL_1)
	{
		ccmr_reg = &tim_regs->CCMR1;
		ccr_reg = &tim_regs->CCR1;
		pos_mode = TIM_CCMR1_OC1M;
		pos_pe = TIM_CCMR1_OC1PE;
		pos_enable = TIM_CCER_CC1E;
	}
	else if (channel == TIM_CHANNEL_2)
	{
		ccmr_reg = &tim_regs->CCMR1;
		ccr_reg = &tim_regs->CCR2;
		pos_mode = TIM_CCMR1_OC2M;
		pos_pe = TIM_CCMR1_OC2PE;
		pos_enable = TIM_CCER_CC2E;
	}
	else if (channel == TIM_CHANNEL_3)
	{
		ccmr_reg = &tim_regs->CCMR2;
		ccr_reg = &tim_regs->CCR3;
		pos_mode = TIM_CCMR2_OC3M;
		pos_pe = TIM_CCMR2_OC3PE;
		pos_enable = TIM_CCER_CC3E;
	}
	else
	{
		ccmr_reg = &tim_regs->CCMR2;
		ccr_reg = &tim_regs->CCR4;
		pos_mode = TIM_CCMR2_OC4M;
		pos_pe = TIM_CCMR2_OC4PE;
		pos_enable = TIM_CCER_CC4E;
	}

	ret = ModifyField(ccmr_reg, pos_mode, 3U, (uint32_t)mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Load the initial compare value while preload is still disabled so the first
	// PWM period does not start with the reset CCR value; later updates go through
	// the preload path enabled below.
	*ccr_reg = pulse;

	ret = ModifyField(ccmr_reg, pos_pe, 1U, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&tim_regs->CCER, pos_enable, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return STATUS_OK;
}

Status_t TIM_OC_SetPulse(TIM_RegDef_t *tim_regs, uint8_t channel, uint32_t pulse)
{
	if (!tim_instance_valid(tim_regs) || (channel > TIM_CHANNEL_4) ||
			(pulse > tim_period_max(tim_regs)))
	{
		return STATUS_INVALID_PARAM;
	}

	*tim_ccr_ptr(tim_regs, channel) = pulse;
	return STATUS_OK;
}

Status_t TIM_PWM_Init(TIM_Handle_t *tim_handle, uint8_t channel, uint8_t mode, uint32_t pulse)
{
	Status_t ret;

	if ((tim_handle == NULL) || !tim_instance_valid(tim_handle->tim_regs) ||
			(channel > TIM_CHANNEL_4) || ((mode != TIM_OC_MODE_PWM1) && (mode != TIM_OC_MODE_PWM2)) ||
			(pulse > tim_period_max(tim_handle->tim_regs)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = TIM_Init(tim_handle);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = TIM_OC_Init(tim_handle->tim_regs, channel, mode, pulse);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	if (tim_is_advanced(tim_handle->tim_regs))
	{
		ret = PeripheralEnable(&tim_handle->tim_regs->BDTR, TIM_BDTR_MOE, ENABLE);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t TIM_IC_Init(TIM_RegDef_t *tim_regs, uint8_t channel, uint8_t polarity, uint8_t prescaler, uint8_t filter)
{
	__vo uint32_t *ccmr_reg;
	uint32_t pos_select;
	uint32_t pos_psc;
	uint32_t pos_filter;
	uint32_t pos_polarity;
	uint32_t pos_enable;
	Status_t ret;

	if (!tim_instance_valid(tim_regs) || (channel > TIM_CHANNEL_4) ||
			(polarity > TIM_IC_POLARITY_FALLING) || (prescaler > 3U) || (filter > 15U))
	{
		return STATUS_INVALID_PARAM;
	}

	if (channel == TIM_CHANNEL_1)
	{
		ccmr_reg = &tim_regs->CCMR1;
		pos_select = TIM_CCMR1_CC1S;
		pos_psc = TIM_CCMR1_IC1PSC;
		pos_filter = TIM_CCMR1_IC1F;
		pos_polarity = TIM_CCER_CC1P;
		pos_enable = TIM_CCER_CC1E;
	}
	else if (channel == TIM_CHANNEL_2)
	{
		ccmr_reg = &tim_regs->CCMR1;
		pos_select = TIM_CCMR1_CC2S;
		pos_psc = TIM_CCMR1_IC2PSC;
		pos_filter = TIM_CCMR1_IC2F;
		pos_polarity = TIM_CCER_CC2P;
		pos_enable = TIM_CCER_CC2E;
	}
	else if (channel == TIM_CHANNEL_3)
	{
		ccmr_reg = &tim_regs->CCMR2;
		pos_select = TIM_CCMR2_CC3S;
		pos_psc = TIM_CCMR2_IC3PSC;
		pos_filter = TIM_CCMR2_IC3F;
		pos_polarity = TIM_CCER_CC3P;
		pos_enable = TIM_CCER_CC3E;
	}
	else
	{
		ccmr_reg = &tim_regs->CCMR2;
		pos_select = TIM_CCMR2_CC4S;
		pos_psc = TIM_CCMR2_IC4PSC;
		pos_filter = TIM_CCMR2_IC4F;
		pos_polarity = TIM_CCER_CC4P;
		pos_enable = TIM_CCER_CC4E;
	}

	ret = ModifyField(ccmr_reg, pos_select, 2U, TIM_IC_MODE_DIRECT);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(ccmr_reg, pos_psc, 2U, (uint32_t)prescaler);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(ccmr_reg, pos_filter, 4U, (uint32_t)filter);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&tim_regs->CCER, pos_polarity, polarity);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeripheralEnable(&tim_regs->CCER, pos_enable, ENABLE);
}

uint32_t TIM_IC_GetCapture(TIM_RegDef_t *tim_regs, uint8_t channel)
{
	if (!tim_instance_valid(tim_regs) || (channel > TIM_CHANNEL_4))
	{
		return 0U;
	}

	return *tim_ccr_ptr(tim_regs, channel);
}

Status_t TIM_EncoderInterface(TIM_RegDef_t *tim_regs, uint8_t mode)
{
	Status_t ret;

	if (!tim_instance_valid(tim_regs) || (mode < TIM_ENCODER_MODE_TI1) || (mode > TIM_ENCODER_MODE_TI12))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = ModifyField(&tim_regs->SMCR, TIM_SMCR_SMS, 3U, (uint32_t)mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&tim_regs->CCMR1, TIM_CCMR1_CC1S, 2U, TIM_IC_MODE_DIRECT);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&tim_regs->CCMR1, TIM_CCMR1_CC2S, 2U, TIM_IC_MODE_DIRECT);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = PeripheralEnable(&tim_regs->CCER, TIM_CCER_CC1P, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeripheralEnable(&tim_regs->CCER, TIM_CCER_CC2P, DISABLE);
}

Status_t TIM_InterruptControl(TIM_RegDef_t *tim_regs, uint32_t interrupt, uint8_t enable)
{
	if (!tim_instance_valid(tim_regs) || (interrupt == 0U) ||
			((interrupt & ~(TIM_IT_UPDATE | TIM_IT_CC1 | TIM_IT_CC2 | TIM_IT_CC3 | TIM_IT_CC4)) != 0U) ||
			((enable != ENABLE) && (enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralControlMask(&tim_regs->DIER, interrupt, enable);
}

uint8_t TIM_GetFlagStatus(TIM_RegDef_t *tim_regs, uint32_t flag)
{
	if (!tim_instance_valid(tim_regs))
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&tim_regs->SR, flag);
}

Status_t TIM_ClearFlag(TIM_RegDef_t *tim_regs, uint32_t flag)
{
	if (!tim_instance_valid(tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return ClearFlag(&tim_regs->SR, flag);
}

void TIM_CCInterruptHandler(TIM_Handle_t *tim_handle, uint8_t channel)
{
	TIM_RegDef_t *tim_regs;
	uint32_t flag;
	uint32_t enable;
	Status_t ret;

	if ((tim_handle == NULL) || !tim_instance_valid(tim_handle->tim_regs) ||
			(channel > TIM_CHANNEL_4))
	{
		return;
	}

	tim_regs = tim_handle->tim_regs;
	switch (channel)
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

	if ((tim_regs->SR & flag) == 0U)
	{
		return;
	}

	if ((tim_regs->DIER & enable) == 0U)
	{
		return;
	}

	ret = ClearFlag(&tim_regs->SR, flag);
	if (ret != STATUS_OK)
	{
		return;
	}

	tim_notify(tim_handle, TIM_EVENT_CAPTURE_COMPARE, channel);
}

void TIM_UpdateInterruptHandler(TIM_Handle_t *tim_handle)
{
	TIM_RegDef_t *tim_regs;
	Status_t ret;

	if ((tim_handle == NULL) || !tim_instance_valid(tim_handle->tim_regs))
	{
		return;
	}

	tim_regs = tim_handle->tim_regs;
	if (((tim_regs->SR & TIM_FLAG_UPDATE) == 0U) || ((tim_regs->DIER & TIM_IT_UPDATE) == 0U))
	{
		return;
	}

	ret = ClearFlag(&tim_regs->SR, TIM_FLAG_UPDATE);
	if (ret != STATUS_OK)
	{
		return;
	}

	tim_notify(tim_handle, TIM_EVENT_UPDATE, 0U);
}

Status_t TIM_RegisterCallback(TIM_Handle_t *tim_handle, TIM_Callback_t callback,
	void *user_context)
{
	uint32_t primask;

	if ((tim_handle == NULL) || !tim_instance_valid(tim_handle->tim_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	tim_handle->callback = callback;
	tim_handle->user_context = (callback != NULL) ? user_context : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

__weak void TIM_UpdateEventCallback(TIM_Handle_t *tim_handle)
{
	(void)tim_handle;
}

__weak void TIM_CaptureCompareCallback(TIM_Handle_t *tim_handle, uint8_t channel)
{
	(void)tim_handle;
	(void)channel;
}

/* @brief Returns the CCRx register of a channel. */
static __vo uint32_t *tim_ccr_ptr(TIM_RegDef_t *tim_regs, uint8_t channel)
{
	switch (channel)
	{
	case TIM_CHANNEL_1:
		return &tim_regs->CCR1;
	case TIM_CHANNEL_2:
		return &tim_regs->CCR2;
	case TIM_CHANNEL_3:
		return &tim_regs->CCR3;
	default:
		return &tim_regs->CCR4;
	}
}

/* @brief Reports whether tim_regs names one of the TIM1..TIM14 instances. */
static bool tim_instance_valid(const TIM_RegDef_t *tim_regs)
{
	uint32_t i;

	if (tim_regs == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sTimClockTable) / sizeof(sTimClockTable[0])); i++)
	{
		if (tim_regs == (const TIM_RegDef_t *)sTimClockTable[i].peripheral)
		{
			return true;
		}
	}

	return false;
}

/* @brief TIM1 and TIM8 are the two advanced-control instances with BDTR/RCR. */
static bool tim_is_advanced(const TIM_RegDef_t *tim_regs)
{
	return (tim_regs == TIM1) || (tim_regs == TIM8);
}

/* @brief TIM2 and TIM5 have 32-bit ARR/CCR registers; all others are 16-bit. */
static uint32_t tim_period_max(const TIM_RegDef_t *tim_regs)
{
	return ((tim_regs == TIM2) || (tim_regs == TIM5)) ? TIM_INSTANCE_WIDTH32_MAX : TIM_INSTANCE_WIDTH16_MAX;
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void tim_notify(TIM_Handle_t *tim_handle, uint8_t event, uint8_t channel)
{
	if (tim_handle->callback != NULL)
	{
		tim_handle->callback(tim_handle->user_context, tim_handle, event, channel);
	}
	else if (event == TIM_EVENT_UPDATE)
	{
		TIM_UpdateEventCallback(tim_handle);
	}
	else
	{
		TIM_CaptureCompareCallback(tim_handle, channel);
	}
}
