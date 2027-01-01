/**
 * @file    stm32f4_hal_time.h
 * @brief   Platform-private active timebase helper for STM32F4 HAL backends.
 * @ingroup platform_stm32f4
 *
 * Declares the STM32F4 HAL backend view of the active TIM5 platform timebase.
 * This header is owned by the STM32F4 platform provider and visible only to
 * its own HAL backends; it includes only Common status and fixed-width types
 * (no OS Interface, Hardware HAL Interface, RTOS, or SDK headers). The
 * implementation lives in stm32f4_os_time_provider.c and is declared through
 * stm32f4_os_time_provider.h for composition-root/test callers.
 */

#ifndef STM32F4_HAL_TIME_H
#define STM32F4_HAL_TIME_H

#include <stdint.h>

#include "common/common_status.h"

/**
 * @brief Read the active STM32F4 platform timebase in milliseconds.
 *
 * @param[out] now_ms Current monotonic milliseconds; written only on success.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p now_ms is NULL.
 * @retval FW_STATUS_ERROR if no platform timebase is initialized and active;
 *         @p now_ms is not modified.
 *
 * @pre A STM32F4_OsTime_Init() call (directly or through the OS Time handle)
 *      completed successfully and remains active.
 * @note Task- and ISR-safe, non-blocking, and read-reentrant; briefly masks
 *       interrupts for a coherent snapshot. HAL backends must return an error
 *       rather than substituting a fixed poll budget when this fails.
 */
FW_Status_t STM32F4_OsTime_GetActiveMs(uint32_t *now_ms);

#endif /* STM32F4_HAL_TIME_H */
