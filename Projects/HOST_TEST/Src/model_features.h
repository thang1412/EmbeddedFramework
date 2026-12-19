/**
 * @file    model_features.h
 * @brief   Host-test feature flags for the M4 host build.
 * @ingroup common_model
 */

#ifndef PROJECT_HOST_TEST_MODEL_FEATURES_H
#define PROJECT_HOST_TEST_MODEL_FEATURES_H

/*
 * @MODEL_FEATURES
 * Feature flags for the host test build (0 = disabled, 1 = enabled).
 */

#define MODEL_FEATURE_LED_DRIVER			0
#define MODEL_FEATURE_BUTTON_DEBOUNCE		0
#define MODEL_FEATURE_USART_LOG				0

#include "model_defines.h"
#include "common/model_features_base.h"

#endif /* PROJECT_HOST_TEST_MODEL_FEATURES_H */
