/**
 * @file    test_hal_i2c.c
 * @brief   Host unit tests for the portable I2C HAL contract.
 * @ingroup tests_unit
 *
 * Exercises the inline dispatch helpers in hal_i2c.h against a fake I2C ops
 * table: validation, NOT_SUPPORTED for missing ops, configure/write/read/
 * write_read forwarding, zero-length rules, output-only-on-expected-status
 * behavior, timeout/count rules, and status propagation.
 */

#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "hal/hal_i2c.h"

#include "fake_hal_i2c.h"

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

static HAL_I2C_Config_t make_config(void)
{
	HAL_I2C_Config_t config =
	{
		.clock_hz = 100000U,
		.role = HAL_I2C_ROLE_MASTER,
		.addressing = HAL_I2C_ADDRESSING_7BIT,
	};

	return config;
}

static int test_dispatch_validation(void)
{
	fake_i2c_t fake;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config();
	uint8_t tx[2] = { 0x01U, 0x02U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	uint32_t calls = 0U;
	FW_Status_t st;

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_init");
	}
	if (fake_i2c_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_get_handle");
	}

	st = HAL_I2C_Init(NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null handle");
	}
	st = HAL_I2C_Configure(NULL, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null handle");
	}
	st = HAL_I2C_Configure(&handle, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null config");
	}
	st = HAL_I2C_Write(NULL, 0x3CU, tx, sizeof(tx), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null handle");
	}
	st = HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 0U, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null transferred");
	}
	st = HAL_I2C_Write(&handle, 0x80U, tx, sizeof(tx), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write address range");
	}
	st = HAL_I2C_Write(&handle, 0x3CU, NULL, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null data");
	}
	st = HAL_I2C_Read(NULL, 0x3CU, rx, sizeof(rx), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null handle");
	}
	st = HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 0U, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null received");
	}
	st = HAL_I2C_Read(&handle, 0x80U, rx, sizeof(rx), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read address range");
	}
	st = HAL_I2C_Read(&handle, 0x3CU, NULL, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null data");
	}
	st = HAL_I2C_WriteRead(NULL, 0x3CU, tx, 1U, rx, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read null handle");
	}
	st = HAL_I2C_WriteRead(&handle, 0x3CU, NULL, 1U, rx, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read null tx");
	}
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, NULL, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read null rx");
	}
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 1U, 0U, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read null received");
	}
	st = HAL_I2C_WriteRead(&handle, 0x80U, tx, 1U, rx, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read address range");
	}
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 0U, rx, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read zero tx");
	}
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 0U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read zero rx");
	}

	if (fake_i2c_get_call_count(&fake, &calls) != FW_STATUS_OK)
	{
		return report_fail("get call count");
	}
	if (calls != 0U)
	{
		return report_fail("invalid args touched ops");
	}

	/* Zero-length write/read with NULL buffers are no-ops that succeed. */
	count = 0xDEADU;
	st = HAL_I2C_Write(&handle, 0x3CU, NULL, 0U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U))
	{
		return report_fail("zero-length write");
	}
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, NULL, 0U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U))
	{
		return report_fail("zero-length read");
	}

	return 0;
}

static int test_invalid_handle_missing_ops(void)
{
	HAL_I2C_Handle_t handle = { NULL, NULL };
	HAL_I2C_Config_t config = make_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	FW_Status_t st;

	st = HAL_I2C_Init(&handle);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null ops");
	}
	st = HAL_I2C_Configure(&handle, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null ops");
	}
	st = HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null ops");
	}
	st = HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null ops");
	}
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 1U, 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write_read null ops");
	}

	return 0;
}

static int test_not_supported_null_op_fn(void)
{
	fake_i2c_t fake;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config();
	uint8_t tx[2] = { 0U, 0U };
	uint8_t rx[2] = { 0U, 0U };
	size_t count = 0U;
	FW_Status_t st;
	uint8_t op;

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_init");
	}
	if (fake_i2c_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_get_handle");
	}

	for (op = 0U; op <= 4U; op++)
	{
		if (fake_i2c_set_null_op(&fake, op) != FW_STATUS_OK)
		{
			return report_fail("fake_i2c_set_null_op");
		}
		switch (op)
		{
			case 0U:
				st = HAL_I2C_Init(&handle);
				break;
			case 1U:
				st = HAL_I2C_Configure(&handle, &config);
				break;
			case 2U:
				st = HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 0U, &count);
				break;
			case 3U:
				st = HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 0U, &count);
				break;
			case 4U:
				st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 1U, 0U,
										&count);
				break;
			default:
				st = FW_STATUS_OK;
				break;
		}
		if (st != FW_STATUS_NOT_SUPPORTED)
		{
			return report_fail("null op fn");
		}
		if (fake_i2c_reset(&fake) != FW_STATUS_OK)
		{
			return report_fail("fake_i2c_reset");
		}
	}

	return 0;
}

static int test_forwarding_and_counts(void)
{
	fake_i2c_t fake;
	HAL_I2C_Handle_t handle;
	HAL_I2C_Config_t config = make_config();
	uint8_t tx[3] = { 0x11U, 0x22U, 0x33U };
	uint8_t rx[3] = { 0U, 0U, 0U };
	size_t count = 0xDEADU;
	uint32_t calls = 0U;
	fake_i2c_call_t call;
	FW_Status_t st;

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_init");
	}
	if (fake_i2c_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_get_handle");
	}

	st = HAL_I2C_Init(&handle);
	if (st != FW_STATUS_OK)
	{
		return report_fail("init ok");
	}
	st = HAL_I2C_Configure(&handle, &config);
	if (st != FW_STATUS_OK)
	{
		return report_fail("configure ok");
	}
	st = HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 25U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(tx)))
	{
		return report_fail("write ok");
	}
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 30U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(rx)))
	{
		return report_fail("read ok");
	}
	if ((rx[0] != 0xA5U) || (rx[1] != 0xA5U) || (rx[2] != 0xA5U))
	{
		return report_fail("read fill");
	}
	rx[0] = 0U;
	rx[1] = 0U;
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 2U,
							FW_WAIT_FOREVER, &count);
	if ((st != FW_STATUS_OK) || (count != 2U))
	{
		return report_fail("write_read ok");
	}
	if ((rx[0] != 0xA5U) || (rx[1] != 0xA5U))
	{
		return report_fail("write_read fill");
	}

	if (fake_i2c_get_call_count(&fake, &calls) != FW_STATUS_OK)
	{
		return report_fail("get call count");
	}
	if (calls != 5U)
	{
		return report_fail("call count");
	}
	if (fake_i2c_get_call(&fake, 1U, &call) != FW_STATUS_OK)
	{
		return report_fail("get configure call");
	}
	if ((call.op != 1U) || !call.config_valid ||
		(call.config.clock_hz != 100000U))
	{
		return report_fail("configure call record");
	}
	if (fake_i2c_get_call(&fake, 2U, &call) != FW_STATUS_OK)
	{
		return report_fail("get write call");
	}
	if ((call.op != 2U) || (call.address7 != 0x3CU) || !call.tx_present ||
		(call.tx_length != sizeof(tx)) || (call.timeout_ms != 25U))
	{
		return report_fail("write call record");
	}
	if (fake_i2c_get_call(&fake, 3U, &call) != FW_STATUS_OK)
	{
		return report_fail("get read call");
	}
	if ((call.op != 3U) || !call.rx_present ||
		(call.rx_capacity != sizeof(rx)) || (call.timeout_ms != 30U))
	{
		return report_fail("read call record");
	}
	if (fake_i2c_get_call(&fake, 4U, &call) != FW_STATUS_OK)
	{
		return report_fail("get write_read call");
	}
	if ((call.op != 4U) || (call.tx_length != 1U) ||
		(call.rx_capacity != 2U) || (call.timeout_ms != FW_WAIT_FOREVER))
	{
		return report_fail("write_read call record");
	}

	return 0;
}

static int test_timeout_partial_counts(void)
{
	fake_i2c_t fake;
	HAL_I2C_Handle_t handle;
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_init");
	}
	if (fake_i2c_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_get_handle");
	}

	if (fake_i2c_set_status(&fake, 2U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("set write timeout");
	}
	fake.write_count = 2U;
	st = HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U))
	{
		return report_fail("write timeout count");
	}

	if (fake_i2c_set_status(&fake, 3U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("set read timeout");
	}
	fake.read_count = 1U;
	count = 0xDEADU;
	st = HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 1U) || (rx[0] != 0xA5U) ||
		(rx[1] != 0U))
	{
		return report_fail("read timeout count");
	}

	if (fake_i2c_set_status(&fake, 4U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("set write_read timeout");
	}
	fake.write_read_count = 0U;
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 2U, 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 0U))
	{
		return report_fail("write_read timeout zero");
	}
	fake.write_read_count = 2U;
	count = 0xDEADU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 2U, 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U) || (rx[0] != 0xA5U) ||
		(rx[1] != 0xA5U))
	{
		return report_fail("write_read timeout partial");
	}

	if (fake_i2c_set_status(&fake, 2U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("set write error");
	}
	count = 0xBEEFU;
	st = HAL_I2C_Write(&handle, 0x3CU, tx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xBEEFU))
	{
		return report_fail("write error unchanged count");
	}

	if (fake_i2c_set_status(&fake, 3U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("set read error");
	}
	count = 0xBEEFU;
	st = HAL_I2C_Read(&handle, 0x3CU, rx, sizeof(rx), 5U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xBEEFU))
	{
		return report_fail("read error unchanged count");
	}

	if (fake_i2c_set_status(&fake, 4U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("set write_read error");
	}
	count = 0xBEEFU;
	st = HAL_I2C_WriteRead(&handle, 0x3CU, tx, 1U, rx, 2U, 5U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xBEEFU))
	{
		return report_fail("write_read error unchanged count");
	}

	return 0;
}

static int test_status_propagation_and_address_limits(void)
{
	fake_i2c_t fake;
	HAL_I2C_Handle_t handle;
	uint8_t byte = 0U;
	size_t count = 0U;
	FW_Status_t st;

	if (fake_i2c_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_init");
	}
	if (fake_i2c_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_i2c_get_handle");
	}

	if (fake_i2c_set_status(&fake, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return report_fail("set init busy");
	}
	st = HAL_I2C_Init(&handle);
	if (st != FW_STATUS_BUSY)
	{
		return report_fail("init propagate busy");
	}

	if (fake_i2c_set_status(&fake, 1U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("set configure error");
	}
	st = HAL_I2C_Configure(&handle, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null still invalid");
	}

	/* Address bounds: 0x00 and 0x7F are valid; 0x80 is rejected. */
	if (fake_i2c_set_status(&fake, 2U, FW_STATUS_OK) != FW_STATUS_OK)
	{
		return report_fail("set write ok");
	}
	st = HAL_I2C_Write(&handle, 0x00U, &byte, 1U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 1U))
	{
		return report_fail("write address 0");
	}
	st = HAL_I2C_Write(&handle, 0x7FU, &byte, 1U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 1U))
	{
		return report_fail("write address 0x7f");
	}

	return 0;
}

int main(void)
{
	int result;

	result = test_dispatch_validation();
	if (result != 0)
	{
		return 10 + result;
	}
	result = test_invalid_handle_missing_ops();
	if (result != 0)
	{
		return 20 + result;
	}
	result = test_not_supported_null_op_fn();
	if (result != 0)
	{
		return 30 + result;
	}
	result = test_forwarding_and_counts();
	if (result != 0)
	{
		return 40 + result;
	}
	result = test_timeout_partial_counts();
	if (result != 0)
	{
		return 50 + result;
	}
	result = test_status_propagation_and_address_limits();
	if (result != 0)
	{
		return 60 + result;
	}

	return 0;
}
