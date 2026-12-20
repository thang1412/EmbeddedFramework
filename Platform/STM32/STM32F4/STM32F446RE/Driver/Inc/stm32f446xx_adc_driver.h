/**
 * @file    stm32f446xx_adc_driver.h
 * @brief   STM32F446RE ADC driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_ADC_DRIVER_H_
#define INC_STM32F446XX_ADC_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @ADC_RESOLUTION
 * ADC resolution: the number of bits of each conversion result
 */

#define ADC_RES_12BIT		0
#define ADC_RES_10BIT		1
#define ADC_RES_8BIT		2
#define ADC_RES_6BIT		3

/*
 * @ADC_DATA_ALIGN
 * ADC result alignment in DR: RIGHT keeps the result in the low bits, LEFT in the high bits
 */

#define ADC_ALIGN_RIGHT		0
#define ADC_ALIGN_LEFT		1

/*
 * @ADC_CONV_MODE
 * ADC conversion mode: SINGLE converts once, CONTINUOUS restarts until the ADC is disabled
 */

#define ADC_CONV_SINGLE			0
#define ADC_CONV_CONTINUOUS		1

/*
 * @ADC_SAMPLE_TIME
 * ADC sampling time of the regular channel, in ADC clock cycles
 */

#define ADC_SAMPLETIME_3CYCLES			0
#define ADC_SAMPLETIME_8CYCLES			1
#define ADC_SAMPLETIME_14CYCLES			2
#define ADC_SAMPLETIME_20CYCLES			3
#define ADC_SAMPLETIME_38CYCLES			4
#define ADC_SAMPLETIME_56CYCLES			5
#define ADC_SAMPLETIME_112CYCLES		6
#define ADC_SAMPLETIME_240CYCLES		7

/*
 * @ADC_FLAGS
 * ADC related status flag definitions, each one for GetFlagStatus
 */

#define ADC_FLAG_EOC		(1U << ADC_SR_EOC)
#define ADC_FLAG_JEOC		(1U << ADC_SR_JEOC)
#define ADC_FLAG_OVR		(1U << ADC_SR_OVR)
#define ADC_FLAG_STRT		(1U << ADC_SR_STRT)
#define ADC_FLAG_AWD		(1U << ADC_SR_AWD)

/*
 * @ADC_INTERRUPTS
 * interrupt enable masks for ADC_InterruptControl, taken from the CR1 enable bits
 */

#define ADC_IT_EOC		(1U << ADC_CR1_EOCIE)
#define ADC_IT_JEOC		(1U << ADC_CR1_JEOCIE)
#define ADC_IT_OVR		(1U << ADC_CR1_OVRIE)

/*
 * @ADC_EVENTS
 * Events the driver reports through ADC_ApplicationEventCallback: the end of a conversion
 * and an overrun (a conversion result overwritten before it was read)
 */

#define ADC_EVENT_EOC		1
#define ADC_EVENT_OVR		2
#define ADC_EVENT_JEOC		3

/*
 * @ADC_LIMITS
 * channel range of the converter and the invalid sample marker ADC_ReadData returns on a NULL port
 */

#define ADC_CHANNEL_MAX			18
#define ADC_DATA_INVALID		0

/*
 * @ADC_TIMING
 * Stabilization time after ADON is set, in microseconds (tSTAB of the reference manual)
 */

#define ADC_STAB_DELAY_US		3U

/*
 * @ADC_DMA_MODE
 * DMA request mode for ADC conversions
 */

#define ADC_DMA_DISABLE		0
#define ADC_DMA_ENABLE		1

/*
 * @ADC_MULTI_MODE
 * Multi-ADC mode of the shared ADC_CCR: MULTI[4:0], which converters run together on one trigger
 */

#define ADC_MULTI_INDEPENDENT				0x00
#define ADC_MULTI_DUAL_RG					0x01
#define ADC_MULTI_DUAL_RG_INJ				0x02
#define ADC_MULTI_DUAL_INJ					0x03
#define ADC_MULTI_TRIPLE_RG					0x05
#define ADC_MULTI_TRIPLE_RG_INJ				0x06
#define ADC_MULTI_TRIPLE_INJ				0x07
#define ADC_MULTI_DUAL_INTERLEAVED			0x09
#define ADC_MULTI_TRIPLE_INTERLEAVED		0x11

/*
 * @ADC_MULTI_DMA
 * DMA mode of the multi-ADC group: MDMA[1:0]
 */

#define ADC_MULTI_DMA_DISABLE		0
#define ADC_MULTI_DMA_MODE1			1
#define ADC_MULTI_DMA_MODE2			2
#define ADC_MULTI_DMA_MODE3			3

/*
 * @ADC_CLOCK_PRESCALER
 * ADC clock prescaler from PCLK2: ADCPRE[1:0] in the shared ADC_CCR
 */

#define ADC_CLK_DIV2		0
#define ADC_CLK_DIV4		1
#define ADC_CLK_DIV6		2
#define ADC_CLK_DIV8		3

/*
 * Configuration structure for ADCx peripheral
 */
typedef struct
{
	uint32_t	resolution;						// Possible values from @ADC_RESOLUTION
	uint32_t	data_align;						// Possible values from @ADC_DATA_ALIGN
	uint32_t	conversion_mode;				// Possible values from @ADC_CONV_MODE
	uint32_t	sample_time;					// Possible values from @ADC_SAMPLE_TIME
	uint32_t	channel;						// regular channel, 0 to 18 (16=TEMP, 17=VREF, 18=VBAT)
}ADC_Config_t;

typedef struct ADC_Handle_t ADC_Handle_t;

/*
 * @ADC_CALLBACK_T
 * Per-handle event callback. Runs in ISR context; the user context is passed
 * first. The callback must be short and ISR-safe and must defer task work.
 */
typedef void (*ADC_EventCallback_t)(void *user_context, ADC_Handle_t *adc_handle, uint8_t event);

/*
 * This is a Handle structure for an ADCx peripheral
 */
struct ADC_Handle_t
{
	ADC_RegDef_t	*adc_regs; // ADCx base address (ADC1 ... ADC3)
	ADC_Config_t	config; // Resolution, alignment, mode, sample time, channel
	ADC_EventCallback_t	event_callback; // Optional per-handle event callback
	void *user_context; // Opaque context passed to event_callback
};

/*
 * ADC injected channel configuration
 * Four injected channels with their own sample times
 */
typedef struct
{
	uint32_t	channel[4];					// injected channel numbers, 0-18
	uint32_t	sample_time[4];				// Sample time per injected channel
} ADC_InjectedConfig_t;

/*
 * @ADC_SEQUENCE_LENGTH
 * Number of conversions in the regular sequence (1-16, programmed as L-1 in SQR1)
 */
#define ADC_SEQ_LEN_1		0
#define ADC_SEQ_LEN_2		1
#define ADC_SEQ_LEN_3		2
#define ADC_SEQ_LEN_4		3
#define ADC_SEQ_LEN_5		4
#define ADC_SEQ_LEN_6		5
#define ADC_SEQ_LEN_7		6
#define ADC_SEQ_LEN_8		7
#define ADC_SEQ_LEN_9		8
#define ADC_SEQ_LEN_10		9
#define ADC_SEQ_LEN_11		10
#define ADC_SEQ_LEN_12		11
#define ADC_SEQ_LEN_13		12
#define ADC_SEQ_LEN_14		13
#define ADC_SEQ_LEN_15		14
#define ADC_SEQ_LEN_16		15

/*
 * ADC regular sequence configuration
 * channels: array of channel numbers, length: number of conversions (1-16)
 */
typedef struct
{
	uint32_t	*channels;				// Pointer to array of channel numbers (0-18)
	uint32_t	length;					// Number of conversions, 1 to 16
} ADC_SequenceConfig_t;

/******************************************************************************************
 *									APIs supported by this driver
 *	 For more information about the APIs check the function definitions
******************************************************************************************/

/*
 * Peripheral Clock setup
 */

/*********************************************************************
 * @fn                ADC_PeripheralClockControl
 *
 * @brief             Enables or disables the clock of the ADCx peripheral in RCC. An ADC must be clocked
 *                    before any of its registers is written. Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 * @param[in]         enable: ENABLE sets the peripheral clock, DISABLE clears it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid ADC
 *                    instance or enable other than ENABLE/DISABLE
******************************************************************************************/
Status_t ADC_PeripheralClockControl(ADC_RegDef_t *adc_regs, uint8_t enable);

/*
 * Init and De-init
 */

/*********************************************************************
 * @fn                ADC_Init
 *
 * @brief             Initialises an ADCx peripheral: resolution, data alignment, conversion mode, sample
 *                    time and the regular channel. The ADC is left disabled; call ADC_PeripheralControl to
 *                    power it on and ADC_StartConversion to begin. Blocking.
 *
 * @param[in]         adc_handle: handle of the ADC instance to initialise
 *
 * @return            STATUS_OK when the configuration was written, STATUS_INVALID_PARAM on a
 *                    NULL/invalid handle, port, or configuration field
 *
 * @Note              Nothing is written on an invalid request. The ADC clock is enabled first,
 *                    because the registers cannot be written without it.
******************************************************************************************/
Status_t ADC_Init(ADC_Handle_t *adc_handle);

/*********************************************************************
 * @fn                ADC_DeInit
 *
 * @brief             De-initialises an ADCx peripheral by pulsing its reset bit in RCC, which
 *                    returns every register to its reset value. The clock is left as it is.
 *                    Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid ADC instance
******************************************************************************************/
Status_t ADC_DeInit(ADC_RegDef_t *adc_regs);

/*
 * Power and conversion control
 */

/*********************************************************************
 * @fn                ADC_PeripheralControl
 *
 * @brief             Powers the ADC on or off by setting or clearing ADON in CR2. The ADC must be on before
 *                    a conversion is started. When it is powered on the function waits the tSTAB
 *                    stabilization time (ADC_STAB_DELAY_US) before it returns, so the first conversion
 *                    is safe to start. Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 * @param[in]         enable: ENABLE sets ADON, DISABLE clears it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              A NULL ADC base address is ignored.
******************************************************************************************/
Status_t ADC_PeripheralControl(ADC_RegDef_t *adc_regs, uint8_t enable);

/*********************************************************************
 * @fn                ADC_ClockPrescalerConfig
 *
 * @brief             Programs ADCPRE[1:0] of the shared ADC_CCR, the divider from PCLK2 to the
 *                    ADC clock. Blocking.
 *
 * @param[in]         prescaler: ADC_CLK_DIV2, ADC_CLK_DIV4, ADC_CLK_DIV6 or ADC_CLK_DIV8
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a prescaler outside its group
 *
 * @Note              Common to the whole ADC group, so it is called once before a converter is
 *                    enabled. The resulting ADC clock has to stay inside the limit of the
 *                    reference manual for the resolution in use.
 */
Status_t ADC_ClockPrescalerConfig(uint8_t prescaler);

/*********************************************************************
 * @fn                ADC_MultiModeConfig
 *
 * @brief             Joins the converter group in a multi-ADC mode and programs the shared
 *                    ADC_CCR: MULTI selects which converters run from one trigger, DELAY sets
 *                    the inter-converter delay and MDMA the group DMA mode. Blocking.
 *
 * @param[in]         mode: one of ADC_MULTI_* (independent, dual or triple, simultaneous or
 *                    interleaved)
 * @param[in]         delay: inter-converter delay code, 0 to 15 (5 ADCCLK cycles per step)
 * @param[in]         dma_mode: ADC_MULTI_DMA_DISABLE or _MODE1 .. _MODE3
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a mode that is not one of the
 *                    supported encodings, or a delay/dma_mode outside its field width
 *
 * @Note              The converters themselves are still configured with ADC_Init and
 *                    ADC_SequenceConfig; this call only joins them. A dual or triple regular
 *                    result is read from the common data register with ADC_ReadCommonData.
 *                    The ADC clock prescaler is set separately with ADC_ClockPrescalerConfig.
 */
Status_t ADC_MultiModeConfig(uint8_t mode, uint8_t delay, uint8_t dma_mode);

/******************************************************************************************
 *                    regular and injected group configuration
******************************************************************************************/

/**
 * @fn                ADC_SequenceConfig
 *
 * @brief             Programs the regular conversion sequence: up to 16 channels
 *                    in SQ1..SQ16 across SQR3/SQR2/SQR1, and the sequence length
 *                    in SQR1 L field. Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 * @param[in]         seq_regs: sequence configuration (channels array + length)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port or array, a length
 *                    outside 1 to 16, or a channel above ADC_CHANNEL_MAX
 *
 * @Note              Caller must keep the channels array valid until the sequence
 *                    finishes; the driver does not copy it.
 */
Status_t ADC_SequenceConfig(ADC_RegDef_t *adc_regs, const ADC_SequenceConfig_t *seq_regs);

/*********************************************************************
 * @fn                ADC_ScanModeConfig
 *
 * @brief             Enables or disables scan mode (SCAN bit in CR1). Required when
 *                    a regular conversion sequence contains more than one channel.
 *                    Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 * @param[in]         enable: ENABLE turns scan mode on, DISABLE turns it off
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port.
 */
Status_t ADC_ScanModeConfig(ADC_RegDef_t *adc_regs, uint8_t enable);

/*********************************************************************
 * @fn                ADC_StartConversion
 *
 * @brief             Starts a regular conversion by setting SWSTART in CR2 (software trigger). In single mode
 *                    it runs once; in continuous mode it restarts until the ADC is disabled. Returns as soon as
 *                    the start is issued, so it does not wait for the result.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL ADC base address
 *
 * @Note              Requires the ADC to be on first (ADC_PeripheralControl ENABLE); with ADON
 *                    clear the write has no effect and still reports STATUS_OK, because the
 *                    hardware silently ignores it.
******************************************************************************************/
Status_t ADC_StartConversion(ADC_RegDef_t *adc_regs);

/*********************************************************************
 * @fn                ADC_ReadData
 *
 * @brief             Reads the regular conversion data register DR. The value reflects the configured data
 *                    alignment. Reading DR also clears the EOC flag. Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 *
 * @return            raw conversion data, up to 16 bits
 *
 * @Note              A NULL ADC base address returns ADC_DATA_INVALID.
******************************************************************************************/
uint16_t ADC_ReadData(ADC_RegDef_t *adc_regs);

/*********************************************************************
 * @fn                ADC_ReadCommonData
 *
 * @brief             Reads the common data register (CDR), which packs the results of a dual or
 *                    triple regular simultaneous conversion: the low half holds the first
 *                    converter, the high half the second. Read only.
 *
 * @return            the 32-bit CDR value
 *
 * @Note              Only meaningful in a multi mode configured by ADC_MultiModeConfig; a single
 *                    converter is read with ADC_ReadData. Reading CDR does not clear the EOC
 *                    flags of the individual converters.
 */
uint32_t ADC_ReadCommonData(void);

/**
 * @fn                ADC_InjectedConfig
 *
 * @brief             Configures the four injected channels and their sample times.
 *                    injected conversions run independently of the regular sequence
 *                    and can be triggered by software (JSWSTART) or an external event.
 *                    Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 * @param[in]         inj_regs: injected channel configuration
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port or configuration, a
 *                    channel above ADC_CHANNEL_MAX, or a sample time above ADC_SAMPLETIME_240CYCLES
 *
 * @Note              Each injected channel result lands in JDR1..JDR4. The injected sequence
 *                    length is set to four conversions (JL = 3), so every configured channel
 *                    is converted; the external trigger selection is left to the application.
 */
Status_t ADC_InjectedConfig(ADC_RegDef_t *adc_regs, const ADC_InjectedConfig_t *inj_regs);

/**
 * @fn                ADC_StartInjectedConversion
 *
 * @brief             Starts an injected conversion by setting JSWSTART in CR2.
 *                    Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port
 */
Status_t ADC_StartInjectedConversion(ADC_RegDef_t *adc_regs);

/**
 * @fn                ADC_ReadInjectedData
 *
 * @brief             Reads an injected data register JDR1..JDR4.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 * @param[in]         injected_channel: 1 to 4, selects JDR1..JDR4
 *
 * @return            injected conversion result, or 0 on NULL port / invalid channel
 */
uint16_t ADC_ReadInjectedData(ADC_RegDef_t *adc_regs, uint8_t injected_channel);

/*
 * interrupt
 */

/*********************************************************************
 * @fn                ADC_InterruptControl
 *
 * @brief             Arms or drops the ADC interrupt enables in CR1 in one call.
 *                    ADC_IT_EOC raises EOC after a regular conversion, ADC_IT_JEOC raises
 *                    JEOC after an injected one, and ADC_IT_OVR raises OVR on overrun;
 *                    several may be ORed. Blocking.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 * @param[in]         interrupt: ADC_IT_* mask to arm or drop, several may be ORed
 * @param[in]         enable: ENABLE sets the selected enables, DISABLE clears them; any other
 *                    value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid ADC base
 *                    address, an interrupt mask with bits outside
 *                    ADC_IT_EOC | ADC_IT_JEOC | ADC_IT_OVR, or invalid enable
 *
 * @Note              The matching NVIC line still has to be enabled by the application with
 *                    NVIC_EnableIRQ. A NULL base address returns STATUS_INVALID_PARAM and writes nothing.
******************************************************************************************/
Status_t ADC_InterruptControl(ADC_RegDef_t *adc_regs, uint32_t interrupt, uint8_t enable);

/*
 * Analog watchdog
 */

/*********************************************************************
 * @fn                ADC_AnalogWatchdogConfig
 *
 * @brief             Configures the analog watchdog: selects the watched
 *                    channel and enables the watchdog on regular and/or
 *                    injected channels (AWDEN / JAWDEN in CR1).
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 * @param[in]         channel: channel to watch, 0 to ADC_CHANNEL_MAX
 * @param[in]         regular: ENABLE watches regular conversions
 * @param[in]         injected: ENABLE watches injected conversions
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port
 *                    or invalid channel.
 *
 * @Note              The watchdog threshold registers HTR and LTR must
 *                    be programmed separately after this call.
 */
Status_t ADC_AnalogWatchdogConfig(ADC_RegDef_t *adc_regs, uint8_t channel, uint8_t regular,
	uint8_t injected);

/*
 * Flags
 */

/*********************************************************************
 * @fn                ADC_GetAnalogWatchdogFlag
 *
 * @brief             Reports whether the analog watchdog flag (AWD in SR) is set, through the
 *                    shared GetFlagStatus primitive. Blocking, no interrupt involvement.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 *
 * @return            FLAG_SET when the flag is set, FLAG_RESET otherwise or on a NULL port
 */
uint8_t ADC_GetAnalogWatchdogFlag(ADC_RegDef_t *adc_regs);

/*********************************************************************
 * @fn                ADC_ClearAnalogWatchdogFlag
 *
 * @brief             Clears the analog watchdog flag (AWD in SR) through the shared ClearFlag
 *                    primitive. AWD is cleared by writing 0 to it, which is what that primitive
 *                    does. Blocking, no interrupt involvement.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral (ADC1 ... ADC3)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port
 */
Status_t ADC_ClearAnalogWatchdogFlag(ADC_RegDef_t *adc_regs);

/*********************************************************************
 * @fn                ADC_ClearFlag
 *
 * @brief             Clears the requested flags in SR through the shared ClearFlag primitive.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 * @param[in]         flag: ADC_FLAG_* mask to clear, several flags may be ORed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL/invalid port or a
 *                    zero flag mask
 *
 * @Note              ADC_SR flags are rc_w0: writing 0 clears the requested bits while the
 *                    other bits keep their state. EOC and JEOC also clear by reading DR and JDR
 *                    respectively; OVR is cleared only by writing 0 to OVR.
 */
Status_t ADC_ClearFlag(ADC_RegDef_t *adc_regs, uint32_t flag);

/*********************************************************************
 * @fn                ADC_DMAConfig
 *
 * @brief             Enables or disables DMA requests after each regular
 *                    conversion (DMA bit in CR2) and sets the DMA
 *                    disable mode (dma_disable_selection bit in CR2).
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         adc_regs: base address of the ADC peripheral
 * @param[in]         enable: ENABLE enables DMA requests after each
 *                    conversion, DISABLE disables them; any other value is rejected
 * @param[in]         dma_disable_selection: ENABLE stops DMA requests after the last transfer of
 *                    a multi-conversion sequence, DISABLE keeps them continuous
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input
 *
 * @Note              Program the DMA stream (peripheral = ADCx->DR, memory = result buffer)
 *                    before calling this. The ADC keeps asserting the request until DR is read,
 *                    so the stream must keep up or an overrun occurs. A NULL ADC base address
 *                    returns STATUS_INVALID_PARAM and writes nothing.
 */
Status_t ADC_DMAConfig(ADC_RegDef_t *adc_regs, uint8_t enable, uint8_t dma_disable_selection);

/*********************************************************************
 * @fn                ADC_EnableTemperatureSensor
 *
 * @brief             Enables the internal temperature sensor and VREFINT
 *                    channel by setting TSVREFE in the shared ADC_CCR
 *                    register. Must be called before reading the
 *                    temperature or VREFINT channels. Blocking.
 *
 * @return            STATUS_OK on success, STATUS_ERROR if the shared
 *                    ADC common register is not reachable.
 *
 * @Note              TSVREFE is shared by all ADC instances (ADC123_COMMON).
 *                    Enabling it also turns on the VREFINT channel.
 */
Status_t ADC_EnableTemperatureSensor(void);

/*********************************************************************
 * @fn                ADC_DisableTemperatureSensor
 *
 * @brief             Disables the internal temperature sensor and VREFINT
 *                    channel by clearing TSVREFE in the shared ADC_CCR
 *                    register. Blocking.
 *
 * @return            STATUS_OK on success, STATUS_ERROR if the shared
 *                    ADC common register is not reachable.
 *
 * @Note              TSVREFE is shared by all ADC instances.
 */
Status_t ADC_DisableTemperatureSensor(void);

/*********************************************************************
 * @fn                ADC_IRQHandling
 *
 * @brief             Services the ADC interrupt: reports end-of-conversion, injected end-of-
 *                    conversion, or overrun through ADC_ApplicationEventCallback. Clears JEOC
 *                    and OVR before notifying; EOC is cleared by the callback's DR read.
 *                    Runs in interrupt context.
 *
 * @param[in]         adc_handle: handle of the ADC instance that raised the event
 *
 * @return            None
 *
 * @Note              Keep the body short, it is called from the ADC ISR. Only flags whose
 *                    enable bits are set and whose NVIC line is enabled are serviced.
******************************************************************************************/
void ADC_IRQHandling(ADC_Handle_t *adc_handle);

/*
 * Application callback
 */

/*********************************************************************
 * @fn                ADC_ApplicationEventCallback
 *
 * @brief             Weak hook called by the driver at the end of a conversion or on an overrun. The default
 *                    body is empty; the application implements its own version. Runs in interrupt context.
 *
 * @param[in]         adc_handle: handle of the ADC instance that raised the event
 * @param[in]         event: event from @ADC_EVENTS (ADC_EVENT_EOC, ADC_EVENT_OVR,
 *                    ADC_EVENT_JEOC)
 *
 * @return            None
 *
 * @Note              Keep the body short, it is called from the ADC ISR.
******************************************************************************************/
__weak void ADC_ApplicationEventCallback(ADC_Handle_t *adc_handle, uint8_t event);

/*********************************************************************
 * @fn                ADC_RegisterEventCallback
 *
 * @brief             Registers a per-handle event callback with its user context.
 *                    Pass NULL to fall back to the weak ADC_ApplicationEventCallback.
 *                    The callback runs in ISR context and must be short and ISR-safe.
 *
 * @param[in]         adc_handle: handle with a valid ADC instance
 * @param[in]         callback: callback, or NULL to use the weak callback
 * @param[in]         user_context: context passed first to callback
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on an invalid handle
 */
Status_t ADC_RegisterEventCallback(ADC_Handle_t *adc_handle, ADC_EventCallback_t callback,
	void *user_context);

#endif /* INC_STM32F446XX_ADC_DRIVER_H_ */
