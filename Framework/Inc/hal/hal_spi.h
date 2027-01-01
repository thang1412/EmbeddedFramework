/**
 * @file    hal_spi.h
 * @brief   Portable SPI HAL contract: ops table, handle, config, dispatch.
 * @ingroup hal_spi
 *
 * Defines the MCU-agnostic synchronous SPI master contract that every
 * platform backend must implement. The contract uses a function-pointer ops
 * table plus an { ops, context } handle so backends can be swapped (including
 * by host-test fakes) without changing callers. The backend context identifies
 * one SPI instance; callers create one handle per instance.
 *
 * M5-C exposes synchronous operations only: init, configure, and transfer.
 * Each transfer exchanges full-duplex frames; chip-select (CS/NSS) is owned by
 * the caller/BSP through GPIO and is never toggled by this HAL. Every waiting
 * operation takes an explicit timeout_ms following the framework convention:
 * - 0: attempt/check once without waiting (non-blocking);
 * - FW_WAIT_FOREVER: wait indefinitely;
 * - any other value: wrap-safe finite deadline in milliseconds.
 *
 * All operations are Main/Task context only, may block up to their timeout
 * when configured to wait, and are not ISR-safe or reentrant. One operation
 * may be outstanding per handle; concurrent calls, ISR calls, or sharing an
 * instance between polled and interrupt/DMA/CRC/TI driver APIs are not
 * supported.
 *
 * Framework code includes only common headers; no vendor types appear here.
 */

#ifndef HAL_SPI_H
#define HAL_SPI_H

#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"

/*
 * @HAL_SPI_ROLE_T
 * Device role. M5-C supports master only; additional values may be appended
 * by a later contract revision.
 */
typedef enum
{
	HAL_SPI_ROLE_MASTER	= 0 /**< SPI master. */
} HAL_SPI_Role_t;

/*
 * @HAL_SPI_DATA_BITS_T
 * Frame width. M5-C supports 8-bit frames only.
 */
typedef enum
{
	HAL_SPI_DATA_BITS_8	= 0 /**< Eight bits per frame. */
} HAL_SPI_DataBits_t;

/*
 * @HAL_SPI_BIT_ORDER_T
 * Bit shift order. M5-C supports MSB-first only.
 */
typedef enum
{
	HAL_SPI_BIT_ORDER_MSB_FIRST	= 0 /**< Most significant bit first. */
} HAL_SPI_BitOrder_t;

/*
 * @HAL_SPI_CLOCK_POLARITY_T
 * Serial clock idle level.
 */
typedef enum
{
	HAL_SPI_CPOL_LOW	= 0, /**< Clock idles low. */
	HAL_SPI_CPOL_HIGH	= 1 /**< Clock idles high. */
} HAL_SPI_ClockPolarity_t;

/*
 * @HAL_SPI_CLOCK_PHASE_T
 * Serial clock sampling edge.
 */
typedef enum
{
	HAL_SPI_CPHA_FIRST_EDGE		= 0, /**< Sample on first clock edge. */
	HAL_SPI_CPHA_SECOND_EDGE	= 1 /**< Sample on second clock edge. */
} HAL_SPI_ClockPhase_t;

/*
 * @HAL_SPI_CONFIG_T
 * Explicit portable SPI configuration passed to HAL_SPI_Configure().
 * clock_hz is the maximum requested serial clock frequency in Hz; the
 * backend selects the highest supported SCLK at or below it. Software
 * chip-select GPIO and peripheral pin muxing must already be configured
 * before HAL_SPI_Configure() is called.
 */
typedef struct
{
	uint32_t clock_hz; /**< Maximum requested SCLK in Hz; must be non-zero. */
	HAL_SPI_Role_t role; /**< Master (M5-C only). */
	HAL_SPI_DataBits_t data_bits; /**< Eight bits per frame (M5-C only). */
	HAL_SPI_BitOrder_t bit_order; /**< MSB-first (M5-C only). */
	HAL_SPI_ClockPolarity_t	cpol; /**< Clock idle low/high. */
	HAL_SPI_ClockPhase_t	cpha; /**< First/second-edge sampling. */
	uint8_t reserved[3]; /**< Explicit alignment padding; callers zero-initialize. */
} HAL_SPI_Config_t;

/* Forward declaration for the dispatch helper signatures; the struct is defined after the ops table. */
typedef struct HAL_SPI_Handle_t HAL_SPI_Handle_t;

/*
 * @HAL_SPI_OPS_T
 * Function-pointer ops table exported as a const by each backend.
 *
 * init:
 *   Task context. Initializes the backend instance. Active re-init returns
 *   FW_STATUS_BUSY without changing hardware state. A failed init rolls back
 *   and may be retried. No timeout parameter.
 *
 * configure:
 *   Task context. Requires an initialized handle. Programs the SPI instance
 *   from config and enables it. Board pin muxing and software chip-select
 *   GPIO setup must already be configured (for example through HAL_GPIO using
 *   BSP-provided pins) before this call; the HAL never toggles chip-select.
 *   Invalid or unsupported configurations return FW_STATUS_INVALID_PARAM or
 *   FW_STATUS_NOT_SUPPORTED. Pre-apply validation failures (invalid or
 *   unsupported configuration, unrepresentable clock, or a busy handle)
 *   leave any previous successful configuration active and untouched. An
 *   apply-stage failure disables the peripheral and leaves it unconfigured
 *   and safe to reconfigure.
 *
 * transfer:
 *   Task context only; blocking up to timeout_ms. Exchanges length bytes as
 *   full-duplex SPI frames in order. If tx_data is non-NULL its bytes are
 *   transmitted; if tx_data is NULL each frame clocks dummy 0xFF. If
 *   rx_data is non-NULL each received byte is stored in order; if rx_data is
 *   NULL received bytes are discarded (still drained from hardware). For
 *   length > 0 at least one of tx_data/rx_data must be non-NULL; for
 *   length == 0 both may be NULL and the operation succeeds with
 *   *transferred == 0. On FW_STATUS_OK all frames were exchanged and the
 *   wire completed (*transferred == length). On FW_STATUS_TIMEOUT,
 *   *transferred holds the number of bytes fully exchanged (possibly 0, or
 *   all length bytes if only final wire completion was not confirmed). On
 *   other errors, *transferred is left unchanged and any partial rx_data
 *   contents must be discarded. After any FW_STATUS_TIMEOUT from a non-zero
 *   length transfer, or any error after frame exchange begins (including
 *   overrun or a mid-transfer time-source failure), the backend leaves the
 *   instance unconfigured because an in-flight frame may remain in hardware;
 *   the caller must call HAL_SPI_Configure() successfully before another
 *   transfer. timeout_ms == 0 makes one non-blocking attempt;
 *   FW_WAIT_FOREVER waits indefinitely; finite values use wrap-safe elapsed
 *   milliseconds. Finite timeouts require an active platform timebase and
 *   return FW_STATUS_ERROR if it is unavailable.
 */
typedef struct
{
	FW_Status_t (*init)(void	*context);
	FW_Status_t (*configure)(void *context,
							const HAL_SPI_Config_t	*config);
	FW_Status_t (*transfer)(void *context,
							const uint8_t *tx_data,
							uint8_t *rx_data,
							size_t length,
							uint32_t timeout_ms,
							size_t	*transferred);
} HAL_SPI_Ops_t;

/*
 * @HAL_SPI_HANDLE_T
 * { ops, context } handle. The composition root binds ops and a caller-owned
 * backend context; binding never changes after initialization.
 */
struct HAL_SPI_Handle_t
{
	const HAL_SPI_Ops_t *ops;
	void *context;
};

/**
 * @brief Initialize an SPI handle's backend instance.
 *
 * Task context only; non-reentrant; does not block on hardware.
 *
 * @param[in,out] handle SPI handle; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle or its ops table is NULL.
 * @retval FW_STATUS_NOT_SUPPORTED if the init op is NULL.
 * @retval FW_STATUS_BUSY if the instance is already initialized.
 * @retval Backend status otherwise; a failed init leaves the instance inactive
 *         and safe to retry.
 */
static inline FW_Status_t HAL_SPI_Init(HAL_SPI_Handle_t *handle)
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
 * @brief Configure and enable an SPI instance.
 *
 * Task context only; non-reentrant; does not wait on the wire. Board pin
 * muxing and chip-select GPIO setup must be configured before this call.
 *
 * @param[in,out] handle SPI handle; must not be NULL.
 * @param[in]     config Portable SPI configuration; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, or @p config is
 *         NULL, or the configuration contains an invalid/unrepresentable value;
 *         any previous configuration stays active.
 * @retval FW_STATUS_NOT_SUPPORTED if the configure op is NULL or the backend
 *         does not support the requested configuration; any previous
 *         configuration stays active.
 * @retval FW_STATUS_BUSY if a transfer is in progress or the bus is busy; any
 *         previous configuration stays active.
 * @retval FW_STATUS_ERROR if the instance is not initialized. If applying an
 *         otherwise valid configuration fails, the peripheral is left disabled
 *         and unconfigured, safe to reconfigure.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_SPI_Configure(HAL_SPI_Handle_t *handle,
											const HAL_SPI_Config_t *config)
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
 * @brief Exchange full-duplex SPI bytes synchronously with an explicit timeout.
 *
 * Main/Task context only; non-reentrant; may block up to @p timeout_ms (or
 * indefinitely with FW_WAIT_FOREVER). Not ISR-safe and not cancelable.
 * Chip-select is controlled by the caller/BSP around the call.
 *
 * @param[in,out] handle       SPI handle; must not be NULL.
 * @param[in]     tx_data      Bytes to transmit; NULL clocks dummy 0xFF bytes.
 * @param[out]    rx_data      Receives received bytes; NULL discards them.
 * @param[in]     length       Number of bytes/frames to exchange.
 * @param[in]     timeout_ms   Timeout convention: 0 = one non-blocking
 *                             attempt, FW_WAIT_FOREVER = wait indefinitely,
 *                             finite = wrap-safe millisecond deadline.
 * @param[out]    transferred  Actual bytes exchanged; must not be NULL.
 *                             Written on FW_STATUS_OK and FW_STATUS_TIMEOUT;
 *                             left unchanged on other statuses.
 *
 * @return FW_STATUS_OK when all frames were exchanged and the wire completed.
 * @retval FW_STATUS_INVALID_PARAM if @p handle, its ops table, @p transferred,
 *         a non-zero-length @p tx_data and @p rx_data pair that are both NULL,
 *         or other invalid arguments.
 * @retval FW_STATUS_NOT_SUPPORTED if the transfer op is NULL.
 * @retval FW_STATUS_TIMEOUT if the transfer did not complete before the
 *         timeout; @p *transferred holds the bytes fully exchanged (possibly
 *         0, or all @p length bytes if only final wire completion was not
 *         confirmed).
 * @retval FW_STATUS_BUSY if the backend instance is busy.
 * @retval FW_STATUS_ERROR if the instance is uninitialized/unconfigured, an
 *         overrun/hardware error occurs, or the time source fails; partial
 *         @p rx_data contents must be discarded and @p *transferred is
 *         unchanged. A timeout or an error after exchange begins leaves the
 *         instance unconfigured requiring HAL_SPI_Configure() before reuse.
 * @retval Backend status otherwise.
 */
static inline FW_Status_t HAL_SPI_Transfer(HAL_SPI_Handle_t *handle,
											const uint8_t *tx_data,
											uint8_t *rx_data,
											size_t length,
											uint32_t timeout_ms,
											size_t *transferred)
{
	if ((handle == NULL) || (handle->ops == NULL) || (transferred == NULL) ||
		((length > 0U) && (tx_data == NULL) && (rx_data == NULL)))
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if (handle->ops->transfer == NULL)
	{
		return FW_STATUS_NOT_SUPPORTED;
	}

	return handle->ops->transfer(handle->context, tx_data, rx_data, length,
									timeout_ms, transferred);
}

#endif /* HAL_SPI_H */
