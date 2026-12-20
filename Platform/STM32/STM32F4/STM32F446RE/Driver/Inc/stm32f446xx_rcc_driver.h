/**
 * @file    stm32f446xx_rcc_driver.h
 * @brief   STM32F446RE RCC driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_RCC_DRIVER_H_
#define INC_STM32F446XX_RCC_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @RCC_OSCILLATOR_HZ
 * Frequencies of the two oscillators the clock tree can start from. HSI is fixed by the
 * silicon; HSE is whatever the board provides, so it is the one number here that has to match
 * the hardware.
 */

#define RCC_HSI_FREQUENCY_HZ		16000000U
#define RCC_HSE_FREQUENCY_HZ		8000000U

/*
 * @RCC_POLL_LIMIT
 * Bounded poll-iteration limits for oscillator, PLL, and system-clock switch
 * waits. Each iteration is a register read in a loop, so the bound is a loop
 * count rather than a time in milliseconds; the limits are sized for the
 * slowest clock used during startup (16 MHz HSI) and tolerate bypass or
 * crystal HSE start-up and PLL lock within their published ranges.
 */

#define RCC_HSE_READY_POLL_LIMIT		100000U
#define RCC_LSE_READY_POLL_LIMIT		100000U
#define RCC_LSI_READY_POLL_LIMIT		100000U
#define RCC_PLL_READY_POLL_LIMIT		100000U
#define RCC_CLOCK_SWITCH_POLL_LIMIT		100000U

/*
 * @RCC_PLL_LIMITS
 * STM32F446 main PLL electrical and frequency limits (RM0390 RCC chapter).
 */

#define RCC_PLL_VCO_INPUT_MIN_HZ		1000000U
#define RCC_PLL_VCO_INPUT_MAX_HZ		2000000U
#define RCC_PLL_VCO_OUTPUT_MIN_HZ		100000000U
#define RCC_PLL_VCO_OUTPUT_MAX_HZ		432000000U
#define RCC_PLL_SYSCLK_MAX_HZ			180000000U

/*
 * @RCC_SYSCLK_SOURCE
 * Clock sources selectable as the system clock. These match the SW field encoding of
 * RCC_CFGR (00 = HSI, 01 = HSE, 10 = PLL).
 */

#define RCC_SYSCLK_SOURCE_HSI		0x00
#define RCC_SYSCLK_SOURCE_HSE		0x01
#define RCC_SYSCLK_SOURCE_PLL		0x02

/******************************************************************************************
 *									APIs supported by this driver
 *	 For more information about the APIs check the function definitions
******************************************************************************************/

/* Oscillators */
/*********************************************************************
 * @fn                RCC_HSEConfig
 *
 * @brief             Enables or disables the HSE oscillator. When enabling, polls HSERDY
 *                    with a bounded poll limit and returns STATUS_TIMEOUT if the oscillator
 *                    does not become ready. When disabling, clears HSEON and waits for
 *                    HSERDY to clear within the same bound.
 *
 * @param[in]         enable: ENABLE starts HSE, DISABLE stops it
 *
 * @return            STATUS_OK on success, STATUS_TIMEOUT if HSERDY does not assert or
 *                    clear within RCC_HSE_READY_POLL_LIMIT poll iterations.
 *
 * @Note              Blocking, task context. HSEBYP must be configured before enabling HSE
 *                    when an external clock drives OSC_IN.
 */
Status_t RCC_HSEConfig(uint8_t enable);

/*********************************************************************
 * @fn                RCC_HSEBypassConfig
 *
 * @brief             Selects HSE bypass mode. Bypass feeds an external clock on OSC_IN
 *                    instead of starting the crystal oscillator. HSEBYP is writable only
 *                    while the HSE oscillator is disabled.
 *
 * @param[in]         enable: ENABLE selects bypass mode, DISABLE selects oscillator mode
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if enable is invalid,
 *                    STATUS_BUSY if HSE is still enabled.
 *
 * @Note              Blocking, task context. Call before RCC_HSEConfig(ENABLE).
 */
Status_t RCC_HSEBypassConfig(uint8_t enable);

/*********************************************************************
 * @fn                RCC_LSEConfig
 *
 * @brief             Enables or disables the LSE oscillator in RCC_BDCR. When enabling,
 *                    polls LSERDY with a bounded timeout. The backup domain write
 *                    protection must be cleared (PWR->CR DBP) before calling this.
 *                    Blocking.
 *
 * @param[in]         enable: ENABLE starts LSE, DISABLE stops it
 *
 * @return            STATUS_OK when enabled/disabled,
 *                    STATUS_TIMEOUT if LSERDY does not set in time.
 */
Status_t RCC_LSEConfig(uint8_t enable);

/*********************************************************************
 * @fn                RCC_LSIConfig
 *
 * @brief             Enables or disables the LSI oscillator in RCC_CSR. When enabling,
 *                    polls LSIRDY with a bounded timeout. Blocking.
 *
 * @param[in]         enable: ENABLE starts LSI, DISABLE stops it
 *
 * @return            STATUS_OK when enabled/disabled,
 *                    STATUS_TIMEOUT if LSIRDY does not set in time.
 */
Status_t RCC_LSIConfig(uint8_t enable);

/* Clock Security System (CSS) */
/*********************************************************************
 * @fn                RCC_ClockSecuritySystemEnable
 *
 * @brief             Enables the Clock Security System: if HSE fails,
 *                    the hardware switches SYSCLK to HSI, disables HSE,
 *                    and generates an NMI. Blocking, no interrupt involvement.
 *
 * @return            STATUS_OK
 */
Status_t RCC_ClockSecuritySystemEnable(void);

/*********************************************************************
 * @fn                RCC_ClockSecuritySystemDisable
 *
 * @brief             Disables the Clock Security System. Blocking.
 *
 * @return            STATUS_OK
 */
Status_t RCC_ClockSecuritySystemDisable(void);

/*********************************************************************
 * @fn                RCC_GetClockSecuritySystemFlag
 *
 * @brief             Reports whether the CSS flag is set (HSE failure
 *                    detected). When CSSF is set, the call acknowledges it
 *                    through the rc_w1 CSSC bit, so a second call reports no
 *                    new failure.
 *
 * @return            1 if CSS flag is set, 0 otherwise.
 */
uint8_t RCC_GetClockSecuritySystemFlag(void);

/* PLL */
/*********************************************************************
 * @fn                RCC_PLLConfig
 *
 * @brief             Configures the PLL: source (HSI/HSE), pll_m, pll_n, pll_p.
 *                    Every input is range-checked first, including the VCO input,
 *                    VCO output, and SYSCLK limits; on an invalid argument nothing is
 *                    programmed and STATUS_INVALID_PARAM is returned. Each field is written on
 *                    its own, so pll_q, PLLR, and the I2S fields of RCC_PLLCFGR keep the
 *                    value they already hold. Does not enable the PLL; call RCC_PLLCmd
 *                    afterwards.
 *
 * @param[in]         pll_source: 0 = HSI, 1 = HSE
 * @param[in]         pll_m: division factor 2..63
 * @param[in]         pll_n: multiplication factor 50..432
 * @param[in]         pll_p: division factor 2, 4, 6, 8
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if any argument is out
 *                    of range or the VCO/SYSCLK frequencies exceed the STM32F446 limits,
 *                    STATUS_BUSY if the PLL is running.
 *
 * @Note              PLLCFGR is not writable while the PLL runs, so the PLL has to be off
 *                    (RCC_PLLCmd(DISABLE)) before this call; the driver rejects the call
 *                    while PLLON is set.
 */
Status_t RCC_PLLConfig(uint8_t pll_source, uint32_t pll_m, uint32_t pll_n, uint32_t pll_p);

/*********************************************************************
 * @fn                RCC_PLLQConfig
 *
 * @brief             Configures the pll_q division factor used by the 48 MHz domain
 *                    (USB OTG FS, SDIO, RNG). The PLL must be disabled while PLLCFGR is
 *                    written.
 *
 * @param[in]         pll_q: division factor 2..15
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if pll_q is out of range,
 *                    STATUS_BUSY if the PLL is running.
 *
 * @Note              Blocking, task context. Call with RCC_PLLConfig before RCC_PLLCmd.
 */
Status_t RCC_PLLQConfig(uint32_t pll_q);

/*********************************************************************
 * @fn                RCC_PLLCmd
 *
 * @brief             Enables or disables the PLL. When enabling, polls PLLRDY with a
 *                    bounded poll limit and returns STATUS_TIMEOUT if the PLL does not
 *                    lock. When disabling, clears PLLON and waits for PLLRDY to clear
 *                    within the same bound.
 *
 * @param[in]         enable: ENABLE starts PLL, DISABLE stops it
 *
 * @return            STATUS_OK on success, STATUS_TIMEOUT if PLLRDY does not assert or
 *                    clear within RCC_PLL_READY_POLL_LIMIT poll iterations.
 */
Status_t RCC_PLLCmd(uint8_t enable);

/* System clock */
/*********************************************************************
 * @fn                RCC_SysClkConfig
 *
 * @brief             Switches the system clock source by programming the SW field of
 *                    RCC_CFGR and then polling SWS until the hardware has completed the
 *                    switch or the bounded timeout expires. Returns STATUS_TIMEOUT if
 *                    SWS does not reflect the requested source within
 *                    RCC_CLOCK_SWITCH_POLL_LIMIT poll iterations.
 *
 * @param[in]         clock_src: one of RCC_SYSCLK_SOURCE_HSI, RCC_SYSCLK_SOURCE_HSE,
 *                    RCC_SYSCLK_SOURCE_PLL
 *
 * @return            STATUS_OK when SWS matches the requested source,
 *                    STATUS_TIMEOUT if the switch does not complete in time,
 *                    STATUS_INVALID_PARAM if clock_src is not a valid source.
 */
Status_t RCC_SysClkConfig(uint8_t clock_src);

/* MCO (Microcontroller Clock Output) */
/*********************************************************************
 * @fn                RCC_MCO1Config
 *
 * @brief             Configures MCO1 (output on PA8): programs the MCO1 source and prescaler
 *                    fields of RCC_CFGR. Blocking, no interrupt involvement.
 *
 * @param[in]         source: one of RCC_MCO1SOURCE_HSI / _LSE / _HSE / _PLL
 * @param[in]         prescaler: one of RCC_MCO_PRE_DIV1 .. _DIV5
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a bad source or prescaler.
 *
 * @Note              The caller must still enable the GPIOA clock, set PA8 to alternate
 *                    function mode (GPIO_MODE_ALTFN, AF0 for MCO1) through the GPIO driver,
 *                    and start the selected source before the clock appears on the pin.
 */
Status_t RCC_MCO1Config(uint8_t source, uint8_t prescaler);

/*********************************************************************
 * @fn                RCC_MCO1Disable
 *
 * @brief             Stops the MCO1 output by clearing the MCO1 source
 *                    field in RCC_CFGR. Blocking.
 *
 * @return            STATUS_OK
 */
Status_t RCC_MCO1Disable(void);

/*********************************************************************
 * @fn                RCC_MCO2Config
 *
 * @brief             Configures MCO2 (output on PC9): programs the MCO2 source and prescaler
 *                    fields of RCC_CFGR. Blocking, no interrupt involvement.
 *
 * @param[in]         source: one of RCC_MCO2SOURCE_SYSCLK / _PLLI2S / _HSE / _PLL
 * @param[in]         prescaler: one of RCC_MCO_PRE_DIV1 .. _DIV5
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a bad source or prescaler.
 *
 * @Note              The caller must still enable the GPIOC clock, set PC9 to alternate
 *                    function mode (GPIO_MODE_ALTFN, AF0 for MCO2) through the GPIO driver,
 *                    and start the selected source before the clock appears on the pin.
 */
Status_t RCC_MCO2Config(uint8_t source, uint8_t prescaler);

/*********************************************************************
 * @fn                RCC_MCO2Disable
 *
 * @brief             Stops the MCO2 output by clearing the MCO2 source
 *                    field in RCC_CFGR. Blocking.
 *
 * @return            STATUS_OK
 */
Status_t RCC_MCO2Disable(void);

/* Clock tree read-back */
/*********************************************************************
 * @fn                RCC_GetSYSCLKValue
 *
 * @brief             Reads RCC_CFGR and RCC_PLLCFGR and returns the frequency of the system
 *                    clock in Hz: SWS names the source that is actually running, and on the
 *                    PLL branch pll_m, pll_n and pll_p are applied to it. Blocking, no
 *                    interrupt involvement.
 *
 * @return            System clock frequency in Hz
 *
 * @Note              RCC_HSE_FREQUENCY_HZ has to match the board for the HSE and
 *                    PLL-from-HSE branches; the HSI branch does not depend on it. Reading it
 *                    while a clock switch is still in flight returns the source SWS already
 *                    committed to, never the one SW asked for.
 */
uint32_t RCC_GetSYSCLKValue(void);

/*********************************************************************
 * @fn                RCC_GetHCLKValue
 *
 * @brief             Reads the clock tree the way RCC_GetSYSCLKValue does and returns HCLK
 *                    in Hz: the system clock divided by the HPRE prescaler of RCC_CFGR. This
 *                    is the clock the core, the SysTick and the AHB peripherals run from.
 *                    Blocking, no interrupt involvement.
 *
 * @return            HCLK frequency in Hz
 *
 * @Note              Derive SysTick reload values and AHB timing from this instead of
 *                    assuming HSI, so a clock change in RCC is picked up without touching
 *                    the application.
 */
uint32_t RCC_GetHCLKValue(void);

/*********************************************************************
 * @fn                RCC_GetPCLK1Value
 *
 * @brief             Reads the clock tree from RCC_CFGR and RCC_PLLCFGR and returns the
 *                    frequency of APB1 (PCLK1) in Hz, the bus I2C1..I2C3 and USART2..USART5
 *                    hang on. The system clock source is taken from SWS (the source that is
 *                    actually running, not the one SW asked for), divided by HPRE to reach
 *                    HCLK and by PPRE1 to reach PCLK1. Blocking, no interrupt involvement.
 *
 * @return            PCLK1 frequency in Hz
 *
 * @Note              A prescaler field the silicon cannot produce is read as divide-by-1,
 *                    so the result is a floor and never an overestimate. RCC_HSE_FREQUENCY_HZ
 *                    has to match the board for the HSE and PLL-from-HSE branches; the HSI
 *                    branch does not depend on it.
 */
uint32_t RCC_GetPCLK1Value(void);

/*********************************************************************
 * @fn                RCC_GetPCLK2Value
 *
 * @brief             Reads the clock tree the way RCC_GetPCLK1Value does and returns the
 *                    frequency of APB2 (PCLK2) in Hz, the bus SPI1, SPI4, USART1, USART6 and
 *                    SYSCFG hang on. Blocking, no interrupt involvement.
 *
 * @return            PCLK2 frequency in Hz
 *
 * @Note              Only PPRE2 differs from the PCLK1 path, so both functions share the same
 *                    system clock and HCLK computation.
 */
uint32_t RCC_GetPCLK2Value(void);

#endif /* INC_STM32F446XX_RCC_DRIVER_H_ */
