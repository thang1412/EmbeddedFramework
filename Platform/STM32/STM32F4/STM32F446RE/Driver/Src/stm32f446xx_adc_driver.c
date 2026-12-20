/**
 * @file    stm32f446xx_adc_driver.c
 * @brief   STM32F446RE ADC driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_adc_driver.h"

#include <stdbool.h>

static void adc_stabilization_delay(void);
static bool adc_instance_valid(const ADC_RegDef_t *adc_regs);
static void adc_notify(ADC_Handle_t *adc_handle, uint8_t event);

/* One entry per instance: ADC1, ADC2 and ADC3 all hang on APB2 */

static const PeripheralClock_t sAdcClockTable[] =
{
	{ ADC1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_ADC1EN, RCC_APB2RSTR_ADC1RST },
	{ ADC2, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_ADC2EN, RCC_APB2RSTR_ADC2RST },
	{ ADC3, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_ADC3EN, RCC_APB2RSTR_ADC3RST },
};

Status_t ADC_PeripheralClockControl(ADC_RegDef_t *adc_regs, uint8_t enable)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!adc_instance_valid(adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_CLOCK_CONTROL(sAdcClockTable, adc_regs, enable);
}

Status_t ADC_Init(ADC_Handle_t *adc_handle)
{
	Status_t ret;
	ADC_RegDef_t *adc_regs;
	ADC_Config_t *cfg;
	uint32_t ch;
	uint32_t shift;
	__vo uint32_t *smpr_reg;

	if ((adc_handle == NULL) || !adc_instance_valid(adc_handle->adc_regs) ||
			(adc_handle->config.resolution > ADC_RES_6BIT) ||
			(adc_handle->config.data_align > ADC_ALIGN_LEFT) ||
			(adc_handle->config.conversion_mode > ADC_CONV_CONTINUOUS) ||
			(adc_handle->config.sample_time > ADC_SAMPLETIME_240CYCLES) ||
			(adc_handle->config.channel > ADC_CHANNEL_MAX))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. the ADC must be clocked before any of its registers is written
	ret = ADC_PeripheralClockControl(adc_handle->adc_regs, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	adc_regs = adc_handle->adc_regs;
	cfg = &adc_handle->config;

	//2. power down and clear all configuration state from any previous session
	ret = PeripheralEnable(&adc_regs->CR2, ADC_CR2_ADON, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}
	adc_regs->CR1 = 0U;
	adc_regs->CR2 = 0U;
	adc_regs->SQR1 = 0U;
	adc_regs->SQR2 = 0U;
	adc_regs->SQR3 = 0U;
	adc_regs->JSQR = 0U;
	adc_regs->SMPR1 = 0U;
	adc_regs->SMPR2 = 0U;

	//3. resolution: RES in CR1 selects the bit width of every result
	ret = ModifyField(&adc_regs->CR1, ADC_CR1_RES, 2U, cfg->resolution & 0x03U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//4. data alignment and conversion mode in CR2
	ret = ModifyField(&adc_regs->CR2, ADC_CR2_ALIGN, 1U, cfg->data_align & 0x01U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&adc_regs->CR2, ADC_CR2_CONT, 1U,
		(cfg->conversion_mode == ADC_CONV_CONTINUOUS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//5. regular sequence: one conversion in SQ1; L in SQR1 stays zero
	ret = ModifyField(&adc_regs->SQR3, ADC_SQR3_SQ1, 5U, cfg->channel & 0x1FU);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//6. sampling time of that channel
	ch = cfg->channel;
	if (ch < 9U)
	{
		smpr_reg = &adc_regs->SMPR2;
		shift = 3U * ch;
	}
	else
	{
		smpr_reg = &adc_regs->SMPR1;
		shift = 3U * (ch - 9U);
	}
	ret = ModifyField(smpr_reg, shift, 3U, cfg->sample_time & 0x07U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//7. leave the ADC powered off until ADC_PeripheralControl turns it on
	return STATUS_OK;
}

Status_t ADC_DeInit(ADC_RegDef_t *adc_regs)
{
	if (!adc_instance_valid(adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_RESET(sAdcClockTable, adc_regs);
}

Status_t ADC_PeripheralControl(ADC_RegDef_t *adc_regs, uint8_t enable)
{
	Status_t ret;

	if (!adc_instance_valid(adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeripheralEnable(&adc_regs->CR2, ADC_CR2_ADON, enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// tSTAB: after ADON is set the reference manual requires this delay before a conversion
	if (enable == ENABLE)
	{
		adc_stabilization_delay();
	}

	return STATUS_OK;
}

Status_t ADC_ClockPrescalerConfig(uint8_t prescaler)
{
	if (prescaler > ADC_CLK_DIV8)
	{
		return STATUS_INVALID_PARAM;
	}

	// ADCPRE divides PCLK2 for the whole ADC group; the field is in the shared CCR
	return ModifyField(&ADC_COMMON->CCR, ADC_CCR_ADCPRE, 2U, prescaler);
}

Status_t ADC_MultiModeConfig(uint8_t mode, uint8_t delay, uint8_t dma_mode)
{
	Status_t ret;

	if ((delay > 15U) || (dma_mode > ADC_MULTI_DMA_MODE3))
	{
		return STATUS_INVALID_PARAM;
	}

	// MULTI is not a contiguous enum, so only the encodings the F446 supports are accepted
	switch (mode)
	{
	case ADC_MULTI_INDEPENDENT:
	case ADC_MULTI_DUAL_RG:
	case ADC_MULTI_DUAL_RG_INJ:
	case ADC_MULTI_DUAL_INJ:
	case ADC_MULTI_TRIPLE_RG:
	case ADC_MULTI_TRIPLE_RG_INJ:
	case ADC_MULTI_TRIPLE_INJ:
	case ADC_MULTI_DUAL_INTERLEAVED:
	case ADC_MULTI_TRIPLE_INTERLEAVED:
		break;
	default:
		return STATUS_INVALID_PARAM;
	}

	//1. MULTI joins the converters, DELAY is the inter-converter delay, MDMA the group DMA mode
	ret = ModifyField(&ADC_COMMON->CCR, ADC_CCR_MULTI, 5U, mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&ADC_COMMON->CCR, ADC_CCR_DELAY, 4U, delay);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return ModifyField(&ADC_COMMON->CCR, ADC_CCR_DMA, 2U, dma_mode);
}

Status_t ADC_SequenceConfig(ADC_RegDef_t *adc_regs, const ADC_SequenceConfig_t *seq_regs)
{
	uint32_t i;
	Status_t ret;

	if (!adc_instance_valid(adc_regs) || (seq_regs == NULL) || (seq_regs->channels == NULL) ||
			(seq_regs->length == 0U) || (seq_regs->length > 16U))
	{
		return STATUS_INVALID_PARAM;
	}

	// the whole array is range-checked first, so a bad channel cannot leave a half-programmed
	// sequence behind
	for (i = 0U; i < seq_regs->length; i++)
	{
		if (seq_regs->channels[i] > ADC_CHANNEL_MAX)
		{
			return STATUS_INVALID_PARAM;
		}
	}

	//1. every SQ field and L go back to 0 before the new sequence is written
	adc_regs->SQR1 = 0;
	adc_regs->SQR2 = 0;
	adc_regs->SQR3 = 0;

	//2. sequence length L in SQR1 [23:20], programmed as length - 1
	ret = ModifyField(&adc_regs->SQR1, ADC_SQR1_L, 4U, seq_regs->length - 1U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. SQ1..SQ6 live in SQR3, SQ7..SQ12 in SQR2 and SQ13..SQ16 in SQR1, 5 bits each
	for (i = 0U; i < seq_regs->length; i++)
	{
		__vo uint32_t *sqr_reg;
		uint32_t shift;

		if (i < 6U)
		{
			sqr_reg = &adc_regs->SQR3;
			shift = 5 * i;
		}
		else if (i < 12U)
		{
			sqr_reg = &adc_regs->SQR2;
			shift = 5 * (i - 6);
		}
		else
		{
			sqr_reg = &adc_regs->SQR1;
			shift = 5 * (i - 12);
		}

		ret = ModifyField(sqr_reg, shift, 5U, seq_regs->channels[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t ADC_ScanModeConfig(ADC_RegDef_t *adc_regs, uint8_t enable)
{
	if (!adc_instance_valid(adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&adc_regs->CR1, ADC_CR1_SCAN, enable);
}

Status_t ADC_StartConversion(ADC_RegDef_t *adc_regs)
{
	if (!adc_instance_valid(adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	// SWSTART in CR2 is the software trigger for the regular channel.
	return PeripheralEnable(&adc_regs->CR2, ADC_CR2_SWSTART, ENABLE);
}

uint16_t ADC_ReadData(ADC_RegDef_t *adc_regs)
{
	if (!adc_instance_valid(adc_regs))
	{
		return ADC_DATA_INVALID;
	}

	// reading DR returns the result and clears EOC, readying the next conversion
	return (uint16_t)(adc_regs->DR & 0xFFFF);
}

uint32_t ADC_ReadCommonData(void)
{
	// CDR holds the packed results of the multi-mode regular group; the read changes nothing
	return ADC_COMMON->CDR;
}

Status_t ADC_InjectedConfig(ADC_RegDef_t *adc_regs, const ADC_InjectedConfig_t *inj_regs)
{
	uint32_t i;
	Status_t ret;

	if (!adc_instance_valid(adc_regs) || (inj_regs == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	// every channel and sample time is range-checked before the first write, so a bad entry
	// cannot leave the injected group half-programmed
	for (i = 0U; i < 4U; i++)
	{
		if ((inj_regs->channel[i] > ADC_CHANNEL_MAX) || (inj_regs->sample_time[i] > ADC_SAMPLETIME_240CYCLES))
		{
			return STATUS_INVALID_PARAM;
		}
	}

	//1. clear stale injected sequence fields, then set JL = 3 for all four channels
	adc_regs->JSQR = 0U;
	ret = ModifyField(&adc_regs->JSQR, ADC_JSQR_JL, 2U, 3U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	for (i = 0U; i < 4U; i++)
	{
		__vo uint32_t *smpr_reg;
		uint32_t sh;

		//2. JSQ1..JSQ4 are 5-bit fields at 5 * i of JSQR
		ret = ModifyField(&adc_regs->JSQR, (5 * i), 5U, inj_regs->channel[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//3. the sample time of a channel lives in SMPR2 for channels 0..8 and SMPR1 above
		if (inj_regs->channel[i] < 9U)
		{
			smpr_reg = &adc_regs->SMPR2;
			sh = 3 * inj_regs->channel[i];
		}
		else
		{
			smpr_reg = &adc_regs->SMPR1;
			sh = 3 * (inj_regs->channel[i] - 9);
		}

		ret = ModifyField(smpr_reg, sh, 3U, inj_regs->sample_time[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t ADC_StartInjectedConversion(ADC_RegDef_t *adc_regs)
{
	if (!adc_instance_valid(adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	// JSWSTART in CR2 is the software trigger of the injected group
	return PeripheralEnable(&adc_regs->CR2, ADC_CR2_JSWSTART, ENABLE);
}

uint16_t ADC_ReadInjectedData(ADC_RegDef_t *adc_regs, uint8_t injected_channel)
{
	__vo uint32_t *jdr_reg[4];

	// the port is validated before its registers are addressed, so no JDR is formed on NULL
	if (!adc_instance_valid(adc_regs) || (injected_channel < 1U) || (injected_channel > 4U))
	{
		return ADC_DATA_INVALID;
	}

	jdr_reg[0] = &adc_regs->JDR1;
	jdr_reg[1] = &adc_regs->JDR2;
	jdr_reg[2] = &adc_regs->JDR3;
	jdr_reg[3] = &adc_regs->JDR4;

	return (uint16_t)*jdr_reg[injected_channel - 1U];
}

Status_t ADC_InterruptControl(ADC_RegDef_t *adc_regs, uint32_t interrupt, uint8_t enable)
{
	// an unknown bit would land in an unrelated CR1 field, so the mask is checked first
	if (!adc_instance_valid(adc_regs) || (interrupt == 0U) ||
			((interrupt & ~(ADC_IT_EOC | ADC_IT_JEOC | ADC_IT_OVR)) != 0U) ||
			((enable != ENABLE) && (enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	// the enables are CR1 bits taken as one mask, so they go through the mask helper
	return PeripheralControlMask(&adc_regs->CR1, interrupt, enable);
}

Status_t ADC_AnalogWatchdogConfig(ADC_RegDef_t *adc_regs, uint8_t channel, uint8_t regular,
	uint8_t injected)
{
	Status_t ret;

	if (!adc_instance_valid(adc_regs) || (channel > ADC_CHANNEL_MAX) ||
			((regular != ENABLE) && (regular != DISABLE)) ||
			((injected != ENABLE) && (injected != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. AWDCH selects the watched channel, 5 bits wide
	ret = ModifyField(&adc_regs->CR1, ADC_CR1_AWDCH, 5U, channel);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. AWDSGL keeps the watchdog on that single channel instead of every channel
	ret = PeripheralEnable(&adc_regs->CR1, ADC_CR1_AWDSGL, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. AWDEN and JAWDEN decide which group the watchdog watches
	ret = PeripheralEnable(&adc_regs->CR1, ADC_CR1_AWDEN, regular);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeripheralEnable(&adc_regs->CR1, ADC_CR1_JAWDEN, injected);
}

uint8_t ADC_GetAnalogWatchdogFlag(ADC_RegDef_t *adc_regs)
{
	if (!adc_instance_valid(adc_regs))
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&adc_regs->SR, ADC_FLAG_AWD);
}

Status_t ADC_ClearAnalogWatchdogFlag(ADC_RegDef_t *adc_regs)
{
	if (!adc_instance_valid(adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	// AWD is rc_w0, so the shared ClearFlag write is exactly the acknowledge the RM asks for
	return ClearFlag(&adc_regs->SR, ADC_FLAG_AWD);
}

Status_t ADC_ClearFlag(ADC_RegDef_t *adc_regs, uint32_t flag)
{
	if (!adc_instance_valid(adc_regs) || (flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// All ADC_SR flags are rc_w0, so writing 0 to the selected bits clears them.
	return ClearFlag(&adc_regs->SR, flag);
}

Status_t ADC_DMAConfig(ADC_RegDef_t *adc_regs, uint8_t enable, uint8_t dma_disable_selection)
{
	Status_t ret;

	if (!adc_instance_valid(adc_regs) ||
			((enable != ENABLE) && (enable != DISABLE)) ||
			((dma_disable_selection != ENABLE) && (dma_disable_selection != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeripheralEnable(&adc_regs->CR2, ADC_CR2_DMA, enable);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeripheralEnable(&adc_regs->CR2, ADC_CR2_DDS, dma_disable_selection);
}

Status_t ADC_EnableTemperatureSensor(void)
{
	// TSVREFE lives in the shared ADC_CCR; the instance is a fixed address, so only the bit is
	// validated by the primitive
	return PeripheralEnable(&ADC_COMMON->CCR, ADC_CCR_TSVREFE, ENABLE);
}

Status_t ADC_DisableTemperatureSensor(void)
{
	return PeripheralEnable(&ADC_COMMON->CCR, ADC_CCR_TSVREFE, DISABLE);
}

void ADC_IRQHandling(ADC_Handle_t *adc_handle)
{
	ADC_RegDef_t *adc_regs;
	uint32_t sr;
	uint32_t cr1;

	if ((adc_handle == NULL) || !adc_instance_valid(adc_handle->adc_regs))
	{
		return;
	}

	adc_regs = adc_handle->adc_regs;
	sr = adc_regs->SR;
	cr1 = adc_regs->CR1;

	// EOC: callback reads the result and clears EOC; only report when EOCIE is set.
	if (((sr & ADC_FLAG_EOC) != 0U) && ((cr1 & ADC_IT_EOC) != 0U))
	{
		adc_notify(adc_handle, ADC_EVENT_EOC);
	}

	// JEOC: injected conversion completed; only report when JEOCIE is set.
	if (((sr & ADC_FLAG_JEOC) != 0U) && ((cr1 & ADC_IT_JEOC) != 0U))
	{
		(void)ClearFlag(&adc_regs->SR, ADC_FLAG_JEOC);
		adc_notify(adc_handle, ADC_EVENT_JEOC);
	}

	// OVR: report and clear the rc_w0 OVR flag; reading DR clears EOC, not OVR.
	if (((sr & ADC_FLAG_OVR) != 0U) && ((cr1 & ADC_IT_OVR) != 0U))
	{
		(void)ClearFlag(&adc_regs->SR, ADC_FLAG_OVR);
		adc_notify(adc_handle, ADC_EVENT_OVR);
	}
}

__weak void ADC_ApplicationEventCallback(ADC_Handle_t *adc_handle, uint8_t event)
{
	(void)adc_handle;
	(void)event;
}

Status_t ADC_RegisterEventCallback(ADC_Handle_t *adc_handle, ADC_EventCallback_t callback,
	void *user_context)
{
	uint32_t primask;

	if ((adc_handle == NULL) || !adc_instance_valid(adc_handle->adc_regs))
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	adc_handle->event_callback = callback;
	adc_handle->user_context = (callback != NULL) ? user_context : NULL;
	Driver_ExitCriticalSection(primask);
	return STATUS_OK;
}

/* @brief Reports whether adc_regs names one of ADC1..ADC3. */
static bool adc_instance_valid(const ADC_RegDef_t *adc_regs)
{
	uint32_t i;

	if (adc_regs == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(sAdcClockTable) / sizeof(sAdcClockTable[0])); i++)
	{
		if (adc_regs == (const ADC_RegDef_t *)sAdcClockTable[i].peripheral)
		{
			return true;
		}
	}

	return false;
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void adc_notify(ADC_Handle_t *adc_handle, uint8_t event)
{
	if (adc_handle->event_callback != NULL)
	{
		adc_handle->event_callback(adc_handle->user_context, adc_handle, event);
	}
	else
	{
		ADC_ApplicationEventCallback(adc_handle, event);
	}
}

/* @brief Busy-waits the ADC stabilization time, tSTAB, in core cycles. */
static void adc_stabilization_delay(void)
{
	uint32_t cycles = (RCC_GetHCLKValue() / 1000000) * ADC_STAB_DELAY_US;

	while (cycles > 0U)
	{
		STM32F446_ASM_NOP();
		cycles--;
	}
}
