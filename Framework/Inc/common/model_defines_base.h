/**
 * @file    model_defines_base.h
 * @brief   Contract and validation for project-owned model_defines.h headers.
 * @ingroup common_model
 *
 * Framework code includes "model_defines.h". The selected project provides
 * that header from Projects/<PRODUCT>/, defines every required MODEL_* value,
 * and includes this base header after its values so the contract is checked at
 * compile time:
 *
 *   #define MODEL_PROJECT_ID     0x00044601U
 *   #define MODEL_VERSION_YEAR   0x26U
 *   #define MODEL_VERSION_MONTH  0x12U
 *   #define MODEL_VERSION_DAY    0x17U
 *   #define MODEL_VERSION_BUILD  0x00U
 *   #define MODEL_LED_COUNT      2U
 *   #define MODEL_BUTTON_COUNT   1U
 *   #include "common/model_defines_base.h"
 *
 * Required macros:
 *   MODEL_PROJECT_ID     Non-zero project identifier. It must equal the
 *                        EF_EXPECTED_PROJECT_ID target option supplied by the
 *                        build configuration for the selected project.
 *   MODEL_VERSION_YEAR   Version field year, 0x00..0xFF.
 *   MODEL_VERSION_MONTH  Version field month, 0x00..0xFF.
 *   MODEL_VERSION_DAY    Version field day, 0x00..0xFF.
 *   MODEL_VERSION_BUILD  Version field build, 0x00..0xFF.
 *   MODEL_LED_COUNT      Number of board LEDs available to the product.
 *   MODEL_BUTTON_COUNT   Number of board buttons available to the product.
 *
 * Optional knobs may add an #ifndef default after the required checks. Do not
 * give a required macro a default: a missing project value must fail the
 * build instead of silently becoming zero.
 *
 * EF_EXPECTED_PROJECT_ID is a documented build-target option (BR-05), not an
 * incidental compiler macro. Platform and BSP targets must not receive the
 * project configuration include directory.
 */

#ifndef COMMON_MODEL_DEFINES_BASE_H
#define COMMON_MODEL_DEFINES_BASE_H

#ifndef MODEL_PROJECT_ID
#error "model_defines.h: MODEL_PROJECT_ID is required"
#endif

#ifndef EF_EXPECTED_PROJECT_ID
#error "Model configuration requires EF_EXPECTED_PROJECT_ID from the build target"
#endif

#if (MODEL_PROJECT_ID == 0U)
#error "model_defines.h: MODEL_PROJECT_ID must be non-zero"
#endif

#if (MODEL_PROJECT_ID != EF_EXPECTED_PROJECT_ID)
#error "model_defines.h: MODEL_PROJECT_ID does not match EF_EXPECTED_PROJECT_ID"
#endif

#ifndef MODEL_VERSION_YEAR
#error "model_defines.h: MODEL_VERSION_YEAR is required"
#endif
#if (MODEL_VERSION_YEAR > 0xFFU)
#error "model_defines.h: MODEL_VERSION_YEAR must fit in 8 bits"
#endif

#ifndef MODEL_VERSION_MONTH
#error "model_defines.h: MODEL_VERSION_MONTH is required"
#endif
#if (MODEL_VERSION_MONTH > 0xFFU)
#error "model_defines.h: MODEL_VERSION_MONTH must fit in 8 bits"
#endif

#ifndef MODEL_VERSION_DAY
#error "model_defines.h: MODEL_VERSION_DAY is required"
#endif
#if (MODEL_VERSION_DAY > 0xFFU)
#error "model_defines.h: MODEL_VERSION_DAY must fit in 8 bits"
#endif

#ifndef MODEL_VERSION_BUILD
#error "model_defines.h: MODEL_VERSION_BUILD is required"
#endif
#if (MODEL_VERSION_BUILD > 0xFFU)
#error "model_defines.h: MODEL_VERSION_BUILD must fit in 8 bits"
#endif

#ifndef MODEL_LED_COUNT
#error "model_defines.h: MODEL_LED_COUNT is required"
#endif

#ifndef MODEL_BUTTON_COUNT
#error "model_defines.h: MODEL_BUTTON_COUNT is required"
#endif

#endif /* COMMON_MODEL_DEFINES_BASE_H */
