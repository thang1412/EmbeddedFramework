/**
 * @file    model_features_base.h
 * @brief   Contract and validation for project-owned model_features.h headers.
 * @ingroup common_model
 *
 * Framework code includes "model_features.h". The selected project provides
 * that header from Projects/<PRODUCT>/, defines every required boolean feature
 * flag, and includes this base header after its values. Every flag must be
 * explicitly 0 (disabled) or 1 (enabled); a missing flag has no default and
 * fails compilation.
 *
 * The project header includes model_defines.h first so the project identity
 * contract in model_defines_base.h is checked for feature consumers too.
 *
 * Required feature flags:
 *   MODEL_FEATURE_LED_DRIVER       LED device/driver module enabled.
 *   MODEL_FEATURE_BUTTON_DEBOUNCE  Button debounce support enabled.
 *   MODEL_FEATURE_USART_LOG        USART logging support enabled.
 */

#ifndef COMMON_MODEL_FEATURES_BASE_H
#define COMMON_MODEL_FEATURES_BASE_H

#include "common/model_defines_base.h"

#ifndef MODEL_FEATURE_LED_DRIVER
#error "model_features.h: MODEL_FEATURE_LED_DRIVER is required"
#endif
#if (MODEL_FEATURE_LED_DRIVER != 0) && (MODEL_FEATURE_LED_DRIVER != 1)
#error "model_features.h: MODEL_FEATURE_LED_DRIVER must be 0 or 1"
#endif

#ifndef MODEL_FEATURE_BUTTON_DEBOUNCE
#error "model_features.h: MODEL_FEATURE_BUTTON_DEBOUNCE is required"
#endif
#if (MODEL_FEATURE_BUTTON_DEBOUNCE != 0) && (MODEL_FEATURE_BUTTON_DEBOUNCE != 1)
#error "model_features.h: MODEL_FEATURE_BUTTON_DEBOUNCE must be 0 or 1"
#endif

#ifndef MODEL_FEATURE_USART_LOG
#error "model_features.h: MODEL_FEATURE_USART_LOG is required"
#endif
#if (MODEL_FEATURE_USART_LOG != 0) && (MODEL_FEATURE_USART_LOG != 1)
#error "model_features.h: MODEL_FEATURE_USART_LOG must be 0 or 1"
#endif

#endif /* COMMON_MODEL_FEATURES_BASE_H */
