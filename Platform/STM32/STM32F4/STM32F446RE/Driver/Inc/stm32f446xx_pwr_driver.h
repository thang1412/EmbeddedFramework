/**
 * @file    stm32f446xx_pwr_driver.h
 * @brief   STM32F446RE PWR driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_PWR_DRIVER_H_
#define INC_STM32F446XX_PWR_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @PWR_REGULATOR_STATE
 * regulator states in Stop mode
 */
#define PWR_REGULATOR_ON			0
#define PWR_REGULATOR_LOWPOWER		1

/*
 * @PWR_PVD_LEVEL
 * PVD threshold level (PLS bits in PWR_CR)
 */
#define PWR_PVD_LEVEL_0		PWR_PLS_LEV0
#define PWR_PVD_LEVEL_1		PWR_PLS_LEV1
#define PWR_PVD_LEVEL_2		PWR_PLS_LEV2
#define PWR_PVD_LEVEL_3		PWR_PLS_LEV3
#define PWR_PVD_LEVEL_4		PWR_PLS_LEV4
#define PWR_PVD_LEVEL_5		PWR_PLS_LEV5
#define PWR_PVD_LEVEL_6		PWR_PLS_LEV6
#define PWR_PVD_LEVEL_7		PWR_PLS_LEV7

/*
 * @PWR_SLEEP_MODE
 * Low-power mode entry options
 */
#define PWR_SLEEP_MODE			0
#define PWR_STOP_MODE			1
#define PWR_STANDBY_MODE		2

/*
 * @PWR_FLAG
 * PWR status flags from PWR_CSR
 */
#define PWR_FLAG_WUF		(1U << PWR_CSR_WUF)		// Wakeup flag
#define PWR_FLAG_SBF		(1U << PWR_CSR_SBF)		// Standby flag
#define PWR_FLAG_PVDO		(1U << PWR_CSR_PVDO)	// PVD output

/******************************************************************************************
 * APIs supported by this driver
******************************************************************************************/

/* Peripheral Clock setup */
/*********************************************************************
 * @fn                PWR_PeripheralClockControl
 *
 * @brief             Enables or disables the APB1 clock of the PWR unit. PWREN is
 *                    RCC_APB1ENR bit 28. One register write, no polling. Every other PWR_*
 *                    call needs the clock on, so this runs first. A thin wrapper
 *                    over PeripheralClockControl through PERIPHERAL_CLOCK_CONTROL, so the
 *                    clock table stays private to this driver.
 *
 * @param[in]         enable: ENABLE turns the clock on, DISABLE turns it off
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM when enable is not
 *                    ENABLE or DISABLE
 */
Status_t PWR_PeripheralClockControl(uint8_t enable);

/* regulator control */
/*********************************************************************
 * @fn                PWR_RegulatorLowPowerConfig
 *
 * @brief             Sets or clears LPDS, which selects the low-power regulator in Stop mode
 *                    instead of the main regulator. PWR_REGULATOR_LOWPOWER sets the bit and
 *                    PWR_REGULATOR_ON clears it. One register write, no polling.
 *
 * @param[in]         regulator: PWR_REGULATOR_LOWPOWER for the low-power regulator or
 *                    PWR_REGULATOR_ON for the main regulator
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM when regulator is neither value
 */
Status_t PWR_RegulatorLowPowerConfig(uint8_t regulator);

/* PVD (Programmable Voltage Detector) */
/*********************************************************************
 * @fn                PWR_PVDConfig
 *
 * @brief             Programs the PVD threshold PLS[7:5] in CR and leaves PVDE untouched, so
 *                    the detector keeps its current state. Rejects a level above
 *                    PWR_PVD_LEVEL_7 before it touches the register.
 *
 * @param[in]         level: PWR_PVD_LEVEL_0 up to PWR_PVD_LEVEL_7
 *
 * @return            STATUS_OK, or STATUS_INVALID_PARAM when level is out of range
 */
Status_t PWR_PVDConfig(uint8_t level);

/*********************************************************************
 * @fn                PWR_PVDCmd
 *
 * @brief             Sets or clears PVDE, which turns the programmable voltage detector on or
 *                    off. The threshold has to be programmed with PWR_PVDConfig first. One
 *                    register write, no polling.
 *
 * @param[in]         enable: ENABLE turns the detector on, DISABLE turns it off
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM when enable is not
 *                    ENABLE or DISABLE
 */
Status_t PWR_PVDCmd(uint8_t enable);

/*********************************************************************
 * @fn                PWR_GetPVDOutputLevel
 *
 * @brief             Reads PVDO from CSR, which the hardware drives from the comparison of VDD
 *                    against the programmed threshold. is_read only, no polling.
 *
 * @return            1 when VDD is below the threshold, 0 when it is above it
 */
uint8_t PWR_GetPVDOutputLevel(void);

/* Wakeup pin */
/*********************************************************************
 * @fn                PWR_WakeupPinCmd
 *
 * @brief             Sets or clears EWUP1, which enables the WKUP1 pin on PA0 as a wakeup
 *                    source from Standby. One register write, no polling.
 *
 * @param[in]         enable: ENABLE enables the wakeup pin, DISABLE disables it
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM when enable is not
 *                    ENABLE or DISABLE
 *
 * @Note              WKUP1 is EWUP1; the second wakeup pin of the F446 (WKUP2 on PC13) is
 *                    PWR_CSR.EWUP2 and is not exposed by this driver.
 */
Status_t PWR_WakeupPinCmd(uint8_t enable);

/* Brown-out reset (BOR) */
/*********************************************************************
 * @fn                PWR_BORConfig
 *
 * @brief             Sets or clears BRE, which decides whether a brown-out event resets the MCU.
 *                    The threshold itself comes from the option bytes and is not changed here.
 *                    One register write, no polling.
 *
 * @param[in]         enable: ENABLE turns BOR reset on, DISABLE turns it off
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM when enable is not
 *                    ENABLE or DISABLE
 */
Status_t PWR_BORConfig(uint8_t enable);

/* flag helpers */
/*********************************************************************
 * @fn                PWR_GetFlagStatus
 *
 * @brief             Reads PWR_CSR and tests the given mask through the shared GetFlagStatus
 *                    primitive. is_read only, it does not clear the flag.
 *
 * @param[in]         flag: PWR_FLAG_* mask to test, several flags may be ORed
 *
 * @return            FLAG_SET when any tested bit is up, FLAG_RESET otherwise
 *
 * @Note              PWR is a single fixed instance, so there is no port argument to validate.
 */
uint8_t PWR_GetFlagStatus(uint32_t flag);

/*********************************************************************
 * @fn                PWR_ClearFlag
 *
 * @brief             Clears the requested PWR flags: WUF through CWUF and SBF through
 *                    CSBF, both in CR. Both bits are rc_w1, so the call performs one direct
 *                    CR write that preserves the configuration fields and other rc_w1 bit,
 *                    and writes 1 only to the requested clear bits.
 *
 * @param[in]         flag: PWR_FLAG_WUF, PWR_FLAG_SBF, or both ORed together
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM when flag is 0 or contains
 *                    bits outside PWR_FLAG_WUF | PWR_FLAG_SBF
 */
Status_t PWR_ClearFlag(uint32_t flag);

/* Low-power mode entry */
/*********************************************************************
 * @fn                PWR_EnterSleepMode
 *
 * @brief             Clears PDDS, selects the main regulator with PWR_RegulatorLowPowerConfig,
 *                    clears SLEEPDEEP through scb_scr() and executes WFI, which puts the core in
 *                    Sleep mode: clocks stay on and every interrupt wakes it. The regulator
 *                    argument is accepted for a symmetric API and ignored, Sleep keeps the
 *                    regulator running. Does not return until the next interrupt arrives.
 *
 * @param[in]         regulator: not used in Sleep mode
 *
 * @return            STATUS_OK once the core has woken up
 */
Status_t PWR_EnterSleepMode(uint8_t regulator);

/*********************************************************************
 * @fn                PWR_EnterStopMode
 *
 * @brief             Selects the regulator with PWR_RegulatorLowPowerConfig, clears PDDS to pick
 *                    Stop mode, clears a stale wakeup flag through CWUF, saves the core sleep
 *                    bits, clears SLEEPONEXIT and sets SLEEPDEEP through scb_scr(), and executes
 *                    WFI. All clocks except LSI and LSE stop, so the wakeup source has to be an
 *                    EXTI line that keeps its clock in Stop mode. After wakeup the prior
 *                    SLEEPDEEP and SLEEPONEXIT bits are restored.
 *
 * @param[in]         regulator: PWR_REGULATOR_LOWPOWER for the low-power regulator or
 *                    PWR_REGULATOR_ON for the main regulator
 * @param[in]         sleep_on_exit: must be DISABLE; ENABLE is rejected because sleep-on-exit
 *                    would re-enter Stop before the restore path after WFI can run
 *
 * @return            STATUS_OK once the core has woken up, STATUS_INVALID_PARAM for an invalid
 *                    regulator or sleep_on_exit value, or STATUS_NOT_SUPPORTED when sleep_on_exit is
 *                    ENABLE
 */
Status_t PWR_EnterStopMode(uint8_t regulator, uint8_t sleep_on_exit);

/*********************************************************************
 * @fn                PWR_EnterStandbyMode
 *
 * @brief             Sets PDDS for Standby, clears the wakeup flag with a write of 1 to CWUF and
 *                    sets SLEEPDEEP through scb_scr() before WFI. In Standby the regulator is off,
 *                    SRAM and the registers lose their content and the wakeup behaves like a
 *                    reset, so this function does not return to the caller.
 *
 * @return            STATUS_OK in principle, but waking from Standby restarts the MCU, so the
 *                    caller never observes the return value
 */
Status_t PWR_EnterStandbyMode(void);

#endif /* INC_STM32F446XX_PWR_DRIVER_H_ */
