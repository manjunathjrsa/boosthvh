# r12.9.9: latest log review and verified learning fixes

Implemented 7 December 2026. The analyzed session ran on 6 December,
23:26:53-23:40:53, using r12.9.8. Its opponent occupied slot 2 throughout.
The snapshot and machine-readable counts are preserved at
`logs/analysis/20261206-r12_9_8-latest-baseline.log` and
`logs/analysis/20261207-r12_9_9-baseline.json`.

## Measured session baseline

| Measurement | Observed |
| --- | ---: |
| Head hits per logged outgoing shot | 44/304 = 14.47% |
| Recorded kills | 32 |
| Chest contacts despite head-only intent | 59 |
| All non-head contacts | 62 |
| Record-path head hits | 38/186 = 20.43% |
| Forecast-path head hits | 6/118 = 5.08% |
| Incoming event bundles with head contact | 17/170 = 10.00% |
| Firing-tagged incoming bundles with head contact | 6/40 = 15.00% |
| Non-firing incoming bundles with head contact | 11/130 = 8.46% |
| Head share of hurt events | 17/59 = 28.81% |
| Headshot share of deaths | 17/17 = 100% |
| Reconstructed forecast position error, median | 43 units over 118 checks |

Outgoing shots include 28 unknown outcomes. Head contact, headshot death and
incoming-event rates have different denominators and must not be substituted for
one another. Incoming bundles are client event groupings, not authoritative
server bullet counts. Miss diagnoses and forecast checks are client estimates.
Opponent mix and play conditions differ from older sessions; these numbers do
not establish a causal improvement over another build.

Startup showed the intended defaults: extrapolated resolver 2, pose-aware
prediction 0, optional wait 0, mixed-packet evidence 1 and pitch recovery 1.
The previous profile refresh was therefore not a missing-feature activation fix
for this session.

## Confirmed defect: historical pitch evidence could dominate indefinitely

The resolver restored 68 head and 86 chest/stomach results for network pitch
179.91, using pitch +90. No pitch-arm switch was logged in this session.
With ordinary decay disabled, restoration copied all historical counts and live
learning never bounded them. The normal switch test requires at least three
body results and more than three bodies per head. Starting from 68/86, even a
run with no further head hits required 119 additional qualified body results.

`Pitch_Evidence_Bound` in `src/aim/Combat_Angles.hpp` now applies the existing
eight-result restoration budget during both restoration and learning. Scaling
retains the existing pitch arm and head/body ratio. The memory file version and
layout remain unchanged. `Bruteforce.hpp` reports original and effective weights
in `PITCH PRIOR` when restoration scales the history.

`Update_Animation.hpp` uses the same engine-free evidence updater after its
existing target, slot and used-pitch checks. Unsupported hitgroups do not age or
alter the counters. Qualification of record hits, wall hits and close forecast
passes is unchanged. The optional 0.85 decay retains its existing switch
thresholds and remains disabled by default.

In the controlled 68/86 regression, the ordinary path now responds after **5**
consecutive qualified body results, versus **119** previously. After a long
head-success run it responds to 12 consecutive qualified body failures; an empty
history retains the original three-body floor. These are adaptation tests, not
predicted live hit rates. Body hits remain failed head attempts.

## Confirmed defect: a new height could be discarded after one result

At 23:29:57 the height learner selected arm 1, then moved to arm 2 after arm 1's
first result. The six-result evidence floor applied only to the initial arm.

`Aim_Height_Arms.hpp` now prevents jumping from one untested height to another
until the current height has six qualified results. Returning to an already
tested, better height remains allowed; the change does not force six attempts
away from a known working height. A small saturated qualified-result counter is
separate from aged statistical weights, so halving evidence does not restart
completed trials. Existing reset paths clear it. Feedback still belongs to the
height actually selected; a late result cannot be credited to a new height.

The logged 2/10 initial-height fixture no longer jumps from arm 1 to arm 2 after
one failure. A separate fixture with a poor tested initial height permits the
next untested height after six qualified failures. Existing simulations for
working configured heights, better lower heights, bounded exploration, changed
conditions and evidence aging still pass.

## Build and verification

- Release/Win32 ClangCL rebuild succeeded: **0 warnings, 0 errors**.
- **58 test groups passed**, including Python regressions and native v34 model
  checks. The existing unused `Packets` warning at
  `tests/distribution_prediction.cpp:238` remains in the test suite.
- New `tests/pitch_evidence.cpp` covers the logged prior, cold starts, prolonged
  success, changed outcomes, unsupported groups, optional decay, invalid counts
  and large finite inputs under the release floating-point options.
- `tests/aim_height_arms.cpp` adds the logged cascade, trial completion, late
  feedback, return to a tested height, reset and evidence-aging cases.
- Source, tests, profiles, CPL and resolver memories from before this task are
  preserved at `logs/rollback/20261206-r12.9.8-before-pitch-evidence-fix/`.
- Installed identical binaries at `Release/Compitator_Ware.cpl` and
  `Release/Compitator_Ware_r12_9_9.cpl`. SHA256:
  `85873319619BA42D6AC30596FE07A6F5EEB7E5232B97D47E893D01E02F8FD750`.
- Build/check logs: `logs/build/V7_6_1_R12_9_9_BUILD.log` and
  `logs/build/V7_6_1_R12_9_9_CHECKS.log`. Package verification is in
  `build/review/r12-9-9/verification.json`.

## Remaining limits

There is no post-fix live session yet. No measured win-rate or incoming-headshot
reduction is claimed. Existing head-only targeting and AA settings are retained;
this release fixes resolver/height learning rather than introducing new AA
angles or enabling experimental air control. The firing-tagged incoming rate and
forecast accuracy remain weaknesses to measure in the next session. Alternative
head points without a matching learned height arm still do not train a different
arm. Physical latency and missing server-side hitbox truth remain outside these
offline tests.

Start a new game process to load r12.9.9. The next log should identify that version
and show bounded `PITCH PRIOR` weights when old memory exceeds the limit. Compare
record/forecast head results and firing/non-firing incoming rates separately,
using matched opponents and settings where possible.
