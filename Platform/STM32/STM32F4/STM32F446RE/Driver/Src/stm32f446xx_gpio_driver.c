/**
 * @file    stm32f446xx_gpio_driver.c
 * @brief   STM32F446RE GPIO driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_gpio_driver.h"

#include <stdbool.h>

/*
 * Per-line interrupt callback table. EXTI lines 0..15 are MCU-wide resources,
 * so the table is necessarily a small module singleton. Updates and reads are
 * protected by the common critical section.
 */
typedef struct
{
	GPIO_IRQCallback_t	callback;
	void				*user_context;
} GPIO_IRQCallbackEntry_t;

static GPIO_IRQCallbackEntry_t GPIO_IRQCallbackTable[GPIO_PIN_NO_15 + 1U];

/* One entry per port: base address, AHB1 clock enable register and bit, AHB1 reset bit */
static const PeriClock_t GPIO_ClockTable[] =
{
	{ GPIOA, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIOAEN, RCC_AHB1RSTR_GPIOARST },
	{ GPIOB, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIOBEN, RCC_AHB1RSTR_GPIOBRST },
	{ GPIOC, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIOCEN, RCC_AHB1RSTR_GPIOCRST },
	{ GPIOD, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIODEN, RCC_AHB1RSTR_GPIODRST },
	{ GPIOE, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIOEEN, RCC_AHB1RSTR_GPIOERST },
	{ GPIOF, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIOFEN, RCC_AHB1RSTR_GPIOFRST },
	{ GPIOG, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIOGEN, RCC_AHB1RSTR_GPIOGRST },
	{ GPIOH, &RCC->AHB1ENR, &RCC->AHB1RSTR, RCC_AHB1ENR_GPIOHEN, RCC_AHB1RSTR_GPIOHRST },
};

/* Internal helpers, defined at the bottom of this file. */
static bool gpio_port_valid(const GPIO_RegDef_t *pGPIOx);
static uint8_t gpio_port_code(const GPIO_RegDef_t *pGPIOx);
static Status_t gpio_config_valid(const GPIO_PinConfig_t *pPinConfig);
static Status_t gpio_exti_edge(uint8_t PinNumber, uint8_t Rising, uint8_t Falling);
static Status_t gpio_exti_mux(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber);
static Status_t gpio_exti_mux_clear(uint8_t PinNumber);
static Status_t gpio_exti_line_release(uint8_t PinNumber);
static bool gpio_exti_owned_by(const GPIO_RegDef_t *pGPIOx, uint8_t PinNumber);
static bool gpio_exti_line_active(uint8_t PinNumber);
static void gpio_callback_clear(uint8_t PinNumber);

Status_t GPIO_PeriClockControl(GPIO_RegDef_t *pGPIOx, uint8_t EnorDi)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPH_CLOCK_CONTROL(GPIO_ClockTable, pGPIOx, EnorDi);
}

Status_t GPIO_Init(GPIO_Handle_t *pGPIOHandle)
{
	Status_t ret;

	if ((pGPIOHandle == NULL) || !gpio_port_valid(pGPIOHandle->pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	// enable the peripheral clock, then hand the pin to the one configuration writer
	ret = GPIO_PeriClockControl(pGPIOHandle->pGPIOx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return GPIO_PinConfigSet(pGPIOHandle->pGPIOx, &pGPIOHandle->GPIO_PinConfig);
}

Status_t GPIO_InitMultiple(GPIO_RegDef_t *pGPIOx, const GPIO_PinConfig_t *pConfigs, uint8_t Count)
{
	uint8_t i;
	Status_t ret;

	// Validate every entry before touching a register, so a bad entry leaves the port untouched
	if (!gpio_port_valid(pGPIOx) || (pConfigs == NULL) || (Count == 0U) ||
			(Count > GPIO_PINS_PER_PORT))
	{
		return STATUS_INVALID_PARAM;
	}

	for (i = 0U; i < Count; i++)
	{
		if (gpio_config_valid(&pConfigs[i]) != STATUS_OK)
		{
			return STATUS_INVALID_PARAM;
		}
	}

	// Enable the port clock once for all pins
	ret = GPIO_PeriClockControl(pGPIOx, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	for (i = 0U; i < Count; i++)
	{
		ret = GPIO_PinConfigSet(pGPIOx, &pConfigs[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t GPIO_DeInit(GPIO_RegDef_t *pGPIOx)
{
	uint32_t i;
	Status_t ret;

	if (!gpio_port_valid(pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	// Pulse the port reset bit so every port register returns to its reset value.
	ret = PERIPH_RESET(GPIO_ClockTable, pGPIOx);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Release only EXTI lines currently owned by this port; another port's
	// line mapping, trigger, mask, and callback stay untouched.
	SYSCFG_PCLK_EN();
	for (i = 0U; i < GPIO_PINS_PER_PORT; i++)
	{
		uint8_t pin = (uint8_t)i;

		if (gpio_exti_owned_by(pGPIOx, pin))
		{
			ret = gpio_exti_line_release(pin);
			if (ret != STATUS_OK)
			{
				return ret;
			}

			ret = gpio_exti_mux_clear(pin);
			if (ret != STATUS_OK)
			{
				return ret;
			}

			gpio_callback_clear(pin);
		}
	}

	return STATUS_OK;
}

Status_t GPIO_PinDeInit(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	GPIO_PinConfig_t config;
	Status_t ret;

	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. Return the pin to input mode; this also releases an owned EXTI line.
	config.GPIO_PinNumber = PinNumber;
	config.GPIO_PinMode = GPIO_MODE_IN;
	config.GPIO_PinSpeed = GPIO_SPEED_LOW;
	config.GPIO_PinPuPdControl = GPIO_NO_PUPD;
	config.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	config.GPIO_PinAltFunMode = 0U;
	ret = GPIO_PinConfigSet(pGPIOx, &config);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. Clear the alternate-function field so "no alternate function" is true.
	ret = ModifyField(&pGPIOx->AFR[PinNumber / 8U], (4U * (PinNumber % 8U)), 4U, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. Only the owning port may clear the line mapping and callback. GPIOA's
	// reset EXTICR value is zero, so this condition is true for an inactive
	// GPIOA line as well; clearing an inactive line is harmless.
	if (gpio_exti_owned_by(pGPIOx, PinNumber))
	{
		ret = gpio_exti_line_release(PinNumber);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		ret = gpio_exti_mux_clear(PinNumber);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		gpio_callback_clear(PinNumber);
	}

	return STATUS_OK;
}

void GPIO_DeInitAll(void)
{
	uint32_t i;

	for (i = 0U; i < (sizeof(GPIO_ClockTable) / sizeof(GPIO_ClockTable[0])); i++)
	{
		(void)GPIO_DeInit((GPIO_RegDef_t *)GPIO_ClockTable[i].pPeriph);
	}

	for (i = 0U; i <= GPIO_PIN_NO_15; i++)
	{
		gpio_callback_clear((uint8_t)i);
	}
}

Status_t GPIO_PinConfigSet(GPIO_RegDef_t *pGPIOx, const GPIO_PinConfig_t *pPinConfig)
{
	uint8_t pin;
	Status_t ret;
	bool owned;

	if (!gpio_port_valid(pGPIOx) || (gpio_config_valid(pPinConfig) != STATUS_OK))
	{
		return STATUS_INVALID_PARAM;
	}

	pin = pPinConfig->GPIO_PinNumber;
	owned = gpio_exti_owned_by(pGPIOx, pin);

	if (pPinConfig->GPIO_PinMode <= GPIO_MODE_ANALOG)
	{
		// Leaving an EXTI mode on this port releases the line before the pin
		// becomes an ordinary input, output, alternate-function, or analog pin.
		if (owned)
		{
			ret = gpio_exti_line_release(pin);
			if (ret != STATUS_OK)
			{
				return ret;
			}

			ret = gpio_exti_mux_clear(pin);
			if (ret != STATUS_OK)
			{
				return ret;
			}

			gpio_callback_clear(pin);
		}

		ret = ModifyField(&pGPIOx->MODER, (2U * pin), 2U, (uint32_t)pPinConfig->GPIO_PinMode);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}
	else
	{
		// A line armed for another port is a real ownership conflict.
		if (!owned && gpio_exti_line_active(pin))
		{
			return STATUS_BUSY;
		}

		// If the line was inactive but still muxed to another port, remove
		// that stale mapping and callback before taking ownership.
		if (!owned)
		{
			gpio_callback_clear(pin);
		}

		ret = ModifyField(&pGPIOx->MODER, (2U * pin), 2U, 0U);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		switch (pPinConfig->GPIO_PinMode)
		{
		case GPIO_MODE_IT_FT:
			ret = gpio_exti_edge(pin, 0U, 1U);
			break;
		case GPIO_MODE_IT_RT:
			ret = gpio_exti_edge(pin, 1U, 0U);
			break;
		default:	// GPIO_MODE_IT_RFT
			ret = gpio_exti_edge(pin, 1U, 1U);
			break;
		}
		if (ret != STATUS_OK)
		{
			return ret;
		}

		ret = gpio_exti_mux(pGPIOx, pin);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		// Clear a stale pending edge before unmasking the line in IMR.
		EXTI->PR = (1U << pin);
		ClearBits(&EXTI->EMR, (1U << pin));
		ret = InsertBits(&EXTI->IMR, (1U << pin));
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	// Speed: the 2-bit OSPEEDR field of this pin only.
	ret = ModifyField(&pGPIOx->OSPEEDR, (2U * pin), 2U, (uint32_t)pPinConfig->GPIO_PinSpeed);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Pull-up/pull-down: the 2-bit PUPDR field of this pin only.
	ret = ModifyField(&pGPIOx->PUPDR, (2U * pin), 2U, (uint32_t)pPinConfig->GPIO_PinPuPdControl);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Output type: the 1-bit OTYPER field of this pin only.
	ret = ModifyField(&pGPIOx->OTYPER, pin, 1U, (uint32_t)pPinConfig->GPIO_PinOPType);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Alternate function: the 4-bit AFR field of this pin only, for ALTFN mode.
	if (pPinConfig->GPIO_PinMode == GPIO_MODE_ALTFN)
	{
		ret = ModifyField(&pGPIOx->AFR[pin / 8U], (4U * (pin % 8U)), 4U,
			(uint32_t)pPinConfig->GPIO_PinAltFunMode);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t GPIO_PinConfigGet(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber, GPIO_PinConfig_t *pPinConfig)
{
	uint8_t moder;

	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15) || (pPinConfig == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	moder = (uint8_t)((pGPIOx->MODER >> (2U * PinNumber)) & 0x03U);
	if (moder != GPIO_MODE_IN)
	{
		pPinConfig->GPIO_PinMode = moder;
	}
	else if (gpio_exti_owned_by(pGPIOx, PinNumber) && gpio_exti_line_active(PinNumber))
	{
		// MODER reads 00 for plain input and EXTI modes; only report EXTI when
		// this port owns the line and the line actually has an interrupt mask.
		uint8_t rising = (uint8_t)((EXTI->RTSR >> PinNumber) & 0x01U);
		uint8_t falling = (uint8_t)((EXTI->FTSR >> PinNumber) & 0x01U);

		if ((EXTI->IMR & (1U << PinNumber)) != 0U)
		{
			if ((rising != 0U) && (falling != 0U))
			{
				pPinConfig->GPIO_PinMode = GPIO_MODE_IT_RFT;
			}
			else if (rising != 0U)
			{
				pPinConfig->GPIO_PinMode = GPIO_MODE_IT_RT;
			}
			else if (falling != 0U)
			{
				pPinConfig->GPIO_PinMode = GPIO_MODE_IT_FT;
			}
			else
			{
				pPinConfig->GPIO_PinMode = GPIO_MODE_IN;
			}
		}
		else
		{
			pPinConfig->GPIO_PinMode = GPIO_MODE_IN;
		}
	}
	else
	{
		pPinConfig->GPIO_PinMode = GPIO_MODE_IN;
	}

	pPinConfig->GPIO_PinNumber = PinNumber;
	pPinConfig->GPIO_PinSpeed = (uint8_t)((pGPIOx->OSPEEDR >> (2U * PinNumber)) & 0x03U);
	pPinConfig->GPIO_PinPuPdControl = (uint8_t)((pGPIOx->PUPDR >> (2U * PinNumber)) & 0x03U);
	pPinConfig->GPIO_PinOPType = (uint8_t)((pGPIOx->OTYPER >> PinNumber) & 0x01U);

	if (PinNumber < 8U)
	{
		pPinConfig->GPIO_PinAltFunMode = (uint8_t)((pGPIOx->AFR[0] >> (4U * PinNumber)) & 0x0FU);
	}
	else
	{
		pPinConfig->GPIO_PinAltFunMode = (uint8_t)((pGPIOx->AFR[1] >> (4U * (PinNumber - 8U))) & 0x0FU);
	}

	return STATUS_OK;
}

Status_t GPIO_PinLockMultiple(GPIO_RegDef_t *pGPIOx, uint16_t Pins)
{
	uint32_t mask;
	uint32_t lock_write;

	if (!gpio_port_valid(pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	mask = (uint32_t)(Pins & GPIO_PINS_ALL);
	if (mask == 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	// RM0390 LCKR sequence for the complete pin set in one lock operation:
	// write LCK[15:0] + LCKK=1, write LCK[15:0] with LCKK=0, write
	// LCK[15:0] + LCKK=1, then read LCKR twice and verify LCKK and the mask.
	lock_write = mask | (1U << GPIO_LCKR_LCKK);
	pGPIOx->LCKR = lock_write;
	pGPIOx->LCKR = mask;
	pGPIOx->LCKR = lock_write;
	(void)pGPIOx->LCKR;

	if (((pGPIOx->LCKR & (1U << GPIO_LCKR_LCKK)) == 0U) ||
			((pGPIOx->LCKR & mask) != mask))
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

uint16_t GPIO_PortRead(GPIO_RegDef_t *pGPIOx)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return 0U;
	}

	return (uint16_t)(pGPIOx->IDR & 0xFFFFU);
}

uint8_t GPIO_PinRead(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15))
	{
		return 0U;
	}

	return (uint8_t)((GPIO_PortRead(pGPIOx) >> PinNumber) & 0x01U);
}

uint16_t GPIO_PortGetOutputState(GPIO_RegDef_t *pGPIOx)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return 0U;
	}

	return (uint16_t)(pGPIOx->ODR & 0xFFFFU);
}

uint8_t GPIO_PinGetOutputState(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15))
	{
		return (uint8_t)GPIO_PIN_RESET;
	}

	return (uint8_t)((GPIO_PortGetOutputState(pGPIOx) >> PinNumber) & 0x01U);
}

Status_t GPIO_PortWrite(GPIO_RegDef_t *pGPIOx, uint16_t Value)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	pGPIOx->ODR = (uint32_t)Value;
	return STATUS_OK;
}

Status_t GPIO_PinSetBatch(GPIO_RegDef_t *pGPIOx, uint16_t Mask)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	pGPIOx->BSRR = (uint32_t)Mask;
	return STATUS_OK;
}

Status_t GPIO_PinResetBatch(GPIO_RegDef_t *pGPIOx, uint16_t Mask)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	pGPIOx->BSRR = ((uint32_t)Mask << GPIO_BSRR_RESET_OFFSET);
	return STATUS_OK;
}

Status_t GPIO_PinWrite(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber, uint8_t PinState)
{
	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15) ||
			((PinState != GPIO_PIN_SET) && (PinState != GPIO_PIN_RESET)))
	{
		return STATUS_INVALID_PARAM;
	}

	if (PinState == GPIO_PIN_SET)
	{
		return GPIO_PinSetBatch(pGPIOx, (uint16_t)(1U << PinNumber));
	}

	return GPIO_PinResetBatch(pGPIOx, (uint16_t)(1U << PinNumber));
}

Status_t GPIO_PinToggle(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	return GPIO_PinToggleMask(pGPIOx, (uint16_t)(1U << PinNumber));
}

Status_t GPIO_PinToggleMask(GPIO_RegDef_t *pGPIOx, uint16_t Mask)
{
	uint32_t primask;

	if (!gpio_port_valid(pGPIOx))
	{
		return STATUS_INVALID_PARAM;
	}

	// BSRR cannot toggle; protect the ODR read-modify-write from ISR preemption.
	primask = Driver_EnterCriticalSection();
	pGPIOx->ODR ^= (uint32_t)Mask;
	Driver_ExitCriticalSection(primask);

	return STATUS_OK;
}

Status_t GPIO_EXTILineConfig(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	Status_t ret;
	bool owned;

	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	owned = gpio_exti_owned_by(pGPIOx, PinNumber);
	if (!owned && gpio_exti_line_active(PinNumber))
	{
		return STATUS_BUSY;
	}

	if (!owned)
	{
		gpio_callback_clear(PinNumber);
	}

	ret = gpio_exti_mux(pGPIOx, PinNumber);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Clear any stale pending edge before the caller arms the line.
	EXTI->PR = (1U << PinNumber);
	return STATUS_OK;
}

Status_t GPIO_EXTISetTrigger(uint8_t PinNumber, uint8_t Trigger)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	switch (Trigger)
	{
	case GPIO_EXTI_TRIGGER_RISING:
		return gpio_exti_edge(PinNumber, 1U, 0U);
	case GPIO_EXTI_TRIGGER_FALLING:
		return gpio_exti_edge(PinNumber, 0U, 1U);
	case GPIO_EXTI_TRIGGER_RISING_FALLING:
		return gpio_exti_edge(PinNumber, 1U, 1U);
	default:
		return STATUS_INVALID_PARAM;
	}
}

Status_t GPIO_GetITTrigger(uint8_t PinNumber, uint8_t *pTrigger)
{
	uint8_t rising;
	uint8_t falling;

	if ((PinNumber > GPIO_PIN_NO_15) || (pTrigger == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	rising = (uint8_t)((EXTI->RTSR >> PinNumber) & 0x01U);
	falling = (uint8_t)((EXTI->FTSR >> PinNumber) & 0x01U);
	if ((rising != 0U) && (falling != 0U))
	{
		*pTrigger = GPIO_EXTI_TRIGGER_RISING_FALLING;
	}
	else if (rising != 0U)
	{
		*pTrigger = GPIO_EXTI_TRIGGER_RISING;
	}
	else if (falling != 0U)
	{
		*pTrigger = GPIO_EXTI_TRIGGER_FALLING;
	}
	else
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t GPIO_EventPinEnable(uint8_t PinNumber)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&EXTI->EMR, PinNumber, ENABLE);
}

Status_t GPIO_EventPinDisable(uint8_t PinNumber)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	return PeriEnable(&EXTI->EMR, PinNumber, DISABLE);
}

Status_t GPIO_SWIERTrigger(uint8_t PinNumber)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	// SWIER is write-1-to-trigger; a direct single-bit write avoids RMW races.
	EXTI->SWIER = (1U << PinNumber);
	return STATUS_OK;
}

Status_t GPIO_IRQHandling(uint8_t PinNumber)
{
	GPIO_IRQCallback_t callback;
	void *user_context;
	uint32_t primask;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	// PR is cleared by writing 1 to the pending line, and only while that line
	// is pending, so a new edge arriving meanwhile is not discarded.
	if ((EXTI->PR & (1U << PinNumber)) == 0U)
	{
		return STATUS_OK;
	}

	EXTI->PR = (1U << PinNumber);

	primask = Driver_EnterCriticalSection();
	callback = GPIO_IRQCallbackTable[PinNumber].callback;
	user_context = GPIO_IRQCallbackTable[PinNumber].user_context;
	Driver_ExitCriticalSection(primask);

	if (callback != NULL)
	{
		callback(user_context, PinNumber);
	}
	else
	{
		GPIO_IRQCallback(PinNumber);
	}

	return STATUS_OK;
}

__weak void GPIO_IRQCallback(uint8_t PinNumber)
{
	(void)PinNumber;
}

Status_t GPIO_RegisterIRQCallback(uint8_t PinNumber, GPIO_IRQCallback_t pCallback,
	void *pUserContext)
{
	uint32_t primask;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	GPIO_IRQCallbackTable[PinNumber].callback = pCallback;
	GPIO_IRQCallbackTable[PinNumber].user_context = (pCallback != NULL) ? pUserContext : NULL;
	Driver_ExitCriticalSection(primask);

	return STATUS_OK;
}

uint16_t GPIO_IRQGetPending(void)
{
	return (uint16_t)(EXTI->PR & GPIO_PINS_ALL);
}

uint8_t GPIO_IsPinLocked(GPIO_RegDef_t *pGPIOx)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return 0U;
	}

	return (uint8_t)(((pGPIOx->LCKR & (1U << GPIO_LCKR_LCKK)) != 0U) ? 1U : 0U);
}

uint8_t GPIO_IsClockEnabled(GPIO_RegDef_t *pGPIOx)
{
	if (!gpio_port_valid(pGPIOx))
	{
		return 0U;
	}

	return PERIPH_IS_CLOCK_ENABLED(GPIO_ClockTable, pGPIOx);
}

uint8_t GPIO_GetExtiIrqNumber(uint8_t PinNumber)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return GPIO_EXTI_IRQ_INVALID;
	}

	// pins 0-4 have one IRQ line each, 5-9 share one, 10-15 share one (RM0390 vector table)
	if (PinNumber <= GPIO_EXTI_PIN_MAX_0_4)
	{
		return (uint8_t)(IRQ_NO_EXTI0 + PinNumber);
	}

	if (PinNumber <= GPIO_EXTI_PIN_MAX_5_9)
	{
		return IRQ_NO_EXTI9_5;
	}

	return IRQ_NO_EXTI15_10;
}

/* @brief Reports whether pGPIOx names one of the eight STM32F446 GPIO ports. */
static bool gpio_port_valid(const GPIO_RegDef_t *pGPIOx)
{
	return (pGPIOx == GPIOA) || (pGPIOx == GPIOB) || (pGPIOx == GPIOC) ||
		(pGPIOx == GPIOD) || (pGPIOx == GPIOE) || (pGPIOx == GPIOF) ||
		(pGPIOx == GPIOG) || (pGPIOx == GPIOH);
}

/* @brief Returns the SYSCFG EXTICR port code (GPIOA=0 .. GPIOH=7). */
static uint8_t gpio_port_code(const GPIO_RegDef_t *pGPIOx)
{
	return (uint8_t)GPIO_BASEADDR_TO_CODE(pGPIOx);
}

/* @brief Rejects a pin configuration that the register fields cannot represent. */
static Status_t gpio_config_valid(const GPIO_PinConfig_t *pPinConfig)
{
	if ((pPinConfig == NULL) ||
			(pPinConfig->GPIO_PinNumber > GPIO_PIN_NO_15) ||
			(pPinConfig->GPIO_PinMode > GPIO_MODE_IT_RFT) ||
			(pPinConfig->GPIO_PinSpeed > GPIO_SPEED_HIGH) ||
			(pPinConfig->GPIO_PinPuPdControl > GPIO_PIN_PD) ||
			(pPinConfig->GPIO_PinOPType > GPIO_OP_TYPE_OD) ||
			(pPinConfig->GPIO_PinAltFunMode > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	return STATUS_OK;
}

/* @brief EXTI edge select of one line, mapped onto RTSR and FTSR. */
static Status_t gpio_exti_edge(uint8_t PinNumber, uint8_t Rising, uint8_t Falling)
{
	uint32_t line;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	line = (1U << PinNumber);
	if (Rising != 0U)
	{
		if (InsertBits(&EXTI->RTSR, line) != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}
	else if (ClearBits(&EXTI->RTSR, line) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	if (Falling != 0U)
	{
		if (InsertBits(&EXTI->FTSR, line) != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}
	else if (ClearBits(&EXTI->FTSR, line) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

/* @brief EXTI line mux, points one line at the port that owns the pin. */
static Status_t gpio_exti_mux(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	uint8_t exti_reg;
	uint8_t exti_pos;

	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	exti_reg = PinNumber / 4U;
	exti_pos = PinNumber % 4U;
	SYSCFG_PCLK_EN();
	return ModifyField(&SYSCFG->EXTICR[exti_reg], (4U * exti_pos), 4U, gpio_port_code(pGPIOx));
}

/* @brief Zeroes the EXTICR field of one line, so no port drives that EXTI input. */
static Status_t gpio_exti_mux_clear(uint8_t PinNumber)
{
	uint8_t exti_reg;
	uint8_t exti_pos;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	exti_reg = PinNumber / 4U;
	exti_pos = PinNumber % 4U;
	SYSCFG_PCLK_EN();
	return ModifyField(&SYSCFG->EXTICR[exti_reg], (4U * exti_pos), 4U, 0U);
}

/* @brief Drops triggers, interrupt and event masks, pending bit of one EXTI line. */
static Status_t gpio_exti_line_release(uint8_t PinNumber)
{
	uint32_t line;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	line = (1U << PinNumber);
	if ((ClearBits(&EXTI->RTSR, line) != STATUS_OK) ||
			(ClearBits(&EXTI->FTSR, line) != STATUS_OK) ||
			(ClearBits(&EXTI->IMR, line) != STATUS_OK) ||
			(ClearBits(&EXTI->EMR, line) != STATUS_OK))
	{
		return STATUS_ERROR;
	}

	EXTI->PR = line;
	return STATUS_OK;
}

/* @brief True when EXTICR currently selects pGPIOx for the EXTI line of PinNumber. */
static bool gpio_exti_owned_by(const GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	uint8_t exti_reg;
	uint8_t exti_pos;
	uint8_t code;

	if (!gpio_port_valid(pGPIOx) || (PinNumber > GPIO_PIN_NO_15))
	{
		return false;
	}

	exti_reg = PinNumber / 4U;
	exti_pos = PinNumber % 4U;
	code = (uint8_t)((SYSCFG->EXTICR[exti_reg] >> (4U * exti_pos)) & 0x0FU);
	return code == gpio_port_code(pGPIOx);
}

/* @brief True when the EXTI line has any trigger, interrupt, or event mask armed. */
static bool gpio_exti_line_active(uint8_t PinNumber)
{
	uint32_t line;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return false;
	}

	line = (1U << PinNumber);
	return (((EXTI->IMR | EXTI->EMR | EXTI->RTSR | EXTI->FTSR) & line) != 0U);
}

/* @brief Clears one registered callback slot under the critical section. */
static void gpio_callback_clear(uint8_t PinNumber)
{
	uint32_t primask;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return;
	}

	primask = Driver_EnterCriticalSection();
	GPIO_IRQCallbackTable[PinNumber].callback = NULL;
	GPIO_IRQCallbackTable[PinNumber].user_context = NULL;
	Driver_ExitCriticalSection(primask);
}
