/**
 * @file    main.c
 * @brief   NUCLEO-F446RE product composition root.
 * @ingroup project_nucleo_f446re
 */

#include "common/common_status.h"
#include "model_defines.h"
#include "model_features.h"

#include "bsp_nucleo_f446re.h"
#include "stm32f4_hal_clock.h"

int main(void)
{
	FW_Status_t clock_status;

	clock_status = STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig());
	if (clock_status != FW_STATUS_OK)
	{
		return 1;
	}

	// Composition root: bind the platform HAL and BSP backends here when available.
	return 0;
}
