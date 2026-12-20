/**
 * @file    hal_gpio.h
 * @brief   Portable GPIO HAL contract: ops table, handle, config, dispatch.
 * @ingroup hal_gpio
 *
 * Defines the MCU-agnostic GPIO interface that every platform backend must
 * implement. The contract uses a function-pointer ops table plus an
 * { ops, context } handle so backends can be swapped (including by host-test
 * fakes) without changing callers.
 *
 * Pin identity is an opaque HAL_GPIO_Pin_t; only the platform backend and BSP
 * interpret its fields. Configuration is an explicit HAL_GPIO_Config_t passed
 * to HAL_GPIO_Configure().
 *
 * Framework code includes only common headers; no vendor types appear here.
 */

#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include "common/common_status.h"
#include "common/common_types.h"

/*
 * @HAL_GPIO_PIN_T
 * Opaque GPIO pin identity. Only the platform backend and BSP construct or
 * interpret the port/pin fields; upper layers store and pass the value
 * opaquely.
 */
typedef struct
{
	uint16_t port; /**< Port identity; backend-owned mapping to a port base. */
	uint16_t pin; /**< Pin number within the port (0..15 for STM32F4). */
} HAL_GPIO_Pin_t;

/*
 * @HAL_GPIO_STATE_T
 * Logical pin level.
 */
typedef enum
{
	HAL_GPIO_LOW	= 0, /**< Low / reset level. */
	HAL_GPIO_HIGH	= 1 /**< High / set level. */
} HAL_GPIO_State_t;

/*
 * @HAL_GPIO_MODE_T
 * Portable pin mode, matching the four non-EXTI GPIO modes.
 */
typedef enum
{
	HAL_GPIO_MODE_INPUT		= 0, /**< Input mode. */
	HAL_GPIO_MODE_OUTPUT	= 1, /**< Output mode. */
	HAL_GPIO_MODE_ALTERNATE	= 2, /**< Alternate function mode. */
	HAL_GPIO_MODE_ANALOG	= 3 /**< Analog mode. */
} HAL_GPIO_Mode_t;

/*
 * @HAL_GPIO_PULL_T
 * Portable pull-up / pull-down selection.
 */
typedef enum
{
	HAL_GPIO_PULL_NONE	= 0, /**< No pull. */
	HAL_GPIO_PULL_UP	= 1, /**< Pull-up. */
	HAL_GPIO_PULL_DOWN	= 2 /**< Pull-down. */
} HAL_GPIO_Pull_t;

/*
 * @HAL_GPIO_SPEED_T
 * Portable output speed.
 */
typedef enum
{
	HAL_GPIO_SPEED_LOW			= 0, /**< Low speed. */
	HAL_GPIO_SPEED_MEDIUM		= 1, /**< Medium speed. */
	HAL_GPIO_SPEED_HIGH			= 2, /**< High speed. */
	HAL_GPIO_SPEED_VERY_HIGH	= 3 /**< Very high speed. */
} HAL_GPIO_Speed_t;

/*
 * @HAL_GPIO_OUTPUT_TYPE_T
 * Portable output type.
 */
typedef enum
{
	HAL_GPIO_OUTPUT_TYPE_PUSH_PULL	= 0, /**< Push-pull output. */
	HAL_GPIO_OUTPUT_TYPE_OPEN_DRAIN	= 1 /**< Open-drain output. */
} HAL_GPIO_OutputType_t;

/*
 * @HAL_GPIO_CONFIG_T
 * Explicit per-pin configuration passed to HAL_GPIO_Configure().
 * alternate_function is used only for ALTERNATE mode (0..15).
 */
typedef struct
{
	HAL_GPIO_Mode_t			mode;
	HAL_GPIO_Pull_t			pull;
	HAL_GPIO_Speed_t		speed;
	HAL_GPIO_OutputType_t	output_type;
	uint8_t alternate_function; /**< 0..15, used for ALTERNATE mode. */
} HAL_GPIO_Config_t;

/* Forward declaration for the dispatch helper signatures; the struct is defined after the ops table. */
typedef struct HAL_GPIO_Handle_t HAL_GPIO_Handle_t;

/*
 * @HAL_GPIO_OPS_T
 * Function-pointer ops table exported as a const by each backend.
 */
typedef struct
{
	FW_Status_t (*init)(void	*context);
	FW_Status_t (*configure)(void *context,
								HAL_GPIO_Pin_t pin,
								const HAL_GPIO_Config_t	*config);
	FW_Status_t (*write)(void *context,
							HAL_GPIO_Pin_t pin,
							HAL_GPIO_State_t	state);
	FW_Status_t (*read)(void *context,
						HAL_GPIO_Pin_t pin,
						HAL_GPIO_State_t	*state);
	FW_Status_t (*toggle)(void *context,
							HAL_GPIO_Pin_t	pin);
} HAL_GPIO_Ops_t;

/*
 * @HAL_GPIO_HANDLE_T
 * { ops, context } handle. The composition root binds ops and context.
 */
struct HAL_GPIO_Handle_t
{
	const HAL_GPIO_Ops_t *ops;
	void *context;
};

/*
 * Inline dispatch helpers. Each validates the handle and ops table and returns
 * FW_STATUS_INVALID_PARAM when either is NULL. A NULL op function pointer
 * returns FW_STATUS_NOT_SUPPORTED; otherwise the helper forwards the bound
 * context to the backend and propagates its status.
 */

/**
 * @brief Initialize a GPIO handle's backend/port instance.
 *
 * @param[in,out] handle GPIO handle; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle or its ops table is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the init op is NULL.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_GPIO_Init(HAL_GPIO_Handle_t *handle)
{
	if ((handle == NULL) || (handle->ops == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->init == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->init(handle->context);
}

/**
 * @brief Configure one GPIO pin.
 *
 * @param[in,out] handle GPIO handle; must not be NULL.
 * @param[in]     pin    Pin identity; interpreted by the backend only.
 * @param[in]     config Pin configuration; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, or @p config is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the configure op is NULL.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_GPIO_Configure(HAL_GPIO_Handle_t *handle,
												HAL_GPIO_Pin_t pin,
												const HAL_GPIO_Config_t *config)
{
	(void)pin;

	if ((handle == NULL) || (handle->ops == NULL) || (config == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->configure == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->configure(handle->context, pin, config);
}

/**
 * @brief Drive one GPIO pin to the requested state.
 *
 * @param[in,out] handle GPIO handle; must not be NULL.
 * @param[in]     pin    Pin identity; interpreted by the backend only.
 * @param[in]     state  Target level.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle or its ops table is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the write op is NULL.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_GPIO_Write(HAL_GPIO_Handle_t *handle,
											HAL_GPIO_Pin_t pin,
											HAL_GPIO_State_t state)
{
	(void)pin;

	if ((handle == NULL) || (handle->ops == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->write == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->write(handle->context, pin, state);
}

/**
 * @brief Sample one GPIO pin input level.
 *
 * @param[in,out] handle GPIO handle; must not be NULL.
 * @param[in]     pin    Pin identity; interpreted by the backend only.
 * @param[out]    state  Filled with the sampled level; written only on OK.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, or @p state is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the read op is NULL.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_GPIO_Read(HAL_GPIO_Handle_t *handle,
										HAL_GPIO_Pin_t pin,
										HAL_GPIO_State_t *state)
{
	(void)pin;

	if ((handle == NULL) || (handle->ops == NULL) || (state == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->read == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->read(handle->context, pin, state);
}

/**
 * @brief Invert one GPIO pin output level.
 *
 * @param[in,out] handle GPIO handle; must not be NULL.
 * @param[in]     pin    Pin identity; interpreted by the backend only.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle or its ops table is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the toggle op is NULL.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_GPIO_Toggle(HAL_GPIO_Handle_t *handle,
											HAL_GPIO_Pin_t pin)
{
	(void)pin;

	if ((handle == NULL) || (handle->ops == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->toggle == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->toggle(handle->context, pin);
}

#endif /* HAL_GPIO_H */
