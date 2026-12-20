/**
 * @file    fake_hal_gpio.h
 * @brief   Fake GPIO ops table for host unit tests.
 * @ingroup tests_unit
 *
 * Records every call made through the ops table so tests can assert on
 * init/configure/write/read/toggle invocations, the pins and configs passed,
 * and the statuses returned. Supports per-op configurable statuses and NULL
 * op entries to exercise FW_STATUS_NOT_SUPPORTED from the dispatch layer.
 */

#ifndef FAKE_HAL_GPIO_H
#define FAKE_HAL_GPIO_H

#include "hal/hal_gpio.h"
#include "common/common_status.h"

/*
 * Maximum number of recorded calls per op.
 */
#define FAKE_GPIO_MAX_CALLS		64U

/*
 * @fake_gpio_call_t
 * One recorded call: the op type, pin identity, and config (for configure).
 */
typedef struct
{
	uint8_t op; /**< 0=init,1=configure,2=write,3=read,4=toggle */
	HAL_GPIO_Pin_t	pin;
	HAL_GPIO_Config_t config; /**< Valid only for configure calls. */
	bool config_valid; /**< true when config was provided. */
} fake_gpio_call_t;

/*
 * @fake_gpio_t
 * Fake GPIO instance: ops table, context, call log, configurable statuses.
 */
typedef struct
{
	HAL_GPIO_Handle_t handle; /**< Handle wrapping this fake's ops. */
	HAL_GPIO_Ops_t ops; /**< Function-pointer ops table. */

	fake_gpio_call_t	calls[FAKE_GPIO_MAX_CALLS];
	uint32_t			call_count;

	/* Per-op configurable return statuses (FW_STATUS_OK by default). */
	FW_Status_t	init_status;
	FW_Status_t	configure_status;
	FW_Status_t	write_status;
	FW_Status_t	read_status;
	FW_Status_t	toggle_status;

	/* Last read state reported to the caller. */
	HAL_GPIO_State_t	last_read_state;

	/* Last write state received from the caller. */
	HAL_GPIO_State_t	last_write_state;

	/* NULL op simulation: set an op function pointer to NULL to make the
	 * dispatch layer return FW_STATUS_NOT_SUPPORTED. */
} fake_gpio_t;

/**
 * @brief Initialize a fake GPIO instance to a known state.
 *
 * All per-op statuses default to FW_STATUS_OK; the call log is cleared;
 * all five ops are non-NULL.
 *
 * @param[out] fake Fake instance to initialize; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_gpio_init(fake_gpio_t *fake);

/**
 * @brief Reset the call log and per-op statuses to defaults.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL.
 */
FW_Status_t fake_gpio_reset(fake_gpio_t *fake);

/**
 * @brief Set the return status for one op.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 * @param[in]     op   Op index (0=init,1=configure,2=write,3=read,4=toggle).
 * @param[in]     status Status to return from that op.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_gpio_set_status(fake_gpio_t *fake, uint8_t op,
									FW_Status_t status);

/**
 * @brief Make one op's function pointer NULL so the dispatch layer returns
 * FW_STATUS_NOT_SUPPORTED.
 *
 * @param[in,out] fake Fake instance; must not be NULL.
 * @param[in]     op   Op index (0=init,1=configure,2=write,3=read,4=toggle).
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake is NULL or @p op is out of range.
 */
FW_Status_t fake_gpio_set_null_op(fake_gpio_t *fake, uint8_t op);

/**
 * @brief Get the handle wrapping this fake's ops table.
 *
 * @param[in] fake Fake instance; must not be NULL.
 * @param[out] handle Filled with the fake's handle.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p handle is NULL.
 */
FW_Status_t fake_gpio_get_handle(const fake_gpio_t *fake,
									HAL_GPIO_Handle_t *handle);

/**
 * @brief Get the number of recorded calls.
 *
 * @param[in] fake Fake instance; must not be NULL.
 * @param[out] count Filled with the call count.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p fake or @p count is NULL.
 */
FW_Status_t fake_gpio_get_call_count(const fake_gpio_t *fake, uint32_t *count);

/**
 * @brief Get one recorded call by index.
 *
 * @param[in]  fake Fake instance; must not be NULL.
 * @param[in]  index Call index (0-based, less than call count).
 * @param[out] call  Filled with the recorded call.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if arguments are NULL or index is out of range.
 */
FW_Status_t fake_gpio_get_call(const fake_gpio_t *fake, uint32_t index,
								fake_gpio_call_t *call);

/**
 * @brief Get the last write state received by the fake.
 *
 * @param[in]  fake Fake instance; must not be NULL.
 * @param[out] state Filled with the last HAL_GPIO_State_t written.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if \@p fake or \@p state is NULL.
 */
FW_Status_t fake_gpio_get_last_write_state(const fake_gpio_t *fake,
											HAL_GPIO_State_t *state);
#endif /* FAKE_HAL_GPIO_H */
