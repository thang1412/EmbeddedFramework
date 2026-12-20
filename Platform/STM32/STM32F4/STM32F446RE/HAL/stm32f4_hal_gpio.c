/**
 * @file    stm32f4_hal_gpio.c
 * @brief   STM32F446RE platform GPIO HAL backend implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f4_hal_gpio.h"

#include <stddef.h>

#include "common/common_status.h"

/*
 * @brief Maximum valid pin number (0..15).
 */
#define STM32F4_GPIO_PIN_MAX		15U

/*
 * @brief Number of supported ports (GPIOA .. GPIOH).
 */
#define STM32F4_GPIO_PORT_COUNT		8U

/*
 * @stm32f4_gpio_port_table
 * Maps portable port IDs to STM32 port base addresses.
 */
static GPIO_RegDef_t *stm32f4_gpio_port_table[STM32F4_GPIO_PORT_COUNT] =
{
	GPIOA, GPIOB, GPIOC, GPIOD, GPIOE, GPIOF, GPIOG, GPIOH
};

/*
 * @stm32f4_gpio_map_status
 * Translates the imported driver Status_t to FW_Status_t.
 * The driver Status_t has no BUSY value; GPIO pin operations are blocking and
 * do not report busy. A richer busy/status model is deferred to a later
 * driver-hardening plan.
 */
static FW_Status_t stm32f4_gpio_map_status(Status_t status)
{
	switch (status)
	{
		case STATUS_OK: return FW_STATUS_OK;
		case STATUS_ERROR: return FW_STATUS_ERROR;
		case STATUS_TIMEOUT: return FW_STATUS_TIMEOUT;
	}

	return FW_STATUS_ERROR;
}

/*
 * @stm32f4_gpio_map_speed
 * Maps portable HAL_GPIO_Speed_t to the driver's GPIO_PinSpeed.
 * Driver uses GPIO_SPEED_FAST where the portable enum says HIGH.
 */
static uint8_t stm32f4_gpio_map_speed(HAL_GPIO_Speed_t speed)
{
	switch (speed)
	{
		case HAL_GPIO_SPEED_LOW: return GPIO_SPEED_LOW;
		case HAL_GPIO_SPEED_MEDIUM: return GPIO_SPEED_MEDIUM;
		case HAL_GPIO_SPEED_HIGH: return GPIO_SPEED_FAST;
		case HAL_GPIO_SPEED_VERY_HIGH: return GPIO_SPEED_HIGH;
	}

	return 0xFFU;
}

/*
 * @stm32f4_gpio_map_output_type
 * Maps portable HAL_GPIO_OutputType_t to the driver's GPIO_PinOPType.
 */
static uint8_t stm32f4_gpio_map_output_type(HAL_GPIO_OutputType_t type)
{
	switch (type)
	{
		case HAL_GPIO_OUTPUT_TYPE_PUSH_PULL: return GPIO_OP_TYPE_PP;
		case HAL_GPIO_OUTPUT_TYPE_OPEN_DRAIN: return GPIO_OP_TYPE_OD;
	}

	return 0xFFU;
}

/*
 * @stm32f4_gpio_map_state
 * Maps portable HAL_GPIO_State_t to the driver's GPIO_PinState_t.
 */
static uint8_t stm32f4_gpio_map_state(HAL_GPIO_State_t state)
{
	switch (state)
	{
		case HAL_GPIO_LOW: return GPIO_PIN_RESET;
		case HAL_GPIO_HIGH: return GPIO_PIN_SET;
	}

	return 0xFFU;
}

/*
 * @stm32f4_gpio_validate_pin
 * Validates that the pin belongs to the context's port and pin is in range.
 */
static bool stm32f4_gpio_validate_pin(const STM32F4_GPIO_Context_t *ctx,
										HAL_GPIO_Pin_t pin)
{
	if (ctx == NULL)
	{
		return false;
	}
	if ((ctx->port == NULL) || (pin.pin > STM32F4_GPIO_PIN_MAX))
	{
		return false;
	}
	if (pin.port != (uint16_t)ctx->port_id)
	{
		return false;
	}
	return true;
}

/*
 * @stm32f4_gpio_validate_config
 * Validates a portable config and fills the driver config structure.
 *
 * Forward declarations: map_mode and map_pull are defined after this function.
 */
static uint8_t stm32f4_gpio_map_mode(HAL_GPIO_Mode_t mode);
static uint8_t stm32f4_gpio_map_pull(HAL_GPIO_Pull_t pull);

static bool stm32f4_gpio_validate_config(const HAL_GPIO_Config_t *config,
											GPIO_PinConfig_t *driver_config)
{
	uint8_t mode;
	uint8_t pull;
	uint8_t speed;
	uint8_t otype;

	if ((config == NULL) || (driver_config == NULL))
	{
		return false;
	}

	mode = stm32f4_gpio_map_mode(config->mode);
	pull = stm32f4_gpio_map_pull(config->pull);
	speed = stm32f4_gpio_map_speed(config->speed);
	otype = stm32f4_gpio_map_output_type(config->output_type);

	if ((mode == 0xFFU) || (pull == 0xFFU) ||
		(speed == 0xFFU) || (otype == 0xFFU))
	{
		return false;
	}

	if (config->alternate_function > 15U)
	{
		return false;
	}

	driver_config->GPIO_PinNumber = 0; /* filled by caller */
	driver_config->GPIO_PinMode = mode;
	driver_config->GPIO_PinSpeed = speed;
	driver_config->GPIO_PinPuPdControl = pull;
	driver_config->GPIO_PinOPType = otype;
	driver_config->GPIO_PinAltFunMode = config->alternate_function;

	return true;
}

/*
 * @stm32f4_gpio_map_mode
 * Maps portable HAL_GPIO_Mode_t to the driver's GPIO_PinMode.
 */
static uint8_t stm32f4_gpio_map_mode(HAL_GPIO_Mode_t mode)
{
	switch (mode)
	{
		case HAL_GPIO_MODE_INPUT: return GPIO_MODE_IN;
		case HAL_GPIO_MODE_OUTPUT: return GPIO_MODE_OUT;
		case HAL_GPIO_MODE_ALTERNATE: return GPIO_MODE_ALTFN;
		case HAL_GPIO_MODE_ANALOG: return GPIO_MODE_ANALOG;
	}

	return 0xFFU;
}

/*
 * @stm32f4_gpio_map_pull
 * Maps portable HAL_GPIO_Pull_t to the driver's GPIO_PinPuPdControl.
 */
static uint8_t stm32f4_gpio_map_pull(HAL_GPIO_Pull_t pull)
{
	switch (pull)
	{
		case HAL_GPIO_PULL_NONE: return GPIO_NO_PUPD;
		case HAL_GPIO_PULL_UP: return GPIO_PIN_PU;
		case HAL_GPIO_PULL_DOWN: return GPIO_PIN_PD;
	}

	return 0xFFU;
}

/*
 * @stm32f4_gpio_init
 * Backend init: enables the port clock through the imported driver.
 */
static FW_Status_t stm32f4_gpio_init(HAL_GPIO_Handle_t *handle)
{
	STM32F4_GPIO_Context_t *ctx;
	Status_t driver_status;

	if ((handle == NULL) || (handle->context == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx = (STM32F4_GPIO_Context_t *)handle->context;

	if (ctx->port == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (ctx->clock_enabled)
	{
		return FW_STATUS_OK;
	}

	driver_status = GPIO_PeriClockControl(ctx->port, ENABLE);
	if (driver_status != STATUS_OK)
	{
		return stm32f4_gpio_map_status(driver_status);
	}

	ctx->clock_enabled = true;
	return FW_STATUS_OK;
}

/*
 * @stm32f4_gpio_configure
 * Backend configure: applies one pin's portable configuration.
 */
static FW_Status_t stm32f4_gpio_configure(HAL_GPIO_Handle_t *handle,
											HAL_GPIO_Pin_t pin,
											const HAL_GPIO_Config_t *config)
{
	STM32F4_GPIO_Context_t *ctx;
	GPIO_PinConfig_t driver_config;
	GPIO_Handle_t driver_handle;
	Status_t driver_status;

	if ((handle == NULL) || (handle->context == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx = (STM32F4_GPIO_Context_t *)handle->context;

	if (!stm32f4_gpio_validate_pin(ctx, pin))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (!stm32f4_gpio_validate_config(config, &driver_config))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	driver_config.GPIO_PinNumber = (uint8_t)pin.pin;

	driver_handle.pGPIOx = ctx->port;
	driver_handle.GPIO_PinConfig = driver_config;

	/* GPIO_Init enables the port clock if needed and applies the config. */
	driver_status = GPIO_Init(&driver_handle);
	if (driver_status != STATUS_OK)
	{
		return stm32f4_gpio_map_status(driver_status);
	}

	ctx->clock_enabled = true;
	return FW_STATUS_OK;
}

/*
 * @stm32f4_gpio_write
 * Backend write: drives one pin to the requested state.
 */
static FW_Status_t stm32f4_gpio_write(HAL_GPIO_Handle_t *handle,
										HAL_GPIO_Pin_t pin,
										HAL_GPIO_State_t state)
{
	STM32F4_GPIO_Context_t *ctx;
	Status_t driver_status;

	if ((handle == NULL) || (handle->context == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx = (STM32F4_GPIO_Context_t *)handle->context;

	if (!stm32f4_gpio_validate_pin(ctx, pin))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	uint8_t driver_state = stm32f4_gpio_map_state(state);
	if (driver_state == 0xFFU)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	driver_status = GPIO_PinWrite(ctx->port, (uint8_t)pin.pin, driver_state);
	if (driver_status != STATUS_OK)
	{
		return stm32f4_gpio_map_status(driver_status);
	}

	return FW_STATUS_OK;
}

/*
 * @stm32f4_gpio_read
 * Backend read: samples one pin input level.
 */
static FW_Status_t stm32f4_gpio_read(HAL_GPIO_Handle_t *handle,
										HAL_GPIO_Pin_t pin,
										HAL_GPIO_State_t *state)
{
	STM32F4_GPIO_Context_t *ctx;
	uint8_t driver_state;

	if ((handle == NULL) || (handle->context == NULL) || (state == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx = (STM32F4_GPIO_Context_t *)handle->context;

	if (!stm32f4_gpio_validate_pin(ctx, pin))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	driver_state = GPIO_PinRead(ctx->port, (uint8_t)pin.pin);
	*state = (driver_state != 0U) ? HAL_GPIO_HIGH : HAL_GPIO_LOW;

	return FW_STATUS_OK;
}

/*
 * @stm32f4_gpio_toggle
 * Backend toggle: inverts one pin output level.
 */
static FW_Status_t stm32f4_gpio_toggle(HAL_GPIO_Handle_t *handle,
										HAL_GPIO_Pin_t pin)
{
	STM32F4_GPIO_Context_t *ctx;
	Status_t driver_status;

	if ((handle == NULL) || (handle->context == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx = (STM32F4_GPIO_Context_t *)handle->context;

	if (!stm32f4_gpio_validate_pin(ctx, pin))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	driver_status = GPIO_PinToggle(ctx->port, (uint8_t)pin.pin);
	if (driver_status != STATUS_OK)
	{
		return stm32f4_gpio_map_status(driver_status);
	}

	return FW_STATUS_OK;
}

/*
 * STM32F4_GPIO_OPS
 * Exported const ops table.
 */
const HAL_GPIO_Ops_t STM32F4_GPIO_Ops =
{
	.init = stm32f4_gpio_init,
	.configure = stm32f4_gpio_configure,
	.write = stm32f4_gpio_write,
	.read = stm32f4_gpio_read,
	.toggle = stm32f4_gpio_toggle,
};

/*
 * STM32F4_GPIO_ContextInit
 */
FW_Status_t STM32F4_GPIO_ContextInit(STM32F4_GPIO_Context_t *ctx,
										STM32F4_GPIO_PortId_t port_id)
{
	if (ctx == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (port_id >= STM32F4_GPIO_PORT_COUNT)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	ctx->port = stm32f4_gpio_port_table[port_id];
	ctx->port_id = port_id;
	ctx->clock_enabled = false;

	return FW_STATUS_OK;
}

/*
 * STM32F4_GPIO_PortBase
 */
GPIO_RegDef_t *STM32F4_GPIO_PortBase(STM32F4_GPIO_PortId_t port_id)
{
	if (port_id >= STM32F4_GPIO_PORT_COUNT)
	{
		return NULL;
	}

	return stm32f4_gpio_port_table[port_id];
}
