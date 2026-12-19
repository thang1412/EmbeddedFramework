# Documents

Architecture and engineering documentation for EmbeddedFramework. These
documents explain the **why**; [rules/](../rules/README.md) define the
**mandatory musts**; [standards/](../standards/README.md) define **how** code
and changes are written.

## Index

| Document                                                     | Content                                                             |
| ------------------------------------------------------------ | ------------------------------------------------------------------- |
| [01-architecture.md](01-architecture.md)                     | Layers, responsibilities, composition, runtime model, portability   |
| [02-layer-dependencies.md](02-layer-dependencies.md)         | Allowed dependencies, include rules, enforcement strategy           |
| [03-hal-design.md](03-hal-design.md)                         | Function-pointer HAL pattern, handles, context, testing, trade-offs |
| [04-build-system.md](04-build-system.md)                     | IDE/compiler/CMake roles, host build, build transition, ESP-IDF, CI/CD |
| [05-repository-layout.md](05-repository-layout.md)           | Directory-by-directory ownership and placement rules                |
| [06-development-workflow.md](06-development-workflow.md)     | Module migration workflow, review and hardware verification         |
| [07-decision-log.md](07-decision-log.md)                     | Accepted architecture decisions and their consequences              |
| [08-roadmap.md](08-roadmap.md)                               | Stable M0–M10 milestone sequence, dependencies, exit criteria        |
| [09-project-creation-guide.md](09-project-creation-guide.md) | Project wrappers for CubeIDE/Keil/CubeMX, new boards and MCUs       |
| [10-vendor-low-level-setup.md](10-vendor-low-level-setup.md) | Vendor CMSIS/startup/linker/runtime selection and validation       |

Milestone order lives in [08-roadmap.md](08-roadmap.md). Current execution
status, task detail, and open questions live in the active task plan under
`plans/`.

## Reading paths

New contributor:

1. [01-architecture.md](01-architecture.md)
2. [02-layer-dependencies.md](02-layer-dependencies.md)
3. [03-hal-design.md](03-hal-design.md)
4. [08-roadmap.md](08-roadmap.md)
5. [../rules/README.md](../rules/README.md)
6. [../standards/README.md](../standards/README.md)
7. [06-development-workflow.md](06-development-workflow.md)

Platform bring-up / porting:

1. [01-architecture.md](01-architecture.md) — sections 6 and 8
2. [04-build-system.md](04-build-system.md)
3. [05-repository-layout.md](05-repository-layout.md)
4. [03-hal-design.md](03-hal-design.md)
5. [09-project-creation-guide.md](09-project-creation-guide.md)
6. [10-vendor-low-level-setup.md](10-vendor-low-level-setup.md)

## Conventions

- Documents are written in English, like code identifiers and comments.
- `MUST`, `MUST NOT`, `SHOULD`, and `MAY` are used as in RFC 2119.
- Code snippets are illustrative unless they name a file and say it is final.
  The GPIO HAL API in `03-hal-design.md` is a design sample, not the frozen
  interface; M3 finalizes it.
- Every document is living. A change that alters an interface, rule, or
  decision updates the relevant document in the same pull request.
- A decision that constrains future work is recorded in
  [07-decision-log.md](07-decision-log.md), not buried in a chat or commit.
