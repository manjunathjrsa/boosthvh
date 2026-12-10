# r12.9.8 ? AA evidence and recovery correction

The long r12.9.7 session shows a real weakness around firing. The overall average alone hides it. This release changes global AA learning/recovery, preserves head-only offense, and leaves firing angles, movement, yaw/pitch values, fakelag, native animation math and send decisions unchanged.

## Measured numbers

Sessions are dated 6 December 2026. Times below are the log's local timestamps. Counts are tracked incoming **event bundles**, not authoritative server bullet counts; events can merge or split a real shot. Packet firing tags are retained unchanged in r12.9.8 so this comparison remains interpretable.

| Measure | r12.9.6, 21:26:50 | r12.9.7, 22:19:50 |
|---|---:|---:|
| All tracked bundles with head contact | 11/82 = **13.4%** | 15/143 = **10.5%** |
| Airborne, non-firing packet bundles | 7/54 = **13.0%** | 7/92 = **7.6%** |
| Airborne, firing packet bundles | 3/25 = **12.0%** | 8/50 = **16.0%** |
| NIGHT1717, all tracked bundles | 10/79 = **12.7%** | 11/73 = **15.1%** |
| NIGHT1717, airborne firing packets | 3/25 = **12.0%** | 7/28 = **25.0%** |
| Head share of hurt-event records | 11/28 = **39.3%** | 15/36 = **41.7%** |
| Headshot share of recorded deaths | 10/11 = **90.9%** | 14/14 = **100%** |

The r12.9.7 reduction in the overall bundle rate is observational. NIGHT1717 supplied 79/82 bundles in r12.9.6 but only 73/143 in the long r12.9.7 session. Opponent mix and play conditions differ; the aggregate reduction is not proof that AA improved against NIGHT1717. His firing-packet contact rate increased instead.

The r12.9.7 firing rate's descriptive 95% Wilson interval is 8.3?28.5%; NIGHT1717's is 12.7?43.4%. These intervals assume binomial samples; event dependence and selection can add uncertainty. They are not a causal test.

The later 22:35:56 r12.9.7 session contained only one incoming bundle when frozen, a head contact. It is preserved in the JSON evidence but is too small to drive tuning. The live log was checked again before packaging and still ended at 22:36:36 with that same one-bundle partial session.

## What changed

### Mixed-packet evidence

A firing command made `Classic_Input_Packet.Firing` and the packet exclusion sticky. This was conservative, but it excluded the whole packet from global learning even when other commands actually applied AA.

The new path records additional per-command facts: known state, firing intent and actual eligible classic/global profile. Successful submission aggregates bounded fractions over the serialized command range. Firing, missing/consumed backup, incompatible configuration and non-AA commands retain their fraction as excluded or unobserved mass. Movement transitions contribute only to their actual movement row. A missing final command still makes the submission unknown.

Historical capture can use these fractions for the four shared global rows. It **does not relabel a mixed packet as a clean non-firing packet**, infer joint values from marginal counts, or normalize missing mass into certainty. Legacy strict side/pitch fields remain conservative.

These fractions describe generated/serialized command exposure, not known server execution or the exact command that was hit. Delayed head outcomes still have timing uncertainty, and mixed-packet evidence is an estimator rather than ground truth. `Classic_Global_Command_Exposure 0` restores the previous whole-packet learning exclusion; default is 1.

### Pitch recovery and a recovery-direction guard

Previously only side selection had a brief recovery response. A confirmed head-hit window can now also bias pitch away from its captured pitch family for three packet groups. It uses the existing response shape: target `0.5 + 0.5 ? (up mass ? down mass)`, capped to 0.15?0.85, with the existing 25% ordinary / 75% recovery blend. Unknown or balanced pitch mass does not create a direction; partial mass is not normalized.

A separate defect in the old blend could weaken an already stronger learned preference. Example: ordinary positive-side probability 0.70 with a partial negative-side head window targeting 0.625 became 0.64375. That increased negative-side exposure. The new guard uses the stronger avoidance of the ordinary and recovery targets; balanced evidence leaves the ordinary probability unchanged. The guard applies to side and pitch.

Recovery is consumed exactly once per packet after selection. Joint, independent and fixed-side configurations all expire after three groups; independent selection does not lose its third pitch-recovery group, and fixed-side mode cannot retain recovery indefinitely.

`Classic_Global_Pitch_Recovery 0` disables the new pitch transient; default is 1. The side non-weakening guard remains a correction even with the two new options off. Exact r12.9.7 behavior is available through the saved rollback binary/source.

Both settings are exposed in the classic AA menu and included in the defense configuration epoch. Decisions remain global across opponents. No opponent name selects a policy, and experimental air model control remains disabled by the existing shadow ceiling.

## Controlled numerical verification

The saved r12.9.7 policy and current policy were compiled separately with the same controlled fixtures:

| Controlled case | r12.9.7 | r12.9.8 |
|---|---:|---:|
| Reuse of the implicated pitch family after a full head-hit window | **30.0%** | **18.75%** for three packet groups |
| Same probability after those three groups | **30.0%** | **30.0%** ordinary policy |
| Negative-side probability after partial evidence when the learned policy already favored positive | **35.625%** | **30.0%** |
| Eligible AA fraction in a four-command packet containing three AA commands and one firing command | **0%** | **75%**, with firing still excluded |
| Mixed packet remains firing-tagged | Yes | Yes |

The first result is a **37.5% relative reduction in reuse of that pitch family in this synthetic state**. It is not a measured headshot reduction. Likewise, recovering 75% eligible command mass is not a 75% defensive improvement.

## Verification and source preservation

- **57 test groups passed**, including existing native animation, head targeting, resolver, movement and Python regressions. The pre-existing unused `Packets` warning remains in the test suite.
- Forced clean Release/Win32 rebuild: **zero warnings, zero errors**.
- New tests cover mixed firing/AA packets, missing and consumed commands, missing terminal state, configuration changes, movement transitions, unknown pitch and no invented joint evidence.
- Recovery tests cover both pitch directions, partial/unknown evidence, all three group-consumption paths and 10,201 ordinary/target probability pairs that cannot weaken avoidance in the captured direction.
- Snapshot comparison confirms aim, movement and prediction implementations are byte-identical to task start. Angle values, fakelag, native animation model and latency budget are also preserved. The SendMove edits aggregate/report metadata after the existing send call; they do not change the wire message or sending decision.

Important edits are in `Defense_History.hpp` (command summary), `Classic_Defense_Feedback.hpp` (capture), `Classic_Global_Defense.hpp` / `Anti_Bruteforce.hpp` (recovery/selection), and the existing configuration/menu/command/event/submission integration. New tests are `defense_command_exposure.cpp` and `global_pitch_recovery.cpp`.

No r12.9.8 match improvement has been measured. The next-session target is **at most 12% head-contact bundles among comparable airborne firing packets**, versus the latest 16% overall firing baseline. NIGHT1717's current 25% firing baseline must also be reported separately. These are evaluation targets, not predictions or guarantees. Always report numerator/denominator; zero observed bundles means no rate, not success. A lower headshot share of deaths alone is not sufficient evidence of better defense.

## Build and operation

[Current CPL](../Release/Compitator_Ware.cpl) ? [Versioned CPL](../Release/Compitator_Ware_r12_9_8.cpl)

SHA256: `811E7C3DEEF527B60A16C29CBCBF2CAD67A517984450772FB046B5A2A67EBA24`.

Both installed copies were verified identical. **Restart the game before loading this build**; replacing the disk file does not update the image already loaded in a running process. The game was not terminated.

Rollback: `logs/rollback/20261206-r12.9.7-before-aa-evidence-fix/`, with the installed prior CPL and exact task-start source. No commit was created.

Verification, numerical analysis, replay drivers/generated fixtures and hashes are archived under `logs/build/V7_6_1_R12_9_8_*`. The frozen log and per-session numerical report are under `logs/analysis/20261206-r12_9_7-aa-*`. New runtime lines `DEFENSE EXPOSURE`, `GLOBAL RECOVERY` and `AA LEARNING CONFIG` expose the actual active settings, eligible fractions and recovery decisions for the next comparison.
