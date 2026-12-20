/**
 * @file    stm32f446xx_common_driver.h
 * @brief   STM32F446RE common driver interface.
 * @ingroup platform_stm32f4
 */

#ifndef INC_STM32F446XX_COMMON_DRIVER_H_
#define INC_STM32F446XX_COMMON_DRIVER_H_

#include "stm32f446xx.h"

/* Driver version: major.minor.patch, packed as major high, minor middle, patch low.
 * 1.0.0: EmbeddedFramework driver release. */
#define STM32F446XX_DRIVER_VERSION_MAJOR		1
#define STM32F446XX_DRIVER_VERSION_MINOR		0
#define STM32F446XX_DRIVER_VERSION_PATCH		0
#define DRIVER_VERSION_MAJOR_SHIFT				16
#define DRIVER_VERSION_MINOR_SHIFT				8
#define STM32F446XX_DRIVER_VERSION				\
												((STM32F446XX_DRIVER_VERSION_MAJOR << DRIVER_VERSION_MAJOR_SHIFT) | \
												(STM32F446XX_DRIVER_VERSION_MINOR << DRIVER_VERSION_MINOR_SHIFT) | \
												(STM32F446XX_DRIVER_VERSION_PATCH))

/*********************************************************************
 * @fn                Driver_GetVersion
 *
 * @brief             Returns the packed driver version: major << 16 | minor << 8 | patch.
 *                    The macros STM32F446XX_DRIVER_VERSION_MAJOR/MINOR/PATCH above give
 *                    the individual fields. Useful for runtime compatibility checks
 *                    between application code and this driver set.
 *
 * @return            Packed version value.
 */
uint32_t Driver_GetVersion(void);

/*
 * Cortex-M4 core helper functions
 */

/*********************************************************************
 * @fn                SCB_FPUEnable
 *
 * @brief             Grants full access to CP10 and CP11 by setting both
 *                    fields in SCB->CPACR, then completes the write with
 *                    DSB and ISB so the next floating-point instruction
 *                    sees the enabled FPU. Blocking, startup context.
 *
 * @return            None
 *
 * @Note              The Cortex-M4 FPU is disabled after reset; call this
 *                    from SystemInit or startup before any C code can
 *                    execute a floating-point instruction. The write is
 *                    privileged and has no interrupt-side effects.
 */
void SCB_FPUEnable(void);

/*
 * Shared NVIC helper functions
 */

/*********************************************************************
 * @fn                NVIC_IRQInterruptConfig
 *
 * @brief             Enables or disables one IRQ line in the NVIC through the ISER/ICER
 *                    registers. IRQ 0-31 maps to ISER0/ICER0, 32-63 to ISER1/ICER1,
 *                    64-95 to ISER2/ICER2 and 96-127 to ISER3/ICER3. Blocking, no
 *                    interrupt involvement.
 *
 * @param[in]         irq_number: IRQ line to configure, 0 to 127
 * @param[in]         enable: ENABLE sets the ISER bit, DISABLE sets the ICER bit
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a line above 127 or
 *                    enable other than ENABLE/DISABLE
 *
 * @Note              Shared by every peripheral driver; lives in common so no driver
 *                    owns NVIC logic that belongs to the Cortex-M4 core.
 */
Status_t NVIC_IRQInterruptConfig(uint8_t irq_number, uint8_t enable);

/*********************************************************************
 * @fn                NVIC_IRQPriorityConfig
 *
 * @brief             Programs the priority byte of one IRQ line in the NVIC IPR registers.
 *                    Each IPR byte holds NO_PR_BITS_IMPLEMENTED priority bits, shifted to
 *                    the upper bits of the byte; only the byte of irq_number is written, so
 *                    the other three priorities of the same IPR byte are preserved. Blocking.
 *
 * @param[in]         irq_number: IRQ line to configure, 0 to 127
 * @param[in]         irq_priority: priority, lower value means higher urgency (0 to 15)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a line above 127 or a
 *                    priority above 15
 */
Status_t NVIC_IRQPriorityConfig(uint8_t irq_number, uint32_t irq_priority);

/*
 * SysTick timer and delay helpers
 */

/*********************************************************************
 * @fn                SysTick_Init
 *
 * @brief             Configures the SysTick timer with the given reload value.
 *                    The timer uses the core clock (HCLK) and does not enable
 *                    the interrupt. Call SysTick_DelayMs / SysTick_DelayUs
 *                    after this.
 *
 * @param[in]         reload: reload value for the SysTick counter, 1 to 0xFFFFFF
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM when reload is 0 or above the
 *                    24-bit LOAD field
 *
 * @Note              LOAD is a 24-bit field, so a larger reload value would be truncated by the
 *                    hardware and the delay would be wrong; it is refused instead. The counter
 *                    runs from the core clock with the interrupt off, which is what
 *                    SysTick_DelayMs / _Us rely on. This driver owns SysTick while its delay
 *                    helpers are in use; it is a startup/test helper, not a system timebase.
 */
Status_t SysTick_Init(uint32_t reload);

/*********************************************************************
 * @fn                SysTick_DelayMs
 *
 * @brief             Blocking delay in milliseconds using SysTick.
 *                    Requires SysTick_Init to be called first with the
 *                    correct HCLK-based reload value.
 *
 * @param[in]         ms: delay in milliseconds
 *
 * @return            None
 */
void SysTick_DelayMs(uint32_t ms);

/*********************************************************************
 * @fn                SysTick_DelayUs
 *
 * @brief             Blocking delay in microseconds using SysTick.
 *
 * @param[in]         us: delay in microseconds
 *
 * @return            None
 */
void SysTick_DelayUs(uint32_t us);

/*
 * Common bitmask helpers
 */

/*********************************************************************
 * @fn                InsertBits
 *
 * @brief             Sets the bits selected by mask in *reg through a
 *                    read-modify-write OR. Blocking, no interrupt
 *                    involvement. Intended as a shared primitive so that
 *                    every driver can set register bits without inline
 *                    |= sequences.
 *
 * @param[in]         reg: pointer to the word-aligned register to modify
 * @param[in]         mask: bit mask of the bits to set (1 = set)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if reg is NULL
 *
 * @Note              No bounds check on mask; callers must keep bits in
 *                    range of the target register width.
 */
Status_t InsertBits(__vo uint32_t *reg, uint32_t mask);

/*********************************************************************
 * @fn                ClearBits
 *
 * @brief             Clears the bits selected by mask in *reg through a
 *                    read-modify-write AND with the complement. Blocking,
 *                    no interrupt involvement. Intended as a shared
 *                    primitive so that every driver can clear register
 *                    bits without inline &= ~ sequences.
 *
 * @param[in]         reg: pointer to the word-aligned register to modify
 * @param[in]         mask: bit mask of the bits to clear (1 = clear)
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if reg is NULL
 *
 * @Note              No bounds check on mask; callers must keep bits in
 *                    range of the target register width.
 */
Status_t ClearBits(__vo uint32_t *reg, uint32_t mask);

/*
 * RCC peripheral clock, reset and single-bit enable helpers
 */

/*
 * One RCC clock and reset mapping of a single peripheral instance
 */
typedef struct
{
	void			*peripheral;				// Base address of the instance, only compared, never written
	__vo uint32_t	*enable_reg;				// RCC AHB1ENR, APB1ENR or APB2ENR holding the enable bit
	__vo uint32_t	*reset_reg;					// RCC AHB1RSTR, APB1RSTR or APB2RSTR holding the reset bit
	uint32_t		enable_pos;					// Enable bit position, an RCC_AHB1ENR_BITS or APB sibling value
	uint32_t		reset_pos;					// Reset bit position, an RCC_AHB1RSTR_BITS or APB sibling value
}PeripheralClock_t;

/*********************************************************************
 * @fn                PeripheralClockControl
 *
 * @brief             Enables or disables the RCC clock of one peripheral instance through the
 *                    table row that matches peripheral. The row names the RCC enable register and
 *                    the bit position, so every driver carries only its own table and the
 *                    lookup lives here once. Blocking, no interrupt involvement.
 *
 * @param[in]         table: pointer to the driver table of PeripheralClock_t rows
 * @param[in]         count: number of rows in table, must not be 0
 * @param[in]         peripheral: base address of the peripheral instance to clock
 * @param[in]         enable: ENABLE sets the enable bit, DISABLE clears it;
 *                    any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL table or peripheral,
 *                    a count of 0, an invalid enable, or a peripheral that has no row in table
 *
 * @Note              An instance missing from the table is left untouched and reported, so a
 *                    peripheral that has no clock bit cannot silently run unclocked.
 */
Status_t PeripheralClockControl(const PeripheralClock_t *table, uint32_t count, const void *peripheral, uint8_t enable);

/*********************************************************************
 * @fn                PeripheralIsClockEnabled
 *
 * @brief             Reports whether the RCC clock of one peripheral instance is enabled. The
 *                    row of peripheral in table names the enable register and the bit position,
 *                    exactly as PeripheralClockControl uses them, so the answer cannot drift from
 *                    what the driver switches. Read-only, blocking, no interrupt involvement.
 *
 * @param[in]         table: pointer to the driver table of PeripheralClock_t rows
 * @param[in]         count: number of rows in table, must not be 0
 * @param[in]         peripheral: base address of the peripheral instance to query
 *
 * @return            1 when the clock is enabled, 0 on a NULL table or peripheral, a count of 0,
 *                    or a peripheral that has no row in table
 *
 * @Note              An instance missing from the table is reported as not clocked, for the
 *                    same reason PeripheralClockControl reports it instead of silently doing nothing.
 */
uint8_t PeripheralIsClockEnabled(const PeripheralClock_t *table, uint32_t count, const void *peripheral);

/*********************************************************************
 * @fn                PeripheralReset
 *
 * @brief             Resets one peripheral instance by pulsing the RCC reset bit of its table
 *                    row: the bit is set and cleared again in the same call, so the peripheral
 *                    leaves the call holding its reset values instead of staying in reset.
 *                    Blocking, no interrupt involvement.
 *
 * @param[in]         table: pointer to the driver table of PeripheralClock_t rows
 * @param[in]         count: number of rows in table, must not be 0
 * @param[in]         peripheral: base address of the peripheral instance to reset
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL table or peripheral,
 *                    a count of 0, or a peripheral that has no row in table
 *
 * @Note              The clock enable is not touched, the caller keeps what PeripheralClockControl
 *                    set. The peripheral has to be configured again to run after the reset.
 */
Status_t PeripheralReset(const PeripheralClock_t *table, uint32_t count, const void *peripheral);

/*********************************************************************
 * @fn                PeripheralEnable
 *
 * @brief             Sets or clears one single bit of a register through a read-modify-write,
 *                    so a driver turns its peripheral on or off without an inline if/else and
 *                    without touching the other bits of that register. Blocking, no interrupt
 *                    involvement.
 *
 * @param[in]         reg: pointer to the word-aligned register to modify
 * @param[in]         bit_pos: bit position inside *reg, never the bit mask itself
 * @param[in]         enable: ENABLE sets the bit, DISABLE clears it; any other
 *                    value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if reg is NULL,
 *                    bit_pos is outside 0..31, or enable is not ENABLE/DISABLE
 *
 * @Note              bit_pos is validated against the 32-bit register width; an
 *                    out-of-range position writes nothing.
 */
Status_t PeripheralEnable(__vo uint32_t *reg, uint32_t bit_pos, uint8_t enable);

/*********************************************************************
 * @fn                PeripheralControlMask
 *
 * @brief             Sets or clears every bit selected by mask in one register through a
 *                    read-modify-write, so a driver arms or drops a group of enable bits (the
 *                    three interrupt enables of I2C CR2, the five interrupt lines of TIM DIER)
 *                    with one call. Blocking, no interrupt involvement.
 *
 * @param[in]         reg: pointer to the word-aligned register to modify
 * @param[in]         mask: bit mask of the bits to set or clear, several may be ORed
 * @param[in]         enable: ENABLE sets the selected bits, DISABLE clears them;
 *                    any other value is rejected
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if reg is NULL,
 *                    mask is 0, or enable is not ENABLE/DISABLE
 *
 * @Note              PeripheralEnable takes a bit position and shifts it, so passing it a mask writes
 *                    every bit except the ones asked for; a multi-bit group belongs here.
 */
Status_t PeripheralControlMask(__vo uint32_t *reg, uint32_t mask, uint8_t enable);

/*
 * Single-field register write helper
 */

/*********************************************************************
 * @fn                ModifyField
 *
 * @brief             Writes one bit field of a register in a single read-modify-write:
 *                    the field is cleared and then the value is ORed into place. bit_pos is
 *                    the bit position of the field (not a mask) and width is the number
 *                    of bits the field occupies; both are validated so the write cannot
 *                    touch a bit outside the field. Blocking, no interrupt involvement.
 *
 * @param[in]         reg: pointer to the word-aligned register to modify
 * @param[in]         bit_pos: bit position of the field inside *reg
 * @param[in]         width: number of bits of the field, 1 to 32
 * @param[in]         value: field value, must fit in width bits
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM on a NULL reg, a width
 *                    outside 1 to 32, a field that does not fit inside the 32-bit register,
 *                    or a value that does not fit in width bits
 *
 * @Note              This is the shared primitive every driver uses for a field write, so
 *                    the REG &= ~(mask << bit_pos); REG |= value << bit_pos; pair exists only
 *                    there. It costs one bus access instead of two.
 */
Status_t ModifyField(__vo uint32_t *reg, uint32_t bit_pos, uint32_t width, uint32_t value);

/*
 * Common register flag helpers
 */

/*********************************************************************
 * @fn                GetFlagStatus
 *
 * @brief             Reads one status register and reports whether the
 *                    bits selected by flag_name are set. Blocking, no
 *                    interrupt involvement. Intended as a shared
 *                    primitive so that every driver can test status
 *                    flags without inline & sequences.
 *
 * @param[in]         status_reg: pointer to the status register to read
 * @param[in]         flag_name: bit mask of the flag(s) to test
 *
 * @return            FLAG_SET if any selected bit is set, FLAG_RESET
 *                    otherwise (also on NULL status_reg).
 *
 * @Note              Works on any status register (SPI_SR, USART_SR,
 *                    ADC_SR, TIM_SR, I2C_SR, …). flag_name is a bit
 *                    mask, not a bit position.
 */
uint8_t GetFlagStatus(__vo uint32_t *status_reg, uint32_t flag_name);

/*********************************************************************
 * @fn                ClearFlag
 *
 * @brief             Clears the bits selected by flag_name in one
 *                    status register through a read-modify-write AND
 *                    with the complement. Blocking, no interrupt
 *                    involvement. Intended as a shared primitive so
 *                    that every driver can clear status flags without
 *                    inline &= ~ sequences.
 *
 * @param[in]         status_reg: pointer to the status register to modify
 * @param[in]         flag_name: non-zero bit mask of the flag(s) to clear
 *
 * @return            STATUS_OK on success, STATUS_INVALID_PARAM if status_reg is NULL or flag_name is 0
 *
 * @Note              Only correct on a register whose bits are cleared by writing 0 (rc_w0:
 *                    USART SR, I2C SR1, TIM SR, ADC SR). A register cleared by writing 1
 *                    (rc_w1: EXTI PR, I2C IC2) MUST be written with the mask directly, and a
 *                    flag that needs a read sequence (USART ORE: read SR, then read DR) MUST
 *                    go through the driver-specific path.
 */
Status_t ClearFlag(__vo uint32_t *status_reg, uint32_t flag_name);

/*********************************************************************
 * @fn                WaitForFlagSet
 *
 * @brief             Polls one status register until the bits selected by flag_name are set
 *                    or the poll budget is spent. Blocking, no interrupt involvement.
 *
 * @param[in]         status_reg: pointer to the status register to poll
 * @param[in]         flag_name: bit mask of the flag(s) to wait for
 * @param[in]         timeout: poll iterations to spend before giving up, 1 to UINT32_MAX
 *
 * @return            STATUS_OK when the flag is set, STATUS_INVALID_PARAM on NULL status_reg,
 *                    flag_name 0, or timeout 0, STATUS_TIMEOUT when the budget ran out before
 *                    the flag appeared
 *
 * @Note              One iteration is a few cycles, not a millisecond, so a driver names its
 *                    budget after that unit (SPI_TIMEOUT_LOOPS). Without a bounded budget a
 *                    missing flag hangs the CPU with no way back.
 */
Status_t WaitForFlagSet(__vo uint32_t *status_reg, uint32_t flag_name, uint32_t timeout);

/*********************************************************************
 * @fn                WaitForFlagReset
 *
 * @brief             Polls one status register until the bits selected by flag_name are all
 *                    clear or the poll budget is spent. Blocking, no interrupt involvement.
 *
 * @param[in]         status_reg: pointer to the status register to poll
 * @param[in]         flag_name: bit mask of the flag(s) to wait to fall
 * @param[in]         timeout: poll iterations to spend before giving up, 1 to UINT32_MAX
 *
 * @return            STATUS_OK when the flag is clear, STATUS_INVALID_PARAM on NULL status_reg,
 *                    flag_name 0, or timeout 0, STATUS_TIMEOUT when the budget ran out while
 *                    the flag was still set
 *
 * @Note              Use this for a flag that is cleared by hardware, such as SPI_SR BSY
 *                    after SPE drops; waiting for it to be set instead would return at once.
 */
Status_t WaitForFlagReset(__vo uint32_t *status_reg, uint32_t flag_name, uint32_t timeout);

/*
 * Cortex-M4 core barriers
 */

/*********************************************************************
 * @fn                isb
 *
 * @brief             Instruction Synchronization Barrier: flushes the
 *                    processor pipeline so that every instruction after
 *                    the barrier is fetched from memory again. Use after
 *                    writing to registers that change program flow or
 *                    memory attributes.
 *
 * @return            None
 */
static inline void isb(void)
{
	STM32F446_ASM_ISB();
}

/*********************************************************************
 * @fn                dsb
 *
 * @brief             data Synchronization Barrier: completes every
 *                    explicit memory access before the barrier before
 *                    any instruction after the barrier is executed.
 *                    Use after register writes that must be visible to
 *                    subsequent code (e.g. enabling a peripheral clock
 *                    before touching its registers).
 *
 * @return            None
 */
static inline void dsb(void)
{
	STM32F446_ASM_DSB();
}

/*********************************************************************
 * @fn                dmb
 *
 * @brief             data Memory Barrier: orders memory accesses so
 *                    that no access after the barrier can be observed
 *                    before an access before it. Use between a write
 *                    and a subsequent read that depends on that write.
 *
 * @return            None
 */
static inline void dmb(void)
{
	STM32F446_ASM_DMB();
}

/*
 * Bit-banding helpers (STM32F446: SRAM 0x20000000-0x200FFFFF and
 * peripheral 0x40000000-0x4FFFFFFF are bit-banded regions)
 */

/*********************************************************************
 * @fn                bit_band
 *
 * @brief             Returns the bit-banded alias address of one bit
 *                    of one word. Bit-banding lets a single store to
 *                    the alias address set or clear one bit atomically,
 *                    with no read-modify-write and no interrupt hazard.
 *
 * @param[in]         addr: address of the word holding the bit
 * @param[in]         bit: bit number inside the word, 0 to 31
 *
 * @return            bit-banded alias address for that bit
 *
 * @Note              Only valid for addresses inside the SRAM or
 *                    peripheral bit-banding regions. No check is done;
 *                    an out-of-region address yields a harmless but
 *                    wrong alias address.
 */
static inline __vo uint32_t *bit_band(uint32_t addr, uint32_t bit)
{
	uint32_t base;
	uint32_t offset;

	if ((addr >= SRAM1_BASEADDR) && (addr < (SRAM1_BASEADDR + 0x100000)))
	{
		base = 0x22000000;
		offset = ((addr - SRAM1_BASEADDR) * 32) + (bit * 4);
	}
	else
	{
		base = 0x42000000;
		offset = ((addr - 0x40000000) * 32) + (bit * 4);
	}

	return (__vo uint32_t *)(base + offset);
}

/*********************************************************************
 * @fn                bit_band_set
 *
 * @brief             Atomically sets one bit of one word through the
 *                    bit-band alias. Equivalent to an atomic
 *                    *reg |= (1U << bit).
 *
 * @param[in]         addr: address of the word holding the bit
 * @param[in]         bit: bit number inside the word, 0 to 31
 *
 * @return            None
 */
static inline void bit_band_set(uint32_t addr, uint32_t bit)
{
	*(bit_band(addr, bit)) = 1U;
}

/*********************************************************************
 * @fn                bit_band_clear
 *
 * @brief             Atomically clears one bit of one word through the
 *                    bit-band alias. Equivalent to an atomic
 *                    *reg &= ~(1U << bit).
 *
 * @param[in]         addr: address of the word holding the bit
 * @param[in]         bit: bit number inside the word, 0 to 31
 *
 * @return            None
 */
static inline void bit_band_clear(uint32_t addr, uint32_t bit)
{
	*(bit_band(addr, bit)) = 0U;
}

/*********************************************************************
 * @fn                bit_band_get
 *
 * @brief             Reads one bit of one word through the bit-band
 *                    alias. Returns 1 if the bit is set, 0 otherwise.
 *
 * @param[in]         addr: address of the word holding the bit
 * @param[in]         bit: bit number inside the word, 0 to 31
 *
 * @return            1 if the bit is set, 0 otherwise
 */
static inline uint32_t bit_band_get(uint32_t addr, uint32_t bit)
{
	return (*(bit_band(addr, bit)) != 0U) ? 1U : 0U;
}

/*********************************************************************
 * @fn                Driver_EnterCriticalSection
 *
 * @brief             Disables interrupts by setting PRIMASK and returns
 *                    the previous PRIMASK value so the caller can restore
 *                    it with Driver_ExitCriticalSection. Nestable: every
 *                    call increments a private nesting counter, so an outer
 *                    section stays masked until the matching number of exits.
 *                    Use to protect shared driver state from ISR preemption.
 *
 * @return            Previous PRIMASK value (1 if interrupts were already
 *                    disabled, 0 if they were enabled).
 *
 * @Note              Called with interrupts enabled or disabled. The
 *                    returned value is opaque: pass it straight to
 *                    Driver_ExitCriticalSection, never inspect it.
 */
uint32_t Driver_EnterCriticalSection(void);

/*********************************************************************
 * @fn                Driver_ExitCriticalSection
 *
 * @brief             Restores PRIMASK to the value returned by the
 *                    matching Driver_EnterCriticalSection. Decrements the
 *                    nesting counter; interrupts are re-enabled only
 *                    when the counter reaches zero.
 *
 * @param[in]         primask: value previously returned by
 *                    Driver_EnterCriticalSection
 *
 * @return            None
 *
 * @Note              Must be called once for every successful
 *                    Driver_EnterCriticalSection call, in LIFO order.
 */
void Driver_ExitCriticalSection(uint32_t primask);

/*********************************************************************
 * @fn                PeripheralDeInitAll
 *
 * @brief             De-initialises every peripheral clock and reset block:
 *                    disables all peripheral clocks in RCC_AHB1ENR, RCC_AHB2ENR,
 *                    RCC_AHB3ENR, RCC_APB1ENR and RCC_APB2ENR, clears the matching
 *                    low-power enable registers, then pulses every reset bit on
 *                    those buses so all peripherals return to their reset state.
 *                    Intended for system reset / bootloader entry. Blocking.
 *
 * @return            STATUS_OK.
 */
Status_t PeripheralDeInitAll(void);

/*
 * Peripheral clock, reset and clock-state macros
 *
 * Every peripheral driver repeats the same wrapper around PeripheralClockControl,
 * PeripheralIsClockEnabled and PeripheralReset: NULL-check the port, count the rows of its
 * own clock table, call the common helper. The three macros fold the table
 * lookup into one expansion. They are used inside each driver's own .c, where
 * the table is in scope, and the public X_PeripheralClockControl function stays
 * declared in the header so application code can still call it.
 *
 * Usage inside a driver:
 *   static const PeripheralClock_t sXxxClockTable[] = { ... };
 *   return PERIPHERAL_CLOCK_CONTROL(sXxxClockTable, peripheral_regs, enable);
 *   return PERIPHERAL_IS_CLOCK_ENABLED(sXxxClockTable, peripheral_regs);
 *   return PERIPHERAL_RESET(sXxxClockTable, peripheral_regs);
 */

/*********************************************************************
 * @fn                PERIPHERAL_CLOCK_CONTROL
 *
 * @brief             Enables or disables the RCC clock of one peripheral
 *                    instance through its driver-specific clock table.
 *
 * @param[in]         table: name of the driver's PeripheralClock_t array
 * @param[in]         peripheral: base address of the peripheral instance
 * @param[in]         enable: ENABLE turns the clock on, DISABLE turns it off
 *
 * @return            STATUS_OK or a status from PeripheralClockControl
 */
#define PERIPHERAL_CLOCK_CONTROL(table,		peripheral, enable) \
											PeripheralClockControl(table, sizeof(table) / sizeof((table)[0]), peripheral, enable)

/*********************************************************************
 * @fn                PERIPHERAL_RESET
 *
 * @brief             Pulses the RCC reset of one peripheral instance
 *                    through its driver-specific clock table, so every
 *                    register of the instance returns to its reset
 *                    value. Blocking, it waits for the reset to land.
 *
 * @param[in]         table: name of the driver's PeripheralClock_t array
 * @param[in]         peripheral: base address of the peripheral instance
 *
 * @return            STATUS_OK or a status from PeripheralReset
 */
#define PERIPHERAL_RESET(table,		peripheral) \
									PeripheralReset(table, sizeof(table) / sizeof((table)[0]), (const void *)(peripheral))

/*********************************************************************
 * @fn                PERIPHERAL_IS_CLOCK_ENABLED
 *
 * @brief             Reports whether the RCC clock of one peripheral
 *                    instance is enabled, through its driver-specific
 *                    clock table. Read only.
 *
 * @param[in]         table: name of the driver's PeripheralClock_t array
 * @param[in]         peripheral: base address of the peripheral instance
 *
 * @return            1 when the clock is enabled, 0 otherwise
 */
#define PERIPHERAL_IS_CLOCK_ENABLED(table,		peripheral) \
												PeripheralIsClockEnabled(table, sizeof(table) / sizeof((table)[0]), peripheral)

#endif /* INC_STM32F446XX_COMMON_DRIVER_H_ */
