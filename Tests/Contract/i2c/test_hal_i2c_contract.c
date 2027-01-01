/**
 * @file    test_hal_i2c_contract.c
 * @brief   Shared I2C HAL contract tests for host-runnable backends.
 * @ingroup tests_contract
 *
 * Runs the portable I2C HAL contract suite against the fake I2C ops table.
 * STM32F4 backend conformance is covered by equivalent stub-driven platform
 * tests plus target integration; binding this shared suite directly to the
 * platform backend is deferred until host-compilable driver seams exist
 * (same staging rationale as D-045/D-046).
 *
 * The suite checks dispatch validation, address/zero-length rules, NULL ops,
 * missing-op NOT_SUPPORTED, configure/transfer forwarding, timeout convention
 * forwarding (0/forever/finite), partial counts on timeout, output unchanged
 * on other errors, receive fill behavior, and per-instance isolation.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"
#include "hal/hal_i2c.h"

#include "fake_hal_i2c.h"

#define CONTRACT_I2C_SENTINEL_SIZE		0xDEADU
#define CONTRACT_I2C_FINITE_TIMEOUT		0x0200U

static HAL_I2C_Config_t contract_config(void)
{
	HAL_I2C_Config_t config =
	{
		.clock_hz = 400000U,
		.role = HAL_I2C_ROLE_MASTER,
		.addressing = HAL_I2C_ADDRESSING_7BIT,
	};

	return config;
}

/* @brief Dispatch validation and NULL ops semantics for every helper. */
static int contract_check_validation(fake_i2c_t *fake)
{
	HAL_I2C_Handle_t handle;
	HAL_I2C_Handle_t null_ops = { NULL, NULL };
	HAL_I2C_Config_t config = contract_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = CONTRACT_I2C_SENTINEL_SIZE;

	if (fake_i2c_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	if (HAL_I2C_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (HAL_I2C_Configure(NULL, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	if (HAL_I2C_Configure(&handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}
	if (HAL_I2C_Write(&handle, 0x80U, tx, sizeof(tx), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	if (HAL_I2C_Write(&handle, 0x3CU, NULL, 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	if (HAL_I2C_Read(&handle, 0x3CU, NULL, 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	if (HAL_I2C_WriteRead(&handle, 0x3CU, tx, 0U, rx, 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	if (HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 0U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	if (HAL_I2C_Init(&null_ops) != FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	if (HAL_I2C_Configure(&null_ops, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 11;
	}
	if (HAL_I2C_Write(&null_ops, 0x3CU, tx, sizeof(tx), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 12;
	}
	if (HAL_I2C_Read(&null_ops, 0x3CU, rx, sizeof(rx), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 13;
	}
	if (HAL_I2C_WriteRead(&null_ops, 0x3CU, tx, 1U, rx, 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 14;
	}
	if (count != CONTRACT_I2C_SENTINEL_SIZE)
	{
		return 15;
	}
	if (fake->call_count != 0U)
	{
		return 16;
	}

	return 0;
}

/* @brief Missing op entries return NOT_SUPPORTED and do not call another op. */
static int contract_check_missing_ops(fake_i2c_t *fake)
{
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = contract_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	uint8_t op;

	if (fake_i2c_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	for (op = 0U; op <= 4U; op++)
	{
		if (fake_i2c_set_null_op(fake, op) != FW_STATUS_OK)
		{
			return 2;
		}
		switch (op)
		{
			case 0U:
				if (HAL_I2C_Init(&handle) != FW_STATUS_NOT_SUPPORTED)
				{
					return 3;
				}
				break;
			case 1U:
				if (HAL_I2C_Configure(&handle, &config) !=
					FW_STATUS_NOT_SUPPORTED)
				{
					return 4;
				}
				break;
			case 2U:
				if (HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 0U,
					&count) != FW_STATUS_NOT_SUPPORTED)
				{
					return 5;
				}
				break;
			case 3U:
				if (HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 0U,
					&count) != FW_STATUS_NOT_SUPPORTED)
				{
					return 6;
				}
				break;
			case 4U:
				if (HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 1U, 0U,
					&count) != FW_STATUS_NOT_SUPPORTED)
				{
					return 7;
				}
				break;
			default:
				return 8;
		}
		if (fake_i2c_reset(fake) != FW_STATUS_OK)
		{
			return 9;
		}
	}

	return 0;
}

/* @brief Lifecycle ops forward context and configuration. */
static int contract_check_lifecycle(fake_i2c_t *fake)
{
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = contract_config();
	fake_i2c_call_t call;

	if (fake_i2c_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}
	if (HAL_I2C_Init(&handle) != FW_STATUS_OK)
	{
		return 2;
	}
	config.clock_hz = 200000U;
	if (HAL_I2C_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 3;
	}
	if (fake->call_count != 2U)
	{
		return 4;
	}
	if (fake_i2c_get_call(fake, 1U, &call) != FW_STATUS_OK)
	{
		return 5;
	}
	if ((call.op != 1U) || !call.config_valid ||
		(call.config.clock_hz != 200000U) ||
		(call.config.role != HAL_I2C_ROLE_MASTER) ||
		(call.config.addressing != HAL_I2C_ADDRESSING_7BIT))
	{
		return 6;
	}

	if (fake_i2c_set_status(fake, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return 7;
	}
	if (HAL_I2C_Init(&handle) != FW_STATUS_BUSY)
	{
		return 8;
	}

	return 0;
}

/* @brief Timeout convention values are forwarded unchanged. */
static int contract_check_timeout_convention(fake_i2c_t *fake)
{
	HAL_I2C_Handle_t handle;
	uint8_t tx[2] = { 0x01U, 0x02U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	const uint32_t timeouts[3] =
	{
		0U,
		CONTRACT_I2C_FINITE_TIMEOUT,
		FW_WAIT_FOREVER,
	};
	uint32_t i;
	fake_i2c_call_t call;

	if (fake_i2c_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	for (i = 0U; i < 3U; i++)
	{
		count = 0U;
		if (HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), timeouts[i],
			&count) != FW_STATUS_OK)
		{
			return 2;
		}
		if (count != sizeof(tx))
		{
			return 3;
		}
		if (fake_i2c_get_call(fake, fake->call_count - 1U, &call) !=
			FW_STATUS_OK)
		{
			return 4;
		}
		if ((call.timeout_ms != timeouts[i]) ||
			(call.tx_length != sizeof(tx)))
		{
			return 5;
		}

		count = 0U;
		if (HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), timeouts[i],
			&count) != FW_STATUS_OK)
		{
			return 6;
		}
		if (count != sizeof(rx))
		{
			return 7;
		}
		if (fake_i2c_get_call(fake, fake->call_count - 1U, &call) !=
			FW_STATUS_OK)
		{
			return 8;
		}
		if ((call.timeout_ms != timeouts[i]) ||
			(call.rx_capacity != sizeof(rx)))
		{
			return 9;
		}

		count = 0U;
		if (HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 1U, timeouts[i],
			&count) != FW_STATUS_OK)
		{
			return 10;
		}
		if (count != 1U)
		{
			return 11;
		}
		if (fake_i2c_get_call(fake, fake->call_count - 1U, &call) !=
			FW_STATUS_OK)
		{
			return 12;
		}
		if (call.timeout_ms != timeouts[i])
		{
			return 13;
		}
	}

	return 0;
}

/* @brief Partial counts on TIMEOUT, zero-length no-ops, and unchanged outputs. */
static int contract_check_output_rules(fake_i2c_t *fake)
{
	HAL_I2C_Handle_t handle;
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = CONTRACT_I2C_SENTINEL_SIZE;

	if (fake_i2c_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	count = CONTRACT_I2C_SENTINEL_SIZE;
	if ((HAL_I2C_Write(&handle, 0x3CU, NULL, 0U, 0U, &count) !=
		FW_STATUS_OK) || (count != 0U))
	{
		return 2;
	}
	count = CONTRACT_I2C_SENTINEL_SIZE;
	if ((HAL_I2C_Read(&handle, 0x3CU, NULL, 0U, 0U, &count) !=
		FW_STATUS_OK) || (count != 0U))
	{
		return 3;
	}

	if (fake_i2c_set_status(fake, 2U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return 4;
	}
	fake->write_count = 3U;
	count = CONTRACT_I2C_SENTINEL_SIZE;
	if (HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 10U, &count) !=
		FW_STATUS_TIMEOUT)
	{
		return 5;
	}
	if (count != 3U)
	{
		return 6;
	}

	if (fake_i2c_set_status(fake, 3U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return 7;
	}
	fake->read_count = 2U;
	count = CONTRACT_I2C_SENTINEL_SIZE;
	if (HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 10U, &count) !=
		FW_STATUS_TIMEOUT)
	{
		return 8;
	}
	if ((count != 2U) || (rx[0] != 0xA5U) || (rx[1] != 0xA5U) ||
		(rx[2] != 0U))
	{
		return 9;
	}

	if (fake_i2c_set_status(fake, 4U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return 10;
	}
	fake->write_read_count = 1U;
	count = CONTRACT_I2C_SENTINEL_SIZE;
	if (HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 2U, 10U, &count) !=
		FW_STATUS_TIMEOUT)
	{
		return 11;
	}
	if ((count != 1U) || (rx[0] != 0xA5U))
	{
		return 12;
	}

	if (fake_i2c_set_status(fake, 2U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return 13;
	}
	count = CONTRACT_I2C_SENTINEL_SIZE;
	if (HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 10U, &count) !=
		FW_STATUS_ERROR)
	{
		return 14;
	}
	if (count != CONTRACT_I2C_SENTINEL_SIZE)
	{
		return 15;
	}

	return 0;
}

/* @brief Two independent instances keep separate handles, logs, and statuses. */
static int contract_check_isolation(void)
{
	fake_i2c_t a;
	fake_i2c_t b;
	HAL_I2C_Handle_t handle_a;
	HAL_I2C_Handle_t handle_b;
	uint8_t buf[2] = { 0U, 0U };
	size_t count = 0U;

	if (fake_i2c_init(&a) != FW_STATUS_OK)
	{
		return 1;
	}
	if (fake_i2c_init(&b) != FW_STATUS_OK)
	{
		return 2;
	}
	if (fake_i2c_get_handle(&a, &handle_a) != FW_STATUS_OK)
	{
		return 3;
	}
	if (fake_i2c_get_handle(&b, &handle_b) != FW_STATUS_OK)
	{
		return 4;
	}
	if (fake_i2c_set_status(&a, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return 5;
	}

	if (HAL_I2C_Init(&handle_a) != FW_STATUS_BUSY)
	{
		return 6;
	}
	if (HAL_I2C_Init(&handle_b) != FW_STATUS_OK)
	{
		return 7;
	}
	if ((b.call_count != 1U) || (a.call_count != 1U))
	{
		return 8;
	}
	if (HAL_I2C_Write(&handle_b, 0x3CU, buf, sizeof(buf), 0U, &count) !=
		FW_STATUS_OK)
	{
		return 9;
	}
	if (a.call_count != 1U)
	{
		return 10;
	}

	return 0;
}

int main(void)
{
	fake_i2c_t fake;
	int result;

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return 100;
	}
	result = contract_check_validation(&fake);
	if (result != 0)
	{
		return 100 + result;
	}

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return 200;
	}
	result = contract_check_missing_ops(&fake);
	if (result != 0)
	{
		return 200 + result;
	}

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return 300;
	}
	result = contract_check_lifecycle(&fake);
	if (result != 0)
	{
		return 300 + result;
	}

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return 400;
	}
	result = contract_check_timeout_convention(&fake);
	if (result != 0)
	{
		return 400 + result;
	}

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return 500;
	}
	result = contract_check_output_rules(&fake);
	if (result != 0)
	{
		return 500 + result;
	}

	result = contract_check_isolation();
	if (result != 0)
	{
		return 600 + result;
	}

	return 0;
}
