/**
 * @file    dev_led.h
 * @brief   Portable LED device over the GPIO HAL contract.
 * @ingroup dev_led
 *
 * Dev_LED wraps a GPIO handle and pin into a reusable LED component. The LED's
 * active state (active-high or active-low) is supplied at initialization by the
 * board/composition root; the device itself never interprets board pin values.
 *
 * Device code includes only HAL Interface and Common headers — no MCU, platform,
 * or BSP includes.
 */

#ifndef DEV_LED_H
#define DEV_LED_H

#include "hal/hal_gpio.h"
#include "common/common_status.h"

/*
 * @Dev_LED_t
 * LED device context. Stores a borrowed HAL_GPIO_Handle_t and pin identity.
 * The handle and pin are provided by the composition root at init time.
 */
typedef struct
{
	HAL_GPIO_Handle_t *gpio; /**< Borrowed GPIO handle; not owned by the device. */
	HAL_GPIO_Pin_t pin; /**< Pin identity; opaque to upper layers. */
	HAL_GPIO_State_t active_state; /**< Level that turns the LED on. */
	bool initialized; /**< true after successful Dev_LED_Init. */
	uint8_t reserved[2]; /**< Padding for ABI alignment. */
} Dev_LED_t;

/**
 * @brief Initialize an LED device.
 *
 * @param[out] led        LED device context; must not be NULL.
 * @param[in]  gpio       Borrowed GPIO handle; must not be NULL.
 * @param[in]  pin        GPIO pin identity; interpreted by the HAL backend only.
 * @param[in]  active_state Level that drives the LED on (HAL_GPIO_HIGH or LOW).
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if any pointer argument is NULL or
 *         @p active_state is not HAL_GPIO_LOW or HAL_GPIO_HIGH.
 *
 * @note Task context. The GPIO handle must already be initialized via
 *       HAL_GPIO_Init() and the pin configured via HAL_GPIO_Configure().
 */
FW_Status_t Dev_LED_Init(Dev_LED_t *led,
							HAL_GPIO_Handle_t *gpio,
							HAL_GPIO_Pin_t pin,
							HAL_GPIO_State_t active_state);

/**
 * @brief Turn the LED on (drive the active level).
 *
 * @param[in] led LED device context; must not be NULL and must be initialized.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p led is NULL or not initialized.
 * @retval GPIO HAL status otherwise.
 */
FW_Status_t Dev_LED_On(Dev_LED_t *led);

/**
 * @brief Turn the LED off (drive the inactive level).
 *
 * @param[in] led LED device context; must not be NULL and must be initialized.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p led is NULL or not initialized.
 * @retval GPIO HAL status otherwise.
 */
FW_Status_t Dev_LED_Off(Dev_LED_t *led);

/**
 * @brief Toggle the LED output level.
 *
 * @param[in] led LED device context; must not be NULL and must be initialized.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p led is NULL or not initialized.
 * @retval GPIO HAL status otherwise.
 */
FW_Status_t Dev_LED_Toggle(Dev_LED_t *led);

#endif /* DEV_LED_H */
