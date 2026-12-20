/**
 * @file    stm32f4_hal_clock.c
 * @brief   STM32F446RE platform clock initialization implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f4_hal_clock.h"

#include "stm32f4_hal_status.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"

#include "stm32f446xx.h"
#include "stm32f446xx_common_driver.h"
#include "stm32f446xx_rcc_driver.h"

/*
 * @STM32F4_CLOCK_FLASH_LATENCY_HZ
 * Maximum HCLK frequency for each flash wait-state step at VDD 2.7-3.6 V
 * (RM0390 flash read interface table).
 */

#define STM32F4_CLOCK_LATENCY_0_MAX_HZ		30000000U
#define STM32F4_CLOCK_LATENCY_1_MAX_HZ		60000000U
#define STM32F4_CLOCK_LATENCY_2_MAX_HZ		90000000U
#define STM32F4_CLOCK_LATENCY_3_MAX_HZ		120000000U
#define STM32F4_CLOCK_LATENCY_4_MAX_HZ		150000000U

/* @brief Returns the system clock source currently reported by SWS. */
static uint32_t stm32f4_clock_source(void)
{
	return (RCC->CFGR >> RCC_CFGR_SWS) & 0x03U;
}

/* @brief Translates an AHB divider into its RCC_CFGR HPRE encoding. */
static bool stm32f4_clock_ahb_encoding(uint32_t divider, uint32_t *encoding)
{
	switch (divider)
	{
		case 1U:
			*encoding = RCC_CFGR_HPRE_DIV1;
			return true;

		case 2U:
			*encoding = RCC_CFGR_HPRE_DIV2;
			return true;

		case 4U:
			*encoding = RCC_CFGR_HPRE_DIV4;
			return true;

		case 8U:
			*encoding = RCC_CFGR_HPRE_DIV8;
			return true;

		case 16U:
			*encoding = RCC_CFGR_HPRE_DIV16;
			return true;

		case 64U:
			*encoding = RCC_CFGR_HPRE_DIV64;
			return true;

		case 128U:
			*encoding = RCC_CFGR_HPRE_DIV128;
			return true;

		case 256U:
			*encoding = RCC_CFGR_HPRE_DIV256;
			return true;

		case 512U:
			*encoding = RCC_CFGR_HPRE_DIV512;
			return true;

		default:
			return false;
	}
}

/* @brief Translates an APB divider into its RCC_CFGR PPRE encoding. */
static bool stm32f4_clock_apb_encoding(uint32_t divider, uint32_t *encoding)
{
	switch (divider)
	{
		case 1U:
			*encoding = RCC_CFGR_PPRE_DIV1;
			return true;

		case 2U:
			*encoding = RCC_CFGR_PPRE_DIV2;
			return true;

		case 4U:
			*encoding = RCC_CFGR_PPRE_DIV4;
			return true;

		case 8U:
			*encoding = RCC_CFGR_PPRE_DIV8;
			return true;

		case 16U:
			*encoding = RCC_CFGR_PPRE_DIV16;
			return true;

		default:
			return false;
	}
}

/* @brief Returns the minimum flash latency needed for HCLK at VDD 2.7-3.6 V. */
static uint32_t stm32f4_clock_min_flash_latency(uint32_t hclk_hz)
{
	if (hclk_hz <= STM32F4_CLOCK_LATENCY_0_MAX_HZ)
	{
		return 0U;
	}

	if (hclk_hz <= STM32F4_CLOCK_LATENCY_1_MAX_HZ)
	{
		return 1U;
	}

	if (hclk_hz <= STM32F4_CLOCK_LATENCY_2_MAX_HZ)
	{
		return 2U;
	}

	if (hclk_hz <= STM32F4_CLOCK_LATENCY_3_MAX_HZ)
	{
		return 3U;
	}

	if (hclk_hz <= STM32F4_CLOCK_LATENCY_4_MAX_HZ)
	{
		return 4U;
	}

	return FLASH_ACR_LATENCY_5WS;
}

/* @brief Validates a clock configuration and computes expected frequencies and encodings. */
static bool stm32f4_clock_validate_config(const STM32F4_ClockConfig_t *config,
	uint32_t *sysclk_hz, uint32_t *hclk_hz, uint32_t *pclk1_hz, uint32_t *pclk2_hz,
	uint32_t *ahb_encoding, uint32_t *apb1_encoding, uint32_t *apb2_encoding)
{
	uint64_t source_hz;
	uint64_t vco_input_hz;
	uint64_t vco_output_hz;
	uint64_t sysclk;
	uint64_t hclk;
	uint64_t pclk1;
	uint64_t pclk2;
	uint32_t ahb_enc;
	uint32_t apb1_enc;
	uint32_t apb2_enc;

	if (config == NULL)
	{
		return false;
	}

	if (config->hse_hz != RCC_HSE_FREQUENCY_HZ)
	{
		return false;
	}

	if ((config->pll_m < 2U) || (config->pll_m > 63U) ||
		(config->pll_n < 50U) || (config->pll_n > 432U) ||
		((config->pll_p != 2U) && (config->pll_p != 4U) &&
			(config->pll_p != 6U) && (config->pll_p != 8U)) ||
		(config->pll_q < 2U) || (config->pll_q > 15U))
	{
		return false;
	}

	// Platform policy: require exact integer division so the frequency read-back can verify
	// the configured clock without a rounding ambiguity. Hardware can run non-exact PLL ratios;
	// callers needing them use the RCC driver directly.
	source_hz = (uint64_t)config->hse_hz;
	if ((source_hz % config->pll_m) != 0U)
	{
		return false;
	}

	vco_input_hz = source_hz / config->pll_m;
	if ((vco_input_hz < RCC_PLL_VCO_INPUT_MIN_HZ) ||
		(vco_input_hz > RCC_PLL_VCO_INPUT_MAX_HZ))
	{
		return false;
	}

	vco_output_hz = vco_input_hz * config->pll_n;
	if ((vco_output_hz < RCC_PLL_VCO_OUTPUT_MIN_HZ) ||
		(vco_output_hz > RCC_PLL_VCO_OUTPUT_MAX_HZ))
	{
		return false;
	}

	if ((vco_output_hz % config->pll_p) != 0U)
	{
		return false;
	}

	sysclk = vco_output_hz / config->pll_p;
	if (sysclk > STM32F4_CLOCK_MAX_SYSCLK_HZ)
	{
		return false;
	}

	if (stm32f4_clock_ahb_encoding(config->ahb_div, &ahb_enc) == false)
	{
		return false;
	}

	if (stm32f4_clock_apb_encoding(config->apb1_div, &apb1_enc) == false)
	{
		return false;
	}

	if (stm32f4_clock_apb_encoding(config->apb2_div, &apb2_enc) == false)
	{
		return false;
	}

	if ((sysclk % config->ahb_div) != 0U)
	{
		return false;
	}

	hclk = sysclk / config->ahb_div;
	if ((hclk % config->apb1_div) != 0U)
	{
		return false;
	}

	if ((hclk % config->apb2_div) != 0U)
	{
		return false;
	}

	pclk1 = hclk / config->apb1_div;
	pclk2 = hclk / config->apb2_div;
	if ((pclk1 > STM32F4_CLOCK_PCLK1_MAX_HZ) || (pclk2 > STM32F4_CLOCK_PCLK2_MAX_HZ))
	{
		return false;
	}

	if ((config->flash_latency > FLASH_ACR_LATENCY_5WS) ||
		(config->flash_latency < stm32f4_clock_min_flash_latency((uint32_t)hclk)))
	{
		return false;
	}

	*sysclk_hz = (uint32_t)sysclk;
	*hclk_hz = (uint32_t)hclk;
	*pclk1_hz = (uint32_t)pclk1;
	*pclk2_hz = (uint32_t)pclk2;
	*ahb_encoding = ahb_enc;
	*apb1_encoding = apb1_enc;
	*apb2_encoding = apb2_enc;

	return true;
}

/* @brief Restores the reset clock state on HSI after a failed initialization. */
static FW_Status_t stm32f4_clock_rollback_to_hsi(void)
{
	uint32_t flash_cache_mask;
	Status_t driver_status;

	if (stm32f4_clock_source() != RCC_SYSCLK_SOURCE_HSI)
	{
		driver_status = RCC_SysClkConfig(RCC_SYSCLK_SOURCE_HSI);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
	}

	if ((RCC->CR & (1U << RCC_CR_PLLON)) != 0U)
	{
		driver_status = RCC_PLLCmd(DISABLE);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
	}

	if (ModifyField(&RCC->CFGR, RCC_CFGR_HPRE, 4U, RCC_CFGR_HPRE_DIV1) != STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}

	if (ModifyField(&RCC->CFGR, RCC_CFGR_PPRE1, 3U, RCC_CFGR_PPRE_DIV1) != STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}

	if (ModifyField(&RCC->CFGR, RCC_CFGR_PPRE2, 3U, RCC_CFGR_PPRE_DIV1) != STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}

	if (ModifyField(&FLASH->ACR, FLASH_ACR_LATENCY, 3U, 0U) != STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}

	flash_cache_mask = (1U << FLASH_ACR_PRFTEN) | (1U << FLASH_ACR_ICEN) |
		(1U << FLASH_ACR_DCEN);
	if (ClearBits(&FLASH->ACR, flash_cache_mask) != STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}

	if ((RCC->CR & (1U << RCC_CR_HSEON)) != 0U)
	{
		driver_status = RCC_HSEConfig(DISABLE);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
	}

	driver_status = RCC_HSEBypassConfig(DISABLE);
	if (driver_status != STATUS_OK)
	{
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	return FW_STATUS_OK;
}

FW_Status_t STM32F4_ClockInit(const STM32F4_ClockConfig_t *config)
{
	uint32_t sysclk_hz;
	uint32_t hclk_hz;
	uint32_t pclk1_hz;
	uint32_t pclk2_hz;
	uint32_t ahb_enc;
	uint32_t apb1_enc;
	uint32_t apb2_enc;
	uint32_t flash_cache_mask;
	FW_Status_t result;
	Status_t driver_status;

	if (stm32f4_clock_validate_config(config, &sysclk_hz, &hclk_hz, &pclk1_hz, &pclk2_hz,
		&ahb_enc, &apb1_enc, &apb2_enc) == false)
	{
		return FW_STATUS_INVALID_PARAM;
	}

	if ((RCC->AHB1ENR | RCC->APB1ENR | RCC->APB2ENR) != 0U)
	{
		return FW_STATUS_BUSY;
	}

	if (stm32f4_clock_source() != RCC_SYSCLK_SOURCE_HSI)
	{
		return FW_STATUS_BUSY;
	}

	if ((RCC->CR & (1U << RCC_CR_PLLON)) != 0U)
	{
		driver_status = RCC_PLLCmd(DISABLE);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
	}

	if ((RCC->CR & (1U << RCC_CR_HSEON)) != 0U)
	{
		driver_status = RCC_HSEConfig(DISABLE);
		if (driver_status != STATUS_OK)
		{
			return STM32F4_HAL_StatusFromDriver(driver_status);
		}
	}

	driver_status = RCC_HSEBypassConfig(config->hse_bypass ? ENABLE : DISABLE);
	if (driver_status != STATUS_OK)
	{
		return STM32F4_HAL_StatusFromDriver(driver_status);
	}

	driver_status = RCC_HSEConfig(ENABLE);
	if (driver_status != STATUS_OK)
	{
		result = STM32F4_HAL_StatusFromDriver(driver_status);
		goto cleanup;
	}

	driver_status = RCC_PLLConfig(1U, config->pll_m, config->pll_n, config->pll_p);
	if (driver_status != STATUS_OK)
	{
		result = STM32F4_HAL_StatusFromDriver(driver_status);
		goto cleanup;
	}

	driver_status = RCC_PLLQConfig(config->pll_q);
	if (driver_status != STATUS_OK)
	{
		result = STM32F4_HAL_StatusFromDriver(driver_status);
		goto cleanup;
	}

	driver_status = RCC_PLLCmd(ENABLE);
	if (driver_status != STATUS_OK)
	{
		result = STM32F4_HAL_StatusFromDriver(driver_status);
		goto cleanup;
	}

	if (ModifyField(&FLASH->ACR, FLASH_ACR_LATENCY, 3U, config->flash_latency) != STATUS_OK)
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	flash_cache_mask = (1U << FLASH_ACR_PRFTEN) | (1U << FLASH_ACR_ICEN) |
		(1U << FLASH_ACR_DCEN);
	if (InsertBits(&FLASH->ACR, flash_cache_mask) != STATUS_OK)
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	if (((FLASH->ACR & FLASH_ACR_LATENCY_MASK) != config->flash_latency) ||
		((FLASH->ACR & flash_cache_mask) != flash_cache_mask))
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	if (ModifyField(&RCC->CFGR, RCC_CFGR_HPRE, 4U, ahb_enc) != STATUS_OK)
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	if (ModifyField(&RCC->CFGR, RCC_CFGR_PPRE1, 3U, apb1_enc) != STATUS_OK)
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	if (ModifyField(&RCC->CFGR, RCC_CFGR_PPRE2, 3U, apb2_enc) != STATUS_OK)
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	if ((((RCC->CFGR >> RCC_CFGR_HPRE) & 0x0FU) != ahb_enc) ||
		(((RCC->CFGR >> RCC_CFGR_PPRE1) & 0x07U) != apb1_enc) ||
		(((RCC->CFGR >> RCC_CFGR_PPRE2) & 0x07U) != apb2_enc))
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	driver_status = RCC_SysClkConfig(RCC_SYSCLK_SOURCE_PLL);
	if (driver_status != STATUS_OK)
	{
		result = STM32F4_HAL_StatusFromDriver(driver_status);
		goto cleanup;
	}

	if ((RCC_GetSYSCLKValue() != sysclk_hz) || (RCC_GetHCLKValue() != hclk_hz) ||
		(RCC_GetPCLK1Value() != pclk1_hz) || (RCC_GetPCLK2Value() != pclk2_hz))
	{
		result = FW_STATUS_ERROR;
		goto cleanup;
	}

	return FW_STATUS_OK;

cleanup:
	if (stm32f4_clock_rollback_to_hsi() != FW_STATUS_OK)
	{
		return FW_STATUS_ERROR;
	}

	return result;
}
