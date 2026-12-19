/**
 * @file    model_defines.h
 * @brief   NUCLEO-F446RE project model values.
 * @ingroup common_model
 */

#ifndef PROJECT_NUCLEO_F446RE_MODEL_DEFINES_H
#define PROJECT_NUCLEO_F446RE_MODEL_DEFINES_H

/*
 * @MODEL_IDENTITY
 * Unique project identifier; must match EF_EXPECTED_PROJECT_ID.
 */

#define MODEL_PROJECT_ID		0x00044601U

/*
 * @MODEL_VERSION
 * 8-bit version fields; the release date is packed BCD (0x26 = 2026, 0x12 = December, 0x17 = day 17).
 */

#define MODEL_VERSION_YEAR		0x26U
#define MODEL_VERSION_MONTH		0x12U
#define MODEL_VERSION_DAY		0x17U
#define MODEL_VERSION_BUILD		0x00U

/*
 * @MODEL_RESOURCE_COUNTS
 * Board resources available to the product.
 */

#define MODEL_LED_COUNT			2U
#define MODEL_BUTTON_COUNT		1U

#include "common/model_defines_base.h"

#endif /* PROJECT_NUCLEO_F446RE_MODEL_DEFINES_H */
