/**
 * @file    test_timebase.c
 * @brief   NUCLEO-F446RE TIM5 timebase and bare-metal OS Time integration test.
 * @ingroup tests_nucleo_f446re
 *
 * Runs in thread context on the target board. The test initializes the
 * platform clock and SysTick, verifies existing GPIO/LED behavior, binds the
 * STM32F446RE TIM5 provider as the injected bare-metal OS Time source behind
 * OS_BareMetal_Time_Ops, and checks:
 *   - adapter/provider validation, uninitialized ERROR with output unchanged,
 *     active re-init BUSY, and singleton provider BUSY without disturbing TIM5;
 *   - monotonic progression over multiple 20 ms samples;
 *   - a finite 50 ms timeout through FW_TimeReached();
 *   - 1000 ms measured accuracy against SysTick_DelayMs() as the independent
 *     wall-clock reference under D-039, with a +/-5 ms tolerance covering the
 *     1 ms timestamp granularity and polling/call overhead;
 *   - an ISR-context OS_Time_Get() read through a software-triggered unused
 *     TIM7 vector while TIM5 is active;
 *   - continued SysTick and GPIO/LED operation while TIM5 is active.
 *
 * The test does not wait for the 32-bit counter or 32-bit millisecond wrap;
 * those boundary cases are covered by the host pure-helper tests.
 *
 * Result indication on LD2:
 *   PASS: 500 ms on / 500 ms off
 *   FAIL: 100 ms on / 100 ms off
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"
#include "dev/dev_led.h"

#include "os/os_time.h"

#include "bsp_nucleo_f446re.h"
#include "os_time_baremetal.h"
#include "stm32f4_hal_clock.h"
#include "stm32f4_hal_gpio.h"
#include "stm32f4_os_time_provider.h"
#include "stm32f446xx.h"
#include "stm32f446xx_common_driver.h"

/*
 * @TEST_TIMEBASE_TIMING
 * Sample counts, reference delays, and the documented accuracy tolerance in
 * milliseconds. Five milliseconds covers 1 ms timestamp quantization plus
 * loop and call overhead over the measured interval.
 */

#define TEST_TIMEBASE_SAMPLE_PERIOD_MS		20U
#define TEST_TIMEBASE_SAMPLE_COUNT			5U
#define TEST_TIMEBASE_TOTAL_NOMINAL_MS		(TEST_TIMEBASE_SAMPLE_PERIOD_MS * TEST_TIMEBASE_SAMPLE_COUNT)
#define TEST_TIMEBASE_TIMEOUT_MS			50U
#define TEST_TIMEBASE_LONG_DELAY_MS			1000U
#define TEST_TIMEBASE_TOLERANCE_MS			5U
#define TEST_TIMEBASE_ORIGIN_MAX_MS			5U
#define TEST_TIMEBASE_PASS_HALF_MS			500U
#define TEST_TIMEBASE_FAIL_HALF_MS			100U
#define TEST_TIMEBASE_SETTLE_MS				1U
#define TEST_TIMEBASE_SENTINEL_MS			0xA5A55A5AU
#define TEST_TIMEBASE_TIMEOUT_SAFETY_MS		1000U
#define TEST_TIMEBASE_ISR_PRIORITY			15U
#define TEST_TIMEBASE_ISR_TOLERANCE_MS		10U
#define TEST_TIMEBASE_NVIC_STIR				(*(volatile uint32_t *)0xE000EF00U)

/*
 * @TestTimebaseContext_t
 * Test-owned provider, adapter, OS Time handle, and LD2 device state bound at
 * the composition level of this test.
 */
typedef struct
{
	STM32F4_OsTime_Context_t	provider;
	OS_BareMetal_Time_Context_t	adapter;
	OS_Time_Handle_t			handle;
	STM32F4_GPIO_Context_t		led_ctx;
	HAL_GPIO_Handle_t			led_handle;
	HAL_GPIO_Pin_t				led_pin;
	HAL_GPIO_Config_t			led_config;
	uint8_t reserved[3]; /**< Explicit alignment padding. */
	Dev_LED_t	led;
} TestTimebaseContext_t;

/* @brief Unused callback for invalid source ops tables; must never be called. */
static FW_Status_t test_timebase_unused_init(void *context)
{
	(void)context;
	return FW_STATUS_ERROR;
}

/* @brief Unused callback for invalid source ops tables; must never be called. */
static FW_Status_t test_timebase_unused_get_ms(void *context, uint32_t *now_ms)
{
	(void)context;
	(void)now_ms;
	return FW_STATUS_ERROR;
}

static const OS_BareMetal_Time_Source_Ops_t sTestNullInitOps =
{
	.init = NULL,
	.get_ms = test_timebase_unused_get_ms,
};

static const OS_BareMetal_Time_Source_Ops_t sTestNullGetMsOps =
{
	.init = test_timebase_unused_init,
	.get_ms = NULL,
};

/*
 * @TEST_TIMEBASE_ISR_STATE
 * Software-triggered ISR observation state: TIM7 is unused in this test and is
 * triggered only through NVIC_STIR to verify OS_Time_Get() from ISR context.
 * Shared fields are accessed under Driver_EnterCriticalSection().
 */
static OS_Time_Handle_t *sIsrTimeHandle = NULL;
static FW_Status_t sIsrGetStatus = FW_STATUS_ERROR;
static uint32_t sIsrGetMs = TEST_TIMEBASE_SENTINEL_MS;
static uint32_t sIsrCallCount = 0U;

/**
 * @brief Software-triggered TIM7 vector: performs one OS Time read from ISR context.
 *
 * Called only from the TIM7 NVIC vector after a test-triggered NVIC_STIR write;
 * it is not callable from task code.
 */
void TIM7_IRQHandler(void);

/* @brief Software-triggered TIM7 vector: performs one OS Time read from ISR context. */
void TIM7_IRQHandler(void)
{
	uint32_t now_ms = TEST_TIMEBASE_SENTINEL_MS;
	uint32_t primask;
	FW_Status_t status;

	status = OS_Time_Get(sIsrTimeHandle, &now_ms);
	primask = Driver_EnterCriticalSection();
	sIsrGetStatus = status;
	sIsrGetMs = now_ms;
	sIsrCallCount++;
	Driver_ExitCriticalSection(primask);
}

/* @brief Bind the LD2 GPIO backend and Dev_LED for board result indication. */
static bool test_timebase_bind_led(TestTimebaseContext_t *ctx)
{
	if (STM32F4_GPIO_ContextInit(&ctx->led_ctx, BSP_NUCLEO_F446RE_LED_LD2_PORT) !=
		FW_STATUS_OK)
	{
		return false;
	}
	ctx->led_handle.ops = &STM32F4_GPIO_Ops;
	ctx->led_handle.context = &ctx->led_ctx;
	ctx->led_pin = BSP_NUCLEO_F446RE_LED_LD2_Pin();

	ctx->led_config.mode = HAL_GPIO_MODE_OUTPUT;
	ctx->led_config.pull = HAL_GPIO_PULL_NONE;
	ctx->led_config.speed = HAL_GPIO_SPEED_LOW;
	ctx->led_config.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL;
	ctx->led_config.alternate_function = 0U;

	if (HAL_GPIO_Init(&ctx->led_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->led_handle, ctx->led_pin, &ctx->led_config) !=
		FW_STATUS_OK)
	{
		return false;
	}
	if (Dev_LED_Init(&ctx->led, &ctx->led_handle, ctx->led_pin,
		BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/* @brief Verify existing GPIO HAL and Dev_LED readback still work before the timebase starts. */
static bool test_timebase_check_gpio(TestTimebaseContext_t *ctx)
{
	HAL_GPIO_State_t state;

	if (Dev_LED_Off(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_TIMEBASE_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->led_handle, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state == BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	if (Dev_LED_On(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_TIMEBASE_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->led_handle, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state != BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	if (Dev_LED_Off(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_TIMEBASE_SETTLE_MS);
	if (HAL_GPIO_Read(&ctx->led_handle, ctx->led_pin, &state) != FW_STATUS_OK)
	{
		return false;
	}
	if (state == BSP_NUCLEO_F446RE_LED_LD2_ACTIVE)
	{
		return false;
	}

	return true;
}

/* @brief Bind the static provider context and adapter context into the OS Time handle. */
static void test_timebase_bind(TestTimebaseContext_t *ctx)
{
	ctx->adapter.source_ops = &STM32F4_OsTime_Ops;
	ctx->adapter.source_context = &ctx->provider;
	ctx->adapter.is_initialized = false;
	ctx->handle.ops = &OS_BareMetal_Time_Ops;
	ctx->handle.context = &ctx->adapter;
}

/* @brief Check validation and before-init errors without touching TIM5 registers. */
static bool test_timebase_preinit_validation(TestTimebaseContext_t *ctx)
{
	STM32F4_OsTime_Context_t second_provider = { 0 };
	OS_BareMetal_Time_Context_t bad_adapter;
	OS_Time_Handle_t bad_handle;
	uint32_t now_ms = TEST_TIMEBASE_SENTINEL_MS;
	FW_Status_t st;

	if (OS_Time_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (OS_Time_Get(NULL, &now_ms) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (OS_Time_Get(&ctx->handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	/* Before init the adapter returns ERROR and does not modify output. */
	st = OS_Time_Get(&ctx->handle, &now_ms);
	if (st != FW_STATUS_ERROR)
	{
		return false;
	}
	if (now_ms != TEST_TIMEBASE_SENTINEL_MS)
	{
		return false;
	}

	/* Provider validation and before-init behavior on a separate context. */
	if (STM32F4_OsTime_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (STM32F4_OsTime_GetMs(&second_provider, &now_ms) != FW_STATUS_ERROR)
	{
		return false;
	}
	if (now_ms != TEST_TIMEBASE_SENTINEL_MS)
	{
		return false;
	}

	/* Invalid injected source bindings are rejected before any source call. */
	bad_adapter.source_ops = NULL;
	bad_adapter.source_context = NULL;
	bad_adapter.is_initialized = false;
	bad_handle.ops = &OS_BareMetal_Time_Ops;
	bad_handle.context = &bad_adapter;
	if (OS_Time_Init(&bad_handle) != FW_STATUS_INVALID_PARAM)
	{
		return false;
	}

	bad_adapter.source_ops = &sTestNullInitOps;
	bad_adapter.source_context = &ctx->provider;
	bad_handle.ops = &OS_BareMetal_Time_Ops;
	bad_handle.context = &bad_adapter;
	if (OS_Time_Init(&bad_handle) != FW_STATUS_NOT_SUPPORTED)
	{
		return false;
	}

	bad_adapter.source_ops = &sTestNullGetMsOps;
	if (OS_Time_Init(&bad_handle) != FW_STATUS_NOT_SUPPORTED)
	{
		return false;
	}
	if (bad_adapter.is_initialized != false)
	{
		return false;
	}

	return true;
}

/* @brief Initialize the active timebase, then verify BUSY behavior on re-init and a second context. */
static bool test_timebase_init_and_busy(TestTimebaseContext_t *ctx)
{
	STM32F4_OsTime_Context_t second_provider = { 0 };
	OS_BareMetal_Time_Context_t second_adapter;
	OS_Time_Handle_t second_handle;
	uint32_t now_ms = TEST_TIMEBASE_SENTINEL_MS;

	if (OS_Time_Init(&ctx->handle) != FW_STATUS_OK)
	{
		return false;
	}
	if ((ctx->adapter.is_initialized != true) || (ctx->provider.is_initialized != true))
	{
		return false;
	}

	/* Active handle re-init is BUSY and preserves the running time source. */
	if (OS_Time_Init(&ctx->handle) != FW_STATUS_BUSY)
	{
		return false;
	}
	if (STM32F4_OsTime_Init(&ctx->provider) != FW_STATUS_BUSY)
	{
		return false;
	}

	/* A second provider context behind the adapter is rejected BUSY by the singleton slot. */
	second_adapter.source_ops = &STM32F4_OsTime_Ops;
	second_adapter.source_context = &second_provider;
	second_adapter.is_initialized = false;
	second_handle.ops = &OS_BareMetal_Time_Ops;
	second_handle.context = &second_adapter;
	if (OS_Time_Init(&second_handle) != FW_STATUS_BUSY)
	{
		return false;
	}
	if (second_adapter.is_initialized != false)
	{
		return false;
	}
	if (OS_Time_Get(&second_handle, &now_ms) != FW_STATUS_ERROR)
	{
		return false;
	}
	if (now_ms != TEST_TIMEBASE_SENTINEL_MS)
	{
		return false;
	}

	/* Rejected operations did not disturb the active timebase. */
	if (OS_Time_Get(&ctx->handle, &now_ms) != FW_STATUS_OK)
	{
		return false;
	}

	return true;
}

/* @brief Verify origin, monotonic samples, finite timeout, and 1000 ms accuracy against SysTick. */
static bool test_timebase_timing(TestTimebaseContext_t *ctx)
{
	uint32_t t0 = 0U;
	uint32_t prev = 0U;
	uint32_t now = 0U;
	uint32_t delta = 0U;
	uint32_t total = 0U;
	uint32_t start = 0U;
	uint32_t sample = 0U;

	if (OS_Time_Get(&ctx->handle, &t0) != FW_STATUS_OK)
	{
		return false;
	}
	if (t0 > TEST_TIMEBASE_ORIGIN_MAX_MS)
	{
		return false;
	}

	/* Monotonic progression over five 20 ms samples against SysTick delays. */
	prev = t0;
	for (sample = 0U; sample < TEST_TIMEBASE_SAMPLE_COUNT; sample++)
	{
		SysTick_DelayMs(TEST_TIMEBASE_SAMPLE_PERIOD_MS);
		if (OS_Time_Get(&ctx->handle, &now) != FW_STATUS_OK)
		{
			return false;
		}
		delta = FW_TimeElapsedMs(prev, now);
		if ((delta < (TEST_TIMEBASE_SAMPLE_PERIOD_MS - TEST_TIMEBASE_TOLERANCE_MS)) ||
			(delta > (TEST_TIMEBASE_SAMPLE_PERIOD_MS + TEST_TIMEBASE_TOLERANCE_MS)))
		{
			return false;
		}
		prev = now;
	}
	total = FW_TimeElapsedMs(t0, prev);
	if ((total < (TEST_TIMEBASE_TOTAL_NOMINAL_MS - TEST_TIMEBASE_TOLERANCE_MS)) ||
		(total > (TEST_TIMEBASE_TOTAL_NOMINAL_MS + TEST_TIMEBASE_TOLERANCE_MS)))
	{
		return false;
	}

	/* Finite timeout behavior through FW_TimeReached with a bounded safety guard. */
	if (OS_Time_Get(&ctx->handle, &start) != FW_STATUS_OK)
	{
		return false;
	}
	now = start;
	while (!FW_TimeReached(start, now, TEST_TIMEBASE_TIMEOUT_MS))
	{
		if (OS_Time_Get(&ctx->handle, &now) != FW_STATUS_OK)
		{
			return false;
		}
		if (FW_TimeElapsedMs(start, now) >
			(TEST_TIMEBASE_TIMEOUT_MS + TEST_TIMEBASE_TIMEOUT_SAFETY_MS))
		{
			return false;
		}
	}
	delta = FW_TimeElapsedMs(start, now);
	if ((delta < (TEST_TIMEBASE_TIMEOUT_MS - TEST_TIMEBASE_TOLERANCE_MS)) ||
		(delta > (TEST_TIMEBASE_TIMEOUT_MS + TEST_TIMEBASE_TOLERANCE_MS)))
	{
		return false;
	}

	/* 1000 ms accuracy with SysTick_DelayMs as the independent reference (D-039). */
	if (OS_Time_Get(&ctx->handle, &start) != FW_STATUS_OK)
	{
		return false;
	}
	SysTick_DelayMs(TEST_TIMEBASE_LONG_DELAY_MS);
	if (OS_Time_Get(&ctx->handle, &now) != FW_STATUS_OK)
	{
		return false;
	}
	delta = FW_TimeElapsedMs(start, now);
	if ((delta < (TEST_TIMEBASE_LONG_DELAY_MS - TEST_TIMEBASE_TOLERANCE_MS)) ||
		(delta > (TEST_TIMEBASE_LONG_DELAY_MS + TEST_TIMEBASE_TOLERANCE_MS)))
	{
		return false;
	}

	return true;
}

/* @brief Verify OS_Time_Get() from a software-triggered ISR while TIM5 is active. */
static bool test_timebase_isr_read(TestTimebaseContext_t *ctx)
{
	uint32_t before = 0U;
	uint32_t after = 0U;
	uint32_t isr_now = 0U;
	uint32_t isr_calls = 0U;
	uint32_t primask;
	FW_Status_t isr_status = FW_STATUS_ERROR;

	if (OS_Time_Get(&ctx->handle, &before) != FW_STATUS_OK)
	{
		return false;
	}

	sIsrTimeHandle = &ctx->handle;
	primask = Driver_EnterCriticalSection();
	sIsrGetStatus = FW_STATUS_ERROR;
	sIsrGetMs = TEST_TIMEBASE_SENTINEL_MS;
	sIsrCallCount = 0U;
	Driver_ExitCriticalSection(primask);

	if (NVIC_IRQPriorityConfig((uint8_t)IRQ_NO_TIM7, TEST_TIMEBASE_ISR_PRIORITY) != STATUS_OK)
	{
		return false;
	}
	if (NVIC_IRQInterruptConfig((uint8_t)IRQ_NO_TIM7, ENABLE) != STATUS_OK)
	{
		return false;
	}
	TEST_TIMEBASE_NVIC_STIR = (uint32_t)IRQ_NO_TIM7;
	SysTick_DelayMs(TEST_TIMEBASE_SETTLE_MS);
	if (NVIC_IRQInterruptConfig((uint8_t)IRQ_NO_TIM7, DISABLE) != STATUS_OK)
	{
		return false;
	}

	primask = Driver_EnterCriticalSection();
	isr_status = sIsrGetStatus;
	isr_now = sIsrGetMs;
	isr_calls = sIsrCallCount;
	sIsrTimeHandle = NULL;
	Driver_ExitCriticalSection(primask);

	if ((isr_calls != 1U) || (isr_status != FW_STATUS_OK))
	{
		return false;
	}
	if (OS_Time_Get(&ctx->handle, &after) != FW_STATUS_OK)
	{
		return false;
	}
	if ((FW_TimeElapsedMs(before, isr_now) > TEST_TIMEBASE_ISR_TOLERANCE_MS) ||
		(FW_TimeElapsedMs(isr_now, after) > TEST_TIMEBASE_ISR_TOLERANCE_MS) ||
		(FW_TimeElapsedMs(before, after) > TEST_TIMEBASE_ISR_TOLERANCE_MS))
	{
		return false;
	}

	return true;
}

/* @brief Drive one LD2 on/off indication cycle with SysTick timing. */
static void test_timebase_blink_once(Dev_LED_t *led, uint32_t half_period_ms)
{
	/* Best-effort indication: a failure here leaves the LED unchanged. */
	(void)Dev_LED_On(led);
	SysTick_DelayMs(half_period_ms);
	(void)Dev_LED_Off(led);
	SysTick_DelayMs(half_period_ms);
}

int main(void)
{
	TestTimebaseContext_t ctx = { 0 };
	bool passed = true;
	uint32_t half_period_ms = TEST_TIMEBASE_PASS_HALF_MS;

	if (STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig()) != FW_STATUS_OK)
	{
		passed = false;
	}

	if (SysTick_Init((BSP_NUCLEO_F446RE_HCLK_HZ / 1000U) - 1U) != STATUS_OK)
	{
		passed = false;
	}

	if (!test_timebase_bind_led(&ctx))
	{
		return 0;
	}

	if (passed && !test_timebase_check_gpio(&ctx))
	{
		passed = false;
	}

	test_timebase_bind(&ctx);

	if (passed && !test_timebase_preinit_validation(&ctx))
	{
		passed = false;
	}

	if (passed && !test_timebase_init_and_busy(&ctx))
	{
		passed = false;
	}

	if (passed && !test_timebase_timing(&ctx))
	{
		passed = false;
	}

	if (passed && !test_timebase_isr_read(&ctx))
	{
		passed = false;
	}

	if (!passed)
	{
		half_period_ms = TEST_TIMEBASE_FAIL_HALF_MS;
	}

	while (true)
	{
		test_timebase_blink_once(&ctx.led, half_period_ms);
	}
}
