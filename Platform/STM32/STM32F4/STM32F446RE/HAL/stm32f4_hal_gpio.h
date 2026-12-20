/**
 * @file    stm32f4_hal_gpio.h
 * @brief   STM32F446RE platform GPIO HAL backend header.
 * @ingroup platform_stm32f4
 *
 * Implements the Framework GPIO contract in Framework/Inc/hal/hal_gpio.h on
 * top of the imported STM32F446RE GPIO driver. Exports STM32F4_GPIO_Ops and
 * STM32F4_GPIO_PortId_t for BSP and composition-root use.
 *
 * This is a platform-specific header; it may include vendor and driver types
 * and must never be included by Framework upper layers.
 */

#ifndef STM32F4_HAL_GPIO_H
#define STM32F4_HAL_GPIO_H

#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_gpio.h"
#include "common/common_status.h"
#include "common/common_types.h"

#include "stm32f446xx.h"
#include "stm32f446xx_gpio_driver.h"

/*
 * @STM32F4_GPIO_PORT_ID_T
 * Portable port identity used by the BSP to refer to a GPIO port without
 * naming GPIOA..GPIOH. Values map one-to-one to the GPIO_ClockTable rows in
 * the backend implementation.
 */
typedef enum
{
	STM32F4_GPIO_PORT_A	= 0, /**< GPIOA */
	STM32F4_GPIO_PORT_B	= 1, /**< GPIOB */
	STM32F4_GPIO_PORT_C	= 2, /**< GPIOC */
	STM32F4_GPIO_PORT_D	= 3, /**< GPIOD */
	STM32F4_GPIO_PORT_E	= 4, /**< GPIOE */
	STM32F4_GPIO_PORT_F	= 5, /**< GPIOF */
	STM32F4_GPIO_PORT_G	= 6, /**< GPIOG */
	STM32F4_GPIO_PORT_H	= 7 /**< GPIOH */
} STM32F4_GPIO_PortId_t;

/*
 * @STM32F4_GPIO_CONTEXT_T
 * Backend context for one GPIO port: the port base address and its port ID.
 * One context per bound port; created by the composition root.
 */
typedef struct
{
	GPIO_RegDef_t *port; /**< Port base address (GPIOA .. GPIOH). */
	STM32F4_GPIO_PortId_t port_id; /**< Portable port identity. */
	bool clock_enabled; /**< Port clock enable state. */
	uint8_t reserved[2]; /**< Padding for ABI alignment. */
} STM32F4_GPIO_Context_t;

/*
 * @STM32F4_GPIO_OPS
 * Exported const ops table; bound to handles by the composition root.
 */
extern const HAL_GPIO_Ops_t STM32F4_GPIO_Ops;

/**
 * @brief Build an STM32F4 GPIO context for a port.
 *
 * @param[out] ctx  Context to initialize; must not be NULL.
 * @param[in]  port_id Portable port identity.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p ctx is NULL or @p port_id is out of range.
 */
FW_Status_t STM32F4_GPIO_ContextInit(STM32F4_GPIO_Context_t *ctx,
										STM32F4_GPIO_PortId_t port_id);

/**
 * @brief Return the port base address for a portable port ID.
 *
 * @param[in] port_id Portable port identity.
 *
 * @return Port base address, or NULL if @p port_id is out of range.
 */
GPIO_RegDef_t *STM32F4_GPIO_PortBase(STM32F4_GPIO_PortId_t port_id);

#endif /* STM32F4_HAL_GPIO_H */
