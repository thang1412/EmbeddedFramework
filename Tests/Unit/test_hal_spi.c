/**
 * @file    test_hal_spi.c
 * @brief   Host unit tests for the portable SPI HAL contract.
 * @ingroup tests_unit
 *
 * Exercises the inline dispatch helpers in hal_spi.h against a fake SPI ops
 * table: validation, NOT_SUPPORTED for missing ops, configure/transfer
 * forwarding, output-only-on-expected-status behavior, timeout/count rules,
 * and status propagation.
 */

#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "hal/hal_spi.h"

#include "fake_hal_spi.h"

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

static HAL_SPI_Config_t make_config(void)
{
	HAL_SPI_Config_t config =
	{
		.clock_hz = 1000000U,
		.role = HAL_SPI_ROLE_MASTER,
		.data_bits = HAL_SPI_DATA_BITS_8,
		.bit_order = HAL_SPI_BIT_ORDER_MSB_FIRST,
		.cpol = HAL_SPI_CPOL_LOW,
		.cpha = HAL_SPI_CPHA_FIRST_EDGE,
	};

	return config;
}

static int test_dispatch_validation(void)
{
	fake_spi_t fake;
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = make_config();
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0U;
	FW_Status_t st;

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_init");
	}
	if (fake_spi_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_get_handle");
	}

	st = HAL_SPI_Init(NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null handle");
	}
	st = HAL_SPI_Configure(NULL, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null handle");
	}
	st = HAL_SPI_Configure(&handle, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null config");
	}
	st = HAL_SPI_Transfer(NULL, tx, rx, sizeof(tx), 10U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("transfer null handle");
	}
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 10U, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("transfer null transferred");
	}
	st = HAL_SPI_Transfer(&handle, NULL, NULL, 1U, 10U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("transfer both buffers null");
	}

	/* Zero length allows both buffers NULL. */
	count = 0xDEADU;
	st = HAL_SPI_Transfer(&handle, NULL, NULL, 0U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U))
	{
		return report_fail("zero transfer");
	}

	return 0;
}

static int test_invalid_handle_missing_ops(void)
{
	HAL_SPI_Handle_t handle = { NULL, NULL };
	HAL_SPI_Config_t config = make_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	FW_Status_t st;

	st = HAL_SPI_Init(&handle);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null ops");
	}
	st = HAL_SPI_Configure(&handle, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null ops");
	}
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("transfer null ops");
	}

	return 0;
}

static int test_not_supported_null_op_fn(void)
{
	fake_spi_t fake;
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = make_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	FW_Status_t st;
	uint8_t op;

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_init");
	}
	if (fake_spi_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_get_handle");
	}

	for (op = 0U; op <= 2U; op++)
	{
		if (fake_spi_set_null_op(&fake, op) != FW_STATUS_OK)
		{
			return report_fail("fake_spi_set_null_op");
		}
		switch (op)
		{
			case 0U:
				st = HAL_SPI_Init(&handle);
				break;
			case 1U:
				st = HAL_SPI_Configure(&handle, &config);
				break;
			case 2U:
				st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
				break;
			default:
				st = FW_STATUS_OK;
				break;
		}
		if (st != FW_STATUS_NOT_SUPPORTED)
		{
			return report_fail("null op fn");
		}
		if (fake_spi_reset(&fake) != FW_STATUS_OK)
		{
			return report_fail("fake_spi_reset");
		}
	}

	return 0;
}

static int test_forwarding_and_counts(void)
{
	fake_spi_t fake;
	HAL_SPI_Handle_t handle;
	HAL_SPI_Config_t config = make_config();
	uint8_t tx[3] = { 0x11U, 0x22U, 0x33U };
	uint8_t rx[3] = { 0U, 0U, 0U };
	size_t count = 0xDEADU;
	uint32_t calls = 0U;
	fake_spi_call_t call;
	FW_Status_t st;

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_init");
	}
	if (fake_spi_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_get_handle");
	}

	st = HAL_SPI_Init(&handle);
	if (st != FW_STATUS_OK)
	{
		return report_fail("init ok");
	}
	st = HAL_SPI_Configure(&handle, &config);
	if (st != FW_STATUS_OK)
	{
		return report_fail("configure ok");
	}
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 25U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(tx)))
	{
		return report_fail("transfer ok");
	}
	if ((rx[0] != 0x11U) || (rx[1] != 0x22U) || (rx[2] != 0x33U))
	{
		return report_fail("fake loopback");
	}

	if (fake_spi_get_call_count(&fake, &calls) != FW_STATUS_OK)
	{
		return report_fail("get call count");
	}
	if (calls != 3U)
	{
		return report_fail("call count");
	}
	if (fake_spi_get_call(&fake, 1U, &call) != FW_STATUS_OK)
	{
		return report_fail("get configure call");
	}
	if ((call.op != 1U) || !call.config_valid ||
		(call.config.clock_hz != 1000000U))
	{
		return report_fail("configure call record");
	}
	if (fake_spi_get_call(&fake, 2U, &call) != FW_STATUS_OK)
	{
		return report_fail("get transfer call");
	}
	if ((call.op != 2U) || !call.tx_present || !call.rx_present ||
		(call.length != sizeof(tx)) || (call.timeout_ms != 25U))
	{
		return report_fail("transfer call record");
	}

	return 0;
}

static int test_timeout_partial_counts(void)
{
	fake_spi_t fake;
	HAL_SPI_Handle_t handle;
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_init");
	}
	if (fake_spi_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_get_handle");
	}

	if (fake_spi_set_status(&fake, 2U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("set timeout");
	}
	fake.transfer_count = 2U;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U))
	{
		return report_fail("timeout count");
	}
	if ((rx[0] != 1U) || (rx[1] != 2U) || (rx[2] != 0U) || (rx[3] != 0U))
	{
		return report_fail("timeout fill");
	}

	if (fake_spi_set_status(&fake, 2U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("set error");
	}
	count = 0xBEEFU;
	st = HAL_SPI_Transfer(&handle, tx, rx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xBEEFU))
	{
		return report_fail("error unchanged count");
	}

	return 0;
}

static int test_status_propagation_and_null_tx(void)
{
	fake_spi_t fake;
	HAL_SPI_Handle_t handle;
	uint8_t rx[3] = { 0U, 0U, 0U };
	size_t count = 0xDEADU;
	fake_spi_call_t call;
	FW_Status_t st;

	if (fake_spi_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_init");
	}
	if (fake_spi_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_spi_get_handle");
	}

	/* NULL tx clocks dummy bytes and records tx_present=false. */
	st = HAL_SPI_Transfer(&handle, NULL, rx, sizeof(rx), FW_WAIT_FOREVER,
							&count);
	if ((st != FW_STATUS_OK) || (count != sizeof(rx)))
	{
		return report_fail("null tx transfer");
	}
	if ((rx[0] != 0xA5U) || (rx[1] != 0xA5U) || (rx[2] != 0xA5U))
	{
		return report_fail("null tx dummy fill");
	}
	if (fake_spi_get_call(&fake, 0U, &call) != FW_STATUS_OK)
	{
		return report_fail("get null tx call");
	}
	if (call.tx_present || !call.rx_present)
	{
		return report_fail("null tx record");
	}

	if (fake_spi_set_status(&fake, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return report_fail("set init busy");
	}
	st = HAL_SPI_Init(&handle);
	if (st != FW_STATUS_BUSY)
	{
		return report_fail("init propagate busy");
	}

	return 0;
}

int main(void)
{
	if (test_dispatch_validation() != 0)
	{
		return 1;
	}
	if (test_invalid_handle_missing_ops() != 0)
	{
		return 2;
	}
	if (test_not_supported_null_op_fn() != 0)
	{
		return 3;
	}
	if (test_forwarding_and_counts() != 0)
	{
		return 4;
	}
	if (test_timeout_partial_counts() != 0)
	{
		return 5;
	}
	if (test_status_propagation_and_null_tx() != 0)
	{
		return 6;
	}

	return 0;
}
