/**
 * @file    stm32f446xx_compiler.h
 * @brief   STM32F446RE platform compiler abstraction.
 * @ingroup platform_stm32f4
 *
 * The MCU Driver layer cannot include Framework Common headers, so the small
 * set of compiler-specific constructs used by the register-level driver is
 * isolated here. Only the maintained GNU/Clang-compatible toolchains (GCC Arm
 * and ARMClang) are supported; any other compiler is rejected at compile time.
 */

#ifndef INC_STM32F446XX_COMPILER_H_
#define INC_STM32F446XX_COMPILER_H_

#if !defined(__GNUC__) && !defined(__clang__)
#error "STM32F446RE driver requires a GCC or Clang-compatible compiler"
#endif

/* Volatile qualifier used on memory-mapped register fields. */
#define __vo		volatile

/* Weak symbol used by the default application callback implementations. */
#define __weak		__attribute__((weak))

/* Cortex-M instruction barriers, kept behind names owned by the platform. */
#define STM32F446_ASM_ISB()		__asm volatile ("isb 0xF" : : : "memory")
#define STM32F446_ASM_DSB()		__asm volatile ("dsb 0xF" : : : "memory")
#define STM32F446_ASM_DMB()		__asm volatile ("dmb 0xF" : : : "memory")
#define STM32F446_ASM_NOP()		__asm volatile ("nop")
#define STM32F446_ASM_WFI()		__asm volatile ("wfi" : : : "memory")

/* PRIMASK read/modify primitives used by the common critical section. */
#define STM32F446_ASM_READ_PRIMASK(dst)		\
											__asm volatile ("mrs %0, primask" : "=r" (dst) : : "memory")
#define STM32F446_ASM_DISABLE_IRQ()			__asm volatile ("cpsid i" : : : "memory")
#define STM32F446_ASM_ENABLE_IRQ()			__asm volatile ("cpsie i" : : : "memory")

#endif /* INC_STM32F446XX_COMPILER_H_ */
