/**
 * @file    stm32f446xx_adc_driver.c
 * @brief   STM32F446RE ADC driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_adc_driver.h"

#include <stdbool.h>

static void adc_stabilization_delay(void);
static bool adc_instance_valid(const ADC_RegDef_t *pADCx);
static void adc_notify(ADC_Handle_t *pADCHandle, uint8_t AppEv);

/* One entry per instance: ADC1, ADC2 and ADC3 all hang on APB2 */

static const PeriClock_t ADC_ClockTable[] =
{
	{ ADC1, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_ADC1EN, RCC_APB2RSTR_ADC1RST },
	{ ADC2, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_ADC2EN, RCC_APB2RSTR_ADC2RST },
	{ ADC3, &RCC->APB2ENR, &RCC->APB2RSTR, RCC_APB2ENR_ADC3EN, RCC_APB2RSTR_ADC3RST },
};

Status_t ADC_PeriClockControl(ADC_RegDef_t *pADCx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (!adc_instance_valid(pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_CLOCK_CONTROL(ADC_ClockTable, pADCx, EnorDi);
}

Status_t ADC_Init(ADC_Handle_t *pADCHandle)
{
	Status_t ret;
	ADC_RegDef_t *pADCx;
	ADC_Config_t *cfg;
	uint32_t ch;
	uint32_t shift;
	__vo uint32_t *pSMPR;

	if ((pADCHandle == NULL) || !adc_instance_valid(pADCHandle->pADCx) ||
			(pADCHandle->ADC_Config.ADC_Resolution > ADC_RES_6BIT) ||
			(pADCHandle->ADC_Config.ADC_DataAlign > ADC_ALIGN_LEFT) ||
			(pADCHandle->ADC_Config.ADC_ConvMode > ADC_CONV_CONTINUOUS) ||
			(pADCHandle->ADC_Config.ADC_SampleTime > ADC_SAMPLETIME_240CYCLES) ||
			(pADCHandle->ADC_Config.ADC_Channel > ADC_CHANNEL_MAX))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. the ADC must be clocked before any of its registers is written
	ret = ADC_PeriClockControl(pADCHandle->pADCx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	pADCx = pADCHandle->pADCx;
	cfg = &pADCHandle->ADC_Config;

	//2. power down and clear all configuration state from any previous session
	ret = PeriEnable(&pADCx->CR2, ADC_CR2_ADON, DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}
	pADCx->CR1 = 0U;
	pADCx->CR2 = 0U;
	pADCx->SQR1 = 0U;
	pADCx->SQR2 = 0U;
	pADCx->SQR3 = 0U;
	pADCx->JSQR = 0U;
	pADCx->SMPR1 = 0U;
	pADCx->SMPR2 = 0U;

	//3. resolution: RES in CR1 selects the bit width of every result
	ret = ModifyField(&pADCx->CR1, ADC_CR1_RES, 2U, cfg->ADC_Resolution & 0x03U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//4. data alignment and conversion mode in CR2
	ret = ModifyField(&pADCx->CR2, ADC_CR2_ALIGN, 1U, cfg->ADC_DataAlign & 0x01U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&pADCx->CR2, ADC_CR2_CONT, 1U,
		(cfg->ADC_ConvMode == ADC_CONV_CONTINUOUS) ? ENABLE : DISABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//5. regular sequence: one conversion in SQ1; L in SQR1 stays zero
	ret = ModifyField(&pADCx->SQR3, ADC_SQR3_SQ1, 5U, cfg->ADC_Channel & 0x1FU);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//6. sampling time of that channel
	ch = cfg->ADC_Channel;
	if (ch < 9U)
	{
		pSMPR = &pADCx->SMPR2;
		shift = 3U * ch;
	}
	else
	{
		pSMPR = &pADCx->SMPR1;
		shift = 3U * (ch - 9U);
	}
	ret = ModifyField(pSMPR, shift, 3U, cfg->ADC_SampleTime & 0x07U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//7. leave the ADC powered off until ADC_PeripheralControl turns it on
	return STATUS_OK;
}

Status_t ADC_DeInit(ADC_RegDef_t *pADCx)
{
	if (!adc_instance_valid(pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_RESET(ADC_ClockTable, pADCx);
}

Status_t ADC_PeripheralControl(ADC_RegDef_t *pADCx, uint8_t EnorDi)
{
	Status_t ret;

	if (!adc_instance_valid(pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeriEnable(&pADCx->CR2, ADC_CR2_ADON, EnorDi);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// tSTAB: after ADON is set the reference manual requires this delay before a conversion
	if (EnorDi == ENABLE)
	{
		adc_stabilization_delay();
	}

	return STATUS_OK;
}

Status_t ADC_ClockPrescalerConfig(uint8_t Prescaler)
{
	if (Prescaler > ADC_CLK_DIV8)
	{
		return STATUS_INVALID_PARAM;
	}

	// ADCPRE divides PCLK2 for the whole ADC group; the field is in the shared CCR
	return ModifyField(&ADC_COMMON->CCR, ADC_CCR_ADCPRE, 2U, Prescaler);
}

Status_t ADC_MultiModeConfig(uint8_t Mode, uint8_t Delay, uint8_t DmaMode)
{
	Status_t ret;

	if ((Delay > 15U) || (DmaMode > ADC_MULTI_DMA_MODE3))
	{
		return STATUS_INVALID_PARAM;
	}

	// MULTI is not a contiguous enum, so only the encodings the F446 supports are accepted
	switch (Mode)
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
	ret = ModifyField(&ADC_COMMON->CCR, ADC_CCR_MULTI, 5U, Mode);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	ret = ModifyField(&ADC_COMMON->CCR, ADC_CCR_DELAY, 4U, Delay);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return ModifyField(&ADC_COMMON->CCR, ADC_CCR_DMA, 2U, DmaMode);
}

Status_t ADC_SequenceConfig(ADC_RegDef_t *pADCx, const ADC_SequenceConfig_t *pSeq)
{
	uint32_t i;
	Status_t ret;

	if (!adc_instance_valid(pADCx) || (pSeq == NULL) || (pSeq->channels == NULL) ||
			(pSeq->length == 0U) || (pSeq->length > 16U))
	{
		return STATUS_INVALID_PARAM;
	}

	// the whole array is range-checked first, so a bad channel cannot leave a half-programmed
	// sequence behind
	for (i = 0U; i < pSeq->length; i++)
	{
		if (pSeq->channels[i] > ADC_CHANNEL_MAX)
		{
			return STATUS_INVALID_PARAM;
		}
	}

	//1. every SQ field and L go back to 0 before the new sequence is written
	pADCx->SQR1 = 0;
	pADCx->SQR2 = 0;
	pADCx->SQR3 = 0;

	//2. sequence length L in SQR1 [23:20], programmed as length - 1
	ret = ModifyField(&pADCx->SQR1, ADC_SQR1_L, 4U, pSeq->length - 1U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. SQ1..SQ6 live in SQR3, SQ7..SQ12 in SQR2 and SQ13..SQ16 in SQR1, 5 bits each
	for (i = 0U; i < pSeq->length; i++)
	{
		__vo uint32_t *pSQR;
		uint32_t shift;

		if (i < 6U)
		{
			pSQR = &pADCx->SQR3;
			shift = 5 * i;
		}
		else if (i < 12U)
		{
			pSQR = &pADCx->SQR2;
			shift = 5 * (i - 6);
		}
		else
		{
			pSQR = &pADCx->SQR1;
			shift = 5 * (i - 12);
		}

		ret = ModifyField(pSQR, shift, 5U, pSeq->channels[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t ADC_ScanModeConfig(ADC_RegDef_t *pADCx, uint8_t EnorDi)
{
	if (!adc_instance_valid(pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&pADCx->CR1, ADC_CR1_SCAN, EnorDi);
}

Status_t ADC_StartConversion(ADC_RegDef_t *pADCx)
{
	if (!adc_instance_valid(pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	// SWSTART in CR2 is the software trigger for the regular channel.
	return PeriEnable(&pADCx->CR2, ADC_CR2_SWSTART, ENABLE);
}

uint16_t ADC_ReadData(ADC_RegDef_t *pADCx)
{
	if (!adc_instance_valid(pADCx))
	{
		return ADC_DATA_INVALID;
	}

	// reading DR returns the result and clears EOC, readying the next conversion
	return (uint16_t)(pADCx->DR & 0xFFFF);
}

uint32_t ADC_ReadCommonData(void)
{
	// CDR holds the packed results of the multi-mode regular group; the read changes nothing
	return ADC_COMMON->CDR;
}

Status_t ADC_InjectedConfig(ADC_RegDef_t *pADCx, const ADC_InjectedConfig_t *pInj)
{
	uint32_t i;
	Status_t ret;

	if (!adc_instance_valid(pADCx) || (pInj == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	// every channel and sample time is range-checked before the first write, so a bad entry
	// cannot leave the injected group half-programmed
	for (i = 0U; i < 4U; i++)
	{
		if ((pInj->channel[i] > ADC_CHANNEL_MAX) || (pInj->sampleTime[i] > ADC_SAMPLETIME_240CYCLES))
		{
			return STATUS_INVALID_PARAM;
		}
	}

	//1. clear stale injected sequence fields, then set JL = 3 for all four channels
	pADCx->JSQR = 0U;
	ret = ModifyField(&pADCx->JSQR, ADC_JSQR_JL, 2U, 3U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	for (i = 0U; i < 4U; i++)
	{
		__vo uint32_t *pSMPR;
		uint32_t sh;

		//2. JSQ1..JSQ4 are 5-bit fields at 5 * i of JSQR
		ret = ModifyField(&pADCx->JSQR, (5 * i), 5U, pInj->channel[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		//3. the sample time of a channel lives in SMPR2 for channels 0..8 and SMPR1 above
		if (pInj->channel[i] < 9U)
		{
			pSMPR = &pADCx->SMPR2;
			sh = 3 * pInj->channel[i];
		}
		else
		{
			pSMPR = &pADCx->SMPR1;
			sh = 3 * (pInj->channel[i] - 9);
		}

		ret = ModifyField(pSMPR, sh, 3U, pInj->sampleTime[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t ADC_StartInjectedConversion(ADC_RegDef_t *pADCx)
{
	if (!adc_instance_valid(pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	// JSWSTART in CR2 is the software trigger of the injected group
	return PeriEnable(&pADCx->CR2, ADC_CR2_JSWSTART, ENABLE);
}

uint16_t ADC_ReadInjectedData(ADC_RegDef_t *pADCx, uint8_t InjectedChannel)
{
	__vo uint32_t *pJDR[4];

	// the port is validated before its registers are addressed, so no JDR is formed on NULL
	if (!adc_instance_valid(pADCx) || (InjectedChannel < 1U) || (InjectedChannel > 4U))
	{
		return ADC_DATA_INVALID;
	}

	pJDR[0] = &pADCx->JDR1;
	pJDR[1] = &pADCx->JDR2;
	pJDR[2] = &pADCx->JDR3;
	pJDR[3] = &pADCx->JDR4;

	return (uint16_t)*pJDR[InjectedChannel - 1U];
}

Status_t ADC_InterruptControl(ADC_RegDef_t *pADCx, uint32_t Interrupt, uint8_t EnorDi)
{
	// an unknown bit would land in an unrelated CR1 field, so the mask is checked first
	if (!adc_instance_valid(pADCx) || (Interrupt == 0U) ||
			((Interrupt & ~(ADC_IT_EOC | ADC_IT_JEOC | ADC_IT_OVR)) != 0U) ||
			((EnorDi != ENABLE) && (EnorDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	// the enables are CR1 bits taken as one mask, so they go through the mask helper
	return PeriControlMask(&pADCx->CR1, Interrupt, EnorDi);
}

Status_t ADC_AnalogWatchdogConfig(ADC_RegDef_t *pADCx, uint8_t Channel, uint8_t Regular,
	uint8_t Injected)
{
	Status_t ret;

	if (!adc_instance_valid(pADCx) || (Channel > ADC_CHANNEL_MAX) ||
			((Regular != ENABLE) && (Regular != DISABLE)) ||
			((Injected != ENABLE) && (Injected != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. AWDCH selects the watched channel, 5 bits wide
	ret = ModifyField(&pADCx->CR1, ADC_CR1_AWDCH, 5U, Channel);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. AWDSGL keeps the watchdog on that single channel instead of every channel
	ret = PeriEnable(&pADCx->CR1, ADC_CR1_AWDSGL, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. AWDEN and JAWDEN decide which group the watchdog watches
	ret = PeriEnable(&pADCx->CR1, ADC_CR1_AWDEN, Regular);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeriEnable(&pADCx->CR1, ADC_CR1_JAWDEN, Injected);
}

uint8_t ADC_GetAnalogWatchdogFlag(ADC_RegDef_t *pADCx)
{
	if (!adc_instance_valid(pADCx))
	{
		return (uint8_t)FLAG_RESET;
	}

	return GetFlagStatus(&pADCx->SR, ADC_FLAG_AWD);
}

Status_t ADC_ClearAnalogWatchdogFlag(ADC_RegDef_t *pADCx)
{
	if (!adc_instance_valid(pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	// AWD is rc_w0, so the shared ClearFlag write is exactly the acknowledge the RM asks for
	return ClearFlag(&pADCx->SR, ADC_FLAG_AWD);
}

Status_t ADC_ClearFlag(ADC_RegDef_t *pADCx, uint32_t Flag)
{
	uint32_t writable;

	if (!adc_instance_valid(pADCx) || (Flag == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// EOC, JEOC and STRT clear on a data-register read; OVR and AWD are rc_w0.
	writable = Flag & ~(ADC_FLAG_EOC | ADC_FLAG_JEOC | ADC_FLAG_STRT);
	if (writable == 0U)
	{
		return STATUS_OK;
	}

	return ClearFlag(&pADCx->SR, writable);
}

Status_t ADC_DMAConfig(ADC_RegDef_t *pADCx, uint8_t EnorDi, uint8_t DDS)
{
	Status_t ret;

	if (!adc_instance_valid(pADCx) ||
			((EnorDi != ENABLE) && (EnorDi != DISABLE)) ||
			((DDS != ENABLE) && (DDS != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	ret = PeriEnable(&pADCx->CR2, ADC_CR2_DMA, EnorDi);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return PeriEnable(&pADCx->CR2, ADC_CR2_DDS, DDS);
}

Status_t ADC_EnableTemperatureSensor(void)
{
	// TSVREFE lives in the shared ADC_CCR; the instance is a fixed address, so only the bit is
	// validated by the primitive
	return PeriEnable(&ADC_COMMON->CCR, ADC_CCR_TSVREFE, ENABLE);
}

Status_t ADC_DisableTemperatureSensor(void)
{
	return PeriEnable(&ADC_COMMON->CCR, ADC_CCR_TSVREFE, DISABLE);
}

void ADC_IRQHandling(ADC_Handle_t *pADCHandle)
{
	ADC_RegDef_t *pADCx;
	uint32_t sr;
	uint32_t cr1;

	if ((pADCHandle == NULL) || !adc_instance_valid(pADCHandle->pADCx))
	{
		return;
	}

	pADCx = pADCHandle->pADCx;
	sr = pADCx->SR;
	cr1 = pADCx->CR1;

	// EOC: callback reads the result and clears EOC; only report when EOCIE is set.
	if (((sr & ADC_FLAG_EOC) != 0U) && ((cr1 & ADC_IT_EOC) != 0U))
	{
		adc_notify(pADCHandle, ADC_EVENT_EOC);
	}

	// JEOC: injected conversion completed; only report when JEOCIE is set.
	if (((sr & ADC_FLAG_JEOC) != 0U) && ((cr1 & ADC_IT_JEOC) != 0U))
	{
		(void)ClearFlag(&pADCx->SR, ADC_FLAG_JEOC);
		adc_notify(pADCHandle, ADC_EVENT_JEOC);
	}

	// OVR: report and clear by reading DR when OVRIE is set. The read also clears EOC.
	if (((sr & ADC_FLAG_OVR) != 0U) && ((cr1 & ADC_IT_OVR) != 0U))
	{
		(void)pADCx->DR;
		adc_notify(pADCHandle, ADC_EVENT_OVR);
	}
}

__weak void ADC_ApplicationEventCallback(ADC_Handle_t *pADCHandle, uint8_t AppEv)
{
	(void)pADCHandle;
	(void)AppEv;
}

Status_t ADC_RegisterEventCallback(ADC_Handle_t *pADCHandle, ADC_EventCallback_t pCallback,
	void *pUserContext)
{
	if ((pADCHandle == NULL) || !adc_instance_valid(pADCHandle->pADCx))
	{
		return STATUS_INVALID_PARAM;
	}

	pADCHandle->EventCallback = pCallback;
	pADCHandle->UserContext = (pCallback != NULL) ? pUserContext : NULL;
	return STATUS_OK;
}

/* @brief Reports whether pADCx names one of ADC1..ADC3. */
static bool adc_instance_valid(const ADC_RegDef_t *pADCx)
{
	uint32_t i;

	if (pADCx == NULL)
	{
		return false;
	}

	for (i = 0U; i < (sizeof(ADC_ClockTable) / sizeof(ADC_ClockTable[0])); i++)
	{
		if (pADCx == (const ADC_RegDef_t *)ADC_ClockTable[i].pPeriph)
		{
			return true;
		}
	}

	return false;
}

/* @brief Dispatches an event to the registered callback or the weak fallback. */
static void adc_notify(ADC_Handle_t *pADCHandle, uint8_t AppEv)
{
	if (pADCHandle->EventCallback != NULL)
	{
		pADCHandle->EventCallback(pADCHandle->UserContext, pADCHandle, AppEv);
	}
	else
	{
		ADC_ApplicationEventCallback(pADCHandle, AppEv);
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
