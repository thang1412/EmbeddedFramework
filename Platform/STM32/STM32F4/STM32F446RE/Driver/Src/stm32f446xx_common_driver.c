/**
 * @file    stm32f446xx_common_driver.c
 * @brief   STM32F446RE common driver implementation.
 * @ingroup platform_stm32f4
 */

#include "stm32f446xx_common_driver.h"

uint32_t Driver_GetVersion(void)
{
	return (uint32_t)STM32F446XX_DRIVER_VERSION;
}

void SCB_FPUEnable(void)
{
#if defined(__arm__)
	(void)InsertBits(scb_cpacr(), SCB_CPACR_FPU_MASK);
	STM32F446_ASM_DSB();
	STM32F446_ASM_ISB();
#else
	// Host builds have no Cortex-M CPACR; SystemInit is not linked into host tests.
#endif
}

Status_t NVIC_IRQInterruptConfig(uint8_t irq_number, uint8_t enable)
{
	// IRQ 0-31 -> ISER0/ICER0, 32-63 -> ISER1/ICER1, 64-95 -> ISER2/ICER2, 96-127 -> ISER3/ICER3
	__vo uint32_t * const iser_reg[4] = { NVIC_ISER0, NVIC_ISER1, NVIC_ISER2, NVIC_ISER3 };
	__vo uint32_t * const icer_reg[4] = { NVIC_ICER0, NVIC_ICER1, NVIC_ICER2, NVIC_ICER3 };
	uint32_t bit;
	if ((irq_number > NVIC_IRQ_LINE_MAX) || ((enable != ENABLE) && (enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	bit = (1U << (irq_number % 32U));
	if (enable == ENABLE)
	{
		// ISER is write-1-to-enable; write only this line instead of a read-modify-write
		*iser_reg[irq_number / 32U] = bit;
	}
	else
	{
		// ICER is write-1-to-disable; writing zero to other bits has no effect
		*icer_reg[irq_number / 32U] = bit;
	}
	return STATUS_OK;
}

Status_t NVIC_IRQPriorityConfig(uint8_t irq_number, uint32_t irq_priority)
{
	// The NVIC helpers of this driver cover IRQ lines 0-127 (the ISER0-ISER3 range), so a
	// larger line could never be enabled and, at the top of the uint8_t range, the priority
	// byte would leave the IPR block
	if (irq_number > NVIC_IRQ_LINE_MAX)
	{
		return STATUS_INVALID_PARAM;
	}

	// A priority above the NVIC_IRQ_PRI15 limit would be truncated by the mask below into a
	// different, silently wrong priority, so it is refused instead of masked; the IRQ line is
	// left at the priority it had
	if (irq_priority > NVIC_IRQ_PRI15)
	{
		return STATUS_INVALID_PARAM;
	}

	// Each of the 4 IPR registers holds 4 priorities (one byte per IRQ line), so only the
	// byte that belongs to irq_number is written and the other 3 priorities are preserved
	__vo uint8_t *ipr_reg = ((__vo uint8_t *)NVIC_PR_BASE_ADDR) + irq_number;
	*ipr_reg = (uint8_t)((irq_priority & ((1U << NO_PR_BITS_IMPLEMENTED) - 1U))
			<< (8 - NO_PR_BITS_IMPLEMENTED));
	return STATUS_OK;
}

/* @brief Writes the reload value, clears the counter and COUNTFLAG, and starts SysTick. */
static void systick_start(uint32_t reload)
{
	*SYSTICK_CTRL = 0U;
	*SYSTICK_LOAD = reload;
	*SYSTICK_VAL = 0U;
	*SYSTICK_CTRL = (1U << SYSTICK_CTRL_CLKSOURCE) | (1U << SYSTICK_CTRL_ENABLE);
}

Status_t SysTick_Init(uint32_t reload)
{
	// LOAD is 24 bits; a larger value would be truncated and every delay would be wrong
	if ((reload == 0U) || (reload > SYSTICK_LOAD_MAX))
	{
		return STATUS_INVALID_PARAM;
	}

	systick_start(reload);
	return STATUS_OK;
}

/* @brief Counts count SysTick periods of reload+1 core cycles with the interrupt off. */
static void systick_delay(uint32_t reload, uint32_t count)
{
	if (count == 0U)
	{
		return;
	}

	systick_start(reload);

	// COUNTFLAG is read-clear, so each pass waits for one whole reload period
	while (count > 0U)
	{
		while (!(*SYSTICK_CTRL & (1U << SYSTICK_CTRL_COUNTFLAG)))
		{
		}

		count--;
	}

	*SYSTICK_CTRL &= ~(1U << SYSTICK_CTRL_ENABLE);
}

void SysTick_DelayMs(uint32_t ms)
{
	uint32_t reload;

	// HCLK is read on every call, so a clock re-configuration is picked up without a re-init
	reload = RCC_GetHCLKValue() / 1000;
	if (reload == 0U)
	{
		reload = 1U;
	}

	systick_delay(reload - 1, ms);
}

void SysTick_DelayUs(uint32_t us)
{
	uint32_t reload;

	// a clock slower than 1 MHz divides down to 0 and the reload would wrap to 0xFFFFFFFF,
	// so one count per microsecond is the floor
	reload = RCC_GetHCLKValue() / 1000000;
	if (reload == 0U)
	{
		reload = 1U;
	}

	systick_delay(reload - 1, us);
}

Status_t InsertBits(__vo uint32_t *reg, uint32_t mask)
{
	if (reg == NULL)
	{
		return STATUS_INVALID_PARAM;
	}

	*reg |= mask;
	return STATUS_OK;
}

Status_t ClearBits(__vo uint32_t *reg, uint32_t mask)
{
	if (reg == NULL)
	{
		return STATUS_INVALID_PARAM;
	}

	*reg &= ~mask;
	return STATUS_OK;
}

uint8_t GetFlagStatus(__vo uint32_t *status_reg, uint32_t flag_name)
{
	if (status_reg == NULL)
	{
		return (uint8_t)FLAG_RESET;
	}

	if ((*status_reg & flag_name) != 0U)
	{
		return (uint8_t)FLAG_SET;
	}

	return (uint8_t)FLAG_RESET;
}

Status_t ClearFlag(__vo uint32_t *status_reg, uint32_t flag_name)
{
	if ((status_reg == NULL) || (flag_name == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	*status_reg &= ~flag_name;
	return STATUS_OK;
}

Status_t WaitForFlagSet(__vo uint32_t *status_reg, uint32_t flag_name, uint32_t timeout)
{
	if ((status_reg == NULL) || (flag_name == 0U) || (timeout == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// pre-decrement, so the budget cannot wrap: the loop spends at most timeout poll checks and
	// the last one also decides, which is where a post-decrement guard silently returns OK
	while (GetFlagStatus(status_reg, flag_name) == (uint8_t)FLAG_RESET)
	{
		if (--timeout == 0U)
		{
			return STATUS_TIMEOUT;
		}
	}

	return STATUS_OK;
}

Status_t WaitForFlagReset(__vo uint32_t *status_reg, uint32_t flag_name, uint32_t timeout)
{
	if ((status_reg == NULL) || (flag_name == 0U) || (timeout == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	while (GetFlagStatus(status_reg, flag_name) == (uint8_t)FLAG_SET)
	{
		if (--timeout == 0U)
		{
			return STATUS_TIMEOUT;
		}
	}

	return STATUS_OK;
}

Status_t PeripheralClockControl(const PeripheralClock_t *table, uint32_t count, const void *peripheral, uint8_t enable)
{
	uint32_t i;
	if ((table == NULL) || (peripheral == NULL) || (count == 0U) ||
			((enable != ENABLE) && (enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. the row of this instance names the RCC register and the bit, so the if/else chain that
	// every driver used to carry is replaced by data and an unknown instance is reported here
	for (i = 0U; i < count; i++)
	{
		if (table[i].peripheral == peripheral)
		{
			if ((table[i].enable_reg == NULL) || (table[i].enable_pos >= 32U))
			{
				return STATUS_ERROR;
			}

			if (enable == ENABLE)
			{
				return InsertBits(table[i].enable_reg, (1U << table[i].enable_pos));
			}

			return ClearBits(table[i].enable_reg, (1U << table[i].enable_pos));
		}
	}

	return STATUS_INVALID_PARAM;
}

uint8_t PeripheralIsClockEnabled(const PeripheralClock_t *table, uint32_t count, const void *peripheral)
{
	uint32_t i;

	if ((table == NULL) || (peripheral == NULL) || (count == 0U))
	{
		return 0U;
	}

	// the same row match PeripheralClockControl uses, so the answer cannot drift from what it writes
	for (i = 0U; i < count; i++)
	{
		if (table[i].peripheral == peripheral)
		{
			if ((table[i].enable_reg == NULL) || (table[i].enable_pos >= 32U))
			{
				return 0U;
			}

			return (uint8_t)(((*table[i].enable_reg & (1U << table[i].enable_pos)) != 0U) ? 1U : 0U);
		}
	}

	return 0U;
}

Status_t PeripheralReset(const PeripheralClock_t *table, uint32_t count, const void *peripheral)
{
	uint32_t i;
	Status_t ret;
	if ((table == NULL) || (peripheral == NULL) || (count == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. pulse the reset bit: set then clear, so the peripheral leaves reset at its reset values
	// and is not held there until some later call clears the bit
	for (i = 0U; i < count; i++)
	{
		if (table[i].peripheral == peripheral)
		{
			if ((table[i].reset_reg == NULL) || (table[i].reset_pos >= 32U))
			{
				return STATUS_ERROR;
			}

			ret = InsertBits(table[i].reset_reg, (1U << table[i].reset_pos));
			if (ret != STATUS_OK)
			{
				return ret;
			}

			return ClearBits(table[i].reset_reg, (1U << table[i].reset_pos));
		}
	}

	return STATUS_INVALID_PARAM;
}

Status_t PeripheralEnable(__vo uint32_t *reg, uint32_t bit_pos, uint8_t enable)
{
	if ((reg == NULL) || (bit_pos >= 32U) || ((enable != ENABLE) && (enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	if (enable == ENABLE)
	{
		return InsertBits(reg, (1U << bit_pos));
	}

	return ClearBits(reg, (1U << bit_pos));
}

Status_t PeripheralControlMask(__vo uint32_t *reg, uint32_t mask, uint8_t enable)
{
	if ((reg == NULL) || (mask == 0U) || ((enable != ENABLE) && (enable != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	if (enable == ENABLE)
	{
		return InsertBits(reg, mask);
	}

	return ClearBits(reg, mask);
}

/*
 * ModifyField - write a bit field of a register in one read-modify-write,
 * clearing the field first and then ORing the value into place. Callers pass
 * the field position (not a mask) and the field width; both are validated so
 * a driver cannot silently trash neighboring bits of the register.
 * Blocking, no interrupt involvement.
 */

Status_t ModifyField(__vo uint32_t *reg, uint32_t bit_pos, uint32_t width, uint32_t value)
{
	uint32_t mask;

	if ((reg == NULL) || (width == 0U) || (width > 32U))
	{
		return STATUS_INVALID_PARAM;
	}

	// the field must end inside the register; bit_pos is checked on its own because a bit_pos near
	// UINT32_MAX would wrap bit_pos + width back into range
	if ((bit_pos >= 32U) || ((bit_pos + width) > 32U))
	{
		return STATUS_INVALID_PARAM;
	}

	// width 32 cannot be built with 1U << width (undefined), so the full mask is spelled out
	mask = (width == 32U) ? 0xFFFFFFFFU : ((1U << width) - 1U);
	if (value > mask)
	{
		return STATUS_INVALID_PARAM;
	}

	*reg = (*reg & ~(mask << bit_pos)) | ((value & mask) << bit_pos);
	return STATUS_OK;
}

/*
 * Critical section primitives (PRIMASK based)
 */

/* Nesting counter: an outer section stays masked until the matching number of exits. */

static uint32_t sCriticalSectionNesting = 0U;

/* A host build has no PRIMASK register, so the mask state lives in this variable instead */

#if !defined(__arm__)

static uint32_t sHostPrimask = 0U;

#endif

uint32_t Driver_EnterCriticalSection(void)
{
	uint32_t primask;

#if defined(__arm__)

	// read PRIMASK, then mask interrupts in one atomic instruction pair
	STM32F446_ASM_READ_PRIMASK(primask);
	STM32F446_ASM_DISABLE_IRQ();

#else

	// no PRIMASK on the host: report the state this module keeps and then mask
	primask = sHostPrimask;
	sHostPrimask = 1U;

#endif

	if (primask == 0U)
	{
		// interrupts were enabled: this level really masks them
		sCriticalSectionNesting++;
	}

	return primask;
}

void Driver_ExitCriticalSection(uint32_t primask)
{
	// only the outermost matching exit unmasks; inner levels keep PRIMASK set
	if ((primask == 0U) && (sCriticalSectionNesting > 0U))
	{
		sCriticalSectionNesting--;
	}

	// a section entered while interrupts were already disabled leaves them disabled: unmasking
	// here would re-enable an interrupt the caller had masked before Driver_EnterCriticalSection
	if ((primask == 0U) && (sCriticalSectionNesting == 0U))
	{
#if defined(__arm__)

		STM32F446_ASM_ENABLE_IRQ();

#else

		sHostPrimask = 0U;

#endif
	}
}

Status_t PeripheralDeInitAll(void)
{
	// Disable every peripheral clock on AHB1/AHB2/AHB3/APB1/APB2, including the
	// low-power enable aliases, so no peripheral can be clocked in sleep mode
	RCC->AHB1ENR = 0U;
	RCC->AHB2ENR = 0U;
	RCC->AHB3ENR = 0U;
	RCC->APB1ENR = 0U;
	RCC->APB2ENR = 0U;
	RCC->AHB1LPENR = 0U;
	RCC->AHB2LPENR = 0U;
	RCC->AHB3LPENR = 0U;
	RCC->APB1LPENR = 0U;
	RCC->APB2LPENR = 0U;

	// pulse every reset bit so all peripherals return to reset state
	RCC->AHB1RSTR = 0xFFFFFFFFU;
	RCC->AHB2RSTR = 0xFFFFFFFFU;
	RCC->AHB3RSTR = 0xFFFFFFFFU;
	RCC->APB1RSTR = 0xFFFFFFFFU;
	RCC->APB2RSTR = 0xFFFFFFFFU;
	RCC->AHB1RSTR = 0U;
	RCC->AHB2RSTR = 0U;
	RCC->AHB3RSTR = 0U;
	RCC->APB1RSTR = 0U;
	RCC->APB2RSTR = 0U;

	return STATUS_OK;
}
