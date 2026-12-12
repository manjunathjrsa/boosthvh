# Defense sampling implementation

Implements the four recommendations in `SAMOWARE_DEFENSE_REVIEW.md` and repairs the two correctness failures recorded there.

## Cover and peek sampling

`Defense_Sampling.hpp` contains the engine-independent decisions. `Defense_Sampling_Runtime.hpp` gathers up to three threats, prioritizing the selected opponent, a recent shooter, player priority and proximity. Hidden-side cover and visible freestanding now use the same sampler.

Cover samples use the actual eye height, and fresh cached native head geometry when available. The fallback lateral radius is 12 units; candidate locations are estimates of the local head positions, not reconstructed authoritative server poses. The sampler evaluates both lateral candidates against each selected enemy at its current position and after three collision-checked movement ticks. Penetration damage is compared using the worst sample for each side. Missing weapons, invalid traces and incomplete work yield no cover override. Weak differences do not select a new side; a small remaining advantage can retain the previous side. Damage results are cached for at most 50 ms and invalidated by posture/head geometry, motion, entity generation, weapon, primary threat, model, session or tick interval changes.

Both packet modes share the peek sampler. It checks head, torso and shin visibility at the current local origin, last transmitted origin and a projected local origin. The projected query also uses projected enemy positions. Movement advances per tick, applies airborne gravity and stops at a hull collision. It does not predict new steering input, jumping from the ground or step traversal. The decision can see a farther selected threat even if the nearest is occluded. Partial sampling cannot establish that a location is hidden.

Work is bounded to three opponents, three heights and three local locations for peek checks; cover uses two candidates at two times per opponent. Runtime loops also stop requesting damage/visibility samples after approximately 1 ms for cover or 0.75 ms for peek. These are query-admission limits, not hard bounds on total native-call duration. Each cover damage call can internally perform several penetration traces.

## Impact feedback

Enemy fire events capture an eye position and the estimated local feedback time. Impact events enter a bounded queue and are matched after packet events have been collected, allowing either event order. Matching is restricted by receive time and player generation. Overlapping fire events remain ambiguous, missing fire events expire, and no association is invented. Multiple pellets can share the same fire event.

The bullet segment is compared only with local historical eye samples near the captured feedback time. That time is also passed to defensive history lookup, so delayed classification does not shift the learned context. Slot and round resets clear the added chronology. Registered hurt events keep their existing handling.

The fire-event eye is an observation available to this client, not an authoritative firing origin. Timing uncertainty and omitted ambiguous events can reduce recognized near misses. This is intentional; near misses must not supply confident feedback from unrelated geometry.

## Classic latency budget

The existing tested `Classic_Latency_Choke_Cap` now participates in Classic automatic modes when automatic network handling is enabled and measured outgoing plus incoming latency is at least 120 ms. The draw is stable within a packet group. The cap can shrink when a player stops. Explicit full-choke mode 1, active fake duck, configured minimums and existing shot-send behavior retain their packet rules. Mode 2 can use the new ceiling. Actual displacement remains authoritative for distance-based decisions; a curved path's travelled distance is not substituted for displacement.

## Correctness fixes

`Snapshot_Clock_Check` now uses the release-safe exponent-bit finite guard for both its sample and interval before updating state.

`Defense_Animation_Controller` propagates its seed/rate hypotheses along separate trajectories. Previously it repeatedly expanded a radius around the nominal trajectory, creating incompatible histories and excessive uncertainty. Final-command scoring also penalizes large nominal landing errors. Existing departure limits and QA thresholds remain intact. The previously failing controller simulation and non-finite probe now pass the focused checks.

## Controls and validation

The requested default profile now enables `Defense_Controller=1`, `Freestanding=1`, `Classic_Adaptive_Yaw=1` and `Classic_Peek_Send=1`, with `Anti_Aim_Classic=0`. Both compiled defaults and `Release/Profiles/default.ini` carry these values. The tested predictive controller requires the non-Classic branch; changing only `AA_Model_Mode` would select a separate solver and would not enable that controller. `AA_Model_Mode` and `AA_Model_Air_Mode` remain 0.

Non-Classic peek/cover handling uses `Cover_Lag=1`. The Classic cover/peek switches are also enabled for a later manual switch back to Classic AA. Automatic network handling remains on, `Alternative=1`, `Desync=1`, minimum choke 2 and `Lag_Exploit=0` retain eligibility for the predictive packet controller. Native-animation availability, movement state, manual direction, active fake duck and command shifts can still select the existing fallback behavior. A fresh game session using the rebuilt CPL applies the defaults.

Added `defense_sampling.cpp` for cover risk, multiple threats, unknown visibility, collision/gravity projection, finite inputs and event matching. Added `defense_budget_runtime.cpp` to exercise the actual Classic packet decision and delayed-impact processing using the existing mapped-memory fixture. It verifies high/low latency behavior, explicit full mode, fake duck, minimum choke, event ordering, historical geometry and reset behavior.

Final validation: all 97 C++ groups and the Python unittest group pass (`logs/defense-sampling-checks.log`). Focused checks also passed after retaining shin sampling (`logs/defense-sampling-focused.log`). Release/Win32 compiled successfully (`logs/defense-sampling-build.log`). The verified binary was copied to `Release/Compitator_Ware.cpl`; its SHA-256 matches the build candidate: `DC264820AC914BF3A4F43E4D99328A35681E61843B9BCF4529A00BEA600F6DC8`. The previous binary is preserved under `logs/rollback/defense-sampling-20261211-232056/`.

Native map behavior and survival improvement still require in-game measurement. Offline tests establish controller behavior and integration, not a lower opponent hit rate.
