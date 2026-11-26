# V7.5: latest-log fixes

The audited segment is v7.4 only, from 14:48:31 to 15:34:29 on 25 November
2026. It contains 788 reported shot outcomes. Record shots: 47 heads and 121
body contacts in 368 outcomes. Predicted shots: 7 heads and 22 body contacts in
419 outcomes. One live shot hit the head. Unknown outcomes are included in
these denominators; client miss classifications are diagnostic estimates.

There were 228 sampled positional checks, with a correct packet count in 62.
Mean feet error was 89.65 units, and was still 81.94 units in checks whose packet
count matched. This establishes both timing and path problems. It does not
establish an independently measured resolver angle or server hitbox pose.
The read-only audit and source-log SHA256 are saved in
`Release/V7_5_LOG_BASELINE.json`.

## Changes

- Recent positions now supply an automatic arc model when at least five of
  the last eight positions establish a consistent circle over 80-500 ms. The
  fit derives the endpoint tangent and angular speed together, rather than
  rotating a single packet's chord velocity. The log shows steps of 13-14
  simulation ticks carrying about the same displacement as adjacent four-tick
  steps; that previously looked like a sudden speed change. The fit uses the
  observed simulation clock; it does not rewrite authoritative timestamps.
- The fit rejects reversals, almost straight or degenerate geometry, excessive
  radial/phase residuals and implausible speed/turn. Spawn, stops, teleports,
  invalid clocks and ground/air transitions reset its window. It is computed
  once per accepted update and cached, with fixed storage and bounded loops.
  Existing velocity prediction remains the fallback. Vertical motion and
  collision tracing continue through the existing gravity/hull simulation.
- Circular chord reconstruction now corrects its shortened magnitude as well
  as its heading. Samples beyond the supported 24-tick packet model are
  omitted from the cycle distribution instead of becoming artificial 24-tick
  observations; fallback-clock samples do not train the cycle mean.
- Prediction checks count stationary accepted updates, matching the renewal
  model. Lead calibration trains only when packet counts agree, excluding the
  ambiguous 8+ bucket, so a wrong packet count does not train a small path bias.
- Local SetupMove preserves replicated maximum speed and base velocity.
  Previously it replaced maximum speed with weapon-script speed and cleared
  base velocity before every native prediction call. The installed native
  SetupMove at client `0x2412B8E0` copies player `+0xDA0` to move-data `+0x3C`;
  static inspection confirms the native path consumes that supplied speed.
  Repeated `m_flMaxspeed` corrections in the log motivated this fix; its
  contribution to all velocity/origin corrections remains unmeasured.
- The air-acceleration reader accepts large finite boost-server values instead
  of labeling values at or above 100000 unreadable. Arithmetic is capped at
  1000, beyond the prediction turn cap's saturation point. Parent reads are
  checked, and logs identify name, parent and value failures with raw bits.
  The old log did not identify which guard failed, so this is not a claim that
  the server used a particular air-acceleration value.
- `PREDICT MOTION` reports which path was used, raw/starting speed, turn and
  fit residuals. `AIM WAIT` distinguishes distance, packet rhythm and timing
  rejection instead of combining them in bit 128.

## Performance, keys and validation

The 126 performance windows with 100% foreground ticks had a median of
193 FPS. Background-limited windows must not be mixed into that figure.
Sampled slow frames were often dominated by native packet processing or
prediction; the log does not isolate a persistent resolver CPU regression.
This release adds no additional world traces to the prediction path.

V's immediate and deferred camera-state checks succeeded. P's command was
executed, with the engine storing 10 after the request for 1, consistent with
the installed native ConVar minimum. Existing key behavior and the accepted
v7.2 Insomnia circle steering are retained. The log does not provide a
controlled basis for another anti-aim pattern change.

Validation is Release Win32 compilation/linking, static source/disassembly
review and a read-only log audit. No simulator, gameplay, injection or
regression executable was run. Post-change hit rate, prediction error and
FPS gains are unmeasured. Build output:
`Release/Compitator_Ware_v7_5.cpl`; hashes and alias status:
`Release/V7_5_BUILD_MANIFEST.json`. V7.4 binaries and selected pre-change
sources in `_v7_5_rollback` are preserved.
