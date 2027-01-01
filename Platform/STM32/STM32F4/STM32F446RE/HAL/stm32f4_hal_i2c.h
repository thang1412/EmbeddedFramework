/**
 * @file    stm32f4_hal_i2c.h
 * @brief   STM32F446RE platform I2C HAL backend header.
 * @ingroup platform_stm32f4
 *
 * Implements the Framework I2C contract in Framework/Inc/hal/hal_i2c.h on
 * top of the imported STM32F446RE I2C driver. Exports STM32F4_I2C_Ops and
 * STM32F4_I2C_ContextInit for composition-root, BSP, and test use.
 *
 * This is a platform-specific header; it may include vendor and driver types
 * and must never be included by Framework upper layers.
 */

#ifndef STM32F4_HAL_I2C_H
#define STM32F4_HAL_I2C_H

#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_i2c.h"
#include "common/common_status.h"
#include "common/common_types.h"

#include "stm32f446xx.h"
#include "stm32f446xx_i2c_driver.h"

/*
 * @STM32F4_I2C_INSTANCE_T
 * Portable I2C instance identity used by the composition root and BSP without
 * naming peripheral base addresses. Values map one-to-one to the STM32F446RE
 * instances I2C1, I2C2, and I2C3 (all on APB1).
 */
typedef enum
{
	STM32F4_I2C_INSTANCE_I2C1	= 0, /**< I2C1 */
	STM32F4_I2C_INSTANCE_I2C2	= 1, /**< I2C2 */
	STM32F4_I2C_INSTANCE_I2C3	= 2, /**< I2C3 */
	STM32F4_I2C_INSTANCE_COUNT	= 3 /**< Number of supported instances. */
} STM32F4_I2C_Instance_t;

/*
 * @STM32F4_I2C_CONTEXT_T
 * Backend context for one I2C instance: caller-owned, created by the
 * composition root through STM32F4_I2C_ContextInit(), and bound to a
 * HAL_I2C_Handle_t. Fields are backend private state.
 */
typedef struct
{
	I2C_Handle_t i2c_handle; /**< I2C driver handle owned by this backend after init. */
	STM32F4_I2C_Instance_t	instance; /**< Bound STM32F446RE instance. */
	bool is_initialized; /**< True after successful init. */
	bool is_configured; /**< True after successful configure. */
	bool is_busy; /**< True while an operation is in progress. */
} STM32F4_I2C_Context_t;

/*
 * @STM32F4_I2C_OPS
 * Exported const ops table; bound to handles by the composition root.
 */
extern const HAL_I2C_Ops_t STM32F4_I2C_Ops;

/**
 * @brief Initialize an STM32F4 I2C backend context for one instance.
 *
 * Initializes the caller-owned context storage to the inactive, unconfigured
 * state and binds the instance base address. No peripheral clock or register is
 * touched until HAL_I2C_Init()/HAL_I2C_Configure() are called.
 *
 * @param[out] ctx      Context storage; must not be NULL.
 * @param[in]  instance I2C instance identity.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p ctx is NULL or @p instance is out of range.
 *
 * @note Task context only; non-blocking; not ISR-safe.
 */
FW_Status_t STM32F4_I2C_ContextInit(STM32F4_I2C_Context_t *ctx,
									STM32F4_I2C_Instance_t instance);

#endif /* STM32F4_HAL_I2C_H */
