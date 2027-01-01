# C Language and Declaration Rules

Part of the [C Coding Standard](../c-coding-standard.md). Load this file when
declaring types, functions, statements, or preprocessor constructs.

- **Language:** C11
- **Error contract:** [error-handling.md](../error-handling.md)
- **HAL contract:** [hal-api-standard.md](../hal-api-standard.md)
- **OS Interface contract:** [../../Documents/Architecture/03-os-abstraction.md](../../Documents/Architecture/03-os-abstraction.md)

## Types and declarations

- Use `<stdint.h>` fixed-width types at hardware and protocol boundaries.
- Use `bool` from `<stdbool.h>`, not `int` or custom `BOOL`.
- Use `size_t` for object sizes and counts in memory APIs.
- Define an enum with explicit values when the numeric value is part of a
  protocol, register, or persisted format.
- Do not `typedef` pointer types. A pointer must be visible at the call site.
- Use `const` for input pointers and read-only data.
- Use designated initializers for structs with more than a few fields.
- Prefer returning a struct by value only for small, trivially copyable
  aggregates; use output parameters for larger values.
- `void *context` is an opaque backend boundary type. It is cast to the
  backend's private context inside the backend, never in framework code.
- Do not use bitfields to model hardware registers; use masks and shifts with
  explicit-width unsigned types.
- Do not use floating point in framework logic unless the feature requires it;
  document precision and toolchain assumptions when it is used.

## Functions and statements

- Public functions validate their parameters (CR-06).
- Fallible functions return `FW_Status_t` (see
  [error-handling.md](../error-handling.md)).
- Out parameters are written only on success unless the contract says
  otherwise; document this.
- Use early returns for error handling. `goto cleanup` is allowed for a single,
  clearly labeled cleanup path; never jump backwards.
- Every `switch` has a `default` unless the enum is exhaustively checked and
  the compiler enforces it; the default still returns or handles the error.
- Do not put assignments inside conditions. Do not use comma expressions for
  side effects.
- Parenthesize mixed operators; do not rely on reader memory of precedence.
- Use `UINT32_C(...)`, `INT32_C(...)` when a literal's type matters.
- Do not rely on implementation-defined integer conversions. Cast explicitly
  when narrowing, and validate the range first.
- Function prototypes in public headers name their parameters; this is part of
  the documentation.

## Preprocessor

- Use header guards, not `#pragma once`.
- Function-like macros: uppercase, parenthesize every parameter and the whole
  expression, and wrap multi-statement macros in `do { ... } while (0)`.
- Prefer `static inline` functions to function-like macros where both work.
- Use `#if defined(X)` rather than `#ifdef X` for composed conditions.
- Do not define macros that hijack common identifiers or keywords.
- Compile-time configuration uses named headers, not incidental build flags
  (CR-20).
- `#error` for unsupported configurations is preferable to silently compiling a
  wrong firmware.
