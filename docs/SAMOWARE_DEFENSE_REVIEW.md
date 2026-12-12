# Anti-aim, lag compensation and fakelag comparison

The follow-up implementation is documented in [DEFENSE_SAMPLING_IMPLEMENTATION.md](DEFENSE_SAMPLING_IMPLEMENTATION.md). The findings below describe the tree before that implementation.

Review of the current working tree against Samoware commit `ebb9a15a9509f401eca5de1a5da68917cca01333` (13 March 2023). This is an implementation assessment, not evidence of improved in-game survival. Existing uncommitted combat and packet-accounting changes were preserved. No runtime code or release binary was changed for this review.

## What is actually worth adapting

| Priority | Change | Evidence in this project | Proposed scope and validation |
| --- | --- | --- | --- |
| 1 | Improve hidden-side cover evaluation | `Anti_Aim_Hidden_Cover_Side` in `src/anti_aim/Anti_Aim.hpp` uses one current enemy position, fixed +/-20-unit head offsets and binary world-trace fractions. The separate freestanding path already evaluates penetration damage, so that capability exists but is not shared by the hidden-side helper. | Share a bounded cover sampler, use posture/model-aware candidate head positions, and evaluate current plus short predicted threat positions. Compare worst credible incoming damage for the strongest few threats. Keep the existing side when evidence is weak. Test thin penetrable walls, crouching, opposing threats, wall edges and cache invalidation. |
| 2 | Consolidate peek prediction across packet modes | The Classic helper `Fakelag_Peek_Trigger` selects only the nearest enemy and projects local velocity three ticks ahead. The other `Cover_Lag` path already checks multiple enemies and several body heights, but uses separate logic and a two-tick straight-line projection. `Classic_Peek_Send` defaults off. | Reuse a common visibility sampler and bounded collision-aware local forecast. Predict relevant moving threats as well. Test a farther visible enemy behind a nearer occluded enemy, corners, jumping and stopping. Measure native query cost and premature sends. Keep shot-delivery rules intact. |
| 3 | Align impact feedback with firing-time geometry | `Event_Processor.hpp` constructs an enemy impact ray from the shooter's current origin plus 60 units. `Anti_Bruteforce_Bullet_Distance` compares that ray to up to one second of local eye history. Shooter identity is already available from events. | Use the enemy eye position associated with the fire event/update, and restrict local historical samples to a plausible timing interval. Retain an uncertainty/fallback path when event association is ambiguous. Test delayed events, crouching, shooter movement, pellets and impacts near someone else. This is a feedback-quality improvement; a near miss alone must not prove a particular side is bad. |
| 4 | Validate Classic packet budgets under latency | The Classic branch returns before the non-Classic pressure limiter. `Classic_Latency_Choke_Cap` is defined in `Latency_Budget.hpp` but has no source callers. Classic already has speed-dependent mode selection and group caps. | First replay current mode decisions against recorded latency, corrections and final send causes. Compare a latency-aware ceiling as an experimental policy, rather than blindly wiring in the unused helper. Include curved motion, low speed, choke limits and shot timing. A speed-based estimate must not replace actual displacement checks. |
| 5 | Fix the existing correctness failures before adding more AA modes | The earlier suite exposed the AA controller simulation and snapshot-clock non-finite failures. They also reproduced from unchanged HEAD during the circle work. | Recheck their current status. Repair numerical/state handling and validate it independently from AA tuning. A larger mode list cannot compensate for invalid clock state or controller/model disagreement. |

The first three items are the strongest candidates for an implementation pass. Items 4 and 5 concern this project's own correctness and tuning rather than superior algorithms in the reference.

## What the reference contributes, and what is already present

The reference's [freestanding routine](https://github.com/p3sik/samoware_public/blob/ebb9a15a9509f401eca5de1a5da68917cca01333/samoware.lua#L3765) uses a measured head offset and a short prediction of the attacking player's position. That is the clearest transferable idea. Its single-attacker visibility test is less complete than a shared, penetration-aware multi-threat implementation would be here.

Its [peek handling](https://github.com/p3sik/samoware_public/blob/ebb9a15a9509f401eca5de1a5da68917cca01333/samoware.lua#L3339) uses future visibility to trigger a packet-cycle change. Both of this project's packet branches already contain related behavior; a second independent controller would duplicate it.

Its [anti-bruteforce routine](https://github.com/p3sik/samoware_public/blob/ebb9a15a9509f401eca5de1a5da68917cca01333/samoware.lua#L3410) reacts to nearby impacts. This project already has historical eye positions, delayed feedback contexts and side/pitch learners. Preserve those rather than replacing them with a simple reactive flip.

Its [backshoot handling](https://github.com/p3sik/samoware_public/blob/ebb9a15a9509f401eca5de1a5da68917cca01333/samoware.lua#L3142) overlaps this project's on-shot records. `Lag_Records.hpp`, `Backtrack_Window.hpp` and `Combat_Delivery.hpp` already provide record selection, break boundaries, timing checks and tick alignment. The reference's general `BacktrackRecord` body is commented out. It is not a stronger replacement record system.

## Portability and evaluation

Avoid treating the reference's fixed choke limits, raw pitch constants, hand-block pose or LBY mode names as proven v34 improvements. Animation layout, model pose and angle encoding require local verification. This project already models server and observer feet yaw; replacing that with a mode named LBY provides no demonstrated gain. Changes to network sequence numbers, tickbase or interpolation manipulation are separate engine-specific mechanisms, not required for the cover and feedback improvements above.

The reference's speed-based lag-compensation estimate also does not account for net displacement on a curved path. The current circle controller makes that distinction especially relevant: distance travelled around a curve is not distance from the last transmitted origin. Keep actual-position checks authoritative.

Evaluate proposed changes with matched movement/latency conditions, final packet decisions, correction frequency, query cost and head hits per incoming shot. Overall session hit rates alone are confounded by opponents, weapons, movement and map position. No survival gain is claimed from this source comparison.

Focused checks run for this review: `anti_aim_classic`, `classic_full_choke`, `latency_animation`, `backtrack_window`, `defense_history` and `record_validation` passed. `qa_aa_controller_sim` still reports 16 failed checks, and `qa_nonfinite_probe` reports four. These are the same two failing groups reproduced on unchanged HEAD during the preceding circle work.
