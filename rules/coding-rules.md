# Coding Rules

Mandatory for all project-owned C code. Third-party vendor files recorded in
`Platform/THIRD_PARTY.md` keep their upstream style until adapted.
Detailed style starts at [../standards/c-coding-standard.md](../standards/c-coding-standard.md),
which links the focused topic files under `standards/c/`.

## CR-01 — C11, no unguarded compiler extensions

Code MUST compile as C11 in every maintained build. Compiler-specific
extensions are allowed only through a portable wrapper in
`common_compiler.h`, with a fallback or an explicit compile-time error.

## CR-02 — No dynamic allocation by default

Framework and platform code MUST NOT call `malloc`, `calloc`, `realloc`, or
`free` unless a decision-log entry approves a specific allocator design. APIs
that need storage take a caller-provided buffer and length.

## CR-03 — No mutable global state unless justified

Every shared object must have an explicit owner. Mutable file-scope state is
forbidden unless it is:

- Hardware state that is inherently a singleton (documented), or
- Private state encapsulated by the module with a documented lifetime and
  concurrency rule.

Prefer passing state through a context or struct.

## CR-04 — Private symbols are `static`

Every function or variable not part of the module's public API MUST be
`static`. Do not rely on naming conventions to indicate privacy.

## CR-05 — Fallible operations return a status

Public APIs that can fail MUST return a framework status. Callers MUST handle
the result. Ignoring a status with `(void)` is allowed only when:

- The API is documented as best-effort, and
- The reason is stated in a comment or the call site is a deliberate teardown
  path.

Silent failure is forbidden.

## CR-06 — Validate parameters at the API boundary

Public functions MUST validate pointers and value ranges before dereferencing
or indexing. The HAL dispatch helper validates the handle and ops table and
maps a NULL operation entry to `FW_STATUS_NOT_SUPPORTED`; the backend validates
context, resource identity, and configuration.

## CR-07 — ISR context must be explicit and safe

Every public function MUST document whether it is task-context, ISR-safe, or
ISR-only. ISR-safe functions MUST NOT block, allocate, log, call unbounded
code, or share unprotected mutable state.

## CR-08 — Shared data needs real synchronization

Data shared between an ISR and task context MUST use a critical section,
atomic access, or a lock-free protocol with documented memory ordering.
`volatile` MUST NOT be used as a substitute for synchronization; it is only for
hardware registers and flags whose semantics require it.

## CR-09 — Use fixed-width types at hardware boundaries

Use `uint8_t`, `uint16_t`, `uint32_t`, `int32_t`, `size_t`, and `bool` from
their standard headers. Use `int` for general logic only where the range is
unconstrained. Do not use plain `char` for numeric data.

## CR-10 — No magic numbers

Hardware addresses, masks, timeouts, sizes, and protocol constants MUST have
named constants (`UINT32_C(...)` where appropriate). A literal used twice is a
constant; a literal whose meaning is not obvious is a defect.

## CR-11 — Warnings are defects

New code MUST compile without warnings under the project warning profile. CI
treats warnings in framework code as errors. Do not globally disable a warning
to silence one call site; fix the code or use a narrowly scoped suppression
with a comment.

## CR-12 — No busy-wait delays in framework code

Framework and device code MUST NOT contain empty loops or vendor delay
functions. Use the OS Interface Time contract for delays and timeouts (its
platform/OS backend owns the hardware timebase/tick). Platform code may use a
documented low-level delay only during early clock initialization.

## CR-13 — No direct stdio in framework code

Framework code MUST NOT call `printf`, `puts`, `fprintf`, or `scanf`. A logging
abstraction will be added; until then, diagnostics belong to the project or a
temporary debug build that is removed before merge.

## CR-14 — Initialization is explicit

Objects MUST be initialized before use. There are no hidden constructors, lazy
singletons, or implicit hardware setup. Every init function returns a status
when it can fail, and its preconditions are documented.

## CR-15 — Include what you use

A file MUST include every header whose declarations it uses, and MUST NOT rely
on transitive includes. Public headers must be self-contained. Include only
what is needed; remove stale includes.

## CR-16 — Public names carry a layer prefix

Every non-`static` symbol MUST use its layer prefix (`App_`, `Mng_`, `Dev_`,
`HAL_`, `OS_`, `BSP_`, `FW_`, or the platform prefix such as `STM32F4_`). Do
not export generic names such as `init`, `write`, or `status`.

OS Interface public types, functions, enumerators, macros, exported ops tables
(`OS_<Backend>_<Module>_Ops`), and capability descriptors
(`OS_<Backend>_Capabilities`) carry the `OS_` prefix; see
[../standards/c/naming.md](../standards/c/naming.md) and
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md).

## CR-17 — Do not write undefined or implementation-defined behavior

Avoid:

- Signed integer overflow.
- Shifting by the width of the type or more.
- Out-of-bounds access, including one-past-end writes.
- Reading uninitialized automatic variables.
- Strict-aliasing violations.
- Casting a function pointer to an incompatible function pointer type.
- Relying on bitfield layout for hardware access.

## CR-18 — Leave no debug or dead code

Remove commented-out code, debug prints, unused files, and temporary
workarounds before merge. A deliberately retained workaround MUST be minimal,
referenced to the erratum or issue, and documented.

## CR-19 — Error paths are part of the implementation

Every status a function can return MUST be reachable by design and handled
where meaningful. Initialization failures propagate to the composition root.
Do not convert an error into a silent default.

## CR-20 — Configuration is explicit and owned

Compile-time and runtime configuration MUST live in a named configuration
header/struct owned by the platform or project. Framework logic MUST NOT depend
on incidental build-system macros. Configuration options have defaults,
documented effects, and validation.

## Enforcement

Review plus the build/test pipeline. The C style checker
`Tools/standards/check_c_style.py` mechanically checks the subset defined in
[../standards/c-coding-standard.md](../standards/c-coding-standard.md). Once CI exists, warnings, forbidden calls
(for example `malloc` in framework code), and formatting are checked
automatically. See [README.md](README.md#enforcement).
