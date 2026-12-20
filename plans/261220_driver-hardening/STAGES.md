# Stage Gates — STM32F446RE Driver Hardening

This task uses the team loop in
[../../rules/team-loop.md](../../rules/team-loop.md) and the stable roadmap in
[../../Documents/08-roadmap.md](../../Documents/08-roadmap.md).

## 1. Task lifecycle

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
                                                    -> Plan cleanup -> Merge (no-ff)
```

This task uses branch `fix/driver-hardening`. Plan cleanup is committed on the
task branch before the `--no-ff` merge into `master`; the plan must not enter
the trunk. The branch is left to the user.

## 2. Stage requirements

| Stage       | Required output                                                     | Evidence                                                    |
| ----------- | ------------------------------------------------------------------- | ----------------------------------------------------------- |
| Task start  | Plan committed first; branch and BR-19 baseline recorded             | Plan commit; baseline build logs/checksums                  |
| Research    | Findings confirmed against RM0390/RM0090; contract decisions ready   | Decision-log entries, research notes in plan                |
| Planning    | Phase scope, APIs, tests, risks, rollout and decisions approved      | This plan and updated official docs                         |
| Implement   | Hardened drivers, HAL status maps, tests, docs                       | Source, tests, build logs                                   |
| Review      | Findings resolved/deferred; layer/status/context checks              | Review evidence                                             |
| Audit       | Acceptance criteria verified with evidence                           | Audit record                                                |
| Plan cleanup | Only this task's plan deleted on the task branch before merge        | Cleanup commit                                              |
| Merge       | `fix/driver-hardening` merged into `master` with `--no-ff`           | Merge commit and authorized tags                            |

## 3. Review rules

- Prefer an independent reviewer; if unavailable, perform a separate solo
  self-review and label it `solo self-review`, never independent.
- Review the diff, layer/include boundaries, status/busy contracts, ISR/task
  context, ownership, register semantics against RM0390/RM0090, tests, and
  docs.
- Every finding must be fixed or explicitly deferred with owner/next milestone.

## 4. Audit criteria

1. All section 8 findings in `PLAN.md` are resolved or explicitly deferred
   with recorded decisions; status/busy contract and DMA/SPI/TIM/validation
   decisions are documented.
2. Public driver APIs validate boundaries and return unambiguous statuses;
   status mappings at HAL boundaries explicitly cover all driver statuses.
3. GPIO EXTI ownership/lifecycle and LCKR behavior match RM0390.
4. TIM/DMA/USART/I2C defects are fixed or explicitly deferred with RM/hardware
   evidence.
5. Remaining drivers/docs/headers match behavior; no misleading claims or
   plan/phase wording in code or official docs.
6. No framework layer violates include/type boundaries; no new mutable global
   state or compiler extension is left unjustified.
7. Host/tool/style/docs/whitespace checks pass; CubeIDE and Keil clean builds
   produce 0 errors/0 warnings and second-build checksum match.
8. Target integration tests (separate source under
   `Tests/Integration/NUCLEO_F446RE/`) record hardware evidence for changed
   behavior; product `main.c` remains the minimal composition root and default
   active source after verification.
9. D-015 checksum trailers and authorized D-017 project tags follow rules;
   audit record is complete.
10. Only this task's plan is deleted in a cleanup commit on the task branch
    before merge; branch is left to the user.

## 5. Audit record template

```text
## Audit record
- Date:
- Auditor:
- Review type: independent / solo self-review
- Contract decisions:
- P1 status/common/GPIO evidence:
- P2 TIM/DMA/USART/I2C evidence:
- P3 remaining driver/docs evidence:
- CubeIDE/Keil build evidence:
- Target integration/hardware evidence:
- Tag decision and authorization:
- Result: PENDING / PASS / RETURN TO REVIEW / RETURN TO IMPLEMENTATION
- Formal close reference:
- Plan cleanup reference:
- Branch disposition: left to the user
```

## 6. Fast path

Not applicable. This task changes platform driver behavior and contracts.
