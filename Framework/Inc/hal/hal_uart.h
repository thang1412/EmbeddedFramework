/**
 * @file    hal_uart.h
 * @brief   Portable UART HAL contract: ops table, handle, config, dispatch.
 * @ingroup hal_uart
 *
 * Defines the MCU-agnostic asynchronous serial (UART) interface that every
 * platform backend must implement. The contract uses a function-pointer ops
 * table plus an { ops, context } handle so backends can be swapped (including
 * by host-test fakes) without changing callers. The backend context identifies
 * one UART instance; callers create one handle per instance.
 *
 * M5-B exposes synchronous operations only: init, configure, write, and read.
 * Every waiting operation takes an explicit timeout_ms following the
 * framework convention:
 * - 0: attempt/check once without waiting (non-blocking);
 * - FW_WAIT_FOREVER: wait indefinitely;
 * - any other value: wrap-safe finite deadline in milliseconds.
 *
 * All operations are Main/Task context only, may block up to their timeout
 * when configured to wait, and are not ISR-safe or reentrant. One operation
 * may be outstanding per handle; concurrent calls, ISR calls, or sharing an
 * instance between polled and interrupt/DMA driver APIs are not supported.
 *
 * Framework code includes only common headers; no vendor types appear here.
 */

#ifndef HAL_UART_H
#define HAL_UART_H

#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"

/*
 * @HAL_UART_MODE_T
 * Which serial engines run once the peripheral is configured and enabled.
 */
typedef enum
{
	HAL_UART_MODE_RX	= 0, /**< Receiver only. */
	HAL_UART_MODE_TX	= 1, /**< Transmitter only. */
	HAL_UART_MODE_TX_RX	= 2 /**< Full duplex transmit and receive. */
} HAL_UART_Mode_t;

/*
 * @HAL_UART_DATA_BITS_T
 * Portable data-bit count. M5-B supports 8 data bits; additional values may
 * be appended by a later contract revision.
 */
typedef enum
{
	HAL_UART_DATA_BITS_8	= 0 /**< Eight data bits per frame. */
} HAL_UART_DataBits_t;

/*
 * @HAL_UART_PARITY_T
 * Parity bit selection. The data-bit count excludes the parity bit.
 */
typedef enum
{
	HAL_UART_PARITY_NONE	= 0, /**< No parity bit. */
	HAL_UART_PARITY_EVEN	= 1, /**< Even parity. */
	HAL_UART_PARITY_ODD		= 2 /**< Odd parity. */
} HAL_UART_Parity_t;

/*
 * @HAL_UART_STOP_BITS_T
 * Stop-bit selection.
 */
typedef enum
{
	HAL_UART_STOP_BITS_1	= 0, /**< One stop bit. */
	HAL_UART_STOP_BITS_2	= 1 /**< Two stop bits. */
} HAL_UART_StopBits_t;

/*
 * @HAL_UART_FLOW_CONTROL_T
 * Hardware flow-control selection. Flow-control pins, when used, are board
 * wiring owned by the BSP and must be configured before HAL_UART_Configure().
 */
typedef enum
{
	HAL_UART_FLOW_CONTROL_NONE		= 0, /**< No hardware flow control. */
	HAL_UART_FLOW_CONTROL_CTS		= 1, /**< CTS input gates transmission. */
	HAL_UART_FLOW_CONTROL_RTS		= 2, /**< RTS output indicates readiness. */
	HAL_UART_FLOW_CONTROL_CTS_RTS	= 3 /**< Both CTS and RTS enabled. */
} HAL_UART_FlowControl_t;

/*
 * @HAL_UART_CONFIG_T
 * Explicit portable UART configuration passed to HAL_UART_Configure().
 * baud_rate must be non-zero; the backend validates representability and may
 * return FW_STATUS_INVALID_PARAM or FW_STATUS_NOT_SUPPORTED for unsupported
 * combinations.
 */
typedef struct
{
	uint32_t baud_rate; /**< Baud rate in bits per second; must be non-zero. */
	HAL_UART_Mode_t mode; /**< RX, TX, or TX_RX. */
	HAL_UART_DataBits_t data_bits; /**< Data bits per frame (8 in M5-B). */
	HAL_UART_Parity_t parity; /**< None, even, or odd parity. */
	HAL_UART_StopBits_t stop_bits; /**< One or two stop bits. */
	HAL_UART_FlowControl_t	flow_control; /**< None, CTS, RTS, or CTS_RTS. */
	uint8_t reserved[3]; /**< Explicit alignment padding; callers zero-initialize. */
} HAL_UART_Config_t;

/* Forward declaration for the dispatch helper signatures; the struct is defined after the ops table. */
typedef struct HAL_UART_Handle_t HAL_UART_Handle_t;

/*
 * @HAL_UART_OPS_T
 * Function-pointer ops table exported as a const by each backend.
 *
 * init:
 *   Task context. Initializes the backend instance. Active re-init returns
 *   FW_STATUS_BUSY without changing hardware state. A failed init rolls back
 *   and may be retried. No timeout parameter.
 *
 * configure:
 *   Task context. Requires an initialized handle. Programs the UART instance
 *   from config and enables it. Board pin muxing must already be configured
 *   (for example through HAL_GPIO using BSP-provided pins) before this call.
 *   Invalid or unsupported configurations return FW_STATUS_INVALID_PARAM or
 *   FW_STATUS_NOT_SUPPORTED. Pre-apply validation failures (invalid or
 *   unsupported configuration, or a busy handle) leave any previous
 *   successful configuration active and untouched. Reconfiguration is allowed
 *   only when no transfer is active; an apply-stage failure disables the
 *   peripheral and leaves it unconfigured and safe to reconfigure.
 *
 * write:
 *   Task context only; blocking up to timeout_ms. Transmits up to length
 *   bytes from data in order and waits for the transfer to complete
 *   (including the final shift-register drain when applicable). On
 *   FW_STATUS_OK, *transferred == length. On FW_STATUS_TIMEOUT, *transferred
 *   holds the number of bytes accepted into the transmit path (which may
 *   include bytes still draining in hardware); callers must not blindly
 *   resend accepted bytes. On other errors, *transferred is left unchanged,
 *   and any bytes already accepted before the error have unspecified line
 *   completion. length == 0 succeeds with *transferred == 0 (data may be
 *   NULL). timeout_ms == 0 makes one non-blocking attempt; FW_WAIT_FOREVER
 *   waits indefinitely; finite values use wrap-safe elapsed milliseconds. If
 *   the configured mode has no transmitter, returns FW_STATUS_NOT_SUPPORTED.
 *
 * read:
 *   Task context only; blocking up to timeout_ms. Receives up to capacity
 *   bytes into data in order. On FW_STATUS_OK, *received == capacity. On
 *   FW_STATUS_TIMEOUT, zero or more bytes may have been received and *received
 *   holds the actual count stored. On other errors, *received is left
 *   unchanged and data buffer contents are unspecified (callers discard
 *   partial bytes on error). capacity == 0 succeeds with *received == 0
 *   (data may be NULL). timeout_ms follows the same 0/forever/finite
 *   convention as write. If the configured mode has no receiver, returns
 *   FW_STATUS_NOT_SUPPORTED.
 */
typedef struct
{
	FW_Status_t (*init)(void	*context);
	FW_Status_t (*configure)(void *context,
							const HAL_UART_Config_t	*config);
	FW_Status_t (*write)(void *context,
						const uint8_t *data,
						size_t length,
						uint32_t timeout_ms,
						size_t	*transferred);
	FW_Status_t (*read)(void *context,
						uint8_t *data,
						size_t capacity,
						uint32_t timeout_ms,
						size_t	*received);
} HAL_UART_Ops_t;

/*
 * @HAL_UART_HANDLE_T
 * { ops, context } handle. The composition root binds ops and a caller-owned
 * backend context; binding never changes after initialization.
 */
struct HAL_UART_Handle_t
{
	const HAL_UART_Ops_t *ops;
	void *context;
};

/**
 * @brief Initialize a UART handle's backend instance.
 *
 * Task context only; non-reentrant; does not block on hardware.
 *
 * @param[in,out] handle UART handle; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle or its ops table is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the init op is NULL.
 * @retval FW_STATUS_BUSY if the instance is already initialized.
 * @retval Backend status otherwise; a failed init leaves the instance inactive
 *         and safe to retry.
 */
static inline FW_Status_t HAL_UART_Init(HAL_UART_Handle_t *handle)
{
	if ((handle == NULL) || (handle->ops == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->init == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->init(handle->context);
}

/**
 * @brief Configure and enable a UART instance.
 *
 * Task context only; non-reentrant; does not wait on line activity. Board pin
 * muxing must be configured before this call.
 *
 * @param[in,out] handle UART handle; must not be NULL.
 * @param[in]     config Portable UART configuration; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, or @p config is
 *         NULL, or the configuration contains an invalid/unrepresentable value;
 *         any previous configuration stays active.
 * @retval FW_STATUS_NOT_SUPPORTED if the configure op is NULL or the backend
 *         does not support the requested configuration; any previous
 *         configuration stays active.
 * @retval FW_STATUS_BUSY if a transfer is in progress on the instance; any
 *         previous configuration stays active.
 * @retval FW_STATUS_ERROR if the instance is not initialized. If applying an
 *         otherwise valid configuration fails, the peripheral is left
 *         disabled and unconfigured, safe to reconfigure.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_UART_Configure(HAL_UART_Handle_t *handle,
												const HAL_UART_Config_t *config)
{
	if ((handle == NULL) || (handle->ops == NULL) || (config == NULL))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->configure == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->configure(handle->context, config);
}

/**
 * @brief Transmit bytes synchronously with an explicit timeout.
 *
 * Main/Task context only; non-reentrant; may block up to @p timeout_ms (or
 * indefinitely with FW_WAIT_FOREVER). Not ISR-safe and not cancelable.
 *
 * @param[in,out] handle       UART handle; must not be NULL.
 * @param[in]     data         Bytes to transmit; may be NULL only when
 *                             @p length is 0.
 * @param[in]     length       Number of bytes to transmit.
 * @param[in]     timeout_ms   Timeout convention: 0 = one non-blocking
 *                             attempt, FW_WAIT_FOREVER = wait indefinitely,
 *                             finite = wrap-safe millisecond deadline.
 * @param[out]    transferred  Actual bytes transferred; must not be NULL.
 *                             Written on FW_STATUS_OK and FW_STATUS_TIMEOUT;
 *                             left unchanged on other statuses.
 *
 * @return FW_STATUS_OK when all bytes were transmitted.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table,
 *         @p transferred, or a non-zero-length @p data buffer is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the write op is NULL or the configured
 *         mode has no transmitter.
 * @retval FW_STATUS_TIMEOUT if the transfer did not complete before the
 *         timeout; @p *transferred holds the bytes accepted into the transmit
 *         path (possibly 0, or all @p length bytes if only final completion
 *         was not confirmed).
 * @retval FW_STATUS_BUSY if the backend instance is busy.
 * @retval FW_STATUS_ERROR if the instance is uninitialized/unconfigured or a
 *         time source/hardware failure occurs.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_UART_Write(HAL_UART_Handle_t *handle,
											const uint8_t *data,
											size_t length,
											uint32_t timeout_ms,
											size_t *transferred)
{
	if ((handle == NULL) || (handle->ops == NULL) || (transferred == NULL) ||
		((data == NULL) && (length > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->write == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->write(handle->context, data, length, timeout_ms,
								transferred);
}

/**
 * @brief Receive bytes synchronously with an explicit timeout.
 *
 * Main/Task context only; non-reentrant; may block up to @p timeout_ms (or
 * indefinitely with FW_WAIT_FOREVER). Not ISR-safe and not cancelable.
 *
 * @param[in,out] handle     UART handle; must not be NULL.
 * @param[out]    data       Destination buffer; may be NULL only when
 *                           @p capacity is 0.
 * @param[in]     capacity   Number of bytes to receive.
 * @param[in]     timeout_ms Timeout convention: 0 = one non-blocking attempt,
 *                           FW_WAIT_FOREVER = wait indefinitely, finite =
 *                           wrap-safe millisecond deadline.
 * @param[out]    received   Actual bytes received; must not be NULL. Written on
 *                           FW_STATUS_OK and FW_STATUS_TIMEOUT; left unchanged
 *                           on other statuses.
 *
 * @return FW_STATUS_OK when all @p capacity bytes were received.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, @p received, or
 *         a non-zero-capacity @p data buffer is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the read op is NULL or the configured
 *         mode has no receiver.
 * @retval FW_STATUS_TIMEOUT if fewer than @p capacity bytes arrived before the
 *         timeout; @p *received holds the bytes stored (possibly 0).
 * @retval FW_STATUS_BUSY if the backend instance is busy.
 * @retval FW_STATUS_ERROR if the instance is uninitialized/unconfigured, a
 *         line/parity error or hardware failure occurs, or the time source
 *         fails; @p *received is unchanged and partial @p data contents must
 *         be discarded.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_UART_Read(HAL_UART_Handle_t *handle,
										uint8_t *data,
										size_t capacity,
										uint32_t timeout_ms,
										size_t *received)
{
	if ((handle == NULL) || (handle->ops == NULL) || (received == NULL) ||
		((data == NULL) && (capacity > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->read == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->read(handle->context, data, capacity, timeout_ms,
								received);
}

#endif /* HAL_UART_H */
