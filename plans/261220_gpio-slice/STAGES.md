# Stage Gates — M3 GPIO Vertical Slice

This task uses the team loop in
[../../rules/team-loop.md](../../rules/team-loop.md) and the stable roadmap in
[../../Documents/08-roadmap.md](../../Documents/08-roadmap.md).

## 1. Task lifecycle

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
                                                    -> Plan cleanup -> Merge (no-ff)
```

M3 uses a normal task branch (`feature/gpio-slice`). Plan cleanup is committed
on the task branch before the `--no-ff` merge into `master`; the plan must not
enter the trunk.

## 2. Stage requirements

| Stage       | Required output                                                     | Evidence                                                    |
| ----------- | ------------------------------------------------------------------- | ----------------------------------------------------------- |
| Task start  | Detailed M3 plan committed first; branch and BR-19 baseline recorded | Plan commit; baseline build logs/checksums                  |
| Research    | OD-01/OD-03/OD-04/OD-05 proposals; driver/BSP/board research        | Decision-log entries, research notes                        |
| Planning    | HAL/config/device API, layer boundaries, test and demo plan         | This plan and updated official docs                         |
| Implement   | HAL GPIO, STM32F4 backend, fake, devices, BSP, demo, host tests     | Source, tests, build logs                                   |
| Review      | Findings against rules, layer boundaries, status, context, tests    | Review evidence                                             |
| Audit       | M3 roadmap exit criteria and acceptance criteria verified           | Audit record                                                |
| Plan cleanup | Only this M3 plan deleted on the task branch before merge           | Cleanup commit                                              |
| Merge       | `feature/gpio-slice` merged into `master` with `--no-ff`            | Merge commit and authorized tags                            |

## 3. Review rules

- Prefer an independent reviewer.
- With one maintainer, perform a separate solo self-review pass and record it
  as `solo self-review`; do not label it independent.
- Review the diff, layer/include boundaries, HAL status/context contracts,
  device purity, debounce determinism, test coverage, and hardware evidence.

## 4. M3 audit criteria

1. OD-01 (pin representation), OD-03 (configuration semantics), OD-04 (M3
   timebase/logging scope), and OD-05 (RTOS adoption) are resolved and
   documented.
2. `HAL_GPIO` interface has ops `init`, `configure`, `write`, `read`, `toggle`
   and inline dispatchers with validation and `NOT_SUPPORTED` behavior.
3. STM32F4 GPIO backend maps portable pin/config to the imported driver and
   maps driver status correctly; no vendor types cross into Framework.
4. Fake GPIO and host tests verify dispatch and device logic; `configure` is
   covered in ops, dispatch, backend, and fake.
5. `Dev_LED` and `Dev_Button` contain no MCU, platform, or BSP includes;
   `Dev_Button_Process` debounce is deterministic with injected time and does
   not depend on an MCU timer.
6. NUCLEO-F446RE BSP pin map and demo composition root use the HAL/Device APIs;
   exactly one application source is active in each maintained wrapper.
7. CubeIDE and Keil clean builds pass with 0 errors/0 warnings; checksums
   match; target board demonstrates LED and button behavior with recorded
   evidence.
8. Style/formatter, host/tool tests, docs checks, and whitespace checks pass.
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
- OD decisions:
- HAL/backend/fake/host-test evidence:
- Device/BSP/demo evidence:
- CubeIDE/Keil build evidence:
- Target LED/button evidence:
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

Not applicable. M3 adds a HAL contract, platform backend, devices, and
target-verified behavior.
