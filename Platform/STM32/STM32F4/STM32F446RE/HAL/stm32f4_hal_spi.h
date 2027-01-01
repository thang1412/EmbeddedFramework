/**
 * @file    stm32f4_hal_spi.h
 * @brief   STM32F446RE platform SPI HAL backend header.
 * @ingroup platform_stm32f4
 *
 * Implements the Framework SPI contract in Framework/Inc/hal/hal_spi.h on
 * top of the imported STM32F446RE SPI driver. Exports STM32F4_SPI_Ops and
 * STM32F4_SPI_ContextInit for composition-root, BSP, and test use.
 *
 * This is a platform-specific header; it may include vendor and driver types
 * and must never be included by Framework upper layers.
 */

#ifndef STM32F4_HAL_SPI_H
#define STM32F4_HAL_SPI_H

#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_spi.h"
#include "common/common_status.h"
#include "common/common_types.h"

#include "stm32f446xx.h"
#include "stm32f446xx_spi_driver.h"

/*
 * @STM32F4_SPI_INSTANCE_T
 * Portable SPI instance identity used by the composition root and BSP without
 * naming peripheral base addresses. SPI1 and SPI4 hang on APB2; SPI2 and SPI3
 * hang on APB1.
 */
typedef enum
{
	STM32F4_SPI_INSTANCE_SPI1	= 0, /**< SPI1 */
	STM32F4_SPI_INSTANCE_SPI2	= 1, /**< SPI2 */
	STM32F4_SPI_INSTANCE_SPI3	= 2, /**< SPI3 */
	STM32F4_SPI_INSTANCE_SPI4	= 3, /**< SPI4 */
	STM32F4_SPI_INSTANCE_COUNT	= 4 /**< Number of supported instances. */
} STM32F4_SPI_Instance_t;

/*
 * @STM32F4_SPI_CONTEXT_T
 * Backend context for one SPI instance: caller-owned, created by the
 * composition root through STM32F4_SPI_ContextInit(), and bound to a
 * HAL_SPI_Handle_t. Fields are backend private state.
 */
typedef struct
{
	SPI_Handle_t spi_handle; /**< SPI driver handle owned by this backend after init. */
	STM32F4_SPI_Instance_t	instance; /**< Bound STM32F446RE instance. */
	bool is_initialized; /**< True after successful init. */
	bool is_configured; /**< True after successful configure. */
	bool is_busy; /**< True while an operation is in progress. */
} STM32F4_SPI_Context_t;

/*
 * @STM32F4_SPI_OPS
 * Exported const ops table; bound to handles by the composition root.
 */
extern const HAL_SPI_Ops_t STM32F4_SPI_Ops;

/**
 * @brief Initialize an STM32F4 SPI backend context for one instance.
 *
 * Initializes the caller-owned context storage to the inactive, unconfigured
 * state and binds the instance base address. No peripheral clock or register is
 * touched until HAL_SPI_Init()/HAL_SPI_Configure() are called.
 *
 * @param[out] ctx      Context storage; must not be NULL.
 * @param[in]  instance SPI instance identity.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p ctx is NULL or @p instance is out of range.
 *
 * @note Task context only; non-blocking; not ISR-safe.
 */
FW_Status_t STM32F4_SPI_ContextInit(STM32F4_SPI_Context_t *ctx,
									STM32F4_SPI_Instance_t instance);

#endif /* STM32F4_HAL_SPI_H */
