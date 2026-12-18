/**
 * @file    model_defines.h
 * @brief   Host-test model values for the M4 host build.
 * @ingroup common_model
 */

#ifndef PROJECT_HOST_TEST_MODEL_DEFINES_H
#define PROJECT_HOST_TEST_MODEL_DEFINES_H

/*
 * @MODEL_IDENTITY
 * Unique host-test project identifier; must match EF_EXPECTED_PROJECT_ID.
 */

#define MODEL_PROJECT_ID		0x484F5354U

/*
 * @MODEL_VERSION
 * 8-bit version fields for the host test configuration.
 */

#define MODEL_VERSION_YEAR		0x00U
#define MODEL_VERSION_MONTH		0x00U
#define MODEL_VERSION_DAY		0x00U
#define MODEL_VERSION_BUILD		0x00U

/*
 * @MODEL_RESOURCE_COUNTS
 * Host tests provide no board resources.
 */

#define MODEL_LED_COUNT			0U
#define MODEL_BUTTON_COUNT		0U

#include "common/model_defines_base.h"

#endif /* PROJECT_HOST_TEST_MODEL_DEFINES_H */
