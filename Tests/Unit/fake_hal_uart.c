/**
 * @file    fake_hal_uart.c
 * @brief   Fake UART ops table implementation for host tests.
 * @ingroup tests_unit
 */

#include "fake_hal_uart.h"

#include <stddef.h>
#include <string.h>

/*
 * @fake_uart_dispatch_init
 */
static FW_Status_t fake_uart_dispatch_init(void *context)
{
	fake_uart_t *fake = (fake_uart_t *)context;
	fake_uart_call_t *call;

	if ((fake == NULL) || (fake->call_count >= FAKE_UART_MAX_CALLS))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = &fake->calls[fake->call_count++];
	memset(call, 0, sizeof(*call));
	call->op = 0U;

	return fake->init_status;
}

/*
 * @fake_uart_dispatch_configure
 */
static FW_Status_t fake_uart_dispatch_configure(void *context,
												const HAL_UART_Config_t *config)
{
	fake_uart_t *fake = (fake_uart_t *)context;
	fake_uart_call_t *call;

	if ((fake == NULL) || (config == NULL) ||
		(fake->call_count >= FAKE_UART_MAX_CALLS))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = &fake->calls[fake->call_count++];
	memset(call, 0, sizeof(*call));
	call->op = 1U;
	call->config = *config;
	call->config_valid = true;

	return fake->configure_status;
}

/*
 * @fake_uart_dispatch_write
 */
static FW_Status_t fake_uart_dispatch_write(void *context,
											const uint8_t *data,
											size_t length,
											uint32_t timeout_ms,
											size_t *transferred)
{
	fake_uart_t *fake = (fake_uart_t *)context;
	fake_uart_call_t *call;

	if ((fake == NULL) || (transferred == NULL) ||
		((data == NULL) && (length > 0U)) ||
		(fake->call_count >= FAKE_UART_MAX_CALLS))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = &fake->calls[fake->call_count++];
	memset(call, 0, sizeof(*call));
	call->op = 2U;
	call->length = length;
	call->timeout_ms = timeout_ms;

	if (fake->write_status == FW_STATUS_OK)
	{
		*transferred = length;
	}
	else if (fake->write_status == FW_STATUS_TIMEOUT)
	{
		*transferred = (fake->write_transferred > length) ?
			length : fake->write_transferred;
	}

	return fake->write_status;
}

/*
 * @fake_uart_dispatch_read
 */
static FW_Status_t fake_uart_dispatch_read(void *context,
											uint8_t *data,
											size_t capacity,
											uint32_t timeout_ms,
											size_t *received)
{
	fake_uart_t *fake = (fake_uart_t *)context;
	fake_uart_call_t *call;
	size_t count;
	size_t i;

	if ((fake == NULL) || (received == NULL) ||
		((data == NULL) && (capacity > 0U)) ||
		(fake->call_count >= FAKE_UART_MAX_CALLS))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = &fake->calls[fake->call_count++];
	memset(call, 0, sizeof(*call));
	call->op = 3U;
	call->length = capacity;
	call->timeout_ms = timeout_ms;

	if (fake->read_status == FW_STATUS_OK)
	{
		count = capacity;
	}
	else if (fake->read_status == FW_STATUS_TIMEOUT)
	{
		count = (fake->read_received > capacity) ?
			capacity : fake->read_received;
	}
	else
	{
		count = 0U;
	}

	if ((count > 0U) && (data != NULL))
	{
		for (i = 0U; i < count; i++)
		{
			data[i] = fake->read_fill_byte;
		}
	}

	if ((fake->read_status == FW_STATUS_OK) ||
		(fake->read_status == FW_STATUS_TIMEOUT))
	{
		*received = count;
	}

	return fake->read_status;
}

/*
 * fake_uart_init
 */
FW_Status_t fake_uart_init(fake_uart_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	memset(fake, 0, sizeof(*fake));
	fake->handle.ops = &fake->ops;
	fake->handle.context = fake;
	fake->read_fill_byte = 0xA5U;

	return fake_uart_reset(fake);
}

/*
 * fake_uart_reset
 */
FW_Status_t fake_uart_reset(fake_uart_t *fake)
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
	fake->write_transferred = 0U;
	fake->read_received = 0U;
	fake->read_fill_byte = 0xA5U;
	fake->ops.init = fake_uart_dispatch_init;
	fake->ops.configure = fake_uart_dispatch_configure;
	fake->ops.write = fake_uart_dispatch_write;
	fake->ops.read = fake_uart_dispatch_read;

	return FW_STATUS_OK;
}

/*
 * fake_uart_set_status
 */
FW_Status_t fake_uart_set_status(fake_uart_t *fake, uint8_t op,
									FW_Status_t status)
{
	if ((fake == NULL) || (op > 3U))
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
		default:
			break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_uart_set_null_op
 */
FW_Status_t fake_uart_set_null_op(fake_uart_t *fake, uint8_t op)
{
	if ((fake == NULL) || (op > 3U))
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
		default:
			break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_uart_get_handle
 */
FW_Status_t fake_uart_get_handle(const fake_uart_t *fake,
									HAL_UART_Handle_t *handle)
{
	if ((fake == NULL) || (handle == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*handle = fake->handle;
	return FW_STATUS_OK;
}

/*
 * fake_uart_get_call_count
 */
FW_Status_t fake_uart_get_call_count(const fake_uart_t *fake, uint32_t *count)
{
	if ((fake == NULL) || (count == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*count = fake->call_count;
	return FW_STATUS_OK;
}

/*
 * fake_uart_get_call
 */
FW_Status_t fake_uart_get_call(const fake_uart_t *fake, uint32_t index,
								fake_uart_call_t *call)
{
	if ((fake == NULL) || (call == NULL) || (index >= fake->call_count))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*call = fake->calls[index];
	return FW_STATUS_OK;
}
