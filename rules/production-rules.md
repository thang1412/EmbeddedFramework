# Production Rules

Mandatory. PR-01..PR-12 are stable production requirements and an index/mapping
to existing mandatory rules and standards. The referenced rules and standards
remain the normative source; this file adds only the production contract
requirements not already stated there. Existing CR/AR/BR/DR rule IDs are not
renumbered.

See
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
sections 2.5 and 9,
[../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md),
and
[../Documents/Architecture/05-architectural-decisions.md](../Documents/Architecture/05-architectural-decisions.md)
(D-044).

## PR-01 — Error handling

**Normative sources:** CR-05, CR-06, CR-19,
[../standards/error-handling.md](../standards/error-handling.md),
[../Documents/Architecture/02-hardware-abstraction.md](../Documents/Architecture/02-hardware-abstraction.md)
section 9.

**Production requirement:** Every public API MUST document its error contract:
boundary validation, every reachable `FW_Status_t`, output behavior on failure,
and the state left after failure.

## PR-02 — Thread safety

**Normative sources:** CR-07, CR-08,
[../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
sections 2 and 3,
[../standards/doxygen-comments.md](../standards/doxygen-comments.md) section 6.

**Production requirement:** Every public API MUST document its thread-safety
and reentrancy guarantee for each supported execution context. Concurrent calls
MUST be safe only where explicitly documented; an undocumented operation is
assumed Main/Task context and non-reentrant.

## PR-03 — ISR safety

**Normative sources:** CR-07, CR-08, D-027,
[../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
sections 2 and 3,
[../Documents/Architecture/02-hardware-abstraction.md](../Documents/Architecture/02-hardware-abstraction.md)
section 8,
[../standards/hal-api-standard.md](../standards/hal-api-standard.md) sections 8
and 9.

**Production requirement:** Every public API MUST classify its execution
context as Main, Task, or ISR and MUST state whether it is ISR-safe. An
operation not explicitly documented as ISR-safe is Main/Task context only.
Callback context is part of the callback contract; HAL and driver callbacks run
in ISR context and MUST defer application work.

## PR-04 — Resource ownership

**Normative sources:**
[../standards/hal-api-standard.md](../standards/hal-api-standard.md) section 6,
[../Documents/Architecture/02-hardware-abstraction.md](../Documents/Architecture/02-hardware-abstraction.md)
sections 4 and 5,
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
sections 6.3 and 10.

**Production requirement:** Every public API MUST document ownership and
lifetime for handles, contexts, buffers, callbacks, and callback
`user_context`, including whether a pointer is borrowed for the call or
retained for a longer lifetime.

## PR-05 — Memory

**Normative sources:** CR-02, CR-03, D-005,
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
section 3,
[../standards/hal-api-standard.md](../standards/hal-api-standard.md) section 6.

**Production requirement:** Static allocation is the default. APIs that need
storage MUST take caller-provided buffers, handles, or contexts with explicit
capacity and length; capacities and object sizes are fixed at build time.
Hidden threads and dynamic objects are forbidden.

## PR-06 — Initialization

**Normative sources:** CR-14, CR-19,
[../standards/hal-api-standard.md](../standards/hal-api-standard.md) section 7,
[../standards/error-handling.md](../standards/error-handling.md) sections 4 and
6,
[../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
section 6.

**Production requirement:** Every API with a lifecycle MUST document its
preconditions, initialization order, pre-initialization behavior,
re-initialization policy, and the state after failed initialization (unbound,
inactive, or safely retryable). A handle MUST NOT appear initialized after
failure, and initialization failure MUST propagate to the composition root.

## PR-07 — Configuration validation

**Normative sources:** D-016, AR-17, CR-20, BR-05, BR-12, D-043,
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
sections 2.4 and 4.4,
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
section 4,
[../standards/cmake-conventions.md](../standards/cmake-conventions.md) section
12.

**Production requirement:** Build platform configuration MUST use the explicit
dimensions `PRODUCT`, `TARGET_MCU`, `TARGET_BOARD`, `EXECUTION_ENV`,
`TOOLCHAIN`, and `FRAMEWORK_MODULES`. Configure/build validation MUST validate
supported combinations and the product's required capability set early against
the single build-visible capability source that also derives the runtime
capability descriptor; for bare-metal this is the selected platform provider
capability leaf header derived through the generic adapter capability header.
A configure/build validation failure MUST fail the configure/build step with a
clear diagnostic and a nonzero configure/build result; configure/build
validation is not a runtime API and does not return `FW_Status_t`. Runtime
configuration/API validation MUST return `FW_STATUS_INVALID_PARAM` for an
invalid parameter or configuration and `FW_STATUS_NOT_SUPPORTED` for a valid
but unsupported request. Framework logic MUST NOT select behavior with
incidental build macros or environment `#ifdef`s.

## PR-08 — Logging

**Normative sources:** CR-13,
[../standards/error-handling.md](../standards/error-handling.md) sections 4, 8,
and 9,
[../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
section 2.

**Production requirement:** Any production diagnostic/logging path MUST be an
approved abstraction outside `Framework/` with a documented context, blocking,
and ownership contract. ISRs MUST NOT log. Logging MUST NOT replace status
propagation or error handling.

## PR-09 — Testing

**Normative sources:** D-009, D-030, D-035, D-044, AR-11, AR-14, BR-13,
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
section 9,
[../standards/hal-api-standard.md](../standards/hal-api-standard.md) section 10,
[../standards/cmake-conventions.md](../standards/cmake-conventions.md) section
9.

**Production requirement:** Contracts MUST be verified in the four test tiers:
Unit (`Tests/Unit/`), Contract (`Tests/Contract/`), Platform
(`Tests/Platform/`), and Integration (`Tests/Integration/<BOARD>/`). Every
Hardware HAL and OS Interface port module MUST ship fake ops for host tests and
a shared contract suite. A backend MUST NOT be claimed supported until its
contract suite passes; contract tests MUST verify every declared capability bit
against actual ops behavior.

## PR-10 — Traceability

**Normative sources:** AR-16, BR-05, BR-12, BR-18, D-017,
[../Platform/THIRD_PARTY.md](../Platform/THIRD_PARTY.md),
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
sections 2.5 and 5,
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
section 6.

**Production requirement:** Every third-party or vendor file added under
`Platform/` MUST have source, version, modifications, and license provenance
recorded in `Platform/THIRD_PARTY.md` in the same change. Each maintained
product/target MUST document its build platform configuration dimension values,
required capability set, and selected modules/backends so the build
configuration is traceable.

## PR-11 — Portability

**Normative sources:** AR-02, AR-03, CR-16,
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
sections 4 and 10,
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
sections 1 and 6, [../standards/c/naming.md](../standards/c/naming.md).

**Production requirement:** No framework code, public header, or name may leak
a vendor, MCU, or RTOS/SDK dependency. A new MCU port changes only `Platform/`,
`BSP/`, and `Projects/`; a new execution environment changes `Platform/OS/` or
`Platform/Integrations/<SDK>/` unless an interface deficiency is accepted
through the decision process.

## PR-12 — Documentation

**Normative sources:**
[../standards/doxygen-comments.md](../standards/doxygen-comments.md),
[../standards/hal-api-standard.md](../standards/hal-api-standard.md), CR-07,
DR-04, DR-05, DR-06,
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
section 2.5.

**Production requirement:** A public API without a complete documented
contract and usage documentation is not production-ready. Public API contract
documentation MUST live in the public header and affected official documents
MUST be updated in the same change as the code.

## Enforcement

Review plus the mandatory rules and standards referenced by each PR. Mechanical
checks are added by their owning rules: naming checker, CMake target scoping,
forbidden-include scans, host tests, and shared contract suites. See
[README.md](README.md#enforcement).
