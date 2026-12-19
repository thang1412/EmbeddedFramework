# Stage Gates — M1 Driver Intake

This task uses the team loop in
[../../rules/team-loop.md](../../rules/team-loop.md) and the stable roadmap in
[../../Documents/08-roadmap.md](../../Documents/08-roadmap.md).

## 1. Task lifecycle

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
                    ^                      |
                    +---- re-plan ---------+
Audit -> Merge (no-ff) -> Plan cleanup
```

M1 uses a normal task branch (`refactor/driver-intake`) and merges into
`master` with `--no-ff`.

## 2. Stage requirements

| Stage       | Required output                                                     | Evidence                                                    |
| ----------- | ------------------------------------------------------------------- | ----------------------------------------------------------- |
| Task start  | Detailed M1 plan committed first; branch and inputs recorded         | Plan commit; branch record                                  |
| Research    | Delivered project understood; inventory and migration research      | Inventory, research notes, reference-manual notes            |
| Planning    | Move boundaries, dual-IDE/test plan, audit criteria                  | This plan and acceptance criteria                            |
| Implement   | Import, CubeIDE project, Keil project, baseline test                 | Imported files, project source lists, diffs, test source      |
| Review      | Findings against rules and inventory; solo review marked            | Review evidence                                              |
| Audit       | Inventory, dual-IDE build/flash/test evidence, tag authorization    | Audit record                                                 |
| Merge       | `refactor/driver-intake` merged into `master` with `--no-ff`         | Merge commit                                                |
| Plan cleanup | Only this M1 plan deleted after merge                              | Cleanup commit                                              |

## 3. Review rules

- Prefer an independent reviewer.
- With one maintainer, perform a separate solo self-review pass and record it
  as `solo self-review`; do not label it independent.
- The review checks the diff, inventory, source list, build output, and hardware
  evidence.

## 4. M1 audit criteria

1. Inventory and migration research cover every delivered module and file.
2. Imported files are behavior-preserving; moves are verified by diff/content
   comparison and build.
3. Device header, startup, system, linker, and runtime files are placed in the
   per-MCU/Common layout, with startup/linker under their compiler/toolchain
   subdirectories and runtime under its compiler/runtime subdirectory.
4. CubeIDE and Keil reference the shared tree; no duplicate driver source.
5. The dedicated baseline test passes build gate B1-B7 in both IDEs and the
   maintainer's real-board run passes the T1-T6 checklist (T6 optional).
6. Examples build, flash, and behave as delivered (maintainer waived hardware
   example runs; build and source-toggle checks remain).
7. No framework file includes a platform or vendor header.
8. No IDE-local or build-output file is committed.
9. `driver-baseline` is created as an annotated tag on the merge commit,
   with checksum evidence, only with maintainer authorization and after audit
   PASS.
10. Commit/tag evidence and audit record are complete.

## 5. Audit record template

```text
## Audit record
- Date:
- Auditor:
- Review type: independent / solo self-review
- Inventory complete:
- Move diff/content evidence:
- CubeIDE source-list/build evidence:
- Keil source-list/build evidence:
- Baseline test evidence:
- Maintainer real-board report:
- Target flash/run evidence:
- Tag decision and authorization:
- Result: PENDING / PASS / RETURN TO REVIEW / RETURN TO IMPLEMENTATION
- Formal close reference:
- Plan cleanup reference:
- Branch disposition: left to the user
```

Result meanings:

- `PENDING`: no final maintainer decision yet.
- `PASS`: maintainer accepted the audit; merge/tag may proceed.
- `RETURN TO REVIEW` / `RETURN TO IMPLEMENTATION`: return to the named stage.

## 6. Fast path

Not applicable. M1 changes platform layout and the hardware baseline.
