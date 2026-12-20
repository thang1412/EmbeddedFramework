/**
 * @file    stm32f446xx_crc_driver.h
 * @brief   STM32F446RE CRC driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_CRC_DRIVER_H_
#define INC_STM32F446XX_CRC_DRIVER_H_

#include "stm32f446xx.h"

/*
 * @CRC_POLYSIZE
 * polynomial size: width of the polynomial
 */
#define CRC_POLYSIZE_32BIT		0
#define CRC_POLYSIZE_16BIT		1
#define CRC_POLYSIZE_8BIT		2
#define CRC_POLYSIZE_7BIT		3

/*
 * @CRC_REV_IN
 * Input data reversal mode
 */
#define CRC_REV_IN_NONE			0
#define CRC_REV_IN_BYTE			1
#define CRC_REV_IN_HALFWORD		2
#define CRC_REV_IN_WORD			3

/*
 * @CRC_REV_OUT
 * Output data reversal
 */
#define CRC_REV_OUT_DISABLE		0
#define CRC_REV_OUT_ENABLE		1

/******************************************************************************************
 * APIs supported by this driver
******************************************************************************************/

/* Peripheral Clock setup */

/*********************************************************************
 * @fn                CRC_PeripheralClockControl
 *
 * @brief             Enables or disables the AHB1 clock of the CRC unit. CRCEN is
 *                    RCC_AHB1ENR bit 12. One register write, no polling. Every other CRC_*
 *                    call needs the clock on, so this runs first.
 *                    A thin wrapper over the shared PeripheralClockControl primitive
 *                    through PERIPHERAL_CLOCK_CONTROL, so the clock table stays
 *                    private to this driver.
 *
 * @param[in]         enable: ENABLE turns the clock on, DISABLE turns it off
 *
 * @return            STATUS_OK from PERIPHERAL_CLOCK_CONTROL (PeripheralClockControl).
 */
Status_t CRC_PeripheralClockControl(uint8_t enable);

/* Reset and configuration */

/*********************************************************************
 * @fn                CRC_Reset
 *
 * @brief             Resets the CRC calculator by setting CRC_CR RESET, so the data
 *                    register returns to 0xFFFFFFFF and the next word starts a new
 *                    calculation. One register write, no polling.
 *
 * @return            STATUS_OK. The call cannot fail.
 */
Status_t CRC_Reset(void);

/*********************************************************************
 * @fn                CRC_Config
 *
 * @brief             Programs POLYSIZE, REV_IN and REV_OUT in CRC_CR, one field write each, and
 *                    resets the calculator before the fields are touched. The STM32F446 fixes the
 *                    polynomial at 0x04C11DB7 and has no register for it, so only its width is
 *                    selectable. Rejects an out-of-range argument before it touches a register.
 *
 * @param[in]         poly_size: CRC_POLYSIZE_7BIT up to CRC_POLYSIZE_32BIT
 * @param[in]         rev_in: input reversal, CRC_REV_IN_NONE up to CRC_REV_IN_WORD
 * @param[in]         rev_out: output reversal, CRC_REV_OUT_DISABLE or CRC_REV_OUT_ENABLE
 *
 * @return            STATUS_OK, or STATUS_INVALID_PARAM when a parameter is out of range
 */
Status_t CRC_Config(uint8_t poly_size, uint8_t rev_in, uint8_t rev_out);

/* Computation */

/*********************************************************************
 * @fn                CRC_Calculate
 *
 * @brief             Writes one 32-bit word to the CRC data register and returns the updated
 *                    CRC. Each call advances the running value, so feed the words of a message
 *                    in order. Blocking for one register write, no polling.
 *
 * @param[in]         data: 32-bit word to feed into the calculator
 *
 * @return            The CRC value after the word has been absorbed
 */
uint32_t CRC_Calculate(uint32_t data);

/*********************************************************************
 * @fn                CRC_CalculateBuffer
 *
 * @brief             Feeds length consecutive 32-bit words into the calculator and returns the
 *                    final CRC. A NULL buffer is rejected before the loop. Blocking for
 *                    length register writes, no polling.
 *
 * @param[in]         buffer: pointer to length words, NULL returns 0U
 * @param[in]         length: number of words to feed, 0 leaves the CRC untouched
 *
 * @return            The CRC value after the last word, or 0U when buffer is NULL
 */
uint32_t CRC_CalculateBuffer(const uint32_t *buffer, uint32_t length);

/*********************************************************************
 * @fn                CRC_CalculateBuffer8
 *
 * @brief             Computes the CRC of length consecutive bytes in software using the
 *                    fixed STM32F446 CRC-32/MPEG-2 polynomial (0x04C11DB7), MSB-first, from
 *                    the reset seed 0xFFFFFFFF. The hardware CRC data register accepts only
 *                    32-bit words, so bytes are not written to CRC_DR one at a time.
 *
 * @param[in]         buffer: pointer to length bytes, NULL returns 0U
 * @param[in]         length: number of bytes to process, 0 returns the reset seed
 *
 * @return            The CRC value after the last byte, or 0U when buffer is NULL
 *
 * @Note              This byte API is independent of the CRC_CR reversal/polynomial-size
 *                    settings and does not advance the hardware word calculator. Use
 *                    CRC_Calculate/CRC_CalculateBuffer for hardware word transfers.
 */
uint32_t CRC_CalculateBuffer8(const uint8_t *buffer, uint32_t length);

/*********************************************************************
 * @fn                CRC_ReadIDR
 *
 * @brief             Reads the CRC independent data register (IDR). On the F446 the CRC has no
 *                    programmable initial value register and no separate polynomial register, so
 *                    IDR is one byte of scratch space the application may use between
 *                    calculations. Blocking, one register read.
 *
 * @return            Current IDR contents.
 */
uint32_t CRC_ReadIDR(void);

#endif /* INC_STM32F446XX_CRC_DRIVER_H_ */
