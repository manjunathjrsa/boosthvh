# r12.9.7 ? verified head points and global AA combinations

The installed release identifies as **v7.6.1-r12.9.7**. Head-only guards remain mandatory at every health level, including alternate points and fallbacks. AA decisions remain shared across the four movement rows; no opponent name selects policy.

## Evidence from r12.9.6

The frozen 6 December 21:26:50 session has 113 head-aimed shots: two registered head hits, seven other hits, 90 misses and 14 unknown outcomes. Against NIGHT1717, extrapolated attempts produced one head hit, seven body hits, 86 misses and 13 unknowns; record attempts produced one head hit and three misses. The remaining two record attempts were against TVwoman (one miss, one unknown).

Across 107 position checks, median logged feet-position error was **36 units**. The application was aiming at head points; failed geometry, prediction and pose attribution prevented that intent from becoming head contacts. These are logged outcomes, not authoritative per-bullet server ground truth.

## Corrections

### Shared head geometry and attribution

`Head_Point_Choice` carries the actual point, normalized vertical-chord height when applicable, point index, height arm/pitch class, yaw candidate, timing tick, clearance, modeled score and source path. An ordinary corner/face point has height -1 rather than a fabricated configured-height value.

Record, ordinary extrapolated and pose-mixture paths now carry this result through shot recording. Forecasts use the same preferred-height policy as records. Pose-mixture search gains the existing bounded vertical alternatives. Records retain their existing head face/corner candidates.

With `Head_Point_Search 1` (default):

- Record candidates are checked and scored with compensated rays. The newest-record engine check uses the compensated direction too. Record age and on-shot preference remain; geometric score leads point ranking and interior clearance breaks ties.
- Pose candidates are scored with compensated rays and must reach the head first for their **own selected yaw and timing**. Previously another hypothesis could provide a positive mixture score while the attributed hypothesis was body-first.
- Motion uncertainty is centered on the anatomical box center, independently of preferred height. Existing uncertainty constants and unassigned timing mass remain; modeled scores are not live hit probabilities.
- Ordinary forecast alternatives are checked for head-first geometry, range, obstruction and configured spread before ranking. Selected angles, ray and spread basis are saved together, so later candidates cannot overwrite the firing solution.
- Existing scan budgets remain. A blocked preferred point retains a bounded center opportunity; budget exhaustion keeps an already verified candidate. No shot waits, body fallbacks or new confidence floors are added.
- Spread sampling is cached within one aim invocation/weapon. Repeated point tests reuse a valid sample instead of repeatedly entering the weapon routine. Zero spread is valid; invalid samples are retried rather than cached.

Shot metadata is copied at selection time, never reconstructed from the learner's later state. Alternate heights do not receive the preferred arm's credit. `HEAD POINT` logs the actual selection, separately from `HEAD OBJECTIVE` outcome logs.

Unknown outcomes and trajectory-only misses cannot train height failures. Confirmed forecast head hits can credit an actually used preferred arm; negative height feedback remains restricted to existing qualified record evidence. Record and extrapolated resolver outcome tables remain separate. The conservative height-learning evidence, priors, offsets and switch margin are unchanged.

`Head_Point_Search 0` restores previous selection/sampling behavior; corrected metadata remains factual. The controlled record replay verifies this rollback against the saved source.

### Global side/pitch combination learning

The existing learner estimates side and pitch separately, so equal marginal risks can hide a poor combination. Each shared movement row now also records four joint choices: negative/up, negative/down, positive/up and positive/down.

Joint evidence comes from actual compatible historical side/pitch durations. It is not reconstructed as a product of marginal durations. Firing, unknown and incompatible duration remains unassigned. All evidence is validated before mutating any learner row. Existing priors, decay and head-contact loss are reused.

`Classic_Global_Joint 1` (default) starts with the existing marginal probabilities and changes only correlation:

1. Form the four independent probabilities from the existing side and pitch marginals.
2. Compute delta = 3.75 ? (risk01 + risk10 ? risk00 ? risk11) / 4.
3. Add delta to 00/11 and subtract it from 01/10, clamped so every choice retains at least one quarter of the smallest baseline probability.

Both marginals and the existing recovery behavior are preserved. One private pair is drawn and held per packet; the old random-draw cadence is retained. The joint branch is used only when global defense, learned side selection and fake-up pitch are active. Fixed-side and other configurations keep their existing branch. Changing the joint setting changes the defense configuration epoch.

`Classic_Global_Joint 0` restores independent selection. `GLOBAL JOINT` logs actual eligible joint durations and next probabilities. New menu controls expose both settings.

The native yaw planner, angle values, pitch values, movement and packet scheduling are preserved. Global model mode remains 2; air model ceiling remains **1 (shadow)**. This release does not enable experimental air control.

## Changed source

| Area | Files |
|---|---|
| Head representation/search | `src/aim/Head_Point.hpp`, `Lag_Records.hpp`, `Aimbot.hpp`, `src/prediction/Prediction_Poses.hpp` |
| Per-command spread sample | `src/aim/Weapon_Spread.hpp` and its Aimbot integration |
| Shared AA evidence/selection | `src/anti_aim/Classic_Defense_Feedback.hpp`, `Classic_Global_Defense.hpp`, `Anti_Bruteforce.hpp` |
| Configuration/history/menu | `src/core/Extended_Interface.hpp`, `src/anti_aim/Defense_History.hpp`, `src/network/Copy_Command.hpp`, `src/render/Menu.hpp` |
| Truthful feedback/reporting | `src/diagnostics/Statistics.hpp`, `src/network/Event_Processor.hpp` |
| Tests | Extended `tests/prediction_poses.cpp`; added `classic_global_joint.cpp`, `head_point_choice.cpp`, `weapon_spread_sample.cpp` |

Snapshot comparison confirms no changes to movement implementations, fakelag/send scheduling, native animation math, motion fitting, recent-curve fitting or the resolver angle tables/priors. User changes present at task start are retained. No commit was created.

## Verification

- **55 test groups passed**, including the existing native animation oracle and Python regression group. The suite retains its existing unused-variable warning in `distribution_prediction.cpp:238`.
- Forced clean Release/Win32 rebuild: **zero warnings and zero errors**.
- New tests cover rotated/crouched head containment, selected height/arm truth, compensated rays, body-first pose attribution, center fallback after budget exhaustion, obstruction rejection, score-versus-clearance priority and feedback relevance.
- Joint tests cover real duration correlation, invalid evidence without partial mutation, unchanged marginals, exploration bounds, sampling and recovery consumption. A controlled equal-marginal case learns which combinations are poor.
- Spread tests verify one sample for 100 candidate requests, a fresh sample next command, per-call sampling with the flag off, invalid retry and zero-spread caching.
- A source-extracted shot-structure/setter test verifies frozen point, height, arm, yaw and timing metadata.

### Controlled before/after replays

The actual previous and current selector source was compiled against controlled geometry fixtures:

| Replay | r12.9.6 | r12.9.7 |
|---|---:|---:|
| Pose fixtures with a valid compensated, head-first ray on the attributed pose | 1 of 4 | 4 of 4 |
| Record fixtures with a valid final compensated head-first solution | 1 of 3 | 3 of 3 |
| Record fixtures with head search disabled | Same as saved r12.9.6 | Same as saved r12.9.6 |

Cases exercise clear heads, upper-point obstruction, compensated-ray displacement, wrong-pose attribution and an expired scan budget. Record model-read/armor/penetration boundaries are stubbed; pose fixtures use rigid hitboxes and controlled timing. These deliberately targeted regression cases are **not match win rates, live head-hit percentages or proof of server-side pose accuracy**.

No live r12.9.7 head-hit or incoming-headshot improvement is claimed. The 36-unit position-error problem remains a separate limitation; this release does not retune motion or pretend height changes eliminate it. Live frame-time/firing behavior still needs session verification because engine calls and server behavior cannot be established by these fixtures.

## Release and evidence

[Current CPL](../Release/Compitator_Ware.cpl) ? [Versioned CPL](../Release/Compitator_Ware_r12_9_7.cpl).

SHA256: `B0630D66EB7A89E3A847027795BC079C49D4C40663BD0DE3BFDF187B3232E440`.

The main and versioned files were verified identical. The running game was not terminated; **restart the game before loading r12.9.7**. Replacing the disk file does not replace the module already loaded in the current process.

Rollback is preserved at `logs/rollback/20261206-r12.9.6-before-head-joint-aa/`, including the previous installed binary and exact task-start source. Evidence is archived under `logs/build/V7_6_1_R12_9_7_*` (build, suite, source/hash audit, generated replay fixtures and replay drivers/results). The frozen session and counts are under `logs/analysis/20261206-r12_9_6-night1717-*`.

For the next session, compare registered head hits per known head-aimed outcome and incoming head contacts within comparable movement/firing groups. Keep unknown outcomes separate. No opponent-specific AA policy, false head-location packet or promise of an unhittable head is introduced.
