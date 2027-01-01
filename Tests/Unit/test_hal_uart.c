/**
 * @file    test_hal_uart.c
 * @brief   Host unit tests for the portable UART HAL contract.
 * @ingroup tests_unit
 *
 * Exercises the inline dispatch helpers in hal_uart.h against a fake UART
 * ops table: validation, NOT_SUPPORTED for missing ops, configure/write/read
 * forwarding, output-only-on-expected-status behavior, timeout/count rules,
 * and status propagation.
 */

#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"
#include "common/common_time.h"
#include "hal/hal_uart.h"

#include "fake_hal_uart.h"

static int report_fail(const char *what)
{
	(void)what;
	return 1;
}

static HAL_UART_Config_t make_config(void)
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

static int test_dispatch_validation(void)
{
	fake_uart_t fake;
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = make_config();
	uint8_t data[4] = { 1U, 2U, 3U, 4U };
	size_t count = 0U;
	FW_Status_t st;

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_init");
	}
	if (fake_uart_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_get_handle");
	}

	st = HAL_UART_Init(NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null handle");
	}

	st = HAL_UART_Configure(NULL, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null handle");
	}
	st = HAL_UART_Configure(&handle, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null config");
	}

	st = HAL_UART_Write(NULL, data, sizeof(data), 10U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null handle");
	}
	st = HAL_UART_Write(&handle, data, sizeof(data), 10U, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null transferred");
	}
	st = HAL_UART_Write(&handle, NULL, 1U, 10U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null data non-zero length");
	}

	st = HAL_UART_Read(NULL, data, sizeof(data), 10U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null handle");
	}
	st = HAL_UART_Read(&handle, data, sizeof(data), 10U, NULL);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null received");
	}
	st = HAL_UART_Read(&handle, NULL, 1U, 10U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null data non-zero capacity");
	}

	return 0;
}

static int test_invalid_handle_missing_ops(void)
{
	HAL_UART_Handle_t handle = { NULL, NULL };
	HAL_UART_Config_t config = make_config();
	uint8_t data[2] = { 0U, 0U };
	size_t count = 0U;
	FW_Status_t st;

	st = HAL_UART_Init(&handle);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("init null ops");
	}
	st = HAL_UART_Configure(&handle, &config);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("configure null ops");
	}
	st = HAL_UART_Write(&handle, data, sizeof(data), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("write null ops");
	}
	st = HAL_UART_Read(&handle, data, sizeof(data), 0U, &count);
	if (st != FW_STATUS_INVALID_PARAM)
	{
		return report_fail("read null ops");
	}

	return 0;
}

static int test_not_supported_null_op_fn(void)
{
	fake_uart_t fake;
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = make_config();
	uint8_t data[2] = { 0U, 0U };
	size_t count = 0U;
	FW_Status_t st;
	uint8_t op;

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_init");
	}
	if (fake_uart_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_get_handle");
	}

	for (op = 0U; op <= 3U; op++)
	{
		if (fake_uart_set_null_op(&fake, op) != FW_STATUS_OK)
		{
			return report_fail("fake_uart_set_null_op");
		}

		switch (op)
		{
			case 0U:
				st = HAL_UART_Init(&handle);
				break;
			case 1U:
				st = HAL_UART_Configure(&handle, &config);
				break;
			case 2U:
				st = HAL_UART_Write(&handle, data, sizeof(data), 0U, &count);
				break;
			case 3U:
				st = HAL_UART_Read(&handle, data, sizeof(data), 0U, &count);
				break;
			default:
				st = FW_STATUS_OK;
				break;
		}

		if (st != FW_STATUS_NOT_SUPPORTED)
		{
			return report_fail("null op fn");
		}

		if (fake_uart_reset(&fake) != FW_STATUS_OK)
		{
			return report_fail("fake_uart_reset");
		}
	}

	return 0;
}

static int test_forwarding_and_counts(void)
{
	fake_uart_t fake;
	HAL_UART_Handle_t handle;
	HAL_UART_Config_t config = make_config();
	uint8_t tx[3] = { 0x11U, 0x22U, 0x33U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0xDEADU;
	uint32_t calls = 0U;
	fake_uart_call_t call;
	FW_Status_t st;

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_init");
	}
	if (fake_uart_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_get_handle");
	}

	st = HAL_UART_Init(&handle);
	if (st != FW_STATUS_OK)
	{
		return report_fail("init ok");
	}
	st = HAL_UART_Configure(&handle, &config);
	if (st != FW_STATUS_OK)
	{
		return report_fail("configure ok");
	}
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 25U, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(tx)))
	{
		return report_fail("write ok");
	}
	count = 0xDEADU;
	fake.read_fill_byte = 0x5AU;
	st = HAL_UART_Read(&handle, rx, sizeof(rx), FW_WAIT_FOREVER, &count);
	if ((st != FW_STATUS_OK) || (count != sizeof(rx)))
	{
		return report_fail("read ok");
	}
	if ((rx[0] != 0x5AU) || (rx[1] != 0x5AU) ||
		(rx[2] != 0x5AU) || (rx[3] != 0x5AU))
	{
		return report_fail("read fill");
	}

	if (fake_uart_get_call_count(&fake, &calls) != FW_STATUS_OK)
	{
		return report_fail("get call count");
	}
	if (calls != 4U)
	{
		return report_fail("call count");
	}
	if (fake_uart_get_call(&fake, 1U, &call) != FW_STATUS_OK)
	{
		return report_fail("get configure call");
	}
	if ((call.op != 1U) || !call.config_valid ||
		(call.config.baud_rate != 115200U) ||
		(call.config.mode != HAL_UART_MODE_TX_RX))
	{
		return report_fail("configure call record");
	}
	if (fake_uart_get_call(&fake, 2U, &call) != FW_STATUS_OK)
	{
		return report_fail("get write call");
	}
	if ((call.op != 2U) || (call.length != sizeof(tx)) ||
		(call.timeout_ms != 25U))
	{
		return report_fail("write call record");
	}
	if (fake_uart_get_call(&fake, 3U, &call) != FW_STATUS_OK)
	{
		return report_fail("get read call");
	}
	if ((call.op != 3U) || (call.length != sizeof(rx)) ||
		(call.timeout_ms != FW_WAIT_FOREVER))
	{
		return report_fail("read call record");
	}

	return 0;
}

static int test_timeout_partial_counts(void)
{
	fake_uart_t fake;
	HAL_UART_Handle_t handle;
	uint8_t tx[4] = { 1U, 2U, 3U, 4U };
	uint8_t rx[4] = { 0U, 0U, 0U, 0U };
	size_t count = 0xDEADU;
	FW_Status_t st;

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_init");
	}
	if (fake_uart_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_get_handle");
	}

	/* Write TIMEOUT reports partial count. */
	if (fake_uart_set_status(&fake, 2U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("set write timeout");
	}
	fake.write_transferred = 2U;
	st = HAL_UART_Write(&handle, tx, sizeof(tx), 5U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U))
	{
		return report_fail("write timeout count");
	}

	/* Read TIMEOUT reports partial count and fills only that many bytes. */
	if (fake_uart_set_status(&fake, 3U, FW_STATUS_TIMEOUT) != FW_STATUS_OK)
	{
		return report_fail("set read timeout");
	}
	fake.read_received = 2U;
	fake.read_fill_byte = 0x7EU;
	count = 0xDEADU;
	st = HAL_UART_Read(&handle, rx, sizeof(rx), 0U, &count);
	if ((st != FW_STATUS_TIMEOUT) || (count != 2U))
	{
		return report_fail("read timeout count");
	}
	if ((rx[0] != 0x7EU) || (rx[1] != 0x7EU) || (rx[2] != 0U) || (rx[3] != 0U))
	{
		return report_fail("read timeout fill");
	}

	return 0;
}

static int test_output_unchanged_on_error(void)
{
	fake_uart_t fake;
	HAL_UART_Handle_t handle;
	uint8_t buf[2] = { 0U, 0U };
	size_t count = 0xBEEFU;
	FW_Status_t st;

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_init");
	}
	if (fake_uart_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_get_handle");
	}

	if (fake_uart_set_status(&fake, 2U, FW_STATUS_ERROR) != FW_STATUS_OK)
	{
		return report_fail("set write error");
	}
	st = HAL_UART_Write(&handle, buf, sizeof(buf), 1U, &count);
	if ((st != FW_STATUS_ERROR) || (count != 0xBEEFU))
	{
		return report_fail("write error leaves count");
	}

	if (fake_uart_set_status(&fake, 3U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return report_fail("set read busy");
	}
	st = HAL_UART_Read(&handle, buf, sizeof(buf), 1U, &count);
	if ((st != FW_STATUS_BUSY) || (count != 0xBEEFU))
	{
		return report_fail("read busy leaves count");
	}

	return 0;
}

static int test_zero_length_and_status_propagation(void)
{
	fake_uart_t fake;
	HAL_UART_Handle_t handle;
	size_t count = 0xDEADU;
	FW_Status_t st;

	if (fake_uart_init(&fake) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_init");
	}
	if (fake_uart_get_handle(&fake, &handle) != FW_STATUS_OK)
	{
		return report_fail("fake_uart_get_handle");
	}

	st = HAL_UART_Write(&handle, NULL, 0U, 0U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U))
	{
		return report_fail("zero write");
	}

	count = 0xDEADU;
	st = HAL_UART_Read(&handle, NULL, 0U, 5U, &count);
	if ((st != FW_STATUS_OK) || (count != 0U))
	{
		return report_fail("zero read");
	}

	if (fake_uart_set_status(&fake, 0U, FW_STATUS_BUSY) != FW_STATUS_OK)
	{
		return report_fail("set init busy");
	}
	st = HAL_UART_Init(&handle);
	if (st != FW_STATUS_BUSY)
	{
		return report_fail("init propagate busy");
	}

	if (fake_uart_set_status(&fake, 1U, FW_STATUS_NOT_SUPPORTED) != FW_STATUS_OK)
	{
		return report_fail("set configure unsupported");
	}
	st = HAL_UART_Configure(&handle, &(HAL_UART_Config_t){
		.baud_rate = 9600U,
		.mode = HAL_UART_MODE_RX,
		.data_bits = HAL_UART_DATA_BITS_8,
		.parity = HAL_UART_PARITY_EVEN,
		.stop_bits = HAL_UART_STOP_BITS_2,
		.flow_control = HAL_UART_FLOW_CONTROL_NONE,
	});
	if (st != FW_STATUS_NOT_SUPPORTED)
	{
		return report_fail("configure propagate not supported");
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
	if (test_output_unchanged_on_error() != 0)
	{
		return 6;
	}
	if (test_zero_length_and_status_propagation() != 0)
	{
		return 7;
	}

	return 0;
}
