/**
 * @file    test_hal_spi_contract.c
 * @brief   Shared SPI HAL contract tests for host-runnable backends.
 * @ingroup tests_contract
 *
 * Runs the portable SPI HAL contract suite against the fake SPI ops table.
 * STM32F4 backend conformance is covered by equivalent stub-driven platform
 * tests plus target integration; binding this shared suite directly to the
 * platform backend is deferred until host-compilable driver seams exist
 * (recorded in D-046, analogous to the M5-A/M5-B staging rationale).
 *
 * The suite checks dispatch validation, NULL ops, missing-op NOT_SUPPORTED,
 * configure/transfer forwarding, timeout convention forwarding
 * (0/forever/finite), partial transfer counts on timeout, output unchanged on
 * other errors, NULL tx dummy behavior, and per-instance isolation.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "common/common_types.h"
#include "hal/hal_spi.h"

#include "fake_hal_spi.h"

#define CONTRACT_SPI_SENTINEL_SIZE		0xDEADU
#define CONTRACT_SPI_FINITE_TIMEOUT		0x0200U

static HAL_SPI_Config_t contract_config(void)
{
	HAL_SPI_Config_t config =
	{
		.clock_hz = 2000000U,
		.role = HAL_SPI_ROLE_MASTER,
		.data_bits = HAL_SPI_DATA_BITS_8,
		.bit_order = HAL_SPI_BIT_ORDER_MSB_FIRST,
		.cpol = HAL_SPI_CPOL_LOW,
		.cpha = HAL_SPI_CPHA_FIRST_EDGE,
	};

	return config;
}

/* @brief Dispatch validation and NULL ops semantics for every helper. */
static int contract_check_validation(fake_spi_t *fake)
{
	HAL_SPI_Handle_t handle;
	HAL_SPI_Handle_t null_ops = { NULL, NULL };
	HAL_SPI_Config_t config = contract_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = CONTRACT_SPI_SENTINEL_SIZE;

	if (fake_spi_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	if (HAL_SPI_Init(NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 2;
	}
	if (HAL_SPI_Configure(NULL, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 3;
	}
	if (HAL_SPI_Configure(&handle, NULL) != FW_STATUS_INVALID_PARAM)
	{
		return 4;
	}
	if (HAL_SPI_Transfer(NULL, tx, rx, sizeof(tx), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 5;
	}
	if (HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, NULL) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 6;
	}
	if (HAL_SPI_Transfer(&handle, NULL, NULL, 1U, 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 7;
	}
	if (HAL_SPI_Init(&null_ops) != FW_STATUS_INVALID_PARAM)
	{
		return 8;
	}
	if (HAL_SPI_Configure(&null_ops, &config) != FW_STATUS_INVALID_PARAM)
	{
		return 9;
	}
	if (HAL_SPI_Transfer(&null_ops, tx, rx, sizeof(tx), 0U, &count) !=
		FW_STATUS_INVALID_PARAM)
	{
		return 10;
	}
	if (count != CONTRACT_SPI_SENTINEL_SIZE)
	{
		return 11;
	}
	if (fake->call_count != 0U)
	{
		return 12;
	}

	return 0;
}

/* @brief Missing op entries return NOT_SUPPORTED and do not call another op. */
static int contract_check_missing_ops(fake_spi_t *fake)
{
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = contract_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	uint8_t op;

	if (fake_spi_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	for (op = 0U; op <= 2U; op++)
	{
		if (fake_spi_set_null_op(fake, op) != FW_STATUS_OK)
		{
			return 2;
		}
		switch (op)
		{
			case 0U:
				if (HAL_SPI_Init(&handle) != FW_STATUS_NOT_SUPPORTED)
				{
					return 3;
				}
				break;
			case 1U:
				if (HAL_SPI_Configure(&handle, &config) !=
					FW_STATUS_NOT_SUPPORTED)
				{
					return 4;
				}
				break;
			case 2U:
				if (HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U,
					&count) != FW_STATUS_NOT_SUPPORTED)
				{
					return 5;
				}
				break;
			default:
				return 6;
		}
		if (fake_spi_reset(fake) != FW_STATUS_OK)
		{
			return 7;
		}
	}

	return 0;
}

/* @brief Lifecycle ops forward context and configuration. */
static int contract_check_lifecycle(fake_spi_t *fake)
{
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = contract_config();
	fake_spi_call_t call;

	if (fake_spi_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}
	if (HAL_SPI_Init(&handle) != FW_STATUS_OK)
	{
		return 2;
	}
	config.clock_hz = 4000000U;
	config.cpol = HAL_SPI_CPOL_HIGH;
	config.cpha = HAL_SPI_CPHA_SECOND_EDGE;
	if (HAL_SPI_Configure(&handle, &config) != FW_STATUS_OK)
	{
		return 3;
	}
	if (fake->call_count != 2U)
	{
		return 4;
	}
	if (fake_spi_get_call(fake, 1U, &call) != FW_STATUS_OK)
	{
		return 5;
	}
	if ((call.op != 1U) || !call.config_valid ||
		(call.config.clock_hz != 4000000U) ||
		(call.config.cpol != HAL_SPI_CPOL_HIGH) ||
		(call.config.cpha != HAL_SPI_CPHA_SECOND_EDGE))
	{
		return 6;
	}

	if (fake_spi_set_status(fake, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return 7;
	}
	if (HAL_SPI_Init(&handle) != FW_STATUS_BUSY)
	{
		return 8;
	}

	return 0;
}

/* @brief Timeout convention values are forwarded unchanged. */
static int contract_check_timeout_convention(fake_spi_t *fake)
{
	HAL_SPI_Handle_t handle;
	uint8_t tx[2] = { 0x01U, 0x02U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	const uint32_t timeouts[3] =
	{
		0U,
		CONTRACT_SPI_FINITE_TIMEOUT,
		FW_WAIT_FOREVER,
	};
	uint32_t i;
	fake_spi_call_t call;

	if (fake_spi_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	for (i = 0U; i < 3U; i++)
	{
		count = 0U;
		if (HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), timeouts[i],
			&count) != FW_STATUS_OK)
		{
			return 2;
		}
		if (count != sizeof(tx))
		{
			return 3;
		}
		if (fake_spi_get_call(fake, fake->call_count - 1U, &call) !=
			FW_STATUS_OK)
		{
			return 4;
		}
		if ((call.timeout_ms != timeouts[i]) ||
			(call.length != sizeof(tx)))
		{
			return 5;
		}
	}

	return 0;
}

/* @brief Partial counts on TIMEOUT and unchanged output on other statuses. */
static int contract_check_output_rules(fake_spi_t *fake)
{
	HAL_SPI_Handle_t handle;
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = CONTRACT_SPI_SENTINEL_SIZE;

	if (fake_spi_get_handle(fake, &handle) != FW_STATUS_OK)
	{
		return 1;
	}

	if (fake_spi_set_status(fake, 2U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return 2;
	}
	fake->transfer_count = 3U;
	if (HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 10U, &count) !=
		FW_STATUS_TIMEOUT)
	{
		return 3;
	}
	if ((count != 3U) || (rx[0] != 1U) || (rx[2] != 3U))
	{
		return 4;
	}

	if (fake_spi_set_status(fake, 2U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return 5;
	}
	count = CONTRACT_SPI_SENTINEL_SIZE;
	if (HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 10U, &count) !=
		FW_STATUS_ERROR)
	{
		return 6;
	}
	if (count != CONTRACT_SPI_SENTINEL_SIZE)
	{
		return 7;
	}

	return 0;
}

/* @brief Two independent instances keep separate handles, logs, and statuses. */
static int contract_check_isolation(void)
{
	fake_spi_t a;
	fake_spi_t b;
	HAL_SPI_Handle_t handle_a;
	HAL_SPI_Handle_t handle_b;
	uint8_t buf[2] = { 0U, 0U };
	size_t count = 0U;

	if (fake_spi_init(&a) != FW_STATUS_OK)
	{
		return 1;
	}
	if (fake_spi_init(&b) != FW_STATUS_OK)
	{
		return 2;
	}
	if (fake_spi_get_handle(&a, &handle_a) != FW_STATUS_OK)
	{
		return 3;
	}
	if (fake_spi_get_handle(&b, &handle_b) != FW_STATUS_OK)
	{
		return 4;
	}
	if (fake_spi_set_status(&a, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return 5;
	}

	if (HAL_SPI_Init(&handle_a) != FW_STATUS_BUSY)
	{
		return 6;
	}
	if (HAL_SPI_Init(&handle_b) != FW_STATUS_OK)
	{
		return 7;
	}
	if ((b.call_count != 1U) || (a.call_count != 1U))
	{
		return 8;
	}
	if (HAL_SPI_Transfer(&handle_b, buf, buf, sizeof(buf), 0U, &count) !=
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
	fake_spi_t fake;
	int result;

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return 100;
	}
	result = contract_check_validation(&fake);
	if (result != 0)
	{
		return 100 + result;
	}

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return 200;
	}
	result = contract_check_missing_ops(&fake);
	if (result != 0)
	{
		return 200 + result;
	}

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return 300;
	}
	result = contract_check_lifecycle(&fake);
	if (result != 0)
	{
		return 300 + result;
	}

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return 400;
	}
	result = contract_check_timeout_convention(&fake);
	if (result != 0)
	{
		return 400 + result;
	}

	if (fake_spi_init(&fake) != FW_STATUS_OK)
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
