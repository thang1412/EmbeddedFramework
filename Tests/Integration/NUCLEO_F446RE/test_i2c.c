/**
 * @file    test_i2c.c
 * @brief   NUCLEO-F446RE I2C HAL integration test over I2C1 master and I2C3 slave.
 * @ingroup tests_nucleo_f446re
 *
 * Runs in task context on the target board with external wiring between the
 * ST morpho CN10 pins (UM1724 Rev 17 Table 29; I2C2 is unavailable on
 * STM32F446RE LQFP64 because PB11 is not bonded and CN10 pin 18 is NC/VCAP_1):
 *   - CN10 pin 3  (PB8, I2C1_SCL) <-> CN10 pin 23 (PA8, I2C3_SCL)
 *   - CN10 pin 5  (PB9, I2C1_SDA) <-> CN10 pin 1  (PC9, I2C3_SDA)
 *   - 2 external 4.7 kOhm pull-ups to 3.3 V on SCL/SDA (common board ground).
 *
 * I2C1 (PB8/PB9 AF4) is driven through the portable HAL/Master backend; I2C3
 * (PA8/PC9 AF4) runs a small interrupt-driven register slave through the
 * imported driver. The test verifies:
 *   - pre-init configure/write/read ERROR paths, init/busy, invalid config
 *     rejection, and 100 kHz configure success;
 *   - timeout_ms=0 pre-start TIMEOUT with count 0 and configuration retained;
 *   - master read, write, and repeated-START write_read against the slave,
 *     including slave register readback;
 *   - address NACK error -> abort/unconfigured -> HAL_I2C_Configure recovery;
 *   - a forced SCL-stretch timeout -> abort/unconfigured -> recovery path;
 *   - LD2 PASS (500 ms on/off) or FAIL (100 ms on/off) indication.
 *
 * The host procedure is documented in Tests/Integration/NUCLEO_F446RE/README.md.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"
#include "dev/dev_led.h"
#include "hal/hal_gpio.h"
#include "hal/hal_i2c.h"

#include "os/os_time.h"

#include "bsp_nucleo_f446re.h"
#include "os_time_baremetal.h"
#include "stm32f4_hal_clock.h"
#include "stm32f4_hal_gpio.h"
#include "stm32f4_hal_i2c.h"
#include "stm32f4_os_time_provider.h"
#include "stm32f446xx.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_i2c_driver.h"

#define TEST_I2C_CLOCK_HZ				100000U
#define TEST_I2C_SLAVE_ADDR				0x3CU
#define TEST_I2C_MISSING_ADDR			0x55U
#define TEST_I2C_TIMEOUT_MS				100U
#define TEST_I2C_FORCE_TIMEOUT_MS		5U
#define TEST_I2C_FORCE_LOW_MS			2U
#define TEST_I2C_FORCE_HIGH_MS			100U
#define TEST_I2C_SETTLE_MS				2U
#define TEST_I2C_PASS_HALF_MS			500U
#define TEST_I2C_FAIL_HALF_MS			100U
#define TEST_I2C_SENTINEL_SIZE			0xDEADU

/*
 * @TestI2cSlaveState_t
 * Shared slave register bank and callback-side counters/indices. The ISR is
 * the single writer; the task snapshots the whole struct under the driver
 * critical section before checking results.
 */
typedef struct
{
	uint8_t		regs[16];
	uint8_t		last_write[16];
	uint32_t	rx_count;
	uint32_t	tx_count;
	uint32_t	stop_count;
	uint32_t	error_count;
	uint8_t		write_index;
	uint8_t		reg_addr;
	uint8_t		tx_index;
	uint8_t		reserved;
} TestI2cSlaveState_t;

typedef struct
{
	STM32F4_OsTime_Context_t	provider;
	OS_BareMetal_Time_Context_t	adapter;
	OS_Time_Handle_t			time_handle;
	STM32F4_GPIO_Context_t		gpioa_ctx;
	HAL_GPIO_Handle_t			gpioa_handle;
	STM32F4_GPIO_Context_t		gpiob_ctx;
	HAL_GPIO_Handle_t			gpiob_handle;
	STM32F4_GPIO_Context_t		gpioc_ctx;
	HAL_GPIO_Handle_t			gpioc_handle;
	HAL_GPIO_Pin_t				led_pin;
	Dev_LED_t					led;
	STM32F4_I2C_Context_t		master_ctx;
	HAL_I2C_Handle_t			master_handle;
} TestI2cContext_t;

static const uint8_t sTestI2cInitialRegs[16] =
{
	0x10U, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U,
	0x88U, 0x99U, 0xAAU, 0xBBU, 0xCCU, 0xDDU, 0xEEU, 0xFFU
};

static volatile TestI2cSlaveState_t sSlaveState;
static I2C_Handle_t sSlaveDriverHandle;

void I2C3_EV_IRQHandler(void);
void I2C3_ER_IRQHandler(void);

/* @brief Snapshot the slave state coherently against the I2C3 ISR. */
static void test_i2c_slave_snapshot(TestI2cSlaveState_t *out)
{
	uint32_t primask;
	uint32_t i;

	primask = Driver_EnterCriticalSection();
	for (i = 0U; i < 16U; i++)
	{
		out->regs[i] = sSlaveState.regs[i];
		out->last_write[i] = sSlaveState.last_write[i];
	}
	out->rx_count = sSlaveState.rx_count;
	out->tx_count = sSlaveState.tx_count;
	out->stop_count = sSlaveState.stop_count;
	out->error_count = sSlaveState.error_count;
	out->write_index = sSlaveState.write_index;
	out->reg_addr = sSlaveState.reg_addr;
	out->tx_index = sSlaveState.tx_index;
	out->reserved = 0U;
	Driver_ExitCriticalSection(primask);
}

/* @brief Reset slave register bank, indices, and counters (slave must be idle). */
static void test_i2c_slave_state_reset(void)
{
	uint32_t i;
	uint32_t primask;

	primask = Driver_EnterCriticalSection();
	for (i = 0U; i < 16U; i++)
	{
		sSlaveState.regs[i] = sTestI2cInitialRegs[i];
		sSlaveState.last_write[i] = 0U;
	}
	sSlaveState.rx_count = 0U;
	sSlaveState.tx_count = 0U;
	sSlaveState.stop_count = 0U;
	sSlaveState.error_count = 0U;
	sSlaveState.write_index = 0U;
	sSlaveState.reg_addr = 0U;
	sSlaveState.tx_index = 0U;
	Driver_ExitCriticalSection(primask);
}

/* @brief Initialize the raw I2C3 slave on PA8/PC9 and its NVIC lines. */
static bool test_i2c_slave_start(void)
{
	sSlaveDriverHandle.i2c_regs = I2C3;
	sSlaveDriverHandle.config.scl_speed = I2C_SCL_SPEED_SM;
	sSlaveDriverHandle.config.device_address = TEST_I2C_SLAVE_ADDR;
	sSlaveDriverHandle.config.ack_control = I2C_ACK_ENABLE;
	sSlaveDriverHandle.config.fm_duty_cycle = I2C_FM_DUTY_2;
	sSlaveDriverHandle.config.reserved = 0U;
	sSlaveDriverHandle.tx_buffer = NULL;
	sSlaveDriverHandle.rx_buffer = NULL;
	sSlaveDriverHandle.tx_len = 0U;
	sSlaveDriverHandle.rx_len = 0U;
	sSlaveDriverHandle.tx_rx_state = I2C_READY;
	sSlaveDriverHandle.dev_addr = 0U;
	sSlaveDriverHandle.reserved_0[0] = 0U;
	sSlaveDriverHandle.reserved_0[1] = 0U;
	sSlaveDriverHandle.rx_size = 0U;
	sSlaveDriverHandle.sr = I2C_DISABLE_SR;
	sSlaveDriverHandle.reserved_1[0] = 0U;
	sSlaveDriverHandle.reserved_1[1] = 0U;
	sSlaveDriverHandle.reserved_1[2] = 0U;
	sSlaveDriverHandle.event_callback = NULL;
	sSlaveDriverHandle.user_context = NULL;

	if (I2C_Init(&sSlaveDriverHandle) != STATUS_OK)
	{
		return false;
	}
	if (NVIC_IRQPriorityConfig(IRQ_NO_I2C3_EV, NVIC_IRQ_PRI0) != STATUS_OK)
	{
		return false;
	}
	if (NVIC_IRQPriorityConfig(IRQ_NO_I2C3_ER, NVIC_IRQ_PRI0) != STATUS_OK)
	{
		return false;
	}
	if (NVIC_IRQInterruptConfig(IRQ_NO_I2C3_EV, ENABLE) != STATUS_OK)
	{
		return false;
	}
	if (NVIC_IRQInterruptConfig(IRQ_NO_I2C3_ER, ENABLE) != STATUS_OK)
	{
		return false;
	}
	if (I2C_PeripheralControl(I2C3, ENABLE) != STATUS_OK)
	{
		return false;
	}
	if (I2C_ManageAcking(I2C3, I2C_ACK_ENABLE) != STATUS_OK)
	{
		return false;
	}
	return I2C_SlaveEnableDisableCallbackEvents(I2C3, ENABLE) == STATUS_OK;
}

/* @brief Stop the raw I2C3 slave and reset its peripheral registers. */
static void test_i2c_slave_stop(void)
{
	(void)I2C_PeripheralControl(I2C3, DISABLE);
	(void)I2C_SlaveEnableDisableCallbackEvents(I2C3, DISABLE);
	(void)I2C_DeInit(I2C3);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_I2C3_EV, DISABLE);
	(void)NVIC_IRQInterruptConfig(IRQ_NO_I2C3_ER, DISABLE);
}

/* @brief Require one bus pin to read high after the settling delay. */
static bool test_i2c_require_pin_high(HAL_GPIO_Handle_t *handle,
	HAL_GPIO_Pin_t pin)
{
	HAL_GPIO_State_t level = HAL_GPIO_LOW;

	return (HAL_GPIO_Read(handle, pin, &level) == FW_STATUS_OK) &&
		(level == HAL_GPIO_HIGH);
}

/* @brief Bind GPIOA/B/C handles, initialize LD2, and leave bus pins unconfigured. */
static bool test_i2c_bind_gpio(TestI2cContext_t *ctx)
{
	HAL_GPIO_Config_t led_config =
	{
		.mode = HAL_GPIO_MODE_OUTPUT,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_LOW,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = 0U,
	};

	if (STM32F4_GPIO_ContextInit(&ctx->gpioa_ctx,
		BSP_NUCLEO_F446RE_LED_LD2_PORT) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->gpioa_handle.ops = &STM32F4_GPIO_Ops;
	ctx->gpioa_handle.context = &ctx->gpioa_ctx;
	ctx->led_pin = BSP_NUCLEO_F446RE_LED_LD2_Pin();
	if (HAL_GPIO_Init(&ctx->gpioa_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpioa_handle, ctx->led_pin, &led_config) !=
		FW_STATUS_OK)
	{
		return false;
	}
	if (Dev_LED_Init(&ctx->led, &ctx->gpioa_handle, ctx->led_pin,
		BSP_NUCLEO_F446RE_LED_LD2_ACTIVE) != FW_STATUS_OK)
	{
		return false;
	}
	if (Dev_LED_Off(&ctx->led) != FW_STATUS_OK)
	{
		return false;
	}

	if (STM32F4_GPIO_ContextInit(&ctx->gpiob_ctx,
		BSP_NUCLEO_F446RE_I2C1_SCL_PORT) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->gpiob_handle.ops = &STM32F4_GPIO_Ops;
	ctx->gpiob_handle.context = &ctx->gpiob_ctx;
	if (HAL_GPIO_Init(&ctx->gpiob_handle) != FW_STATUS_OK)
	{
		return false;
	}

	if (STM32F4_GPIO_ContextInit(&ctx->gpioc_ctx,
		BSP_NUCLEO_F446RE_I2C3_SDA_PORT) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->gpioc_handle.ops = &STM32F4_GPIO_Ops;
	ctx->gpioc_handle.context = &ctx->gpioc_ctx;
	return HAL_GPIO_Init(&ctx->gpioc_handle) == FW_STATUS_OK;
}

/* @brief Preflight I2C lines high, then configure I2C1 PB8/PB9 and I2C3 PA8/PC9 as AF4 open-drain. */
static bool test_i2c_configure_lines(TestI2cContext_t *ctx)
{
	HAL_GPIO_Config_t input_config =
	{
		.mode = HAL_GPIO_MODE_INPUT,
		.pull = HAL_GPIO_PULL_NONE,
		.speed = HAL_GPIO_SPEED_LOW,
		.output_type = HAL_GPIO_OUTPUT_TYPE_PUSH_PULL,
		.alternate_function = 0U,
	};
	HAL_GPIO_Config_t i2c_config =
	{
		.mode = HAL_GPIO_MODE_ALTERNATE,
		.pull = HAL_GPIO_PULL_UP,
		.speed = HAL_GPIO_SPEED_HIGH,
		.output_type = HAL_GPIO_OUTPUT_TYPE_OPEN_DRAIN,
		.alternate_function = 0U,
	};

	if (HAL_GPIO_Configure(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_I2C1_SCL_Pin(), &input_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_I2C1_SDA_Pin(), &input_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpioa_handle,
		BSP_NUCLEO_F446RE_I2C3_SCL_Pin(), &input_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpioc_handle,
		BSP_NUCLEO_F446RE_I2C3_SDA_Pin(), &input_config) != FW_STATUS_OK)
	{
		return false;
	}

	/* Release the lines to the external pull-ups and let them settle. */
	SysTick_DelayMs(TEST_I2C_SETTLE_MS);

	if (!test_i2c_require_pin_high(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_I2C1_SCL_Pin()) ||
		!test_i2c_require_pin_high(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_I2C1_SDA_Pin()) ||
		!test_i2c_require_pin_high(&ctx->gpioa_handle,
		BSP_NUCLEO_F446RE_I2C3_SCL_Pin()) ||
		!test_i2c_require_pin_high(&ctx->gpioc_handle,
		BSP_NUCLEO_F446RE_I2C3_SDA_Pin()))
	{
		return false;
	}

	i2c_config.alternate_function = BSP_NUCLEO_F446RE_I2C1_AlternateFunction();
	if (HAL_GPIO_Configure(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_I2C1_SCL_Pin(), &i2c_config) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_GPIO_Configure(&ctx->gpiob_handle,
		BSP_NUCLEO_F446RE_I2C1_SDA_Pin(), &i2c_config) != FW_STATUS_OK)
	{
		return false;
	}

	i2c_config.alternate_function = BSP_NUCLEO_F446RE_I2C3_AlternateFunction();
	if (HAL_GPIO_Configure(&ctx->gpioa_handle,
		BSP_NUCLEO_F446RE_I2C3_SCL_Pin(), &i2c_config) != FW_STATUS_OK)
	{
		return false;
	}
	return HAL_GPIO_Configure(&ctx->gpioc_handle,
		BSP_NUCLEO_F446RE_I2C3_SDA_Pin(), &i2c_config) == FW_STATUS_OK;
}

/* @brief Bind TIM5 provider, bare-metal adapter, and OS Time handle. */
static void test_i2c_bind_timebase(TestI2cContext_t *ctx)
{
	ctx->adapter.source_ops = &STM32F4_OsTime_Ops;
	ctx->adapter.source_context = &ctx->provider;
	ctx->adapter.is_initialized = false;
	ctx->time_handle.ops = &OS_BareMetal_Time_Ops;
	ctx->time_handle.context = &ctx->adapter;
}

/* @brief Bind the STM32F4 I2C1 master backend context and HAL handle. */
static bool test_i2c_bind_backend(TestI2cContext_t *ctx)
{
	if (STM32F4_I2C_ContextInit(&ctx->master_ctx,
		BSP_NUCLEO_F446RE_I2C1_Instance()) != FW_STATUS_OK)
	{
		return false;
	}
	ctx->master_handle.ops = &STM32F4_I2C_Ops;
	ctx->master_handle.context = &ctx->master_ctx;

	return ctx->master_ctx.i2c_handle.i2c_regs == I2C1;
}

/* @brief Make one 100 kHz master configuration. */
static HAL_I2C_Config_t test_i2c_config_100k(void)
{
	HAL_I2C_Config_t config =
	{
		.clock_hz = TEST_I2C_CLOCK_HZ,
		.role = HAL_I2C_ROLE_MASTER,
		.addressing = HAL_I2C_ADDRESSING_7BIT,
	};

	return config;
}

/* @brief Verify pre-init, init/busy, invalid-config, and 100 kHz configure paths. */
static bool test_i2c_preinit_and_configure(TestI2cContext_t *ctx)
{
	HAL_I2C_Config_t config = test_i2c_config_100k();
	uint8_t data = 0U;
	size_t count = TEST_I2C_SENTINEL_SIZE;

	if (HAL_I2C_Configure(&ctx->master_handle, &config) != FW_STATUS_ERROR)
	{
		return false;
	}
	if (HAL_I2C_Write(&ctx->master_handle, TEST_I2C_SLAVE_ADDR, &data, 1U,
		0U, &count) != FW_STATUS_ERROR)
	{
		return false;
	}
	if (count != TEST_I2C_SENTINEL_SIZE)
	{
		return false;
	}
	if (HAL_I2C_Init(&ctx->master_handle) != FW_STATUS_OK)
	{
		return false;
	}
	if (HAL_I2C_Init(&ctx->master_handle) != FW_STATUS_BUSY)
	{
		return false;
	}

	config.clock_hz = 0U;
	if (HAL_I2C_Configure(&ctx->master_handle, &config) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	config.clock_hz = 50000U;
	if (HAL_I2C_Configure(&ctx->master_handle, &config) !=
		FW_STATUS_INVALID_PARAM)
	{
		return false;
	}
	if (ctx->master_ctx.is_configured)
	{
		return false;
	}
	config = test_i2c_config_100k();
	return HAL_I2C_Configure(&ctx->master_handle, &config) == FW_STATUS_OK;
}

/* @brief Verify timeout_ms=0 is a pre-start TIMEOUT without disturbing config. */
static bool test_i2c_timeout_zero(TestI2cContext_t *ctx)
{
	uint8_t data = 0x5AU;
	size_t count = TEST_I2C_SENTINEL_SIZE;
	FW_Status_t st;

	st = HAL_I2C_Write(&ctx->master_handle, TEST_I2C_SLAVE_ADDR, &data, 1U,
		0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U))
	{
		return false;
	}
	return ctx->master_ctx.is_configured;
}

/* @brief Verify one slave read, write, and repeated-START write_read. */
static bool test_i2c_master_transfers(TestI2cContext_t *ctx)
{
	TestI2cSlaveState_t before;
	TestI2cSlaveState_t after;
	const uint8_t write_data[3] = { 0x02U, 0xA5U, 0x5AU };
	const uint8_t reg_addr[1] = { 0x02U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = TEST_I2C_SENTINEL_SIZE;
	FW_Status_t st;

	/* Read initial registers 0 and 1 (0x10, 0x11). */
	test_i2c_slave_snapshot(&before);
	st = HAL_I2C_Read(&ctx->master_handle, TEST_I2C_SLAVE_ADDR, rx, 2U,
		TEST_I2C_TIMEOUT_MS, &count);
	if ((st != FW_STATUS_OK) || (count != 2U) || (rx[0] != 0x10U) ||
		(rx[1] != 0x11U))
	{
		return false;
	}
	SysTick_DelayMs(TEST_I2C_SETTLE_MS);
	test_i2c_slave_snapshot(&after);
	/* Slave TXE can prefetch one byte past the master's final NACK. */
	if ((after.tx_count < (before.tx_count + 2U)) ||
		(after.tx_count > (before.tx_count + 3U)) ||
		(after.error_count != before.error_count))
	{
		return false;
	}

	/* Write register address 0x02 plus two values. */
	test_i2c_slave_snapshot(&before);
	count = TEST_I2C_SENTINEL_SIZE;
	st = HAL_I2C_Write(&ctx->master_handle, TEST_I2C_SLAVE_ADDR, write_data,
		3U, TEST_I2C_TIMEOUT_MS, &count);
	if ((st != FW_STATUS_OK) || (count != 3U))
	{
		return false;
	}
	SysTick_DelayMs(TEST_I2C_SETTLE_MS);
	test_i2c_slave_snapshot(&after);
	if ((after.rx_count != (before.rx_count + 3U)) ||
		(after.regs[2] != 0xA5U) || (after.regs[3] != 0x5AU) ||
		(after.error_count != before.error_count))
	{
		return false;
	}

	/* Repeated-START register read of 0x02 returns the written values. */
	test_i2c_slave_snapshot(&before);
	rx[0] = 0U;
	rx[1] = 0U;
	count = TEST_I2C_SENTINEL_SIZE;
	st = HAL_I2C_WriteRead(&ctx->master_handle, TEST_I2C_SLAVE_ADDR,
		reg_addr, 1U, rx, 2U, TEST_I2C_TIMEOUT_MS, &count);
	if ((st != FW_STATUS_OK) || (count != 2U) || (rx[0] != 0xA5U) ||
		(rx[1] != 0x5AU))
	{
		return false;
	}
	SysTick_DelayMs(TEST_I2C_SETTLE_MS);
	test_i2c_slave_snapshot(&after);
	if ((after.rx_count != (before.rx_count + 1U)) ||
		(after.tx_count < (before.tx_count + 2U)) ||
		(after.tx_count > (before.tx_count + 3U)) ||
		(after.error_count != before.error_count))
	{
		return false;
	}

	return true;
}

/* @brief Verify address NACK error, unconfigured covenant, and reconfigure. */
static bool test_i2c_nack_and_reconfigure(TestI2cContext_t *ctx)
{
	HAL_I2C_Config_t config = test_i2c_config_100k();
	const uint8_t data[1] = { 0x01U };
	const uint8_t reg_zero[1] = { 0x00U };
	uint8_t rx[1] = { 0U };
	size_t count = TEST_I2C_SENTINEL_SIZE;
	FW_Status_t st;

	st = HAL_I2C_Write(&ctx->master_handle, TEST_I2C_MISSING_ADDR, data, 1U,
		TEST_I2C_TIMEOUT_MS, &count);
	if ((st != FW_STATUS_ERROR) || (count != TEST_I2C_SENTINEL_SIZE) ||
		ctx->master_ctx.is_configured)
	{
		return false;
	}
	st = HAL_I2C_Write(&ctx->master_handle, TEST_I2C_SLAVE_ADDR, data, 1U, 0U,
		&count);
	if (st != FW_STATUS_ERROR)
	{
		return false;
	}
	SysTick_DelayMs(TEST_I2C_SETTLE_MS);
	if (HAL_I2C_Configure(&ctx->master_handle, &config) != FW_STATUS_OK)
	{
		return false;
	}

	/* Recovery: a normal register read from the slave works again. */
	count = TEST_I2C_SENTINEL_SIZE;
	st = HAL_I2C_WriteRead(&ctx->master_handle, TEST_I2C_SLAVE_ADDR,
		reg_zero, 1U, rx, 1U, TEST_I2C_TIMEOUT_MS, &count);
	return (st == FW_STATUS_OK) && (count == 1U) && (rx[0] == 0x10U);
}

/* @brief Force a slave SCL-stretch timeout, then verify abort/reconfigure recovery. */
static bool test_i2c_forced_timeout_and_recovery(TestI2cContext_t *ctx)
{
	HAL_I2C_Config_t config = test_i2c_config_100k();
	const uint8_t data[1] = { 0x01U };
	const uint8_t recover[2] = { 0x00U, 0x42U };
	TestI2cSlaveState_t snapshot;
	uint32_t start_ms = 0U;
	uint32_t end_ms = 0U;
	uint32_t elapsed_ms;
	size_t count = TEST_I2C_SENTINEL_SIZE;
	uint32_t attempt;
	FW_Status_t st;
	bool configured = false;

	/* Mask the slave event IRQ so ADDR stays set and the slave stretches SCL. */
	if (NVIC_IRQInterruptConfig(IRQ_NO_I2C3_EV, DISABLE) != STATUS_OK)
	{
		return false;
	}
	if (NVIC_IRQInterruptConfig(IRQ_NO_I2C3_ER, DISABLE) != STATUS_OK)
	{
		return false;
	}
	if (OS_Time_Get(&ctx->time_handle, &start_ms) != FW_STATUS_OK)
	{
		return false;
	}
	st = HAL_I2C_Write(&ctx->master_handle, TEST_I2C_SLAVE_ADDR, data, 1U,
		TEST_I2C_FORCE_TIMEOUT_MS, &count);
	if (st != FW_STATUS_TIMEOUT)
	{
		test_i2c_slave_stop();
		return false;
	}
	if (OS_Time_Get(&ctx->time_handle, &end_ms) != FW_STATUS_OK)
	{
		test_i2c_slave_stop();
		return false;
	}
	elapsed_ms = FW_TimeElapsedMs(start_ms, end_ms);
	if ((elapsed_ms < TEST_I2C_FORCE_TIMEOUT_MS) ||
		(elapsed_ms > TEST_I2C_FORCE_HIGH_MS) || (count != 1U) ||
		ctx->master_ctx.is_configured)
	{
		test_i2c_slave_stop();
		return false;
	}

	/* Release the stretched bus and reset the slave, then reconfigure master. */
	test_i2c_slave_stop();
	SysTick_DelayMs(TEST_I2C_FORCE_LOW_MS);
	for (attempt = 0U; attempt < 10U; attempt++)
	{
		if (HAL_I2C_Configure(&ctx->master_handle, &config) == FW_STATUS_OK)
		{
			configured = true;
			break;
		}
		SysTick_DelayMs(1U);
	}
	if (!configured)
	{
		return false;
	}

	test_i2c_slave_state_reset();
	if (!test_i2c_slave_start())
	{
		return false;
	}
	SysTick_DelayMs(TEST_I2C_SETTLE_MS);

	count = TEST_I2C_SENTINEL_SIZE;
	st = HAL_I2C_Write(&ctx->master_handle, TEST_I2C_SLAVE_ADDR, recover, 2U,
		TEST_I2C_TIMEOUT_MS, &count);
	if ((st != FW_STATUS_OK) || (count != 2U))
	{
		return false;
	}
	SysTick_DelayMs(TEST_I2C_SETTLE_MS);
	test_i2c_slave_snapshot(&snapshot);
	return (snapshot.regs[0] == 0x42U) &&
		(snapshot.rx_count == 2U) &&
		(snapshot.error_count == 0U);
}

/* @brief Drive one LD2 on/off indication cycle with SysTick timing. */
static void test_i2c_blink_once(Dev_LED_t *led, uint32_t half_period_ms)
{
	(void)Dev_LED_On(led);
	SysTick_DelayMs(half_period_ms);
	(void)Dev_LED_Off(led);
	SysTick_DelayMs(half_period_ms);
}

/*
 * I2C3 slave callback: accumulates write transactions as register-pointer
 * writes and serves register reads from the last pointer.
 */
void I2C_ApplicationEventCallback(I2C_Handle_t *i2c_handle, uint8_t event)
{
	uint8_t byte;
	uint8_t index;

	(void)i2c_handle;
	if (event == I2C_EV_DATA_RCV)
	{
		byte = I2C_SlaveReceiveData(I2C3);
		if (sSlaveState.rx_count < 16U)
		{
			sSlaveState.last_write[sSlaveState.rx_count] = byte;
		}
		sSlaveState.rx_count++;
		if (sSlaveState.write_index == 0U)
		{
			sSlaveState.reg_addr = (uint8_t)(byte & 0x0FU);
			sSlaveState.tx_index = sSlaveState.reg_addr;
		}
		else
		{
			index = (uint8_t)((sSlaveState.reg_addr +
				(sSlaveState.write_index - 1U)) & 0x0FU);
			sSlaveState.regs[index] = byte;
		}
		sSlaveState.write_index++;
	}
	else if (event == I2C_EV_DATA_REQ)
	{
		index = (uint8_t)(sSlaveState.tx_index & 0x0FU);
		if (I2C_SlaveSendData(I2C3, sSlaveState.regs[index]) == STATUS_OK)
		{
			sSlaveState.tx_index++;
			sSlaveState.tx_count++;
		}
	}
	else if (event == I2C_EV_STOP)
	{
		sSlaveState.stop_count++;
		sSlaveState.write_index = 0U;
		sSlaveState.reg_addr = 0U;
		sSlaveState.tx_index = 0U;
	}
	else if (event == I2C_ERROR_AF)
	{
		/*
		 * A master NACK ends a slave transmit without STOPF, so close the
		 * write framing here and let the next write restart at a register
		 * pointer.
		 */
		sSlaveState.write_index = 0U;
	}
	else if ((event >= I2C_ERROR_BERR) && (event <= I2C_ERROR_TIMEOUT) &&
		(event != I2C_ERROR_AF))
	{
		sSlaveState.error_count++;
	}
	else
	{
		/* TX/RX complete needs no action. */
	}
}

void I2C3_EV_IRQHandler(void)
{
	I2C_EV_IRQHandling(&sSlaveDriverHandle);
}

void I2C3_ER_IRQHandler(void)
{
	I2C_ER_IRQHandling(&sSlaveDriverHandle);
}

int main(void)
{
	TestI2cContext_t ctx = { 0 };
	bool passed = true;
	bool slave_started = false;
	uint32_t half_period_ms = TEST_I2C_PASS_HALF_MS;

	if (STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig()) != FW_STATUS_OK)
	{
		passed = false;
	}
	if (SysTick_Init((BSP_NUCLEO_F446RE_HCLK_HZ / 1000U) - 1U) != STATUS_OK)
	{
		passed = false;
	}
	if (!test_i2c_bind_gpio(&ctx))
	{
		passed = false;
	}
	if (passed && !test_i2c_configure_lines(&ctx))
	{
		passed = false;
	}

	test_i2c_bind_timebase(&ctx);
	if (passed && (OS_Time_Init(&ctx.time_handle) != FW_STATUS_OK))
	{
		passed = false;
	}
	if (passed)
	{
		test_i2c_slave_state_reset();
		if (!test_i2c_slave_start())
		{
			passed = false;
		}
		else
		{
			slave_started = true;
		}
	}
	if (passed && !test_i2c_bind_backend(&ctx))
	{
		passed = false;
	}
	if (passed && !test_i2c_preinit_and_configure(&ctx))
	{
		passed = false;
	}
	if (passed && !test_i2c_timeout_zero(&ctx))
	{
		passed = false;
	}
	if (passed && !test_i2c_master_transfers(&ctx))
	{
		passed = false;
	}
	if (passed && !test_i2c_nack_and_reconfigure(&ctx))
	{
		passed = false;
	}
	if (passed && !test_i2c_forced_timeout_and_recovery(&ctx))
	{
		passed = false;
	}
	if (slave_started)
	{
		test_i2c_slave_stop();
	}
	if (!passed)
	{
		half_period_ms = TEST_I2C_FAIL_HALF_MS;
	}

	while (true)
	{
		test_i2c_blink_once(&ctx.led, half_period_ms);
	}
}
