/**
 * @file    hal_i2c.h
 * @brief   Portable I2C HAL contract: ops table, handle, config, dispatch.
 * @ingroup hal_i2c
 *
 * Defines the MCU-agnostic synchronous I2C master contract that every platform
 * backend must implement. The contract uses a function-pointer ops table plus
 * an { ops, context } handle so backends can be swapped (including by
 * host-test fakes) without changing callers. The backend context identifies
 * one I2C instance; callers create one handle per instance.
 *
 * M5-D exposes synchronous master-only 7-bit operations: init, configure,
 * write, read, and write_read. Supported bus speeds are Standard 100 kHz,
 * Fast 200 kHz, and Fast 400 kHz; clock_hz is the maximum requested SCL and
 * the backend selects the highest supported speed at or below it. Every
 * waiting operation takes an explicit timeout_ms following the framework
 * convention:
 * - 0: attempt/check without waiting;
 * - FW_WAIT_FOREVER: wait indefinitely;
 * - any other value: wrap-safe finite deadline in milliseconds covering the
 *   whole operation.
 *
 * All operations are Main/Task context only, may block up to their timeout
 * when configured to wait, and are not ISR-safe or reentrant. One operation
 * may be outstanding per handle; concurrent calls, ISR calls, or sharing an
 * instance between this polled HAL and interrupt/DMA/slave driver APIs are not
 * supported.
 *
 * Board pin muxing (SCL/SDA alternate function, open-drain) and external
 * pull-ups are board wiring configured outside this HAL before configure.
 *
 * Framework code includes only common headers; no vendor types appear here.
 */

#ifndef HAL_I2C_H
#define HAL_I2C_H

#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"

/*
 * @HAL_I2C_ROLE_T
 * Bus role. M5-D supports master only; additional values may be appended by a
 * later contract revision.
 */
typedef enum
{
	HAL_I2C_ROLE_MASTER	= 0 /**< I2C master. */
} HAL_I2C_Role_t;

/*
 * @HAL_I2C_ADDRESSING_T
 * Slave address width on the bus. M5-D supports 7-bit addressing only.
 */
typedef enum
{
	HAL_I2C_ADDRESSING_7BIT	= 0 /**< Seven-bit slave addresses (0x00..0x7F). */
} HAL_I2C_Addressing_t;

/*
 * @HAL_I2C_CONFIG_T
 * Explicit portable I2C configuration passed to HAL_I2C_Configure().
 * clock_hz is the maximum requested SCL frequency in Hz; the backend selects
 * the highest supported speed at or below it among 100 kHz, 200 kHz, and
 * 400 kHz. A request below 100 kHz or otherwise unrepresentable is rejected.
 * Board pin muxing (open-drain SCL/SDA with external pull-ups) must already be
 * configured before HAL_I2C_Configure() is called.
 */
typedef struct
{
	uint32_t clock_hz; /**< Maximum requested SCL in Hz; must be non-zero. */
	HAL_I2C_Role_t role; /**< Master (M5-D only). */
	HAL_I2C_Addressing_t addressing; /**< 7-bit addressing (M5-D only). */
	uint8_t reserved[2]; /**< Explicit alignment padding; callers zero-initialize. */
} HAL_I2C_Config_t;

/* Forward declaration for dispatch helper signatures; the struct is defined after the ops table. */
typedef struct HAL_I2C_Handle_t HAL_I2C_Handle_t;

/*
 * @HAL_I2C_OPS_T
 * Function-pointer ops table exported as a const by each backend.
 *
 * init:
 *   Task context. Initializes the backend instance. Active re-init returns
 *   FW_STATUS_BUSY without changing hardware state. A failed init rolls back
 *   and may be retried. No timeout parameter.
 *
 * configure:
 *   Task context. Requires an initialized handle. Programs the I2C instance
 *   from config and enables it. Board pin muxing and external pull-ups must
 *   already be configured before this call. Invalid or unsupported
 *   configurations return FW_STATUS_INVALID_PARAM or
 *   FW_STATUS_NOT_SUPPORTED. Pre-apply validation failures (invalid or
 *   unsupported configuration, unrepresentable or too-low clock, a busy
 *   handle, or a busy bus) leave the current configuration state unchanged: a
 *   previously active configuration stays active and untouched, while an
 *   unconfigured instance stays unconfigured. An apply-stage failure disables
 *   the peripheral and leaves it unconfigured and safe to reconfigure.
 *
 * write:
 *   Task context only; blocking up to timeout_ms. Generates START, sends the
 *   7-bit slave address with the write bit, transmits length bytes from data,
 *   generates STOP, and waits for transaction completion. length == 0 still
 *   requires an initialized, configured, non-busy handle, performs no bus
 *   access or timeout wait, and succeeds with *transferred == 0 (data may be
 *   NULL). On
 *   FW_STATUS_OK, *transferred == length. On FW_STATUS_TIMEOUT, *transferred
 *   holds the number of bytes accepted into the transmit path (possibly 0 or
 *   all length bytes if only final STOP completion was not confirmed); callers
 *   must not blindly resend accepted bytes. On other errors, *transferred is
 *   left unchanged and bytes already on the wire are unspecified. A NACK or
 *   bus/protocol error completes with FW_STATUS_ERROR.
 *
 * read:
 *   Task context only; blocking up to timeout_ms. Generates START, sends the
 *   7-bit slave address with the read bit, receives capacity bytes into data
 *   (NACK and STOP on the final byte), and waits for transaction completion.
 *   capacity == 0 still requires an initialized, configured, non-busy handle,
 *   performs no bus access or timeout wait, and succeeds with *received == 0
 *   (data may be NULL). On FW_STATUS_OK, *received == capacity. On
 *   FW_STATUS_TIMEOUT, *received holds the number of bytes stored (possibly
 *   0); callers must discard partial data on timeout. On other errors,
 *   *received is left unchanged and data buffer contents are unspecified. A
 *   NACK or bus/protocol error completes with FW_STATUS_ERROR.
 *
 * write_read:
 *   Task context only; blocking up to timeout_ms. Performs one combined
 *   transaction: START, slave address with write bit, tx_length bytes from
 *   tx_data, repeated START, slave address with read bit, rx_capacity bytes
 *   into rx_data (NACK and STOP on the final byte), and waits for transaction
 *   completion. Both tx_length and rx_capacity must be greater than 0 and
 *   their buffers non-NULL (for example a register address write followed by
 *   a read). On FW_STATUS_OK, *received == rx_capacity. On FW_STATUS_TIMEOUT,
 *   *received holds the number of receive bytes stored (0 when the timeout
 *   happened during the write phase or before any receive byte); callers must
 *   discard partial data. On other errors, *received is left unchanged and
 *   partial rx_data contents are unspecified.
 *
 * Timeout/error covenant for write/read/write_read:
 *   Pre-start failures (invalid parameters, missing ops, uninitialized or
 *   unconfigured handle, busy handle or bus, or finite timeout with no active
 *   platform timebase) leave hardware and configuration untouched. Finite
 *   timeouts require an active platform timebase and return FW_STATUS_ERROR
 *   before bus access if unavailable. timeout_ms == 0 performs one non-blocking
 *   pre-start check (including bus-free); because a complete I2C transaction
 *   requires waiting on hardware events, a ready bus returns FW_STATUS_TIMEOUT
 *   with count 0 without generating START, leaving the configuration active.
 *   Once a transaction has started
 *   (START generated), any FW_STATUS_TIMEOUT or any error (NACK/address error,
 *   bus error, overrun, or a mid-transfer time-source failure) makes a
 *   best-effort error-clear/STOP recovery and leaves the instance
 *   unconfigured; the caller must call HAL_I2C_Configure() successfully
 *   before another transfer. Once the bus is busy before START, the call
 *   returns FW_STATUS_BUSY without starting a transaction.
 */
typedef struct
{
	FW_Status_t (*init)(void	*context);
	FW_Status_t (*configure)(void *context,
								const HAL_I2C_Config_t	*config);
	FW_Status_t (*write)(void *context,
							uint8_t address7,
							const uint8_t *data,
							size_t length,
							uint32_t timeout_ms,
							size_t	*transferred);
	FW_Status_t (*read)(void *context,
						uint8_t address7,
						uint8_t *data,
						size_t capacity,
						uint32_t timeout_ms,
						size_t	*received);
	FW_Status_t (*write_read)(void *context,
								uint8_t address7,
								const uint8_t *tx_data,
								size_t tx_length,
								uint8_t *rx_data,
								size_t rx_capacity,
								uint32_t timeout_ms,
								size_t	*received);
} HAL_I2C_Ops_t;

/*
 * @HAL_I2C_HANDLE_T
 * { ops, context } handle. The composition root binds ops and a caller-owned
 * backend context; binding never changes after initialization.
 */
struct HAL_I2C_Handle_t
{
	const HAL_I2C_Ops_t *ops;
	void *context;
};

/**
 * @brief Initialize an I2C handle's backend instance.
 *
 * Task context only; non-reentrant; does not block on hardware.
 *
 * @param[in,out] handle I2C handle; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle or its ops table is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the init op is NULL.
 * @retval FW_STATUS_BUSY if the instance is already initialized.
 * @retval Backend status otherwise; a failed init leaves the instance inactive
 *         and safe to retry.
 */
static inline FW_Status_t HAL_I2C_Init(HAL_I2C_Handle_t *handle)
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
 * @brief Configure and enable an I2C master instance.
 *
 * Task context only; non-reentrant; does not wait on the bus. Board pin muxing
 * and external pull-ups must be configured before this call.
 *
 * @param[in,out] handle I2C handle; must not be NULL.
 * @param[in]     config Portable I2C configuration; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, or @p config is
 *         NULL, or the configuration contains an invalid/unrepresentable value;
 *         the current configuration state stays unchanged.
 * @retval FW_STATUS_NOT_SUPPORTED if the configure op is NULL or the backend
 *         does not support the requested configuration; the current
 *         configuration state stays unchanged.
 * @retval FW_STATUS_BUSY if a transfer is in progress or the bus is busy; the
 *         current configuration state stays unchanged (a previously active
 *         configuration stays active; an unconfigured instance stays
 *         unconfigured).
 * @retval FW_STATUS_ERROR if the instance is not initialized. If applying an
 *         otherwise valid configuration fails, the peripheral is left disabled
 *         and unconfigured, safe to reconfigure.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_I2C_Configure(HAL_I2C_Handle_t *handle,
												const HAL_I2C_Config_t *config)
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
 * @brief Write bytes synchronously as one I2C master transaction.
 *
 * Main/Task context only; non-reentrant; may block up to @p timeout_ms (or
 * indefinitely with FW_WAIT_FOREVER). Not ISR-safe and not cancelable.
 *
 * @param[in,out] handle       I2C handle; must not be NULL.
 * @param[in]     address7     7-bit slave address (0x00..0x7F).
 * @param[in]     data         Bytes to transmit; may be NULL only when
 *                             @p length is 0.
 * @param[in]     length       Number of bytes to transmit; 0 is a no-op.
 * @param[in]     timeout_ms   Timeout convention: 0 = one non-blocking attempt,
 *                             FW_WAIT_FOREVER = wait indefinitely, finite =
 *                             wrap-safe total millisecond deadline.
 * @param[out]    transferred  Actual bytes accepted; must not be NULL. Written
 *                             on FW_STATUS_OK and FW_STATUS_TIMEOUT; left
 *                             unchanged on other statuses.
 *
 * @return FW_STATUS_OK when all bytes were transmitted and STOP completed.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table,
 *         @p transferred is NULL, @p address7 is above 0x7F, or @p data is NULL
 *         with non-zero @p length.
 * @retval FW_STATUS_NOT_SUPPORTED if the write op is NULL.
 * @retval FW_STATUS_TIMEOUT if the transaction did not complete before the
 *         timeout; @p *transferred holds the bytes accepted (possibly 0, or
 *         all @p length bytes if only final completion was not confirmed).
 * @retval FW_STATUS_BUSY if the backend instance or bus is busy before START.
 * @retval FW_STATUS_ERROR if the instance is uninitialized/unconfigured, a
 *         NACK or bus/protocol error occurs, or the time source fails; after
 *         any timeout or error once START has been generated the instance is
 *         left unconfigured requiring HAL_I2C_Configure() before reuse.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_I2C_Write(HAL_I2C_Handle_t *handle,
										uint8_t address7,
										const uint8_t *data,
										size_t length,
										uint32_t timeout_ms,
										size_t *transferred)
{
	if ((handle == NULL) || (handle->ops == NULL) || (transferred == NULL) ||
		(address7 > 0x7FU) || ((data == NULL) && (length > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->write == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->write(handle->context, address7, data, length,
								timeout_ms, transferred);
}

/**
 * @brief Read bytes synchronously as one I2C master transaction.
 *
 * Main/Task context only; non-reentrant; may block up to @p timeout_ms (or
 * indefinitely with FW_WAIT_FOREVER). Not ISR-safe and not cancelable.
 *
 * @param[in,out] handle     I2C handle; must not be NULL.
 * @param[in]     address7   7-bit slave address (0x00..0x7F).
 * @param[out]    data       Destination buffer; may be NULL only when
 *                           @p capacity is 0.
 * @param[in]     capacity   Number of bytes to receive; 0 is a no-op.
 * @param[in]     timeout_ms Timeout convention: 0 = one non-blocking attempt,
 *                           FW_WAIT_FOREVER = wait indefinitely, finite =
 *                           wrap-safe total millisecond deadline.
 * @param[out]    received   Actual bytes stored; must not be NULL. Written on
 *                           FW_STATUS_OK and FW_STATUS_TIMEOUT; left unchanged
 *                           on other statuses.
 *
 * @return FW_STATUS_OK when all @p capacity bytes were received and STOP
 *         completed.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table,
 *         @p received is NULL, @p address7 is above 0x7F, or @p data is NULL
 *         with non-zero @p capacity.
 * @retval FW_STATUS_NOT_SUPPORTED if the read op is NULL.
 * @retval FW_STATUS_TIMEOUT if fewer than @p capacity bytes were received
 *         before the timeout; @p *received holds the bytes stored (possibly 0).
 * @retval FW_STATUS_BUSY if the backend instance or bus is busy before START.
 * @retval FW_STATUS_ERROR if the instance is uninitialized/unconfigured, a
 *         NACK or bus/protocol error occurs, or the time source fails; after
 *         any timeout or error once START has been generated the instance is
 *         left unconfigured requiring HAL_I2C_Configure() before reuse.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_I2C_Read(HAL_I2C_Handle_t *handle,
										uint8_t address7,
										uint8_t *data,
										size_t capacity,
										uint32_t timeout_ms,
										size_t *received)
{
	if ((handle == NULL) || (handle->ops == NULL) || (received == NULL) ||
		(address7 > 0x7FU) || ((data == NULL) && (capacity > 0U)))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->read == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->read(handle->context, address7, data, capacity,
								timeout_ms, received);
}

/**
 * @brief Write bytes then read bytes in one repeated-START I2C transaction.
 *
 * Main/Task context only; non-reentrant; may block up to @p timeout_ms (or
 * indefinitely with FW_WAIT_FOREVER). Not ISR-safe and not cancelable. Both
 * segments are required to be non-empty.
 *
 * @param[in,out] handle       I2C handle; must not be NULL.
 * @param[in]     address7     7-bit slave address (0x00..0x7F).
 * @param[in]     tx_data      Bytes to transmit before repeated START; must
 *                             not be NULL.
 * @param[in]     tx_length    Number of transmit bytes; must be greater than 0.
 * @param[out]    rx_data      Destination buffer; must not be NULL.
 * @param[in]     rx_capacity  Number of receive bytes; must be greater than 0.
 * @param[in]     timeout_ms   Timeout convention: 0 = one non-blocking attempt,
 *                             FW_WAIT_FOREVER = wait indefinitely, finite =
 *                             wrap-safe total millisecond deadline.
 * @param[out]    received     Actual receive bytes stored; must not be NULL.
 *                             Written on FW_STATUS_OK and FW_STATUS_TIMEOUT;
 *                             left unchanged on other statuses.
 *
 * @return FW_STATUS_OK when the write and read segments completed and STOP
 *         completed.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table,
 *         @p tx_data, @p rx_data, or @p received is NULL, @p address7 is above
 *         0x7F, @p tx_length is 0, or @p rx_capacity is 0.
 * @retval FW_STATUS_NOT_SUPPORTED if the write_read op is NULL.
 * @retval FW_STATUS_TIMEOUT if the transaction did not complete before the
 *         timeout; @p *received holds the receive bytes stored (0 if the
 *         timeout happened before or during the write segment).
 * @retval FW_STATUS_BUSY if the backend instance or bus is busy before START.
 * @retval FW_STATUS_ERROR if the instance is uninitialized/unconfigured, a
 *         NACK or bus/protocol error occurs, or the time source fails; after
 *         any timeout or error once START has been generated the instance is
 *         left unconfigured requiring HAL_I2C_Configure() before reuse.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_I2C_WriteRead(HAL_I2C_Handle_t *handle,
											uint8_t address7,
											const uint8_t *tx_data,
											size_t tx_length,
											uint8_t *rx_data,
											size_t rx_capacity,
											uint32_t timeout_ms,
											size_t *received)
{
	if ((handle == NULL) || (handle->ops == NULL) || (tx_data == NULL) ||
		(rx_data == NULL) || (received == NULL) || (address7 > 0x7FU) ||
		(tx_length == 0U) || (rx_capacity == 0U))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->write_read == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->write_read(handle->context, address7, tx_data,
									tx_length, rx_data, rx_capacity, timeout_ms,
									received);
}

#endif /* HAL_I2C_H */
