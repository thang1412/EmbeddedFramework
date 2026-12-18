/**
 * @file    stm32f446xx_gpio_driver.c
 * @brief   STM32F446RE GPIO driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_gpio_driver.h"

/*
 * Per-pin interrupt callback table
 */

/* One callback slot per EXTI line; NULL means "use the weak default" */

static GPIO_IRQCallback_t GPIO_IRQCallbackTable[GPIO_PIN_NO_15 + 1U];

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

Status_t GPIO_PeriClockControl(GPIO_RegDef_t *pGPIOx, uint8_t EnorDi)
{
	// a NULL port has no row in the table, so the boundary is validated here
	if (pGPIOx == NULL)
	{
		return STATUS_ERROR;
	}

	return PERIPH_CLOCK_CONTROL(GPIO_ClockTable, pGPIOx, EnorDi);
}

/* Internal helpers, defined at the bottom of this file in AGENTS.md section 5 order.
 * Declared here because the public API above calls them before their definitions. */

static Status_t gpio_config_valid(const GPIO_PinConfig_t *pPinConfig);
static Status_t gpio_exti_edge(uint8_t PinNumber, uint8_t Rising, uint8_t Falling);
static Status_t gpio_exti_mux(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber);
static Status_t gpio_exti_mux_clear(uint8_t PinNumber);
static Status_t gpio_exti_line_release(uint8_t PinNumber);

Status_t GPIO_Init(GPIO_Handle_t *pGPIOHandle)
{
	if (pGPIOHandle == NULL)
	{
		return STATUS_ERROR;
	}

	// enable the peripheral clock, then hand the pin to the one configuration writer
	if (GPIO_PeriClockControl(pGPIOHandle->pGPIOx, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return GPIO_PinConfigSet(pGPIOHandle->pGPIOx, &pGPIOHandle->GPIO_PinConfig);
}

Status_t GPIO_InitMultiple(GPIO_RegDef_t *pGPIOx, const GPIO_PinConfig_t *pConfigs, uint8_t Count)
{
	uint8_t i;

	// Validate every entry before touching a register, so a bad entry leaves the port untouched
	if ((pGPIOx == NULL) || (pConfigs == NULL) || (Count == 0U) || (Count > GPIO_PINS_PER_PORT))
	{
		return STATUS_ERROR;
	}

	for (i = 0U; i < Count; i++)
	{
		if (gpio_config_valid(&pConfigs[i]) != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}

	// Enable the port clock once for all pins
	if (GPIO_PeriClockControl(pGPIOx, ENABLE) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	for (i = 0U; i < Count; i++)
	{
		if (GPIO_PinConfigSet(pGPIOx, &pConfigs[i]) != STATUS_OK)
		{
			return STATUS_ERROR;
		}

	}

	return STATUS_OK;
}

Status_t GPIO_DeInit(GPIO_RegDef_t *pGPIOx)
{
	uint32_t i;
	uint8_t portcode;
	Status_t ret;

	if (pGPIOx == NULL)
	{
		return STATUS_ERROR;
	}

	//1. pulse the AHB1 reset bit of the port, so every register of the port is back at its
	// reset value before the EXTI bookkeeping below runs
	ret = PERIPH_RESET(GPIO_ClockTable, pGPIOx);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Clear the SYSCFG EXTICR port mapping of every pin of this port together with the EXTI
	// configuration the line still holds. The port code is read before the field is zeroed, so
	// the test of the loop still matches; a de-initialized pin must not raise an EXTI
	// interrupt, neither through its former port nor through a pending edge.
	portcode = GPIO_BASEADDR_TO_CODE(pGPIOx);
	SYSCFG_PCLK_EN();
	for (i = 0; i < GPIO_PINS_PER_PORT; i++)
	{
		uint8_t reg = (uint8_t)(i / 4);
		uint8_t pos = (uint8_t)(i % 4);

		if (((SYSCFG->EXTICR[reg] >> (4 * pos)) & 0x0F) == portcode)
		{
			if ((gpio_exti_mux_clear((uint8_t)i) != STATUS_OK) ||
					(gpio_exti_line_release((uint8_t)i) != STATUS_OK))
			{
				return STATUS_ERROR;
			}
		}
	}

	return STATUS_OK;
}

Status_t GPIO_PinDeInit(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	GPIO_PinConfig_t config;

	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_ERROR;
	}

	//1. mode input, speed low, no pull, push-pull and no alternate function
	config.GPIO_PinNumber = PinNumber;
	config.GPIO_PinMode = GPIO_MODE_IN;
	config.GPIO_PinSpeed = GPIO_SPEED_LOW;
	config.GPIO_PinPuPdControl = GPIO_NO_PUPD;
	config.GPIO_PinOPType = GPIO_OP_TYPE_PP;
	config.GPIO_PinAltFunMode = 0U;
	if (GPIO_PinConfigSet(pGPIOx, &config) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//2. GPIO_PinConfigSet writes AFR only for an alternate-function pin, so the field is cleared
	// here to make "no alternate function" true
	if (ModifyField(&pGPIOx->AFR[PinNumber / 8], (4 * (PinNumber % 8)), 4U, 0U) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//3. drop the SYSCFG EXTICR port mapping of this pin
	if (gpio_exti_mux_clear(PinNumber) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//4. disable the EXTI line of this pin
	if (gpio_exti_line_release(PinNumber) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//5. drop the registered callback, so a stale one cannot run after re-initialisation
	GPIO_IRQCallbackTable[PinNumber] = NULL;

	return STATUS_OK;
}

void GPIO_DeInitAll(void)
{
	uint32_t i;
	for (i = 0; i < sizeof(GPIO_ClockTable) / sizeof(GPIO_ClockTable[0]); i++)
	{
		if (GPIO_DeInit((GPIO_RegDef_t *)GPIO_ClockTable[i].pPeriph) != STATUS_OK)
		{
			return;
		}
	}

	// Drop every registered callback: after a full de-initialisation no pin
	// should still invoke a stale callback.
	for (i = 0; i <= GPIO_PIN_NO_15; i++)
	{
		GPIO_IRQCallbackTable[i] = NULL;
	}
}

Status_t GPIO_PinConfigSet(GPIO_RegDef_t *pGPIOx, const GPIO_PinConfig_t *pPinConfig)
{
	uint8_t pin;
	Status_t ret;

	// nothing is configured on an invalid request
	if ((pGPIOx == NULL) || (gpio_config_valid(pPinConfig) != STATUS_OK))
	{
		return STATUS_ERROR;
	}

	pin = pPinConfig->GPIO_PinNumber;

	//1. mode: values 0-3 go straight into MODER, 4-6 hand the pin to the EXTI line
	if (pPinConfig->GPIO_PinMode <= GPIO_MODE_ANALOG)
	{
		if (ModifyField(&pGPIOx->MODER, (2 * pin), 2U, (uint32_t)pPinConfig->GPIO_PinMode) != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}
	else
	{
		// interrupt mode: the pin stays an input (MODER = 00), the EXTI line does the detection
		if (ModifyField(&pGPIOx->MODER, (2 * pin), 2U, 0U) != STATUS_OK)
		{
			return STATUS_ERROR;
		}

		switch (pPinConfig->GPIO_PinMode)
		{
		case GPIO_MODE_IT_FT:
			ret = gpio_exti_edge(pin, 0U, 1U);
			break;
		case GPIO_MODE_IT_RT:
			ret = gpio_exti_edge(pin, 1U, 0U);
			break;
		default: /* GPIO_MODE_IT_RFT */
			ret = gpio_exti_edge(pin, 1U, 1U);
			break;
		}

		if ((ret != STATUS_OK) || (gpio_exti_mux(pGPIOx, pin) != STATUS_OK))
		{
			return STATUS_ERROR;
		}

		// clear a stale pending edge before unmasking the line in IMR
		EXTI->PR = (1U << pin);
		EXTI->IMR |= (1U << pin);
	}

	//2. speed: the 2-bit OSPEEDR field of this pin only
	if (ModifyField(&pGPIOx->OSPEEDR, (2 * pin), 2U, (uint32_t)pPinConfig->GPIO_PinSpeed) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//3. pull-up/pull-down: the 2-bit PUPDR field of this pin only
	if (ModifyField(&pGPIOx->PUPDR, (2 * pin), 2U, (uint32_t)pPinConfig->GPIO_PinPuPdControl) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//4. output type: the 1-bit OTYPER field of this pin only
	if (ModifyField(&pGPIOx->OTYPER, pin, 1U, (uint32_t)pPinConfig->GPIO_PinOPType) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	//5. alternate function: the 4-bit AFR field of this pin only, and only for GPIO_MODE_ALTFN
	if (pPinConfig->GPIO_PinMode == GPIO_MODE_ALTFN)
	{
		if (ModifyField(&pGPIOx->AFR[pin / 8], (4 * (pin % 8)), 4U,
				(uint32_t)pPinConfig->GPIO_PinAltFunMode) != STATUS_OK)
		{
			return STATUS_ERROR;
		}
	}

	return STATUS_OK;
}

Status_t GPIO_PinConfigGet(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber, GPIO_PinConfig_t *pPinConfig)
{
	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15) || (pPinConfig == NULL))
	{
		return STATUS_ERROR;
	}

	pPinConfig->GPIO_PinNumber = PinNumber;

	// Mode: read MODER, but MODER reads 00 for every EXTI edge mode so we must
	// disambiguate through EXTI->RTSR/FTSR when MODER == 00.

	uint8_t moder = (uint8_t)((pGPIOx->MODER >> (2 * PinNumber)) & 0x03);
	if (moder != GPIO_MODE_IN)
	{
		pPinConfig->GPIO_PinMode = moder;
	}
	else
	{
		// MODER == 00 could be plain input or any EXTI edge mode.
		if ((EXTI->RTSR & (1U << PinNumber)) != 0U)
		{
			if ((EXTI->FTSR & (1U << PinNumber)) != 0U)
			{
				pPinConfig->GPIO_PinMode = GPIO_MODE_IT_RFT;
			}
			else
			{
				pPinConfig->GPIO_PinMode = GPIO_MODE_IT_RT;
			}

		}
		else if ((EXTI->FTSR & (1U << PinNumber)) != 0U)
		{
			pPinConfig->GPIO_PinMode = GPIO_MODE_IT_FT;
		}
		else
		{
			pPinConfig->GPIO_PinMode = GPIO_MODE_IN;
		}

	}

	// Speed: 2-bit OSPEEDR field
	pPinConfig->GPIO_PinSpeed = (uint8_t)((pGPIOx->OSPEEDR >> (2 * PinNumber)) & 0x03);

	// Pull: 2-bit PUPDR field
	pPinConfig->GPIO_PinPuPdControl = (uint8_t)((pGPIOx->PUPDR >> (2 * PinNumber)) & 0x03);

	// Output type: 1-bit OTYPER field
	pPinConfig->GPIO_PinOPType = (uint8_t)((pGPIOx->OTYPER >> PinNumber) & 0x01);

	// Alternate function: 4-bit AFR field
	if (PinNumber < 8U)
	{
		pPinConfig->GPIO_PinAltFunMode = (uint8_t)((pGPIOx->AFR[0] >> (4 * PinNumber)) & 0x0F);
	}
	else
	{
		pPinConfig->GPIO_PinAltFunMode = (uint8_t)((pGPIOx->AFR[1] >> (4 * (PinNumber - 8U))) & 0x0F);
	}

	return STATUS_OK;
}

Status_t GPIO_PinLockMultiple(GPIO_RegDef_t *pGPIOx, uint16_t Pins)
{
	if (pGPIOx == NULL)
	{
		return STATUS_ERROR;
	}

	// Keep only pins 0-15 of the mask
	Pins &= GPIO_PINS_ALL;

	// Nothing to lock: LCKK state from a prior operation must not fail us.
	if (Pins == 0U)
	{
		return STATUS_OK;
	}

	// Apply the LCKR lock sequence for every selected pin, one after another.
	// For each pin: LCKy=1,LCKK=1 -> LCKy=1,LCKK=0 -> LCKy=1,LCKK=1
	for (uint8_t pin = 0; pin <= GPIO_PIN_NO_15; pin++)
	{
		if ((Pins & (1U << pin)) == 0U)
		{
			continue;
		}

		uint32_t temp = (1U << pin);
		pGPIOx->LCKR = temp | (1U << GPIO_LCKR_LCKK);
		pGPIOx->LCKR = temp;
		pGPIOx->LCKR = temp | (1U << GPIO_LCKR_LCKK);

		// Confirm this pin's lock actually took effect: LCKK must read back as 1
		if ((pGPIOx->LCKR & (1U << GPIO_LCKR_LCKK)) == 0U)
		{
			return STATUS_ERROR;
		}
	}

	return STATUS_OK;
}

uint16_t GPIO_PortRead(GPIO_RegDef_t *pGPIOx)
{
	if (pGPIOx == NULL)
	{
		return 0U;
	}

	return (uint16_t)(pGPIOx->IDR & 0xFFFF);
}

uint8_t GPIO_PinRead(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	// Wrapper: a single-pin read is just one bit of the port read.
	// GPIO_PortRead does the real job: NULL check and the IDR read.
	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15))
	{
		return 0U;
	}

	return (uint8_t)((GPIO_PortRead(pGPIOx) >> PinNumber) & 0x01);
}

uint16_t GPIO_PortGetOutputState(GPIO_RegDef_t *pGPIOx)
{
	uint16_t value;

	// a NULL port would fault on the read of ODR
	if (pGPIOx == NULL)
	{
		return GPIO_PIN_RESET;
	}

	value = (uint16_t)pGPIOx->ODR;
	return value;
}

uint8_t GPIO_PinGetOutputState(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	// a single-pin read is one bit of the port read, so the ODR access lives in one place
	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15))
	{
		return (uint8_t)GPIO_PIN_RESET;
	}

	return (uint8_t)((GPIO_PortGetOutputState(pGPIOx) >> PinNumber) & 0x01);
}

Status_t GPIO_PortWrite(GPIO_RegDef_t *pGPIOx, uint16_t Value)
{
	if (pGPIOx == NULL)
	{
		return STATUS_ERROR;
	}

	pGPIOx->ODR = (uint32_t)Value;

	return STATUS_OK;
}

Status_t GPIO_PinSetBatch(GPIO_RegDef_t *pGPIOx, uint16_t Mask)
{
	if (pGPIOx == NULL)
	{
		return STATUS_ERROR;
	}

	pGPIOx->BSRR = (uint32_t)Mask;

	return STATUS_OK;
}

Status_t GPIO_PinResetBatch(GPIO_RegDef_t *pGPIOx, uint16_t Mask)
{
	if (pGPIOx == NULL)
	{
		return STATUS_ERROR;
	}

	// cast before the shift: Mask is uint16_t, so Mask << 16 would reach the sign bit of int
	pGPIOx->BSRR = ((uint32_t)Mask << GPIO_BSRR_RESET_OFFSET);

	return STATUS_OK;
}

Status_t GPIO_PinWrite(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber, uint8_t PinState)
{
	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_ERROR;
	}

	// Delegate to the batch API: single-pin write is a mask with exactly one bit set
	if (PinState == GPIO_PIN_SET)
	{
		return GPIO_PinSetBatch(pGPIOx, (uint16_t)(1U << PinNumber));
	}

	return GPIO_PinResetBatch(pGPIOx, (uint16_t)(1U << PinNumber));
}

Status_t GPIO_PinToggle(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_ERROR;
	}

	return GPIO_PinToggleMask(pGPIOx, (uint16_t)(1U << PinNumber));
}

Status_t GPIO_PinToggleMask(GPIO_RegDef_t *pGPIOx, uint16_t Mask)
{
	if (pGPIOx == NULL)
	{
		return STATUS_ERROR;
	}

	// BSRR cannot toggle, so ODR is read-modify-written: the mask keeps the write partial
	pGPIOx->ODR ^= (uint32_t)Mask;

	return STATUS_OK;
}

Status_t GPIO_EXTILineConfig(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_ERROR;
	}

	// point the EXTI line at this port
	if (gpio_exti_mux(pGPIOx, PinNumber) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	// clear any stale pending edge on this line
	EXTI->PR = (1U << PinNumber);

	return STATUS_OK;
}

Status_t GPIO_EXTISetTrigger(uint8_t PinNumber, uint8_t Trigger)
{
	Status_t ret;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	switch (Trigger)
	{
	case GPIO_EXTI_TRIGGER_RISING:
		ret = gpio_exti_edge(PinNumber, 1U, 0U);
		break;
	case GPIO_EXTI_TRIGGER_FALLING:
		ret = gpio_exti_edge(PinNumber, 0U, 1U);
		break;
	case GPIO_EXTI_TRIGGER_RISING_FALLING:
		ret = gpio_exti_edge(PinNumber, 1U, 1U);
		break;
	default:
		return STATUS_ERROR;
	}

	return ret;
}

Status_t GPIO_GetITTrigger(uint8_t PinNumber, uint8_t *pTrigger)
{
	if ((PinNumber > GPIO_PIN_NO_15) || (pTrigger == NULL))
	{
		return STATUS_ERROR;
	}

	uint8_t rising = (uint8_t)((EXTI->RTSR >> PinNumber) & 0x01);
	uint8_t falling = (uint8_t)((EXTI->FTSR >> PinNumber) & 0x01);
	if (rising != 0U && falling != 0U)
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
		return STATUS_ERROR; /* no trigger edge configured on this line */
	}

	return STATUS_OK;
}

Status_t GPIO_EventPinEnable(uint8_t PinNumber)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	// EMR is a plain read-write register, so one bit position is one PeriEnable call
	return PeriEnable(&EXTI->EMR, PinNumber, ENABLE);
}

Status_t GPIO_EventPinDisable(uint8_t PinNumber)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	return PeriEnable(&EXTI->EMR, PinNumber, DISABLE);
}

Status_t GPIO_SWIERTrigger(uint8_t PinNumber)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	return PeriEnable(&EXTI->SWIER, PinNumber, ENABLE);
}

Status_t GPIO_IRQHandling(uint8_t PinNumber)
{
	// only EXTI lines 0-15 are pin lines
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	// PR is cleared by writing 1 to the bit of the line, and only while that line is pending, so
	// an edge that arrives meanwhile is not thrown away. A line that is not pending did not raise
	// this call, so it reports nothing to the application either
	if ((EXTI->PR & (1U << PinNumber)) == 0U)
	{
		return STATUS_OK;
	}

	EXTI->PR = (1U << PinNumber);

	// application hook: per-pin registered callback, falling back to the weak default
	if (GPIO_IRQCallbackTable[PinNumber] != NULL)
	{
		GPIO_IRQCallbackTable[PinNumber](PinNumber);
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

Status_t GPIO_RegisterIRQCallback(uint8_t PinNumber, GPIO_IRQCallback_t pCallback)
{
	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	GPIO_IRQCallbackTable[PinNumber] = pCallback;
	return STATUS_OK;
}

uint16_t GPIO_IRQGetPending(void)
{
	return (uint16_t)(EXTI->PR & GPIO_PINS_ALL);
}

uint8_t GPIO_IsPinLocked(GPIO_RegDef_t *pGPIOx)
{
	if (pGPIOx == NULL)
	{
		return 0U;
	}

	return (uint8_t)((pGPIOx->LCKR & (1U << GPIO_LCKR_LCKK)) != 0U ? 1U : 0U);
}

uint8_t GPIO_IsClockEnabled(GPIO_RegDef_t *pGPIOx)
{
	if (pGPIOx == NULL)
	{
		return 0U;
	}

	// the table row that PeriClockControl writes is the only place the enable bit is named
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

/* @brief Rejects a pin configuration that the register fields cannot represent */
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
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

/* @brief EXTI edge select of one line, the three modes map onto RTSR and FTSR */
static Status_t gpio_exti_edge(uint8_t PinNumber, uint8_t Rising, uint8_t Falling)
{
	uint32_t line = (1U << PinNumber);

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	if (Rising != 0U)
	{
		EXTI->RTSR |= line;
	}
	else if (ClearBits(&EXTI->RTSR, line) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	if (Falling != 0U)
	{
		EXTI->FTSR |= line;
	}
	else if (ClearBits(&EXTI->FTSR, line) != STATUS_OK)
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

/* @brief EXTI line mux, points one line at the port that owns the pin */
static Status_t gpio_exti_mux(GPIO_RegDef_t *pGPIOx, uint8_t PinNumber)
{
	uint8_t exti_reg;
	uint8_t exti_pos;

	if ((pGPIOx == NULL) || (PinNumber > GPIO_PIN_NO_15))
	{
		return STATUS_ERROR;
	}

	// four lines per EXTICR register, four bits per line
	exti_reg = PinNumber / 4;
	exti_pos = PinNumber % 4;

	SYSCFG_PCLK_EN();
	return ModifyField(&SYSCFG->EXTICR[exti_reg], (4 * exti_pos), 4U, GPIO_BASEADDR_TO_CODE(pGPIOx));
}

/* @brief Zeroes the EXTICR field of one line, so no port drives that EXTI input any more */
static Status_t gpio_exti_mux_clear(uint8_t PinNumber)
{
	uint8_t exti_reg;
	uint8_t exti_pos;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	// four lines per EXTICR register, four bits per line
	exti_reg = PinNumber / 4;
	exti_pos = PinNumber % 4;

	SYSCFG_PCLK_EN();
	return ModifyField(&SYSCFG->EXTICR[exti_reg], (4 * exti_pos), 4U, 0U);
}

/* @brief Drops the trigger edges, the interrupt mask and the pending bit of one EXTI line */
static Status_t gpio_exti_line_release(uint8_t PinNumber)
{
	uint32_t line;

	if (PinNumber > GPIO_PIN_NO_15)
	{
		return STATUS_ERROR;
	}

	line = (1U << PinNumber);

	if ((ClearBits(&EXTI->RTSR, line) != STATUS_OK) ||
			(ClearBits(&EXTI->FTSR, line) != STATUS_OK) ||
			(ClearBits(&EXTI->IMR, line) != STATUS_OK))
	{
		return STATUS_ERROR;
	}

	EXTI->PR = line; /* write 1 to clear any pending edge */

	return STATUS_OK;
}
