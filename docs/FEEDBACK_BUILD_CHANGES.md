# Feedback correction build

This build corrects learning errors in the existing aimbot prediction and
anti-aim adaptation. It does not establish improved kill rate against w33,
Kaise, NIGHT1717 or other opponents.

- Prediction calibration previously treated the error remaining after an aim
  correction as the full timing bias. In a steady feedback loop that learns
  roughly half the bias. Each check now records the correction actually used
  by that shot and adds it back when learning the bias. Delayed feedback uses
  the old shot's correction, not the newest correction.
- Spawn clears calibration and unfinished prediction checks. Old-life feedback
  cannot update the next life's calibration.
- Defense learning previously combined an estimated historical shot time with
  current movement speed. A delayed hit could therefore train the wrong speed
  context after landing or accelerating. A 256-command history now records
  speed and both selected break-lag arms. Delayed shot/hit feedback uses the
  entry at or before its estimated time; absent or stale history is skipped.
  This fixes credit assignment, not the accuracy of the shot-time estimate.
- Server transitions and local spawn clear defense history.

Validation: Release Win32 build; prediction-calibration regression tests,
including closed-loop delayed feedback; paired old/new reference models across
21 fixed biases and 10 feedback delays; defense-history regression tests for
delayed speed transitions, arm changes, missing history, wrap, rewind and reset;
390 existing pose-break checks.

The constant-bias models test a known feedback failure. They contain no game
hitboxes, enemy resolver or lethal damage model. Their residual improvements
must not be reported as live headshot, kill or survival gains. The pose-break
test's printed synthetic rates are preexisting tests and do not measure gains
from this patch. The latest log still supplies only 15 gradeable extrapolated
paths; the new build must be exercised before an opponent-specific gain can
be measured. Shorter aim waits from earlier changes can trade accuracy for
responsiveness; weapon and geometry gates still apply.

Artifact: `Release/Compitator_Ware.cpl`. Startup identifies this build as
`DEFENSE v5.4`.
