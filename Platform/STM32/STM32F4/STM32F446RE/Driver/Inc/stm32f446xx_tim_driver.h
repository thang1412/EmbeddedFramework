/**
 * @file    stm32f446xx_tim_driver.h
 * @brief   STM32F446RE TIM driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_TIM_DRIVER_H_
#define INC_STM32F446XX_TIM_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @TIM_COUNTER_MODE
 * TIM counter mode: UP counts from 0 to ARR, CENTER_ALIGNED1/2/3 center the
 * counter between 0 and ARR
 */

#define TIM_COUNTER_MODE_UP				0
#define TIM_COUNTER_MODE_CENTER1		1
#define TIM_COUNTER_MODE_CENTER2		2
#define TIM_COUNTER_MODE_CENTER3		3

/*
 * @TIM_CLOCK_DIVISION
 * TIM clock division of the internal clock: DIV1, DIV2, DIV4
 */

#define TIM_CLOCK_DIVISION_DIV1		0
#define TIM_CLOCK_DIVISION_DIV2		1
#define TIM_CLOCK_DIVISION_DIV4		2

/*
 * @TIM_FLAGS
 * TIM related status flag definitions, each one for TIM_GetFlagStatus
 */

#define TIM_FLAG_UPDATE		(1U << TIM_SR_UIF)
#define TIM_FLAG_CC1		(1U << TIM_SR_CC1IF)
#define TIM_FLAG_CC2		(1U << TIM_SR_CC2IF)
#define TIM_FLAG_CC3		(1U << TIM_SR_CC3IF)
#define TIM_FLAG_CC4		(1U << TIM_SR_CC4IF)

/*
 * @TIM_CHANNEL
 * Capture/Compare channel selection
 */

#define TIM_CHANNEL_1		0
#define TIM_CHANNEL_2		1
#define TIM_CHANNEL_3		2
#define TIM_CHANNEL_4		3

/*
 * @TIM_INTERRUPTS
 * interrupt enable masks for TIM_InterruptControl, taken from the DIER enable bits
 */

#define TIM_IT_UPDATE		(1U << TIM_DIER_UIE)
#define TIM_IT_CC1			(1U << TIM_DIER_CC1IE)
#define TIM_IT_CC2			(1U << TIM_DIER_CC2IE)
#define TIM_IT_CC3			(1U << TIM_DIER_CC3IE)
#define TIM_IT_CC4			(1U << TIM_DIER_CC4IE)

/*
 * @TIM_OC_MODE
 * Output compare mode (OCxM field values)
 */

#define TIM_OC_MODE_FROZEN			0
#define TIM_OC_MODE_ACTIVE			1
#define TIM_OC_MODE_INACTIVE		2
#define TIM_OC_MODE_TOGGLE			3
#define TIM_OC_MODE_PWM1			6
#define TIM_OC_MODE_PWM2			7

/*
 * @TIM_IC_MODE
 * Input capture mode
 */

#define TIM_IC_MODE_DIRECT			1
#define TIM_IC_MODE_INDIRECT		2

/*
 * @TIM_IC_POLARITY
 * Input capture edge polarity
 */

#define TIM_IC_POLARITY_RISING		0
#define TIM_IC_POLARITY_FALLING		1

/*
 * @TIM_ENCODER_MODE
 * Encoder interface modes
 */

#define TIM_ENCODER_MODE_TI1		1
#define TIM_ENCODER_MODE_TI2		2
#define TIM_ENCODER_MODE_TI12		3

/*
 * Configuration structure for TIMx peripheral
 */
typedef struct
{
	uint32_t	prescaler;					// prescaler value (0-0xFFFF), divided into the counter clock
	uint32_t	counter_mode;				// Possible values from @TIM_COUNTER_MODE
	uint32_t	period;						// Auto-reload value, the counter wraps at this value
	uint32_t	clock_division;				// Possible values from @TIM_CLOCK_DIVISION
}TIM_Config_t;

/*
 * @TIM_EVENTS
 * Events reported to a per-handle TIM callback.
 */
#define TIM_EVENT_UPDATE				0
#define TIM_EVENT_CAPTURE_COMPARE		1

typedef struct TIM_Handle_t TIM_Handle_t;

/*
 * @TIM_CALLBACK_T
 * Per-handle TIM event callback. Runs in ISR context; the user context is
 * passed first. The callback must be short and ISR-safe.
 */
typedef void (*TIM_Callback_t)(void *user_context, TIM_Handle_t *tim_handle, uint8_t event,
	uint8_t channel);

/*
 * This is a Handle structure for a TIMx peripheral
 */
struct TIM_Handle_t
{
	TIM_RegDef_t	*tim_regs; // TIMx base address (TIM1 ... TIM14)
	TIM_Config_t	config; // Timer configuration (prescaler, mode, period, clock division)
	TIM_Callback_t	callback; // Optional per-handle event callback
	void *user_context; // Opaque context passed to callback
};

/******************************************************************************************
 *									APIs supported by this driver
 *	 For more information about the APIs check the function definitions
******************************************************************************************/

/*
 * Peripheral Clock setup
 */

/*********************************************************************
 * @fn                TIM_PeripheralClockControl
 *
 * @brief             Enables or disables the clock of the TIMx peripheral in RCC. A timer must be
 *                    clocked before any of its registers is written. Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 * @param[in]         enable: ENABLE sets the peripheral clock, DISABLE clears it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL tim_regs, an invalid
 *                    instance, or enable other than ENABLE/DISABLE
******************************************************************************************/
Status_t TIM_PeripheralClockControl(TIM_RegDef_t *tim_regs, uint8_t enable);

/*********************************************************************
 * @fn                TIM_Init
 *
 * @brief             Initialises a TIMx peripheral: prescaler, counter mode, auto-reload value and
 *                    clock division. The counter is left disabled; call TIM_CounterControl to start
 *                    it. Blocking.
 *
 * @param[in]         tim_handle: handle of the TIM instance to initialise
 *
 * @return            STATUS_OK when the configuration was written, STATUS_INVALID_PARAM on a
 *                    NULL/invalid handle, timer, prescaler, period, mode or clock division
 *
 * @Note              Nothing is written on an invalid request. The timer clock is enabled first,
 *                    because the registers cannot be written without it. CR1 is built from zero,
 *                    so a UDIS, URS or OPM a previous configuration left behind cannot survive.
******************************************************************************************/
Status_t TIM_Init(TIM_Handle_t *tim_handle);

/*********************************************************************
 * @fn                TIM_DeInit
 *
 * @brief             De-initialises a TIMx peripheral by pulsing its reset bit in RCC, which
 *                    returns every register to its reset value. The clock is left as it is.
 *                    Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL or invalid TIM instance
******************************************************************************************/
Status_t TIM_DeInit(TIM_RegDef_t *tim_regs);

/*
 * Period and prescaler
 */

/*********************************************************************
 * @fn                TIM_SetPrescaler
 *
 * @brief             Writes the prescaler value into PSC. It takes effect at the next update event.
 *                    Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 * @param[in]         prescaler: prescaler value, 0 to 0xFFFF
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL timer base address or on a
 *                    prescaler above 0xFFFF
 *
 * @Note              A prescaler above 0xFFFF returns STATUS_INVALID_PARAM instead of being truncated into PSC.
******************************************************************************************/
Status_t TIM_SetPrescaler(TIM_RegDef_t *tim_regs, uint32_t prescaler);

/*********************************************************************
 * @fn                TIM_SetAutoReload
 *
 * @brief             Writes the auto-reload value into ARR. It takes effect at the next update event.
 *                    Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 * @param[in]         auto_reload: auto-reload value, the counter wraps at this value
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL timer base address
 *
 * @Note              A NULL timer base address returns STATUS_INVALID_PARAM and writes nothing.
******************************************************************************************/
Status_t TIM_SetAutoReload(TIM_RegDef_t *tim_regs, uint32_t auto_reload);

/*
 * Events and flags
 */

/*********************************************************************
 * @fn                TIM_GenerateUpdateEvent
 *
 * @brief             Sets UG in EGR to generate an update event, which loads the prescaler and the
 *                    auto-reload value immediately. Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL timer base address
 *
 * @Note              A NULL timer base address returns STATUS_INVALID_PARAM and generates nothing.
******************************************************************************************/
Status_t TIM_GenerateUpdateEvent(TIM_RegDef_t *tim_regs);

/*
 * Start and stop
 */

/*********************************************************************
 * @fn                TIM_CounterControl
 *
 * @brief             Starts or stops the TIMx counter through CEN in CR1. A start takes effect
 *                    on the next update, a stop ends the current cycle. Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 * @param[in]         enable: ENABLE starts the counter, DISABLE stops it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL timer base address
 *
 * @Note              A NULL timer base address returns STATUS_INVALID_PARAM and writes nothing.
******************************************************************************************/
Status_t TIM_CounterControl(TIM_RegDef_t *tim_regs, uint8_t enable);

/*********************************************************************
 * @fn                TIM_RepetitionCounterConfig
 *
 * @brief             Writes the repetition counter (RCR) of an advanced timer: an update event
 *                    is generated every repetition + 1 counter overflows, which is what a
 *                    centre-aligned PWM or an ADC trigger usually wants. Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 or TIM8)
 * @param[in]         repetition: repetition value, 0 to 0xFF
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL port, an instance that is not
 *                    TIM1/TIM8, or a repetition above 0xFF
 *
 * @Note              RCR exists on the advanced timers only; on TIM2..TIM7 and TIM9..TIM14 the
 *                    register is reserved, so the call is refused instead of writing it.
 */
Status_t TIM_RepetitionCounterConfig(TIM_RegDef_t *tim_regs, uint32_t repetition);

/*********************************************************************
 * @fn                TIM_BreakDeadTimeConfig
 *
 * @brief             Configures the dead time and the break input of an advanced timer: DTG[7:0]
 *                    sets the dead time, BKE enables the break input and AOE decides whether
 *                    MOE is set again automatically at the next update event after a break.
 *                    Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 or TIM8)
 * @param[in]         dead_time: dead time code for DTG[7:0], 0 to 0xFF
 * @param[in]         break_enable: ENABLE enables the break input, DISABLE disables it
 * @param[in]         automatic_output: ENABLE sets AOE, DISABLE clears it
 *
 * @return            STATUS_OK on success; STATUS_INVALID_PARAM on a NULL/invalid port, a
 *                    dead_time above 0xFF, or invalid break_enable/automatic_output;
 *                    STATUS_NOT_SUPPORTED when the instance is not TIM1/TIM8
 *
 * @Note              Only TIM1 and TIM8 own BDTR. MOE is left where TIM_PWM_Init set it, this call
 *                    adds the dead-time and break configuration around it. The break input pin
 *                    and its polarity are board-level choices and stay with the application.
 */
Status_t TIM_BreakDeadTimeConfig(TIM_RegDef_t *tim_regs, uint32_t dead_time, uint8_t break_enable,
	uint8_t automatic_output);

/*
 * Output compare and PWM
 */

/*********************************************************************
 * @fn                TIM_OC_Init
 *
 * @brief             Configure an output compare channel: mode, initial
 *                    pulse value, and enable the output pin. Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral
 * @param[in]         channel: TIM_CHANNEL_1 .. _4
 * @param[in]         mode: one of TIM_OC_MODE_*
 * @param[in]         pulse: initial compare value (CCR register)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port
 *                    or invalid channel or mode.
 *
 * @Note              The initial pulse is written before OCxPE is enabled, so it
 *                    is active immediately. OCxPE is then set, so a pulse written
 *                    later by TIM_OC_SetPulse takes effect on the next update event.
 *                    channel 1 and 2 live in CCMR1, channel 3 and 4 in CCMR2. On
 *                    TIM1 and TIM8 the output additionally needs BDTR.MOE, which
 *                    TIM_PWM_Init sets; this function does not.
 */
Status_t TIM_OC_Init(TIM_RegDef_t *tim_regs, uint8_t channel, uint8_t mode, uint32_t pulse);

/*********************************************************************
 * @fn                TIM_OC_SetPulse
 *
 * @brief             Update the compare value of a channel (duty cycle
 *                    for PWM). Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral
 * @param[in]         channel: TIM_CHANNEL_1 .. _4
 * @param[in]         pulse: new compare value
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port
 *                    or invalid channel.
 */
Status_t TIM_OC_SetPulse(TIM_RegDef_t *tim_regs, uint8_t channel, uint32_t pulse);

/*********************************************************************
 * @fn                TIM_PWM_Init
 *
 * @brief             Convenience function for PWM output: configures the timer base
 *                    (prescaler, period, up-counting) and one output compare channel
 *                    for PWM mode 1 or 2, with preload enabled and the output driven.
 *                    Call TIM_CounterControl() afterwards to begin the PWM. Blocking.
 *
 * @param[in]         tim_handle: handle of the TIM instance
 * @param[in]         channel: TIM_CHANNEL_1 .. _4
 * @param[in]         mode: TIM_OC_MODE_PWM1 or TIM_OC_MODE_PWM2
 * @param[in]         pulse: initial compare value, the duty cycle
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on invalid input.
 *
 * @Note              TIM_Init() must not be called before this; this function writes
 *                    PSC, ARR, CR1, CCMRx and CCRx itself. Only PWM1 and PWM2 are
 *                    accepted; any other mode returns STATUS_INVALID_PARAM. BDTR.MOE is set
 *                    on TIM1 and TIM8 only, the two instances that own the register.
 */
Status_t TIM_PWM_Init(TIM_Handle_t *tim_handle, uint8_t channel, uint8_t mode, uint32_t pulse);

/*
 * Input capture
 */

/*********************************************************************
 * @fn                TIM_IC_Init
 *
 * @brief             Configure an input capture channel: polarity,
 *                    prescaler, filter, and enable the capture input.
 *                    Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral
 * @param[in]         channel: TIM_CHANNEL_1 .. _4
 * @param[in]         polarity: TIM_IC_POLARITY_RISING / FALLING
 * @param[in]         prescaler: input capture prescaler (0-3)
 * @param[in]         filter: input capture digital filter (0-15)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port,
 *                    invalid channel or out-of-range prescaler or filter.
 *
 * @Note              Each channel captures its own input (CCxS = 01, the direct
 *                    mapping), so IC1 samples TI1 and IC2 samples TI2. channel 3
 *                    and 4 are configured in CCMR2.
 */
Status_t TIM_IC_Init(TIM_RegDef_t *tim_regs, uint8_t channel, uint8_t polarity, uint8_t prescaler, uint8_t filter);

/*********************************************************************
 * @fn                TIM_IC_GetCapture
 *
 * @brief             Read the captured value of a channel.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral
 * @param[in]         channel: TIM_CHANNEL_1 .. _4
 *
 * @return            captured value, or 0 on NULL port / invalid channel.
 */
uint32_t TIM_IC_GetCapture(TIM_RegDef_t *tim_regs, uint8_t channel);

/*
 * Encoder interface
 */

/*********************************************************************
 * @fn                TIM_EncoderInterface
 *
 * @brief             Configure encoder interface mode (TI1/TI2/TI12).
 *                    Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral
 * @param[in]         mode: one of TIM_ENCODER_MODE_*
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port
 *                    or invalid mode.
 *
 * @Note              Both TI1 and TI2 become capture inputs with a rising edge
 *                    polarity, so the encoder must be wired to those two pins
 *                    before the counter is started.
 */
Status_t TIM_EncoderInterface(TIM_RegDef_t *tim_regs, uint8_t mode);

/*
 * interrupt
 */

/*********************************************************************
 * @fn                TIM_InterruptControl
 *
 * @brief             Arms or drops the TIMx interrupt lines in DIER in one call. TIM_IT_UPDATE
 *                    is the update interrupt, TIM_IT_CC1 .. TIM_IT_CC4 are the capture/compare
 *                    interrupts of the four channels; several may be ORed. Blocking.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 * @param[in]         interrupt: TIM_IT_* mask to arm or drop, several may be ORed
 * @param[in]         enable: ENABLE sets the selected lines, DISABLE clears them
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL timer base address or an
 *                    interrupt mask with bits outside TIM_IT_UPDATE | TIM_IT_CC1 .. TIM_IT_CC4
 *
 * @Note              The matching NVIC line still has to be enabled by the application with
 *                    NVIC_EnableIRQ. A NULL base address returns STATUS_INVALID_PARAM and writes nothing.
******************************************************************************************/
Status_t TIM_InterruptControl(TIM_RegDef_t *tim_regs, uint32_t interrupt, uint8_t enable);

/*********************************************************************
 * @fn                TIM_GetFlagStatus
 *
 * @brief             Reads one TIMx status flag (UIF, CC1IF .. CC4IF) through the
 *                    shared GetFlagStatus primitive. Blocking, no interrupt involvement.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 * @param[in]         flag: TIM_FLAG_* mask to test, several flags may be ORed
 *
 * @return            FLAG_SET when every tested bit is up, FLAG_RESET otherwise / on NULL port
 */
uint8_t TIM_GetFlagStatus(TIM_RegDef_t *tim_regs, uint32_t flag);

/*********************************************************************
 * @fn                TIM_ClearFlag
 *
 * @brief             Clears the requested TIMx status flags (UIF, CC1IF .. CC4IF) through the
 *                    shared ClearFlag primitive. Each flag clears by writing 0 to its bit.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         tim_regs: base address of the TIM peripheral (TIM1 ... TIM14)
 * @param[in]         flag: TIM_FLAG_* mask to clear, several flags may be ORed
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on NULL port
 */
Status_t TIM_ClearFlag(TIM_RegDef_t *tim_regs, uint32_t flag);

/*********************************************************************
 * @fn                TIM_CCInterruptHandler
 *
 * @brief             Handle capture/compare interrupt for a channel.
 *                    Call from the TIMx_CC IRQ handler.
 *
 * @param[in]         tim_handle: handle of the TIM instance
 * @param[in]         channel: channel that caused the interrupt
 *
 * @return            None
 */
void TIM_CCInterruptHandler(TIM_Handle_t *tim_handle, uint8_t channel);

/*
 * Application callback
 */

/*********************************************************************
 * @fn                TIM_UpdateEventCallback
 *
 * @brief             Weak hook called by the driver when the update interrupt flag is set. The
 *                    default body is empty; the application implements its own version. Runs in
 *                    interrupt context.
 *
 * @param[in]         tim_handle: handle of the TIM instance that raised the event
 *
 * @return            None
 *
 * @Note              Keep the body short, it is called from the TIM ISR.
******************************************************************************************/
__weak void TIM_UpdateEventCallback(TIM_Handle_t *tim_handle);

/*********************************************************************
 * @fn                TIM_RegisterCallback
 *
 * @brief             Stores the per-handle update callback and user context atomically.
 *
 * @param[in]         tim_handle: handle of the TIM instance
 * @param[in]         callback: callback invoked on update events; may be NULL
 * @param[in]         user_context: opaque pointer passed to callback; ignored when callback is NULL
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL or invalid handle
 */
Status_t TIM_RegisterCallback(TIM_Handle_t *tim_handle, TIM_Callback_t callback,
	void *user_context);

/*********************************************************************
 * @fn                TIM_UpdateInterruptHandler
 *
 * @brief             Handles an update interrupt: checks UIF and UIE, clears
 *                    UIF, and invokes the registered callback or the weak
 *                    TIM_UpdateEventCallback. Call from the TIM update IRQ.
 *
 * @param[in]         tim_handle: handle of the TIM instance
 *
 * @return            None
 */
void TIM_UpdateInterruptHandler(TIM_Handle_t *tim_handle);

/*********************************************************************
 * @fn                TIM_CaptureCompareCallback
 *
 * @brief             Weak callback called on capture/compare event.
 *
 * @param[in]         tim_handle: handle of the TIM instance
 * @param[in]         channel: channel that captured/compared
 *
 * @return            None
 */
__weak void TIM_CaptureCompareCallback(TIM_Handle_t *tim_handle, uint8_t channel);

#endif /* INC_STM32F446XX_TIM_DRIVER_H_ */
