/**
 * @file    stm32f4_os_time_provider.c
 * @brief   STM32F446RE TIM5 hardware timebase provider implementation.
 * @ingroup platform_stm32f4
 *
 * TIM5 is reserved for the platform timebase: 32-bit free-running up-counter
 * at 1 MHz (PSC derived from read-back PCLK1/APB1 prescaler/TIMPRE, ARR
 * 0xFFFFFFFF) with a rare update overflow interrupt extending the count to
 * 64-bit microseconds. M6 TIM HAL and products must not allocate TIM5.
 */

#include "stm32f4_os_time_provider.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_types.h"

#include "stm32f4_hal_status.h"
#include "stm32f446xx.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_rcc_driver.h"
#include "stm32f446xx_tim_driver.h"

/*
 * @STM32F4_OS_TIME_CONSTANTS
 * Provider constants: exact timer tick, fixed timer fields, NVIC priority, and
 * APB1 prescaler field mask.
 */

#define STM32F4_OS_TIME_TICK_HZ				1000000U
#define STM32F4_OS_TIME_PRESCALER_MAX		0xFFFFU
#define STM32F4_OS_TIME_AUTO_RELOAD			0xFFFFFFFFU
#define STM32F4_OS_TIME_IRQ_PRIORITY		15U
#define STM32F4_OS_TIME_APB1_PPRE_MASK		0x07U

/*
 * @STM32F4_OS_TIME_RCC_DCKCFGR_TIMPRE_POS
 * Bit position of TIMPRE in RCC_DCKCFGR. The device header declares DCKCFGR at
 * offset 0x8C but no field macros; RM0390 RCC_DCKCFGR places TIMPRE at bit 24.
 * The constant stays private here so the vendor device header is not edited.
 */
#define STM32F4_OS_TIME_RCC_DCKCFGR_TIMPRE_POS		24U

/*
 * @sActiveContext
 * Documented CR-03/D-027 singleton active-context pointer for the fixed
 * TIM5_IRQHandler vector. Set under Driver_EnterCriticalSection() by
 * STM32F4_OsTime_Init(), cleared on rollback, and read by the ISR and
 * STM32F4_OsTime_GetMs() under the same critical section. The pointed-to
 * context is caller-owned static storage in the composition root.
 */
static STM32F4_OsTime_Context_t *sActiveContext = NULL;

/*
 * STM32F4_OsTime_Ops
 * Exported injected time-source ops table bound by the composition root.
 */
const OS_BareMetal_Time_Source_Ops_t STM32F4_OsTime_Ops =
{
	.init = STM32F4_OsTime_Init,
	.get_ms = STM32F4_OsTime_GetMs,
};

/* @brief TIM update callback: extends the 32-bit counter overflow count in ISR context. */
static void stm32f4_os_time_update_callback(void *user_context, TIM_Handle_t *tim_handle,
	uint8_t event, uint8_t channel)
{
	STM32F4_OsTime_Context_t *ctx = (STM32F4_OsTime_Context_t *)user_context;

	(void)tim_handle;
	(void)channel;

	if ((ctx != NULL) && (event == (uint8_t)TIM_EVENT_UPDATE))
	{
		ctx->overflow_count++;
	}
}

/* @brief Restores the provider context fields to their uninitialized state. */
static void stm32f4_os_time_reset_context(STM32F4_OsTime_Context_t *ctx)
{
	ctx->tim_handle.tim_regs = TIM5;
	ctx->tim_handle.config.prescaler = 0U;
	ctx->tim_handle.config.counter_mode = TIM_COUNTER_MODE_UP;
	ctx->tim_handle.config.period = STM32F4_OS_TIME_AUTO_RELOAD;
	ctx->tim_handle.config.clock_division = TIM_CLOCK_DIVISION_DIV1;
	ctx->tim_handle.callback = NULL;
	ctx->tim_handle.user_context = NULL;
	ctx->overflow_count = 0U;
	ctx->is_initialized = false;
}

/* @brief Releases the reserved active slot and resets the caller-owned context without touching TIM5. */
static void stm32f4_os_time_release_unstarted(STM32F4_OsTime_Context_t *ctx)
{
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	if (sActiveContext == ctx)
	{
		sActiveContext = NULL;
	}
	stm32f4_os_time_reset_context(ctx);
	Driver_ExitCriticalSection(primask);
}

/* @brief Disables TIM5 interrupts and counter, clears flags, releases the active slot, and resets state. */
static void stm32f4_os_time_rollback(STM32F4_OsTime_Context_t *ctx)
{
	uint32_t primask;

	// Best-effort teardown: these driver calls cannot fail for the validated TIM5
	// instance and constants; ignore their status so every cleanup step still
	// runs. Keep the slot reserved until hardware teardown completes so another
	// init cannot claim TIM5 while it is still being released.
	primask = Driver_EnterCriticalSection();
	(void)NVIC_IRQInterruptConfig((uint8_t)IRQ_NO_TIM5, DISABLE);
	(void)TIM_InterruptControl(TIM5, TIM_IT_UPDATE, DISABLE);
	(void)TIM_CounterControl(TIM5, DISABLE);
	(void)TIM_ClearFlag(TIM5, TIM_FLAG_UPDATE);
	(void)TIM_DeInit(TIM5);
	(void)TIM_PeripheralClockControl(TIM5, DISABLE);
	if (sActiveContext == ctx)
	{
		sActiveContext = NULL;
	}
	stm32f4_os_time_reset_context(ctx);
	Driver_ExitCriticalSection(primask);
}

FW_Status_t STM32F4_OsTime_Init(void *context)
{
	STM32F4_OsTime_Context_t *ctx = (STM32F4_OsTime_Context_t *)context;
	uint32_t hclk_hz;
	uint32_t pclk1_hz;
	uint32_t apb1_ppre1;
	uint32_t timer_clock_hz;
	uint32_t prescaler;
	uint32_t primask;
	bool timpre;
	Status_t driver_status;

	if (ctx == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	//1. atomically reject a second active instance and reserve the singleton slot before touching TIM5
	primask = Driver_EnterCriticalSection();
	if ((sActiveContext != NULL) || (ctx->is_initialized))
	{
		Driver_ExitCriticalSection(primask);
		return FW_STATUS_BUSY;
	}
	stm32f4_os_time_reset_context(ctx);
	sActiveContext = ctx;
	Driver_ExitCriticalSection(primask);

	//2. read back the running clock tree and TIMPRE; reject unsupported clocks before touching TIM5
	hclk_hz = RCC_GetHCLKValue();
	pclk1_hz = RCC_GetPCLK1Value();
	apb1_ppre1 = (RCC->CFGR >> RCC_CFGR_PPRE1) & STM32F4_OS_TIME_APB1_PPRE_MASK;
	timpre = (((RCC->DCKCFGR >> STM32F4_OS_TIME_RCC_DCKCFGR_TIMPRE_POS) & 0x01U) != 0U);
	if (STM32F4_OsTime_ComputeTimerClock(hclk_hz, pclk1_hz, apb1_ppre1, timpre,
		&timer_clock_hz) != FW_STATUS_OK)
	{
		stm32f4_os_time_release_unstarted(ctx);
		return FW_STATUS_ERROR;
	}
	if (STM32F4_OsTime_ComputePrescaler(timer_clock_hz, &prescaler) != FW_STATUS_OK)
	{
		stm32f4_os_time_release_unstarted(ctx);
		return FW_STATUS_ERROR;
	}

	//3. configure TIM5 as a free-running 32-bit 1 MHz up-counter with the counter disabled
	ctx->tim_handle.config.prescaler = prescaler;
	driver_status = TIM_Init(&ctx->tim_handle);
	if (driver_status != STATUS_OK)
	{
		stm32f4_os_time_rollback(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	//4. clear the counter and any stale update flag before the interrupt path is armed
	TIM5->CNT = 0U;
	driver_status = TIM_ClearFlag(TIM5, TIM_FLAG_UPDATE);
	if (driver_status != STATUS_OK)
	{
		stm32f4_os_time_rollback(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	//5. register the per-handle callback and arm the TIM5 update interrupt while NVIC stays disabled
	driver_status = TIM_RegisterCallback(&ctx->tim_handle, stm32f4_os_time_update_callback, ctx);
	if (driver_status != STATUS_OK)
	{
		stm32f4_os_time_rollback(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}
	driver_status = TIM_InterruptControl(TIM5, TIM_IT_UPDATE, ENABLE);
	if (driver_status != STATUS_OK)
	{
		stm32f4_os_time_rollback(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}
	driver_status = NVIC_IRQPriorityConfig((uint8_t)IRQ_NO_TIM5, STM32F4_OS_TIME_IRQ_PRIORITY);
	if (driver_status != STATUS_OK)
	{
		stm32f4_os_time_rollback(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	//6. the singleton slot was reserved before hardware setup; enable the vector and start the counter
	driver_status = NVIC_IRQInterruptConfig((uint8_t)IRQ_NO_TIM5, ENABLE);
	if (driver_status != STATUS_OK)
	{
		stm32f4_os_time_rollback(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}
	driver_status = TIM_CounterControl(TIM5, ENABLE);
	if (driver_status != STATUS_OK)
	{
		stm32f4_os_time_rollback(ctx);
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	ctx->is_initialized = true;
	return FW_STATUS_OK;
}

FW_Status_t STM32F4_OsTime_GetMs(void *context, uint32_t *now_ms)
{
	STM32F4_OsTime_Context_t *ctx = (STM32F4_OsTime_Context_t *)context;
	uint32_t primask;
	uint32_t counter_us;
	uint32_t overflow_count;
	Status_t driver_status;

	//1. validate boundary arguments and provider state
	if ((ctx == NULL) || (now_ms == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}
	if (!ctx->is_initialized)
	{
		return FW_STATUS_ERROR;
	}

	//2. snapshot the coherent 64-bit microsecond state under the critical section
	primask = Driver_EnterCriticalSection();
	if (sActiveContext != ctx)
	{
		Driver_ExitCriticalSection(primask);
		return FW_STATUS_ERROR;
	}
	do
	{
		if (TIM_GetFlagStatus(TIM5, TIM_FLAG_UPDATE) == (uint8_t)FLAG_SET)
		{
			driver_status = TIM_ClearFlag(TIM5, TIM_FLAG_UPDATE);
			if (driver_status != STATUS_OK)
			{
				Driver_ExitCriticalSection(primask);
				return STM32F4_HAL_StatusFromDriver(driver_status);
			}
			ctx->overflow_count++;
		}
		counter_us = TIM5->CNT;
	}
	while (TIM_GetFlagStatus(TIM5, TIM_FLAG_UPDATE) == (uint8_t)FLAG_SET);
	overflow_count = ctx->overflow_count;
	Driver_ExitCriticalSection(primask);

	//3. convert outside the critical section and publish the output only on success
	*now_ms = STM32F4_OsTime_ComposeMs(overflow_count, counter_us);
	return FW_STATUS_OK;
}

FW_Status_t STM32F4_OsTime_GetActiveMs(uint32_t *now_ms)
{
	STM32F4_OsTime_Context_t *ctx;
	uint32_t primask;

	if (now_ms == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	// snapshot the published active context; GetMs() revalidates initialization and ownership
	primask = Driver_EnterCriticalSection();
	ctx = sActiveContext;
	Driver_ExitCriticalSection(primask);
	if (ctx == NULL)
	{
		return FW_STATUS_ERROR;
	}

	return STM32F4_OsTime_GetMs(ctx, now_ms);
}

void TIM5_IRQHandler(void)
{
	STM32F4_OsTime_Context_t *ctx;
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	ctx = sActiveContext;
	if (ctx != NULL)
	{
		TIM_UpdateInterruptHandler(&ctx->tim_handle);
	}
	Driver_ExitCriticalSection(primask);
}

FW_Status_t STM32F4_OsTime_ComputeTimerClock(uint32_t hclk_hz, uint32_t pclk1_hz,
	uint32_t apb1_ppre1, bool timpre, uint32_t *timer_clock_hz)
{
	uint32_t divider;
	uint64_t clock_hz;

	if ((timer_clock_hz == NULL) || (hclk_hz == 0U) || (pclk1_hz == 0U) || (apb1_ppre1 > 0x07U))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (apb1_ppre1 < 0x04U)
	{
		divider = 1U;
	}
	else if (apb1_ppre1 == 0x04U)
	{
		divider = 2U;
	}
	else if (apb1_ppre1 == 0x05U)
	{
		divider = 4U;
	}
	else if (apb1_ppre1 == 0x06U)
	{
		divider = 8U;
	}
	else
	{
		divider = 16U;
	}

	if (!timpre)
	{
		clock_hz = (divider == 1U) ? (uint64_t)pclk1_hz : ((uint64_t)pclk1_hz * 2U);
	}
	else
	{
		clock_hz = (divider <= 4U) ? (uint64_t)hclk_hz : ((uint64_t)pclk1_hz * 4U);
	}

	if (clock_hz > 0xFFFFFFFFU)
	{
		return FW_STATUS_ERROR;
	}

	*timer_clock_hz = (uint32_t)clock_hz;
	return FW_STATUS_OK;
}

FW_Status_t STM32F4_OsTime_ComputePrescaler(uint32_t timer_clock_hz, uint32_t *prescaler)
{
	uint32_t tick_divider;

	if ((prescaler == NULL) || (timer_clock_hz == 0U))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if ((timer_clock_hz % STM32F4_OS_TIME_TICK_HZ) != 0U)
	{
		return FW_STATUS_ERROR;
	}

	tick_divider = timer_clock_hz / STM32F4_OS_TIME_TICK_HZ;
	if ((tick_divider == 0U) || ((tick_divider - 1U) > STM32F4_OS_TIME_PRESCALER_MAX))
	{
		return FW_STATUS_ERROR;
	}

	*prescaler = tick_divider - 1U;
	return FW_STATUS_OK;
}

uint32_t STM32F4_OsTime_ComposeMs(uint32_t overflow_count, uint32_t counter_us)
{
	uint64_t time_us;

	time_us = (((uint64_t)overflow_count) << 32) | (uint64_t)counter_us;
	return (uint32_t)(time_us / 1000U);
}
