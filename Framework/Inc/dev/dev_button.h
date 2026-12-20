/**
 * @file    dev_button.h
 * @brief   Portable push-button device with deterministic debounce over GPIO.
 * @ingroup dev_button
 *
 * Dev_Button wraps a GPIO handle and pin into a reusable button component with
 * software debounce. Time is injected through Dev_Button_Process() so the device
 * has no dependency on any MCU timer or platform tick.
 *
 * Device code includes only HAL Interface and Common headers — no MCU, platform,
 * or BSP includes.
 */

#ifndef DEV_BUTTON_H
#define DEV_BUTTON_H

#include "hal/hal_gpio.h"
#include "common/common_status.h"

/*
 * @Dev_ButtonState_t
 * Debounced button state.
 */
typedef enum
{
	Dev_ButtonState_RELEASED	= 0, /**< Button is not pressed (inactive level). */
	Dev_ButtonState_PRESSED		= 1 /**< Button is pressed (active level). */
} Dev_ButtonState_t;

/*
 * @Dev_Button_t
 * Button device context. Stores a borrowed GPIO handle, pin, active level,
 * debounce period, and debounce state machine fields.
 */
typedef struct
{
	HAL_GPIO_Handle_t *gpio; /**< Borrowed GPIO handle; not owned by device. */
	HAL_GPIO_Pin_t pin; /**< Pin identity; opaque to upper layers. */
	uint32_t debounce_ms; /**< Debounce period in milliseconds. */
	uint32_t last_change_time_ms; /**< Timestamp of last level change. */
	HAL_GPIO_State_t active_state; /**< level that means the button is pressed. */
	bool initialized; /**< true after successful Dev_Button_Init. */
	Dev_ButtonState_t stable_state; /**< Last debounced (reported) state. */
	Dev_ButtonState_t current_state; /**< Current raw-level-derived state. */
	bool change_pending; /**< true when a level change awaits debounce. */
	uint8_t reserved[3]; /**< Tail padding for ABI alignment. */
} Dev_Button_t;

/**
 * @brief Initialize a button device.
 *
 * @param[out] button      Button device context; must not be NULL.
 * @param[in]  gpio        Borrowed GPIO handle; must not be NULL.
 * @param[in]  pin         GPIO pin identity; interpreted by the HAL backend only.
 * @param[in]  active_state level that means the button is pressed.
 * @param[in]  debounce_ms Debounce period in milliseconds (must be > 0).
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if any pointer argument is NULL,
 *         @p debounce_ms is 0, or @p active_state is not HAL_GPIO_LOW or
 *         HAL_GPIO_HIGH.
 * @retval GPIO HAL status when the initial HAL_GPIO_Read() fails (for example
 *         FW_STATUS_NOT_SUPPORTED or FW_STATUS_TIMEOUT); the status is
 *         propagated and the device stays uninitialized.
 *
 * @note Task context. The GPIO handle must already be initialized and the pin
 *       configured as input via the GPIO HAL before calling this function.
 */
FW_Status_t Dev_Button_Init(Dev_Button_t *button,
							HAL_GPIO_Handle_t *gpio,
							HAL_GPIO_Pin_t pin,
							HAL_GPIO_State_t active_state,
							uint32_t debounce_ms);

/**
 * @brief Process one button debounce tick.
 *
 * Called repeatedly from the application superloop with an injected
 * millisecond timestamp. Performs deterministic debounce using only the
 * supplied time — no MCU timer or platform tick is used.
 *
 * @param[in,out] button     Button device context; must not be NULL and
 *                           must be initialized.
 * @param[in]     current_time_ms Current monotonic millisecond timestamp.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p button is NULL or not initialized.
 * @retval GPIO HAL status otherwise.
 *
 * @note Task context. Must be called at a regular interval from the
 *       application loop. Time wrap (uint32_t overflow) is handled by
 *       comparing elapsed time as a modular difference.
 */
FW_Status_t Dev_Button_Process(Dev_Button_t *button, uint32_t current_time_ms);

/**
 * @brief Query the current debounced button state.
 *
 * @param[in]  button Button device context; must not be NULL and initialized.
 * @param[out] state  Filled with Dev_ButtonState_PRESSED or _RELEASED.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p button or @p state is NULL, or if the
 *         device is not initialized.
 */
FW_Status_t Dev_Button_GetState(const Dev_Button_t *button,
								Dev_ButtonState_t *state);

#endif /* DEV_BUTTON_H */
