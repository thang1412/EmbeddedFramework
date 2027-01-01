# Documents

Architecture and engineering documentation for EmbeddedFramework. These
documents explain the **why**; [rules/](../rules/README.md) define the
**mandatory musts**; [standards/](../standards/README.md) define **how** code
and changes are written.

## Index

### Architecture

| Document                                                                          | Content                                                                                                                     |
| --------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------- |
| [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md) | Principles, layers and ports, authoritative dependency matrix, composition, execution overview, layout, quality gates       |
| [Architecture/02-hardware-abstraction.md](Architecture/02-hardware-abstraction.md) | Hardware HAL contracts, ops/handle binding, resource identity, capabilities, ISR rules, backends, fakes                    |
| [Architecture/03-os-abstraction.md](Architecture/03-os-abstraction.md)             | OS Interface modules, capabilities, bare-metal injected seams, backend header rules, mechanism/policy boundary              |
| [Architecture/04-execution-model.md](Architecture/04-execution-model.md)           | Main/Task/ISR contexts, blocking matrix, initialization lifecycle, cooperative and RTOS models, timebase, reset/update boundaries |
| [Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md) | Canonical full decision log (D-001..D-044) and ADR-01..12 crosswalk                                                         |

Concise redirect stubs are kept at the historical architecture and decision-log
paths for existing links.

### Engineering documents

| Document                                                       | Content                                                                    |
| -------------------------------------------------------------- | -------------------------------------------------------------------------- |
| [04-build-system.md](04-build-system.md)                       | IDE/compiler/CMake roles, host build, build transition, ESP-IDF, CI/CD     |
| [05-repository-layout.md](05-repository-layout.md)             | Directory-by-directory ownership and placement rules                       |
| [06-development-workflow.md](06-development-workflow.md)       | Module migration workflow, review and hardware verification                |
| [08-roadmap.md](08-roadmap.md)                                 | Stable M0–M10 milestone sequence, dependencies, exit criteria              |
| [09-project-creation-guide.md](09-project-creation-guide.md)   | Project wrappers for CubeIDE/Keil/CubeMX, new boards and MCUs              |
| [10-vendor-low-level-setup.md](10-vendor-low-level-setup.md)   | Vendor CMSIS/startup/linker/runtime selection and validation               |

Milestone order lives in [08-roadmap.md](08-roadmap.md). Current execution
status, task detail, and open questions live in the active task plan under
`plans/`.

## Reading paths

New contributor:

1. [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md)
2. [Architecture/02-hardware-abstraction.md](Architecture/02-hardware-abstraction.md)
3. [Architecture/03-os-abstraction.md](Architecture/03-os-abstraction.md)
4. [Architecture/04-execution-model.md](Architecture/04-execution-model.md)
5. [Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md)
6. [08-roadmap.md](08-roadmap.md)
7. [../rules/README.md](../rules/README.md)
8. [../standards/README.md](../standards/README.md)
9. [06-development-workflow.md](06-development-workflow.md)

Platform bring-up / porting:

1. [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md) — sections 4, 6, and 8
2. [04-build-system.md](04-build-system.md)
3. [05-repository-layout.md](05-repository-layout.md)
4. [Architecture/02-hardware-abstraction.md](Architecture/02-hardware-abstraction.md)
5. [Architecture/03-os-abstraction.md](Architecture/03-os-abstraction.md)
6. [09-project-creation-guide.md](09-project-creation-guide.md)
7. [10-vendor-low-level-setup.md](10-vendor-low-level-setup.md)

## Conventions

- Documents are written in English, like code identifiers and comments.
- `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are used as in RFC 2119.
- Code snippets are illustrative unless they name a file and say it is final.
  The GPIO binding in
  [Architecture/02-hardware-abstraction.md](Architecture/02-hardware-abstraction.md)
  is an illustrative example, not final product code.
- Every document is living. A change that alters an interface, rule, or
  decision updates the relevant document in the same pull request.
- A decision that constrains future work is recorded in
  [Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md),
  not buried in a chat or commit.
