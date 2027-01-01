/**
 * @file    fake_hal_i2c.h
 * @brief   Fake I2C ops table for host unit and contract tests.
 * @ingroup tests_unit
 *
 * Records every call made through the ops table so tests can assert on
 * init/configure/write/read/write_read invocations, address/config/length/
 * timeout arguments, and statuses returned. Supports configurable per-op
 * statuses, partial counts for timeout tests, receive fill bytes, and NULL op
 * entries to exercise FW_STATUS_NOT_SUPPORTED from the dispatch layer.
 */

#ifndef FAKE_HAL_I2C_H
#define FAKE_HAL_I2C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hal/hal_i2c.h"
#include "common/common_status.h"

/*
 * Maximum number of recorded calls per fake instance.
 */
#define FAKE_I2C_MAX_CALLS		64U

/*
 * @fake_i2c_call_t
 * One recorded call: op type plus configuration/transfer arguments.
 */
typedef struct
{
	uint8_t op; /**< 0=init, 1=configure, 2=write, 3=read, 4=write_read. */
	HAL_I2C_Config_t	config; /**< Valid only for configure calls. */
	bool config_valid; /**< true when config was provided. */
	uint8_t address7; /**< 7-bit slave address argument. */
	bool tx_present; /**< true when a tx buffer pointer was non-NULL. */
	bool rx_present; /**< true when an rx buffer pointer was non-NULL. */
	size_t tx_length; /**< Write byte count. */
	size_t rx_capacity; /**< Read byte count/capacity. */
	uint32_t timeout_ms; /**< Timeout argument. */
} fake_i2c_call_t;

/*
 * @fake_i2c_t
 * Fake I2C instance: ops table, handle, call log, configurable statuses, and
 * transfer counts.
 */
typedef struct
{
	HAL_I2C_Handle_t	handle; /**< Handle wrapping this fake's ops. */
	HAL_I2C_Ops_t ops; /**< Function-pointer ops table. */

	fake_i2c_call_t	calls[FAKE_I2C_MAX_CALLS];
	uint32_t		call_count;

	/* Per-op configurable return statuses (FW_STATUS_OK by default). */
	FW_Status_t	init_status;
	FW_Status_t	configure_status;
	FW_Status_t	write_status;
	FW_Status_t	read_status;
	FW_Status_t	write_read_status;

	/* Counts reported on OK or TIMEOUT. */
	size_t	write_count;
	size_t	read_count;
	size_t	write_read_count;
	uint8_t	fill_byte; /**< Byte written into receive buffers. */
} fake_i2c_t;

/**
 * @brief Initialize a fake I2C instance to a known state.
 *
 * All per-op statuses default to FW_STATUS_OK; all five ops are non-NULL; the
 * call log and counts are cleared; receive fill byte defaults to 0xA5.
 *
 * @param[out] fake Fake instance to initialize; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_i2c_init(fake_i2c_t *fake);

/**
 * @brief Reset the call log, statuses, counts, and op pointers to defaults.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_i2c_reset(fake_i2c_t *fake);

/**
 * @brief Set the return status for one op.
 *
 * @param[in,out] fake   Fake instance; must not be NULL.
 * @param[in]     op     Op index (0=init, 1=configure, 2=write, 3=read,
 *                       4=write_read).
 * @param[in]     status Status to return from that op.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_i2c_set_status(fake_i2c_t *fake, uint8_t op,
								FW_Status_t status);

/**
 * @brief Make one op's function pointer NULL so dispatch returns
 * FW_STATUS_NOT_SUPPORTED.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 * @param[in]     op   Op index (0=init, 1=configure, 2=write, 3=read,
 *                     4=write_read).
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_i2c_set_null_op(fake_i2c_t *fake, uint8_t op);

/**
 * @brief Get the handle wrapping this fake's ops table.
 *
 * @param[in]  fake   Fake instance; must not be NULL.
 * @param[out] handle Filled with the fake's handle.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p handle is NULL.
 */
FW_Status_t fake_i2c_get_handle(const fake_i2c_t *fake,
								HAL_I2C_Handle_t *handle);

/**
 * @brief Get the number of recorded calls.
 *
 * @param[in]  fake  Fake instance; must not be NULL.
 * @param[out] count Filled with the call count.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p count is NULL.
 */
FW_Status_t fake_i2c_get_call_count(const fake_i2c_t *fake, uint32_t *count);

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
FW_Status_t fake_i2c_get_call(const fake_i2c_t *fake, uint32_t index,
								fake_i2c_call_t *call);

#endif /* FAKE_HAL_I2C_H */
