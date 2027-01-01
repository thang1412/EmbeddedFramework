/**
 * @file    test_hal_uart_contract.c
 * @brief   Shared UART HAL contract tests for host-runnable backends.
 * @ingroup tests_contract
 *
 * Runs the portable UART HAL contract suite against the fake UART ops table.
 * A future host-testable platform backend can bind its own handle and run the
 * same checks; register-level STM32 behavior is covered by Platform and
 * Integration tests.
 *
 * The suite checks dispatch validation, NULL ops, missing-op NOT_SUPPORTED,
 * handle/context binding, configure/write/read forwarding, timeout
 * convention forwarding (0/forever/finite), partial transfer counts on
 * timeout, output unchanged on other errors, and per-instance isolation.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"
#include "hal/hal_uart.h"

#include "fake_hal_uart.h"

#define CONTRACT_UART_SENTINEL_SIZE			0xDEADU
#define CONTRACT_UART_FINITE_TIMEOUT		0x0200U

static HAL_UART_Config_t contract_config(void)
{
	HAL_UART_Config_t config =
	{
		.baud_rate = 115200U,
		.mode = HAL_UART_MODE_TX_RX,
		.data_bits = HAL_UART_DATA_BITS_8,
		.parity = HAL_UART_PARITY_NONE,
		.stop_bits = HAL_UART_STOP_BITS_1,
		.flow_control = HAL_UART_FLOW_CONTROL_NONE,
	};

	return config;
}

/* @brief Dispatch validation and NULL ops semantics for every helper. */
static int contract_check_validation(fake_uart_t *fake)
{
	HAL_UART_Handle_t handle;
	HAL_UART_Handle_t null_ops = { NULL, NULL };
	HAL_UART_Config_t config = contract_config();
	uint8_t data[2] = { 0U, 0U };
	size_t count = CONTRACT_UART_SENTINEL_SIZE;

	if (fake_uart_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	if (HAL_UART_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (HAL_UART_Configure(NULL, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	if (HAL_UART_Configure(&handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}
	if (HAL_UART_Write(NULL, data, sizeof(data), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	if (HAL_UART_Write(&handle, data, sizeof(data), 0U, NULL) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	if (HAL_UART_Read(NULL, data, sizeof(data), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	if (HAL_UART_Read(&handle, data, sizeof(data), 0U, NULL) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}

	if (HAL_UART_Init(&null_ops) != FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	if (HAL_UART_Configure(&null_ops, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	if (HAL_UART_Write(&null_ops, data, sizeof(data), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 11;
	}
	if (HAL_UART_Read(&null_ops, data, sizeof(data), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 12;
	}

	if (count != CONTRACT_UART_SENTINEL_SIZE)
	{
		return 13;
	}
	if (fake->call_count != 0U)
	{
		return 14;
	}

	return 0;
}

/* @brief Missing op entries return NOT_SUPPORTED and do not call another op. */
static int contract_check_missing_ops(fake_uart_t *fake)
{
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = contract_config();
	uint8_t data[2] = { 0U, 0U };
	size_t count = 0U;
	uint8_t op;

	if (fake_uart_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	for (op = 0U; op <= 3U; op++)
	{
		if (fake_uart_set_null_op(fake, op) != FW_STATUS_OK)
		{
			return 2;
		}
		switch (op)
		{
			case 0U:
				if (HAL_UART_Init(&handle) != FW_STATUS_NOT_SUPPORTED)
				{
					return 3;
				}
				break;
			case 1U:
				if (HAL_UART_Configure(&handle, &config) !=
					FW_STATUS_NOT_SUPPORTED)
				{
					return 4;
				}
				break;
			case 2U:
				if (HAL_UART_Write(&handle, data, sizeof(data), 0U,
					&count) != FW_STATUS_NOT_SUPPORTED)
				{
					return 5;
				}
				break;
			case 3U:
				if (HAL_UART_Read(&handle, data, sizeof(data), 0U,
					&count) != FW_STATUS_NOT_SUPPORTED)
				{
					return 6;
				}
				break;
			default:
				return 7;
		}
		if (fake_uart_reset(fake) != FW_STATUS_OK)
		{
			return 8;
		}
	}

	return 0;
}

/* @brief Lifecycle ops (init/configure) forward context and configuration. */
static int contract_check_lifecycle(fake_uart_t *fake)
{
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = contract_config();
	fake_uart_call_t call;

	if (fake_uart_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}
	if (HAL_UART_Init(&handle) != FW_STATUS_OK)
	{
		return 2;
	}
	config.baud_rate = 57600U;
	config.mode = HAL_UART_MODE_TX;
	config.parity = HAL_UART_PARITY_ODD;
	config.stop_bits = HAL_UART_STOP_BITS_2;
	config.flow_control = HAL_UART_FLOW_CONTROL_CTS_RTS;
	if (HAL_UART_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 3;
	}
	if (fake->call_count != 2U)
	{
		return 4;
	}
	if (fake_uart_get_call(fake, 1U, &call) != FW_STATUS_OK)
	{
		return 5;
	}
	if ((call.op != 1U) || !call.config_valid ||
		(call.config.baud_rate != 57600U) ||
		(call.config.mode != HAL_UART_MODE_TX) ||
		(call.config.parity != HAL_UART_PARITY_ODD) ||
		(call.config.stop_bits != HAL_UART_STOP_BITS_2) ||
		(call.config.flow_control != HAL_UART_FLOW_CONTROL_CTS_RTS))
	{
		return 6;
	}

	/* Active re-init BUSY from the configurable fake status. */
	if (fake_uart_set_status(fake, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return 7;
	}
	if (HAL_UART_Init(&handle) != FW_STATUS_BUSY)
	{
		return 8;
	}

	return 0;
}

/* @brief Timeout convention values are forwarded unchanged for all operations. */
static int contract_check_timeout_convention(fake_uart_t *fake)
{
	HAL_UART_Handle_t handle;
	uint8_t tx[2] = { 0x01U, 0x02U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	const uint32_t timeouts[3] =
	{
		0U,
		CONTRACT_UART_FINITE_TIMEOUT,
		FW_WAIT_FOREVER,
	};
	uint32_t i;
	fake_uart_call_t call;

	if (fake_uart_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	for (i = 0U; i < 3U; i++)
	{
		if (HAL_UART_Write(&handle, tx, sizeof(tx), timeouts[i],
			&count) != FW_STATUS_OK)
		{
			return 2;
		}
		if (count != sizeof(tx))
		{
			return 3;
		}
		if (fake_uart_get_call(fake, fake->call_count - 1U, &call) !=
			FW_STATUS_OK)
		{
			return 4;
		}
		if ((call.timeout_ms != timeouts[i]) ||
			(call.length != sizeof(tx)))
		{
			return 5;
		}
		if (HAL_UART_Read(&handle, rx, sizeof(rx), timeouts[i],
			&count) != FW_STATUS_OK)
		{
			return 6;
		}
		if (count != sizeof(rx))
		{
			return 7;
		}
		if (fake_uart_get_call(fake, fake->call_count - 1U, &call) !=
			FW_STATUS_OK)
		{
			return 8;
		}
		if ((call.timeout_ms != timeouts[i]) ||
			(call.length != sizeof(rx)))
		{
			return 9;
		}
	}

	return 0;
}

/* @brief Partial counts on TIMEOUT and unchanged output on other statuses. */
static int contract_check_output_rules(fake_uart_t *fake)
{
	HAL_UART_Handle_t handle;
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = CONTRACT_UART_SENTINEL_SIZE;

	if (fake_uart_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	if (fake_uart_set_status(fake, 2U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return 2;
	}
	fake->write_transferred = 3U;
	if (HAL_UART_Write(&handle, tx, sizeof(tx), 10U, &count) !=
		FW_STATUS_TIMEOUT)
	{
		return 3;
	}
	if (count != 3U)
	{
		return 4;
	}

	if (fake_uart_set_status(fake, 2U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return 5;
	}
	count = CONTRACT_UART_SENTINEL_SIZE;
	if (HAL_UART_Write(&handle, tx, sizeof(tx), 10U, &count) !=
		FW_STATUS_ERROR)
	{
		return 6;
	}
	if (count != CONTRACT_UART_SENTINEL_SIZE)
	{
		return 7;
	}

	if (fake_uart_set_status(fake, 3U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return 8;
	}
	fake->read_received = 1U;
	fake->read_fill_byte = 0xCCU;
	count = CONTRACT_UART_SENTINEL_SIZE;
	if (HAL_UART_Read(&handle, rx, sizeof(rx), 10U, &count) !=
		FW_STATUS_TIMEOUT)
	{
		return 9;
	}
	if ((count != 1U) || (rx[0] != 0xCCU) || (rx[1] != 0U))
	{
		return 10;
	}

	if (fake_uart_set_status(fake, 3U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return 11;
	}
	count = CONTRACT_UART_SENTINEL_SIZE;
	if (HAL_UART_Read(&handle, rx, sizeof(rx), 10U, &count) !=
		FW_STATUS_BUSY)
	{
		return 12;
	}
	if (count != CONTRACT_UART_SENTINEL_SIZE)
	{
		return 13;
	}

	return 0;
}

/* @brief Two independent instances keep separate handles, logs, and statuses. */
static int contract_check_isolation(void)
{
	fake_uart_t a;
	fake_uart_t b;
	HAL_UART_Handle_t handle_a;
	HAL_UART_Handle_t handle_b;
	uint8_t buf[2] = { 0U, 0U };
	size_t count = 0U;

	if (fake_uart_init(&a) != FW_STATUS_OK)
	{
		return 1;
	}
	if (fake_uart_init(&b) != FW_STATUS_OK)
	{
		return 2;
	}
	if (fake_uart_get_handle(&a, &handle_a) != FW_STATUS_OK)
	{
		return 3;
	}
	if (fake_uart_get_handle(&b, &handle_b) != FW_STATUS_OK)
	{
		return 4;
	}
	if (fake_uart_set_status(&a, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return 5;
	}

	if (HAL_UART_Init(&handle_a) != FW_STATUS_BUSY)
	{
		return 6;
	}
	if (HAL_UART_Init(&handle_b) != FW_STATUS_OK)
	{
		return 7;
	}
	if ((b.call_count != 1U) || (a.call_count != 1U))
	{
		return 8;
	}
	if (HAL_UART_Write(&handle_b, buf, sizeof(buf), 0U, &count) !=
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
	fake_uart_t fake;
	int result;

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return 100;
	}
	result = contract_check_validation(&fake);
	if (result != 0)
	{
		return 100 + result;
	}

	if (fake_uart_reset(&fake) != FW_STATUS_OK)
	{
		return 200;
	}
	result = contract_check_missing_ops(&fake);
	if (result != 0)
	{
		return 200 + result;
	}

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return 300;
	}
	result = contract_check_lifecycle(&fake);
	if (result != 0)
	{
		return 300 + result;
	}

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return 400;
	}
	result = contract_check_timeout_convention(&fake);
	if (result != 0)
	{
		return 400 + result;
	}

	if (fake_uart_init(&fake) != FW_STATUS_OK)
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
