/**
 * @file    fake_hal_i2c.c
 * @brief   Fake I2C ops table implementation for host tests.
 * @ingroup tests_unit
 */

#include "fake_hal_i2c.h"

#include <stddef.h>
#include <string.h>

/* @brief Record one call header and return its storage, or NULL when full. */
static fake_i2c_call_t *fake_i2c_next_call(fake_i2c_t *fake, uint8_t op)
{
	fake_i2c_call_t *call;

	if ((fake == NULL) || (fake->call_count >= FAKE_I2C_MAX_CALLS))
	{
		return NULL;
	}

	call = &fake->calls[fake->call_count++];
	memset(call, 0, sizeof(*call));
	call->op = op;
	return call;
}

/*
 * @fake_i2c_dispatch_init
 */
static FW_Status_t fake_i2c_dispatch_init(void *context)
{
	fake_i2c_t *fake = (fake_i2c_t *)context;

	if (fake_i2c_next_call(fake, 0U) == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	return fake->init_status;
}

/*
 * @fake_i2c_dispatch_configure
 */
static FW_Status_t fake_i2c_dispatch_configure(void *context,
												const HAL_I2C_Config_t *config)
{
	fake_i2c_t *fake = (fake_i2c_t *)context;
	fake_i2c_call_t *call;

	if ((fake == NULL) || (config == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = fake_i2c_next_call(fake, 1U);
	if (call == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call->config = *config;
	call->config_valid = true;
	return fake->configure_status;
}

/*
 * @fake_i2c_dispatch_write
 */
static FW_Status_t fake_i2c_dispatch_write(void *context,
											uint8_t address7,
											const uint8_t *data,
											size_t length,
											uint32_t timeout_ms,
											size_t *transferred)
{
	fake_i2c_t *fake = (fake_i2c_t *)context;
	fake_i2c_call_t *call;
	size_t count;

	if ((fake == NULL) || (transferred == NULL) || (address7 > 0x7FU) ||
		((data == NULL) && (length > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = fake_i2c_next_call(fake, 2U);
	if (call == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	call->address7 = address7;
	call->tx_present = (data != NULL);
	call->tx_length = length;
	call->timeout_ms = timeout_ms;

	if (fake->write_status == FW_STATUS_OK)
	{
		count = length;
	}
	else if (fake->write_status == FW_STATUS_TIMEOUT)
	{
		count = (fake->write_count > length) ? length : fake->write_count;
	}
	else
	{
		return fake->write_status;
	}

	*transferred = count;
	return fake->write_status;
}

/*
 * @fake_i2c_dispatch_read
 */
static FW_Status_t fake_i2c_dispatch_read(void *context,
											uint8_t address7,
											uint8_t *data,
											size_t capacity,
											uint32_t timeout_ms,
											size_t *received)
{
	fake_i2c_t *fake = (fake_i2c_t *)context;
	fake_i2c_call_t *call;
	size_t count;
	size_t i;

	if ((fake == NULL) || (received == NULL) || (address7 > 0x7FU) ||
		((data == NULL) && (capacity > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = fake_i2c_next_call(fake, 3U);
	if (call == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	call->address7 = address7;
	call->rx_present = (data != NULL);
	call->rx_capacity = capacity;
	call->timeout_ms = timeout_ms;

	if (fake->read_status == FW_STATUS_OK)
	{
		count = capacity;
	}
	else if (fake->read_status == FW_STATUS_TIMEOUT)
	{
		count = (fake->read_count > capacity) ? capacity : fake->read_count;
	}
	else
	{
		return fake->read_status;
	}

	if ((count > 0U) && (data != NULL))
	{
		for (i = 0U; i < count; i++)
		{
			data[i] = fake->fill_byte;
		}
	}
	*received = count;
	return fake->read_status;
}

/*
 * @fake_i2c_dispatch_write_read
 */
static FW_Status_t fake_i2c_dispatch_write_read(void *context,
												uint8_t address7,
												const uint8_t *tx_data,
												size_t tx_length,
												uint8_t *rx_data,
												size_t rx_capacity,
												uint32_t timeout_ms,
												size_t *received)
{
	fake_i2c_t *fake = (fake_i2c_t *)context;
	fake_i2c_call_t *call;
	size_t count;
	size_t i;

	if ((fake == NULL) || (tx_data == NULL) || (rx_data == NULL) ||
		(received == NULL) || (address7 > 0x7FU) ||
		(tx_length == 0U) || (rx_capacity == 0U))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = fake_i2c_next_call(fake, 4U);
	if (call == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}
	call->address7 = address7;
	call->tx_present = true;
	call->rx_present = true;
	call->tx_length = tx_length;
	call->rx_capacity = rx_capacity;
	call->timeout_ms = timeout_ms;

	if (fake->write_read_status == FW_STATUS_OK)
	{
		count = rx_capacity;
	}
	else if (fake->write_read_status == FW_STATUS_TIMEOUT)
	{
		count = (fake->write_read_count > rx_capacity) ?
			rx_capacity : fake->write_read_count;
	}
	else
	{
		return fake->write_read_status;
	}

	if (count > 0U)
	{
		for (i = 0U; i < count; i++)
		{
			rx_data[i] = fake->fill_byte;
		}
	}
	*received = count;
	return fake->write_read_status;
}

/*
 * fake_i2c_init
 */
FW_Status_t fake_i2c_init(fake_i2c_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	memset(fake, 0, sizeof(*fake));
	fake->handle.ops = &fake->ops;
	fake->handle.context = fake;
	fake->fill_byte = 0xA5U;

	return fake_i2c_reset(fake);
}

/*
 * fake_i2c_reset
 */
FW_Status_t fake_i2c_reset(fake_i2c_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake->call_count = 0U;
	fake->init_status = FW_STATUS_OK;
	fake->configure_status = FW_STATUS_OK;
	fake->write_status = FW_STATUS_OK;
	fake->read_status = FW_STATUS_OK;
	fake->write_read_status = FW_STATUS_OK;
	fake->write_count = 0U;
	fake->read_count = 0U;
	fake->write_read_count = 0U;
	fake->fill_byte = 0xA5U;
	fake->ops.init = fake_i2c_dispatch_init;
	fake->ops.configure = fake_i2c_dispatch_configure;
	fake->ops.write = fake_i2c_dispatch_write;
	fake->ops.read = fake_i2c_dispatch_read;
	fake->ops.write_read = fake_i2c_dispatch_write_read;

	return FW_STATUS_OK;
}

/*
 * fake_i2c_set_status
 */
FW_Status_t fake_i2c_set_status(fake_i2c_t *fake, uint8_t op,
								FW_Status_t status)
{
	if ((fake == NULL) || (op > 4U))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	switch (op)
	{
		case 0U:
			fake->init_status = status;
			break;
		case 1U:
			fake->configure_status = status;
			break;
		case 2U:
			fake->write_status = status;
			break;
		case 3U:
			fake->read_status = status;
			break;
		case 4U:
			fake->write_read_status = status;
			break;
		default:
			break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_i2c_set_null_op
 */
FW_Status_t fake_i2c_set_null_op(fake_i2c_t *fake, uint8_t op)
{
	if ((fake == NULL) || (op > 4U))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	switch (op)
	{
		case 0U:
			fake->ops.init = NULL;
			break;
		case 1U:
			fake->ops.configure = NULL;
			break;
		case 2U:
			fake->ops.write = NULL;
			break;
		case 3U:
			fake->ops.read = NULL;
			break;
		case 4U:
			fake->ops.write_read = NULL;
			break;
		default:
			break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_i2c_get_handle
 */
FW_Status_t fake_i2c_get_handle(const fake_i2c_t *fake,
								HAL_I2C_Handle_t *handle)
{
	if ((fake == NULL) || (handle == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*handle = fake->handle;
	return FW_STATUS_OK;
}

/*
 * fake_i2c_get_call_count
 */
FW_Status_t fake_i2c_get_call_count(const fake_i2c_t *fake, uint32_t *count)
{
	if ((fake == NULL) || (count == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*count = fake->call_count;
	return FW_STATUS_OK;
}

/*
 * fake_i2c_get_call
 */
FW_Status_t fake_i2c_get_call(const fake_i2c_t *fake, uint32_t index,
								fake_i2c_call_t *call)
{
	if ((fake == NULL) || (call == NULL) || (index >= fake->call_count))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*call = fake->calls[index];
	return FW_STATUS_OK;
}
