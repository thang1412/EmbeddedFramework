/**
 * @file    fake_hal_spi.c
 * @brief   Fake SPI ops table implementation for host tests.
 * @ingroup tests_unit
 */

#include "fake_hal_spi.h"

#include <stddef.h>
#include <string.h>

/*
 * @fake_spi_dispatch_init
 */
static FW_Status_t fake_spi_dispatch_init(void *context)
{
	fake_spi_t *fake = (fake_spi_t *)context;
	fake_spi_call_t *call;

	if ((fake == NULL) || (fake->call_count >= FAKE_SPI_MAX_CALLS))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = &fake->calls[fake->call_count++];
	memset(call, 0, sizeof(*call));
	call->op = 0U;

	return fake->init_status;
}

/*
 * @fake_spi_dispatch_configure
 */
static FW_Status_t fake_spi_dispatch_configure(void *context,
												const HAL_SPI_Config_t *config)
{
	fake_spi_t *fake = (fake_spi_t *)context;
	fake_spi_call_t *call;

	if ((fake == NULL) || (config == NULL) ||
		(fake->call_count >= FAKE_SPI_MAX_CALLS))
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
 * @fake_spi_dispatch_transfer
 */
static FW_Status_t fake_spi_dispatch_transfer(void *context,
												const uint8_t *tx_data,
												uint8_t *rx_data,
												size_t length,
												uint32_t timeout_ms,
												size_t *transferred)
{
	fake_spi_t *fake = (fake_spi_t *)context;
	fake_spi_call_t *call;
	size_t count;
	size_t i;

	if ((fake == NULL) || (transferred == NULL) ||
		((length > 0U) && (tx_data == NULL) && (rx_data == NULL)) ||
		(fake->call_count >= FAKE_SPI_MAX_CALLS))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	call = &fake->calls[fake->call_count++];
	memset(call, 0, sizeof(*call));
	call->op = 2U;
	call->tx_present = (tx_data != NULL);
	call->rx_present = (rx_data != NULL);
	call->length = length;
	call->timeout_ms = timeout_ms;

	if (fake->transfer_status == FW_STATUS_OK)
	{
		count = length;
	}
	else if (fake->transfer_status == FW_STATUS_TIMEOUT)
	{
		count = (fake->transfer_count > length) ?
			length : fake->transfer_count;
	}
	else
	{
		count = 0U;
	}

	if ((count > 0U) && (rx_data != NULL))
	{
		for (i = 0U; i < count; i++)
		{
			if (tx_data != NULL)
			{
				rx_data[i] = tx_data[i];
			}
			else
			{
				rx_data[i] = fake->transfer_dummy_fill_byte;
			}
		}
		if (fake->transfer_fill_byte != 0U)
		{
			for (i = 0U; i < count; i++)
			{
				rx_data[i] = fake->transfer_fill_byte;
			}
		}
	}

	if ((fake->transfer_status == FW_STATUS_OK) ||
		(fake->transfer_status == FW_STATUS_TIMEOUT))
	{
		*transferred = count;
	}

	return fake->transfer_status;
}

/*
 * fake_spi_init
 */
FW_Status_t fake_spi_init(fake_spi_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	memset(fake, 0, sizeof(*fake));
	fake->handle.ops = &fake->ops;
	fake->handle.context = fake;
	fake->transfer_fill_byte = 0x00U;
	fake->transfer_dummy_fill_byte = 0xA5U;

	return fake_spi_reset(fake);
}

/*
 * fake_spi_reset
 */
FW_Status_t fake_spi_reset(fake_spi_t *fake)
{
	if (fake == NULL)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	fake->call_count = 0U;
	fake->init_status = FW_STATUS_OK;
	fake->configure_status = FW_STATUS_OK;
	fake->transfer_status = FW_STATUS_OK;
	fake->transfer_count = 0U;
	fake->transfer_fill_byte = 0x00U;
	fake->transfer_dummy_fill_byte = 0xA5U;
	fake->ops.init = fake_spi_dispatch_init;
	fake->ops.configure = fake_spi_dispatch_configure;
	fake->ops.transfer = fake_spi_dispatch_transfer;

	return FW_STATUS_OK;
}

/*
 * fake_spi_set_status
 */
FW_Status_t fake_spi_set_status(fake_spi_t *fake, uint8_t op,
								FW_Status_t status)
{
	if ((fake == NULL) || (op > 2U))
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
			fake->transfer_status = status;
			break;
		default:
			break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_spi_set_null_op
 */
FW_Status_t fake_spi_set_null_op(fake_spi_t *fake, uint8_t op)
{
	if ((fake == NULL) || (op > 2U))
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
			fake->ops.transfer = NULL;
			break;
		default:
			break;
	}

	return FW_STATUS_OK;
}

/*
 * fake_spi_get_handle
 */
FW_Status_t fake_spi_get_handle(const fake_spi_t *fake,
								HAL_SPI_Handle_t *handle)
{
	if ((fake == NULL) || (handle == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*handle = fake->handle;
	return FW_STATUS_OK;
}

/*
 * fake_spi_get_call_count
 */
FW_Status_t fake_spi_get_call_count(const fake_spi_t *fake, uint32_t *count)
{
	if ((fake == NULL) || (count == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*count = fake->call_count;
	return FW_STATUS_OK;
}

/*
 * fake_spi_get_call
 */
FW_Status_t fake_spi_get_call(const fake_spi_t *fake, uint32_t index,
								fake_spi_call_t *call)
{
	if ((fake == NULL) || (call == NULL) || (index >= fake->call_count))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	*call = fake->calls[index];
	return FW_STATUS_OK;
}
