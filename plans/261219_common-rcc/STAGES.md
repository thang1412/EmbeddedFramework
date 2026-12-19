# Stage Gates — M2 Common Foundation and RCC Baseline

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

M2 uses a normal task branch (`feature/common-rcc-baseline`) and merges into
`master` with `--no-ff`.

## 2. Stage requirements

| Stage       | Required output                                                     | Evidence                                                    |
| ----------- | ------------------------------------------------------------------- | ----------------------------------------------------------- |
| Task start  | Detailed M2 plan committed first; branch and BR-19 baseline recorded | Plan commit; baseline build logs/checksums                  |
| Research    | OD-02/OD-04 proposals; clock-tree citations; host test method       | Decision-log entries, research notes                        |
| Planning    | API boundaries, failure policy, tests, acceptance criteria          | This plan and project/architecture updates                  |
| Implement   | Common foundation, host tests, platform clock API, integration      | Source, tests, build logs                                   |
| Review      | Findings against rules, status, context, ownership, tests, docs     | Review evidence                                             |
| Audit       | M2-A and M2-B exit criteria verified with concrete evidence         | Audit record                                                |
| Merge       | `feature/common-rcc-baseline` merged into `master` with `--no-ff`   | Merge commit                                                |
| Plan cleanup | Only this M2 plan deleted after merge confirmation                  | Cleanup commit                                              |

## 3. Review rules

- Prefer an independent reviewer.
- With one maintainer, perform a separate solo self-review pass and record it
  as `solo self-review`; do not label it independent.
- The review checks the diff, layer boundaries, status/error behavior,
  assertion/config behavior, clock-tree and failure logic, tests, build
  output, and hardware evidence where applicable.

## 4. M2 audit criteria

1. OD-02 is resolved with maintainer approval and exactly one framework status
   type exists in Common.
2. The assertion/panic/configuration boundary needed by M2-A is resolved and
   documented.
3. Common compiles as C11 on host and STM32 target with 0 errors and 0
   warnings; host tests pass.
4. No HAL interface defines a private status enum; the status contract is
   ready for the first HAL slice.
5. Clock initialization is an explicit platform API returning the framework
   status; PLL lock/timeout is handled with no silent HSI fallback.
6. Failure behavior documents CPU clock, peripheral clocks, retry policy, and
   safe state.
7. The board boots at the documented system frequency and is verified on
   target with recorded evidence.
8. RCC remains platform-specific and does not depend on HAL GPIO or upper
   layers; Framework includes no platform/vendor headers.
9. Documentation and decision records are updated; style/checker/docs checks
   and both toolchain builds pass.
10. Commit/tag evidence and the audit record are complete; the plan is
    cleaned up only after merge confirmation.

## 5. Audit record template

```text
## Audit record
- Date:
- Auditor:
- Review type: independent / solo self-review
- OD-02/OD-04 decisions:
- Common build/test evidence:
- Clock API/failure evidence:
- CubeIDE/Keil build evidence:
- Target clock/boot evidence:
- Tag decision and authorization:
- Result: PENDING / PASS / RETURN TO REVIEW / RETURN TO IMPLEMENTATION
- Formal close reference:
- Plan cleanup reference:
- Branch disposition: left to the user
```

Result meanings:

- `PENDING`: no final decision yet.
- `PASS`: maintainer accepted the audit; merge/tag may proceed.
- `RETURN TO REVIEW` / `RETURN TO IMPLEMENTATION`: return to the named stage.

## 6. Fast path

Not applicable. M2 adds framework Common code, platform clock behavior, and
target-verified clock initialization.
