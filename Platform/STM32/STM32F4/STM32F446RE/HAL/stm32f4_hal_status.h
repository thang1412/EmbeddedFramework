/**
 * @file    stm32f4_hal_status.h
 * @brief   Shared STM32F4 driver-status to framework-status mapping.
 * @ingroup platform_stm32f4
 *
 * Platform HAL backends return FW_Status_t at the framework boundary. Every
 * driver Status_t value has one explicit mapping here; no backend keeps a
 * private catch-all mapper. A new Status_t enumerator should be added to this
 * switch immediately so the compiler reports an unhandled enum value.
 */

#ifndef STM32F4_HAL_STATUS_H
#define STM32F4_HAL_STATUS_H

#include "common/common_status.h"

#include "stm32f446xx.h"

/**
 * @brief Translate a register-level driver status to the framework status.
 *
 * @param[in] status Driver status returned by the STM32F446RE driver.
 *
 * @return The matching FW_Status_t value.
 */
static inline FW_Status_t STM32F4_HAL_StatusFromDriver(Status_t status)
{
	switch (status)
	{
		case STATUS_OK: return FW_STATUS_OK;
		case STATUS_ERROR: return FW_STATUS_ERROR;
		case STATUS_TIMEOUT: return FW_STATUS_TIMEOUT;
		case STATUS_BUSY: return FW_STATUS_BUSY;
		case STATUS_INVALID_PARAM: return FW_STATUS_INVALID_PARAM;
		case STATUS_NOT_SUPPORTED: return FW_STATUS_NOT_SUPPORTED;
	}

	return FW_STATUS_ERROR;
}

#endif /* STM32F4_HAL_STATUS_H */
