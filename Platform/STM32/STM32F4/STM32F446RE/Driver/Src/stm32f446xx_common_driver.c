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
	(void)InsertBits(SCB_CPACR(), SCB_CPACR_FPU_MASK);
	STM32F446_ASM_DSB();
	STM32F446_ASM_ISB();
#else
	// Host builds have no Cortex-M CPACR; SystemInit is not linked into host tests.
#endif
}

Status_t NVIC_IRQInterruptConfig(uint8_t IRQNumber, uint8_t EnorDi)
{
	// IRQ 0-31 -> ISER0/ICER0, 32-63 -> ISER1/ICER1, 64-95 -> ISER2/ICER2, 96-127 -> ISER3/ICER3
	__vo uint32_t * const pISER[4] = { NVIC_ISER0, NVIC_ISER1, NVIC_ISER2, NVIC_ISER3 };
	__vo uint32_t * const pICER[4] = { NVIC_ICER0, NVIC_ICER1, NVIC_ICER2, NVIC_ICER3 };
	uint32_t bit;
	if ((IRQNumber > NVIC_IRQ_LINE_MAX) || ((EnorDi != ENABLE) && (EnorDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	bit = (1U << (IRQNumber % 32U));
	if (EnorDi == ENABLE)
	{
		// ISER is write-1-to-enable; write only this line instead of a read-modify-write
		*pISER[IRQNumber / 32U] = bit;
	}
	else
	{
		// ICER is write-1-to-disable; writing zero to other bits has no effect
		*pICER[IRQNumber / 32U] = bit;
	}
	return STATUS_OK;
}

Status_t NVIC_IRQPriorityConfig(uint8_t IRQNumber, uint32_t IRQPriority)
{
	// The NVIC helpers of this driver cover IRQ lines 0-127 (the ISER0-ISER3 range), so a
	// larger line could never be enabled and, at the top of the uint8_t range, the priority
	// byte would leave the IPR block
	if (IRQNumber > NVIC_IRQ_LINE_MAX)
	{
		return STATUS_INVALID_PARAM;
	}

	// A priority above the NVIC_IRQ_PRI15 limit would be truncated by the mask below into a
	// different, silently wrong priority, so it is refused instead of masked; the IRQ line is
	// left at the priority it had
	if (IRQPriority > NVIC_IRQ_PRI15)
	{
		return STATUS_INVALID_PARAM;
	}

	// Each of the 4 IPR registers holds 4 priorities (one byte per IRQ line), so only the
	// byte that belongs to IRQNumber is written and the other 3 priorities are preserved
	__vo uint8_t *pIPR = ((__vo uint8_t *)NVIC_PR_BASE_ADDR) + IRQNumber;
	*pIPR = (uint8_t)((IRQPriority & ((1U << NO_PR_BITS_IMPLEMENTED) - 1U))
			<< (8 - NO_PR_BITS_IMPLEMENTED));
	return STATUS_OK;
}

/* @brief Writes the reload value, clears the counter and COUNTFLAG, and starts SysTick. */
static void systick_start(uint32_t Reload)
{
	*SYSTICK_CTRL = 0U;
	*SYSTICK_LOAD = Reload;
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

/* @brief Counts Count SysTick periods of Reload+1 core cycles with the interrupt off. */
static void systick_delay(uint32_t Reload, uint32_t Count)
{
	if (Count == 0U)
	{
		return;
	}

	systick_start(Reload);

	// COUNTFLAG is read-clear, so each pass waits for one whole reload period
	while (Count > 0U)
	{
		while (!(*SYSTICK_CTRL & (1U << SYSTICK_CTRL_COUNTFLAG)))
		{
		}

		Count--;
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

Status_t InsertBits(__vo uint32_t *pReg, uint32_t Mask)
{
	if (pReg == NULL)
	{
		return STATUS_INVALID_PARAM;
	}

	*pReg |= Mask;
	return STATUS_OK;
}

Status_t ClearBits(__vo uint32_t *pReg, uint32_t Mask)
{
	if (pReg == NULL)
	{
		return STATUS_INVALID_PARAM;
	}

	*pReg &= ~Mask;
	return STATUS_OK;
}

uint8_t GetFlagStatus(__vo uint32_t *pSR, uint32_t FlagName)
{
	if (pSR == NULL)
	{
		return (uint8_t)FLAG_RESET;
	}

	if ((*pSR & FlagName) != 0U)
	{
		return (uint8_t)FLAG_SET;
	}

	return (uint8_t)FLAG_RESET;
}

Status_t ClearFlag(__vo uint32_t *pSR, uint32_t FlagName)
{
	if ((pSR == NULL) || (FlagName == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	*pSR &= ~FlagName;
	return STATUS_OK;
}

Status_t WaitForFlagSet(__vo uint32_t *pSR, uint32_t FlagName, uint32_t Timeout)
{
	if ((pSR == NULL) || (FlagName == 0U) || (Timeout == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	// pre-decrement, so the budget cannot wrap: the loop spends at most Timeout poll checks and
	// the last one also decides, which is where a post-decrement guard silently returns OK
	while (GetFlagStatus(pSR, FlagName) == (uint8_t)FLAG_RESET)
	{
		if (--Timeout == 0U)
		{
			return STATUS_TIMEOUT;
		}
	}

	return STATUS_OK;
}

Status_t WaitForFlagReset(__vo uint32_t *pSR, uint32_t FlagName, uint32_t Timeout)
{
	if ((pSR == NULL) || (FlagName == 0U) || (Timeout == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	while (GetFlagStatus(pSR, FlagName) == (uint8_t)FLAG_SET)
	{
		if (--Timeout == 0U)
		{
			return STATUS_TIMEOUT;
		}
	}

	return STATUS_OK;
}

Status_t PeriClockControl(const PeriClock_t *pTable, uint32_t Count, const void *pPeriph, uint8_t EnorDi)
{
	uint32_t i;
	if ((pTable == NULL) || (pPeriph == NULL) || (Count == 0U) ||
			((EnorDi != ENABLE) && (EnorDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. the row of this instance names the RCC register and the bit, so the if/else chain that
	// every driver used to carry is replaced by data and an unknown instance is reported here
	for (i = 0U; i < Count; i++)
	{
		if (pTable[i].pPeriph == pPeriph)
		{
			if ((pTable[i].pENR == NULL) || (pTable[i].ENPos >= 32U))
			{
				return STATUS_ERROR;
			}

			if (EnorDi == ENABLE)
			{
				return InsertBits(pTable[i].pENR, (1U << pTable[i].ENPos));
			}

			return ClearBits(pTable[i].pENR, (1U << pTable[i].ENPos));
		}
	}

	return STATUS_INVALID_PARAM;
}

uint8_t PeriIsClockEnabled(const PeriClock_t *pTable, uint32_t Count, const void *pPeriph)
{
	uint32_t i;

	if ((pTable == NULL) || (pPeriph == NULL) || (Count == 0U))
	{
		return 0U;
	}

	// the same row match PeriClockControl uses, so the answer cannot drift from what it writes
	for (i = 0U; i < Count; i++)
	{
		if (pTable[i].pPeriph == pPeriph)
		{
			if ((pTable[i].pENR == NULL) || (pTable[i].ENPos >= 32U))
			{
				return 0U;
			}

			return (uint8_t)(((*pTable[i].pENR & (1U << pTable[i].ENPos)) != 0U) ? 1U : 0U);
		}
	}

	return 0U;
}

Status_t PeriReset(const PeriClock_t *pTable, uint32_t Count, const void *pPeriph)
{
	uint32_t i;
	Status_t ret;
	if ((pTable == NULL) || (pPeriph == NULL) || (Count == 0U))
	{
		return STATUS_INVALID_PARAM;
	}

	//1. pulse the reset bit: set then clear, so the peripheral leaves reset at its reset values
	// and is not held there until some later call clears the bit
	for (i = 0U; i < Count; i++)
	{
		if (pTable[i].pPeriph == pPeriph)
		{
			if ((pTable[i].pRSTR == NULL) || (pTable[i].RSTPos >= 32U))
			{
				return STATUS_ERROR;
			}

			ret = InsertBits(pTable[i].pRSTR, (1U << pTable[i].RSTPos));
			if (ret != STATUS_OK)
			{
				return ret;
			}

			return ClearBits(pTable[i].pRSTR, (1U << pTable[i].RSTPos));
		}
	}

	return STATUS_INVALID_PARAM;
}

Status_t PeriEnable(__vo uint32_t *pReg, uint32_t Pos, uint8_t EnorDi)
{
	if ((pReg == NULL) || (Pos >= 32U) || ((EnorDi != ENABLE) && (EnorDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	if (EnorDi == ENABLE)
	{
		return InsertBits(pReg, (1U << Pos));
	}

	return ClearBits(pReg, (1U << Pos));
}

Status_t PeriControlMask(__vo uint32_t *pReg, uint32_t Mask, uint8_t EnorDi)
{
	if ((pReg == NULL) || (Mask == 0U) || ((EnorDi != ENABLE) && (EnorDi != DISABLE)))
	{
		return STATUS_INVALID_PARAM;
	}

	if (EnorDi == ENABLE)
	{
		return InsertBits(pReg, Mask);
	}

	return ClearBits(pReg, Mask);
}

/*
 * ModifyField - write a bit field of a register in one read-modify-write,
 * clearing the field first and then ORing the value into place. Callers pass
 * the field position (not a mask) and the field width; both are validated so
 * a driver cannot silently trash neighboring bits of the register.
 * Blocking, no interrupt involvement.
 */

Status_t ModifyField(__vo uint32_t *pReg, uint32_t Pos, uint32_t Width, uint32_t Value)
{
	uint32_t Mask;

	if ((pReg == NULL) || (Width == 0U) || (Width > 32U))
	{
		return STATUS_INVALID_PARAM;
	}

	// the field must end inside the register; Pos is checked on its own because a Pos near
	// UINT32_MAX would wrap Pos + Width back into range
	if ((Pos >= 32U) || ((Pos + Width) > 32U))
	{
		return STATUS_INVALID_PARAM;
	}

	// Width 32 cannot be built with 1U << Width (undefined), so the full mask is spelled out
	Mask = (Width == 32U) ? 0xFFFFFFFFU : ((1U << Width) - 1U);
	if (Value > Mask)
	{
		return STATUS_INVALID_PARAM;
	}

	*pReg = (*pReg & ~(Mask << Pos)) | ((Value & Mask) << Pos);
	return STATUS_OK;
}

/*
 * Critical section primitives (PRIMASK based)
 */

/* Nesting counter: an outer section stays masked until the matching number of exits. */

static uint32_t g_CriticalSectionNesting = 0U;

/* A host build has no PRIMASK register, so the mask state lives in this variable instead */

#if !defined(__arm__)

static uint32_t g_HostPrimask = 0U;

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
	primask = g_HostPrimask;
	g_HostPrimask = 1U;

#endif

	if (primask == 0U)
	{
		// interrupts were enabled: this level really masks them
		g_CriticalSectionNesting++;
	}

	return primask;
}

void Driver_ExitCriticalSection(uint32_t Primask)
{
	// only the outermost matching exit unmasks; inner levels keep PRIMASK set
	if ((Primask == 0U) && (g_CriticalSectionNesting > 0U))
	{
		g_CriticalSectionNesting--;
	}

	// a section entered while interrupts were already disabled leaves them disabled: unmasking
	// here would re-enable an interrupt the caller had masked before Driver_EnterCriticalSection
	if ((Primask == 0U) && (g_CriticalSectionNesting == 0U))
	{
#if defined(__arm__)

		STM32F446_ASM_ENABLE_IRQ();

#else

		g_HostPrimask = 0U;

#endif
	}
}

Status_t PeriphDeInitAll(void)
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

	// Pulse every reset bit so all peripherals return to reset state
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
