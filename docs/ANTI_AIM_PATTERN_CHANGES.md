# Packet-group anti-aim patterns

Implemented in `Anti_Aim_Patterns.hpp`, connected to `Copy_Command.hpp`. The current
build is `Release/Compitator_Ware_v6_2.cpl` (startup `DEFENSE v6.2`).
These are configurable features, not verified improvements in combat outcomes.

## Settings

Console variables use the names below. Existing angles, Pose_Break, learning,
freestanding, fake pitch and roll remain available.

| Variable | Default | Behavior |
|---|---:|---|
| Yaw_Pattern | 6 | 0 inherited, 1 centered jitter, 2 three-way, 3 random, 4 spin, 5 four-position cycle, 6 random four-position, 7 eight-position cycle, 8 mirrored random, 9 shuffled eight-position, 10 adaptive family selection |
| Yaw_Standing | -1 | -1 inherits Yaw_Pattern; 0–10 selects a pattern |
| Yaw_Moving | -1 | Same; grounded speed at least 5 units/s |
| Yaw_Ducking | -1 | Same; grounded crouch button overrides moving |
| Yaw_Air | -1 | Same; airborne overrides other conditions |
| Yaw_Range | 25 | Jitter/random half-range in degrees, clamped 0–180 |
| Yaw_Spin_Step | 35 | Degrees per packet group, clamped −180–180 |
| Desync_Pattern | 3 | 0 inherited, 1 low/high, 2 low/mid/high, 3 random magnitude, 4 four-way, 5 pulse |
| Desync_Minimum | 65 | Requested magnitude lower endpoint, clamped 0–90 |
| Desync_Maximum | 90 | Requested magnitude upper endpoint, clamped 0–90 |
| Anti_Aim_Side_Learn | 1 | Learn final signed desync targets in random Pose_Break mode; both sides retain at least a 25% chance after evidence is ready |

Requested desync magnitudes feed the existing animation-based command-angle
calculation. They do not assert a measured eye/feet separation on this server.
The existing Pose_Break/adaptive selection supplies the sign. This does not
create multiple simultaneous fake entities or hitboxes; a command has one angle.

Each packet group holds its selected pattern through the send command.
Movement-state and setting changes take effect on the next group. Random yaw
and magnitude use separate draws from the existing system-backed angle RNG.
Cover-facing freestanding suppresses additional yaw on a new group. Non-walking
movement suppresses the pattern layer. Shooting and view-preserving actions
reset it, and spawn/server transitions reset its phase and base reference.

The original release defaulted to inherited behavior. The recordings do not establish
that any new yaw/magnitude pattern improves survival; forcing one on would be
an unvalidated behavior change. A selectable example, not an optimized preset:

```text
Yaw_Pattern 0
Yaw_Air 3
Yaw_Range 15
Desync_Pattern 2
Desync_Minimum 65
Desync_Maximum 90
```

To return to inherited yaw/magnitude, set all four condition overrides to -1,
Yaw_Pattern to 0 and Desync_Pattern to 0. The existing Anti_Aim_Roll defaults to
0; nonzero command roll remains experimental with unverified server hitbox
effect. No tickbase shift or CS:GO-specific animation support is assumed.

`AA PATTERN` diagnostics report the held condition, yaw shift, magnitude and
group counter every five seconds alongside actual anti-aim application counts.
The magnitude value -1 means inherited. The reported global mode can differ
from the effective mode when a movement override applies.

Validation: Release Win32 build, 20 yaw/desync mode combinations over 2,000
packet groups. Regression tests exercise sequence wrap, configuration changes
mid-group, state priority, resets, finite-input validation under fast math,
amplitude limits and inherited-side preservation. Existing angle/desync and
combat-delivery tests also pass. These tests verify command behavior, not
server animation equivalence or kill/survival improvement.

## November 24 update

Yaw modes 5 and 6 select four equally spaced offsets within Yaw_Range. Random four-position yaw and random desync magnitude are the new defaults. Each packet group holds its chosen angles through the send command. Per-condition overrides accept modes 0 through 6. Existing saved configurations can override the defaults.

Resolver learning now uses 27 contexts with upward pitch distinct from downward and inverted pitch. The previous 18-context resolver file is incompatible and is skipped. Fresh outcomes rebuild the tables. Backtrack feedback reports the candidate count of the selected record.

Validation passed 75 policy checks and 2,800 packet groups across 28 pattern combinations. Release Win32 built successfully. Combat effectiveness and server-applied angles require in-game measurement.

## November 24 final pattern additions

Yaw_Pattern 7 sweeps eight equally spaced offsets within Yaw_Range.
Yaw_Pattern 8 alternates sides with a randomized magnitude between one quarter
and the full configured range. Desync_Pattern 4 cycles four magnitudes between
the minimum and maximum. Desync_Pattern 5 pulses the maximum once every three
groups and uses the minimum for the other two.

The Settings page exposes Yaw pattern and Desync pattern sliders.
Per-condition yaw overrides accept modes through 8. Values remain fixed through
each packet group's send command. These controls use the existing v34 command
and animation paths. Their combat effectiveness remains unmeasured.

The resolver collects pending yaw evidence in one queue pass per selection,
replacing two passes per configured angle. The Release Win32 build succeeded.
Additional tests were skipped at the user's request.


## v6.0 adaptive pattern selection

Yaw mode 9 shuffles eight angles without replacement and avoids immediate
boundary repeats. Mode 10 selects among modes 6, 8, 9 and 3 using incoming
shot/head outcomes for the opponent and movement condition, with pooled evidence
as a fallback. Choices remain fixed through a packet group. Shot/use interruptions
preserve the shuffle bag and phase. Feedback carries the historical arm captured
when the incoming event was observed; its timestamp is an estimate.

The default Yaw_Pattern is now 10. Existing condition overrides still apply and
saved configurations can retain earlier values. The Anti-aim page accepts modes
through 10. AA PATTERN reports the configured mode, applied family, and adaptive
arm. None of these patterns changes the existing send policy or promises to
prevent an opponent from resolving server-visible angles.

Validation for v6.0 is build-only. Earlier test results above concern earlier
versions. Combat effectiveness and performance remain unmeasured.


## v6.1 default rollback

The 00:09:29 v6.0 session contains two headshot deaths and only six outgoing
shots. It is too small and differs from earlier sessions, so it cannot validate
the adaptive family selector. Yaw_Pattern defaults to 6 again. Adaptive mode 10
and shuffled mode 9 remain available. Prediction_Poses defaults to 0 separately.
The firing-path corrections and rejection diagnostics are documented in CHANGES.md.
Validation is build-only; combat effectiveness remains unverified.


## v6.2 coherent groups and bounded side learning

Final signed desync and pitch now stay with the packet group's yaw reference
and magnitude until send. The first three uninterrupted anti-aim commands own
the turn phase after a shot/use interruption. The existing turn guide also
covers the lower part of the default 65-90 requested magnitude range; the
near-90 path is unchanged. Magnitudes below 45 retain their prior behavior.

Anti_Aim_Side_Learn 1 learns the final side after random Pose_Break mirroring.
It applies in Pose_Break mode 1 with walking movement and no freestanding side.
It preserves inherited choices while evidence is sparse, then keeps each side's
probability within 25-75%. Yaw_Pattern remains 6, Desync_Pattern remains 3,
Prediction_Poses remains 0, and existing manual overrides remain available.

A bounded history records final send decisions. Incoming shot/outcome bundles
capture one historical context and split side evidence across an uncertainty
window, retaining unassigned mass. Firing, partial sequences, missing history,
and stale gaps do not receive a side label. AA SIDE and DEFENSE FEEDBACK expose
the new state. Timestamp reconstruction and final-side targets are approximate.

The resolver and aimbot source files were hash-checked as unchanged. Validation
is Release Win32 build only, with no simulator, regression, or gameplay runs.
Survival and frame-time gains remain unmeasured.


## v7.6.1-r2 cold-start learning and adaptive default

Side learning no longer waits for three weighted outcomes per side. Until then
an opponent's own outcomes lean the side through symmetric Beta(1,4) means,
scaled by how much is known, so the positive-side probability stays within
40-60%. After three outcomes per side the 25-75% rule above applies. Pooled
rows alone do not lean a fresh opponent before they reach three per side.

The adaptive family learner (mode 10) scores each arm with the opponent's own
rows plus a prior from the pool that leaves out his rows and counts for at most
four shots. Earlier builds used the pool alone until he had eight shots.

Yaw_Pattern defaults to 10 again, reversing the v6.1 rollback. That rollback
said one small v6.0 session could not validate mode 10, and that is still
true: set Yaw_Pattern 6 for the r1 behavior. Pattern offsets are now clamped to
Yaw_Range; under /fp:fast the outer positions of modes 5, 7 and 9 came out a
few millionths of a degree past it.

Validation: Release Win32 build and tests/run_tests.ps1, including the new
tests/defense_side.cpp and tests/anti_aim_adaptive.cpp. Gameplay effect is
unmeasured.
