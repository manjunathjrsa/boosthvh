# Defense simulation audit — 23 November 2026

The earlier Kaise percentage is reproducible inside its original Monte Carlo
model. It does not validate a client improvement or the latest delivery patch.

Command:

```powershell
python tests/defense_model_audit.py --runs 2000 --output Release/Defense_Model_Audit_2026-11-23.json
```

Three fixed, disjoint seed ranges per case, 2,000 trials each: 6,000 trials per
case, 18,000 total. No tuning, seed selection or repeated attempts to cross 20%.
The model uses 360 blocks per trial and evaluates the last 180 blocks.

| Input case | Observed intact hits/shots | Observed broken hits/shots | Simulated always-broken hit rate | Simulated adaptive hit rate | Relative incoming-hit reduction |
|---|---:|---:|---:|---:|---:|
| Original Kaise, all airborne speeds | 2/8 | 10/27 | 38.10% | 29.47% | +22.64% |
| Kaise, recorded speed 940+ | 0/2 | 9/23 | 39.91% | 24.48% | +38.65% |
| NIGHT1717, latest session, recorded speed 940+ | 11/35 | 12/139 | 9.25% | 12.41% | **−34.23%** |

Positive reduction means fewer simulated incoming hits. Negative reduction
means more. These are not outgoing headshot rates, kill rates or live results.
Kaise's speed-filtered estimate relies on only **two intact observations**; its
larger percentage is not stronger evidence. Even the original Kaise model's
central 90% of simulated-world differences spans −5.74 to +30.00 percentage
points, including regressions. This is not a confidence interval for live gain.

The original script mislabeled its all-airborne Kaise counts as 940+ speed data.
Its documentation now identifies that mismatch. `simulate` accepts explicit
counts while retaining the original defaults, so the legacy result is preserved.
The new audit reads counts from the logs and prints all cases, including losses.

The NIGHT1717 result arises because the observed broken-state hit rate is already
lower than the intact-state rate. In this model, exploring the intact arm can
lose to always choosing broken. That is a hypothesis to investigate, not evidence
that the live client should permanently select one arm: movement, exposure,
opponent selection and other settings can confound the observational counts.

Limitations that prevent validating the requested new 20% gain:

- The baseline always chooses broken; it is not the preceding client build,
  which already has the adaptive learner.
- A logged intact/broken state is not a controlled cap-4/cap-14 experiment.
- The model learns all incoming hits. Production can learn head hits only.
- Logged speed and state are not authoritative measurements at enemy shot time.
- The current patch changes waits and feedback handling. This model contains
  neither mechanism and cannot measure their effects on combat outcomes.
- The old Kaise data are reused to reproduce the old result, not held out as
  fresh validation. No outcomes are invented for absent server hitboxes.

No client code or binary was changed for this audit. The new 20% client gain
remains unverified. Full numeric output: `Release/Defense_Model_Audit_2026-11-23.json`.
