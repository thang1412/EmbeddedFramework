/**
 * @file    model_defines.h
 * @brief   NUCLEO-F446RE project model values.
 *
 * The version fields are 8-bit values; this project records the release date
 * as packed BCD (0x26 = 2026, 0x12 = December, 0x17 = day 17).
 */

#ifndef PROJECT_NUCLEO_F446RE_MODEL_DEFINES_H
#define PROJECT_NUCLEO_F446RE_MODEL_DEFINES_H

#define MODEL_PROJECT_ID     0x00044601U
#define MODEL_VERSION_YEAR   0x26U
#define MODEL_VERSION_MONTH  0x12U
#define MODEL_VERSION_DAY    0x17U
#define MODEL_VERSION_BUILD  0x00U
#define MODEL_LED_COUNT      2U
#define MODEL_BUTTON_COUNT   1U

#include "common/model_defines_base.h"

#endif /* PROJECT_NUCLEO_F446RE_MODEL_DEFINES_H */
