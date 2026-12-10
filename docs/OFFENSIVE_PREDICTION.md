# Offensive correction — r12.9.4

The same resolver and prediction rules apply to every target. Names are used
only for capture and analysis. The r12.9.3 AA activation fix is retained.

The extrapolated resolver previously allowed a strong record-shot posterior to
control its initial extrapolated choices while trajectory misses correctly
produced no yaw outcome. Record history now transfers at most 0.12 either side
of the configured angle prior, with two pseudo-observations. Confirmed
extrapolated head/body results still override that weak starting point. The
mean used by pose-aware targeting now matches the selection learner's mean.

Pose-aware targeting can prefer the resolver's exploration candidate when its
computed head score is within 10% of the best evaluated ray. It returns that
ray's actual score, with no exploration bonus added to hit confidence. A weak
candidate does not displace a proven stronger pose in the budget fallback.
Blocked or body-first rays retain their existing rejection. The ordinary
extrapolated path also uses the corrected prior and existing attempt-based
exploration. Prediction misses remain ungraded for yaw.

`Extrapolate_Recent_Curve 1` (default) adds a bounded endpoint-curve refinement.
Sixteen received positions support a recent three-point circle and up to nine
past-prefix forecasts against the existing longer circle fitter. The validation
target is always an already received position excluded from its fitted prefix.
At least four usable checks, a 10% improvement and a one-unit absolute gain
are required. Current speed, heading, turn sign and air-acceleration limits
must also agree with the existing forecast. Otherwise it uses the old inputs.

The correction changes only the opponent forecast's horizontal starting
velocity and turn. Gravity, collision simulation, vertical velocity, send
decisions, firing priority, wait budget, confidence settings and head-only
targeting retain their existing implementations. It adds no traces or bone
builds. Preparation is cached until a new accepted update; an isolated test
measured about 0.010 ms average and 0.036 ms maximum for dirty preparations.
`Extrapolate_Recent_Curve 0` restores the previous horizontal model inputs.
`PREDICT MOTION` identifies a selected short arc and its validation errors,
plus the exact horizontal starting vector for later replay.

Capture accepts comma-separated focus terms. The new default is
`Opponent_Capture_Name "Maxpro,Kaise"`; either name binds its own connection
and follows subsequent renames. This has no role in combat selection.

The native C++ replay covers 1,256 completed path cases, including 126
conservatively identified archived Kaise cases and 34 recent Maxpro cases.
Identity requires matching named observations on both sides of the shot.
Missing update brackets and ambiguous identities are not invented.

| Counterfactual horizontal position error | Before | After |
| --- | ---: | ---: |
| All 1,256 cases, mean units | 59.53 | 59.34 |
| Kaise, mean units | 49.34 | 49.23 |
| Latest Maxpro, mean units | 45.53 | 44.41 |
| All cases within 4.5 units | 25 | 27 |
| All cases within 12 units | 124 | 120 |

These gains are modest and include regressions at another tolerance. The
replay holds each old shot's lead and selected point fixed, applying the
difference in free horizontal motion projections. Older starting vectors are
reconstructed where exact telemetry is absent. It does not resimulate server
collision, pose selection, the new resolver choices or actual head hits.
Consequently these numbers are neither measured kill-rate gains nor proof of
a stronger resolver against Kaise. The full rows and limitations are in
`build/review/r12-9-4-path-replay/report.json`; reproduce with
`tools/offense_path_replay.py` and the compiled `recent_curve` test runner.

Regressions cover stale record-memory exploration, confirmed-winner preference,
pose-aware near-best exploration, blocked-head fallback, curve tangents and
projection, clean-arc fallback, bad inputs, discontinuities and caching.
Capture tests cover both names. The r12.9.3 CPL and original source are retained
in `logs/rollback/20261206-r12.9.3-before-offense-fix/`.
