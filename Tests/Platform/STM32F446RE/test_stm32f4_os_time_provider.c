/**
 * @file    test_stm32f4_os_time_provider.c
 * @brief   Host tests for STM32F446RE TIM5 timebase pure helpers.
 * @ingroup tests_unit
 *
 * Compiles the provider source with stubbed driver calls and exercises the
 * register-free helpers: RM0390 APB1 timer clock rules for TIMPRE 0 and 1,
 * exact 1 MHz prescaler derivation (baseline 84 MHz -> PSC 83), unsupported
 * clock rejection, and overflow/counter-to-millisecond conversion including
 * counter and overflow-word wrap boundaries. Provider get_ms validation paths
 * that do not touch TIM5 or RCC registers are also checked.
 */

#include <stdbool.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_types.h"

#include "os_time_baremetal.h"
#include "stm32f4_os_time_provider.h"
#include "stm32f446xx.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_rcc_driver.h"
#include "stm32f446xx_tim_driver.h"

/*
 * @TEST_OS_TIME_CLOCKS
 * Nominal NUCLEO-F446RE clock tree values used by the clock rule tests.
 */

#define TEST_OS_TIME_HCLK_HZ			168000000U
#define TEST_OS_TIME_PCLK1_HZ			42000000U
#define TEST_OS_TIME_TIMER_CLK_HZ		84000000U
#define TEST_OS_TIME_UNCHANGED			0xA5A55A5AU

/*
 * @brief Stubbed driver symbols required to link the provider on the host.
 *
 * The host tests call only pure helpers and non-MMIO validation paths, so the
 * stubs never need to model timer behavior.
 */
Status_t TIM_Init(TIM_Handle_t *tim_handle)
{
	(void)tim_handle;
	return STATUS_OK;
}

Status_t TIM_DeInit(TIM_RegDef_t *tim_regs)
{
	(void)tim_regs;
	return STATUS_OK;
}

Status_t TIM_PeripheralClockControl(TIM_RegDef_t *tim_regs, uint8_t enable)
{
	(void)tim_regs;
	(void)enable;
	return STATUS_OK;
}

Status_t TIM_InterruptControl(TIM_RegDef_t *tim_regs, uint32_t interrupt, uint8_t enable)
{
	(void)tim_regs;
	(void)interrupt;
	(void)enable;
	return STATUS_OK;
}

Status_t TIM_RegisterCallback(TIM_Handle_t *tim_handle, TIM_Callback_t callback,
	void *user_context)
{
	(void)tim_handle;
	(void)callback;
	(void)user_context;
	return STATUS_OK;
}

Status_t TIM_CounterControl(TIM_RegDef_t *tim_regs, uint8_t enable)
{
	(void)tim_regs;
	(void)enable;
	return STATUS_OK;
}

uint8_t TIM_GetFlagStatus(TIM_RegDef_t *tim_regs, uint32_t flag)
{
	(void)tim_regs;
	(void)flag;
	return (uint8_t)FLAG_RESET;
}

Status_t TIM_ClearFlag(TIM_RegDef_t *tim_regs, uint32_t flag)
{
	(void)tim_regs;
	(void)flag;
	return STATUS_OK;
}

void TIM_UpdateInterruptHandler(TIM_Handle_t *tim_handle)
{
	(void)tim_handle;
}

uint32_t RCC_GetHCLKValue(void)
{
	return TEST_OS_TIME_HCLK_HZ;
}

uint32_t RCC_GetPCLK1Value(void)
{
	return TEST_OS_TIME_PCLK1_HZ;
}

Status_t NVIC_IRQInterruptConfig(uint8_t irq_number, uint8_t enable)
{
	(void)irq_number;
	(void)enable;
	return STATUS_OK;
}

Status_t NVIC_IRQPriorityConfig(uint8_t irq_number, uint32_t irq_priority)
{
	(void)irq_number;
	(void)irq_priority;
	return STATUS_OK;
}

uint32_t Driver_EnterCriticalSection(void)
{
	return 0U;
}

void Driver_ExitCriticalSection(uint32_t primask)
{
	(void)primask;
}

static int test_timer_clock_rules(void)
{
	uint32_t timer_clk = 0U;

	/* Baseline: TIMPRE=0, APB1 /4, PCLK1 42 MHz -> timer clock 84 MHz. */
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, TEST_OS_TIME_PCLK1_HZ,
		RCC_CFGR_PPRE_DIV4, false, &timer_clk) != FW_STATUS_OK)
	{
		return 1;
	}
	if (timer_clk != TEST_OS_TIME_TIMER_CLK_HZ)
	{
		return 2;
	}

	/* TIMPRE=0: APB1 /1 gives PCLK1; all other APB1 prescalers give 2 x PCLK1. */
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, TEST_OS_TIME_PCLK1_HZ,
		RCC_CFGR_PPRE_DIV1, false, &timer_clk) != FW_STATUS_OK)
	{
		return 3;
	}
	if (timer_clk != TEST_OS_TIME_PCLK1_HZ)
	{
		return 4;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, 30000000U,
		0x03U, false, &timer_clk) != FW_STATUS_OK)
	{
		return 5;
	}
	if (timer_clk != 30000000U)
	{
		return 6;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, 21000000U,
		RCC_CFGR_PPRE_DIV2, false, &timer_clk) != FW_STATUS_OK)
	{
		return 7;
	}
	if (timer_clk != 42000000U)
	{
		return 8;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, 21000000U,
		RCC_CFGR_PPRE_DIV8, false, &timer_clk) != FW_STATUS_OK)
	{
		return 9;
	}
	if (timer_clk != 42000000U)
	{
		return 10;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, 10500000U,
		RCC_CFGR_PPRE_DIV16, false, &timer_clk) != FW_STATUS_OK)
	{
		return 11;
	}
	if (timer_clk != 21000000U)
	{
		return 12;
	}

	/* TIMPRE=1: APB1 /1, /2, /4 give HCLK; /8 and /16 give 4 x PCLK1. */
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, TEST_OS_TIME_PCLK1_HZ,
		RCC_CFGR_PPRE_DIV1, true, &timer_clk) != FW_STATUS_OK)
	{
		return 13;
	}
	if (timer_clk != TEST_OS_TIME_HCLK_HZ)
	{
		return 14;
	}
	if (STM32F4_OsTime_ComputeTimerClock(84000000U, 42000000U,
		RCC_CFGR_PPRE_DIV2, true, &timer_clk) != FW_STATUS_OK)
	{
		return 15;
	}
	if (timer_clk != 84000000U)
	{
		return 16;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, TEST_OS_TIME_PCLK1_HZ,
		RCC_CFGR_PPRE_DIV4, true, &timer_clk) != FW_STATUS_OK)
	{
		return 17;
	}
	if (timer_clk != TEST_OS_TIME_HCLK_HZ)
	{
		return 18;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, 21000000U,
		RCC_CFGR_PPRE_DIV8, true, &timer_clk) != FW_STATUS_OK)
	{
		return 19;
	}
	if (timer_clk != TEST_OS_TIME_TIMER_CLK_HZ)
	{
		return 20;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, 10500000U,
		RCC_CFGR_PPRE_DIV16, true, &timer_clk) != FW_STATUS_OK)
	{
		return 21;
	}
	if (timer_clk != 42000000U)
	{
		return 22;
	}

	/* Invalid inputs are rejected without modifying the output. */
	timer_clk = TEST_OS_TIME_UNCHANGED;
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, TEST_OS_TIME_PCLK1_HZ,
		RCC_CFGR_PPRE_DIV4, false, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 23;
	}
	if (STM32F4_OsTime_ComputeTimerClock(0U, TEST_OS_TIME_PCLK1_HZ,
		RCC_CFGR_PPRE_DIV4, false, &timer_clk) != FW_STATUS_INVALID_PARAM)
	{
		return 24;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, 0U,
		RCC_CFGR_PPRE_DIV4, false, &timer_clk) != FW_STATUS_INVALID_PARAM)
	{
		return 25;
	}
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, TEST_OS_TIME_PCLK1_HZ,
		0x08U, false, &timer_clk) != FW_STATUS_INVALID_PARAM)
	{
		return 26;
	}
	if (timer_clk != TEST_OS_TIME_UNCHANGED)
	{
		return 27;
	}

	/* A derived clock beyond the 32-bit range is reported as ERROR. */
	if (STM32F4_OsTime_ComputeTimerClock(1U, 0x80000000U,
		RCC_CFGR_PPRE_DIV4, false, &timer_clk) != FW_STATUS_ERROR)
	{
		return 28;
	}
	if (STM32F4_OsTime_ComputeTimerClock(1U, 0x80000000U,
		RCC_CFGR_PPRE_DIV8, true, &timer_clk) != FW_STATUS_ERROR)
	{
		return 29;
	}
	if (timer_clk != TEST_OS_TIME_UNCHANGED)
	{
		return 30;
	}

	return 0;
}

static int test_prescaler_rules(void)
{
	uint32_t prescaler = 0U;
	uint32_t timer_clk = 0U;

	/* Baseline chain: 168 MHz HCLK, APB1 /4, TIMPRE=0 -> 84 MHz -> PSC 83. */
	if (STM32F4_OsTime_ComputeTimerClock(TEST_OS_TIME_HCLK_HZ, TEST_OS_TIME_PCLK1_HZ,
		RCC_CFGR_PPRE_DIV4, false, &timer_clk) != FW_STATUS_OK)
	{
		return 1;
	}
	if (STM32F4_OsTime_ComputePrescaler(timer_clk, &prescaler) != FW_STATUS_OK)
	{
		return 2;
	}
	if (prescaler != 83U)
	{
		return 3;
	}

	if (STM32F4_OsTime_ComputePrescaler(168000000U, &prescaler) != FW_STATUS_OK)
	{
		return 4;
	}
	if (prescaler != 167U)
	{
		return 5;
	}
	if (STM32F4_OsTime_ComputePrescaler(42000000U, &prescaler) != FW_STATUS_OK)
	{
		return 6;
	}
	if (prescaler != 41U)
	{
		return 7;
	}
	if (STM32F4_OsTime_ComputePrescaler(1000000U, &prescaler) != FW_STATUS_OK)
	{
		return 8;
	}
	if (prescaler != 0U)
	{
		return 9;
	}
	if (STM32F4_OsTime_ComputePrescaler(16000000U, &prescaler) != FW_STATUS_OK)
	{
		return 10;
	}
	if (prescaler != 15U)
	{
		return 11;
	}
	if (STM32F4_OsTime_ComputePrescaler(2000000U, &prescaler) != FW_STATUS_OK)
	{
		return 12;
	}
	if (prescaler != 1U)
	{
		return 13;
	}

	/* Unsupported clocks are rejected and leave the output untouched. */
	prescaler = TEST_OS_TIME_UNCHANGED;
	if (STM32F4_OsTime_ComputePrescaler(0U, &prescaler) != FW_STATUS_INVALID_PARAM)
	{
		return 14;
	}
	if (STM32F4_OsTime_ComputePrescaler(84000000U, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 15;
	}
	if (STM32F4_OsTime_ComputePrescaler(84000001U, &prescaler) != FW_STATUS_ERROR)
	{
		return 16;
	}
	if (STM32F4_OsTime_ComputePrescaler(84500000U, &prescaler) != FW_STATUS_ERROR)
	{
		return 17;
	}
	if (STM32F4_OsTime_ComputePrescaler(999999U, &prescaler) != FW_STATUS_ERROR)
	{
		return 18;
	}
	if (STM32F4_OsTime_ComputePrescaler(1000001U, &prescaler) != FW_STATUS_ERROR)
	{
		return 19;
	}
	if (STM32F4_OsTime_ComputePrescaler(0xFFFFFFFFU, &prescaler) != FW_STATUS_ERROR)
	{
		return 20;
	}
	if (prescaler != TEST_OS_TIME_UNCHANGED)
	{
		return 21;
	}

	return 0;
}

static int test_compose_ms(void)
{
	/* Whole milliseconds and sub-millisecond boundaries. */
	if (STM32F4_OsTime_ComposeMs(0U, 0U) != 0U)
	{
		return 1;
	}
	if (STM32F4_OsTime_ComposeMs(0U, 999U) != 0U)
	{
		return 2;
	}
	if (STM32F4_OsTime_ComposeMs(0U, 1000U) != 1U)
	{
		return 3;
	}

	/* 32-bit counter boundary: 0xFFFFFFFF us and the first extended tick. */
	if (STM32F4_OsTime_ComposeMs(0U, 0xFFFFFFFFU) != 0x00418937U)
	{
		return 4;
	}
	if (STM32F4_OsTime_ComposeMs(1U, 0U) != 0x00418937U)
	{
		return 5;
	}
	if (STM32F4_OsTime_ComposeMs(1U, 1000U) != 0x00418938U)
	{
		return 6;
	}

	/* Synthetic multi-overflow value. */
	if (STM32F4_OsTime_ComposeMs(2U, 1500U) != 0x00831270U)
	{
		return 7;
	}

	/* 2^32 millisecond wrap: overflow 999 at 0xFFFFFFFF us is the last ms. */
	if (STM32F4_OsTime_ComposeMs(0x03E7U, 0xFFFFFFFFU) != 0xFFFFFFFFU)
	{
		return 8;
	}
	if (STM32F4_OsTime_ComposeMs(0x03E8U, 0U) != 0U)
	{
		return 9;
	}
	if (STM32F4_OsTime_ComposeMs(0x03E8U, 0x03E7U) != 0U)
	{
		return 10;
	}
	if (STM32F4_OsTime_ComposeMs(0x03E8U, 0x03E8U) != 1U)
	{
		return 11;
	}

	/* Maximum overflow word wraps through the 64-bit microsecond value. */
	if (STM32F4_OsTime_ComposeMs(0xFFFFFFFFU, 0U) != 0x4B851EB8U)
	{
		return 12;
	}

	return 0;
}

static int test_provider_validation_paths(void)
{
	STM32F4_OsTime_Context_t ctx;
	uint32_t now_ms = TEST_OS_TIME_UNCHANGED;

	ctx.tim_handle.tim_regs = NULL;
	ctx.tim_handle.callback = NULL;
	ctx.tim_handle.user_context = NULL;
	ctx.overflow_count = 0U;
	ctx.is_initialized = false;

	if (STM32F4_OsTime_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 1;
	}
	if (STM32F4_OsTime_GetMs(NULL, &now_ms) != FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (STM32F4_OsTime_GetMs(&ctx, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}

	/* Uninitialized context returns ERROR and leaves the output unchanged. */
	if (STM32F4_OsTime_GetMs(&ctx, &now_ms) != FW_STATUS_ERROR)
	{
		return 4;
	}
	if (now_ms != TEST_OS_TIME_UNCHANGED)
	{
		return 5;
	}
	if (STM32F4_OsTime_Ops.get_ms(&ctx, &now_ms) != FW_STATUS_ERROR)
	{
		return 6;
	}
	if (now_ms != TEST_OS_TIME_UNCHANGED)
	{
		return 7;
	}

	/* Initialized context with no published active slot returns ERROR safely. */
	ctx.is_initialized = true;
	if (STM32F4_OsTime_GetMs(&ctx, &now_ms) != FW_STATUS_ERROR)
	{
		return 8;
	}
	if (now_ms != TEST_OS_TIME_UNCHANGED)
	{
		return 9;
	}
	ctx.is_initialized = false;

	if ((STM32F4_OsTime_Ops.init == NULL) || (STM32F4_OsTime_Ops.get_ms == NULL))
	{
		return 10;
	}
	if (STM32F4_OsTime_Ops.init != STM32F4_OsTime_Init)
	{
		return 11;
	}
	if (STM32F4_OsTime_Ops.get_ms != STM32F4_OsTime_GetMs)
	{
		return 12;
	}

	/* Platform-private active getter rejects NULL output and reports no active timebase. */
	if (STM32F4_OsTime_GetActiveMs(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 13;
	}
	now_ms = TEST_OS_TIME_UNCHANGED;
	if (STM32F4_OsTime_GetActiveMs(&now_ms) != FW_STATUS_ERROR)
	{
		return 14;
	}
	if (now_ms != TEST_OS_TIME_UNCHANGED)
	{
		return 15;
	}

	return 0;
}

int main(void)
{
	if (test_timer_clock_rules() != 0)
	{
		return 1;
	}
	if (test_prescaler_rules() != 0)
	{
		return 2;
	}
	if (test_compose_ms() != 0)
	{
		return 3;
	}
	if (test_provider_validation_paths() != 0)
	{
		return 4;
	}

	return 0;
}
