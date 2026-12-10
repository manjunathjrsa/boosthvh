# r12.9.10: offline-gated prediction/AA implementation

Built and installed 7 December 2026. This release implements the planned candidate policies and replay infrastructure, with active feedback/diagnostic corrections. It does **not** claim a verified live headshot or win-rate improvement.

## Active changes

- Prediction and close-pass feedback carry session, model epoch, resolver revision, clock source, interval and policy identity. Incompatible late results are discarded. Calibration uses the captured interval.
- Shot timing records its input, base execution estimate and planned hide-shot delay once. Serialization is explicitly distinct from acknowledgement.
- Forecast inputs share one incumbent parameter builder, preserving cycle fallback and vertical motion. Nonfinite trajectories are rejected.
- Focused record shots export bounded, round-trip-precision client hitboxes and rays: at most two geometry sets per second, with missing/dropped geometry kept unknown. The first hitgroup is tested, so body obstruction is not a head success. No extra bone builds or engine traces are added by capture.
- Head verdicts separate confirmed head/non-head results from unresolved record/forecast misses. Old miss labels remain heuristic.
- Diagnostic focus now includes Maxpro, Night1717 and Kaise. Existing movement, head-only policy, profiles and resolver memories are preserved.

## Implemented policy candidates and selected defaults

`Prediction_Model_Mode`, `AA_Model_Prefix_Mode`, and `AA_Adaptation_Mode` support 0 baseline, 1 shadow, 2 control. All three ship at **0** because the promotion gates did not pass. The existing r12.9.9 gameplay policies remain selected; correctness and capture changes above are active.

The forecast selector uses fixed-capacity prospective comparisons, six recent comparable results, movement/clock resets and no future-data selection. Packet-held positions are graded at their observed simulation timestamps, keeping packet phase separate from trajectory error.

The AA prefix evaluator scores actual legal serialization prefixes against uncertain native animation states, preserving firing/send priority and the 0.25 ms budget. Its score is feet-yaw separation, not an authoritative headbox measurement.

Hybrid AA retains the shared policy, adds bounded connection-scoped evidence, requires 12 effective observations with 3 exposure units per combination, caps influence at 25%, expires old feedback and falls back under crossfire. Personal recovery cannot become a sticky second transient. No names select gameplay policies. The synthetic shared/personal/hybrid experiment is a risk-model test only and cannot promote real head protection.

## Archived evidence and numerical results

The canonical dataset contains 145 sessions, 6,058 reconstructable forecast records, four named Maxpro sessions (215 outgoing shot rows) and 20 Night1717 sessions (1,210 rows). These span historical builds and must not be pooled as a current-version benchmark.

The detailed Maxpro session has 5,775 capture records and 4,828 fresh angle samples. Its most common received pitch is approximately 179.91, already covered by our existing signed-pitch family. Advertised angles do not identify private commands or authoritative desync. Night1717's older sessions lack equivalent detailed capture.

The final same-timing path counterfactual evaluated **5,107 cases**. Median reconstructed position error changed from **39.43 to 41.08 units**; p95 changed from **153.82 to 164.99**. This fails the forecast gate. It holds historical shot timing/geometry fixed and cannot establish head-hit or firing-cadence gains. No thresholds were relaxed to enable it. Intermediate debugging evaluations are retained; the final partition was inspected during development and is not an independent certification.

Session partitions are chronological 60/20/20, with whole sessions and conservative identity association. Duplicate/conflicting sessions, stale clocks, missing observations and unknown geometry are explicit. Cases with insufficient history/horizon or stalled/reversed simulation clocks are excluded from the path comparison.

## Local bot harness: limitation

The version-checked fixture DLL and isolated runner were implemented. Installed files are mounted/copied without editing the original installation. The installed EXE requires elevation; an unmodified workspace copy starts but the isolated engine exits with access violation during startup/shutdown (`scenefilecache.dll`), after plugin-load failure. **Zero authoritative server fixtures were produced.** This validation is unavailable, not passed. The candidate policies therefore retain their baseline defaults. No further opponent matches or confirmation are required for that selection.

The harness uses Episode One API references, checked against installed interface strings; its full runtime ABI remains unverified because no fixture completed. Reference: [legacy player/bot interfaces](https://github.com/alliedmodders/hl2sdk/blob/episode1/public/dlls/iplayerinfo.h), [plugin callbacks](https://github.com/alliedmodders/hl2sdk/blob/episode1/public/engine/iserverplugin.h).

## Verification and artifacts

- **63 test groups passed**, including native animation-oracle and new forecast, hybrid, geometry, dataset and release-gate regressions.
- Win32 Release build: **zero warnings/errors**. The pre-existing unused `Packets` test warning remains.
- Both installed CPLs match SHA256 `231D1034FED8C8745B91F7011A29D947223B073BDB65ADE28153CC56D74AA7AE`.
- Rollback: `logs/rollback/20261207-r12.9.9-before-replay-aa-plan/`.
- Reports and replay inputs: `build/review/r12-10/`. Bot-run status: `build/offline-v34/report.json`.
- Build/check logs: `logs/build/V7_6_1_R12_9_10_BUILD.log` and `logs/build/V7_6_1_R12_9_10_CHECKS.log`.

Commands:

```powershell
python tools/engagement_dataset.py
python tools/evaluate_forecasts.py
python tools/head_trace_report.py Release/Compitator_Ware_Log.txt --output build/review/head-rays.json
python tools/run_offline_v34.py --prepare-only
python tools/select_release_defaults.py
```

Start a new game process to load r12.9.10. Future logs can diagnose actual head-ray/pose mismatches without pretending that missing historical geometry was observed. Live improvement, frame-time change and authoritative bot head-contact reduction remain unmeasured.
