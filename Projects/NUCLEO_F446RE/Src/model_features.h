/**
 * @file    model_features.h
 * @brief   NUCLEO-F446RE project feature flags.
 * @ingroup common_model
 */

#ifndef PROJECT_NUCLEO_F446RE_MODEL_FEATURES_H
#define PROJECT_NUCLEO_F446RE_MODEL_FEATURES_H

/*
 * @MODEL_FEATURES
 * Feature flags for NUCLEO-F446RE (0 = disabled, 1 = enabled).
 */

#define MODEL_FEATURE_LED_DRIVER			1
#define MODEL_FEATURE_BUTTON_DEBOUNCE		1
#define MODEL_FEATURE_USART_LOG				0

#include "model_defines.h"
#include "common/model_features_base.h"

#endif /* PROJECT_NUCLEO_F446RE_MODEL_FEATURES_H */
