/**
 * @file    common_compiler.h
 * @brief   Portable C11 compiler abstractions.
 * @ingroup common_core
 *
 * Compiler-specific constructs belong here with a standard C11 fallback or an
 * explicit compile-time error.
 */

#ifndef COMMON_COMPILER_H
#define COMMON_COMPILER_H

/*
 * @FW_STATIC_ASSERT
 * Compile-time assertion using the C11 _Static_assert keyword. The message is
 * shown by the compiler when condition is false.
 */

#define FW_STATIC_ASSERT(condition,		message)	_Static_assert((condition), message)

#endif /* COMMON_COMPILER_H */
