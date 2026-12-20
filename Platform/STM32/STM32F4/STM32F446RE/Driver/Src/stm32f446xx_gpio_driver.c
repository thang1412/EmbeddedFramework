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

static GPIO_IRQCallbackEntry_t sGpioIrqCallbackTable[GPIO_PIN_NO_15 + 1U];

/* One entry per port: base address, AHB1 clock enable register and bit, AHB1 reset bit */
static const PeripheralClock_t sGpioClockTable[] =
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
static bool gpio_port_valid(const GPIO_RegDef_t *gpio_port);
static uint8_t gpio_port_code(const GPIO_RegDef_t *gpio_port);
static Status_t gpio_config_valid(const GPIO_PinConfig_t *pin_config);
static Status_t gpio_exti_edge(uint8_t pin_number, uint8_t rising, uint8_t falling);
static Status_t gpio_exti_mux(GPIO_RegDef_t *gpio_port, uint8_t pin_number);
static Status_t gpio_exti_mux_clear(uint8_t pin_number);
static Status_t gpio_exti_line_release(uint8_t pin_number);
static bool gpio_exti_owned_by(const GPIO_RegDef_t *gpio_port, uint8_t pin_number);
static bool gpio_exti_line_active(uint8_t pin_number);
static void gpio_callback_clear(uint8_t pin_number);

Status_t GPIO_PeripheralClockControl(GPIO_RegDef_t *gpio_port, uint8_t enable)
{
	if (!gpio_port_valid(gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	return PERIPHERAL_CLOCK_CONTROL(sGpioClockTable, gpio_port, enable);
}

Status_t GPIO_Init(GPIO_Handle_t *gpio_handle)
{
	Status_t ret;

	if ((gpio_handle == NULL) || !gpio_port_valid(gpio_handle->gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	// enable the peripheral clock, then hand the pin to the one configuration writer
	ret = GPIO_PeripheralClockControl(gpio_handle->gpio_port, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	return GPIO_PinConfigSet(gpio_handle->gpio_port, &gpio_handle->pin_config);
}

Status_t GPIO_InitMultiple(GPIO_RegDef_t *gpio_port, const GPIO_PinConfig_t *configs, uint8_t count)
{
	uint8_t i;
	Status_t ret;

	// Validate every entry before touching a register, so a bad entry leaves the port untouched
	if (!gpio_port_valid(gpio_port) || (configs == NULL) || (count == 0U) ||
			(count > GPIO_PINS_PER_PORT))
	{
		return STATUS_INVALID_PARAM;
	}

	for (i = 0U; i < count; i++)
	{
		if (gpio_config_valid(&configs[i]) != STATUS_OK)
		{
			return STATUS_INVALID_PARAM;
		}
	}

	// Enable the port clock once for all pins
	ret = GPIO_PeripheralClockControl(gpio_port, ENABLE);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	for (i = 0U; i < count; i++)
	{
		ret = GPIO_PinConfigSet(gpio_port, &configs[i]);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t GPIO_DeInit(GPIO_RegDef_t *gpio_port)
{
	uint32_t i;
	Status_t ret;

	if (!gpio_port_valid(gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	// pulse the port reset bit so every port register returns to its reset value.
	ret = PERIPHERAL_RESET(sGpioClockTable, gpio_port);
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

		if (gpio_exti_owned_by(gpio_port, pin))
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

Status_t GPIO_PinDeInit(GPIO_RegDef_t *gpio_port, uint8_t pin_number)
{
	GPIO_PinConfig_t config;
	Status_t ret;

	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. Return the pin to input mode; this also releases an owned EXTI line.
	config.pin_number = pin_number;
	config.mode = GPIO_MODE_IN;
	config.speed = GPIO_SPEED_LOW;
	config.pull = GPIO_NO_PUPD;
	config.output_type = GPIO_OP_TYPE_PP;
	config.alternate_function = 0U;
	ret = GPIO_PinConfigSet(gpio_port, &config);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//2. Clear the alternate-function field so "no alternate function" is true.
	ret = ModifyField(&gpio_port->AFR[pin_number / 8U], (4U * (pin_number % 8U)), 4U, 0U);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	//3. Only the owning port may clear the line mapping and callback. GPIOA's
	// reset EXTICR value is zero, so this condition is true for an inactive
	// GPIOA line as well; clearing an inactive line is harmless.
	if (gpio_exti_owned_by(gpio_port, pin_number))
	{
		ret = gpio_exti_line_release(pin_number);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		ret = gpio_exti_mux_clear(pin_number);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		gpio_callback_clear(pin_number);
	}

	return STATUS_OK;
}

void GPIO_DeInitAll(void)
{
	uint32_t i;

	for (i = 0U; i < (sizeof(sGpioClockTable) / sizeof(sGpioClockTable[0])); i++)
	{
		(void)GPIO_DeInit((GPIO_RegDef_t *)sGpioClockTable[i].peripheral);
	}

	for (i = 0U; i <= GPIO_PIN_NO_15; i++)
	{
		gpio_callback_clear((uint8_t)i);
	}
}

Status_t GPIO_PinConfigSet(GPIO_RegDef_t *gpio_port, const GPIO_PinConfig_t *pin_config)
{
	uint8_t pin;
	Status_t ret;
	bool owned;

	if (!gpio_port_valid(gpio_port) || (gpio_config_valid(pin_config) != STATUS_OK))
	{
		return STATUS_INVALID_PARAM;
	}

	pin = pin_config->pin_number;
	owned = gpio_exti_owned_by(gpio_port, pin);

	if (pin_config->mode <= GPIO_MODE_ANALOG)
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

		ret = ModifyField(&gpio_port->MODER, (2U * pin), 2U, (uint32_t)pin_config->mode);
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

		ret = ModifyField(&gpio_port->MODER, (2U * pin), 2U, 0U);
		if (ret != STATUS_OK)
		{
			return ret;
		}

		switch (pin_config->mode)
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

		ret = gpio_exti_mux(gpio_port, pin);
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
	ret = ModifyField(&gpio_port->OSPEEDR, (2U * pin), 2U, (uint32_t)pin_config->speed);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Pull-up/pull-down: the 2-bit PUPDR field of this pin only.
	ret = ModifyField(&gpio_port->PUPDR, (2U * pin), 2U, (uint32_t)pin_config->pull);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Output type: the 1-bit OTYPER field of this pin only.
	ret = ModifyField(&gpio_port->OTYPER, pin, 1U, (uint32_t)pin_config->output_type);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Alternate function: the 4-bit AFR field of this pin only, for ALTFN mode.
	if (pin_config->mode == GPIO_MODE_ALTFN)
	{
		ret = ModifyField(&gpio_port->AFR[pin / 8U], (4U * (pin % 8U)), 4U,
			(uint32_t)pin_config->alternate_function);
		if (ret != STATUS_OK)
		{
			return ret;
		}
	}

	return STATUS_OK;
}

Status_t GPIO_PinConfigGet(GPIO_RegDef_t *gpio_port, uint8_t pin_number, GPIO_PinConfig_t *pin_config)
{
	uint8_t moder;

	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15) || (pin_config == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	moder = (uint8_t)((gpio_port->MODER >> (2U * pin_number)) & 0x03U);
	if (moder != GPIO_MODE_IN)
	{
		pin_config->mode = moder;
	}
	else if (gpio_exti_owned_by(gpio_port, pin_number) && gpio_exti_line_active(pin_number))
	{
		// MODER reads 00 for plain input and EXTI modes; only report EXTI when
		// this port owns the line and the line actually has an interrupt mask.
		uint8_t rising = (uint8_t)((EXTI->RTSR >> pin_number) & 0x01U);
		uint8_t falling = (uint8_t)((EXTI->FTSR >> pin_number) & 0x01U);

		if ((EXTI->IMR & (1U << pin_number)) != 0U)
		{
			if ((rising != 0U) && (falling != 0U))
			{
				pin_config->mode = GPIO_MODE_IT_RFT;
			}
			else if (rising != 0U)
			{
				pin_config->mode = GPIO_MODE_IT_RT;
			}
			else if (falling != 0U)
			{
				pin_config->mode = GPIO_MODE_IT_FT;
			}
			else
			{
				pin_config->mode = GPIO_MODE_IN;
			}
		}
		else
		{
			pin_config->mode = GPIO_MODE_IN;
		}
	}
	else
	{
		pin_config->mode = GPIO_MODE_IN;
	}

	pin_config->pin_number = pin_number;
	pin_config->speed = (uint8_t)((gpio_port->OSPEEDR >> (2U * pin_number)) & 0x03U);
	pin_config->pull = (uint8_t)((gpio_port->PUPDR >> (2U * pin_number)) & 0x03U);
	pin_config->output_type = (uint8_t)((gpio_port->OTYPER >> pin_number) & 0x01U);

	if (pin_number < 8U)
	{
		pin_config->alternate_function = (uint8_t)((gpio_port->AFR[0] >> (4U * pin_number)) & 0x0FU);
	}
	else
	{
		pin_config->alternate_function = (uint8_t)((gpio_port->AFR[1] >> (4U * (pin_number - 8U))) & 0x0FU);
	}

	return STATUS_OK;
}

Status_t GPIO_PinLockMultiple(GPIO_RegDef_t *gpio_port, uint16_t pins)
{
	uint32_t mask;
	uint32_t lock_write;

	if (!gpio_port_valid(gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	mask = (uint32_t)(pins & GPIO_PINS_ALL);
	if (mask == 0U)
	{
		return STATUS_INVALID_PARAM;
	}

	// RM0390 LCKR sequence for the complete pin set in one lock operation:
	// write LCK[15:0] + LCKK=1, write LCK[15:0] with LCKK=0, write
	// LCK[15:0] + LCKK=1, then read LCKR twice and verify LCKK and the mask.
	lock_write = mask | (1U << GPIO_LCKR_LCKK);
	gpio_port->LCKR = lock_write;
	gpio_port->LCKR = mask;
	gpio_port->LCKR = lock_write;
	(void)gpio_port->LCKR;

	if (((gpio_port->LCKR & (1U << GPIO_LCKR_LCKK)) == 0U) ||
			((gpio_port->LCKR & mask) != mask))
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

uint16_t GPIO_PortRead(GPIO_RegDef_t *gpio_port)
{
	if (!gpio_port_valid(gpio_port))
	{
		return 0U;
	}

	return (uint16_t)(gpio_port->IDR & 0xFFFFU);
}

uint8_t GPIO_PinRead(GPIO_RegDef_t *gpio_port, uint8_t pin_number)
{
	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15))
	{
		return 0U;
	}

	return (uint8_t)((GPIO_PortRead(gpio_port) >> pin_number) & 0x01U);
}

uint16_t GPIO_PortGetOutputState(GPIO_RegDef_t *gpio_port)
{
	if (!gpio_port_valid(gpio_port))
	{
		return 0U;
	}

	return (uint16_t)(gpio_port->ODR & 0xFFFFU);
}

uint8_t GPIO_PinGetOutputState(GPIO_RegDef_t *gpio_port, uint8_t pin_number)
{
	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15))
	{
		return (uint8_t)GPIO_PIN_RESET;
	}

	return (uint8_t)((GPIO_PortGetOutputState(gpio_port) >> pin_number) & 0x01U);
}

Status_t GPIO_PortWrite(GPIO_RegDef_t *gpio_port, uint16_t value)
{
	if (!gpio_port_valid(gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	gpio_port->ODR = (uint32_t)value;
	return STATUS_OK;
}

Status_t GPIO_PinSetBatch(GPIO_RegDef_t *gpio_port, uint16_t mask)
{
	if (!gpio_port_valid(gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	gpio_port->BSRR = (uint32_t)mask;
	return STATUS_OK;
}

Status_t GPIO_PinResetBatch(GPIO_RegDef_t *gpio_port, uint16_t mask)
{
	if (!gpio_port_valid(gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	gpio_port->BSRR = ((uint32_t)mask << GPIO_BSRR_RESET_OFFSET);
	return STATUS_OK;
}

Status_t GPIO_PinWrite(GPIO_RegDef_t *gpio_port, uint8_t pin_number, uint8_t pin_state)
{
	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15) ||
			((pin_state != GPIO_PIN_SET) && (pin_state != GPIO_PIN_RESET)))
	{
		return STATUS_INVALID_PARAM;
	}

	if (pin_state == GPIO_PIN_SET)
	{
		return GPIO_PinSetBatch(gpio_port, (uint16_t)(1U << pin_number));
	}

	return GPIO_PinResetBatch(gpio_port, (uint16_t)(1U << pin_number));
}

Status_t GPIO_PinToggle(GPIO_RegDef_t *gpio_port, uint8_t pin_number)
{
	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	return GPIO_PinToggleMask(gpio_port, (uint16_t)(1U << pin_number));
}

Status_t GPIO_PinToggleMask(GPIO_RegDef_t *gpio_port, uint16_t mask)
{
	uint32_t primask;

	if (!gpio_port_valid(gpio_port))
	{
		return STATUS_INVALID_PARAM;
	}

	// BSRR cannot toggle; protect the ODR read-modify-write from ISR preemption.
	primask = Driver_EnterCriticalSection();
	gpio_port->ODR ^= (uint32_t)mask;
	Driver_ExitCriticalSection(primask);

	return STATUS_OK;
}

Status_t GPIO_EXTILineConfig(GPIO_RegDef_t *gpio_port, uint8_t pin_number)
{
	Status_t ret;
	bool owned;

	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	owned = gpio_exti_owned_by(gpio_port, pin_number);
	if (!owned && gpio_exti_line_active(pin_number))
	{
		return STATUS_BUSY;
	}

	if (!owned)
	{
		gpio_callback_clear(pin_number);
	}

	ret = gpio_exti_mux(gpio_port, pin_number);
	if (ret != STATUS_OK)
	{
		return ret;
	}

	// Clear any stale pending edge before the caller arms the line.
	EXTI->PR = (1U << pin_number);
	return STATUS_OK;
}

Status_t GPIO_EXTISetTrigger(uint8_t pin_number, uint8_t trigger)
{
	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	switch (trigger)
	{
	case GPIO_EXTI_TRIGGER_RISING:
		return gpio_exti_edge(pin_number, 1U, 0U);
	case GPIO_EXTI_TRIGGER_FALLING:
		return gpio_exti_edge(pin_number, 0U, 1U);
	case GPIO_EXTI_TRIGGER_RISING_FALLING:
		return gpio_exti_edge(pin_number, 1U, 1U);
	default:
		return STATUS_INVALID_PARAM;
	}
}

Status_t GPIO_GetITTrigger(uint8_t pin_number, uint8_t *trigger)
{
	uint8_t rising;
	uint8_t falling;

	if ((pin_number > GPIO_PIN_NO_15) || (trigger == NULL))
	{
		return STATUS_INVALID_PARAM;
	}

	rising = (uint8_t)((EXTI->RTSR >> pin_number) & 0x01U);
	falling = (uint8_t)((EXTI->FTSR >> pin_number) & 0x01U);
	if ((rising != 0U) && (falling != 0U))
	{
		*trigger = GPIO_EXTI_TRIGGER_RISING_FALLING;
	}
	else if (rising != 0U)
	{
		*trigger = GPIO_EXTI_TRIGGER_RISING;
	}
	else if (falling != 0U)
	{
		*trigger = GPIO_EXTI_TRIGGER_FALLING;
	}
	else
	{
		return STATUS_ERROR;
	}

	return STATUS_OK;
}

Status_t GPIO_EventPinEnable(uint8_t pin_number)
{
	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&EXTI->EMR, pin_number, ENABLE);
}

Status_t GPIO_EventPinDisable(uint8_t pin_number)
{
	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	return PeripheralEnable(&EXTI->EMR, pin_number, DISABLE);
}

Status_t GPIO_SWIERTrigger(uint8_t pin_number)
{
	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	// SWIER is write-1-to-trigger; a direct single-bit write avoids RMW races.
	EXTI->SWIER = (1U << pin_number);
	return STATUS_OK;
}

Status_t GPIO_IRQHandling(uint8_t pin_number)
{
	GPIO_IRQCallback_t callback;
	void *user_context;
	uint32_t primask;

	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	// PR is cleared by writing 1 to the pending line, and only while that line
	// is pending, so a new edge arriving meanwhile is not discarded.
	if ((EXTI->PR & (1U << pin_number)) == 0U)
	{
		return STATUS_OK;
	}

	EXTI->PR = (1U << pin_number);

	primask = Driver_EnterCriticalSection();
	callback = sGpioIrqCallbackTable[pin_number].callback;
	user_context = sGpioIrqCallbackTable[pin_number].user_context;
	Driver_ExitCriticalSection(primask);

	if (callback != NULL)
	{
		callback(user_context, pin_number);
	}
	else
	{
		GPIO_IRQCallback(pin_number);
	}

	return STATUS_OK;
}

__weak void GPIO_IRQCallback(uint8_t pin_number)
{
	(void)pin_number;
}

Status_t GPIO_RegisterIRQCallback(uint8_t pin_number, GPIO_IRQCallback_t callback,
	void *user_context)
{
	uint32_t primask;

	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	primask = Driver_EnterCriticalSection();
	sGpioIrqCallbackTable[pin_number].callback = callback;
	sGpioIrqCallbackTable[pin_number].user_context = (callback != NULL) ? user_context : NULL;
	Driver_ExitCriticalSection(primask);

	return STATUS_OK;
}

uint16_t GPIO_IRQGetPending(void)
{
	return (uint16_t)(EXTI->PR & GPIO_PINS_ALL);
}

uint8_t GPIO_IsPinLocked(GPIO_RegDef_t *gpio_port)
{
	if (!gpio_port_valid(gpio_port))
	{
		return 0U;
	}

	return (uint8_t)(((gpio_port->LCKR & (1U << GPIO_LCKR_LCKK)) != 0U) ? 1U : 0U);
}

uint8_t GPIO_IsClockEnabled(GPIO_RegDef_t *gpio_port)
{
	if (!gpio_port_valid(gpio_port))
	{
		return 0U;
	}

	return PERIPHERAL_IS_CLOCK_ENABLED(sGpioClockTable, gpio_port);
}

uint8_t GPIO_GetExtiIrqNumber(uint8_t pin_number)
{
	if (pin_number > GPIO_PIN_NO_15)
	{
		return GPIO_EXTI_IRQ_INVALID;
	}

	// pins 0-4 have one IRQ line each, 5-9 share one, 10-15 share one (RM0390 vector table)
	if (pin_number <= GPIO_EXTI_PIN_MAX_0_4)
	{
		return (uint8_t)(IRQ_NO_EXTI0 + pin_number);
	}

	if (pin_number <= GPIO_EXTI_PIN_MAX_5_9)
	{
		return IRQ_NO_EXTI9_5;
	}

	return IRQ_NO_EXTI15_10;
}

/* @brief Reports whether gpio_port names one of the eight STM32F446 GPIO ports. */
static bool gpio_port_valid(const GPIO_RegDef_t *gpio_port)
{
	return (gpio_port == GPIOA) || (gpio_port == GPIOB) || (gpio_port == GPIOC) ||
		(gpio_port == GPIOD) || (gpio_port == GPIOE) || (gpio_port == GPIOF) ||
		(gpio_port == GPIOG) || (gpio_port == GPIOH);
}

/* @brief Returns the SYSCFG EXTICR port code (GPIOA=0 .. GPIOH=7). */
static uint8_t gpio_port_code(const GPIO_RegDef_t *gpio_port)
{
	return (uint8_t)GPIO_BASEADDR_TO_CODE(gpio_port);
}

/* @brief Rejects a pin configuration that the register fields cannot represent. */
static Status_t gpio_config_valid(const GPIO_PinConfig_t *pin_config)
{
	if ((pin_config == NULL) ||
			(pin_config->pin_number > GPIO_PIN_NO_15) ||
			(pin_config->mode > GPIO_MODE_IT_RFT) ||
			(pin_config->speed > GPIO_SPEED_HIGH) ||
			(pin_config->pull > GPIO_PIN_PD) ||
			(pin_config->output_type > GPIO_OP_TYPE_OD) ||
			(pin_config->alternate_function > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	return STATUS_OK;
}

/* @brief EXTI edge select of one line, mapped onto RTSR and FTSR. */
static Status_t gpio_exti_edge(uint8_t pin_number, uint8_t rising, uint8_t falling)
{
	uint32_t line;

	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	line = (1U << pin_number);
	if (rising != 0U)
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

	if (falling != 0U)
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
static Status_t gpio_exti_mux(GPIO_RegDef_t *gpio_port, uint8_t pin_number)
{
	uint8_t exti_reg;
	uint8_t exti_pos;

	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15))
	{
		return STATUS_INVALID_PARAM;
	}

	exti_reg = pin_number / 4U;
	exti_pos = pin_number % 4U;
	SYSCFG_PCLK_EN();
	return ModifyField(&SYSCFG->EXTICR[exti_reg], (4U * exti_pos), 4U, gpio_port_code(gpio_port));
}

/* @brief Zeroes the EXTICR field of one line, so no port drives that EXTI input. */
static Status_t gpio_exti_mux_clear(uint8_t pin_number)
{
	uint8_t exti_reg;
	uint8_t exti_pos;

	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	exti_reg = pin_number / 4U;
	exti_pos = pin_number % 4U;
	SYSCFG_PCLK_EN();
	return ModifyField(&SYSCFG->EXTICR[exti_reg], (4U * exti_pos), 4U, 0U);
}

/* @brief Drops triggers, interrupt and event masks, pending bit of one EXTI line. */
static Status_t gpio_exti_line_release(uint8_t pin_number)
{
	uint32_t line;

	if (pin_number > GPIO_PIN_NO_15)
	{
		return STATUS_INVALID_PARAM;
	}

	line = (1U << pin_number);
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

/* @brief True when EXTICR currently selects gpio_port for the EXTI line of pin_number. */
static bool gpio_exti_owned_by(const GPIO_RegDef_t *gpio_port, uint8_t pin_number)
{
	uint8_t exti_reg;
	uint8_t exti_pos;
	uint8_t code;

	if (!gpio_port_valid(gpio_port) || (pin_number > GPIO_PIN_NO_15))
	{
		return false;
	}

	exti_reg = pin_number / 4U;
	exti_pos = pin_number % 4U;
	code = (uint8_t)((SYSCFG->EXTICR[exti_reg] >> (4U * exti_pos)) & 0x0FU);
	return code == gpio_port_code(gpio_port);
}

/* @brief True when the EXTI line has any trigger, interrupt, or event mask armed. */
static bool gpio_exti_line_active(uint8_t pin_number)
{
	uint32_t line;

	if (pin_number > GPIO_PIN_NO_15)
	{
		return false;
	}

	line = (1U << pin_number);
	return (((EXTI->IMR | EXTI->EMR | EXTI->RTSR | EXTI->FTSR) & line) != 0U);
}

/* @brief Clears one registered callback slot under the critical section. */
static void gpio_callback_clear(uint8_t pin_number)
{
	uint32_t primask;

	if (pin_number > GPIO_PIN_NO_15)
	{
		return;
	}

	primask = Driver_EnterCriticalSection();
	sGpioIrqCallbackTable[pin_number].callback = NULL;
	sGpioIrqCallbackTable[pin_number].user_context = NULL;
	Driver_ExitCriticalSection(primask);
}
