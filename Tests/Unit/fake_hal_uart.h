/**
 * @file    fake_hal_uart.h
 * @brief   Fake UART ops table for host unit and contract tests.
 * @ingroup tests_unit
 *
 * Records every call made through the ops table so tests can assert on
 * init/configure/write/read invocations, configuration/timeout/count
 * arguments, and statuses returned. Supports configurable per-op statuses,
 * partial write/read counts for timeout tests, and NULL op entries to exercise
 * FW_STATUS_NOT_SUPPORTED from the dispatch layer.
 */

#ifndef FAKE_HAL_UART_H
#define FAKE_HAL_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hal/hal_uart.h"
#include "common/common_status.h"

/*
 * Maximum number of recorded calls per fake instance.
 */
#define FAKE_UART_MAX_CALLS		64U

/*
 * @fake_uart_call_t
 * One recorded call: the op type, configuration, transfer length/timeout, and
 * partial count reported by write/read when configured.
 */
typedef struct
{
	uint8_t op; /**< 0=init, 1=configure, 2=write, 3=read. */
	HAL_UART_Config_t	config; /**< Valid only for configure calls. */
	bool config_valid; /**< true when config was provided. */
	size_t length; /**< Requested byte count for write/read. */
	uint32_t timeout_ms; /**< Timeout argument for write/read. */
} fake_uart_call_t;

/*
 * @fake_uart_t
 * Fake UART instance: ops table, handle, call log, configurable statuses and
 * transfer counts.
 */
typedef struct
{
	HAL_UART_Handle_t	handle; /**< Handle wrapping this fake's ops. */
	HAL_UART_Ops_t ops; /**< Function-pointer ops table. */

	fake_uart_call_t	calls[FAKE_UART_MAX_CALLS];
	uint32_t			call_count;

	/* Per-op configurable return statuses (FW_STATUS_OK by default). */
	FW_Status_t	init_status;
	FW_Status_t	configure_status;
	FW_Status_t	write_status;
	FW_Status_t	read_status;

	/* Counts reported by write/read on OK or TIMEOUT. */
	size_t	write_transferred;
	size_t	read_received;
	uint8_t	read_fill_byte;
} fake_uart_t;

/**
 * @brief Initialize a fake UART instance to a known state.
 *
 * All per-op statuses default to FW_STATUS_OK; all four ops are non-NULL; the
 * call log is cleared; write_transferred/read_received are 0.
 *
 * @param[out] fake Fake instance to initialize; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_uart_init(fake_uart_t *fake);

/**
 * @brief Reset the call log, statuses, counts, and op pointers to defaults.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_uart_reset(fake_uart_t *fake);

/**
 * @brief Set the return status for one op.
 *
 * @param[in,out] fake   Fake instance; must not be NULL.
 * @param[in]     op     Op index (0=init, 1=configure, 2=write, 3=read).
 * @param[in]     status Status to return from that op.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_uart_set_status(fake_uart_t *fake, uint8_t op,
									FW_Status_t status);

/**
 * @brief Make one op's function pointer NULL so dispatch returns
 * FW_STATUS_NOT_SUPPORTED.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 * @param[in]     op   Op index (0=init, 1=configure, 2=write, 3=read).
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_uart_set_null_op(fake_uart_t *fake, uint8_t op);

/**
 * @brief Get the handle wrapping this fake's ops table.
 *
 * @param[in]  fake   Fake instance; must not be NULL.
 * @param[out] handle Filled with the fake's handle.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p handle is NULL.
 */
FW_Status_t fake_uart_get_handle(const fake_uart_t *fake,
									HAL_UART_Handle_t *handle);

/**
 * @brief Get the number of recorded calls.
 *
 * @param[in]  fake  Fake instance; must not be NULL.
 * @param[out] count Filled with the call count.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p count is NULL.
 */
FW_Status_t fake_uart_get_call_count(const fake_uart_t *fake, uint32_t *count);

/**
 * @brief Get one recorded call by index.
 *
 * @param[in]  fake  Fake instance; must not be NULL.
 * @param[in]  index Call index (0-based, less than call count).
 * @param[out] call  Filled with the recorded call.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if arguments are NULL or index is out of range.
 */
FW_Status_t fake_uart_get_call(const fake_uart_t *fake, uint32_t index,
								fake_uart_call_t *call);

#endif /* FAKE_HAL_UART_H */
