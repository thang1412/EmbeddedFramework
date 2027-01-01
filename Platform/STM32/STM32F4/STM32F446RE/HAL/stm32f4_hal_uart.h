/**
 * @file    stm32f4_hal_uart.h
 * @brief   STM32F446RE platform UART HAL backend header.
 * @ingroup platform_stm32f4
 *
 * Implements the Framework UART contract in Framework/Inc/hal/hal_uart.h on
 * top of the imported STM32F446RE USART driver. Exports STM32F4_UART_Ops and
 * STM32F4_UART_ContextInit for composition-root, BSP, and test use.
 *
 * This is a platform-specific header; it may include vendor and driver types
 * and must never be included by Framework upper layers.
 */

#ifndef STM32F4_HAL_UART_H
#define STM32F4_HAL_UART_H

#include <stdbool.h>
#include <stdint.h>

#include "hal/hal_uart.h"
#include "common/common_status.h"
#include "common/common_types.h"

#include "stm32f446xx.h"
#include "stm32f446xx_usart_driver.h"

/*
 * @STM32F4_UART_INSTANCE_T
 * Portable USART/UART instance identity used by the composition root and BSP
 * without naming peripheral base addresses. Values map one-to-one to the
 * STM32F446RE instances: USART1 and USART6 on APB2; USART2, USART3, UART4 and
 * UART5 on APB1.
 */
typedef enum
{
	STM32F4_UART_INSTANCE_USART1	= 0, /**< USART1 */
	STM32F4_UART_INSTANCE_USART2	= 1, /**< USART2 */
	STM32F4_UART_INSTANCE_USART3	= 2, /**< USART3 */
	STM32F4_UART_INSTANCE_UART4		= 3, /**< UART4 */
	STM32F4_UART_INSTANCE_UART5		= 4, /**< UART5 */
	STM32F4_UART_INSTANCE_USART6	= 5, /**< USART6 */
	STM32F4_UART_INSTANCE_COUNT		= 6 /**< Number of supported instances. */
} STM32F4_UART_Instance_t;

/*
 * @STM32F4_UART_CONTEXT_T
 * Backend context for one UART instance: caller-owned, created by the
 * composition root through STM32F4_UART_ContextInit(), and bound to a
 * HAL_UART_Handle_t. Fields are backend private state.
 */
typedef struct
{
	USART_Handle_t usart_handle; /**< USART driver handle owned by this backend after init. */
	STM32F4_UART_Instance_t	instance; /**< Bound STM32F446RE instance. */
	HAL_UART_Mode_t mode; /**< Configured direction mode. */
	bool is_initialized; /**< True after successful init. */
	bool is_configured; /**< True after successful configure. */
	bool is_busy; /**< True while an operation is in progress. */
	uint8_t reserved[3]; /**< Explicit alignment padding. */
} STM32F4_UART_Context_t;

/*
 * @STM32F4_UART_OPS
 * Exported const ops table; bound to handles by the composition root.
 */
extern const HAL_UART_Ops_t STM32F4_UART_Ops;

/**
 * @brief Initialize an STM32F4 UART backend context for one instance.
 *
 * Initializes the caller-owned context storage to the inactive, unconfigured
 * state and binds the instance base address. No peripheral clock or register is
 * touched until HAL_UART_Init()/HAL_UART_Configure() are called.
 *
 * @param[out] ctx      Context storage; must not be NULL.
 * @param[in]  instance USART/UART instance identity.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p ctx is NULL or @p instance is out of range.
 *
 * @note Task context only; non-blocking; not ISR-safe.
 */
FW_Status_t STM32F4_UART_ContextInit(STM32F4_UART_Context_t *ctx,
										STM32F4_UART_Instance_t instance);

#endif /* STM32F4_HAL_UART_H */
