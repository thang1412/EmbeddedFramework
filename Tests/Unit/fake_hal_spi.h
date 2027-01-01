/**
 * @file    fake_hal_spi.h
 * @brief   Fake SPI ops table for host unit and contract tests.
 * @ingroup tests_unit
 *
 * Records every call made through the ops table so tests can assert on
 * init/configure/transfer invocations, configuration/timeout/length
 * arguments, and statuses returned. Supports configurable per-op statuses,
 * partial transfer counts for timeout tests, buffer presence recording, and
 * NULL op entries to exercise FW_STATUS_NOT_SUPPORTED from the dispatch layer.
 */

#ifndef FAKE_HAL_SPI_H
#define FAKE_HAL_SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hal/hal_spi.h"
#include "common/common_status.h"

/*
 * Maximum number of recorded calls per fake instance.
 */
#define FAKE_SPI_MAX_CALLS		64U

/*
 * @fake_spi_call_t
 * One recorded call: the op type, configuration, and transfer arguments.
 */
typedef struct
{
	uint8_t op; /**< 0=init, 1=configure, 2=transfer. */
	HAL_SPI_Config_t	config; /**< Valid only for configure calls. */
	bool config_valid; /**< true when config was provided. */
	bool tx_present; /**< true when tx_data was non-NULL. */
	bool rx_present; /**< true when rx_data was non-NULL. */
	size_t length; /**< Requested byte count for transfer. */
	uint32_t timeout_ms; /**< Timeout argument for transfer. */
} fake_spi_call_t;

/*
 * @fake_spi_t
 * Fake SPI instance: ops table, handle, call log, configurable statuses and
 * transfer count.
 */
typedef struct
{
	HAL_SPI_Handle_t	handle; /**< Handle wrapping this fake's ops. */
	HAL_SPI_Ops_t ops; /**< Function-pointer ops table. */

	fake_spi_call_t	calls[FAKE_SPI_MAX_CALLS];
	uint32_t		call_count;

	/* Per-op configurable return statuses (FW_STATUS_OK by default). */
	FW_Status_t	init_status;
	FW_Status_t	configure_status;
	FW_Status_t	transfer_status;

	/* Count reported by transfer on OK or TIMEOUT. */
	size_t	transfer_count;
	uint8_t	transfer_fill_byte;
	uint8_t	transfer_dummy_fill_byte;
} fake_spi_t;

/**
 * @brief Initialize a fake SPI instance to a known state.
 *
 * All per-op statuses default to FW_STATUS_OK; all three ops are non-NULL; the
 * call log is cleared; transfer_count is 0.
 *
 * @param[out] fake Fake instance to initialize; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_spi_init(fake_spi_t *fake);

/**
 * @brief Reset the call log, statuses, counts, and op pointers to defaults.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_spi_reset(fake_spi_t *fake);

/**
 * @brief Set the return status for one op.
 *
 * @param[in,out] fake   Fake instance; must not be NULL.
 * @param[in]     op     Op index (0=init, 1=configure, 2=transfer).
 * @param[in]     status Status to return from that op.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_spi_set_status(fake_spi_t *fake, uint8_t op,
								FW_Status_t status);

/**
 * @brief Make one op's function pointer NULL so dispatch returns
 * FW_STATUS_NOT_SUPPORTED.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 * @param[in]     op   Op index (0=init, 1=configure, 2=transfer).
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_spi_set_null_op(fake_spi_t *fake, uint8_t op);

/**
 * @brief Get the handle wrapping this fake's ops table.
 *
 * @param[in]  fake   Fake instance; must not be NULL.
 * @param[out] handle Filled with the fake's handle.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p handle is NULL.
 */
FW_Status_t fake_spi_get_handle(const fake_spi_t *fake,
								HAL_SPI_Handle_t *handle);

/**
 * @brief Get the number of recorded calls.
 *
 * @param[in]  fake  Fake instance; must not be NULL.
 * @param[out] count Filled with the call count.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p count is NULL.
 */
FW_Status_t fake_spi_get_call_count(const fake_spi_t *fake, uint32_t *count);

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
FW_Status_t fake_spi_get_call(const fake_spi_t *fake, uint32_t index,
								fake_spi_call_t *call);

#endif /* FAKE_HAL_SPI_H */
