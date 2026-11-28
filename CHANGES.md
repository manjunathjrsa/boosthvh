# Changes compared to the original code

## V7.6.38 - true-position forecast learning, jump gravity, distinct-only hedge paths (27 November 2026)

Built forward from the uncommitted v7.6.37 after reviewing it. Scope was limited, at the user's request, to fixes
that improve the resolver or anti-aim. Forced head-only aim, AA policy and all firing thresholds are unchanged.

- **Forecast pose learning now learns.** v7.6.37 captured each yaw's hit groups at the *predicted* feet. It learned
  only when the delayed `PREDICT CHECK` put the real feet within 8 units (4 vertical). That bar was met by 32 of 492
  checks (6.5%) in the two current logs (v7.6.1 sessions excluded); the median path error is 25-37 units. The shot
  now reserves only the identity of the record that supplied the forecast (ring index, simulation time, applied
  pitch). The grade then takes the hit groups along the fired ray with that record moved to his *true* feet: the
  check's last packet before the shot ran. Any registered contact whose groups differ between built yaws can teach
  his yaw, however far off the path was. An overwritten or rebuilt record abstains. Misses still never punish a
  pose, and pitch/context rows, the 1.5 s pairing window and identity resets are kept. The fire-time ray work (8
  group traces per shot) is gone. New `FORECAST GRADE` line per graded check (record kept/abstained, the eight
  true-position groups, path error). `FORECAST LEARN` text updated.
- **Grounded-start jump gravity.** The main forecast path starts grounded when his update was on the ground (new in
  v7.6.37). At over 300 u/s the simulator then auto-jumped him with `On_Ground` still set. The next 4-tick segment
  rose without gravity, so the jump arc and his head came out high. Measured on the same fixture, the apex was
  69.08 units instead of the game's 57.00, so the head was up to 12 units too high. The jump now leaves the ground;
  the regression passes at 57.00 and fails with the old line.
- **Hedge paths only when distinct.** In v7.6.37 the alternative path ran for any landing or any turn over 0.1 rad/s.
  A slow landing (where the no-jump flag changes nothing) and small turns produced copies of the main path. Each
  copy took three of the main path's six timing slots and up to 32 hull traces from the shared frame budget, which
  the anti-aim defense planner also uses. Now the alternative is computed only after the pose model builds, and only
  over the ticks it reads. The no-jump landing runs only when the main path actually jumped again (new
  `Motion_Jumped` flag). Half the turn runs only when it can move him at least 4 units (speed × |turn| × T² / 4). The
  path is kept only at a probability-weighted RMS distance of 4 units or more from the main path. A rebuild failure
  falls back to the single-path model.
- **No-jump hedge friction.** The no-jump landing hedge slid on at bhop speed on the ground. It now slows with Source
  ground friction (stock `sv_friction` 4) down to 250 u/s. From a 1000 u/s landing after 0.3 s it ends 27 units
  short of the jump path instead of level with it. The main path keeps its intentionally frictionless runner.

Not changed (reviewed, no resolver/AA gain): the alternative path's positional chance at full probability (weighting
it would add a firing veto), README/CONFIGURATION placement, `review_latest_session.py` FORECAST counts.

Validation: Release/Win32 build with zero warnings/errors, 1,646,592 bytes (`.data` unchanged; an early -1 default
had moved the 281 KB learner array into initialized data and was reverted to zero). 23 C++ regression executables,
one compile-only check and 18 Python tests pass. New fixtures cover true-position groups (a ray that meets no pose
at the record's own position but separates yaw 2's head from yaw 5's body at his real feet), ring-slot overwrite,
pitch rebuild, idempotent grades, either feedback order, the jump apex, the `Motion_Jumped` flag, friction to
run speed, and hedge distinctness. Gameplay gains are not measured; check `FORECAST GRADE` / `FORECAST LEARN`
counts and forecast head hits in the next session.

## V7.6.37 - forecast pose learning and bounded movement alternatives (27 November 2026)

Implemented forward from v7.6.36 and the corrected Kaise audit. His available
historical encounter remains zero kills/zero head hits; this release has not
been tested against him live.

- Enabled `Prediction_Poses` by default. Sparse record masks are now respected
  while building, scoring and proposing yaw centers. Unbuilt matrices are never
  read and their prior mass stays unknown. The prior implementation assumed a
  complete candidate array even though current record maintenance is sparse.
- Added separate opponent/pitch/context forecast evidence. Reserve geometry
  groups at firing, pair delayed contact and position grades by serial in either
  order, and learn only differential contacts when reconstructed feet error is
  <=8 units and vertical error <=4. Unknowns, misses, stale feedback, serial reuse,
  model/angle-revision changes and unrelated opponents cannot penalize a pose.
  No persistent resolver file layout changes. These bounds are conservative
  client heuristics, not proof of the server pose.
- Joint ranking retains six slots: up to three times across two paths, or six
  times for one path. The optional second path uses half the observed turn, or
  keeps the player grounded after landing. It has a 25% hedge weight and can be
  abandoned before any additional native trace when the shared budget expires.
  Geometry capture for learning is also skipped when budget is exhausted.
- Collision simulation now accepts explicit initial grounded state and an
  optional no-jump landing branch. Existing callers keep their default behavior.
- Positional confidence remains separate from the joint score. Enabling eight
  yaw hypotheses must not divide an existing 4% positional chance into a new
  automatic firing veto. Mandatory compensated head-first geometry, native range,
  native weapon timing and explicit user thresholds remain. No cooldown added.
- `FORECAST SELECT`, `POSE PREDICT` and `FORECAST LEARN` report choices/evidence.
  Existing AA learning and speed-specific audit cohorts remain; this build does
  not force an AA cap based on two intact-history Kaise shots.

Validation: complete optimized Win32 checks, new tests of the actual pose builder
with sparse geometry, feedback ordering/identity/expiry, and landing behavior.
Open-space replay uses the runtime motion integrator and only pre-shot history:
397 earlier coherent-airborne samples, six samples in the later session. The
half-turn branch was closer on 42.1% and 66.7%, respectively. Earlier median
horizontal error was 35.12 full-turn versus 37.35 half-turn; later 35.76 versus
35.52. This is a sensitivity diagnostic without map traces or head geometry,
not a replay of the final selector or evidence of improved kills/FPS. Retained
25% hedge is an implementation assumption, not fitted to these outcomes.
Report: `logs/build/V7_6_37_PATH_SENSITIVITY.json`.


## Kaise encounter audit - corrected evidence and next priorities (27 November 2026)

Kaise remains an unmet benchmark: **zero recorded kills and zero head hits** in
the available exact-alias encounter. The only matching session is 21 November
21:37:48, with a DEFENSE v5.2 startup header, in
`logs/runtime/Compitator_Ware_Log.1.txt`. It is not a v7.6.36 Kaise evaluation.
The source hash and event line references are in
`logs/build/KAISE_ENCOUNTER_REVIEW_2026_11_27.json`.

- 47 outcomes: 16 body contacts (14 chest, two arm), 25 misses, six unknown;
  six deaths, all headshots. 43 shots were forecasts (zero head, 15 body),
  four were record shots. The only explicit record-age field is newest/0;
  increasing backtrack depth has no demonstrated benefit on these attempts.
- The old audit stopped at the last named death and omitted the following
  prediction check. The complete session has 24 checks, 16 correct packet
  counts, median feet error 30.5 units. Even the correct-count subset has a
  25.5-unit median error. Packet-count accuracy does not establish path accuracy.
- The earlier fast-air projections pooled all airborne speeds: 2/8 intact
  versus 10/27 broken includes speed 2 and 99. At actual speed >=940 the
  observations are 0/2 intact and 9/24 broken. Those two intact shots cannot
  support the earlier claimed defensive improvement. Monte Carlo output and
  the synthetic C++ test now label their assumptions explicitly. They do not
  validate Kaise-specific gains or recommend forcing one choke cap.
- The replacement audit uses exact aliases, one session, all delayed session
  diagnostics, actual speed cohorts, separate unknown outcomes and separate
  hurt/shot matching counts. Reused named slots exclude anonymous diagnostics.
  It no longer invents head-hit conversions or future kill probabilities.

Current-code follow-up: v7.6.36 session 27 November 21:51:41 contains no Kaise.
It has 30 head hits among 86 outcomes overall, but zero heads among 11 forecast
shots. All 11 forecast motion diagnostics use record resolver candidate 1;
`Prediction_Poses` is 0, and the recent-arc fit was not ready on those attempts.
The forecast call records no yaw attribution (`Has_Angle=0`), so ordinary
record-yaw feedback does not adapt that forecast choice. A failure of position
prediction must not be blindly learned as a wrong yaw.

Next implementation priorities are a separate forecast-pose selection/feedback
path, bounded joint timing/path/pose candidate ranking, and turn/landing model
comparison on chronological raw PATH replays. Record yaw learning, head-first
geometry, native firing timing and the existing command budget must remain.
Use current geometry to reject impossible candidates; avoid another automatic
confidence floor or cooldown. The Kaise archive lacks raw PATH data and server
hitboxes, so it cannot certify alternate hits. Test generalization on other
opponents and later sessions rather than claiming a single-opponent improvement
will dominate everyone. AA comparisons must match speed and firing exposure.

This review changes audit tools and their interpretation, not runtime combat
settings. The installed v7.6.36 and BEST binaries remain byte-for-byte intact.

## V7.6.36 - remove added firing delays and forecast starvation (27 November 2026)

Built forward from user commit 8b7c9f4. Reviewed the v7.6.35 session
21:28:46-21:38:16 in `logs/runtime/V7_6_36_REVIEW_2026_11_27.txt` (SHA-256
a300693d9bbefb11c20e02d1b3c24d14b27096360bd70c0127fa92f98ebc3e69).
There are 32 attributed outcomes and only one forecast shot. Against the fast
lag-breaking target, ready scans repeatedly declined modeled chances around
4-6% against the added 25% precision floor (30% on a slow weapon). Completed windows recorded 1,253 confidence declines, 84 recovery-held commands
and 17 wait windows containing the range limiter. Recovery itself was not reached
in many of those scans (`spread sampled 0`), so it cannot explain every idle
window. The user explicitly requested removal of the extra cooldown.

- Removed accuracy-recovery timing and adjacent-input pauses. Only duplicate
  processing of an identical input is rejected; a new native-ready input can
  attack immediately. One attack per generated burst remains. Removed recovery
  and precision-threshold controls are ignored if present in older profiles.
- Removed automatic 25% precision and 20-30% slow-weapon forecast floors.
  Forecasts use `Extrapolate_Minimum_Hit` directly (default 4%). This removes an
  indefinite software veto; it does not establish that weak forecasts will hit.
  Native readiness, final obstruction/head-first geometry and explicit user
  confidence requirements still apply. Optional forecast waits default to zero.
- Removed the arbitrary 1,000-unit default forecast cap. An explicit user cap
  remains available; the new default 0 uses the native weapon range. The final
  predicted point is checked in three dimensions before the sight trace.
- HUD rejection priority now surfaces forecast confidence, range, timing,
  motion and obstruction instead of always showing record validity when a
  target breaks lag compensation. `FORECAST LIMITS` separately counts the
  configured and native range limits and clock rejections. `PRECISION TAP`
  explicitly logs that no added cooldown is active.

Regression coverage includes 1,000 adjacent native-ready inputs with no client
pause, duplicate input handling, the logged 5.6% forecast against the explicit
4% minimum, retained explicit higher confidence settings, and long-range/native
range boundary fixtures. Existing AA, arrival calibration, optimized probability
kernel, backtrack validation and ESP changes remain. No live firing gain can be
proven before loading this build in a match.

## V7.6.35 - precision taps, guarded timing extensions and AA diversity (27 November 2026)

Built forward from user commit cb1a4b6, keeping the phase-split scan, bounded
command work, head-only policy, head-first geometry, current ESP and learned
resolver file format. The requested one-tap feature means precision single-shot
firing, as clarified by the user.

Reviewed `logs/runtime/V7_6_35_REVIEW_2026_11_27.txt` (SHA-256
3c9b994be8b57d037f4497ac75472b8c3f1a29d414f257bb0411e8ed88875ca4).
The latest v7.6.34 session, 20:57:59-21:05:38, has 91 outcomes: 15 head, 14 body,
55 misses, 7 unknown. Reed accounts for 88 outcomes and 15 recorded headshot
kills, while killing us ten times. Extrapolated shots hit four heads out of 49;
28 of 30 packet-count checks under-counted. Auto lost complete eight- and
seven-command combat windows twice. All 12 local deaths were headshots; eleven
matched AA head contacts had client yaw agreement. Kaise is absent from the
latest session; the older exact-alias session has 47 outcomes, no head hits,
16 body contacts, 25 misses, six unknowns and six deaths. Old and new sessions
are not controlled comparisons.

- Precision taps default on. Attack pulses require a release input. A native
  ready opportunity can wait up to six extra ticks for a spread increase to
  recover; it uses the already-captured spread sample without new weapon calls.
  The deadline survives geometry rejection and cannot restart indefinitely.
  Only one attack is allowed per generated burst. Native cooldowns still apply.
  Weak head forecasts use at least a 25% modeled score; record shots retain
  their final native/world/geometry checks. New controls and log counters expose
  the policy, recovery limit and forecast floor.
- Timing calibration keeps 0..4 and adds only +8/+12 boundary hypotheses. It
  extends after six grades only if +4 wins clearly, under-counted in three of
  four recent boundary checks, and a distant hypothesis has stronger log score.
  This targets the observed saturation without a dense extra runtime scan.
- Arrival grading shares one renewal kernel across hypotheses. Against the
  existing independent model, 74,880 packet-probability comparisons pass under
  optimized Win32 fast math. A controlled 1,000-grade CPU benchmark measured
  five independent hypotheses at 5.71 ms and seven shared hypotheses at 2.56 ms.
  This measures timing-model arithmetic, not overall resolver speed or FPS.
- AA safe diversity mixes 15% among near-equal modeled alternatives and keeps
  85% of the selected policy. The client loss matrix bounds the modeled increase
  to 0.30 damage units. Known substantially worse alternatives stay excluded;
  there are no extra world traces or bone builds. It reduces concentration on
  one profile under flat estimated geometry; it cannot establish immunity.
- Auto combat retry protection now covers corrections equal to the entire
  extra window. Clean small combat bursts and explicit manual mode remain.
- Corrected arrival replay timing: labels become learnable only after the
  logged grading update arrives. Target resets, sequence rewinds, missing
  updates and the 1.5-second runtime expiry are respected. The older immediate
  prequential evaluation overstates what feedback was available between shots.

Feedback-delayed replay compares 3,865 same-cohort shots. V34 vs V35 packet
log loss is 1.416244 vs 1.415004; count accuracy is 52.2380% vs 52.1345% (four
fewer exact counts). Recent 27 Nov log loss is 2.004131 vs 1.938483; latest-session
49-shot log loss is 2.569067 vs 2.382267. Equal timestamps are conservatively
deferred because their event order is ambiguous. These are retrospective client timing
scores, not a future holdout, head-hit improvement or server validation. Broad
unrestricted extensions and mixtures were investigated but are not enabled.
Reports: `logs/build/V7_6_35_ARRIVAL_FEEDBACK_REPLAY.json`,
`V7_6_35_LOG_REVIEW.json`, `V7_6_35_OPPONENT_REVIEW.json`.

The 25% precision filter retrospectively excludes 30 of 50 logged forecast
attempts: 23 misses, four body contacts, one head hit, one unknown outcome and
one without matched feedback. It retains three logged forecast head hits. This
trades volume for modeled quality and does not reconstruct the changed timing
or outcomes of a match with the new policy.

The tap design follows the accuracy-recovery principle in Valve's
[CS:GO Second Shot article](https://blog.counter-strike.net/second-shot/).
It measures this installed client's spread rather than copying CS:GO recovery
constants. Newer [CS2 release notes](https://www.counter-strike.net/news/cs2-updates)
are engine-specific and do not establish support for their internals in v34.

## V7.6.34 - forecast geometry, pressure-aware groups and persistent ESP (27 November 2026)

Built forward from user commit 7765c16. The phase-split `Aimbot_Scan`, learned
arrival shift, combat ladder, atomic resolver persistence, uncached world traces
and command-hook frame accounting remain. Forced head-only aim remains enabled.

The frozen current log is `logs/runtime/CURRENT_USER_REVIEW_2026_11_27_2027.txt`
(SHA-256 f06118facb1ae4fa23163006f388d3711951e4e41bc30cbd5c776b981ba45e7a).
Its latest v7.6.33 session, 20:18:03-20:27:40, has 47 outcomes: 7 head, 14 body,
19 misses and 7 unknown; 12 deaths, including 7 headshots. Ten shots were
extrapolated, with one head hit. Five of seven packet-count checks agreed.
Four combat bursts passed cleanly, but bursts of four and three extra commands
were corrected by -7 and -6 ticks. Six of seven matched incoming head contacts
occurred despite agreement with the client's yaw model. Those estimates cannot
establish the server hitbox or which historical record an enemy selected.

- Forecast accuracy: compensated head rays could skip head-first testing when
  spread sampling was off. They must now pass either the existing pose mixture
  or the same saved/live geometry that supplied the forecast. Saved geometry
  translates from the record origin, rather than the current render origin.
  Spread samples use that same geometry; unavailable geometry rejects the shot.
  `FORECAST GEOMETRY` reports mandatory head-first rejections.
- Auto combat shifts: a correction of at least extra ticks plus two stops combat
  retries for the connection, keeping idle trials and ordinary commands. This
  would have prevented the later three-extra retry after the logged -7/4
  correction. Manual mode and clean combat ladder progression are retained.
- AA pressure: exposed low-speed alternative desync groups use a four/five
  requested cap, stable within a group, from cached visibility, recent incoming
  damage or the last shot. High-speed displacement, explicit minimums, fake duck
  and lag exploit retain their settings. Feedback still requires a completed
  group matching its cap; serialized submission age is logged. This changes
  requested stale-position duration, not the server's stored history.
- ESP: main HUD paint removes dependency on crosshair visibility. Distant boxes
  stay readable; known offscreen enemies get edge markers and weapon labels.
  Dormant positions are dimmed, age-labelled and expire after eight seconds by
  default. Slot/session/model changes clear them; never-received positions are
  unknown. Metadata is read without registering enemy weapons in combat caches.
  One cosmetic bone refresh, four visibility traces and two metadata refreshes
  per frame share a .30 ms cooperative deadline, with fair player traversal.
- Arrival input validation uses a finite check that survives `/fp:fast`, so NaN
  and negative timing cannot poison learned arrival scores.

Validation uses optimized Win32 regressions, five ESP viewport sizes, identity
and expiry cases, recorded shift correction fixtures and the historical audit.
Offline checks cannot reconstruct missing native bones, server history or
counterfactual hit/health/FPS improvements. The latest log's four gameplay spikes
and one transition spike are not evidence that every frame drop came from ESP.

Valve's [reference lag-compensation implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/player_lagcompensation.cpp)
stores server-side position and animation history. The modified v34 server's
exact behavior remains unknown with client access only.





## V7.6.33 - learned arrival shift, combat shift ladder, phase-split aimbot (27 November 2026)

Reviewed the v7.6.32 session 19:24:36-19:30:23. It contains 178 outgoing outcomes:
4 head, 43 body (34 chest), 109 misses and 22 unknowns; 19 deaths, all headshots.
Both opponents (reed, NIGHT1717) broke lag compensation on every update, so every
shot was an extrapolated head forecast (176 with the AK-47) and no record existed;
`prepared 0` is therefore expected, not a regression. The v7.6.32 budget change held:
optional work skipped 0 in every window (194-224 fps, so it was not stressed).

- Forecast packet count. `PREDICT CHECK` found the predicted count right in 34 of 91
  checks and too low in 53 (too high in 4). Over 3,826 graded forecast shots in all
  logs (v7.6.1 excluded) the model predicted 2.69 packets against 3.09 observed; its
  "no new packet" shots were right 41 of 138 times. Against reed, 22-tick groups
  broke into 1-9 tick packets while fighting, and none of 41 zero-lead shots found
  him still. Each opponent now gets a learned shift of 0-4 ticks on the model's
  elapsed time (`Arrival_Calibration.hpp`). Every forecast shot is graded when his
  next update past it arrives; the shift with the best decayed log score applies from
  the third graded shot (ties keep 0). Prequential replay (`tests/arrival_replay.cpp`):
  log loss 1.504 -> 1.380, likeliest count right 51.9% -> 53.9%, 27 Nov sessions
  2.060 -> 1.827. Learning only from the one-at-a-time PREDICT CHECK reached 1.42-1.45
  with no count gain, so grading is per shot. A recency change of the group
  distribution was rejected (count 53.7%, log loss 1.516). This calibrates the client
  model against the client's own grading; it does not guarantee more head hits.
- Shift. All seven logged combat bursts were rejected. They used charges held 3-78 s,
  while idle trials shift right after charging (140 clean acknowledgements, error 0).
  Five were corrected by almost exactly their extra ticks (-15/14, -20/21, -23/20,
  -18/17, -21/21). Combat bursts now climb their own ladder from 2 ticks (never above
  the idle-verified window). A rejected burst lowers the combat ceiling below its size
  and restores ordinary commands without disabling shifting. Three rejections leave
  idle trials only. Position/velocity corrections hit 2.7% of all acknowledged
  snapshots (346 of 12,848) with or without a shift; one such correction disabled
  shifting at 19:26:05. A correction on a shift's acknowledgement is now a strike
  (not counted as clean). Two in the last three checked shifts roll back. New
  `SHIFT COMBAT` and `SHIFT MOVEMENT` lines; `SHIFT OBSERVED` names trial or burst.
- Aimbot structure. `Aimbot_Scan_And_Fire` (1,940 lines with goto loops) is now the
  `Aimbot_Scan` class: `Begin`, `Try_Target` and `Fire_At_Target` (records and live
  models), `Try_Forecast` (lag-compensation breakers), `Log_Wait`, `Finish_Attack`.
  The moved code is unchanged except for its loop exits (the goto target loop became
  a for loop, 25 `continue` became `return false`, the final `break` `return true`);
  a whitespace-insensitive diff shows only those lines and the wrappers.
- World traces. The per-command trace cache is removed. It was cleared every command
  and keyed on exact endpoints, and the eye moves every tick, so it hit 2 of 103,780
  traces (v7.6.31) and 198 of 40,925 (v7.6.32). `COMBAT PLANNER` keeps `world traces`.
- Frame spikes. Both v7.6.32 spikes came at transitions (56 ms at the 19:26:24 level
  change, 77 ms at quit); our hooks were at most 0.12 ms of slow packet reads. A
  `SPIKE` within 3 s of a level change or disconnect is now labelled
  `during connection or level change`.
- Prediction errors. 73 of 160 `PREDICTION ERROR` lines were velocity + origin in the
  air at 450-1250 u/s, acknowledging 5-8 commands; tickbase-only errors fell to 7.
  The movement hooks are thin wrappers, so no cause was guessed. Corrections now log
  their size (`corrected by: origin N units, velocity N u/s`), and `PREDICTION` lines
  add a size histogram, so the next session can separate precision noise from
  rubber-banding.
- Headshot_Only 1 stays forced (user decision). The comment claiming body kills
  override it is corrected. Body kills seen on this server so far were scout, USP
  and G3SG1 only; each one is now logged as `BODY KILL` with its weapon.
- `tests/review_latest_session.py` reports forecast packet-count accuracy, applied
  shifts, extrapolated head rate, shift events and spike kinds, and still reads
  pre-v7.6.33 planner lines.

Investigated without a code change: 109 forecasts below 10% modeled chance are the
intended AK spray policy (4% floor); observed extrapolated head rate is about 2% in
all logs regardless of lead.

Validation: Release/Win32 rebuild with zero warnings/errors; 18 C++ regression
executables, one compile-only check and ten Python tests passed (new:
`arrival_calibration`, extended `shift_controller` and `test_review_latest_session`).
Historical audit: 121 unique sessions. Gameplay gains have not been measured.

Reports: `logs/build/V7_6_33_BUILD.log`, `V7_6_33_CHECKS.log`, `V7_6_33_REPLAY.json`,
`V7_6_33_ARRIVAL_REPLAY.json`, `V7_6_33_LOG_REVIEW.json`, `V7_6_33_ARTIFACT.json`.
Source: `logs/runtime/V7_6_32_REVIEW_2026_11_27.txt`.

## V7.6.32 - command-hook frame budget and separated planner counters (27 November 2026)

Reviewed the v7.6.31 session 17:47:56-17:54:47. It contains 24 outgoing outcomes:
2 head, 5 body, 14 misses and 3 unknowns; 5 deaths (4 head, 1 body). During
fights the frame rate fell to 61-84 fps on the 100-tick server, so frames
carried 1.2-1.6 commands. The shared optional deadline was wall-clock time from
a frame's first command. The native packet and prediction work between two
catch-up commands (about 3 ms) used the whole 2 ms before the second command
started. That command's aim scan saw one record without yaw probes or extra
points, its records were trimmed and the defensive planner abstained (17:53:36:
115 optional skips; 17:54:13: 141).

- Charge only time spent inside the command hook to the 2 ms frame budget. A
  catch-up command now keeps what the earlier commands of its frame left: 0.4 ms
  of hook work leaves 1.6 ms, regardless of native work in between. A command
  that never reaches its end keeps the old charging. Required command
  generation and final shot validation remain outside the budget.
- Prepare head points until the fire gate opens: the later of the player's and
  the weapon's next attack plus the fire margin. Preparation stopped at the
  weapon clock, leaving the margin ticks with neither preparation nor a scan.
- `COMBAT PLANNER` adds fire scans offered a point prepared within 100 ms for
  that target, and how many of those were stale or failed the current check.
  Builds count every cooldown rebuild, so builds against uses (176 against 2)
  never measured reuse; most shots were first shots after a long-ready weapon.
- Split defensive planner fallbacks into no threat, budget and state. A packet
  group with no enemy to plan against was counted as a budget/state fallback
  (about 150 per 10 s with nobody around) and as skipped optional work.
- Skip the choked-command send when the network channel is absent. Write the
  caller's send flag relative to the return-address slot (the same frame offset,
  without relying on this function's frame pointer), and only for the call site
  first seen; another caller is logged once as `SEND FLAG`.
- `Compitator_Ware_Resolver.bin` is written to a temporary file and moved over the
  history only when complete, so a cut-short write cannot leave a truncated file.
  Loading also requires the exact size of the header plus its entries.
- `tests/run_checks.ps1 -Replay` writes `<ReportVersion>_REPLAY.json` instead of
  always `V7_6_25_REPLAY.json`; the Python report line no longer hardcodes a count.

Investigated without a code change:
- World-trace cache: exact per-command matches; rays rarely repeat inside one
  command, so 2 hits in 103,780 traces is expected, not a defect.
- Shift rollbacks: 110 clean acknowledgements and 12 large disagreements across
  all logs; all five combat bursts ever logged rolled back. The rollback is the
  safety check working. `V7_Shift_Mode 0` disables trials if preferred.
- `m_nTickBase` prediction errors are long-standing: 8.6/min this session (4.7/min
  while alive), against 2.1-22.2/min in sessions up to v7.6.19, whose logs do not
  record life state.
- The 12 frame spikes of 50-100 ms had at most about 11 ms of hook time; native
  packet catch-up (up to 21 ms, 14-29 snapshots in one read) dominates them.
- `Headshot_Only 1` stays: the server restores body damage (earlier decision).

Validation: Release/Win32 rebuild with zero warnings/errors; 17 C++ regression
executables, one compile-only check and nine Python tests passed. New checks
cover native time between catch-up commands, unfinished commands, repeated
End calls, frame changes and the planner/preparation log fields. Disassembly
confirms the send flag is still written at the old frame offset (`ebp+0x18`).
Gameplay gains have not been measured.

Reports: `logs/build/V7_6_32_BUILD.log`, `V7_6_32_CHECKS.log`, `V7_6_32_ARTIFACT.json`.
Source: `logs/runtime/V7_6_31_REVIEW_2026_11_27.txt` (`V7_6_32_LOG_REVIEW.json`).

## V7.6.31 - shot conversion and body-health defensive learning (27 November 2026)

Reviewed the v7.6.30 session 16:56:56-17:18:42. It contains 68 outgoing outcomes:
12 head, 14 body, 29 misses and 13 unknowns; 13 deaths (seven head, six body).
Molly has 31 outgoing outcomes: seven head, seven body, fourteen misses and
three unknowns. Of seventeen wall shots, two hit head, five hit body and ten
missed. Repeated predicted head damage near 31-74 became chest damage near
7-17. Cutie has eighteen outcomes: two head, three body, seven misses and six
unknowns. Four registered -135-degree attempts at Cutie include three stale
miss labels that did not provide physical-yaw evidence. This can leave a
geometrically attractive shot policy favored even when it repeatedly fails.
Client labels and received snapshots cannot identify authoritative hitboxes.

- Add bounded registered-shot conversion evidence to head-point utility,
  separately from physical resolver evidence. Current-model registered record
  outcomes update weapon/opponent/pitch/yaw/path rows, even when a miss's cause
  is uncertain. Unknown, unregistered, extrapolated, frozen, override and
  obsolete-model outcomes do not grade these rows. The conversion multiplier
  stays within 0.4..1.0; physical pose quality retains its existing limits.
- Estimate wall-shot yield from observed damage divided by health-capped native
  predicted damage. After four registered wall attempts in a pitch band, apply
  a 0.25..1.0 factor to ranking, minimum-damage eligibility and lethal checks.
  The native damage remains available in diagnostics. A candidate's own better
  yield overrides the pooled wall estimate; an untried yaw retains a probe.
  Successful alternatives and opposite-pitch trials are therefore preserved.
  Sample mass halves beyond 16 to permit recovery. This estimates shot-policy
  yield, without declaring a material coefficient or enemy yaw incorrect.
- Refresh conversion/damage factors for prepared points after native verification.
  Bind the active weapon-data identity during cooldown preparation as well as
  live firing scans, preventing a previous weapon's cache key from supplying
  preparation-time yield. Adaptive mode 0 keeps the new adjustments neutral.
- Give nonfatal body damage its full health fraction in AA side risk, instead
  of multiplying by 0.35. An 80-damage body hit now costs 0.8 instead of 0.28;
  head and fatal hits retain risk 1.0. The session's six body deaths show why
  head avoidance alone is insufficient. Generic/blast/melee exclusions remain.
- Add `SHOT YIELD`, conversion factors in `RESOLVER CHOICE`, yield rejections in
  `AIM DETAIL`, and shot serials on completed outcome lines. No new world/bone
  traces or packet formats are introduced. Frame budgets and head-first final
  validation remain. Runtime conversion history uses the existing reset rules;
  the persisted resolver data file keeps its format and contents during builds.

Validation: Release/Win32 build with zero warnings/errors; 17 C++ regression
executables, one compile-only check and eight Python tests passed. New tests
cover registered/unknown separation, pitch/path/opponent/weapon isolation,
recovery, health-capped kills, successful alternatives and first probes exactly
at the wall-damage boundary under release fast-math flags.

An actual-C++ completed-outcome-order exercise uses 41 eligible Molly/Cutie
outcomes, excluding eight ambiguous/non-record cases. Eight unknown outcomes
produce no learning. Five wall choices fall below a 30-damage floor before
their own outcome is added; those five historical outcomes were three misses
and two chest hits, with zero head contacts. This is not an exact firing-time
replay: original target health is absent from the log, and some results arrive
after later shots were already sent. These checks do not establish a future
hit rate, survival/FPS gain or a win against either opponent.

Reports: `logs/build/V7_6_31_LOG_REVIEW.json`, `V7_6_31_OPPONENT_REVIEW.json`,
`V7_6_31_YIELD_REPLAY_INPUTS.json`, `V7_6_31_YIELD_REPLAY.json`,
`V7_6_31_SHOT_YIELD_CHECK.log`, `V7_6_31_CHECKS.log`, `V7_6_31_BUILD.log`,
`V7_6_31_ARTIFACT.json`.
Source: `logs/runtime/V7_6_30_REVIEW_2026_11_27.txt`.

## V7.6.30 - moving preparation and evidence-preserving defense (27 November 2026)

Reviewed the v7.6.29 session 16:37:34-16:43:35. Thirty outgoing outcomes were
six head hits, three body hits, seventeen misses and four unknowns. Nine deaths
were seven head and two body. Opponent `extra` accounted for thirteen misses
from twenty-one outgoing outcomes. Seven matched-profile incoming head events
had client yaw agreement; this still cannot establish server hitbox agreement.
Prepared choices were built 928 times and reused zero times. Nine misses were
labeled record timing by the stale/old-record heuristic; all 25 logged direct
record commands were within the client's timing gate (maximum logged correction
residual 178 ms). This does not prove remote timing acceptance or identify why
those shots missed. Four foreground spikes included a 100 ms frame; native
packet work contributes to spikes beyond the application hook timers.

- Increase the prepared-view bound from one to eight units, retaining the
  50 ms limit. At 250 u/s, a normal command moves 2.5 units, so the old bound
  discarded cooldown preparation before it could help while moving. Entity,
  weapon, session, model epoch, build serial, pitch/resolver and reachable
  history checks remain. Native pose, current world, strict coverage, current
  record validity and compensated head-first ray checks still guard firing.
- Refresh reused-point utility from verified current damage, target health,
  age, penetration and pose quality. Retain captured coverage/margin hints,
  reducing coverage if fewer candidates still intersect. Previously the old
  damage utility was rescaled even after native verification changed damage.
- For speculative head forecasts with a known 0.5..2 second native weapon
  cycle, require at least 20..30% modeled confidence, rising to 30% by 1.25 s.
  Higher configured minimums remain authoritative. Unknown/invalid cycles,
  fast weapons and body forecasts keep the configured gate. Direct record
  shots retain their firing path. This can wait longer when only weak forecasts
  exist; it does not add an artificial delay to an accepted record shot.
- Compare the joint AA mixture with the outcome learner's selected profile
  and side prior. If modeled worst expected loss improves by less than two
  damage units, keep that learned profile. The v7.6.29 joint path omitted the
  flat-risk safeguard already present in the legacy profile selector. Shared
  body exposure or overlapping geometry must not erase learned preferences.
  `DEFENSE GAME` now reports how often the profile was retained.
- Exclude generic hitgroup-zero, known blast, knife and world damage from
  gun-AA attribution. The snapshot has two generic hurt events, which cannot
  locate a bullet against a head pose. Verified native event metadata supplies
  the weapon name. Health logs, hit markers and recent-damage threat tracking
  remain. Non-ballistic deaths cannot mark a pending gun shot as fatal.
  Ordinary localized gun events with unavailable weapon metadata remain usable.

Validation: Release/Win32 build with zero warnings/errors; all 16 C++ regression
executables, one compile-only check and eight Python tests passed. Added moving
cache bounds, current-damage/health utility checks, slow-cycle confidence cases,
and 10,000 flat-risk policy draws that retain the learned profile and side prior.
The existing 4,000 modeled group forecasts and native geometry checks also pass.
An actual-C++ policy replay on five logged forecasts declines three low-confidence
Scout choices with a known 1.24 s cycle, retains a 74.5% forecast, and leaves a
14.6% cold-start forecast unchanged because its observed cycle was zero. All
three declined historical attempts were logged prediction misses. This does
not establish what a later replacement shot would do or measure survival/FPS.

Reports: `logs/build/V7_6_30_LOG_REVIEW.json`, `V7_6_30_WEAKNESS_REVIEW.json`,
`V7_6_30_FORECAST_REPLAY.json`, `V7_6_30_MODEL_CHECK.log`, `V7_6_30_CHECKS.log`,
`V7_6_30_BUILD.log`, `V7_6_30_ARTIFACT.json`.
Source: `logs/runtime/V7_6_29_REVIEW_2026_11_27.txt`.

## V7.6.29 - client-only HvH defensive geometry (27 November 2026)

Server administration is unavailable. This implementation uses received events,
submitted client commands and local model estimates. Remote plugins, angle
processing and authoritative hitboxes remain unknown. It cannot establish
head immunity or an enemy resolver's algorithm.

The v7.6.27 log contains 40 incoming events with at least 0.5 matched adaptive
profile mass; eight head events occurred with client modeled desync within ten
degrees of the requested yaw. Profile 1 labels 29 of those events. Client yaw
agreement therefore cannot establish that the head was protected. The latest
v7.6.28 snapshot, ending 16:28:45, contains six outgoing outcomes (one head,
one body, three misses, one unknown) and one head death; its matched-profile
head event also has client yaw agreement. These counts describe exposure and
outcomes, without establishing their causes.

- Jointly choose adaptive profile and final side across eight candidates when
  random pose mode, desync and a valid moving animation seed allow it. Clone
  the pattern state and reuse the actual yaw/magnitude random samples, so the
  plan evaluates the same shuffled yaw and magnitude that command generation
  uses. Forecast the native-seeded guide through planned chokes and the send;
  rotate the local head offset using that estimated final feet yaw. Manual,
  inverted, freestanding and ineligible states keep existing behavior.
- Build an adversarial matrix of candidate head rays, the visible local head,
  two recent submitted head estimates and a body-damage row for up to two
  threats. Solve a bounded mixed policy over 48 multiplicative-weight steps,
  averaging the iterates with a decaying update rate. A single ray can cover
  multiple candidates; merely changing the requested angle does not establish
  different hittable geometry. A body row retains common damage exposure.
- Retain the empirical outcome blend and side prior. Exclude candidates with
  worst modeled loss more than eight damage units above the safest candidate.
  Recent repeated relative head offsets add at most four modeled damage units,
  decaying to zero after 350 ms. History records estimates only for commands
  actually serialized. Native samples expire after 200 ms and are guarded by
  entity, session, model epoch and movement condition.
- Retain the 0.60 ms planner and shared 2 ms frame deadlines. Long forecasts
  can abort between modeled commands; partial geometry is discarded. Avoid
  computing the legacy five-model risk when the joint matrix replaces it.
  Existing eight head and one body world paths per threat are reused. Solver
  input and geometry guards reject invalid runtime floats under release flags.
- Add `HVH CONTRACT`, `DEFENSE GAME` and `DEFENSE DIAG` logs. Distinguish firing
  exposure, uncertain history, unavailable model, client yaw mismatch and head
  or body contact. Firing packets remain diagnosable even though they are
  excluded from defensive learning. Modeled agreement never negates observed
  damage. Compact HUD cards are retained; detailed diagnostics stay in logs.

Validation: Release/Win32 build with zero warnings/errors; 16 C++ regression
executables, one compile-only check and eight Python tests passed. Targeted
checks include 4,000 complete modeled-group forecasts against an independent
convergence step, held-pattern/sample parity, actual submission history,
100,000 policy draws, long-forecast interruption and damage attribution.
In a controlled two-group geometry fixture, worst expected modeled loss falls
from a deterministic 100 to 57.55. Fully overlapping geometry retains loss 100,
and an 80-damage shared body row retains an 80-damage floor. These are model
checks, not measured gameplay improvement.

Pure math cost checks (eight guided forecasts plus a 24x8 policy, excluding
native calls) averaged 0.222 ms at four chokes, 0.461 ms at six and 1.796 ms at
fourteen. Long horizons can therefore cause planner fallbacks. Cooperative
deadlines cannot preempt native calls or guarantee an FPS improvement.

Reports: `logs/build/V7_6_29_CHECKS.log`, `V7_6_29_BUILD.log`,
`V7_6_29_DEFENSE_GAME.log`, `V7_6_29_MATH_COST.log`,
`V7_6_29_LOG_REVIEW.json`, `V7_6_29_LATEST_LOG_REVIEW.json`,
`V7_6_29_ARTIFACT.json`. Frozen source logs are in `logs/runtime/`.

## V7.6.28 - resolver commitment and defensive evidence (27 November 2026)

Reviewed v7.6.27 session 15:42:40-15:51:59. There were 55 outcomes: 7 head,
13 body, 30 misses and 5 unknown; 11 deaths (9 head, 2 body). The repeated
-135-degree selections included a run of fresh-record misses even as the broader
resolver adjusted its choices. Geometry scoring lacked an explicit selected-pose
quality term, allowing its winning point to override those learned preferences.
The maximum record maintenance window was 2.63 ms, with zero bone failures and
zero deferred updates. Client miss labels do not prove their cause.

- Multiply final geometric useful-damage utility by the pose's relative learned
  quality, bounded to 0.25..1.5 of the pooled opponent prior. Relevant in-flight
  attempts temporarily reserve that pose; no permanent failure is learned from
  an unknown outcome. Match reservations to the record's applied pitch. Cached
  shot choices refresh their quality at use. Adaptive mode 0 retains neutral
  quality. `RESOLVER CHOICE` records the quality used in final selection.
- Replace the defensive planner's small additive outcome penalty with a blend
  of modeled damage risk and smoothed empirical failure risk. Outcome evidence
  gains up to 85% weight as the condition's sample mass increases. Use the total
  condition mass for all arms so less-sampled alternatives are not permanently
  dominated by the simulator. Sparse opponent data uses pooled condition data.
  This addresses model dominance: profile 1 labeled 29 of the 41 incoming-shot
  events with known adaptive profiles in this session (exposure is not causal).
- Guidance now becomes eligible after one continuous command from a valid native
  seed, instead of three. The old warm-up could occupy most of a short packet
  group after a prediction reset. Invalid inputs, movement corrections and
  non-walking states still reset the estimate. The server pose remains unknown.
- Submitted guidance attribution now follows the actual last choked-command
  guide call, instead of checking readiness after advancing the send command.
  New groups and resets clear that flag. This makes post-reset error diagnostics
  meaningful without claiming a guide ran when only the model became ready.

Validation: Release/Win32 build with zero warnings and errors; all 15 C++
regression executables, one compile-only check and 7 Python tests passed.
New policy checks verify that repeated negative pose evidence can defeat a
geometrically attractive candidate, pending reservations do not become learned
failures, and observed damage can overrule a favorable approximate AA model.
Four thousand native-seeded short/reset group scenarios reduce total modeled
error from 8,182.64 to 1,135.41 degrees (512 improved), using an independent
reference step. The existing 12,000 modeled-group checks also pass. These are
controlled model results; gameplay improvement has not yet been measured.

Reports: `logs/build/V7_6_28_LOG_REVIEW.json`, `V7_6_28_CHECKS.log`,
`V7_6_28_BUILD.log`, `V7_6_28_MODEL_CHECK.log`, `V7_6_28_ARTIFACT.json`.
Source: `logs/runtime/V7_6_27_REVIEW_2026_11_27.txt`.


## V7.6.27 - bound enemy-appearance work (27 November 2026)

The played v7.6.25 session logged record maintenance peaking at 9.24 ms and
81/100 ms frame spikes. Those larger frame spikes are not explained completely
by the existing hook timers; native packet/prediction/render work also costs
time. Code review found extra broad-mask cosmetic bone requests, offscreen
work, repeated combat pose evaluation and independently stacked analysis budgets.

- ESP now requests only the hitbox bone mask (`0x100`, previously `0x7FF00`),
  culls offscreen models before expensive work, and refreshes cosmetic head
  offsets at up to 30 Hz rather than every draw. One bone refresh and at most
  four visibility traces can start per rendered frame, with a .30 ms cooperative
  budget. Traversal resumes after the served player, preventing sparse slots
  from starving each other. Names refresh at 2 Hz. Current origin is projected
  every draw; stale cosmetic data falls back to an estimated height.
- Cache three native hitbox-bone outputs per player for the current command.
  Geometry reuse requires identical entity/state, session, command generation,
  model epoch, resolver revision, time, simulation time, origin, eye angles,
  pose parameters, sequence, playback, feet yaw and state eye yaw. Native ray
  traces still invalidate/rebuild their own cache as needed; no opaque engine
  bone-cache memory is restored. Null animation state on first appearance is
  guarded before applying the resolver.
- Preparation, extra aim scanning and defensive planning share a 2 ms optional
  deadline across catch-up commands in one rendered frame. Heavy record work
  therefore cannot be followed by the full independent optional budgets. The
  primary record point, movement commands and final firing checks still run.
- Build the required pose before alternatives. When it consumes the budget,
  publish only successfully built candidates, explicitly marking the rest
  unknown. Partial records can be enriched later from a fresh consistent
  snapshot. Strict safe-point mode retains all eight poses and its coverage
  requirement. Record scheduling still gives waiting enemies a fair visit.
- Add `COMBAT WORK` and `RENDER WORK` summaries for cache reuse, pose trimming,
  optional-work deferrals and cosmetic limits. The HUD cards are unchanged.

Validation: Release/Win32 build; 15 C++ regression executables, one compile-only
check, and 7 Python tests. New frame tests cover 1,024 candidate-order cases,
primary-first trimming versus strict coverage, command/model/pose cache
invalidation, matrix ownership, catch-up frame deadlines, cosmetic limits,
offscreen culling and sparse-player fairness. A controlled duplicate-pose
fixture reduces explicit bone-build requests from 6,000 to 3,000 over 1,000
commands. This does not count implicit engine trace builds and is not an FPS
benchmark. Live FPS and combat effects require the next session. A single native
engine call can still exceed a cooperative budget.

Reports: `logs/build/V7_6_27_CHECKS.log`, `V7_6_27_BUILD.log`,
`V7_6_27_FRAME_WORK.log`, and `V7_6_27_ARTIFACT.json`. All v7.6.26 fixes remain.


## V7.6.26 - preparation reuse and defensive feedback fixes (27 November 2026)

Reviewed the completed v7.6.25 session starting 15:10:28, through 15:26:01:
117 shot outcomes (13 head, 17 body, 64 misses, 23 unknown) and 19 deaths
(15 head, 4 body). Completed windows reported 4,673 prepared choices and zero
reuse, zero failed record bone calls and zero deferred new updates. Record
maintenance peaked at 9.24 ms despite its 1.5 ms cooperative budget; native
calls cannot be preempted. Shift trials rolled back twice after authoritative
tickbase disagreement. The existing rollback worked; these logs do not establish
support for a larger command window. Client miss labels are diagnostic hypotheses.

- Prepared hints previously required a byte-identical eye position, so normal
  micro movement discarded them. They now allow at most one unit over 50 ms,
  then recheck current walls, head-first geometry and the final compensated ray.
- Recalculate a prepared record's age from the current reachable history. A
  point prepared on the newest record no longer stays labeled zero-back after
  the ring advances. Reset histories and records beyond a discontinuity reject
  the hint. Updated age controls native checks, ranking, logs and feedback.
- A prepared alternative can now be tried through the primary preparation path;
  the actual selected candidate controls temporary native pose verification.
- Defensive feedback ignored nonfatal body health damage under forced head-only
  aiming until two body kills. The session logged 300 damage units in ignored
  nonfatal body feedback. Positive health damage or one body kill now establishes
  defensive evidence immediately. Outgoing head-only aiming stays selected.
- Nearly flat modeled risks previously randomized away the empirical learner's
  preferred profile. Keep its sampled choice unless the approximate planner
  offers at least two damage units of modeled improvement. Significant risks
  still use the bounded mixed policy.

Validation: Release/Win32 build with zero warnings and errors; all 14 C++
regression executables, one compile-only check, and 7 Python tests passed.
New regressions exercise micro movement, cache expiry, advancing/wrapped rings,
reset/teleport boundaries, observed body damage and preservation of learned
choices for flat risks. The latest-session audit has a fixture verifying that
older sessions and duplicate damage labels do not enter its totals.

Reports: `logs/build/V7_6_26_LOG_REVIEW.json`, `V7_6_26_CHECKS.log`,
`V7_6_26_BUILD.log`, and `V7_6_26_ARTIFACT.json`. Source snapshot:
`logs/runtime/V7_6_25_REVIEW_2026_11_27.txt`. The application was rebuilt after
hl2.exe exited. Gameplay gains for v7.6.26 have not yet been measured.


## V7.6.25 - bounded combat planning and compact HUD (27 November 2026)

- Animation candidates now restore verified v34 pose parameters, eye angles,
  sequence, playback rate and feet yaw before every build and on every exit.
  Default records build three selected yaw poses (current/memorized, strongest
  alternative, rotating probe); strict safe-point mode still builds all eight.
  Missing poses are explicitly marked and never read as initialized geometry.
- Confirmed newest-record contacts update competing pose likelihoods when their
  predicted hitgroups differ. Misses, absent geometry and outcomes explained by
  no candidate abstain. Evidence is pitch/context specific, capped, and fades
  over 30 seconds. A four-model yaw track supplies history confidence. Existing
  pitch trials and pending-shot attribution remain in use.
- Rank all 12 available records cheaply, then inspect three informative valid
  records. Chronological discontinuities and the server timing window remain
  hard boundaries. Weapon-fire arrival identifies an interval with confidence;
  choked or delayed arrivals do not get a full on-shot bonus.
- Compare points and up to three built poses by useful damage capped at health,
  head coverage/margin, age and wall uncertainty. Margin rays now require the
  head to be the first hitgroup too. Cooldown preparation (.35 ms budget) can
  rank targets within user priority; cached choices require identical eye
  position and matching model/build/session, and are re-traced before firing.
- Preserve the installed v34 client's cumulative per-segment range falloff
  (confirmed at client `0x241CF3CF` through `0x241CF3FF`). Test material and armor
  math independently. World-only entrance and exit traces now both exclude
  players while retaining the native retry for intervening props. Exact trace
  reuse includes the excluded prop and expires each command. Strict wall shots
  require known materials and valid traces instead of blanket distance/100+
  damage rejection; flesh on the actual target is not treated as an unknown wall.
- Adaptive defense mode 11 compares two threats and five opponent assumptions:
  last network position, linear movement, choke-cycle movement, opposite-side
  guess and body aim. It uses native local model centers with approximate pose
  rotation and both possible sides. A mixed near-minimax choice preserves
  learned outcomes and falls back if its .60 ms budget or model data is missing.
  These budgets are cooperative; a native call itself cannot be preempted.
- Replace the large telemetry panel with three wrapped cards below the top-right
  FPS/ping watermark: COMBAT, SHOTS, DEFENSE. No resolver internals cover the
  center/radar. Spectating status does not claim active defense. Full details
  stay in `ANIMATION WORK`, `COMBAT PLANNER` and `POSE LIKELIHOOD` logs.

Validation: Release/Win32 ClangCL build; 14 C++ regression executables plus one
compile-only check; 6 Python tests. New cases cover 1,500 candidate selections,
4,096 adversarial policy draws, pose restoration/order independence, uncertainty
and clock-reset handling, record/shot ranking, material/armor math, exact cache
keys and command invalidation, and card layout at six widths. The normal
8-to-3 pose schedule removes 62.5% of candidate rebuild slots; that is not a
measured FPS gain. The v7.6.1 BEST binary and learned resolver file are preserved.

Historical audit: 113 unique sessions from 14 files, with 38 copied sessions
omitted. Training precedes each of the last three holdouts. Historical angle
policies match only a fraction of their recorded actions (latest: 0/21 pooled,
6/21 personal, 4/21 recent-personal), with zero head contacts on those matches.
They do not establish an improvement for the new geometry planner. The latest
played session remains 27 outcomes: 1 head, 9 body, 13 misses, 4 unknown, and
7 body deaths. Complete candidate bones, world traces and alternative outcomes
are absent; an honest v7.6.25 win-rate/damage-avoidance estimate is unavailable.
The game was not launched for validation. No server timing, command acceptance,
or damage-immunity claim is made. Head-only remains the default.

Reproduce with `./tests/run_checks.ps1 -Replay`. Reports:
`logs/build/V7_6_25_CHECKS.log`, `V7_6_25_BUILD.log`, `V7_6_25_REPLAY.json`.


## V7.6.24 - record order, pooled resolver prior and kept pitch slots (27 November 2026)

- Reviewed the played v7.6.23 session, 23:32:56-23:40:42 (snapshot
  `logs/runtime/V7_6_23_REVIEW_2026_11_26.txt`). 27 shots: 1 head contact,
  9 body contacts, 13 misses, 4 unknown; 2 kills. All 7 deaths were body kills
  (BODY COUNTS confirmed; Headshot_Only 1 keeps head-only aiming, as chosen).
  Enemy `weapon_fire` events arrived (275 lines), so the v7.6.23 trigger works.
  Of 7,179 differing prediction snapshots, 6,981 were taken while dead or
  observing; while alive 198 of 4,454 differed (4.4%). 44 of 45 guided packets
  went out exactly at the planned choke. Too short a session for verdicts.
- Record maintenance order. Three commands in four started at a cursor into
  `Sorted_Target_List`, which is re-sorted every command, so the 1.5 ms budget
  could skip the target being aimed at; the session logged up to 481 deferred
  visits per 10 s and 3.3-5.5 ms per command at peak. Now the aimed target, the
  first one with `Valid` set (the one the aimbot scans first; list index 0 can
  be outside the record window and skipped), is built first, then the others
  longest waiting first, then least recently built (`Combat_Record_Aimed`,
  `Combat_Record_Order`). The first visit is the only one not checked against
  the budget, so a target whose new update has waited 2 commands takes it when
  the aimed one was built last command. Without that, one build overrunning the
  budget on every command starved everyone else: 100 / 0 / 0 builds over three
  such targets in a 100-command probe; now 51 / 25 / 24, the aimed target built
  at least every other command and the longest wait 2 x (targets - 1) commands.
  A skipped record is only delayed: the newest update stays until it is built.
  `ANIMATION WORK` now counts deferred new updates (`Lag_Records_Pending`)
  instead of every unvisited enemy, plus the longest wait in commands and how
  often a waiting target took the first visit.
- Resolver prior for untried angles. An angle with no shots started at 0.5
  (`(Hits + 1) / (Shots + 2)`) even when the opponent's known angles hit 20-30%,
  and the exploration term ranked it first, so each angle appended in v7.6.23
  cost a remembered opponent 2-3 misses. The prior is now his head rate pooled
  over all angles (`Resolver_Pooled_Prior`), in angle selection, safe-point
  weights, probes and pose weights alike. With no data it is still 0.5, so new
  opponents are unchanged. Known 3 of 10: 2 exploratory misses per new angle
  become 1; 2 of 10 and 5 of 20: 3 become 2; never more than before.
- Pitch slots. A new pitch value took the least recently seen slot outright,
  which could drop his held fake pitch's slot with its tried arm and failed-trial
  lock: 88.99 switched to -90 at 23:34:51 and again at 23:38:38 with no revert in
  between. A new value now replaces the oldest slot holding nothing learned
  (`Combat_Pitch_Replace`); with nothing learned anywhere this is the old rule.
  `PITCH SLOT REPLACED` logs the rare case where all 8 slots hold learned arms.
- `ENEMY FIRE CADENCE` is one summary per enemy per 10 s (fire events, separate
  arrivals with minimum/mean gap, batched, first/reset) instead of a line per
  enemy shot.
- Not changed: animation-guided desync's `AA ANIMATION` error compares the model
  with its own target, so it cannot test the 720 deg/s feet assumption. A session
  with **Anti-aim > Animation-guided desync** off, compared on deaths and head
  hits taken, is the available test; no code change needed for it.
- Validation: 76 compile-time assertions in `tests/combat_hardening_compile.cpp`
  (8 new, including the overload probe), 104 checks in `tests/boost_combat_policy.cpp` (6 new), all 14 C++
  regression tests (clang-cl Win32 /O2 /fp:fast /W3 /WX, asserts enabled), 5
  Python tests, and a Release Win32 build with zero errors and zero warnings
  (`logs/build/V7_6_24_BUILD.log`, `V7_6_24_CHECKS.log`). Not yet played.

## V7.6.23 - pitch-conditioned resolver and staged command windows (26 November 2026)

- Reviewed the v7.6.22 session from 22:55:46 through 23:07:36. Its 56 completed
  outcomes contain 6 head contacts, 20 body contacts, 23 misses and 7 unconfirmed
  outcomes. Thirteen deaths include eight body deaths. The 27 sampled fire waits
  were native weapon cooldown plus margin. Common local shot intervals were
  230 ms and 150-160 ms, and submitted-shot command delay was zero in the sample.
  Snapshot and audit are `logs/runtime/V7_6_22_REVIEW_2026_11_26.txt` and
  `logs/build/V7_6_23_LATEST_SESSION.json`. Logged miss reasons are estimates.
- The resolver default expands from five to eight yaw hypotheses, appending
  -45, -135 and 180 degrees. Existing file layout reserves 32 columns, so a
  compatible prefix retains the old five indices and saved history. A backup
  is in `logs/runtime/RESOLVER_BEFORE_V7_6_23.bin`.
- Recent yaw results now have separate rows for applied up, neutral and down
  pitch, alongside the existing broader priors. The reviewed opponent's failed
  six-shot up-pitch trial motivated this separation. Pending penalties, delayed
  live-angle promotion and result-driven rotation require a matching pitch band.
  Historical records use their own applied pitch when weighting yaw hypotheses.
  `RESOLVER POSE` records which row receives each relevant registered outcome.
- Adaptive defense's default minimum magnitude changes from 65 to 45 degrees.
  Three profiles explore continuous interior ranges, with a tick-dependent
  ceiling, while another retains the maximum endpoint. This addresses the
  model's high-magnitude bands converging to the same 90-degree endpoint.
  Profiles still use submitted feedback and bounded yaw patterns. These are
  model-driven choices, with no measured live survival improvement yet.
- `V7_Shift_Mode` now defaults to 3 Auto / trial and the maximum to 21 extras.
  Idle trials progress through 2, 4, 8, 14 and 21 extras with three clean
  authoritative tickbase observations per stage. Combat requests account for
  existing choke and the serializer's 22-command capacity. A second attack is
  attempted only when the observed native weapon cycle plus margin fits.
  Longer cycles use one shot and trailing AA commands. Charging yields to
  movement/combat, and failed serialization, timeout or prediction disagreement
  restores ordinary commands for the connection. The controller has been
  extracted into a directly testable header.
- Valve's published [server command processing](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/player.cpp)
  includes dropped-command recovery from backups and command validation.
  This informed the trial design. The published implementation is Source 2013;
  v34 server acceptance and weapon effects must be established by runtime logs.
  This release does not change server health or remove native weapon cooldown.
- `FIRE CADENCE` logs the local cycle estimate, readiness slack and shift ordinal.
  `ENEMY FIRE CADENCE` logs weapon and event arrival spacing, marking batches.
  Event arrival spacing is not a server fire-rate measurement. Existing top-centre
  telemetry, head-only policy and the cooperative record budget remain active.
- Validation passes with 68 compile-time assertions, thirteen Win32 C++
  regression executables using /O2 and /fp:fast, five Python tests and a Release
  Win32 build with zero warnings/errors. Checks cover pitch separation, cache
  compatibility, stage progression through 21 extras, weapon-cycle bounds and
  rollback. The animation suite checks 12,000 modeled packet groups. Gameplay
  gains and accepted server burst processing remain unmeasured for this binary.

## V7.6.22 - top telemetry and submitted animation diagnostics (26 November 2026)

- Telemetry is centred at the top with a 480-pixel minimum panel width, bounded
  by the screen. Long rows wrap at words, with splitting for long uninterrupted
  text. Layout refreshes on resolution changes. The watermark moves below the
  panel when the two would overlap. A new row shows the latest submitted AA
  profile and desired/modeled desync. Existing telemetry fields are retained.
- Reviewed the played v7.6.21 session beginning 22:41:53 through 22:47:59. It
  contains 40 completed outcomes, with 7 head contacts, 17 body contacts,
  12 misses and 4 unknowns, and 7 logged deaths. The played binary was compiled
  at 22:40:39, preceding the final v7.6.21 warm-up patch. Snapshot and audit are
  `logs/runtime/V7_6_21_REVIEW_2026_11_26.txt` and
  `logs/build/V7_6_22_LATEST_SESSION.json`.
- AA ANIMATION previously compared a choked command's private eye yaw with a
  desired offset relative to the sent eye yaw. This yielded apparent errors
  near 180 degrees during normal guide commands. The line now reads the last
  serialized/submitted packet context, with explicit known/unknown state and
  the matching family, arm, desired/modelled yaw, choke and guided state.
- Tickbase-only prediction differences no longer discard the command-angle
  tracker. Its convergence uses one interval per command, while movement
  corrections and delivery discontinuities still invalidate its estimate.
  The final v7.6.21 three-command warm-up is included.
- The reviewed slow Move rows were dominated by native packet processing
  in 49 of 72 samples, prediction in 13, and animation in 10. Record bone
  failures were zero, and record-maintenance averages peaked at 0.44 ms.
  Remaining native processing hitches require further runtime diagnosis.
- Validation passed with 68 compile-time assertions, eleven Win32 C++ regression
  executables using /O2 and /fp:fast, five Python tests and Release Win32
  compilation/linking with zero warnings/errors. HUD checks cover five screen
  widths and preserve complete content through word and long-word wrapping.
  In-game visual placement and gameplay gains await the new binary being loaded.

## V7.6.21 - adaptive defense and animation-guided yaw (26 November 2026)

- `Yaw_Pattern 11` is the new default. Four profiles combine random quarters,
  shuffled eight-way, mirrored and random yaw with distinct magnitude bands
  inside the configured yaw/desync limits. The existing opponent/condition
  learner grades complete submitted packet groups and retains exploration.
  Profile outcomes have their own learner, separate from mode 10's yaw-only
  outcomes. The four bands are experimental policy choices for live evaluation.
- `Animation_Desync 1` is enabled by default. A moving-player model is seeded
  from the native local feet yaw and follows each final command, including
  firing commands. For choked commands it evaluates the existing guide and
  candidate angles through the remaining planned group and its send command.
  Command gaps, map/spawn transitions, serialization failures and acknowledged
  movement/tickbase corrections invalidate or reseed the model. Standing and
  non-walking movement use the existing guide. A reseeded model tracks three
  commands with the existing guides before it can control yaw. The model assumes the existing
  v34 policy's 720 degrees/s feet rate and 90-degree maximum gap.
- The convergence and model-work changes follow Valve's published
  [feet-yaw implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/base_playeranimstate.cpp)
  and [bone-mask definitions](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/studio.h).
  CS:GO's 2015 animation update changed skeletons, animation networking and
  capsule hitboxes, documented in [Valve's release notes](https://blog.counter-strike.net/2015/09/12496/).
  Implementation here uses the project's build-gated v34 animation entry points.
- Combat bone requests now use `BONE_USED_BY_HITBOX` (0x100). Record maintenance
  has a separate cooperative budget, `Record_Budget_Ms 1.5` by default, and
  rotates the first target with a priority-first pass every fourth command.
  Each record completes atomically. One native record build can exceed the
  budget. Deferred updates reduce record-history density under load. The
  existing live-model fallback and record validity checks handle availability.
- `AA ANIMATION`, `AA GUIDE COST`, `DEFENSE PROFILE` and `ANIMATION WORK` log
  selected profiles, estimated feet yaw, planned/actual choke context, incoming
  head/fatal outcomes, guidance cost, bone failures and deferred record work.
  Packet timestamps and animation values remain client estimates.
- Validation passed with 68 compile-time assertions, ten Win32 C++ regression
  executables using /O2 and /fp:fast, five Python tests and a Release Win32 build
  with zero warnings/errors. The new test covers 12,000 modeled packet groups,
  convergence parity, lifecycle resets, profile bounds and feedback isolation.
  These are model checks. Live survivability and movement smoothness await
  gameplay logs. Build/check records are in `logs/build/V7_6_21_BUILD.log` and
  `logs/build/V7_6_21_CHECKS.log`.

## V7.6.20 - pitch trial recovery and prediction diagnostics (26 November 2026)

- Reviewed the live v7.6.19 log, including the session beginning 22:07:09.
  Its 43 completed outcomes contained 3 head contacts, 12 body contacts, 24
  misses and 4 unknown outcomes. Snapshot and per-session reports are in
  `logs/runtime/V7_6_19_REVIEW_2026_11_26.txt` and
  `logs/build/V7_6_20_LATEST_SESSION.json`. Logged miss reasons are client estimates.
- At 22:09:41 the pitch selector moved from -90 to +90 for network pitch 88.99.
  Alternatives within the existing 20-degree separation threshold of the
  baseline now map back to that baseline. A return after failed contacts starts
  the existing 20/40/80-shot lock and resumes baseline contact accounting.
- Alternative pitch trials now keep their latest 24 registered shots. An old
  head contact ages out after 24 newer attempts, allowing a failing trial to
  recover. The six-shot minimum and existing contact-rate threshold still apply.
  This window is an implementation choice awaiting gameplay measurement.
- Prediction-frame comparisons accept acknowledgements 1 through 90. Larger
  counts previously wrapped into another command's stored prediction. Prediction
  lines now include local life state and movement type, and each summary counts
  dead/observer comparisons. Repeated spectator and lifecycle mismatches in the
  reviewed session require this context to assess movement corrections.
- The command hook checks that the local-player pointer exists before reading
  its life state. The log audit recognizes current UNKNOWN outcomes, which
  previously appeared as unclassified.
- Win32 fast-math checks reproduced a quarter-pattern yaw of -25.0000019 at a
  configured limit of 25. Final yaw and desync magnitudes now enforce their
  bounds after arithmetic. Pattern checks cover all 60 mode combinations.
- Validation passed with 68 compile-time assertions, eight C++ regression
  executables built for Win32 with /O2 and /fp:fast, five Python tests, and a
  Release Win32 build with zero warnings and errors. Logs are
  `logs/build/V7_6_20_CHECKS.log` and `logs/build/V7_6_20_BUILD.log`.
  Gameplay accuracy and live prediction corrections remain unverified.

## V7.6.19 - pitch arm trials and the packet after a shot (26 November 2026)

- Reviewed v7.6.18 session 18:52:39-19:18:58 (snapshot:
  `logs/runtime/V7_6_18_INSOMNIA_REVIEW_2026_11_26.txt`; 845 shots, mostly against
  "BY Insomnia 3.0"): 39 head contacts (38 kills), 172 body, 570 misses, 64
  unknown; 29 deaths, all headshots. His hit rate on me was 16.5% (v7.6.1 17.9%,
  v7.6.9 18.7% against him). Defensive history matched a submitted packet for all
  700 enemy shots. Client estimates, not server truth.
- Pitch arm: chest contacts switched his 81.6/86.5/89 pitch to -90, which then
  mostly missed. Misses were not pitch evidence, so -90 stayed for runs of 58, 150
  and 28 shots. Against him, contacts per registered shot fell from 32% to 9%
  (predicted shots) and from 70% to 16% (record shots). Now every registered
  head-aimed shot, misses included, grades the arm being tried against the
  received pitch in that slot (`Combat_Pitch_Trial`). A head contact keeps it;
  otherwise after 6 shots a smoothed contact rate under 60% of the received
  pitch's returns to it (`PITCH ARM REVERT`), and the next arm waits 20, then 40,
  then 80 registered shots. Height evidence still comes only from relevant
  contacts, as before.
- Pitch slots per player: 8 (was 4). Each shot of his sends a new real pitch,
  which evicted his fake values, so a slot and its arm restarted every few
  seconds (switches to -90 at 19:03:48, 19:05:24 and 19:07:59 for the same 81.6).
- `Send_After_Shot` (Network page, default 0). Every earlier build sent the
  command after a shot on its own: the aimbot leaves the static `Send_Packet` at 2
  and `Fakelag_Decide` sent again at 0 choked commands. 213 of the 220
  zero-choke packets enemies shot at were these, they were 64% of my
  lag-compensation-intact packets at 500-1250 u/s, and intact packets took 8% head
  hits against 1.3% broken. They follow my own shots mid-duel, so part of that is
  timing, and the old send put anti-aim angles on the server sooner. 0 starts a
  normal packet group after the shot; 1 restores the old behaviour. The setting is
  logged (`SEND AFTER SHOT`) and in the version line, for comparison.
- The anti-aim yaw shift is now applied on the packet base's own group boundary
  rather than the pattern state's, so a recomputed base always carries it.
- PERF reports packets submitted without a staged command while playing (they
  would leave `Statistics_Last_Send_Choked` stale). Network page shows "unknown"
  instead of "-1/s" when the command rate can't be read.
- Not changed, with the reason:
  - Record-path resolver: the angle-0 concentration was frozen (AirStuck/long
    choke) shots, 57 of 80. Ordinary record shots spread over all five angles at
    16.7% head. Frozen misses stay out of yaw evidence (v7.6.10): he mostly
    teleports before they land. 2 heads in 57 at angle 0 against 2 in 21 at -90
    is too thin to act on.
  - Predicted shots: about 3% head against him in every build (1.4-3.8%), yet
    16 of 38 kills. When the packet count is wrong (44% of checks) it is
    under-counted 128 of 141 times. `tests/path_replay.py` on this session: a
    constant lead shift does not help (8.7% within 12 units, 9.4% at best, halves
    disagree), so lead calibration (reset at every spawn, never applied) was left
    alone. A new arrival model needs its own offline round.
  - Pattern and exposure learners got almost no data (yaw pattern 6 is not
    adaptive; exposure needs under 300 u/s, 16 of 700 shots). Not bugs.
- Validation: 60 compile-time assertions in `tests/combat_hardening_compile.cpp`
  (7 new), eight compile-only translation units, and Release Win32
  compilation/linking with zero errors and zero warnings
  (`logs/build/V7_6_19_BUILD.log`, `V7_6_19_COMPILE_CHECKS.log`). No gameplay,
  injection or replay of the new behaviour. Gains unmeasured; v7.6.1 BEST
  unchanged.

## V7.6.18 - 1312 feedback audit and submitted defensive state (26 November 2026)

- The new played session is v7.6.16, beginning 18:28:15. Against 1312 it recorded
  13 outcomes: one head kill, six body contacts, five misses and one unknown;
  seven deaths to him. Pitch remained predominantly 88.99, and 45-degree head
  attempts repeatedly reached his arm/chest. Snapshot and rows:
  `logs/build/V7_6_18_1312_AUDIT.json`.
- Confirmed body contacts on the newest compatible record can now count as
  failed head-hypothesis outcomes even when the shot penetrated or used a stale
  update. Previously wall head successes were accepted, but wall body contacts
  were censored, preserving optimistic angle estimates. Unconfirmed wall/timing
  misses, frozen/extrapolated shots, old records and no-choke overrides retain
  their exclusions. Full-coverage contacts do not discriminate between yaws.
  Chest/stomach contacts meeting the same constraints can inform pitch recovery.
  This learns empirical head outcomes, not authoritative server feet yaw.
  Finalized results are excluded from in-flight reservations before reranking,
  so a newly learned result is not temporarily counted twice.
- Side, pattern and exposure history is now published after final-command
  serialization/submission, instead of the earlier send decision. Pending state
  is keyed by original input command and expires; missing final commands never
  borrow an earlier pose. Packet origin deltas use submitted positions, with a
  fresh origin baseline at map/spawn. Submission remains distinct from a server
  acknowledgement or proof of execution.
- Network page adds **Use fast command rate**, also available as
  `cw_network_fast`. It requests cl_cmdrate at the observed tickrate (bounded
  20-128), reads back the stored value, and displays it. In this log P requested
  1 but the engine stored 10 on a 100-tick server. The fast-rate action is manual;
  P retains its requested cl_cmdrate 1. This addresses command-rate throttling,
  not physical network propagation latency. No automatic rate override or new
  firing wait is introduced.
- Head-only, v7.6.17 computation reductions, native weapon cooldown, movement
  controls and the v7.6.1 BEST binary are retained. Validation: 53 compile-time
  assertions, eight compile-only translation units and Release Win32
  compilation/linking, with zero errors and zero warnings;
  no gameplay, injection, simulator or regression executable run. Gains unmeasured.

## V7.6.17 - faster scan computation and bounded prediction confirmation (26 November 2026)

- Weapon spread is sampled once per aimbot command and its normalized vector is
  reused across candidate points. The cache is stack-local to the scan, so it
  cannot carry spread into another command or weapon. Failed/nonfinite samples
  reject automated aim without repeated native queries or invalid compensation.
- Head-only record, predicted-pose and optional spread checks now reject rays
  that miss every head box before testing body boxes. A head intersection still
  checks earlier body obstructions and preserves the original hitbox-order rule
  for exact ties. Full first-hitgroup queries remain available for body callers.
  Compile-time exhaustive cases compare the new classifier to the old sweep.
- If the current weapon's cooldown is already observed but prediction has not
  advanced its last shot, confirmation is capped at that cycle plus the existing
  margin and one quantization tick. This can only shorten the old RTT-based
  timeout. Unknown cycles and shift bursts retain the existing fallback. Native
  player/weapon cooldown and the empirically required one-tick margin remain.
- A normal scan limit of zero no longer disables the separate 4 ms burst scan
  budget. Timed scan accounting starts before eye/weapon setup. Budget checks
  remain cooperative; one native call cannot be preempted at the exact boundary.
- Head-only targeting and the existing anti-aim exposure/side learners are
  retained. Optional wait ticks, impact waiting, hide-shot and automatic scope
  remain off by default; no extra firing hold or heavier animation mode is added.
- Compatibility reference: Valve's published [animation/bone-cache implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/c_baseanimating.cpp)
  and [lag-compensation implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/player_lagcompensation.cpp).
  These describe shared Source mechanisms, not this v34 binary's layout or proof
  of CS:GO-specific server support. Existing build-gated offsets are unchanged.
- Validation: 34 compile-time assertions (including 1,728 classification cases),
  eight compile-only translation units, and Release Win32 compilation/linking:
  zero errors and zero warnings.
  No gameplay, injection, simulator or regression executable run. Runtime timing
  and accuracy gains remain unmeasured. V7.6.1 BEST remains unchanged.

## V7.6.16 - current-weapon targeting and low-speed exposure (26 November 2026)

- The supplied log still contains v7.6.14 and v7.6.1 BEST; there is no v7.6.15
  gameplay evidence. All 180 recorded shot submissions across those two runs
  reported 0 ms of local command delay. This does not establish when the server
  executed them. Weapon cooldown and rejected geometry/timing explain logged
  firing waits; making the client submit faster cannot remove network latency.
- V7.6.14 incoming feedback: 89 booked shots, 87 with matched historical packets;
  those matched packets were below 300 u/s with intact lag compensation. All 16
  fatal booked shots had a non-firing packet context. Five deaths followed a
  recent shot at someone other than the killer. These are estimated contexts,
  not authoritative server hitbox or causal measurements. Details, per-life
  incoming damage and weapon-event counts: `logs/build/V7_6_16_CAUSE_REVIEW.json`.
- Target ranking now reads the existing per-weapon outcome cache. Damage obtained
  with a rifle no longer inflates a pistol target's rank. Disabled body-shot
  outcomes and chest damage from head-aimed attempts cannot inflate head-only
  ranking; confirmed head damage has its own counter and ages with attempts.
  Within equal explicit player priorities, an opponent who actually damaged me in the last second is scanned
  first; blocked/invalid candidates still fall through to other targets.
- At speeds below 300 u/s, the existing 4-7-command choke choices now learn from
  historical completed packet outcomes per opponent and movement condition.
  Timing-uncertain shots share their exposure and risk mass across the historical
  window. Firing, interrupted, broken-lagcomp and mismatched-cap packets do not
  train this choice. Independent exploration remains; configured caps, faster
  movement, explicit lag exploit and firing delivery retain their existing paths.
- Record-point ranking now retains the selected candidate's 1.5-unit head margin
  even when pitched-down cross-yaw coverage has zero weight. Previously that
  disabled the useful head-interior margin as well, leaving point-height order
  to choose between a robust center and a marginal upper point. Existing margin
  rays are reused; this adds no trace or waiting loop and preserves record age
  preference and final compensated ray checks.
- Head-only targeting stays forced, as requested. Recent-contact pitch recovery
  and bounded probe scheduling from v7.6.15 are retained. Policy logs now report
  the actual head-only state instead of advertising an inactive body fallback.
- Validation: 24 compile-time assertions, eight compile-only C++ translation
  units, and Release Win32 compilation/linking: zero errors and zero warnings. No gameplay,
  injection, simulator or regression executable run. New gains are unmeasured;
  v7.6.1 BEST remains unchanged.

## V7.6.15 - latest-log recovery and defensive risk fixes (26 November 2026)

- Reviewed an immutable snapshot of the active v7.6.14 log, separating the subsequent
  v7.6.1 BEST process session from v7.6.14 and retaining map resets. The played 17:50:40 process session recorded
  84 outcomes: 8 head, 21 body, 48 misses and 7 unknown; 4 reported kills and
  16 deaths (11 head, 5 body). Median shot ping was 211 ms. Recovery probes chose
  -90 on 21 of 37 selections, and no pitch-arm adjustment was logged. This is
  poor observed performance, not a measured regression relative to a matched run.
  Snapshot and audit: `logs/runtime/V7_6_14_REVIEW_2026_11_26.txt` and
  `logs/build/V7_6_15_LOG_REVIEW.json`.
- Pitch recovery now uses the last six meaningful contacts per raw pitch slot.
  Old head hits previously accumulated indefinitely and could suppress a change
  through a later run of chest hits. Three body contacts without a head still
  trigger the existing alternative-pitch path; a recent head prevents reacting
  to one body intersection. Misses and penetrated body contacts remain excluded as before. Missing
  pitch slots and superseded arms now explain rejected feedback in the log.
- Recovery-probe ranking accounts for the eight latest fired recovery candidates.
  This bounded scheduling penalty prevents stale/timing outcomes from repeatedly
  selecting one recovery angle while correctly remaining absent from yaw evidence.
  Primary angle checks, two-probe scan cap, trace budget and firing holds remain.
- Defensive learning separates forced head-only targeting from observed server
  damage rules. After two observed gun-body kills, body damage contributes to
  defensive risk even with forced head-only aiming. Fatal hits always count as
  failed defense. Side, pattern, pose and break-lag learning use that outcome;
  the selected head-only attack behavior remains unchanged.
- Validation: 16 compile-time assertions, seven compile-only C++ translation
  units, and Release Win32 compilation/linking: zero errors and zero warnings.
  No gameplay, injection, simulator or regression executable run. New hit-rate
  and defense improvements remain unmeasured. v7.6.1 BEST remains unchanged.

## V7.6.14 - compensated shot validation and defensive feedback (26 November 2026)

- Record shots recheck the actual compensated bullet ray against the selected
  head, every candidate required by strict safe points, and the world penetration
  path. Damage and coverage logged for the shot now describe that final ray.
  Point ranking and final validation share the same penetration/damage rules.
- Immediate resolver recovery requires a matched, unambiguous head hit with a
  tested angle, current model/angle layout, and matching choke/pitch/movement
  context and yaw state. Body intersections and no-choke overrides cannot lock
  the head resolver. No-choke hints also stay out of the angle evidence tables;
  other historical results still train their original state tables. Miss streaks
  from an old yaw state cannot clear current-state angle memory.
- Successful feedback is ordered by shot serial: a delayed older hit cannot
  replace a newer success. Unregistered-shot rollback requires the exact latest
  attempt and matching state, rather than an angle index that can repeat.
- Adaptive yaw learning distributes each shot and its head-hit outcome together
  across the historical timing window. Firing packets, unknown history and
  interrupted sequences with fewer than three prepared desync commands contribute
  no pattern evidence. The log reports known pattern mass.
- Anti-aim reuses the held base during each uninterrupted packet group, avoiding
  visibility and cover penetration checks whose result would have been discarded.
  No-enemy groups use pooled feedback instead of retaining an absent opponent.
- No new modes, timing holds or packet choke lengths. Head-only selection and
  movement controls remain as selected. The v7.6.1 BEST binary is retained.
- Validation: compile-only state/ordering/attribution assertions, affected C++
  translation units, and Release Win32 compilation/linking. No gameplay, injection,
  simulator or regression executable run; hit-rate and FPS gains are unmeasured.

## V7.6.13 - remaining review fixes and latest-log audit (26 November 2026)

- Frozen shots are excluded from the no-feedback resolver rollback. They took
  no angle step, so their timeout must not restore an old angle after a later
  normal shot has advanced it. Registered frozen head hits retain their normal
  feedback path.
- The head-height fallback uses the existing volatile bit-based finite check
  instead of `std::isfinite`, which can be folded to true under `/fp:fast`.
  The head-point checks now require the exact box-center fallback for NaN and
  both infinities, rather than accepting any finite output.
- Prediction summaries report position/velocity mismatch snapshots separately
  from tickbase differences without a position/velocity mismatch. Ammo, spawn
  and tickbase differences are no longer all labeled rubber-banding. Audit
  windows reset on session changes, clock rewind or logging changes; diagnostic
  counting is skipped while statistics logging is off.
- The newest available runtime log is v7.6.11, from 00:35:39 to 00:45:58 on
  26 November, across sessions 2 and 3. It contains 31 shot outcomes: 4 head
  contacts, 9 body contacts, 16 misses and 2 unknown outcomes; 7 reported kills
  and 10 deaths. No frozen or extrapolated shots occurred, so this sample
  cannot measure the reviewed fixes or prediction improvement. The audit and
  source-log hash are in `Release/V7_6_13_LOG_BASELINE.json`.
- Fifty fully foreground performance windows had median 68.5 FPS (37-142).
  The largest sampled Move stall was 55.04 ms entirely in native packet
  processing, with zero measured hook time. Aim scans and batched UI work were
  small in representative windows. These mixed workloads are observations,
  not a controlled FPS comparison; no FPS or hit-rate gain is claimed.
- Version labels and README now identify v7.6.13. Build:
  `Release/Compitator_Ware_v7_6_13.cpl`; hashes, validation and main/latest copy
  status: `Release/V7_6_13_BUILD_MANIFEST.json`. V7.6.12 remains available for
  rollback. Validation is compilation/linking and static/compile-only review,
  including the Release finite guard. No gameplay, simulator or regression
  executable was run.

## V7.6.12 - review fixes: frozen shots, led head point, 0-ack prediction compare (built on v7.6.11)

From an outside review of the recent changes. Each point was checked against the code before changing it.

- Frozen shots kept rotating the resolver. v7.6.10 classified a frozen-shot miss as record timing, so it stopped
  counting as evidence, but the bruteforce step taken when the shot is fired (`Aimbot.hpp`, Bruteforce_Next_Angle /
  tolerance) is only given back for shots without feedback, never for a registered miss. A burst at a frozen player
  still moved the angle his normal shots use. Frozen shots now skip that step and don't use up tolerance. A frozen head
  hit still sets the angle (credited angle, `Event_Processor.hpp`).
- The led head point could be outside his head. `Lag_Records_Newest_Head_Offset` (v7.6.6) raises the head box's
  center to Aim_Height (0.9) of the box's world height. On a head tilted about 50-80 degrees (pitched down), that point
  is above the box. Record shots trace their points (`Lag_Records_First_Group`) and fall back to the center, but led
  shots don't trace. `Boost_Combat_Policy::Head_Point_Height_Inside` keeps the height inside the box along the
  vertical line through its center (0.5 units in). Upright, 45-degree and flat boxes are unchanged (tests: 6 new
  checks).
- Snapshots that acknowledge no commands were compared anyway. The original index formula maps 0 acks to slot 90, one
  past the 90 predicted frames: the entity's previous network data. That compared two server snapshots, logged as
  "PREDICTION ERROR -> ... | command 0" (1,417 of 13,785 lines in all logs: weapon switches, spawns, deaths), and its
  within-tolerance copy wrote the older snapshot's value back over small changes. The engine itself only compares when
  acks > 0; so does the hook now. The "X of Y snapshots" count is now of acknowledging snapshots.
- The anti-aim table at the end of a session no longer counts shots, hurts or deaths whose packet is unknown (their
  live state can be the post-death one). The log lines already said so; `tests/fatal_state_audit.py` now treats
  "state when logged" as unknown.
- `Release/Compitator_Ware_latest.cpl` was still v7.6; it now matches the main file.
- Builds clean, 10 suites pass (boost_combat_policy 96 checks). Not yet played.

## V7.6.11 - enemy shots logged with the state of the packet he shot at (built on v7.6.10, logging only)

v7.6.9 session 25 Nov 23:47-00:06: 45 kills, 22 deaths (all headshots). Being slow in the air looked like the weak
spot. All logs, enemy head hits per shot at me: 39.8% in the air under 30 u/s, 28.7% at 30-300, 5.2% at 300+.

- That bucket was my deaths. SHOT AT ME and HURT BY read my speed, ground state and last choke when the event arrived,
  and the shot that kills me arrives with my death. A dead player has no ground entity and almost no speed, so the
  line said "air, speed 1, in air". All logs: 255 of the 256 head hits logged in the air under 300 u/s were fatal, and
  179 of them came right after a line on the ground (I was standing or walking).
- Corrected (each fatal shot takes the state of the line before its hit; misses logged after my death are dropped),
  all logs, head hits per shot at me: standing 14.6% (logged 7.6%), moving on the ground 16.8%, ground 250+ u/s 11.9%,
  air under 300 12.7% (logged 38.3%), air 300-940 14.3%, air 940+ 3.2% (unchanged). 129 deaths have no earlier line
  (his first logged shot killed me, 93% head). v7.6.x sessions only: standing 20.9% of 86, air 940+ 2.4% of 1,248.
  Only fast air protects me; standing is not the safe state the log showed.
- The defence learners were not affected. They book each shot on the packet I had sent when he fired
  (`Defense_Packet_History`). Only the log text and the anti-aim table at the end of a session used the late state.
  Nothing in the anti-aim changes.
- Fix: the SHOT AT ME / HURT BY state (standing/moving/air, speed, ground, choke, moved and lagcomp) and the anti-aim
  table come from that packet, which now also records whether I was on the ground. The line ends with ", state of the
  packet he shot at", or ", state when logged (no packet from when he fired)" without one (", after my death" when I
  was already dead). PREDICTION ERROR lines no longer say "me: me:".
- `tests/fatal_state_audit.py LOG [--version v7.6]` applies the correction to logs before this version.
- Builds clean, 10 suites pass (7 as before plus defense_history, fake_duck and pose_break, which include the changed
  header). Not yet played.

## V7.6.10 - frozen-shot misses no longer step the resolver (built on v7.6.9, head only)

v7.6.9 session 25 Nov 23:39-23:47: 15 kills, 15 deaths (v7.6.8: 2 / 7). I fired 117 shots at "BY Insomnia 3.0" (9 head,
8 kills), where v7.6.8 fired 0. All 15 deaths were his headshots.

- Correction to v7.6.9: the frozen players were mostly choking extremely long, not AirStuck. For #3, updates after gaps
  of 0.45-2.65 s advanced his simulation time by the whole gap and moved him 35-448 units. During the choke the server
  keeps him where he was, so the shot is valid, but he often teleports before it arrives.
- Frozen shots: 127 shots, 6 head (4.7%), 21 body, 79% nothing ("geometry/spread"). Normal shots in the same session:
  10 head of 46 (21.7%). The frozen misses were booked as resolver evidence and rotated the bruteforce angle for this
  player's normal shots too.
- Fix: a frozen-shot miss is classified as record timing and doesn't step the resolver. Frozen head hits still teach
  it. tests/boost_combat_policy.cpp: 90 checks. The FROZEN log line now says "long choke or AirStuck".
- Defence against him: my head was hit 7.4% of the time with my lag compensation broken, 18.8% intact, 0 of 15 at
  940+ u/s. This session I was mostly under 940 u/s.

## V7.6.9 - shoot frozen (AirStuck) enemies (built on v7.6.8, head only)

v7.6.8 session 25 Nov 23:28-23:32: 2 kills, 7 deaths. "BY Insomnia 3.0" (#3, renamed from "BY Insomnia") fired 57
shots at me and killed me 6 times. I fired 0 at him. Every scan while he shot me: "valid records 0, predicted breaks 0,
poses searched 0" (masks 9/11: record invalid, no extrapolation).

Cause: Insomnia's AirStuck (`_references/insomnia-css-v34/CreateMove.cpp`) sends `tick_count = INT_MAX` on every
command but its shots. The server won't run commands that far ahead, so he hangs where he is and can still fire. His
simulation time stops. The update hook ignores updates whose simulation time didn't change, and a target is valid only
if his simulation time is inside the 200 ms window, so he was never a target. On the server he is a still target,
with no newer lag-compensation record.

- `Shoot_Frozen` (seconds, default 0.4): a living enemy who is sent to me and whose simulation time hasn't changed for
  that long is a valid target and is shot where I see him (head only, the normal hitscan path). A moving or standing
  player's simulation time advances every tick, and the longest normal choke is about 0.21 s, so normal targets are
  unaffected. The log shows `FROZEN` when a player is detected and `FROZEN SHOT` for each shot at one.
  `Shoot_Frozen 0` restores v7.6.8.
- Not yet played.

## V7.6.8 - no predicted shots while the server clock runs ahead (built on v7.6.7, head only)

v7.6.7 session 25 Nov 23:09-23:17: 9 kills, 7 deaths, almost all against NIGHT1717 breaking lag compensation.
- Defence worked. At 940+ u/s in the air, my packets broke lag compensation 76% of the time against him (40% at 21:56).
  His head rate on me fell from 5.4% to 2.1% (6 of 285).
- The wall filter worked. All 19 wall shots were under 2000 units and under 100 predicted damage.
- Predicted shots on him: 5 head of 292 (1.7%). Positions were a median 32-41 units off, mostly sideways.

Fix: predicted shots are held while the server clock (my command's tickbase) is 40+ ms ahead of the latency estimate
(his update's age plus outgoing latency). All logs, predicted head shots by that gap: +40 ms or more 2 of 467 (0.4%,
body 8.8%), under +40 ms 46 of 1,809 (2.5%), server clock 40+ ms behind 3 of 89. On 25 Nov the gap was 40+ ms on 20%
of predicted shots. `Extrapolate_Clock_Gap 0` restores v7.6.7.

Checked and not changed: time since his update arrived (no effect), motion model, turn rate and landing (all about 2%),
and the "too few packets" count (an artefact of grading only the most likely count).

## V7.6.7 - skip hopeless wall shots, break lag compensation more at high speed (built on v7.6.6, head only)

v7.6.6 session 25 Nov 22:40-23:00: 20 kills, 28 deaths. The top miss reason was penetration: 39 of 154 shots, with
AK-47 / G3SG1 wall shots at about 3000 units at 0 head in 48 and 79% stopped by the wall. The v7.6.6 head point
was used on all 20 predicted shots (3-6 units higher than the old point, the same sideways). Too few to judge.

- `Autowall_Wall_Shot_Trusted` (`Autowall_Strict 1`): no wall shot from 2000 units or more, and none with a predicted
  100+ damage after armor. All logs, 616 wall shots: 2000+ units 0 head of 31 (58% stopped); 100+ predicted, where
  the model has the wall barely slowing the bullet, 3 of 101; the rest 83 of 501 (16.5%, open shots 12.4%). Applied in
  the record scan, the main trace and the hitscan. `Autowall_Strict 0` restores v7.6.6.
- Break_Lag_Fast (940+ u/s) starts from the logged rates instead of 20% for both choices, and no longer forces trials
  of the cap-4 choice. Enemy head hits on me in the air at 950-1250 u/s: lag compensation broken 3.5% of 1,109,
  intact (cap-4 groups) 9.3% of 581. All speeds: broken 3.5% of 4,105, intact 13.3% of 3,991. Each prior counts as
  40 shots, so it still moves per enemy. A new enemy now gets cap 4 about 14% of the time instead of about half.
- Builds clean, 7 test suites pass, not yet played.

## V7.6.6 - predicted head shots use the backtrack head point (built on v7.6.1, head only)

- All logs to 25 Nov 22:17: predicted (extrapolated) head shots hit the head about 2% of the time. Of the 174 where his
  real feet ended within 10 units of the prediction, 0 hit the head and 75 hit the body. Bullets passing 0-2 units from
  his feet axis at 52-60 units high hit the chest or nothing. Backtrack shots on the same lag-breaking players hit the
  head about 10% (NIGHT1717, 25 Nov 21:56: record 4 of 38, predicted 5 of 246).
- The two aim at different head points. Backtrack: the resolver's head box on his record, high centre at Aim_Height
  0.9. Predicted: the live model's head centre. Now predicted shots take the backtrack point from his newest record
  (`Lag_Records_Newest_Head_Offset`), shifted to the predicted feet. If the record isn't his last update or doesn't
  fit, they keep the old point.
- Firing rules, timing and the hit-chance gate are unchanged from v7.6.1 (unlike v7.6.2). Head only: nothing aims at
  the body.
- `Extrapolate_Record_Head 0` in the console restores v7.6.1 exactly. The `PREDICT MOTION` line now logs which head
  point was used, its height, the old point's height and how far it moved sideways.
- Builds clean, 7 test suites pass, not yet played.

## Reverted to V7.6.1 - head only (25 Nov, user decision)

The user wants head-only aim, never the body. Source and `Release/Compitator_Ware.cpl` are v7.6.1 again (tag
`v7.6.1-best`). `Headshot_Only 1` keeps body aim, the body key and the lethal body fallback off. v7.6.5 stays as tag
`v7.6.5` and `Compitator_Ware_v7_6_5.cpl` for reference only. Its analysis also showed the body-damage rule differs
between sessions (19:16, 22:04 and 22:12 kept body damage; 20:23 and 21:56 restored it).

## V7.6.5 - lethal body shots on the head-only server (built on v7.6.1)

The server rule changed on 25 Nov. Up to the 18:49 session every 100+ damage body hit on me was survived (body damage
always restored). From 22:04, 3 of 3 killed me (113 chest, 142 / 138 stomach from an AWP), and two chest hits of 68 in
one tick killed me too. Meanwhile 17 chest hits of 27 on one player over 20 s didn't kill. So body damage he survives
is given back, and body damage that kills counts. Opponents used this (4 of my 6 deaths at 22:12 were body kills);
forced head-only never allowed a body shot.

- `Lethal_Body.hpp`: on a head-only server, health = 100 minus the head damage of this life, minus the body damage of
  the last 0.5 s (hits close together add up before the restore). Every lethal body hit seen on the server, by anyone,
  is checked against a player_death. Two survivals, and more survivals than kills, switch the fallback off for the
  session (the old full-restore mode). Replayed on the logs, hits on me only: off in the full-restore sessions, on at
  22:04 and 22:12 (6 of 6 lethal body hits killed). The log shows it as `LETHAL BODY` lines.
- Head stays first. When no head shot is possible, the body hitscan runs on a head-only server only if the weapon can
  do his health to the stomach at all, and fires only when the traced damage after armor is at least his health. A
  deagle (26-39 body damage here) never qualifies at full health.
- Predicted shots at lag-breakers aim at the body (stomach) when one chest hit kills him (mainly the AWP). Led shots
  hit the body 20% and the head 2% of about 6,600 times in all logs. The 1000-unit cap is unchanged.
- `Lethal body fallback 0` in the menu (Body_Aim_Lethal) turns all of it off. tests/lethal_body.cpp: 13 checks.

## Reverted to V7.6.1 again (25 Nov, after the v7.6.4 session)

v7.6.4 session 21:56-22:04: head-only switched off only at 22:03:20 and fired no body-fallback shot, so it changed
nothing in play. But it showed the premise was wrong. From 22:00:02 to 22:00:22, 17 chest hits on NIGHT1717 (about 450
damage) did not kill him, so the server restores body damage. The body kills come from hits faster than the restore
or on low health. Forced head-only is right for this server. Source and `Release/Compitator_Ware.cpl` are v7.6.1 again
(tag `v7.6.1-best`). `Compitator_Ware_v7_6_4.cpl` and tag `v7.6.4` remain for reference.

## V7.6.4 - body aim once body kills are seen (built on v7.6.1)

Source is v7.6.1 (tag `v7.6.1-best`) plus only this change. Prediction_Poses stays 0.

- `Headshot_Only 1` now gives way after **3** gun kills without a headshot on the server (automatic mode `2` still
  needs 2). After that, the lethal body fallback works (body shot when the head can't be hit and the body damage is at
  least his health), and so does the body-aim key. Defence learning also counts body damage. The count resets on
  connect. The BODY COUNTS log line and the panel ("headshot only" / "body counts") show when it switched.
- Evidence (25 Nov): 19:16-19:40 had 8 of my 22 kills and 2 of my deaths by body shots, 20:55-21:07 had 4 of 12 kills
  and 2 of 10 deaths. Forced head-only kept every body shot off. The 18:41 tiktok session had none, so the count must
  come from the server itself.
- The 1000-unit cap on predicted shots (`Extrapolate_Maximum_Distance`) now applies whenever the predicted point is his
  head, not only in head-only mode, so switching head-only off doesn't start far predicted head shots.
- Not yet played. `Release/Compitator_Ware_v7_6_1_BEST.cpl` is the fallback.

## Reverted to V7.6.1 (25 Nov)

v7.6.2 and v7.6.3 played badly (user report). The source and `Release/Compitator_Ware.cpl` are v7.6.1 again (tag
`v7.6.1-best`, sha256 ee96d26d...). The v7.6.2/v7.6.3 DLLs and the notes below are kept for reference only.

## V7.6.3 - pose-score rejections visible in the log

v7.6.2 session (25 Nov 20:46-20:47, 4 rounds of about 10 s against Insomnia) fired no shot. AIM WAIT masks: every
one had 1024 (he was past Extrapolate_Maximum_Distance 1000 while breaking lag compensation), and when his records
were valid, 12 of about 17 head points were behind a wall. The same gates applied in v7.6.1 (29 of 36 AIM WAITs
range-blocked in the 20:23 session). No POSE PREDICT line: no predicted shot reached the pose model's aim. But its
score gate shared bit 16 with the old confidence gate, so it could not be ruled out.

- The pose-model score gates now set mask bit 4096 ("pose score"), and AIM WAIT logs the best rejected pose score.
  No behaviour change.

## V7.6.2 - yaw-aware extrapolated head point

Built on v7.6.1, which is kept as `Release/Compitator_Ware_v7_6_1.cpl` (also `_BEST.cpl`), in `_v7_6_1_best/`
and as git tag `v7.6.1-best`.

- `Prediction_Poses` now defaults to 1 (menu: "Pose-aware prediction"). For a target breaking lag compensation, the
  aim point is scored over every resolver yaw's head (newest record's matrices, Bruteforce weights) and the arrival-time
  hypotheses, instead of the single head of the live model's current yaw.
- Evidence (all logs up to 25 Nov 20:28): extrapolated shots hit the head 2% and the body 20% (about 6,600 shots), against
  15% head for record shots. With the bullet passing within 5 units of his real feet line, so the position was right,
  they hit 2.2% head and 37.5% chest. The single-yaw point ends up on the chest when his server yaw is another one.
- Also checked and rejected: the Mixture hit estimate does not separate good shots from bad ones (5% estimate: 1.5% real,
  50% estimate: 2.6% real), so raising Extrapolate_Minimum_Hit would not help; tick delta and the safe-point count have
  little effect over the full logs (11-16% and 12-17% head).
- `Prediction_Poses 0` restores the v7.6.1 behaviour. Not yet played. Check `POSE PREDICT` lines and the head/body
  split of EXTRAPOLATED shots in the next log.

## V7.6.1 - v6.2 autostrafe, packet-count fix, break-lag jitter

Built on v7.6. The unfinished v7.7 pitch-slot work was reverted; its files are in `_v7_7_wip_backup/`.

- **Space autostrafe restored to v6.2**: the mouse turn picks the side (±400 sidemove); a slow turn
  strafes toward the view at the speed-optimal angle. The C circle (Insomnia, v7.2) and the v7.6 rule that
  auto-stop/auto-peek give way to held jump are unchanged.
- **Packet-count prediction (Extrapolate_Mode 2)**: `Cycle_Distribution` weights his groups by recency
  (0.8 per group) instead of a flat 32-group average. Against tiktok (25 Nov 18:41-18:51) all 271 shots were
  led and the count was under-predicted 58 times vs 10 over. Offline replay of the logged group sequences:
  count right 58.0% -> 73.9% (tiktok), 50.6% -> 56.7% (all opponents, 11,890 predictions).
- **`Break_Lag_Jitter` (default 2)**: after a group passes 64 units, 0..N more commands are choked (drawn per
  group, never past the cap). Sending on the first command past 64 units gave a fixed rhythm at a given
  speed; he hit my head 9 of 43 times with lag compensation broken. An ideal predictor's count accuracy
  falls from 100% to ~86% for +1 tick of mean exposure. `0` restores v7.6.

Validation: Release build without warnings; 7 test suites pass (88 policy checks, 3 new). Not yet played.
Output: `Release/Compitator_Ware_v7_6_1.cpl` (also `Compitator_Ware.cpl`); v7.6 stays as `Compitator_Ware_v7_6.cpl`.

## V7.6 - Space bhop and rendering cost

Ordinary bhop now constructs its acceleration direction from velocity on every
command. Removed the fast-camera-turn branch that could brake sharply. Added
WASD intent, low-speed launch direction and deterministic command handling;
auto-stop/auto-peek yield to held bhop input. The accepted C-circle algorithm
is retained. Curve fitting runs only when extrapolation needs it, local player
updates bypass opponent motion tracking, and rounded UI strips use the verified
native rectangle-array method with a legacy fallback.
[Log evidence and implementation details](docs/V7_6_BHOP_PERFORMANCE.md).

## V7.5 - fixes from the latest combat log

Added a cached, bounded fit of recent positions for coherent curved movement,
including endpoint tangent and jointly estimated angular speed. Invalid,
reversing or inconsistent fits retain the velocity predictor. Fixed circular
chord speed reconstruction; long observations are excluded from the packet
distribution instead of being clipped to a fictitious 24-tick group. Prediction
checks count stationary updates consistently and calibrate only matched packet
counts. Native SetupMove now preserves server-provided max speed and base
velocity. Air-acceleration reads accept large finite boost values and report
specific failure reasons. Aim-wait logs distinguish range, rhythm and timing.
[Evidence, limits and build details](docs/V7_5_LOG_FIXES.md).

## V7.4 — repair V/P hotkeys

The v7.3 startup log proved only that bind/alias text had been queued. Replaced
the alias toggle with actual native camera-state dispatch and added direct
window-event/frame-poll input handling, shared edge detection and action logs.
Native bindings are refreshed from the game thread using the unrestricted
command path. P requests `cl_cmdrate 1` and reads back the client value instead
of claiming that an unclamped value was applied. [Details](docs/V7_4_HOTKEY_FIX.md).

## V7.3 — requested key bindings

Loading the application defines native first/third-person toggle aliases and
binds V to the toggle. The first press selects third-person. P runs exactly
`cl_cmdrate 1` and does not toggle the rate back. Native input handling retains
console/chat behavior. Menu, HUD and startup markers identify v7.3.

## V7.2 — requested Insomnia circle behavior

Replaced the v7.1 circle controller with accumulated movement yaw, a speed-based
step and fixed sidemove adapted from the supplied Insomnia source. Its horizontal
obstacle lookahead uses bounded traces/cache work. Previous HUD/menu performance
changes remain. [Reference, integration details and validation](docs/V7_2_INSOMNIA_CIRCLE.md).

## V7.1 — circle strafe and frame time

Reworked Source-based circle steering, input ownership and bounded swept-hull
planning. Reduced closed-menu, HUD and text-measurement work; fixed movement
intent ordering for peek/stop. Shifts now default off after the logged -15 tick
combat correction. See [evidence, controls and limits](docs/V7_1_MOVEMENT_PERFORMANCE.md).
Validation is build/static inspection only; live FPS and movement remain unmeasured.

## V7.0 — 25 November 2026

Implemented the eight-page Midnight menu, versioned named/weapon profiles,
model-aware head geometry, geometry refresh without duplicate updates,
epoch-checked resolver feedback, evidence-ranked and rotating alternate probes,
manual/inverter binds, bounded cover caching and jitter-aware timing snapshots.
Added optional braking/scope/peek/spread scoring and experimental staged command
shifts with acknowledgement/prediction checks and automatic rollback. Details,
defaults, build command and limits: [V7 implementation](docs/V7_IMPLEMENTATION.md).
Validation for this release is build/static inspection only. No live accuracy,
FPS or exploit-support improvement is claimed from this build.

The following sections describe earlier revisions. This workspace currently has
no Git metadata; the historical Git reset instructions below do not apply to it.

Baseline: commit `166d50c` (branch `css_nosteam`). Nothing below is committed.
`git diff` shows every line, and `git checkout . && git clean -fd` restores the original code.

## Summary

### BOOST high-ping combat policy (22:57 build)

- Added `Boost_Combat_Policy.hpp` and an isolated 16-check test covering choke targets, feedback hold time, contextual resolver scoring, lag-record preference and extrapolation reliability.
- Anti-aim state changes now occur only at the start of a choke/send cycle and remain stable across the packet group. Bayesian state selection keeps learned states and reduces blind exploration from 25% to 10%; hold time includes measured latency and the projected choke window.
- Fakelag is speed-derived: three commands while nearly stationary, the first command count predicted to move past 66 units while fast, and a short fallback when a lag-compensation break is unreachable. This removes the repeated 21-command stationary exposure seen in the 22:30 log.
- Resolver learning now keeps separate evidence for 0-2, 3-9 and 10+ choked commands, with the global result acting as an empirical prior.
- Lag-record scoring strongly prefers the newest usable update; safe coverage is secondary, on-shot records no longer receive a large bonus, and at most three recent records are scanned.
- Extrapolation blends two consistent velocity samples and rejects hard direction changes. Since the thirty-ninth round it times the lead on the server's clock and never pauses (the per-opponent cooldown is gone).
- `Headshot_Only` defaults to `1` (forced: the friends' server counts only headshots), so `Body_Aim`, `Body_Aim_Lethal` and the body hitscan points are off by default. Set `Headshot_Only 2` (automatic detection) on a server where body damage counts. It briefly defaulted to `2`; see "Thirty-second round" for why it went back to `1`.
- The thirty-seventh round (end of this file, before "Tried and removed") has the fixes from the fourth code read.

| Area | What changed |
|---|---|
| New files | `Anti_Bruteforce.hpp`, `Statistics.hpp`, `Autowall.hpp`, `Hit_Marker.hpp`, `Visuals.hpp`, `.gitignore` |
| Changed files | `Copy_Command.hpp`, `Event_Processor.hpp`, `Extended_Interface.hpp`, `Move.hpp`, `Priority.hpp`, `Bruteforce.hpp`, `Precache.hpp`, `Update_Animation.hpp`, `Draw_Crosshair.hpp`, `Shutdown.hpp`, `Entry_Point.cpp`, `README.md`, `Segregation.vcxproj`, `Segregation.vcxproj.filters` |
| Size | See `git diff --stat` (the file lists above are complete) |
| Build output | `Release/` and `Segregation/Release/` (intermediate files) are build folders, not source; `.gitignore` excludes them |

## Changed default settings

| Setting | Original | Now |
|---|---|---|
| `Bruteforce_Angles` | `0, -90, 90` | `0, 90, 45, -90, 135` (see "Thirty-ninth round"; `90, 135, 0, 45, -90` since the ninth) |
| `Break_Lag_Maximum` | (new) | `14` (see "Thirty-ninth round"; `7` since the twenty-seventh) |
| `Bruteforce_Memory_Tolerance` | `0` | `1` |
| `Target_On_Simulation` | `1` | `3` (see "Ninth round") |
| `Duck_Advantage` | `1` | `0` |
| `Maximum_Choked_Commands` | `21` | `21` (unchanged; briefly set to 13 and put back) |

## New settings

| Setting | Default | Purpose |
|---|---|---|
| `Anti_Bruteforce` | `3` | 0 off, 1 switch angle when hurt, 2 random angle after every enemy shot, 3 random angle after an enemy shot that passed near my head or hit me |
| `Anti_Bruteforce_Angles` | `90, -90` (was `90, -90, 50, -50` until the ninth round) | With `Desync 1`: the server-side desync in degrees. With `Desync 0`: offsets added to the choked yaw angles |
| `Anti_Bruteforce_Distance` | `40` | How close (units) an enemy bullet must pass to my head to count as a shot at me |
| `Body_Aim_Lethal` | `1` | Shoot the body (stomach or chest, whichever does more) when the predicted damage kills |
| `Hitscan_Point_Scale` | `0.7` | How far out the head hitscan points sit (6 faces + 8 corners of the head box) |
| `ESP` | `1` | Boxes, health, name, distance, head dot on enemies |
| `Player_Chams` | `1` | Player models through walls, T orange / CT blue |
| `Wall_Alpha` | `1` (was `0.6`) | Wall opacity (was a fixed 0.25); opaque by default since 23 Nov for frame rate |
| `Wall_Tint` | `0.75 0.75 0.75` | Wall color (was red `1 0.5 0.5`) |
| `Hit_Marker` | `2` | 0 off, 1 X and damage numbers on your hits, 2 also the damage you take |
| `Hit_Marker_Time` | `1.5` | Seconds the damage numbers stay (the X: half of it) |
| `Resolve_Pitch` | `1` | Treat an enemy pitch received in (180, 180.5] as 90 (down), which is what the server uses |
| `Body_Aim` | `0` (was `2` until the ninth round) | 0 head only, 1 body only, 2 body after `Body_Aim_Misses` head misses |
| `Body_Aim_Misses` | `2` | Head misses before switching to body (reset on any hit or kill) |
| `Autowall` | `1` | Shooting through walls using the game's penetration rules |
| `Autowall_Minimum_Damage` | `30` | Minimum predicted damage for a shot through a wall |
| `Hitscan` | `1` | If the main point can't be hit, try head edge points, then stomach, chest and legs |
| `Circle_Strafe` | `1` | Circle strafe while `Circle_Strafe_Key` is held (see "Fortieth round") |
| `Circle_Strafe_Key` | `67` | Virtual-key code for `Circle_Strafe` (C) |
| `Lag_Exploit` | `0` | With `Alternative 1`: every packet group choked to a random length in [`Lag_Exploit_Minimum`, `Maximum_Choked_Commands`], no send at 64 units (see "Thirty-eighth round") |
| `Lag_Exploit_Minimum` | `14` | Shortest packet group with `Lag_Exploit 1` |
| `Statistics_Log` | `1` | Writes `Whitemagic_Log.txt` next to `Whitemagic.cpl` (named `Segregation_Log.txt` / `Segregation.cpl` before the seventeenth round) |
| `Get_Statistics` | command | Prints the per-angle summary to the console and the log |
| `Reset_Statistics` | command | Prints the summary, then clears it |

## File by file

### `Anti_Bruteforce.hpp` (new)
- Parses `Anti_Bruteforce_Angles` into a list.
- `Anti_Bruteforce_Switch()` steps to the next angle (mode 1).
- `Anti_Bruteforce_Randomize()` picks a different random angle (mode 2).
- `Anti_Bruteforce_Update()` applies a queued switch at the start of the next command, so a hit from the same shot is still logged against the angle that was active.

### `Statistics.hpp` (new)
- Per-angle counters for your shots (resolver angle) and for enemy shots at you (anti-aim angle).
- Tracks each of your shots until its result is known: head or body hit, miss, or unregistered. A result is final once the bullet impact arrives, or after 1 second.
- Logs your state when an enemy fires or hits: speed, ground or air, choke, and whether lag compensation was broken.
- Performance timing: a `PERF` line every 10 s and a `SPIKE` line for frames over 50 ms.
- Counts `Head_Misses` per player for `Body_Aim 2`.

### `Autowall.hpp` (new)
- A copy of the game's bullet penetration loop for the v34 `client.dll`, using the weapon's damage, range and penetration values, the ammo's penetration power, and surface materials.
- `Autowall_Damage()` returns the predicted damage to the target, the hitgroup, and whether a wall was crossed.

### `Copy_Command.hpp`
- Anti-aim: when `Anti_Bruteforce` is on, the current anti-bruteforce angle is added to both choked yaw angles.
- Aimbot:
  - Body aim selection (`Body_Aim`), using the stomach hitbox, or the chest if there is none.
  - Autowall check in `Perform_Trace`.
  - Hitscan fallback: head edge points first, then stomach, chest and legs.
  - Body shots no longer advance the bruteforce index.
- Calls the statistics code for each shot, each sent packet and per-command timing.
- `Maximum_Choked_Commands` is read once into a local variable. The fake-lag logic itself is the original.

### `Event_Processor.hpp`
- `player_hurt` on you: logs the hit, and switches the anti-aim angle in mode 1.
- `player_death` on you: logs the death.
- Your hits and kills: recorded for the statistics; a kill resets `Head_Misses`.
- New `weapon_fire` handling: counts enemy shots and queues the mode-2 switch.
- `bullet_impact` keeps its original behaviour and also marks your pending shot as registered.

### `Extended_Interface.hpp`
- Registers all the new settings and changes the defaults listed above.

### `Move.hpp`
- Timing around the existing per-tick work, plus the `PERF`/`SPIKE` check. No behaviour change.

### `Priority.hpp`
- `Global_Variables_Structure`: the 12 unnamed bytes are now named `Real_Time`, `Frame_Count` and `Absolute_Frame_Time`. Same layout.
- `Player_Data_Structure`: new `Head_Misses` field.

### `Entry_Point.cpp`
- Includes `Autowall.hpp`.
- Registers a listener for the `weapon_fire` event.

### `README.md`, `Segregation.vcxproj`, `Segregation.vcxproj.filters`
- README rows for the new settings.
- The three new headers are added to the project.

## Second round (2026-11-13): smarter anti-bruteforce, lethal body aim

Why: in the log, all 4 anti-aim angles got hurt at the same rate (19-22%), because mode 2 switched on every
enemy `weapon_fire` on the map (knife, grenades, shots at teammates). Body hits averaged 30 damage and head hits 93,
body shots hit 39% and head shots 12%, so a body shot is the better choice once it can kill.

- `Anti_Bruteforce.hpp`: history of my eye positions (last 128 commands); `Anti_Bruteforce_Bullet_Distance()` gives
  the closest distance from a bullet path to any position I had in the last second (events arrive a few hundred ms late).
  Mode 3 switches to a random different angle on the next command.
- `Event_Processor.hpp`:
  - Enemy `bullet_impact`: bullet path from his origin + 60 to the impact. If it passes within `Anti_Bruteforce_Distance` of me, it is a shot at me.
  - `player_hurt` on me also counts as a shot at me.
  - Shots are collected per enemy and handled once on the next command (`Flush_Shots_At_Me`), so pellets and penetration impacts count once.
  - Mode 1 now switches there too, so a hit is counted against the angle that was actually hit.
  - Every `player_hurt` stores the victim's remaining health and armor; `player_spawn` resets them (new listener in `Entry_Point.cpp`).
- `Statistics.hpp`:
  - `ENEMY FIRE` lines are replaced by `SHOT AT ME` (with "hit me" / "missed by N units"), and the anti-aim table counts only those shots.
  - `MY SHOT` shows `LETHAL (X dmg vs Y hp)` for lethal body shots.
- `Copy_Command.hpp`:
  - `Find_Group_Point` replaces the two copies of the hitbox search (body aim and hitscan).
  - `Body_Aim_Lethal` runs `Autowall_Damage` on the stomach and the chest, applies the armor ratio unless he was seen with 0 armor, and aims there when the damage is enough to kill.
  - The unregistered-shot revert no longer overwrites `Head_Misses`, `Health` and `Unarmored`.
- `Priority.hpp`: `Player_Data_Structure` gets `Health` and `Unarmored`.

## Third round (2026-11-13): anti-aim that works standing, walking and in the air

Based on the Source SDK code the README links to (`base_playeranimstate.cpp`, `cs_playeranimstate.cpp`:
max body yaw 90, `mp_feetyawrate 720`, `mp_facefronttime 3`, 9-way legs) and on the log:

| My state | Enemy shots | Hurt | Head share | Lag comp broken |
|---|---|---|---|---|
| In air | 487 | 19% | 23% | 54 of 92 hits |
| Moving on ground | 178 | 25% | 24% | 1 of 45 hits |
| Standing | 47 | 15% | 57% | 0 of 7 hits |

- **Pitch 180 and yaw 180 stay.** The server clamps pitch 180 to +90, so your head points down. Clients receive about 180.09 and clamp it to −90, so it looks up unless their cheat corrects it. Yaw 180 faces away from the enemy, which puts your head behind your own body from their side (79% of hits on you are body hits). The weak part was the desync, not these two angles.
- **The old desync didn't do what it was meant to.** With all yaw angles at 180, the only desync came from the anti-bruteforce offset (≤ 90).
  - Standing still, the feet only turn when your eyes are more than 90° away, and they snap back after 3 s. A simulation of the SDK code shows the desync off for the first 3 s, then cycling on and off every few seconds.
  - Every anti-bruteforce angle got hit at the same rate.
- `Desync` (new, default 1): the choked yaw is calculated so that the server's feet yaw ends up exactly at the anti-bruteforce angle after the sent command. That command runs last in the tick, right before the lag compensation record. `Anti_Bruteforce_Angles` now means "desync in degrees" (default `90, -90, 50, -50`). A simulation of the SDK code reaches the target whenever 4 or more commands are choked. `Desync 0` is the old behaviour.
- `Micro_Move` (new, default 40): standing on the ground with no keys pressed, a tiny step against the current velocity keeps the speed at about 2 u/s. That is above the animation's 0.5 u/s "moving" threshold, so standing works like moving and the desync holds. The position doesn't change because each step cancels the last.
- `Hide_Shot` (new, default 1, only with `Alternative 1`): the shot command is choked and sent together with the next anti-aim command, so the aim angles and the aim pose are never what the server ends the tick with. Before, the shot was sent on its own and followed by a forced extra send ("choked 0" in the log, when enemies hit 43%).
- `Anti_Aim_At_Threat` (new, default 1): face away from the enemy who shot at you in the last 3 s instead of the nearest one.
- Statistics: the anti-aim table and the `SHOT AT ME` / `HURT BY` lines now show your movement state (standing / moving / air).

## Fourth round (2026-11-13): autowall damage with armor, more head points, enemy fake pitch

Compared with `GetTotalDamage` in github.com/deathcore2013/insomnia-css-v34 (`Aimbot.cpp`). The penetration loop is the
same as ours; ours follows this `client.dll`'s FireBullet more closely. Theirs starts the exit search at 48 units instead
of 24 and never resets it between walls, and keeps the previous wall's material on grates. What theirs has and ours
lacked: armor in the damage, and corner points. Its weapon-data offsets match ours (0x620, 0x7DC-0x7E8), which also
gives the armor ratio at 0x664.

The log showed why: through-wall headshots dealt 16 / 35 / 25 for predicted 33 / 47 / 36. That is exactly the
game's armor rule for a USP (1.0), Deagle (1.5) and M4A1 (1.4).

- `Autowall.hpp`: `Autowall_Apply_Armor()` copies `CCSPlayer::OnTakeDamage`.
  - Armor covers generic, chest, stomach and arms, and the head only with a helmet.
  - Health damage = damage × 0.5 × weapon armor ratio. If the armor runs out, the rest goes to health (2 per armor point).
  - `Autowall_Required_Damage()` = `Autowall_Minimum_Damage`, capped at the target's remaining health, so a wall shot that kills is always allowed.
- `Event_Processor.hpp`: armor left from `player_hurt`. The helmet is learned from head hits (armor went down means helmet). Both are unknown after `player_spawn`, and then 100 armor with a helmet is assumed.
- `Copy_Command.hpp`:
  - The shot check, hitscan and `Body_Aim_Lethal` all use damage after armor; `Body_Aim_Lethal_Armor_Ratio` is gone.
  - Head hitscan tests 14 points (6 faces + 8 corners) at `Hitscan_Point_Scale`.
- `Update_Animation.hpp`: `Resolve_Pitch` (see the table above). The `MY SHOT` lines log `his pitch` to confirm whether enemies use it.
- `Priority.hpp`: `Unarmored` is replaced by `Armor`, `Armor_Known`, `Helmet`, `Helmet_Known`, `Network_Pitch` and `Pitch_Resolved`.

## Fifth round (2026-11-13): hit marker and damage numbers

Based on the hit marker in insomnia-css-v34: `PaintTraverse.cpp` `DrawHitmarker` / `HitESP` and `GameEventManager.cpp`. Its vgui surface
offsets (`DrawSetColor` 0x2C, `DrawLine` 0x3C) are the same ones this project already uses. Theirs draws a white X
and a "-damage" above the victim's head.

- `Hit_Marker.hpp` (new), drawn from `Redirected_Draw_Crosshair`:
  - The X is white on a body hit, yellow on a headshot, and red and larger on a kill. It fades over half of `Hit_Marker_Time`.
  - Damage text sits to the right of the crosshair: `-93 head  KILL` or `-35 chest  65 hp` (health left, from `player_hurt`).
  - Several events from one shot (shotgun pellets) arriving within 50 ms are merged into one number.
  - Lines stack: the newest at the bottom, older ones pushed up one line each. They fade out over `Hit_Marker_Time`.
  - `Hit_Marker 2` also shows the damage you take, in red, below the crosshair.
  - Text uses a Verdana 13 bold font made through the surface (`CreateFont` 0x100, `SetFontGlyphSet` 0x104, text calls 0x44-0x58, offsets from insomnia's `ISurface.h`), with a hand-drawn shadow.
- `Event_Processor.hpp`: feeds `player_hurt` (yours and on you) and `player_death` (your kills) into it.
- New settings: `Hit_Marker` (default 2) and `Hit_Marker_Time` (default 1.5 s).

## Sixth round (2026-11-13): walls, through-wall players, ESP

Checked against the game binaries in `C:/Program Files (x86)/Counter-Strike Source`:
- **engine.dll:** the engine client object the cheat already uses (`0x203663B4`) has its vtable at `0x202E62B4`. Index 9 there is `GetPlayerForUserID` (the address the cheat calls) and index 37 is `GetGameDirectory`, so index 38 is `WorldToScreenMatrix`.
- **MaterialSystem.dll:** the `CMaterial` vtable is at `0x10078E40`, and the hooked `Precache` is in it.
  - `+116` (`AlphaModulate`) and `+120` (`ColorModulate`) are the offsets the cheat already uses.
  - `+124` is `SetMaterialVarFlag(flag, on)`: two arguments, compares the flag and recomputes the render state.
  - `+0` is `GetName`.

- `Precache.hpp`:
  - World textures use `Wall_Alpha` (default 0.6, was a fixed 0.25) and `Wall_Tint` (default `0.75 0.75 0.75`, was a red `1 0.5 0.5`).
  - `Player_Chams` sets `MATERIAL_VAR_IGNOREZ` (0x8000) on `models/player/` materials and tints T orange and CT blue.
  - The materials are remembered, so these settings apply immediately. World materials are forgotten on disconnect (`Shutdown.hpp`); player model materials are kept.
- `Visuals.hpp` (new), drawn from the crosshair hook:
  - A box per enemy: red when visible, yellow behind a wall (one trace per enemy).
  - A health bar, the name, health and distance, and a dot on the head as the resolver places it.
- `Hit_Marker.hpp`: the font is now shared through `Surface_Font()`.
- `Entry_Point.cpp`: `Precache.hpp` is now included before `Shutdown.hpp`.

There is no glow in this engine version (it was added in later Source games), so `Player_Chams` is the equivalent.

## Seventh round (2026-11-14): fixes from the code review

- `Priority.hpp`: `Set_Priority` checks its input. A missing priority (`Set_Priority 5`) used to crash on `atoi(nullptr)`, and an index outside 1–64 wrote outside `Players_Data`. The priority is clamped to −127…127, and bad input prints the usage.
- `Entry_Point.cpp` (self-injection): `GetModuleFileNameW` now gets the buffer size in characters (260), not bytes (520), and the remote buffer is allocated at the full path size instead of 1 byte.
- `Statistics.hpp`: a manual shot (attack held with no aimbot target) while an aimbot shot's result is still unknown, or less than 1 s before an aimbot shot, made its `bullet_impact` / `player_hurt` count for the aimbot shot. Such aimbot shots are now logged as `UNKNOWN` and left out of every counter and of `Head_Misses`.
- `Copy_Command.hpp`: `Hide_Shot` shifted the target tick by one even when the shot couldn't be choked (`Maximum_Choked_Commands` already reached), so those shots used the wrong lag-compensation tick. The shift now applies only when the shot is actually choked.
- `Bruteforce.hpp`, `Anti_Bruteforce.hpp`: the angle counts are 32-bit (they were 8-bit, so more than 127 angles wrapped around), and the angle array is sized with `sizeof(float)` instead of the size of a pointer.
- `Visuals.hpp`: enemies behind the camera are skipped before `SetupBones`. ESP draw time is now in the `PERF` and `SPIKE` log lines.
- `.gitignore`: build output and Visual Studio files.

## Eighth round (2026-11-14): target choke in the shot log

The log shows body aim missing 64% of the time, and desync barely moves the body, so most misses are probably not the resolver. `Target_On_Simulation 2` already skips targets whose last update broke lag compensation (moved more than 64 units). This round checks whether misses go up with how much the target chokes.

- `Priority.hpp`, `Post_Data_Update.hpp`: every simulation update stores the player's `Choked_Ticks` (commands choked before it) and `Update_Distance` (units moved since the previous update). These are recorded whatever `Target_On_Simulation` is set to.
- `Statistics.hpp`:
  - `MY SHOT` lines add `his choke N, moved M units`, plus `(his lagcomp BROKEN)` over 64 units.
  - `Get_Statistics` adds a table of head and body hit rates by target choke (0, 1-3, 4-9, 10-15, 16+), counting registered shots only.
- `Copy_Command.hpp`: the bruteforce rollback after an unregistered shot now also keeps `Network_Pitch`, `Pitch_Resolved` and the two new fields. Before, it restored the pre-shot pitch-resolver state, which could make `his pitch` in the log wrong.

## Crash fix (2026-11-14): chams crashed the game when joining

- **Cause:** `Precache.hpp` applied `Player_Chams` before the game's own `CMaterial::Precache`. `SetMaterialVarFlag` writes into the material's shader parameters (`+0x24`), which don't exist yet at that point, so the game crashed with a null pointer in `materialsystem.dll+0x40e8`. This happened the first time a player model loaded, which is when you join a server. The engine caught it and shut down, and the shutdown crashed in `datacache.dll+0xb423`, which is what Windows recorded. All 5 crashes from 11-13 22:52 to 11-14 09:06 were this.
- **First fix attempt (failed):** applying chams right after the hooked function returns caused endless recursion and a stack overflow (crash at 09:09). The hooked function (`0x100068D0`) is only the inner step of `CMaterial::Precache` (`0x100055E0`), which marks the material as precached (`+0x20 |= 2`) after the hook returns. `ColorModulate` calls `Precache` itself, so calling it in between re-entered the hook again and again.
- **Fix:** the hook no longer touches player materials. It only queues them, and `Precache_Apply_Pending` (called every tick from `Redirected_Move`) applies `Player_Chams` once a material is marked precached and has its shader parameters. A material loaded again is queued again. World materials are handled as before.

- **Enemy team only:** a player material is shared by everyone on a team, so the chams also went on your own model and your teammates'. `IGNOREZ` draws a model's far side through its near side, which made them look transparent. Chams now go only on the other team's materials, and they're redone when your team changes (`Precache_Apply_Pending` checks the team every tick).

## Ninth round (2026-11-14): aimbot and anti-aim tuned from the logs

Source: `Segregation_Log.txt` up to 11-14 08:45, with 1,000 of my shots, 352 hits on me and 93 deaths. Almost all enemies are `[AresWare]` players.

| Finding | Data | Change |
|---|---|---|
| Body aim kills much slower | Registered shots: head 20.0 dmg/shot, 7.8 shots per kill; body 12.1 dmg/shot, 42.5 shots per kill (11 kills from 467 shots) | `Body_Aim` 2 → 0. `Body_Aim_Lethal 1` still takes a body shot when the predicted damage kills |
| Enemy desync is on the positive side | Head-hit rate per bruteforce angle: +90 29%, +135 28%, 0 22%, +45 18%, −90 11%, −45 4%, −135 3%. Memorized +90: 69% | `Bruteforce_Angles` → `90, 135, 0, 45, -90` |
| Fire rate capped by enemy fakelag | Me: at most 5 shots per second (1.84 average); each enemy: up to 8–11 | New `Target_On_Simulation 3` (default): between updates, shoot at his last record if that update moved him 40 units or less (see below) |
| ±50 desync no better than ±90 | Enemy hit rate on me: 90 → 26% (14% of hits to the head), −90 → 32%, 50 → 39%, −50 → 31% | `Anti_Bruteforce_Angles` → `90, -90` |
| Lag compensation only breaks in the air | Hit rate on me: lagcomp broken 27%, intact 41%. At 100 tick, 21 choked ticks at 250 u/s is about 52 units, under the 64-unit limit, so on the ground it can't break | None (that's a physical limit), but worth knowing when you play |

- **`Target_On_Simulation 3`:** the server restores a player's last record unless he breaks lag compensation (moves more than 64 units in one server tick) between that record and my shot. If his last update moved 40 units or less, even a jump (about 38 units up over 21 ticks) keeps the step under 64, so the record stays usable. The existing ±0.2 s check still rejects records that are too old. A teleporting update still makes him unusable until the next one, as in mode 2.
- **Statistics:** `MY SHOT` lines say `fresh record` or `stale record`, and `Get_Statistics` prints the hit rate for each, so mode 3 can be checked against mode 2. `SHOT AT ME` and `HURT BY` lines now include `aa pitch / yaw` (`Angle_X` / `Angle_Y`), so different anti-aim angles can be compared.
- **`Angle_X 180` / `Angle_Y 180` are unchanged, on purpose.** `Angle_X 180` is the pitch: the server turns it into 90 (looking down), the same pose as `Angle_X 89`, but cheats without a pitch fix see −90 (up), so it can only help. With yaw 180 and pitch down, the head sits behind the chest from the enemy's view, and a bullet counts the first hitbox it hits. That matches the log: 79% of hits on me are body hits. There are no logs with other values to compare against. The new `aa pitch / yaw` field makes that possible.

## Tenth round (2026-11-14): optimal strafe angle and Auto_Bhop

- `Auto_Bhop.hpp` (new), `Copy_Command.hpp`:
  - **Optimal strafe angle:** the strafer always pushed exactly sideways (90°) to the velocity. In the air, speed is only added while the speed along the wish direction is under 30, but the acceleration uses the full wish speed: `a = sv_airaccelerate × max speed × tick`. The best angle is `cos T = (30 − a) / v` when `a < 30`, and 90° when `a ≥ 30`. The strafer now reads the server's `sv_airaccelerate` from the client's replicated copy (`client.dll` ConVar `0x243E9340`; the name pointer at `+12` is checked, otherwise 10 is assumed) and assumes the largest max speed (260, scout), so it is never worse than before. With `sv_airaccelerate` 12 or more, 90° is already optimal and nothing changes. With 10 (the default), speed grows up to about 40% faster.
  - **Standing still:** the strafe side is now taken relative to the target direction instead of a velocity of zero (which pointed east).
  - **`Auto_Bhop`** (command, toggles): holds jump and strafes by itself towards a heading set by `Auto_Bhop_Mode`:
    - `0`: where you look.
    - `1` (roam): its own direction, turning only for obstacles.
    - `2` (chase, default): the enemy the aimbot would pick (highest `Set_Priority`, then nearest; dormant players only if there is nobody else). Within `Auto_Bhop_Chase_Distance` (default 250) it circles him, on the side it is already moving to. With no enemy it roams.
  - **Obstacles:** it checks the path for `Auto_Bhop_Look_Ahead` seconds of travel (default 0.4 s, at least 96 units) with 6 `MASK_PLAYERSOLID` rays: waist and head height, through the middle and both sides. Walkable surfaces (normal z ≥ 0.7) don't count as obstacles. If blocked, it keeps the last free heading, then the free heading closest to the preferred one (20° steps), then the one with the most room.
  - **Stuck:** under 100 u/s for 1 s, it goes for 1 s towards the freest of 8 directions.
  - **Limits:** under 30 u/s it moves straight at the heading until there's speed to strafe with. There is no navigation mesh on the client, so chasing can't find a way around buildings.
  - **Ledges** (`Auto_Bhop_Avoid_Ledges 1`): along each checked direction, the floor is traced down at a third, two thirds and the end of the free path. No floor within 256 units below (fall damage starts at about 210) ends the path just before that point.
  - **Turning circle:** strafing turns the velocity by about `a / v` per tick, so the tightest circle is `v² / (a × tick rate)`: about 330 units at 1,000 u/s and 560 at 1,300. The look-ahead is never shorter than that, since a wall closer than the turning circle can't be avoided any more. Chase mode circles at `Auto_Bhop_Chase_Distance` or the turning circle, whichever is larger.
- `Extended_Interface.hpp`: `Auto_Bhop`, `Auto_Bhop_Look_Ahead`, `Auto_Bhop_Mode`, `Auto_Bhop_Chase_Distance`, `Auto_Bhop_Avoid_Ledges`.

## Movement statistics (2026-11-14)

- **Why:** in the 10:06–10:08 part of the 10:04 session, only 10–70% of packets broke lag compensation, at about 5 packets per second (so under about 300 u/s), and the log couldn't show why.
- `Statistics.hpp`, `Copy_Command.hpp`, `Auto_Bhop.hpp`: every `PERF` line now ends with `move: avg speed, in air %, auto bhop %, heading blocked %, braking %, stuck escapes`. These are counted per command while alive. "Heading blocked" is the share of `Auto_Bhop` commands where the preferred heading wasn't free.

## Auto_Bhop on cluttered maps (2026-11-14)

- **Problem:** on a cluttered CS:GO port it struggled. The look-ahead is never shorter than the turning circle (300–500 units at bhop speed), so almost no heading was free. It fell back to "most room", which jumped between far apart headings every tick, so it zig-zagged into props and lost speed.
- **Braking:** when no heading is free for the whole look-ahead, the speed is capped at the speed whose turning circle fits in 70% of the room along the chosen heading (at least 64 units): `v = sqrt(room × a / tick)`, about 560 u/s with 150 units of room. Above that it strafes at 135° from the velocity instead of the optimal angle. It still turns towards the heading but loses up to 0.7 × `a` per tick. Once there's room again, it speeds back up.
- **Choosing a heading when everything is blocked:** room × (1 − turn / 400°) instead of room alone, so a big turn has to buy a lot of extra room.
- **Statistics:** a `braking %` field in the `PERF` line.

## Eleventh round (2026-11-14): fixes from the second code read

- `Precache.hpp`: player materials are kept across disconnects, but the engine can free one the next map doesn't use. Before each use the material is now checked (same vtable as when it was queued, name still under `models/player/`, read under `__try`). A material that fails is dropped from the list, and the hook queues it again if it is loaded again.
- `Copy_Command.hpp`: when `Hide_Shot` turned a "send" into a choke, the origin was already stored as sent, so the 64-unit fake-lag check measured from a position that never went out. The stored origin is now put back.
- `Priority.hpp`, `Post_Data_Update.hpp`, `Copy_Command.hpp`: new `Updated` field. `Target_On_Simulation 3` only shoots at a last record if an update was actually recorded. Before, a player with no update yet had `Update_Distance` 0 and counted as usable.
- `Entry_Point.cpp` (self-injection): the snapshot, process and thread handles are closed, and a failed `OpenProcess`, `VirtualAllocEx` or `CreateRemoteThread` no longer continues with a null handle.
- **Not changed, hitscan cost:** the log shows `Copy_Command` at 0.09 ms on average over 768 `PERF` windows (worst window 0.88 ms), and only 2 of 1,771 `SPIKE` frames had it over 2 ms.

## Twelfth round (2026-11-14): fast targets, and a time limit on the target scan

What the log says (there are no shots in it after 08:45, so the ninth round's settings are still unmeasured):

| Finding | Data (08:31 session) |
|---|---|
| The aimbot hits normal targets and misses fast ones | Body aim: `BY Insomnia` 49 of 52, `reed` 25 of 76. `reed`'s distance changed by about 270 units between two shots in the same second |
| Enemies hit me while my lag compensation is broken | 106 of my 128 hits taken were in the air with `lagcomp BROKEN` |
| My latency is about 200 ms | `ping 200` on 917 of 1,000 shots |

A target that moves more than 64 units between packets can't be moved back to a record by the server. It can only be hit where it is when the shot arrives. With 200 ms of latency and his packets 40-80 ms apart, he has moved on by several packets by then. Low-latency enemies don't have that problem with me, because their shot arrives before my next packet.

- **`Extrapolate`** (new, default 1), `Copy_Command.hpp`: when no target can be shot at a record, a target whose last update broke lag compensation is shot at with lead. The aim point is his pelvis moved along his velocity (with gravity) by the update's age plus my latency, rounded down to whole choke cycles of his. Skipped if that path runs into the world, if his data is older than two of his cycles, or if the lead is over 0.5 s. It needs `Target_On_Simulation` 2 or 3. It is a straight-line guess: it misses when he turns or lands inside the lead time.
- `Priority.hpp`, `Post_Data_Update.hpp`: `Update_Velocity` and `Update_Real_Time` per player.
- `Statistics.hpp`: such shots are logged as `EXTRAPOLATED N ms` and counted separately in `Get_Statistics` ("My shots by record"), so the next log shows whether it works.
- **`Hitscan_Time_Limit`** (new, default 2 ms), `Copy_Command.hpp`: once the target scan of one command has taken this long, the remaining targets only get their main point tested, without `Body_Aim_Lethal` and the hitscan points. `PERF` and `SPIKE` lines now show the scan time (`aim scan`) apart from the rest of `Copy_Command`. Before, the log could not tell whether the rare 5-15 ms commands came from the scan.
- **Anti-aim: no change.** Head hits are 22 of 128 hits taken in that session, so the desync holds. Most damage is body hits taken in the air, which is position, not angles.

## Thirteenth round (2026-11-14): anti-aim, head hits

Headshots are 64 of 93 deaths (every one of the 22 deaths in the 08:31 session), so the head is what the anti-aim has to protect. How the 73 head hits happened:

| Finding | Data (whole log) |
|---|---|
| Head hits come when I'm slow | Share of hits that are head hits: 52% under 5 u/s, 29% at 5-300, 20% at 300-800, 10% over 800. 43 of 70 head hits are under 300 u/s |
| The same by lag compensation | Intact 34% head (44 of 129), broken 12% (26 of 219) |
| Most are the enemy's first shot | 42 of 73 had no shot or hit from that enemy in the 2 s before, so switching the angle after a shot comes too late for them |
| Two states are not enough | With `Anti_Bruteforce_Angles` `90, -90`, "a random different angle" is always the other side. `reed`: 15 head hits of 48 hits |

- **`Fake_Pitch`** (new, default 1), `Anti_Bruteforce.hpp`, `Copy_Command.hpp`: the real pitch becomes a second hidden state. With `Angle_X 180` the command sends either exactly 180 (the server clamps it to +90, down) or 180.0055, one 16-bit step more (over 180, so -360 and clamped to -90, up). Other clients receive the pitch in 11 bits, where both are the same value, so they can't tell down from up. It changes together with the desync angle: 4 states instead of 2, the next one picked at random.
- `Statistics.hpp`: the anti-aim table and the `SHOT AT ME` / `HURT BY` lines show `pitch up` as part of my state, and the table has a `head%` column, so the next log shows whether pitch up takes fewer head hits than pitch down.
- **Not verified in the game.** It rests on two things read from the code and the SDK: the 16-bit user command angles (what `Compress_Angle` matches) and the 11-bit networked pitch (the `180.09` of `Resolve_Pitch`). Check with `thirdperson;sv_showhitboxes N` on a listen server: the head box should tilt back when the console prints a switch to pitch up. If enemies hit the head more on `pitch up` rows, set `Fake_Pitch 0`.
- **What the log can't fix:** being slow. Under 300 u/s the enemies have an exact record of me and hit the head 3 to 5 times as often per hit.

## Fourteenth round (2026-11-14): first log of the twelfth and thirteenth rounds

Sessions 11:09, 11:46 and 14:17: 408 of my shots, 420 enemy shots at me, 66 deaths (59 headshots). `reed`: I hit him with 40 of 229 shots (17.5%), he hit me with 96 of 285 (33.7%).

| Finding | Data | Action |
|---|---|---|
| Two of the five resolver angles never hit `reed` | Head-aim shots by angle: -90 hit 0 of 31, 135 hit 3 of 30, 0 hit 11 of 36, 45 hit 8 of 36, 90 hit 7 of 35. The list was still tried in order, so 2 of every 5 head shots were wasted | `Bruteforce_Adaptive` |
| `Extrapolate` hit 0 of 6 | "his choke 0" on all 408 shots, also with 64-84 units moved in that update. So the choke count was always 0, and the velocity (distance / choke time) came out several times too high | Choke time now also measured on my clock |
| `Fake_Pitch` made no difference | Enemy hit rate: pitch up 79 of 227 (34.8%), pitch down 67 of 193 (34.7%). Head share of hits: up 45%, down 37% | Left on, no gain shown |
| Breaking lag compensation no longer protects | Enemy hit rate: broken 74 of 220 (33.6%), intact 72 of 200 (36.0%) | None possible in code, see below |
| Medium speed is the worst place to be | Enemy hit rate by my speed: under 5 u/s 20%, 5-300 46%, 300-800 50%, over 800 23% | See below |
| My own speed ruins my aim | By my average speed in the 10 s around the shot: under 600 u/s 90 of 361 hit (25%), over 600 u/s 2 of 41 (5%) | Cause not found; my speed is now on every `MY SHOT` line |
| "Always a different state" was predictable | With two angles, after each of his shots I was on the other side, every time | Draw from all states |

- **`Bruteforce_Adaptive`** (new, default 1), `Bruteforce.hpp`, `Copy_Command.hpp`, `Event_Processor.hpp`, `Statistics.hpp`: per enemy, every registered head-aim shot is counted against the angle it used, with whether it hit the head. The next angle is the one with the best head-hit rate so far plus a bonus for rarely tried angles, instead of the next one in the list. Counts are halved whenever 40 shots are on record (he changes settings too), and cleared on connect and when `Bruteforce_Angles` changes. With `reed`'s numbers the two dead angles would get about 1 shot in 10 instead of 2 in 5.
- **Choke measurement**, `Post_Data_Update.hpp`: the time between two of his updates is now the longer of the simulation-time difference and the difference on my own clock (up to 32 ticks). `Extrapolate` uses it for his velocity and his cycle. Still unproven: 6 shots, no hits, all with the wrong velocity.
- **`Anti_Bruteforce_Interval`** (new, default 0.5), `Anti_Bruteforce.hpp`: in modes 2 and 3 the anti-aim state is also drawn again every 0.25 to 0.75 s. Reacting to a shot takes one ping to learn of it and another ping plus a choke cycle to reach the server (about 0.5 s at 190 ms), by then he has fired several more times.
- **`Anti_Bruteforce_Randomize`**: the new state is drawn from all states, the current one included.
- **`MY SHOT` lines** end with `me: speed N, in air / on ground`.
- **Why broken lag compensation stopped helping, and what can't be fixed by angles:** between two of my packets I stand still on the server (60 ms at 1200 u/s, 80 to 210 ms at 300-800 u/s). An enemy with a low ping shoots that position directly and needs no lag compensation. Only a short window helps (over 800 u/s), or cover.
- The anti-aim table still books a hit on the state at the moment the event arrives; with the interval that can be a different state than the one he shot at, so its per-angle rows are less exact than before.
- Not tested in the game.

## Fifteenth round (2026-11-14): Cover_Lag

The fourteenth round left one thing as "can't be fixed": at 300-800 u/s the server has me standing at my last packet's position for 80-210 ms, and a low-ping enemy shoots it directly (hit rate on me 50%). The length of that window can't be changed: the next packet has to be 64 units away to break lag compensation, and sending earlier keeps the server's records connected, so he is moved back to any of them. What can be chosen is where the position is.

- **`Cover_Lag`** (new, default 1, only with `Alternative 1`), `Copy_Command.hpp`: each command, lines are traced from every enemy's eyes to my head, chest and shins.
  - Hidden now, in sight two ticks ahead: the packet is sent now, the server leaves me behind the cover.
  - In sight now, the last sent position hidden: the 64-unit send is held back until `Maximum_Choked_Commands` (21 ticks: 105 units at 500 u/s), so I cross the gap while the server still has me behind the cover.
  - In the open (last sent position in sight as well) the send rule is the old one. A shot sends as before.
- Limits: enemy positions are what I see, one ping old. A wall he can shoot through still counts as cover. In the open and on gaps wider than one choke cycle it does nothing. Not tested in the game.
- How to check in the next log: `SHOT AT ME` lines at speed 300-800, the share of `hit me`, against the 50% of this round.

## Sixteenth round (2026-11-14): false "standing" records, menu

Session 15:19 (the fourteenth round's build), only `reed`: I hit 17 of 211 shots (8%, one head hit in 167 head-aim shots), he hit 67 of 255 (26%, down from 34%; 14% when I was over 800 u/s).

| Finding | Data |
|---|---|
| Shots at "standing, fresh" records with an old simulation time never hit | `moved 0 units, fresh record`: tick delta 0 and above 1 hit of 95, below 0 11 of 101. A target really updating every tick always shows tick delta -9..-6 |
| He was not standing | Between such shots the distance to him changes by hundreds of units, and the real updates in between show 12-13 units per tick |
| So the update check was fooled | His simulation time also changes on updates that bring no new position while he chokes. `Post_Data_Update` took those as a new record: distance 0, choke 0, usable. The real update (over 64 units, not usable) was overwritten a tick later, which is also why `Extrapolate` almost never ran |

- **`Post_Data_Update.hpp` rewritten**: an update is measured against the last one accepted here (own copy of his position and time), not against the entity's "previous" fields. An update with the same position is ignored while he moved within the last 0.3 s (longer than any choke cycle); only after that is he taken as standing. Choke is counted on my clock between accepted updates.
- **`Copy_Command.hpp`**: the tick asked from the server is the simulation time of the last accepted update, not whatever the entity reads now.
- Effect to expect: a moving, choking enemy who breaks lag compensation is no longer shot at as a record at all, only by `Extrapolate`, which now gets his real distance, cycle and velocity for the first time. Fewer shots, and the per-angle resolver numbers stop being diluted by shots that could not hit.
- **`Menu.hpp`** (new): the settings as a panel in the game, Home to open. Keyboard only (Up / Down row, Left / Right value, Page Up / Page Down page, Enter for actions): the game keeps the mouse and the calls that free the cursor are not known for this build. Drawn from the crosshair hook, so only while alive with a weapon. Pages: Aim, Anti-aim, Visuals, Movement, Settings. Player chams, wall opacity and wall tint (five presets) are on the Visuals page; they were console-only before (`Player_Chams`, `Wall_Alpha`, `Wall_Tint`).
- A value changed in the menu takes effect at once; the text the console shows for that variable is only updated when it fits the variable's buffer.
- Not tested in the game.

## Seventeenth round (2026-11-14): White Magic, HUD

- **Renamed to White Magic.** The build is now `Release/Whitemagic.cpl` (`TargetName` in `Segregation.vcxproj`; the project file keeps its name), the log is `Whitemagic_Log.txt` (the old `Segregation_Log.txt` is left as it is), and the name in the menu, the console window title and the disconnect reason changed with it.
- **`Hud`** (new, default 1), `Menu.hpp`: a watermark in the top right corner (name, frames per second, latency, tick rate) and a "Resolver & Telemetry" panel on the left: enemies being sent to me, the choke of my last packet, aimbot shots with hit rate and unregistered count (since the last `Reset_Statistics`), the last shot's result, and the resolver angle for the last target. Drawn while alive, like the ESP.
- The menu key is Home.
- From the friend's screenshot, not done: third-person camera, chams on my own model, the keybinds list, weapon name and flags on the ESP, night mode. Each needs game addresses that are not in this code yet.
- Not tested in the game.

## Eighteenth round (2026-11-14): fixes from the third code read

Baseline committed first (`0d9aa3f`, branch `whitemagic`), so this round is its own diff.

- **Simulation time offset**, `Post_Data_Update.hpp` (found in the "Seg legend GPT" copy, checked here): the hook gets the networkable (player + 8; index +72 and origin +660 prove it), so the simulation time is +96 and the old one +100. The original code read +104 / +108, which is player +112 / +116. Since the sixteenth round that value was the tick asked from the server: the GPT copy's log at 18:25, still on this code, shows `first record tick delta 200821` and 0 valid records.
- **`Wait_For_Impact`** (new, default 1 = unchanged), `Copy_Command.hpp`, `Statistics.hpp`: after a shot nothing fired until its `bullet_impact` came back or 0.5 s passed, about 5 shots per second at 200 ms ping, which is probably the cap the ninth round put down to enemy fake lag. 0 fires at the weapon's rate; shots whose results overlap are logged `UNKNOWN` and left out of every counter and of `Bruteforce_Adaptive`. A hit can still roll the bruteforce back to a later shot's angle in that mode.
- **Menu keys**, `Menu.hpp`: the game window's procedure is wrapped, and while the menu is open (and drawn in the last 200 ms) the key-down of Home, the arrows, Page Up / Down and Enter don't reach the game. Before, the arrows also moved and turned the player.
- **World materials after a map change**, `Precache.hpp`: a map change on the same server doesn't disconnect, so the list wasn't cleared, and the engine frees the old map's materials. Each one is now checked before use (same vtable, still "World textures", under `__try`), like the player materials.
- **Bruteforce rollback**, `Copy_Command.hpp`: an unregistered shot now restores only `Memory_Tolerance`, `Tolerance`, `Shots_Fired` and `Memorized_Y`, instead of the whole struct with 18 fields copied back by hand. Same result, and new fields need nothing there.
- **`Bruteforce_Adaptive` after a miss**, `Bruteforce.hpp`, `Statistics.hpp`: the next angle is picked at shot time, before the result, so it always left the current angle out. Once a miss is on record the angle is picked again from all angles, the missed one included, so a clearly best angle gets the next shot.
- **Body aim without autowall**, `Copy_Command.hpp`: accepts chest to legs (groups 2-7), like the autowall path; before only chest and stomach.
- **`Compute_Flat_Offset`**, `Post_Network_Data_Received.hpp` (original code): read `Fields[Size]`, one past the end of each table.
- **README**: `Whitemagic.cpl` and `Whitemagic_Log.txt`, and the `Wait_For_Impact` row.
- Built (Release / Win32, no warnings). Not tested in the game. Older builds were removed from `Release/` at your request; `0d9aa3f` rebuilds the round-17 version.

## Nineteenth round (2026-11-14): first log after the offset fix, mouse in the menu

Session 20:17 (the eighteenth round's build), `sexregation` and `reed`: 251 of my shots, 53 hits (21%), 13 head hits; 353 enemy shots at me, 92 hits (26%); 37 deaths, all headshots.

| Finding | Data | Action |
|---|---|---|
| The simulation time fix works | Tick deltas are -10 to 2 again (were around 200,000 with no valid records) | None |
| `Extrapolate` works now | 24 of 111 hit (22%); it was 0 of 6 | None |
| Records right after a short update of a fast, choking enemy never hit | Record shots by his last update: standing 11 of 33, slow 10 of 27, fast with choke 3+ 6 of 16, fast with choke 0-2 **2 of 51** | `Will_Break` |
| Resolver angles show no winner | Head hits by angle: -90 4, 0 3, 135 2, 90 1, 45 1, of 122 head-aim shots | None: most misses are position, not angle (body aim hit 32 of 129) |
| I get hit in the air, and die to the head | 87 of 98 hits on me were in the air; hit rate on me: lagcomp broken 21%, intact 41% | None found in this log |

- **`Will_Break`**, `Post_Data_Update.hpp`, `Copy_Command.hpp`, `Priority.hpp`: an update of up to 3 ticks from an enemy who broke lag compensation within the last second, and who is fast enough to break it again within one of his cycles, is no longer shot at as a record (fresh or stale). He sends two commands in a row when he shoots, then chokes until he is 64 units away; the server won't move him back across that jump, and it comes long before a 200 ms shot arrives. Such a target goes to `Extrapolate`, which uses the cycle of his last break for the lead.
- **Mouse in the menu**, `Menu.hpp`, `Paint_Traverse.hpp` (new), `Extended_Interface.hpp`: both pieces come from the "Seg legend GPT" copy, where they ran.
  - The menu and HUD are drawn from the global VGUI paint hook (`MatSystemTopPanel`), so the menu also opens in the main menu and while dead. If the hook fails, the console says so and the crosshair hook draws them as before.
  - Opening sends `cl_mouseenable 0` (engine `ClientCmd`), closing `cl_mouseenable 1`: the cursor is free and the view stays still. The menu draws its own cursor.
  - Click a page or a row (switch, action, next tint), drag a slider, click the left / right half of a value box for one step, `x` closes. Clicks and the wheel don't reach the game while it is open. The keyboard still works.
- Built (Release / Win32, no warnings). Not tested in the game.

## Twentieth round (2026-11-14): head or body per enemy, Extrapolate off

Session 20:40, only `sexregation`: 166 of my shots, 30 hits (18%), 9 head hits; 204 of his shots at me, 52 hits; 24 deaths, all headshots. Tables below use both sessions against him (20:17 and 20:40).

| Finding | Data | Action |
|---|---|---|
| Body aim beats head aim against him | At records: head aim 187 shots, 14.1 health per shot (16 kills); body aim 21 shots, 13 hits (62%), 23.8 per shot. Against the AresWare players (ninth round) it was the other way round | `Body_Aim 3` (default) |
| Extrapolated shots barely pay | 142 shots, 22% hit, 5.7 per shot, no kills; and every shot ends my own choke cycle early | `Extrapolate` default 0 |
| My anti-aim state makes no difference to him | His hit rate: -90 down 25%, -90 up 27%, 90 down 24%, 90 up 23%; about half of his hits are head hits in every state | None in code |
| My speed does | His hit rate: under 300 u/s with 15+ choked and lagcomp intact 58% (11 of 19); standing 36%; 300-800 u/s 30%; over 800 u/s 15%, and 8% when the packet was short and broke lagcomp | None in code: under about 305 u/s, 21 ticks can't reach 64 units. Keep the speed up (`Auto_Bhop`) |
| No resolver angle stands out | Head hits per head-aim shot: -90 7 of 50, 45 6 of 39, 0 3 of 34, 135 2 of 32, 90 1 of 32 | None |

- **`Body_Aim 3`**, `Copy_Command.hpp`, `Statistics.hpp`, `Priority.hpp`: per enemy, registered shots at records are counted head-aim and body-aim apart, with the health they took (capped at what he had left). The next shot goes where more was taken per shot. Priors worth 2 shots (head 20, body 15) so the head is tried first and early misses don't decide it; old results are halved past 30 shots, which also lets the side not in use drift back towards its prior and get tried again. `Body_Aim_Lethal` still overrides. 0-2 work as before.
- **`Extrapolate`** default 1 → 0. Still in the menu.
- Several of the unregistered shots were fired in the tick I died (`KILLED BY` right after), so the server never ran them.
- Built (Release / Win32, no warnings). Not tested in the game.

## Twenty-first round (2026-11-14): the friends' server only counts headshots

Session 20:59 (the twentieth round's build): 387 of my shots, 261 hits (67%), **0 kills**; 16 deaths, all headshots. `Body_Aim 3` had moved to the body, which hit 73% and did nothing.

| Finding | Data |
|---|---|
| Body damage never kills on this server | 6810 body damage into `sexregation` in this session, no kill; all 19 of my kills in the log were head hits; 77 of 77 of my deaths since 20:17 were headshots; I took up to 501 body damage in one life |
| So the twentieth round's `Body_Aim 3` was wrong here | It compared health taken per shot, and body hits "took" health that the server gave back |
| Head hits on me depend on speed and lag compensation, not the angle | Head hits per enemy shot at me: standing 18.5%, under 300 u/s 22%, 300-800 u/s 12.7%, over 800 u/s **3.3%**; lagcomp intact 23.2%, broken **4.6%**. By state: 90 up 5.4%, 90 down 8.4%, -90 up 9.1%, -90 down 10.3% (15-26 head hits each, not enough to pick one) |
| `Auto_Bhop` was never on | `auto bhop 0%` on all 80 `PERF` lines |

- **`Headshot_Only`** (new, default 2), `Event_Processor.hpp`, `Copy_Command.hpp`, `Priority.hpp`, `Write_Events.hpp`, `Menu.hpp`: 0 off, 1 on, 2 on once detected. Detection: any player taking more than 250 body damage (`dmg_health` of non-head `player_hurt`) in one life; reset on spawn per player and on connect overall; logged as `HEADSHOT ONLY -> detected`. While active: the aim point is always the head (`Body_Aim` and `Body_Aim_Lethal` ignored), `Hitscan` only tries the head points (no body fallback: the target is skipped), and `Extrapolate` doesn't run (it aims at the pelvis). The HUD shows `headshot only` or `body counts`.
- Built (Release / Win32, no warnings). Not tested in the game.

## Twenty-second round (2026-11-14): anti-aim gaps, lag records, safe point, faster fire

From a full read of the aimbot and anti-aim. New game offsets were read from `client.dll` (v34) with `llvm-objdump`:
in `SetupBones` (0x240382E0) the renderable's `+0x4A8` is the readable-bones mask (cleared means the bones are built
again), `+0x494` the frame's bone counter, `+0x66C` / `+0x678` the cached bones and their count. The resolver's
torso-rotation function (0x2400A6E0) writes the render yaw at animation state `+0x40` and passes the body yaw to
0x2400A8D0, the same two writes `Compute_Torso_Rotation.hpp` already makes.

**Anti-aim** (`Anti_Aim.hpp`, new; `Copy_Command.hpp`)
- **`Anti_Aim_Always`** (default 1): with no enemy sent to me, the anti-aim used to switch off and send my real angles.
  An enemy entering my PVS saw them until my anti-aim reached the server (one ping plus a choke cycle). Now it faces
  away from the last enemy seen (for 10 s), or from my view.
- **`Anti_Aim_Multi`** (default 1): faces away from the weighted average direction of all enemies. One who can see my
  head (world trace) counts 4 times one who can't, and the threat 3 times. When they stand on opposite sides, the
  strongest one decides alone.
- **`Freestanding`** (default 1): traces from the strongest enemy's eyes to points 20 units left and right of my head.
  If exactly one is behind a wall, the head is turned there (`Angle_Y` becomes ±90, mirrored for pitch up). The side
  holds for 0.3 s. Logged as `freestanding left/right` on `SHOT AT ME` / `HURT BY` lines.
  It grades itself on head hits per enemy shot at me, with a side held against without one (40 shots of each). If the
  side gets hit 1.3 times as often, it swaps the sides (in case the head leans the other way than assumed). If that is
  no better, it turns off. Logged as `FREESTANDING -> ...`.
- **Knife, grenades, C4, +use:** the original code cleared attack and attack 2 whenever the aimbot didn't fire, and its
  fire path skips weapons with no clip, so none of these could be used. Their buttons now go through. The anti-aim
  keeps the view angles while they are pressed and for 0.35 s after (a grenade leaves 0.1 s after release, along the
  eyes), and while +use is held.

**Aimbot** (`Lag_Records.hpp`, new; `Autowall.hpp`, `Copy_Command.hpp`, `Post_Data_Update.hpp`, `Priority.hpp`, `Event_Processor.hpp`)
- **Lag records:** every accepted update of an enemy is stored on the next command (up to 12 per player). Each holds his
  hitboxes in world space for every `Bruteforce_Angles` angle (up to 8): feet yaw set, bone mask cleared,
  `SetupBones`. Afterwards the resolver's own angle is put back.
- **`Backtrack`** (default 1): older records can be shot. A record is usable inside the same ±200 ms window as before,
  and only if no newer update moved him over 64 units (the server's lag compensation gives up at such a step). A
  target whose newest update is `Will_Break` stays unusable, as before.
- **`Safe_Point`** (default 1): head points on the resolver's head box (the `Aim_Height` point, center, 6 faces,
  8 corners). A point counts only if the ray reaches the head first for that angle. Mode 1 prefers the point that also
  hits the head for the most other angles, weighted by each angle's head-hit rate on him. Mode 2 shoots the head only
  at a point that is right for every angle. Mode 0 takes the points in order.
- **Hit test:** done by my own ray-vs-box math (`Lag_Records_Ray_Box`, tested offline: 200,000 random rotated boxes,
  0 failures). Walls are checked by `Autowall_Damage` with a stop distance and a trace filter that passes through all
  players, since the game's trace only knows where the target is now. After spread compensation, the real bullet
  direction is checked again.
- **Self-check:** on his newest update, each record shot is also traced with the game's own trace.
  `Get_Statistics` prints `hitbox check against the game's trace: N of M agree`. After 30 checks, below 80% the record
  path turns itself off for the session (logged `LAG RECORDS -> off by itself`), and the aimbot uses only the old path.
- **`Resolver_No_Choke`** (default 1): 8 updates in a row moving with nothing choked means no desync is possible (the
  server's feet follow his eyes), so angle 0 is used without moving the bruteforce.
- **`Resolver_On_Shot`** (default 1): the update that came with his `weapon_fire` (his eyes are his aim, the pitch is
  real) is preferred.
- When the record scan finds nothing, the old path runs as before on his newest update, including body aim, lethal
  body and the body hitscan. `Safe_Point 2` lets that path shoot the body only.

**Fire rate** (`Statistics.hpp`, `Event_Processor.hpp`)
- **`Wait_For_Impact`** default 1 → 0. Shots waiting for a result now sit in a queue (up to 8), and each event goes to
  the shot whose fire time plus the measured event delay fits it best. A shot with no events is unregistered, as
  before. A head hit sends the resolver back to the angle of the shot that hit, not the last shot's.
  `UNKNOWN` is now only used next to manual shots.

**Log:** `MY SHOT` lines from the record scan end with `lag record N back (he fired in it), safe point C/T`.
`Get_Statistics` has a "Lag records" block: head hit rate on the newest update, older updates, and updates he fired
in; partial against full safe points; the no-choke resolver; and the hitbox self-check.

**Menu:** Aim page: Backtrack, Safe point, both resolver hints. Anti-aim page: the three anti-aim switches. The panel
grows to fit the longest page.

**Not shooting at fast enemies** (log 22:14, the first build of this round): reed bhopped at 600-1300 u/s and broke
lag compensation on almost every update (59-62 units per update, choke 6-8). `Will_Break` (round 19) correctly makes
such a target unusable at a record, and the only way left to shoot him, `Extrapolate`, had been off since round 20.
The result was 2 shots in 30 s. This is not new in this round: any fast, choking enemy had the same gap.
- **`Extrapolate`** default 0 → 1 (`Copy_Command.hpp`). On a headshot-only server it now leads the head's center
  instead of the pelvis; before, it didn't run there at all.
- It grades itself (`Statistics.hpp`): after 40 registered extrapolated shots, if under 1 in 10 did damage (head damage
  when the head was led), it turns off for the session, logged `EXTRAPOLATE -> off by itself`.

**Anti-aim that learns back** (`Anti_Bruteforce.hpp`, `Anti_Aim.hpp`, `Statistics.hpp`). What the whole log says about
head hits per enemy shot at me:

| | head hits per shot |
|---|---|
| lag compensation intact (any speed) | 20-25% |
| lag compensation broken | 3-11% |
| best anti-aim state (90, pitch up) | 6.0% |
| worst anti-aim state (-90, pitch down) | 9.7% |

Breaking lag compensation protects 4-6 times more than any angle (over about 305 u/s in the air with 21 choked
ticks; on the ground the 250 u/s cap can't reach 64 units). Between the angle states the gap is small, but the
friends' resolvers learn.
- **`Anti_Aim_Learn`** (new, default 1): each state counts the shots each enemy fired at me and his head hits. The next
  state is drawn by Thompson sampling: the lowest head-hit rate drawn around each state's numbers, using the enemy
  the anti-aim faces, with everyone's numbers as the prior. One draw in four is plain random. Counts are halved past
  60 shots per enemy (300 overall). The numbers start from the log above, worth 30 shots per state.
- **Booked on the right state:** a hit is credited to the state I had on the server when he fired. That is one
  measured round trip plus half my last choke before the event arrived. At 200 ms ping that is about one whole state
  earlier, so the old per-angle tables were partly booked on the wrong state.
- `Get_Statistics` prints the learned numbers per state.

**Crosshair** (`Draw_Crosshair.hpp`): the rotating symbol is gone, with its six `Uber_Alles_*` variables and README
rows. In its place: four 7-pixel arms with a 4-pixel gap and a center dot, off-white with a 1-pixel dark outline. On each
shot it flashes the menu's blue and the gap opens by 5 pixels, settling over 0.2 s (`Crosshair_Shot_Time`, set in
`Copy_Command.hpp`).

**Inject and play:** every new switch is on by default, and the unproven parts (record math, freestanding, extrapolation)
check themselves and switch off on their own. Nothing has to be set.

Built (Release / Win32, no warnings). Not tested in the game. Things to check first in the next log:
1. The hitbox self-check share. It should be close to all.
2. `freestanding` rows against the rest in the hurt and head-share numbers.
3. Head hit rate by record kind.

### Twenty-third round — anti-aim

From `Release/Whitemagic_Log.txt` (whole log: 1,715 enemy shots at me, 150 head hits; sessions from 23:01 on: 445
shots, 42 head hits), the SDK's `ConvergeAngles` / `ComputePoseParam_BodyYaw` (base_playeranimstate.cpp) and
`BacktrackPlayer` (player_lagcompensation.cpp: the 64-unit check is the full 3D distance, as the send rule has it).

| Finding | Data (head hits per enemy shot at me) |
|---|---|
| Lag compensation still matters most | intact 19.4% (84 of 433), broken 5.1% (66 of 1,282) |
| The four states are the same | 90 down 8.4%, 90 up 7.6%, -90 down 9.6%, -90 up 9.7% |
| **The desync side almost never changed on the server** | `ConvergeAngles` turns the short way: feet at -90 with a choked yaw of +150 are 240 away, normalized -120, so they go the long way round and each sent command snaps them back to -90. A side change took 10 or more choked commands (simulated, `tests/anti_aim_desync.cpp`). BOOST chokes 3-9: since 23:01, 435 of 445 shots at me came with under 10 choked |
| Standing with 3 choked | 8 of 33 (24%), against 7 of 103 (7%) standing with 4 or more (lagcomp intact in both) |
| The friends' cheats learn me | per enemy and session: his first 40 shots at me 5.8%, shots 40-79 7.8%, 80-119 9.6%, 120-159 13.6%, 160+ 11.0% (reed 5.6% then 10-16.5%). By my life in the session: lives 1-9 5.4-6.9%, lives 10+ 12-16%. A side that never moves is easy to learn |
| Freestanding didn't help | while it held a side 13 of 119 (10.9%), without 29 of 326 (8.9%), same sessions. Its swap at 23:45:56 was about 5 head hits against 1 |

- **Desync side change** (`Anti_Bruteforce.hpp`, `Desync_Choked_Offset`; `Copy_Command.hpp` anti-aim block): the
  first three choked commands of each packet group go to +75, +150, +200 (mirrored for the other side), then +150 as
  before. That leads the feet through the eyes to the wanted side from wherever they are. Simulated with the SDK's
  code: from any start, 3 choked land exactly on ±90, 2 on the right side (52.8 or more); 100,000 random groups of 3-9
  with the eyes turning up to 100 deg/s and jumping 90 or 180 between groups all land. Already on the side,
  1 choked keeps 80.4 (was 90).
- **Fakelag** (`Boost_Combat_Policy.hpp` `Choke_Target`, `Copy_Command.hpp` fakelag block): no group is shorter than
  4 commands. Standing / slow / unreachable break: 4-7 commands (was 3 standing, 6 otherwise). Against fakelag
  predictors each group draws its own length: 0-3 extra commands in the short window and 0-2 commands of waiting after
  the 64-unit break (the distance only grows, so it stays broken; the cap still sends). The lengths are no longer a
  fixed function of my speed.
- **State picker** (`Anti_Aim_Pick_State`): one draw in three is plain random (was one in ten), so no state is picked
  more than about 3 times in 4. The seeds are now 8.7% for every state (the old per-state seeds were booked on sides
  the server mostly never had).
- **Booking** (`Anti_Aim_Learn`): a shot and a head hit are split over the states I had during
  [Time - 0.15 s, Time + 0.03 s] by how long each lasted in it (his lag compensation reaches back about 0.15 s), not all
  given to the state at Time.
- **New life:** the first command after a gap of over 1 s (dead) draws a new state at once.
- **`Freestanding`** default 1 → 0 (`Extended_Interface.hpp`). Still in the menu.
- Unchanged on purpose: `Angle_X 180` with `Fake_Pitch 1` (up and down hit the same, 8.6% and 9.0%, and the pitch is
  hidden by the 11-bit network value), `Angle_Y 180`, `Anti_Bruteforce_Angles "90, -90"` (the enemy receives my eye
  yaw, so his resolver works relative to it: the only hidden parts are the desync side and the pitch, and 90 is the
  most the server allows; ±50 was worse in round 9), `Anti_Bruteforce 3`, `Anti_Bruteforce_Interval 0.5` (the BOOST
  hold, about 0.6 s at 200 ms, is longer anyway), `Micro_Move 40`.
- Tests: `tests/anti_aim_desync.cpp` (new, 7 checks), `tests/boost_combat_policy.cpp` (22 checks). Built (Release /
  Win32, no warnings). Not tested in the game. Check first in the next log: head hits per shot over an enemy's first
  40 against his 120+ (it should stay flat), and standing with lagcomp intact.
- The `my anti-aim angle` on `SHOT AT ME` / `HURT BY` lines is the state when the event arrived (about a round trip
  after he fired), so per-state rows in the log stay rough. (Fixed in the firing part below: they now show the state
  when he fired.)

### Twenty-third round — firing

Since `Wait_For_Impact` went to 0, 27-34% of my shots were logged `UNREGISTERED` (3-12% before). The log says that
was mostly my bookkeeping, not the server:

| Finding | Data |
|---|---|
| I never fired faster than the weapon | at most 10 `MY SHOT` lines in any second (AK: 0.1 s cycle) |
| Unregistered shots come right after a registered one, almost never in a row | 23:51: 6 of 96 after another unregistered shot, 90 of 223 after a registered one. Real drops would not care what came before |
| Two bullets were booked as one shot | AK single hits are 26/27 (limbs), 31-34, 106-111 (head). 23:42 and 23:51 have 52, 53, 54, 59, 60, 61, 129, 139: two bullets' events in one frame all went to the oldest shot. 5 of the 7 such hits in 23:51 are followed by an "unregistered" shot |
| The cause | Events were given to the oldest shot unless their arrival time fitted the next shot's fire time better, and every event of a frame went to one shot. With shots 100 ms apart and more choke and jitter than that, that misses often |
| Firing didn't stop at 23:47-23:50 because of Extrapolate | Shots went on at 16-21 a minute for 4 minutes after `EXTRAPOLATE -> off by itself` (23:42:37). At 23:47-23:50 frames took 60-118 ms for minutes (86 `SPIKE` lines, `Move` up to 42 ms), and I died 8 times. The 23:51 cooldowns (`Prediction_Recovery`) always came back after 2 s; the gaps in 23:51 are times with no fight |

- **Events go to the shot whose ray they lie on** (`Statistics.hpp`, `Event_Processor.hpp`; `Copy_Command.hpp` saves
  each shot's eye and bullet direction with `Statistics_Set_Shot_Ray`). An impact goes to the oldest shot still open in
  this frame with the point within 32 units (plus 3% of the distance) of its ray; a nearer impact on the same ray is the
  next bullet. A hurt goes to the shot whose impact came just before it, a death to the shot whose hurt did. Impacts on
  no shot's ray are left alone; if most impacts are like that, the matching turns off by itself (`SHOT EVENTS`).
- **Unregistered only when it is certain:** a later shot's events have come (the server runs my commands in order), or
  the shot is overdue: measured delay plus 4 average deviations (at least 0.15 s), 0.4-1 s. The "fits the next shot
  better" rule is gone. A head hit sends the resolver back to the angle of the shot it was credited to.
- **Fire gate on the server's clock** (`Statistics_Fire_Ready`, `Statistics_Fire_Clock_Update`): the next-attack times
  are compared with my tickbase (`m_nTickBase` +0xE08) times the interval, which is what the server uses, not curtime.
  A command built in the same frame as the one before gets one tick more. No shot goes out until prediction has run my
  last one (the weapon still shows the old next-attack time, as in multi-command frames); at most 0.5 s. If the tickbase
  is over 2 s from curtime the gate uses curtime (`FIRE CLOCK` line). The offset is logged after 1000 commands.
- **Self-correcting margin** (`Statistics_Fire_Learn`): shots fired on the first allowed tick against shots fired 5+
  ticks after the weapon was ready. If the first go unregistered clearly more often (1.5 times plus 8 points, 30 + 15
  shots), the gate waits one tick more (up to 3); if they are no worse, one tick less. Logged `FIRE GATE`.
- **Extrapolate cooldowns:** unchanged (2 s per enemy, retried). The "retry" line is now written also when a late
  result ends the cooldown.
- **Anti-aim notes from the other agent:** `SHOT AT ME` / `HURT BY` / `KILLED BY` and the per-angle table now use the
  state I had when he fired (`Anti_Aim_State_At(Statistics_Anti_Aim_Lag())`). `Freestanding` can only swap or turn off
  if the gap is also over 2.5 standard errors. The `HEADSHOT ONLY` line no longer says Extrapolate is off (it leads the head).
- `Get_Statistics` prints a fire gate line: clock, offset, margin, held commands, event delay, unmatched impacts.
- Built (Release / Win32, no warnings). Not tested in the game. Check first in the next log: the unregistered share
  (it should be near the old 3-12%), the `FIRE CLOCK` offset, and whether any `FIRE GATE` margin change shows up.

### Twenty-third round — resolver and prediction

Sessions 23:01, 23:42 and 23:51 (BOOST build): 475 of my shots, 343 registered, 33 head hits (9.6%). Mostly `reed`
bhopping at 600-1300 u/s with choke 20-22 (cycle 210-230 ms), at 200 ms ping.

| Finding | Data (registered shots, head hits) |
|---|---|
| Extrapolated shots barely hit the head | 4 of 175 (2.3%); 36 hit anything |
| The continuous lead is wrong between his packets | By lead / his cycle (lagcomp broken): about 1.0: 1 of 73; 1.5: **0 of 37**; 1.25 and 1.75: 2 of 21. The server runs his choked commands only when his packet arrives, so he moves in jumps of one cycle; a lead of 1.5 cycles aims between two of his positions ~140 units apart |
| Records of fast enemies don't hit | Moving 4+ units per tick: **1 of 44** (choke 0-2: 1 of 37, choke 3+: 0 of 7); whole log 6 of 465. Slower: 28 of 124 (choke 3+ 25.6%). Typical miss: `his choke 1, moved 13 units` (650 u/s) from reed, whose cycles are 21 ticks: his next packet breaks lag compensation before my shot arrives, but `Will_Break` only looked at 1-3 tick updates within 1 s of a break |
| Older records only miss | 1 back: 2 of 29; newest: 19 of 92. 1-back with `safe point 4/5`: 0 of 20 (all fast targets) |
| Coverage count didn't separate | Newest record by angles covered: 1: 21%, 2: 17%, 3: 25%, 4: 33%, 5: 0 of 3 |
| Resolver angles | Records, head-aim: 0 25%, 90 21%, 135 15%, 45 11%, -90 8%. Choke 10+: 0, 45, 90 hit 38-43%; choke 0-2 all 0-16% (mostly the fast-target misses above). Not enough to change the list |

**Prediction** (`Copy_Command.hpp` Extrapolate block, `Boost_Combat_Policy.hpp`, `Post_Data_Update.hpp`, `Priority.hpp`)
- **Packet phase:** the lead is a whole number of his cycles: 0 (my shot runs before his next packet: he is exactly at
  his update's origin) or N. `Packet_Phase` gives the most likely N and its probability from his measured cycle (mean
  and deviation of his choked updates), my round trip and the update's age, knowing his next update hasn't arrived
  yet. Checked against a Monte Carlo of the server timing (30 cases, 0 mismatches, worst probability error 0.008).
- **Wait for a clear moment:** below 55% sure, or if a moment 15 points surer comes within the next 8 ticks, the shot
  waits. For a regular 220 ms cycle, 19 of 22 phases are shootable; only the ~30 ms around his packet are skipped.
- **Path:** from his update's origin (his exact server position), not the interpolated pelvis. Velocity at the end of
  his cycle (heading half a cycle on, half a cycle of gravity, capped at the jump impulse). A strafer's arc: the turn
  between his last two update velocities, only when his last two turns agree, at most what air acceleration allows
  (asin(30 / speed) per tick: 132 deg/s at 1300 u/s). Simulated per tick and traced every 4 ticks: landing at over
  300 u/s jumps again (bhop), slower stays on the ground, a wall makes him slide. Before, any path touching the world
  was skipped.
- **`Will_Break`** (`Post_Data_Update.hpp`): any update, not only 1-3 ticks, is checked against his longest cycle of the
  last 2 s (and his last break within 1 s): distance per tick x that cycle over 64 units. Such targets go to
  Extrapolate instead of a record shot.
- Log: a `PREDICT` line after each extrapolated shot (his cycle and deviation, when my shot lands after his update,
  cycles ahead and how sure, speed, turn, lands / slides). `EXTRAPOLATED N ms` is now the lead in whole cycles (0 ms =
  shot at his update's position).

**Resolver** (`Lag_Records.hpp`, `Boost_Combat_Policy.hpp`)
- **Safe point weighting:** each resolver angle that reaches the head counts with its belief weight (his head-hit rate
  for that angle in his choke context, `Resolver_Mean`, no exploration bonus), times how many of 5 rays (the ray and 4
  parallel ones 1.5 units around it) enter that angle's head box. Points in the middle of the overlap win over corners
  that just touch every box. The main point's preference is now a tie breaker; the newest update still wins
  (`Record_Score_Weighted`). The log's `safe point C/T` count is unchanged.
- **`Resolver_No_Choke`:** needs 13 sent commands in a row at 100 tick instead of 8: the server's feet come back from 90
  degrees at 7.2 per command down to 45, then only 16% of the rest per command, so 8 still left about 33 degrees.
- Not changed, and why: 135 is not a feet yaw the server can have (it caps at 90 from the eyes), but it hit 28% in
  round 9 and 15% now (its head box lands near 90's). The list is a setting; left as it is.
- Tests: `tests/resolver_prediction.cpp` (new, 30 checks), `tests/boost_combat_policy.cpp` (22), `tests/anti_aim_desync.cpp`
  (7): all pass. Built (Release / Win32, no warnings). Not tested in the game. Check first in the next log: head hits of
  extrapolated shots by `PREDICT` cycles ahead (0 should be like a standing target) and by how sure; record shots at
  fast targets should be gone.

### Twenty-third round — performance

From the 645 `PERF` and 1,525 `SPIKE` lines of the whole log:

| Finding | Data |
|---|---|
| The slow sessions are the game in the background, not the cheat | 23:01 (avg 49 fps): 23:09-23:42 ran at 11-13 fps for 33 minutes, standing still (`avg speed 2`, only `Micro_Move`), no ESP drawn, nothing else in the log. 23:47-23:48 the same at 10-15 fps, standing, killed 8 times. Spike frames are whole multiples of the 15.6 ms Windows timer: 1,052 of 1,525 at 76-80 ms (5 ticks of it), 187 at 92-96 ms (6), 58 at 62-64 ms (4). That is a thread waiting on the timer (Windows throttling a window that isn't in front); the cheat has no `Sleep` on the game thread |
| The cheat's share of a spike frame | `Move` + `Copy_Command` + ESP = 5-14% of the frame, per session, in the `SPIKE` lines |
| What costs what in normal play (over 40 fps) | `Move` 15-25% of the time (1-2.5 ms a tick, 100 ticks a second), `Copy_Command` 0.7-1.6%, ESP 0.1-1.2% |
| What `Move` is | Almost all game code: reading packets, prediction, and the game's update-all-animations twice. The original author appears to have taken the game's own per-frame prediction and animation calls out (`Entry_Point.cpp` NOPs at 0x2003EC70 and 0x24035AE2, not confirmed by disassembly) and runs them per tick here, so above 100 fps they run less often than the game would. Only the second animation pass (one tick of frame time) is extra |

- Not changed: the second animation pass, the prediction call and the fire events. They're part of the
  lag-compensation design, and nothing proves them redundant on a tick without a new packet: the zero-time pass still
  applies my new anti-aim angles and new poses, and prediction with no new packet only runs the new command anyway (the
  game's own `cl_pred_optimize`). Packets are already read only once a frame (`Read_Packets.hpp`).
- **`PERF PARTS` line** every 10 s (`Move.hpp`): average and worst ms for each part of `Move` (packets, prediction,
  animations, events, animations of one tick, chams), the original `CL_Move` (command and send), the HUD and menu
  paint (not in any `PERF` section before), ticks per frame, and how often the game window was in front.
- **`SLOW MOVE` line** (`Move.hpp`) when one tick's `Move` takes over 10 ms (at most one a second): which part, the last
  frame's time, and whether the game window was in front. The next log shows where `Move`'s 42-102 ms ticks go.
- **Paint hook** (`Paint_Traverse.hpp`): the hook runs for every VGUI panel, a few hundred a frame, and read every
  panel's name. Now it only reads the remembered `MatSystemTopPanel`'s name (checked each frame), and searches again
  if that panel isn't painted for 2 frames.
- Built (Release / Win32). Not tested in the game. Check first in the next log: the `PERF PARTS` split, and `game
  window in front` in the slow windows (it should be near 0%).

### Twenty-third round — presets and a short menu

- `Menu.hpp`: the menu has three pages. **Presets** holds the preset picker (click the left or right half, or use
  Left / Right) and Auto bhop. **Visuals** has ESP, HUD, chams, wall opacity, tint and hit marker. **Settings** has
  sounds, the log and statistics. Every other setting still exists in the console.
- **`Preset`** (new, default 0), `Presets_Apply`: sets every value below back to Balanced, then applies the chosen
  preset's own values. The anti-aim is the same in all four.

| Setting | Balanced | Aggressive | Safe | Performance |
|---|---|---|---|---|
| `Autowall_Minimum_Damage` | 30 | 20 | 40 | 30 |
| `Hitscan_Point_Scale` | 0.7 | 0.8 | 0.6 | 0.7 |
| `Hitscan_Time_Limit` | 2 | 3 | 2 | 1 |
| `Safe_Point` | 1 | 1 | 2 | 1 |
| `Backtrack` | 1 | 1 | 1 | 0 |
| `Cover_Lag` | 1 | 0 | 1 | 1 |

### Twenty-fourth round: fixes from the code read, Pose_Break

**Fixes**
- **Enemy choke from his simulation time** (`Post_Data_Update.hpp`). Rounds 14 and 16 measured his ticks between updates on my clock because the simulation time "always showed choke 0" and "changed without a new position", but both were read from the wrong field (round 18 fixed the offset). My clock moves once per frame, so several snapshots in one frame gave `Ticks 1` and too high a velocity. Now the simulation-time step is used (1-32 ticks); the clock is only the fallback, and only the fallback keeps the 0.3 s "same position" guard. A `CHOKE SOURCE` line every 2000 enemy updates says how often each was used and how often they agreed.
- **Unregistered shots with `Wait_For_Impact 0`** (`Copy_Command.hpp`, `Statistics.hpp`): the old `Shot_Time` rollback only followed the last shot, so it now runs only with `Wait_For_Impact 1`. With 0, `Statistics_Finalize_Shot` puts the bruteforce back to the angle of each unregistered shot, if no later shot at him moved on from it and nothing is memorized.
- **`Headshot_Only` detection** (`Event_Processor.hpp`): only chest to legs (hitgroups 2-7) count as body damage. Hitgroup 0 (HE, falls, world) no longer does.
- **`AIM WAIT`**: only with an enemy in the list, every 10 s (was every 2 s, also with nobody around).
- **Mouse** (`Menu.hpp`, `Shutdown.hpp`): the menu closes (and sends `cl_mouseenable 1`) when the game window closes or loses focus and on disconnect / quit, so the config can't be saved with `cl_mouseenable 0`. On load, `cl_mouseenable 1` is sent once, to repair a config an older build left that way.
- **Anti-bruteforce flags** (`Anti_Bruteforce.hpp`): a pending flag of the other mode is cleared, so switching modes can't fire a stale switch.

**`Pose_Break`** (new, default 3; `Anti_Bruteforce.hpp`, `Copy_Command.hpp`, `Statistics.hpp`, menu Presets page)
- The engine's lag compensation (this version) restores a record's origin and angles. The angles' yaw is my feet yaw then, because the server's anim state sets abs yaw to `m_flCurrentFeetYaw`. It does **not** restore the pose parameters (LagRecord: flags, origin, angles, mins / maxs, simulation time). The hitboxes a backtracked shot is traced against are the record's feet plus my *current* `body_yaw`.
- So if my desync side changed after the record he shot at, the server's head is turned by twice the desync (180 degrees at +-90) around the spine, to the far side of the body. His resolver aims where the record's own pose had the head, and the server finds a back, a shoulder, an arm or nothing.
- Only shots at records (my lag compensation intact) are affected: 84 of the 150 head hits in the log, 19.4% of such shots.
- The side is drawn on the first choked command of every packet group (groups are 4+ commands, and the side change lands in 3: `tests/anti_aim_desync.cpp`). Whether it changed between his record and his shot depends on how many of my groups pass in his round trip, which isn't known. Mode 1 is random each group (50% for any lag), mode 2 alternating (100% at a lag of 1 group, 0% at 2), and mode 3 learns which is better: Thompson sampling on head hits per enemy shot at me with lagcomp intact, one arm per 10 s block, seeded at 19.4% over 10 shots.
- With it on, the side that `Anti_Bruteforce` / `Anti_Aim_Learn` picked is mirrored or not per group, so their per-angle numbers stop meaning much. The pitch state (`Fake_Pitch`) is still theirs.
- Log: `pose break random/alternating` on `SHOT AT ME` / `HURT BY` lines; `Get_Statistics` prints both arms.
- Built (Release / Win32, no warnings). **Not tested in the game.** It rests on reading the SDK (pose parameters not in `LagRecord`, abs yaw = feet yaw on the server). Check first in the next log: head hits per enemy shot at me with lagcomp intact, against 19.4%. If it isn't lower, set `Pose_Break 0`.
- Pose_Break moved to its own `Pose_Break.hpp` (included where it was, in `Anti_Bruteforce.hpp`) so `tests/pose_break.cpp` (new, 19 checks) runs the real code: mode 0 / Desync 0 untouched, mode 2 flips every group, mode 1 changes about 50%, only the sign changes, shots booked on the arm at fire time, fade keeps 150-300 shots and the rate, 10 s redraw. Simulated enemies (head 19.4% if my side is unchanged since his record, 3% if changed, the 3% a guess): mode 3 sits on the better arm 87-95% of the last 10 of 30 minutes at lag 1, 2 and 3 groups, and at 1 shot per 5 s needs about 5-10 minutes to find it. All five tests pass.

### Twenty-fifth round: Auto_Bhop path check along the real arc

What the log says: on all 24 `PERF` windows with Auto_Bhop on (2026-11-14 20:41 to 2026-11-15 08:21), braking was 0%, the preferred heading was blocked 30-50% of the time at about 1000 u/s, and speed fell from about 1000 to 230-450 u/s while still bhopping (22:39-22:40). That is hitting things.

Causes in the code:
- **Straight rays, curved flight.** Each heading was checked with straight rays, but at 1000 u/s the strafer turns at about 170 degrees per second, so a heading 40 degrees off is reached along an arc, and the arc is what hit the wall.
- **Braking never happened.** It only braked when all 18 headings were blocked in a straight line, and some straight line was almost always free.
- **Thin rays.** 6 rays 15 units apart let poles and railings through, nothing between 64 and 72 units high was checked, and players (`CONTENTS_MONSTER`) counted as walls, so in chase mode the enemy blocked the way to himself.

Changes:
- `Auto_Bhop_Path.hpp` (new, no engine addresses): every heading is checked along the arc the strafer will fly, from my velocity, turning towards the heading at the turn rate (a / v per tick), in 6 segments, with a 32 x 32 box from 20 to 80 units above the floor. At each segment's end the floor is found again (from a jump's height or a 45 degree rise over the segment, whichever is higher), and the box is swept from floor to floor, so stairs and ramps are slopes, not walls. A blocked segment is tried 24 units higher (crates a jump gets over). No floor within 256 units below ends the path at the last point that had one (`Auto_Bhop_Avoid_Ledges`). Going back to the preferred heading after turning away takes 3 free commands in a row, so one free command doesn't pull me back into what I just avoided. The heading choice and scoring are as before.
- `Auto_Bhop.hpp`: the box trace. The engine's ray setup only makes lines, so the box ray is built in the 2007 SDK `Ray_t` layout, which is checked once against a line the engine sets up (console: `Auto_Bhop path check -> player box`). If the layout differs, each box is traced as 10 lines (`-> lines`). The mask is `MASK_PLAYERSOLID` without `CONTENTS_MONSTER`. The stuck escape uses the same check, straight.
- Braking is unchanged in `Copy_Command.hpp`, but it now gets the real room along the arc, so it can trigger.

Test, `tests/auto_bhop_path.cpp` (new, 13 checks): a bhopper on made-up maps with the game's air physics and the strafer from `Copy_Command.hpp`, roam mode, 100 tick. Thin pole: the old check sees 600 units free, the new one 284. Also checked: crates are climbed, stairs are followed, drops stop the path, and turning into a wall is blocked. Over 8 maps per style, 60 s each:

| sv_airaccelerate, map | wall hits/min old → new | avg speed old → new | braking old → new |
|---|---|---|---|
| 10, open | 51.6 → 11.5 | 690 → 832 | 0% → 1.5% |
| 10, cluttered | 158.6 → 7.2 | 390 → 617 | 0% → 1.8% |
| 10, corridors | 195.4 → 8.6 | 401 → 682 | 0% → 2.2% |
| 100, open | 51.9 → 6.0 | 744 → 934 | 0% → 0.2% |
| 100, cluttered | 195.8 → 8.6 | 356 → 715 | 0% → 0.2% |
| 100, corridors | 187.9 → 2.9 | 485 → 848 | 0% → 0.2% |

The simulation has no jumps, ground ticks or players, so it compares the two checks but doesn't predict the game's numbers. "Heading blocked" goes up (about 45-55%), because the arc is stricter than a straight line. That is expected, not a problem.

- Built (Release / Win32, no warnings), now in `Release/Whitemagic.cpl` together with round 26. Not tested in the game. Check first: the console line `Auto_Bhop path check -> player box`, and in the `PERF` lines, speed staying near its peak with braking above 0%. If the console says `lines`, it still works, with more traces.

### Twenty-sixth round: Duck_Advantage removed, Fake_Duck

- **Removed** `Duck_Advantage` (the in-air duck chosen by comparing predicted speeds): its block in `Copy_Command.hpp`, the variable, and the README row.
- **`Fake_Duck`** (new, `Fake_Duck.hpp`; menu Presets page; `0` off, `1` while `Fake_Duck_Key` is held (default, key 17 = Ctrl, replaces the game's own duck while held), `2` also always in the air):
  - **Why not CS:GO's fake duck:** there the duck amount is a networked blend. Here other players see a crouch only through `FL_DUCKING` (`m_fFlags` `+0x2B4`, bit 2), which on the ground is set only once a duck finishes. A packet group can't both stand and look ducked.
  - **What it uses instead:** the same lag compensation gap as `Pose_Break`. The record's origin and mins / maxs are restored, but the hitboxes come from the animation now, and the crouch sequence is part of that. A duck change between his record and his shot moves the head about 18 units. Record standing, now ducked: his shot passes over the head. Record ducked, now standing: it hits the neck / chest.
  - **In the air:** ducking is instant and the head stays in place (`FinishDuck` pulls the feet up 18), so the state is drawn per packet group: random with `Pose_Break`'s random arm, otherwise alternating.
  - **On the ground:** it crouch-spams as fast as the duck allows: press until `FL_DUCKING` is set, release until it clears. Moving crouched is slower, so on the ground it only runs while the key is held.
  - **Log:** shots at me are tagged `fake duck air` / `fake duck ground`.
- Test, `tests/fake_duck.cpp` (new, 17 checks; the decision is split into `Fake_Duck_Decide_State`, with no engine reads): which modes act where, the log tag, the state held for a whole packet group in the air, and alternating vs random. Alternating changes the duck on 100% of groups (a mismatch at a lag of 1 or 3 groups, none at 2); random changes it on 49%. On the ground, against the SDK's duck timing: duck 0.4 / unduck 0.2 s gives a 0.61 s cycle, with a mismatch on 16 / 33 / 49 / 66% of shots for a delay of 0.05 / 0.1 / 0.15 / 0.2 s; duck 0.2 / unduck 0.2 s gives a 0.40 s cycle and 25 / 50 / 75 / 100%. All seven tests pass.
- Built into `Release/Whitemagic.cpl` (Release / Win32, no warnings). **Not tested in the game.** It rests on the same reading of the SDK as `Pose_Break`. Check first: head hits per enemy shot at me on the tagged lines against the untagged ones. Then watch, from a second client or a demo, whether the crouch-spam on the ground and the per-group duck in the air look as described.

### Twenty-seventh round: fire margin, resolver bursts, no long fakelag breaks

From the first sessions on the round 23-26 builds (2026-11-15 08:15 and 23:05; the 23:05 one has 363 enemy shots at me, 434 of mine, 29 kills, 31 deaths, every death a headshot).

**What the "check first" notes of rounds 23-26 came to**

| Check | Result |
|---|---|
| Unregistered shots near the old 3-12% (round 23) | No: 22% overall. 37% and 40% while the fire margin was 0, 6%, 7% and 4% while it was 1 or 2. See below |
| Extrapolated shots by cycles ahead (round 23) | Still no head hits: 3 of 210 registered (1.4%), 54 hit anything (34 chest). 0 cycles: 0 of 4, 1: 2 of 139, 2: 0 of 38, 3: 1 of 23. Nothing separates: not how sure (50-100%), not his cycle, speed, turn, distance. They are 265 of my 495 shots |
| Record shots at fast targets gone (round 23) | Yes. Records: 43 head hits in 162 registered (27%); he stood still in 126 of them |
| Head hits on me with lag compensation intact, against 19.4% (`Pose_Break`, round 24) | 10 of 109 (9.2%), random 4 of 55, alternating 6 of 54. It holds |
| Head hits per enemy over his first 40 shots against his 120+ (round 23) | Flat: BY Insomnia 12.8, 5, 2.5, 2.5, 25, 2.5, 5, 12.9% per 40 shots |
| `Fake_Duck` tagged lines (round 26) | None in the log: it wasn't held |
| `CHOKE SOURCE` (round 24) | Simulation time used for 93-99% of enemy updates |

**Aimbot**

- **Fire margin** (`Statistics.hpp`, `Statistics_Fire_Learn`). With margin 0 every shot fired on the first tick allowed went unregistered (30 of 30, both times it was measured). The learner raised the margin to 1 both times, and both times took it back to 0 a few minutes later, because at margin 1 the first-tick shots were no worse than the late ones. That is the margin working, not a reason to drop it. Now it starts at 1, never goes under 1, and never goes back to a margin that lost over half of its first-tick shots. In the 23:05 session that is 82 unregistered shots in the two margin-0 periods (214 shots) that would have been about 14.
- **Resolver angle during a burst** (`Bruteforce.hpp` `Bruteforce_Next_Angle`, `Statistics.hpp` `Bruteforce_Pending_Misses`, `Copy_Command.hpp`). The angle for the next shot was chosen from every angle except the one just fired, because that shot's result isn't known yet. At 190 ms ping three or four shots are in flight before the first result is back, so every second shot of a burst went to the second-best angle. BY Insomnia with the fake pitch: 90 hit the head 16 of 31 times and got 31 of 63 shots; the other 32 went to angles that hit 4 times together. Now a shot in flight counts as a miss of its angle and the angle just fired stays in the choice. A clearly best angle keeps the burst (16 of 31 with three assumed misses still beats 4 of 14); with nothing known, each shot in flight pushes its angle down and the burst walks the list as before.
- **Resolver table per pitch kind** (`Boost_Combat_Policy.hpp` `Resolver_Context`, `Bruteforce.hpp`, `Lag_Records.hpp`). The same enemy plays two anti-aims, told apart by the pitch he sends. BY Insomnia, records: fake pitch (179.91) 90: 16 of 31, the rest 4 of 32; plain pitch (88.99) 90: 3 of 15, -90: 3 of 15, 0: 2 of 12, 135: 1 of 16, 45: 0 of 8. They shared one table. Now there are 6 contexts: his choke (none / medium / long) times plain / fake pitch. The per-enemy totals are still the prior for each context.
- **Not changed, and why**
  - Extrapolate. At 190 ms ping his packet that my shot meets is 1-4 of his cycles ahead, his cycles vary by a tick or more, and one tick at 1000 u/s is 10 units against a head 6-8 wide. The 3 head hits are 3 of the 29 kills, so it stays on; nothing in the log says which of these shots to drop.
  - A pitch (up / down) dimension for enemies with the fake pitch. My own two pitch states are hit the same (7.7% down, 10.2% up; whole log 8.9% and 8.6%), so the pitch moves the head too little to matter for them, and it would for me.
  - Plain-pitch enemies (13.6% against 34.5% with the fake pitch, same player). No angle stands out and the misses go to the chest (23 chest, 9 head, 28 misses). The log can't say what his feet do in that mode.

**Anti-aim**

| Finding | Data (head hits per enemy shot at me) |
|---|---|
| Broken lag compensation only protects in short groups | By commands choked, whole log: 4-5: 27 of 798 (3.4%), 6-7: 18 of 393 (4.6%), 8-9: 20 of 182 (11.0%), 10+: 23 of 163 (14.1%). 23:05 session: 3.6%, 4.6%, 17.3%, 18.8%. The same in every speed band (700-1000 u/s: 6-7: 3.3%, 8-9: 8.6%) |
| Why | Between two packets the server keeps me on one spot. With lag compensation broken that spot is all he needs: no record, and `Pose_Break` does nothing (it only spoils shots at records). 8+ commands is 80-210 ms on one spot, longer than a low-ping enemy needs |
| Intact is now the better of the two at those speeds | In the air, intact, since `Pose_Break`: 8 of 95 (8.4%), flat over the group length. Broken with 8+ choked in the same session: 15 of 84 (17.9%) |
| It is the acceleration after a spawn | 3-5 s after my spawn: 18 of 95 (18.9%); the first 3 s: 1 of 37, 6-8 s: 2 of 87. Speed 400-1000 u/s: 20 of 122; over 1000: 6 of 163 |
| The wait after the break (round 23) cost more than it hid | It turned 6-7 command breaks into 8-9. The learning it was meant to stop doesn't show in this log (see the table above) |

- **`Break_Lag_Maximum`** (new, default 7; `Boost_Combat_Policy.hpp` `Choke_Target`, `Copy_Command.hpp`, `Extended_Interface.hpp`): a break that needs more than this many commands (under about 940 u/s at 100 tick) is not tried. Those speeds get the short 4-7 command groups with lag compensation intact, as standing and walking already do. `21` is the old behavior.
- **No wait after the break** (`Copy_Command.hpp`): the packet goes out on the first command past 64 units. `Choke_Break_Delay` is gone; `Choke_Jitter` still varies the short groups.
- Not changed: `Pose_Break 3` (random 7.3%, alternating 11.1% with lag compensation intact, 55 and 54 shots: it keeps learning), the states (90 / -90, pitch down / up: 7-11% each, within chance), `Freestanding 0`.

**Built** (Release / Win32, no warnings). Tests: `tests/boost_combat_policy.cpp` 36 checks (new: `Break_Lag_Maximum`, the pitch contexts, pending shots in the score), the other six unchanged, all pass. **Not tested in the game.** The build before this round is `Release/Whitemagic.before-round27.cpl`.

Check first in the next log:
1. `UNREGISTERED` share of `MY SHOT` lines: about 5%. No `FIRE GATE` line going to margin 0.
2. Resolver: against an enemy with one clearly best angle, that angle's share of the record shots (it was 49% of them).
3. Head hits on me by `last packet choked`: there should be almost no `lagcomp BROKEN` lines with 8 or more choked, and `lagcomp intact` in the air should stay near 8-9%. If intact in the air goes back towards 20%, set `Break_Lag_Maximum 21`.
4. Head hits on me 3-5 s after a spawn (`FIRE RESET` lines), against 18.9%.

### Twenty-eighth round: Pose_Break random, pitch per group

From the first session on the round 27 build (2026-11-15 23:45, 12 minutes: 139 enemy shots at me with 22 head hits, 151 of mine, 7 kills, 24 deaths; BY Insomnia fired 120 of the shots at me).

**What the round 27 checks came to**

| Check | Result |
|---|---|
| `UNREGISTERED` about 5%, no margin 0 | Margin stayed at 1 (no `FIRE GATE` line), but 35 of 151 (23%) were still logged unregistered. Per two minutes: 40%, 34%, 16%, 21%, then none in the last 9 shots. At 23:49:07 the ray matching turned itself off (`SHOT EVENTS`: 20 of 31 impacts on no pending shot's ray), and the share fell after that, so part of it is bookkeeping again, not the server. They now come in runs (18 of 23 shots after an unregistered one were unregistered too; 8% before). Not explained, not changed |
| Resolver share of the best angle | Too few record shots to say: 24 registered, 6 head hits |
| No broken groups of 8+, intact in the air near 8-9% | No broken group over 7. Moving with lag compensation intact 6 of 52 (11.5%), broken 4 of 27 (14.8%). Neither better nor worse than before on these counts; `Break_Lag_Maximum` stays at 7 |
| Head hits 3-5 s after a spawn | 8 of 47 (17.0%), unchanged. But these are not the acceleration any more: see below |

**What the session was**

- For the last 3 minutes (23:54:30 on) I stood still at the spawn (`PERF`: avg speed 1-2, in air 0%). 11 of the 24 deaths are there, with 10 shots of mine. BY Insomnia bhops at about 1000 u/s with 21 choked (a 210-220 ms cycle), which is my round trip (187-221 ms).
- Standing still, per enemy shot at me: 12 head hits in 60 (20%). Moving: 10 in 79 (12.7%).
- Most of my shots were extrapolated: 1 head hit in 92 registered. Records: 6 in 24.

**Anti-aim**

| Finding | Data (head hits per enemy shot at me, sessions 23:05 and 23:45) |
|---|---|
| Standing still, the alternating arm of `Pose_Break` loses | alternating 15 of 70 (21.4%), random 1 of 50 (2.0%). 23:05 alone: 3 of 26 and 1 of 23; 23:45 alone: 12 of 43 and 0 of 17 |
| Moving, the arms are the same | lag compensation intact: 7 of 87 and 5 of 48; broken: 12 of 106 and 14 of 152 |
| Why | Alternating changes the side on every group, so over a lag of two groups it is the same side again. Standing groups are 4-7 ticks, and two of them are about what a low-ping enemy's shot takes from record to server |
| Mode 3 didn't find it | It sat on alternating from 23:49 to 23:56. Both arms start at the old 19.4%, and alternating's own 17% in that session (standing and moving together) still looked better than that |

- **`Pose_Break`** default 3 → 1 (random). Modes 2 and 3 are still there.
- **Pitch per packet group** (`Pose_Break.hpp` `Pose_Break_Pitch_Up`, `Copy_Command.hpp`): with `Fake_Pitch 1` and `Pose_Break` on, the real pitch (down / up) is drawn again at the start of every group, independent of the side. The pitch pose is no more part of a lag record than the body yaw is. The enemy receives the same pitch value either way. **Not measured:** until now the pitch only changed with the anti-aim state (every 0.45 s or more), and held like that, up and down were hit the same. The `pitch up` on `SHOT AT ME` / `HURT BY` lines is still the anti-aim state's, not the group's.
- **`Angle_X` and `Angle_Y` are not changed.** The enemy receives my eye yaw and pitch with every update, so any value put there is one he sees: a different number moves the head to another place he also knows. What he doesn't receive is the feet side, the real pitch behind 180, and which of them I have now against the record he shoots. Those are what this round changes. 180 / 180 with `Fake_Pitch` is the only pitch value that hides two states behind one number.

**Aimbot: nothing changed, and why**

- BY Insomnia's packet cycle (210-220 ms) is as long as my round trip, so every shot at him while he bhops meets him one whole packet (150-230 units) further on. Those shots hit something 32% of the time and the head 1%: a head is 6-8 units wide, his path over 21 ticks is not known to that, and which side his head is on isn't known at all for a shot that isn't at a record.
- Standing still against him is the worst case: he comes round a corner at 1000 u/s, his shot at my record needs no prediction, and what I see of him is 100 ms old. In 8 of the 11 standing deaths I never fired.

**Built** (Release / Win32, no warnings); the seven tests pass. **Not tested in the game.** The build before this round is `Release/Whitemagic.before-round28.cpl`.

Check first in the next log:
1. `pose break random` on every `SHOT AT ME` line; head hits per shot standing still (speed under 5), against 20%.
2. Head hits per shot moving, against 12.7% (the pitch draw).
3. The `UNREGISTERED` share and whether a `SHOT EVENTS` line appears again.

### Twenty-ninth round: stable-pitch defense and body extrapolation

From the session beginning 2026-11-16 00:47:11 (one fast lag-comp-breaking opponent, local ping 198-200 ms):

- Enemy fire: 35 shots at me, 20 hits, 5 headshots/deaths. The old random pose displaced many head shots into
  chest/arms but did not stop repeated body damage. Head deaths occurred on both intact and broken lag compensation.
- My fire: 50 extrapolated shots, 13 body hits, 35 misses, 2 unregistered, no head hits. The server accepted 26-34
  body damage, but `Headshot_Only 1` forced every extrapolated shot at the much smaller head.
- Prediction confidence separated outcomes in the pairable sample: under 70% hit 0/5, 70-84% hit 2/9, 85%+ hit 6/12.

Changes:

- `Headshot_Only` 1 -> 2 (automatic detection), `Body_Aim` 0 -> 3, `Body_Aim_Lethal` 0 -> 1. Normal servers use
  body aim and pelvis extrapolation immediately; a true headshot-only server still switches itself after detection.
- `Extrapolate_Minimum_Confidence` (new, default 0.75; Aggressive 0.65, Safe 0.85) replaces the fixed 0.55 gate.
- The first draft's `Pose_Break 4` was removed before field testing. Forbidding recent states adds correlation: after
  observing enough states a resolver knows what cannot come next. `Pose_Break 1` is again the default and uses an
  independent 50/50 side for every group, the maximum entropy possible with the two full-desync sides.
- Hidden anti-aim choices now use their own xorshift64* stream, seeded from the performance counter. They no longer
  consume the same CRT `rand()` stream as observable choke-length jitter, removing that timing side channel.
- Packet-group pitch flipping is removed and `Fake_Pitch` defaults to 0. `Angle_X 180` stays stable; enabling
  `Fake_Pitch` can only change pitch with the slower Anti_Bruteforce state, not on every packet group.
- `Fake_Duck` remains manual by default (mode 1). Automatic airborne duck changes were also a visible rhythm and do
  not move the airborne head enough to justify advertising packet-group state.

### Thirtieth round: DEFENSE v5 decision engine

- Resolver learning now has 18 contexts: choke class x plain/fake pitch x standing/moving/air. The movement state is
  captured with the shot, so delayed events are credited to the state that was actually aimed at.
- Misses are classified as prediction, record timing, penetration, resolver or geometry/spread. Prediction, stale
  record and penetration misses no longer poison the resolver-angle table.
- `Adaptive_Point_Scale` (new, default 1) pulls head multipoints toward the centre as record uncertainty rises.
- Target order now uses learned damage per shot and a lethal bonus before distance, while manual priority still wins.
- Packet prediction exposes its runner-up cycle. When both likely future positions overlap the target hitbox, their
  probability is combined as a temporal safepoint; separated positions still require the configured exact confidence.
- Optional `Freestanding 1` now compares the primary threat's remaining weapon damage through cover to both possible
  head positions, rather than treating every wall as equal. It remains off by default pending field data.
- Stable pitch, independent random Pose Break and the v4 aimbot defaults remain unchanged.

### Thirty-first round: stop repeating failed head extrapolation

- On a headshot-only server, extrapolation is disabled per opponent for the rest of the session after 12 registered
  head predictions produce zero effective hits. Respawns do not re-enable that failed path; the next server does.
- Normal body-counting servers retain the existing two-second cooldown and automatic retry.
- Automatic headshot-only detection starts fresh prediction samples, so earlier pelvis results cannot affect the
  12-shot head evaluation.

### Thirty-second round: keep firing on headshot-only

From the sessions 2026-11-16 20:17, 20:36 and 20:42 (rounds 29-31 builds; BY Insomnia, ᴮ³™⁰, COCKS):

| | 20:17 | 20:36 | 20:42 |
|---|---|---|---|
| Shots at me / head | 99 / 11 (11.1%) | 74 / 4 (5.4%) | 115 / 8 (7.0%) |
| My shots / kills / deaths | 351 / 11 / 11 | 47 / 0 / 3 | 73 / 3 / 8 |
| Body-aimed shots before Headshot_Only detection | 108 | 18 | 10 |

- Round 31's session switch-off fired at 20:45:06 against BY Insomnia. In the next two lives he fired 10 shots and
  I fired none (deaths 20:45:09, 20:45:18). The 20:50 source edit (retry-only recovery) already removed it.
- The remaining 2 s cooldown is a fixed duty cycle on headshot-only: extrapolated head-aimed shots hit the head 12 of
  ~990 times across the whole log, never near the 15% test. 12 of 74 deaths in the last five sessions came within 3 s
  of a cooldown starting. Shots at me were not easier to hit while I fired (head 10.5% of 524) than while I did not
  (15.3% of 202), so firing has no visible anti-aim cost.
- Anti-aim: head rate per enemy shot improved against the round 28 session (15.8%) to 5.4-11.1%. No side, choke or
  speed bucket stands out on these counts (choke 4 in 20:42 was 7/41, in 20:17 2/26), so anti-aim is unchanged.

Changes:

- `Headshot_Only` default 2 -> 1. Set 2 on a server where body damage counts.
- No prediction cooldown while headshot-only is active; prediction fires whenever it passes
  `Extrapolate_Minimum_Confidence`.

Check first in the next log: no `EXTRAPOLATE -> ... cooldown` lines; deaths with zero shots in that life; whether
head hits from `EXTRAPOLATED` shots stay at 1-2%.

### Thirty-third round: no far led head shots

From the session 2026-11-16 20:59 (round 32 build; BY Insomnia / BY Insomnia 3.0, ᴮ³™⁰): 25 kills, 19 deaths
(previous session 3 / 8). 537 shots, all aimed at the head, no cooldown. Record shots 77: 17 head (all kills);
led shots 460: 8 head (all kills). Shots at me 164, 20 head (12.2%).

- Led head shots by distance, whole log: under 1000 units 19 of 1279 head, 1000+ 1 of 368. Record shots past 1000
  still hit 45 of 269. 172 of this session's 460 led shots were from 800+ units with no head hit.
- Anti-aim, in the air, last four sessions: under 660 u/s 23 of 99 enemy shots hit my head (23%), 940+ u/s 15 of 246
  (6%). The older sessions show the same, and long breaks (8+ commands) at 300-940 u/s were not better (53 of 286),
  so `Break_Lag_Maximum` stays. 6 of the 19 deaths came with no shot of mine in that life, mostly standing at
  spawn (speed 2) for 4+ seconds.

Changes:

- `Extrapolate_Maximum_Distance` (new, default 1000): on headshot-only, no led shot at a target farther than this.
  0 removes the limit.

Check first in the next log: no `EXTRAPOLATED` shot with distance over 1000; led-shot head rate; kills vs deaths.

### Thirty-fourth round: Auto_Bhop learns the map

Auto_Bhop only checked one arc ahead (about 0.4 s), so it turned away from walls but couldn't get around buildings.
In the log it ran with the heading blocked 40-70% of the time and averaged 300-700 u/s; it hasn't been switched on
since 2026-11-15. Meanwhile the last four sessions show speed is the anti-aim: in the air under 660 u/s 23 of 99
enemy shots hit my head, over 940 u/s 15 of 246.

The map files can't be analysed offline: CS:S keeps displacement terrain and prop collision outside the BSP brush
tree, and most of the HvH maps in `cstrike/maps` have no `.nav`. So the map is analysed in game with the same
player-box traces the path check uses (`Auto_Bhop_Map.hpp`):

- Grid of 32-unit cells, each with its floor (several floors over one spot are separate layers) and one-way links to
  the 8 neighbours: a floor at most a jump higher (56) or a drop no deeper than 256, and a player box swept across
  that hits nothing except walkable slopes (with the 24-unit climb retry for crates and stairs).
- Built from where I stand outwards, nearest first, `Auto_Bhop_Map_Budget` traces per command (48; 96 while Auto_Bhop
  is on), also while Auto_Bhop is off. Clearance (cells to the nearest wall) is recomputed twice a second.
- Route: A* with narrow cells costing more; the heading is the farthest route point reachable in a straight line over
  cells with room (look-ahead 0.8 s of travel, 128-1024 units). Roaming (modes 0/1, mode 2 with nobody) goes to an
  open goal ahead within 60 degrees that can be seen in a straight line; mode 2 routes to the enemy around walls and
  keeps the old orbit near him. The arc check of the old strafer still runs on the route's heading.
- Braking before a route corner when my turning circle is over 1.5 times what the corner allows.
- Saved per map in `Inso_Maps\map_N.bin` next to the cheat, recognised by my spawn floors (checked by re-tracing 24
  links around the spawn; 90% must agree), saved at most once a minute and on disconnect. A map change on the same
  server is detected by the tick count going back.

Simulation (`tests/auto_bhop_map.cpp`, the same physics as `tests/auto_bhop_path.cpp`, the map built while flying,
8 maps per style, 60 s each), wall hits per minute / average speed:

| Style | airaccelerate 10: old | map | airaccelerate 100: old | map |
|---|---|---|---|---|
| Open | 11.5 / 832 | 3.0 / 889 | 6.0 / 934 | 0.1 / 953 |
| Cluttered | 7.2 / 617 | 3.2 / 791 | 8.6 / 715 | 0.2 / 796 |
| Corridors | 8.6 / 682 | 8.5 / 652 | 2.9 / 848 | 0.8 / 742 |

Tuning tried on the same runs: look-ahead 0.5 s (capped at 640) was slower; braking at 1.0 times the corner limit
cost more speed than the hits it saved; narrow-cell cost 3 instead of 1 was slower everywhere. Corridors stay slower:
the route goes through the doors instead of circling inside one room.

Not modelled and not tested in game: jumps and ground ticks, other players, the cost in frame time.

Check first in the next log: `map N cells` growing in the PERF lines; `MAP ->` lines on the second visit to a map;
with Auto_Bhop on, `map route` near 100%, `heading blocked` and avg speed against the old 40-70% and 300-700;
`Copy_Command` max ms.

### Thirty-fifth round: ᴮ³™⁰ went faster; prediction check

Session 2026-11-16 21:45 (round 34 build), 6 minutes against ᴮ³™⁰: 0 kills, 8 deaths. My shots at him: 108, of
them 101 led (0 head, 23 body) and 7 at records. Against him before: 23:05 0-2, 20:17 4-9, 20:59 6-7.

| ᴮ³™⁰ | 20:17 | 20:59 | 21:45 |
|---|---|---|---|
| His speed (median, from choke and distance) | 1014 u/s | 1083 u/s | 1280 u/s |
| His packet cycle (median) | 66 ms | 71 ms | 56 ms |
| His shots at me / head | 61 / 9 | 46 / 7 | 60 / 10 |
| Led shots / head | 264 / 4 | 275 / 6 | 101 / 0 |

- Led head shots by his speed, whole log: 700-950 u/s 6 of 329, 950-1150 5 of 442, 1150+ 9 of 562. Speed alone
  doesn't make them worse; 0 of 101 at the usual 1.6% happens about one time in five.
- Led head-aimed shots hit the body 340 times and the head 20 (whole log). The log has no way to tell whether the
  packet count or the path is wrong, so that is logged now.
- The map analyser was on by default and built while Auto_Bhop was off: FPS 84-113 while it built (110-195 in the
  session before); the grid also restarted twice (a disconnect and a map change).

Changes:

- `PREDICT CHECK` line per led shot (the first of a burst): his packets before my shot ran on the server (my
  tickbase) as predicted and as they came, and how far his feet were from the predicted feet, along his motion,
  sideways and up, with running totals.
- `Auto_Bhop_Map` default 1 -> 0.

Check first in the next log: `PREDICT CHECK` packet counts (right / one off) and the error split; if the count is
mostly right and the error mostly along his motion, the lead speed is wrong; if the count is off, the cycle timing.

### Thirty-fifth round, result: what the prediction check found

Session 2026-11-16 21:58 (round 35 build), 17 minutes against ᴮ³™⁰: 12 kills, 32 deaths. My shots 1019: 986 led
(9 head), 33 at records (3 head). 448 `PREDICT CHECK` lines:

- Packet count before my shot ran: right 280 (63%), one more than predicted 104, one fewer 47, further off 17.
  Shifting the lead by -40..+60 ms gets at most 285 right (+10 ms): the misses are his rhythm jittering, not a bias.
- Even with the count right his feet were a median 47 units off, almost all sideways (median 42; along his motion
  -11, up 0). The predicted turn helps: without it the sideways error would be 72 (estimate 0.5 v w t^2 from the
  PREDICT line); 1.25-1.5 times the turn would give 35 instead of 38. Too small and too approximate to change.
- 62 of 448 within 16 units. Led head shots stay at 1-2% against this target; no code change.

Anti-aim, the same session, enemy shots in the air: under 660 u/s 32 of 89 head (36%), 660 u/s and up 4 of 75 (5%),
firing or not alike. The earlier logs had longer fakelag at low speed no better (300-660 u/s, 8+ choked: 29 of 128),
so there is nothing to change in the anti-aim; it is my speed.

### Thirty-sixth round: fresh bones, no wall-slide leads, where the bullet passed

From the 448 `PREDICT CHECK` lines of 2026-11-16 21:58, each matched to the PREDICT line it came from:

- His feet within 12 units of the prediction, by the predicted path: sliding along a wall 0 of 74, landing 10 of 117,
  neither 34 of 257. By confidence: 75-79% 11 of 62, 80-89% 13 of 160, 90%+ 20 of 226 (the number doesn't sort them).
- When his feet were within 10 units, the shots (matched by order, so roughly) hit the chest or stomach 12 times and
  the head 0 times in 37. Over the whole log record shots aimed at the head hit the chest 130 times, the head 119.
- Both direct bone setups in the aimbot (the main target scan, and the led shot) took the game's cached bones of
  the frame. `Lag_Records_Setup_Bones` forces a rebuild first, for exactly this reason: the torso rotation (the
  resolver's angle) set just before, and for the led shot his latest packet's origin, are only in a fresh setup.

Changes:

- `Lag_Records_Force_Bones` before both setups.
- No led shot along a path that slides on a wall.
- `PREDICT CHECK` adds where my bullet passed his real spot: distance from the vertical line through his feet, height
  above his feet, and the head height it was aimed at.

Check first in the next log: the bullet height of `PREDICT CHECK` lines next to the result of that shot (head and
chest hits give the real heights; if the aimed head height is below what head hits show, raise the head point);
head hits of record shots against the 119 of 130+119 chest/head before.

### Thirty-seventh round: fixes from the fourth code read

No setting or default changed. Tested: all 8 suites in `tests/` build with clang-cl (x86) and pass (166 checks, 2
new), and `Entry_Point.cpp` compiles with the project's flags.

Bugs:

- **`Post_Data_Update.hpp`**: the player index (networkable +72) was used for `Players_Data[...]` unchecked. The array
  has 65 entries; an index of 65 or more wrote past it into other globals. Updates with an index outside 1-64 are
  now passed to the game untouched.
- **`Copy_Command.hpp`, ladder movement** (`Correct_Movement`, the 9 solutions): `Least_Deviation` started at
  `__builtin_inff()`, which `/fp:fast` (finite math) doesn't allow (the same fix as `Anti_Bruteforce_Bullet_Distance`,
  hidden by `-Wno-nan-infinity-disabled`), and `Solution` was uninitialized: a NaN deviation (a degenerate ladder
  normal) never compares lower, so `Solutions[Solution]` read at a random index. Now `1e30f`, and `Solution` starts
  at `{ 0, 0 }`.
- **`Lag_Records.hpp`, `Lag_Records_Store`**: the slot was overwritten (hitboxes, bones) before `SetupBones` could
  fail. On a failure the slot (the oldest record once the buffer is full) kept its old simulation time and
  counted as valid, with the new hitboxes. The record is now built in a scratch copy and written to the slot only
  when complete. This was harmless while the scan only uses the 3 newest records.

Smaller fixes:

- **`Boost_Combat_Policy.hpp`, `Simulate_Motion`**: a walker who landed never left the ground and walked on
  through the air past a ledge. While on the ground, each untraced segment now probes 4 units below the feet and
  falls if there is no floor (normal z under 0.7 counts as none). Trace budget 24 -> 32 for the probes. Ground
  friction is still not modelled on purpose (a running player holds his keys). New tests in
  `tests/resolver_prediction.cpp`: off a ledge, and on an endless floor.
- **`Anti_Bruteforce.hpp`, the state hold time** (`Defense_Hold`): its choke estimate used `Choke_Target(..., 21)`.
  It now uses `Maximum_Choked_Commands` and `Break_Lag_Maximum`, like the real choke, with the middle jitter (1).
- **`Copy_Command.hpp`, `Choke_Jitter`**: drawn from `Choke_Random_U32` (`Anti_Bruteforce.hpp`), a separately seeded
  xorshift64*, instead of `rand() % 4`. The jitter is observable (packet intervals), and the CRT `rand()` is an LCG
  whose next outputs follow from a few seen ones. It stays separate from `Anti_Aim_Random_U32` (the hidden
  states). `srand` is gone (nothing else used `rand()`).
- **`Copy_Command.hpp`, `Cover_Lag`**: the visibility traces (up to 3 per enemy, twice) now only run when their
  result is read (`Alternative 1`, no forced send, choked commands within [Minimum, Maximum)). Same behaviour,
  fewer traces.
- **`Statistics.hpp`, `Statistics_Log`**: flushes the file at most once a second instead of after every line (a
  disk write on the game thread per PERF / PREDICT / shot line). `Statistics_Flush` writes out the rest on
  disconnect (`Shutdown.hpp`) and on unload (`Entry_Point.cpp`, before `__fastfail`, which skips the CRT's own
  flush). A game crash can lose the last second of the log. `Statistics_Print` (summaries) still flushes each line.
- **`tests/fake_duck.cpp`**: links `user32` itself (`#pragma comment`); it didn't link without it.

Docs: the summary at the top (`Headshot_Only` default, the extrapolation pause), the log file name in "New settings",
and the README's `Extrapolate` row (it said both "off by default" and "on by default").

### Thirty-eighth round: Lag_Exploit

New settings `Lag_Exploit` (default `0`) and `Lag_Exploit_Minimum` (default `14`), and a "Lag exploit" switch on the
Presets page of the menu. Only with `Alternative 1` (the default).

- **`Copy_Command.hpp`**: with it on, each packet group's length is drawn at its first command, uniformly from
  [`Lag_Exploit_Minimum`, `Maximum_Choked_Commands`] (capped at 21), with `Choke_Random_U32`. That replaces the
  speed-derived `Choke_Target` length, and there is no send at 64 units and no `Cover_Lag` hold / send. Moving, each
  packet jumps far past 64 units, so the server can't put me back on an old record and an enemy has to predict my
  next spot; the random length keeps his cycle estimate (mean and deviation, like `Packet_Phase`) loose. A shot
  still goes out at once (with `Hide_Shot`: choked one command, sent with the next), which starts a new group.
- Why 21 is the ceiling: `Send_Move.hpp` puts at most 15 new and 7 backup commands in one packet; more choked
  commands would be dropped and I would rubber-band.
- **`Anti_Bruteforce.hpp`**: the state hold time assumes `Maximum_Choked_Commands`-long groups while it's on.
- The log notes every switch: `LAG EXPLOIT -> on` / `off` (`off: needs Alternative 1` if `Alternative` is 0).

Off by default because it hasn't been tried in the game. (The reason first given here, the twenty-seventh round's
8+ commands at 12.5% against 3.8% for 4-7, compared different speeds; the thirty-ninth round has the equal-speed
numbers, which favour long breaks.) Before keeping it on, compare the head hits per enemy shot in the log between
`LAG EXPLOIT -> on` and `off` stretches before keeping it on.

### Thirty-ninth round: no extrapolation cooldown, server-clock timing, from the 18-19 Nov logs

The log since 18 Nov 16:48 (4 sessions; the build was from 16 Nov, before rounds 37-38): 405 of my shots, 877 enemy
shots at me, 42 kills, 28 deaths (26 by headshot).

| | Result |
|---|---|
| My record shots aimed at the head | head 44 of 251 (17.5%) |
| My led (extrapolated) head shots | head 4 of 125 (3.2%); 16 Nov: 9 of 986 (0.9%) |
| `PREDICT CHECK` packet count right | 13 of 62 (21%); real minus predicted +1 in 24, +2 in 12 |
| Head hits on me, lag compensation broken / intact | 10 of 647 (1.5%) / 19 of 230 (8.3%) |
| Head hits on me in the air at 1200+ u/s / under 400 u/s | 3 of 509 (0.6%) / 5 of 31 (16.1%) |

Changes:

- **Extrapolation cooldown removed** (`Statistics.hpp`, `Copy_Command.hpp`, `Event_Processor.hpp`,
  `Write_Events.hpp`). The 2 s pause per opponent after fewer than 15% of 12 hits is gone. It was already off on
  headshot-only servers (twelve-on / 2-s-off cycle, 12 of 74 deaths within 3 s of a pause), and on normal servers led
  body shots hit 10 of 20. `AIM WAIT` no longer counts cooldowns. `Prediction_Recovery.hpp` and
  `tests/prediction_recovery.cpp` are no longer used by the game (the test still builds on its own).
- **Prediction timing on the server's clock** (`Copy_Command.hpp`, Extrapolate): the time from his update to my shot
  is my command's tickbase (`Statistics_Server_Time`) minus his simulation time, the same clock `PREDICT CHECK` grades
  with. Each `PREDICT` matched with its `PREDICT CHECK`: the real time was later than `Age + latency` by a median
  +9 ms on 16 Nov and +100 ms on 18-19 Nov (+155 ms against cycles over 120 ms), so the count came out a packet short.
  `Age + latency` stays as the fallback (tickbase marked wrong by the fire clock, or the server-clock value under
  `Age` or over 1 s). `PREDICT` shows which was used and both values: `(server clock; server clock N, latency
  estimate M)`.
- **`Bruteforce_Angles` `90, 135, 0, 45, -90` -> `0, 90, 45, -90, 135`**: record head shots per angle since
  15 Nov 23:05: 0 22.2% (36 of 162), 90 20.1%, 45 15.6%, -90 14.2%, 135 9.5% (10 of 105). `Bruteforce_Adaptive`
  starts every enemy from nothing, where ties go in list order.
- **`Break_Lag_Maximum` 7 -> 14**: breaks lag compensation from about 470 u/s at 100 tick instead of 940. The
  twenty-seventh round's "8+ commands get hit more" compared different speeds. At equal speed over the whole log
  (head hits per enemy shot): 300-600 u/s intact 20.1% (149), broken 8-13 18.4% (38), broken 14+ 8.7% (23); 600-940
  u/s intact 14.8% (243), broken 8-13 13.4% (97). Never worse; the 14+ sample is small.
- `DEFENSE v5.2` at the start of a session names the build and its `Break_Lag_Maximum`.

Not changed, from the same data: `Backtrack` (older records hit 4 of 48, 8%, but they only fire when the newest can't
be shot); the extrapolation confidence (75%+ was right 21-58% and doesn't sort shots, but nothing better is measured
yet); the anti-aim side (-90 3.1%, 90 3.5%).

Check first in the next log: `PREDICT CHECK` packet count right (21% before) and led head hits; head hits on me at
300-940 u/s by lagcomp; `DEFENSE v5.2` at the top, or it is still the old build.

### Fortieth round: Auto_Bhop removed, circle strafe on C

**Removed:** `Auto_Bhop` (the toggle command and the menu row), `Auto_Bhop_Look_Ahead`, `Auto_Bhop_Mode`,
`Auto_Bhop_Chase_Distance`, `Auto_Bhop_Avoid_Ledges`, `Auto_Bhop_Map`, `Auto_Bhop_Map_Budget`; the files
`Auto_Bhop.hpp`, `Auto_Bhop_Map.hpp`, `Auto_Bhop_Path.hpp`, `tests/auto_bhop_map.cpp`, `tests/auto_bhop_path.cpp`
(and their built `.obj` / `.exe`). Map grids it saved in `Inso_Maps\` next to the `.cpl` are no longer read; that
folder can be deleted. The PERF line's `auto bhop ... | map N cells` part is now `circle strafe N%`.

**Kept, moved to the new `Strafe.hpp`:** the strafe math (`Strafe_Get_Air_Accelerate`, `Strafe_Optimal_Angle`,
`Strafe_Turn_Acceleration`, `Strafe_Turn_Radius`) and the player-solid trace, now `Strafe_Trace` (was
`Auto_Bhop_Trace`; Extrapolate's `Simulate_Motion` uses it). The manual strafer in `Copy_Command.hpp` (holding
jump: optimal-angle strafe towards where I look, re-jump on landing) is unchanged apart from losing the brake mode
that only Auto_Bhop used.

**New: `Circle_Strafe`** (default `1`) and **`Circle_Strafe_Key`** (default `67`, C), and a "Circle strafe (hold C)"
switch on the Presets page of the menu. While the key is held (game window in front, walking move type):

- jump is held for me, and the strafer aims at a point 90 degrees to one side of my velocity every command, so it
  stays on that side at the optimal angle: the velocity turns continuously (a circle) and the speed keeps growing
  (the radius grows with it, `Strafe_Turn_Radius`);
- under 30 u/s it first runs straight where I look;
- the side is chosen when the key goes down: the one with more room at waist height out to two turning radii.
  While held it flips only when the way ahead is blocked within a quarter second of travel and the other side has
  more room, then holds for 0.3 s.

C opens the radio menu (`radio3`) in CS:S by default: `unbind c` in the console. Not tested in the game yet; the
PERF line shows how much of the time it ran.

### Forty-first round: double tap, auto peek, fake walk, edge jump

New file `Movement_Features.hpp`, called from `Copy_Command.hpp`; four rows on the Presets page of the menu. All
off by default and none tried in the game yet. Builds cleanly (ClangCL, Release|Win32).

Server facts they rest on, read from hl2sdk-ep1c (game-cstrike-1): `CPlayerMove::RunCommand` sets curtime from
`m_nTickBase` per command and increments it, with no tick_count check; there is no per-tick command limit (no
`sv_maxusrcmdprocessticks` in this branch); `AdjustPlayerTimeBase` only moves the tickbase when a packet would end
more than 0.06 s (6 ticks at 100 tick) off, and the commands still run; lag compensation runs inside RunCommand, so
it measures from the command's own tickbase time.

- **`Double_Tap`** (`0`; briefly `1` on 20 Nov, see below): with `Alternative 1` and `Wait_For_Impact 0`, an aimbot shot isn't sent. Commands are
  choked until prediction shows the weapon ready again, a second shot fires, and both go out in one packet: both
  bullets land in the same server frame, each with its own aim and resolver angle. The first is delayed by one
  weapon cycle. It starts only when the weapon's measured cycle (its next-attack time minus the shot's server time,
  learned per weapon) plus the fire margin fits in 21 commands. It gives up and sends when the weapon can't be
  ready by command 20, when it was ready on two commands with no shot, after 0.35 s, or when the clip is empty.
  The held shot's statistics entry gets the real send time, so the event-delay average and the overdue rule don't
  see the hold as latency.
  Only shots at a lag-compensated record start a hold: an extrapolated shot is sent at once (the server doesn't
  move such a target back, so a delay only lets him run further from the lead; on this boost server that is most
  shots at bhoppers), and so is a shot at a target whose per-tick speed times his longest recent choke reaches 48
  units (a margin under the 64 that breaks lag compensation, since the hold gives him one more cycle). Log: `DOUBLE TAP -> started N, second shot fired N, given up N` every 10 s.
  This is **not** a charged tickbase shift: that needs forged commands in `CInput::m_pCommands`, whose address
  isn't in the memory map.
- **`Auto_Peek`** (`0`) / **`Auto_Peek_Key`** (`6`, mouse 5): while held, the spot where it went down (or where I
  land) is kept and shown as a ring; after each shot I walk back and brake on it. Gives up when not getting closer
  for 0.5 s or after 3 s. Waits on ladders and in water.
- **`Fake_Walk`** (`0`) / **`Fake_Walk_Key`** (`16`, Shift) / **`Fake_Walk_Choke`** (`14`): on the ground while
  held, packet groups are exactly that long; I move early in the group and brake once the commands left can just
  stop me, so the sent command has a speed near 0. Braking assumes `sv_accelerate 5`, `sv_friction 4`,
  `sv_stopspeed 75` (their replicated copies aren't mapped); `FAKE WALK -> ... mean speed of the sent command` in
  the log shows whether that fits. Standing feet only move in 90 degree jumps, so it may cost desync: shots at me
  are tagged `fake walk`. `Micro_Move` and `Cover_Lag` are off while it runs.
- **`Edge_Jump`** (`0`; 1 while **`Edge_Jump_Key`** `5`, mouse 4, is held; 2 always): if prediction shows this
  command walks me off a ledge without a jump, jump is pressed on it (the server checks jump before the move).

**From the 20 Nov 15:31-15:50 log (boost server):** 712 shots with a result, 651 of them extrapolated. Extrapolated
shots hit the head 12 times (1.8%) and the body 161 times (no damage that counts: headshot-only, detected at
15:50:32); record shots hit the head 7 of 51 (14%). 587 of the last 700 shots went at one player, #2 (BY Insomnia),
circle strafing at 1200-1300 u/s. The packet count was right in 78% of the 308 prediction checks, and with it right
the bullet went where it was aimed vertically, but his feet were a median 39 units off.

The cause was `Turn_Rate_Limit`: it capped the lead's turn at `asin(30 / speed)`, 132 deg/s at 1300 u/s, and 57% of
all lead turns sat exactly on that cap. Those predictions ended 16 units short of his turn and 14 behind along it;
turns under the cap were off by 4.5 and +0.7. The 30 u/s cap of `AirAccelerate` is on the speed along the wish
direction, not on what a command adds: pointing the wish slightly backwards keeps the speed with a push of up to
`min(sv_airaccelerate * 250 * interval, 60)`. The limit is now that push's turn, from the server's
`sv_airaccelerate` (`Strafe_Get_Air_Accelerate`): 264 deg/s at 1300 u/s from `sv_airaccelerate` 24 up, 110 deg/s at
the default 10. A new log line `AIR ACCELERATE -> ...` shows the value used. `tests/resolver_prediction.cpp` checks
the new limits and that the limiting push keeps the speed (all 5 test programs pass).

**From the 20 Nov 15:31-16:09 logs and the whole history against BY Insomnia (#2):**

- *Resolver memory by name.* Record head shots at him by resolver angle, whole log: 90 hit 26 of 86 (30.2%), 45 13
  of 77, 0 5 of 43 (11.6%), 135 8 of 67, -90 5 of 48. `Bruteforce_Adaptive` found that each map and lost it at the
  next connect (`Write_Events` wiped the counters), so each map began at angle 0. The counters now belong to the
  player's name (`Bruteforce_Bind_Name`, every command for each enemy in the target list): kept when a slot changes
  hands or the map changes, written to `Whitemagic_Resolver.bin` next to the `.cpl` on disconnect and quit, read back
  at start if made with the same `Bruteforce_Angles`. A returning player starts at his best angle. Log:
  `RESOLVER MEMORY -> #N name: N head-aimed shots remembered (N head hits), starting at angle A`. A slot taken over
  by someone new no longer inherits the previous player's counters.
- *`Break_Lag_Maximum` 14 -> 7.* His head hits per shot at me, whole log: broken groups of 4-7 commands 31 of 600
  (5.2%), 8+ 17 of 82 (20.7%), intact 55 of 409 (13.4%); at 500-900 u/s broken 7+ 15 of 73 (20.5%) against intact
  13 of 98 (13.3%). Below about 940 u/s the groups are short and lag compensation stays intact again. My desync side
  made no difference (-90: 8.8%, 90: 7.6%): he predicts where I am, not my angle.
- *`sv_airaccelerate` that can't be read.* The 16:08 log printed `sv_airaccelerate 10`, which made the new turn
  limit lower than the old one (115 deg/s at 1250 u/s); the measured turns on this server say 10 is wrong.
  `Strafe_Get_Air_Accelerate` now says whether it read the ConVar (`Strafe_Air_Accelerate_Read`); when it couldn't,
  the lead uses the highest limit any server allows (a push of 60). The `AIR ACCELERATE` line says which.
- *`Double_Tap` back to `0`.* It was on by default for one build: no `DOUBLE TAP` lines, since he is shot by
  extrapolation, which never holds, and a hold lengthens my packet group (the 8+ state above).

**Fixes from the fifth code read:**

- `Anti_Bruteforce_Interval` over about 1.7 s redrew the anti-aim state on every packet group. The "clock went
  backwards" guard was `Next_Time - Real_Time > 2 s`, and a hold of interval × 0.8-1.2 puts `Next_Time` past that at
  once. The guard is now "Real_Time is before the last draw" (`Anti_Bruteforce_Last_Draw_Time`). The default 0.5
  was not affected.
- The target sort (`Copy_Command.hpp`) treated values closer than 0.01 as equal and then compared distance. That
  isn't a consistent ordering (A ~ B and B ~ C while A > C), which `std::sort` requires: undefined behaviour, and
  MSVC's unguarded insertion step can read before the start of the list. Values are now compared in whole steps
  of 0.01, then by distance.

### Forty-second round: edge jump freeze

- `Edge_Jump 2` typed in the console froze the game at once (the 18:15 and 18:16 sessions on 2026-11-20). Windows
  showed only the usual `__fastfail` exit entry from `DllMain` (+0x1dae5), with no access violation and no
  `Steam_*.mdmp`. The log stopped about 13 s before the exit, so the game hung and was then closed.
- The cause is not proven. Edge jump only reads its setting in `Edge_Jump_Decide`, so the likeliest case is that it
  fired on almost every command: the ground test after the prediction (`m_hGroundEntity`) saying "in the air"
  while standing.
- Ground is now `FL_ONGROUND` (`m_fFlags` bit 0) before and after the prediction. It needs at least 10 u/s and never
  fires on two commands in a row. Three blocked repeats switch it off until `Edge_Jump` is set again, with an
  `EDGE JUMP` line in the log.
- Mode changes and the first five jumps are logged and flushed at once, so a freeze still leaves the last line on disk.
- Tested 18:33: `EDGE JUMP -> mode 2` and no freeze.

### Forty-second round: against noctorix (sessions 2026-11-20 18:26 and 18:40)

- **Log:** 196 shots of mine, 12 head hits.
  - 144 were extrapolated (he chokes a random 0-21 commands, which breaks lag compensation), with 3 head hits (2.1%).
  - The packet count was right in 33 of 89 checks, while the model claimed 75-100%. The real count was mostly 1-3
    higher, spread too widely to fix with an offset. Feet error median 51 units.
  - Record shots: 9 head hits in 52.
  - His shots: 273, of which 29 hit me. Intact lag compensation at 450-940 u/s took 12 hits in 47 (25.5%); broken
    at 940+ u/s, 16 in 188 (8.5%).
- **Pitch arms** (`Update_Animation.hpp`): his pitch held at 61.20 for minutes. Head-aimed hits landed on the head
  1 time and on the chest or stomach 17 times. At his 88.99 the split was 33 head to 43 chest, and over the whole
  log at pitch near 0 it was 20 to 5.
  - The client gets the pitch mod 360, the server clamps the command's value after subtracting 360 once, so -298.8
    shows as 61.2 but is -90 on the server.
  - Per network value, 3 chest/stomach hits with under a quarter on the head move to the next candidate (as received,
    -90, +90). Logged as `PITCH ARM`; shot lines show `(pitch arm: aimed as ...)`.
- **Break_Lag_Maximum 0** (new default): learns between 7 and 14 from enemy hits on me at 450-940 u/s (Thompson
  sampling over 10 s blocks).
  - Each arm starts at 15% over 10 shots. An arm with fewer than 12 booked shots gets a third of the blocks.
  - Old numbers fade past 120 shots. Logged as `BREAK LAG` every 10 booked shots.
  - 1-21 still fixes the value.

### Forty-second round, part 2 (session 18:53, and the user's request)

- **Removed** double tap, auto peek, fake walk and edge jump: `Movement_Features.hpp` and every call to it, their 8
  settings and 5 menu rows, the auto peek ring and the fake walk tag in the log. None of them helped on the boost
  server.
- **Headshots on me** (noctorix, all three sessions, from the HURT BY lines): 20 in 459 shots.
  - Lag compensation intact while moving under 940 u/s: 11 in 60 (18%).
  - Broken at 940+ u/s: 4 in 290 (1.4%). Intact at 940+: 0 in 42. Standing: 3 in 37.
  - At 300-450 u/s, 14 can't break either: 3 in 16 there.
  - So the learner now chooses between 7 and **21** (21 breaks from about 310 u/s and equals 14 above 470), and it
    books shots from 300 u/s. `tests/pose_break.cpp` simulates 24% against 8%: 86% of the last 30 minutes on the
    better arm.
- **Pitch arms** remember 4 network values per player. In the 18:53 log the arm for his fake 91.98 (0 head and
  3 body hits at 90, so it moved to -90) was lost after three shots: each shot of his sends his real pitch, the
  value changed, and the old code started over.

### Forty-third round: Extrapolate_Mode 2, leading by distribution

- **What the whole log says about the old lead** (1,035 PREDICT CHECKs):
  - His rhythm was a normal curve around the mean of his groups of 3+ ticks. Against noctorix's random choke the
    packet count was right 33 of 89 times and the real count was higher in 53: the 1-2 tick packets in between
    were left out.
  - With the count right (639), his feet were a median 41 units off: up 2, along 16, sideways 28. As robust sigmas:
    along about 11% and sideways about 20% of the distance covered, up 3 units.
  - The turn model has no bias (slope 0.04 of sideways error on predicted turn offset; with no turn the error is
    52), so what is left is his strafing.
- **Mode 2** (`Boost_Combat_Policy.hpp`: `Cycle_Distribution`, `Last_Arrival`, `Mixture_Hit`, `Mixture_Best_Aim`;
  `Simulate_Motion` can now return the path tick by tick):
  - His last 32 group lengths, every length (`Cycle_History`, `Post_Data_Update.hpp`), give the chance of each tick
    his last packet before my shot can come on (a renewal sum; the first group is conditioned on not having reached
    me yet).
  - Each tick's head point on one simulated path gets the measured error ellipsoid, projected across my line of
    fire. The aim is the point with the best summed chance.
  - It fires at `Extrapolate_Minimum_Hit` (0.04) or more, and waits up to 6 ticks when a moment at least 3 points
    and 30% better is coming.
  - Mode 1 is the old guess. Mode 2 falls back to it until 8 groups are seen.
- **Test** (`tests/distribution_prediction.cpp`, a synthetic duel with the same error shape: random 1-22 tick choke,
  870 u/s, 25-35 ticks to the server): old guess fired at every moment, 5.0% head per shot; mode 2 at 0.05, 5.7%
  (it expected 6.1%), firing at 79% of moments.
  - Only about 15% better there. The path spread is the ceiling (about 40 units sideways over a 200-unit lead
    against a 4.5-unit head), not the timing.
  - In the game the old guess did worse than in the test (2.1%), because its count was biased. That part is gone,
    so the real gain should be larger, but only the next log can say how much.
- `PREDICT -> ... distribution ...` lines give the groups seen, the share of 1-2 tick packets, the chance of no new
  packet, the likeliest count and last tick, and the aim chance. PREDICT CHECK grades the feet under the point
  aimed at.
- **Break-lag learner back to 7 / 14** (from 7 / 21). The 19:26-19:38 sessions lagged and rubber-banded.
  - A 21-command group is 22 commands in one packet, all `Send_Move` can carry (15 new + 7 backup).
  - The server holds me still for 0.21 s between packets, and one late or lost packet loses every command.
  - 14 (15 commands) ran from the 39th to the 41st round without complaints. Booking is back to 450-940 u/s.
  - The slow packet frames in that log (SLOW MOVE, about 2.5 per 10 s) are the game's own packet reading and were
    as frequent before (19 Nov 19:51: 6.4). The aimbot averaged 0.1 ms per command with mode 2.

### Forty-fourth round (2026-11-21): game-thread stalls, packet reading split

- **What the 21 Nov 13:08 log says.** Every SLOW MOVE is the packet step (59.66 ms tick: 58.59 packets, 0.99
  prediction); with the window in front it took 10-19 ms every 1-3 s. My hooks inside it (`Post_Data_Update`,
  `Post_Network_Data_Received`, `Event_Processor`, `Update_Animation`, `Precache`) do a few dozen operations per
  entity, so they can't take that long. SPIKE frames of 60-116 ms had only 1-8 ms of Move, and in the 20 Nov 19:40
  session the window was in front 0-9% of ticks: those worst frames were mostly the game alt-tabbed.
- **Commentator sounds on their own thread** (`Event_Processor.hpp`, `Commentator_Play`). `PlaySoundW` on the
  336 KB / 635 KB WAVs ran inside the game's packet reading at every kill and death, and can block the caller for
  tens of ms (opening the audio device, stopping a sound still playing). The event now only stores the sound and
  wakes the thread. Same sounds, same cut-off of a sound still playing.
- **Log written by its own thread** (`Statistics.hpp`, log writer). The game thread copies the line into a 1 MB
  buffer; the writer swaps buffers, writes and flushes once a second. The once-a-second `fflush` (40,000-line file
  on the Desktop) and the first `_wfopen` no longer happen in a tick; the flush used to run after the Move timer
  stopped, so no PERF section showed it. Disconnect still writes out at once (`Statistics_Flush`); process exit
  uses `Statistics_Flush_At_Exit` (no locks: the writer thread is already dead there). More than 1 MB behind
  drops lines and writes `[log] N lines dropped`. `Statistics_Log`'s line buffer is 1024 characters (PERF PARTS is
  now over 500).
- **Packet reading split** (timing only). While Move reads packets, the hooks inside count snapshots
  (`Post_Network_Data_Received`), entity updates (`Post_Data_Update`) and game events (`Event_Processor`, now a
  wrapper around `Event_Processor_Handle`), and add up the time in my own code.
  - SLOW MOVE: `packets 58.59 (N snapshots, N entity updates, N game events; my hooks X, the game Y)`.
  - PERF PARTS: `packet reads: N snapshots in N reads, at most N in one, N reads with 2+, my hooks inside avg/max`
    and `own threads: log write max, commentator sound max` (what the game thread used to wait for).
  - Reading it: 2+ snapshots in a slow read means they came bunched (network or server); 1 snapshot with small
    "my hooks" means the game's own work (server plugin sounds and messages) or Windows; large "my hooks" is the cheat.
- **Frames by window state.** SPIKE ends in `game window in front: yes/no`; PERF gives `worst frame X ms (in front
  Y ms; frames over 50 ms: N in front, N in the background)`. Only the in-front numbers are about the cheat.
- **Send path checked, unchanged.** Fake lag decides each command on its own and `Send_Move` caps a packet at 15
  new + 7 backup, so a stall can't overfill a packet. It can stretch the gap to the server: 14 choked plus a 58 ms
  stall is about 200 ms without a packet. That's the likeliest link from these stalls to rubber-banding; the next
  log shows whether the stalls are gone.
#### Second part: why the head rate is 2-6%, and what was changed for it

- **What the whole log says** (6,326 of my shots, 5,000+ enemy shots at me):
  - Records (lag compensation intact): 12.4% head of registered shots. Extrapolated (he broke it): 1.6%, and 65%
    of all my shots were extrapolated. Misses blamed on the resolver: 94; on prediction: 2,287.
  - ᴮ³™⁰ (1,763 of my shots): 96% extrapolated, 1.0% head there, 15 resolver misses. His packet groups are 60 ms
    (median), and my shot runs on the server 181 ms after his update at the soonest (median 228): always 3-4 of
    his 64+ unit jumps later. With the packet count right, the bullet still passes a median 21 units from him
    (14% within 4 units), the same as with it one off: his strafing between packets sets the ceiling, not the
    timing. No resolver changes this at 200 ms; only a lower ping or catching him slow does.
  - The other way round he shot at me with my lag compensation broken only 20% of the time (I broke his on 96%):
    my packets were 3-7 commands at 450-940 u/s, where that can't break it, and he hit the head 31.9% at 450-700
    u/s intact (91 shots), 0 of 61 at 940+ broken. Whole log, everyone: 940+ u/s 2.9% head per enemy shot,
    450-700 20.6%, under 300 about 15%. Speed is the defence.
- **Break lag per opponent** (`Pose_Break.hpp`): each enemy gets his own 7 / 14 arms on top of the pool (prior: the
  pool's rate over 10 shots), and the arm is drawn for the enemy who shot at me in the last 3 s (redrawn at once
  when that changes). `BREAK LAG -> against #N ...` lines. The ᴮ³™⁰ sessions (15-16 Nov) ran with the cap at 7, so
  breaking at 450-940 u/s was never tried against him.
- **`Break_Lag_Maximum` default really 0.** The comment and the README said 0 since the forty-second round, but
  `Create_Interface` still had `"7"`: without a config line the learner never ran.
- **`Extrapolate_Sync`** (new, default 1; `Boost_Combat_Policy::Group_Outlasts`, `Sync_Hold`, `Sync_Wait_Limit`):
  between his packets the server keeps him where the last one left him. If his groups outlast my delay from
  receiving an update to my shot running (Elapsed - Age, ~19-22 ticks), a shot fired the moment his next update
  arrives finds him still there: no prediction. So a guess is held for that update while that is 50%+ likely and
  twice the chance of now, at most his mean group + 5 ticks (0.35 s). Shots that ran within 1.0-1.5 of his cycles
  after his update hit 2.8%, later ones 0.8% (whole log). In `tests/distribution_prediction.cpp` (the model's own
  world, which overstated the game's extrapolated hit rate about 4x): 18-24 tick groups 10.6 -> 28.3 heads per 100
  moments, held 41% of moments for 96 ms; 5-7 tick groups (ᴮ³™⁰) unchanged, never held. Who it helps, from the log:
  noctorix (cycle median 146 ms, 27% of predictions at 180+ ms), BY Insomnia (31%), reed (41%); not ᴮ³™⁰.
  PREDICT lines end in `sync: N% still at his next update[, held N ms for it]`.
- **Safe-point coverage by pitch** (`Boost_Combat_Policy::Coverage_Weight`, `Lag_Records.hpp`): head-aimed record
  shots looking down (60+) hit the head 15% at 1/5, 2/5 and 3/5 coverage and 3.4% (2 of 59) at 4/5; level heads 29%
  at 3/5 and 42% at 4/5. The coverage term now counts fully for a level head and not at all looking down.
- **Not changed, and why:**
  - Body hits on head aims looking down (38% of registered record shots) don't depend on the coverage or the yaw
    guess, so the client's head for a player looking down sits lower than the server's. The log can't measure by how
    much; a listen server with bots (`sv_cheats 1`, the server's hitboxes next to mine) can.
  - "record timing" is a label for any miss on a stale or older record, not a cause. Newest stale records are the
    best shots (19.9% head); records one update back hit 6-9% and are only used when the newest has no point, still
    above extrapolation (1.6%).
  - The fire timing: with `Alternative 1` a shot sends at once (`Hide_Shot`: on the next command), so my own fake lag
    doesn't delay it.
- Tests: `boost_combat_policy` 60 checks (sync and coverage added), `pose_break` 388 (per-opponent learner: 81% and
  86% of the last hour on each enemy's better arm, opposite arms), `distribution_prediction` 16 (sync duel). All seven
  test programs pass rebuilt from source.
- Changed: `Statistics.hpp`, `Event_Processor.hpp`, `Move.hpp`, `Post_Data_Update.hpp`,
  `Post_Network_Data_Received.hpp`, `Entry_Point.cpp`, `Pose_Break.hpp`, `Boost_Combat_Policy.hpp`, `Lag_Records.hpp`,
  `Copy_Command.hpp`, `Extended_Interface.hpp`, `Write_Events.hpp`, three tests, `README.md`, `README.ru.md`.
  Copies from before this round are in `_backup_before_round_44/`.

## Tried and removed

| Change | Why it was removed |
|---|---|
| Adaptive fake lag (`Adaptive_Choked_Commands`) | Caused rubber-banding; the original fake-lag code is back |
| `Maximum_Choked_Commands` default 13 | Put back to 21 at your request |
| `Autowall_Head` (through walls: body only) | Reverted at your request |

## Notes

- Inject in the main menu, before joining a server. Injecting while connected breaks the packet numbering, and you can't move.
- The `Segregation.cpl` crash entries in Windows with code `0xc0000409` come from the original exit code (`__fastfail` in `DllMain`), not from a crash.
- Crashes while joining that Windows reports in `datacache.dll` (`+0xb423`) happen during the game's shutdown. The real crash comes before that, and the engine catches it and writes `Steam_<date>.mdmp` in the game folder, so check that dump first. Since `Player_Chams` was added, the cause was the chams code (see "Crash fix" below). Older dumps of this kind show other causes from earlier builds.

## 2026-11-22: changes following the complete log audit

- Newest-record head points that fail the current game trace now leave the record firing path immediately and restore the original aim point for existing fallback checks. Strict safe-point mode still forbids the head fallback.
- Map/server reset now clears record-validation counters and automatic shutdown, alongside cached records. The existing 80% validation threshold remains in place.
- Prediction timing rejects invalid, negative, backwards, or one-second-plus horizons. A usable latency estimate remains the fallback for an unusable server-clock estimate.
- Both prediction modes include disagreement between usable clock estimates in timing uncertainty. This is a conservative heuristic that needs live calibration; it can change firing frequency.
- Validation: new timing regressions pass under optimized fast-math settings; existing resolver/prediction (39 checks), distribution (16 checks), and motion-window tests pass. Release Win32 builds. No live performance improvement is established yet.

## 2026-11-22: adaptive high-ping prediction and anti-aim entropy

- Completed `PREDICT CHECK` feedback now trains a bounded per-opponent lead calibration from along-motion error. It ignores low-speed and sideways-dominated samples, requires six stable samples, caps the correction at 2.5 ticks, and resets with player/session data. The log now prints its applied correction, sample count, and residual error.
- Both the single-cycle and distribution prediction paths apply the learned lead correction. Historical counterfactual replay showed only a small reduction in along-motion error, so this is deliberately conservative and must earn a larger correction from live feedback.
- Backtracking scans the newest two valid records. In the full main log, registered outcomes were 386 hits/403 misses on the newest record, 45/62 one record back, and 4/10 two records back; the sparse third record was materially weaker.
- Hidden anti-aim state and packet-jitter draws use Windows system random output. Independent xorshift states remain only as compatibility fallbacks.
- Added optimized regression coverage for calibration, including delayed activation, unstable-feedback rejection, curved-path rejection, reset behavior, and invalid inputs. Prediction timing, resolver/prediction (39 checks), distribution prediction (16 checks), motion-window, and pose-break/break-lag learning (388 checks) pass. Release Win32 builds.

## 2026-11-22: Kaise offline replay and fast-air defense

- Added `tests/kaise_offline_simulation.py`. It reproduces the 47 outgoing shots, 65 incoming shots, and 23 completed prediction checks in the Kaise window, with confidence intervals, movement-context defense rates, calibration replay, and explicit counterfactual limits.
- The replay found that lead calibration changes Kaise's mean absolute along-motion error only from 41.83 to 41.68 units. It ends inactive because his feedback is inconsistent. This is not counted as a meaningful improvement.
- The replay found a missing anti-aim context: at high airborne speed, lagcomp-broken packets were hit 10/27 (37.0%), versus 2/8 (25.0%) while intact. The existing learner only operated at 450-940 u/s, where caps 7 and 14 differ; above 940 both broke lag compensation.
- Added a separate 940+ u/s per-opponent contextual bandit between choke cap 4 and cap 14. It has separate pooled and opponent feedback, exploration, decay, delayed event attribution, and resets on server changes. The ordinary 450-940 learner is unchanged.
- A policy simulation using the rounded Kaise rates (25% short versus 37% broken) selected cap 4 for 80.0% of the final 30 simulated minutes. This projects roughly 27.4% fast-air incoming hits after learning versus 37.0% if always broken, but it is a model based on only 35 historical shots.
- Choke jitter can no longer exceed a learned fast intact cap. Pose/break-lag tests pass 390 checks and resolver/prediction passes 40 checks. Release Win32 builds.
- Kaise's 16 contacts were 14 chest and two arm, with no head hits. Pitch-arm memory now clusters network pitch values within 0.36 degrees instead of requiring exact float equality, so the `-90` candidate selected after three chest hits survives normal angle quantization. Circular wraparound is covered by regression tests.
- Added `tests/kaise_fast_air_monte_carlo.py` with a predeclared five-point acceptance criterion. Six independent 2,000-run batches passed with 8.53-8.79 percentage-point mean reductions in the modeled 940+ u/s incoming hit rate. The wide per-run interval and limited Kaise sample are recorded in the evaluation report.
- Extended the Monte Carlo report with baseline/adaptive and relative-rate measurements. Six fresh 3,000-run batches passed a predeclared 15% relative target at 22.29%-23.88%, without retuning production policy constants.

## 2026-11-22: forty-fifth round, build check, rubber-banding, log size

- **Build check** (new `Build_Check.hpp`). Before anything is patched, `engine.dll`, `client.dll`, `MaterialSystem.dll` and `vaudio_speex.dll` are compared with the v34 build the addresses were made for: PE link timestamp, image size, and the load address for the two modules whose addresses are absolute (0x20000000, 0x24000000). On a mismatch the console and a message box say which module differs and nothing is patched. The module stays loaded but idle, because returning 0 would unload it and `DLL_PROCESS_DETACH` ends the process. Checked against the installed game with a small test that maps the four DLLs without running them: it passes.
- **Loader** (`Entry_Point.cpp`, outside the game). The process list is read from its first entry (`Process32FirstW`; the old loop began with `Process32NextW` and skipped one). Of the `hl2.exe` processes (every Source game is one), only one with `cstrike\bin\client.dll` next to it is taken. Every failure shows a message instead of returning silently: game not running, another Source game, no access (game running as administrator), or the game didn't load the module (the remote `LoadLibraryW` returned 0).
- **Rubber-banding.**
  - `Maximum_Choked_Commands` defaults to 14 (was 21). Up to 14 choked, every command of a group goes out as one of the packet's 15 "new" commands. From 15 on, `Send_Move.hpp` puts the rest in the 7 backup slots and fakes dropped packets so the server runs them; from 22 on, they are lost. The README already said 21-command groups rubber-banded. With the cap at 21, `Choke_Target`'s 0-3 jitter on top of a 12-14 command break still made groups of 15-17 at 470-550 u/s. Set it back to 21 to get the longer groups.
  - `COMMANDS LOST` log line (`Send_Move.hpp`) when a packet can't carry every choked command (at most one per second).
  - Prediction errors are now measured (`Post_Network_Data_Received.hpp`). The prediction copy the cheat already runs on every snapshot compares the server's values with the client's prediction for the acknowledged command. Fields that differ by more than their tolerance are what makes the client snap back. `PREDICTION ERROR` lines (at most one per second) give the fields and my state (speed, ground or air, last choke). A `PREDICTION` line every 10 s gives totals per field. Logging only. The 22.11 log can't show what causes the rubber-banding, because none of this was recorded. After one session these lines show whether it follows the choke length, speed, landing, ducking or something else.
- **Log size.**
  - At a session start, a `Whitemagic_Log.txt` over 8 MB becomes `Whitemagic_Log.1.txt` (replacing the previous one) and a new log starts.
  - `SPIKE` and `SLOW MOVE` lines are written only while the game is in front. Alt-tabbed, the game is throttled to 100 ms frames, and those made 651 of the 689 SPIKE lines and 3887 of the 4799 SLOW MOVE lines up to 22.11. Background frames are still counted in the `PERF` line.
- **`Copy_Command.hpp` split, first part.** The send-or-choke decision (choke cap, `Lag_Exploit`, `Hide_Shot`, `Cover_Lag`, the send at 64 units; about 260 lines) is now `Fakelag_Decide` in `Fakelag.hpp`. It was moved by script, unchanged except for one indent level, and a diff against the old lines checks this. `Local_Networked_Origin` became a global; it was a static local, so it has the same lifetime. The target scan followed in part two (below).
- `.vs/` (458 MB Visual Studio cache, regenerated on the next open) deleted.
- Changed: `Entry_Point.cpp`, `Statistics.hpp`, `Move.hpp`, `Post_Network_Data_Received.hpp`, `Send_Move.hpp`, `Extended_Interface.hpp`, `Copy_Command.hpp`, `README.md`. New: `Build_Check.hpp`, `Fakelag.hpp`. The previous build is `Release/Whitemagic.before-round45.cpl`, and `Copy_Command.hpp` from before the split is in `_backup_before_round_45/`. The other edits are small and listed above.

### Forty-fifth round, part 2: target scan split, renamed to COMPITATOR WARE

- **`Copy_Command.hpp` split, second part.** The whole "weapon can fire" block (target scan, hitscan, autowall, records, extrapolation, the shot; about 1,580 lines) is now `Aimbot_Scan_And_Fire` in `Aimbot.hpp`. `Copy_Command.hpp` went from 2,724 lines to 880. All 14 of the block's `goto` labels are inside it. It was moved by script, twelve indents less, and a diff checks it against the old lines. Two more checks on the move:
  - Compiling with no parameters listed every name the block needs from `Copy_Command`; all 19 are now passed in.
  - Every local `Copy_Command` declares before the block was checked against what the block uses. None is left unpassed while a global of the same name exists, so no name silently changed meaning. No by-value parameter is assigned inside the block.
  - `Send_Packet`, `Force_Send_Packet` and `In_Attack` are passed by reference. `Target_Structure` and `Sorted_Target_List` (a static local before) moved to file scope.
- **Renamed to COMPITATOR WARE.**
  - The project is `Compitator_Ware.vcxproj` (with `.filters` and `.user`), `RootNamespace` and `TargetName` `Compitator_Ware`, and the build `Release/Compitator_Ware.cpl`. Intermediate files go to `Compitator_Ware/Release/`; the old `Segregation/` folder was deleted.
  - The console title, menu title, watermark and the disconnect reason (`Shutdown.hpp`) read `COMPITATOR WARE` (all were `Inso Private`). The message boxes and README too. The menu title starts 10 px in (was 18) to fit the longer name in the 160 px side bar.
  - The log is `Compitator_Ware_Log.txt` (`.1.txt` when rotated) and the resolver memory is `Compitator_Ware_Resolver.bin`. The existing `Whitemagic_Log.txt` and `Whitemagic_Resolver.bin` in `Release/` were renamed, so the history and the per-player angles carry over.
  - No `Whitemagic`, `Inso` or `Segregation` text is left in the built module. The links to the original Segregation repository stay in the README as credit. Older `Release/Whitemagic.*.cpl` backups keep their names. Earlier entries in this file keep the names they had then.
- Changed: `Copy_Command.hpp`, `Menu.hpp`, `Shutdown.hpp`, `Entry_Point.cpp`, `Build_Check.hpp`, `Bruteforce.hpp`, `Statistics.hpp`, `README.md`, `README.ru.md`, `.gitignore`, the project files. New: `Aimbot.hpp`. `Copy_Command.hpp` from before part 2 is `_backup_before_round_45/Copy_Command.part1.hpp`.


## 2026-11-24 snapshot and feedback consistency

- Stored lag records retain network pitch, the pitch arm and pitch used to build the bones, choke, movement context, and update distance.
- Backtrack coverage weights use the selected record's state. Shot feedback carries that same state into resolver and pitch learning.
- Pending shots apply the finalized feedback relevance rule. Prediction, record timing, penetration, and full-coverage misses no longer temporarily penalize a yaw while awaiting feedback.
- Pending counts for a resolver context include shots from that context. Global counts continue to include relevant shots across contexts.
- Kill memory takes the credited shot's angle when available, so later shots in flight cannot replace the successful yaw.
- A rewind of the target simulation clock clears the stored record history.
- Validation covers compilation, the existing policy checks, and replay parser tests. Engine-dependent snapshot and event behavior still requires an in-game session.

## 2026-11-24 high-ping shot delivery

The fire prediction guard now associates the last shot with its weapon. Switching
weapons releases the previous weapon's guard. The confirmation timeout is a round
trip estimate plus two ticks, clamped to 50-500 ms, with a 500 ms fallback for invalid
timing. At a reported 215 ms outgoing latency and 100 tick this gives 450 ms.

Optional prediction waiting and Hide_Shot now default to zero. The Combat menu
exposes both settings. Saved configuration can override these defaults.
Backtrack multipoint scaling uses the stored update distance, choke and velocity
similarity of the chosen record.

Delivery tests passed 20,000 simulated timing scenarios plus switching, timeout,
cooldown advancement, clock rewind and invalid input checks under fast floating
point settings. These checks establish timing behavior. Head-hit improvement and
live menu behavior require an in-game session.

## 2026-11-24 resolver angle-list consistency

Changing Bruteforce_Angles now advances a revision retained by stored hitboxes and
pending shots. Backtracking skips hitboxes built with a different list and skips
unavailable candidates while retaining the stop at a lag-compensation break.
Delayed feedback from a previous list is excluded from yaw learning, pending yaw
penalties, angle rollback, and kill memory. Shot outcomes remain recorded.

Policy tests passed 80 checks. Combat accuracy gains require a session from the
new build.

## 2026-11-24 NIGHT1717 reconnect and pitch feedback

The 20:03 session recorded 15 head contacts in 129 NIGHT1717 shots before
20:10, and 3 in 185 shots from 20:10 onward in the inspected snapshot.
The latter group included 118 prediction-labeled misses. These time buckets
describe observed outcomes and do not establish reconnect timestamps.

The client now subscribes to player_connect. On an opponent connection it clears
that slot's resolver and pitch history, motion state, lag records, prediction
checks, wait state, and weapon aim results. Pending shots for that slot are
discarded while the remaining queue preserves FIFO order. The corresponding
remembered resolver counters also reset, so that a same-name reconnect starts
fresh. Explicit targeting priority is retained.

Pitch learning excludes extrapolated and penetrated body contacts while retaining
confirmed head contacts. This prevents ambiguous spatial errors from switching
the pitch arm.

Release Win32 built successfully. Policy tests passed 85 checks, and delivery
tests passed their queue regressions and 20,000 timing scenarios. Runtime event
delivery and head-hit improvement remain unverified.

## 2026-11-24 accuracy-first implementation

A per-command timing snapshot now supplies record validity, prediction execution
time, confirmation timeout, and shot metadata. Confirmation waits use incoming
plus outgoing latency and two server ticks. Invalid timing blocks attack creation.

The default body policy prioritizes the head. Explicit Body_Aim 1 remains a manual
override. Automatic body-after-miss and damage-average selection give way to head
priority. Body fallback requires a failed head scan, known health, and lethal
armor-adjusted damage. Body_Aim_Lethal remains the fallback control.

Four consecutive relevant failures age context evidence once per failure streak.
Confirmed head hits reset the streak. Memorized yaw is scoped to its pitch,
movement and choke context. Historical records retain their own evidence context.

Record geometry continues to use the existing snapshot cache. Eye-dependent
coverage and visibility are recomputed. A fixed per-target, per-command cache
reuses identical point traces. Multipoint and obstruction scans honor the configured
time budget, with one primary obstruction check retained. Compensated record rays
are revalidated before attack creation.

The Aiming page exposes minimum wall damage, coverage, backtracking, confidence,
and lethal fallback. The Anti-aim page exposes movement-condition yaw range and
desync limits, with -1 inheriting global values. Startup logs report effective
policy. Shot logs include the timing snapshot and command-delivery delay. The HUD
shows record age, context, clock source and current shot state.

Validation follows the requested build-only policy. Live menu behavior, clock
agreement, and gameplay improvement remain unverified.

## 2026-11-24 circle strafe and frame-cost reduction

Hold-C circle strafe now forecasts both curved paths with swept player hulls,
vertical motion, floor contacts, and standing/crouched height. The packed ray
layout was checked against installed engine.dll 0x2007C580. Wish speed follows
the local player's m_flMaxspeed. Releasing the key, respawning, or changing maps
resets the held-side state. Deep water and ladders do not activate it.

Arc forecasts use at most 16 segments per side. Stable movement reuses a side
decision for up to 30 ms, with earlier refresh after position, heading, speed
or hull-height changes. Direction changes require meaningful additional clearance
and a 150 ms side hold. The forecasts use the project's existing motion gravity
and jump constants. Live collision behavior remains unverified.

HUD and menu text widths share a bounded 32-entry content/font/surface cache.
The newest FPS-drop window averaged 3.00 ms in packet processing and 1.70 ms in
prediction at 86 FPS, with aim scan averaging 0.08 ms. Native game processing
remains the largest measured cost. FPS benefit is unmeasured.

Release Win32 built successfully. The main .cpl was locked, so the deliverable
is Release/Compitator_Ware_latest.cpl, copied and hash-verified against
Release/Circle_Strafe/Compitator_Ware.cpl. Validation followed build-only policy.

## 2026-11-24 v5.9 prediction geometry and lookahead

Extrapolation now uses the verified v34 swept-player-hull trace with the duck
state from the accepted target update. The trace adapter removes the motion
simulator's two-unit line-trace lift before tracing the hull. Floor contacts now
refer to the player's feet and obstacle checks include player width and height.

Distribution lookahead follows the configured optional wait budget. With zero
wait, future-horizon simulation and six alternative-time evaluations are skipped.
For positive wait budgets, obstruction timing distinguishes collisions before
shot execution from collisions only encountered in the optional future horizon.

The Aiming page distinguishes packet-phase confidence (mode 1) from modeled head
chance (mode 2), exposing the threshold actually used by the default distribution
mode. Existing thresholds retain their configured values.

The main Release binary was locked. The build target is
Release/Compitator_Ware_latest.cpl. Validation is build-only by request. Physical
prediction accuracy and frame-time benefit require subsequent gameplay results.


## 2026-11-24 v6.0 resolver and defensive patterns

The resolver classifies accepted network yaw samples as steady, alternating,
sweeping, or irregular. Separate transient outcome banks condition the existing
context prior after six relevant outcomes. A four-outcome prior limits sparse
state evidence. Four consecutive relevant failures age that state's evidence
once per failure streak; confirmed head hits reset the streak. State banks fade
above 32 observations and reset on slot/name changes and resolver-table resets.
Records, pending shots, and memorized yaw retain their observed state so delayed
feedback is attributed to the state actually targeted.

Prediction_Poses defaults to 1. Distribution head prediction uses compatible
cached head and body hitboxes, at most six arrival times and eight resolver
angles. It proposes centers from the three best weighted angles, checks the
existing scan budget between proposed rays, and skips the legacy center search
when this model succeeds. Head intersections use a margin of up to one unit and
must precede body intersections. The score retains travel-dependent motion
uncertainty and leaves omitted timing mass unassigned. The compensated bullet
ray is scored again before an attack is created. Missing, incompatible, or
self-disabled snapshot geometry falls back to the existing predictor. These
scores are model outputs, not measured hit probabilities.

Yaw_Pattern 9 draws all eight offsets without replacement and avoids repeating
an offset at the shuffle boundary. Yaw_Pattern 10, the new default, selects among
random quarters, mirrored random, shuffled eight-way, and continuous random.
Selection uses pooled incoming-shot evidence until eight personal observations
exist for the opponent and movement condition. One quarter of choices explore
independently; evidence fades above 64 observations. Each deduplicated incoming
shot captures its estimated historical pattern context and contributes its
shot/head outcome together. Missing context is excluded. Shot/use interrupts end
the packet group while retaining the shuffle bag and cycle phase. Existing
saved configurations can override the new defaults.

The existing send policy and optional shot holds are unchanged. The Settings
page exposes pose prediction, and the Anti-aim page accepts yaw modes 0 through
10. AA PATTERN logs identify the applied family and adaptive arm. POSE PREDICT
logs include timing hypotheses, selected tick, observed yaw state, and the
compensated ray's modeled score. Startup reports DEFENSE v6.0.

Validation is Release Win32 compilation and linking only, as requested. No
simulator, gameplay, or regression suites were run for this update. Accuracy,
survival, and frame-time improvement remain unmeasured.


## 2026-11-25 v6.1 firing recovery and default rollback

Reviewed the complete current v6.0 log, starting at 00:09:29, and the last three
sessions in Compitator_Ware_Log.20261125-000929.txt. The current session contains
six shot results, one head hit/kill, six incoming damage events, and two headshot
deaths. Ten wait summaries carry rejection mask 11: accumulated record, point,
and no-extrapolation rejections. The long standing-target stall does not carry
the pose confidence bit. Older sessions contain the same point-rejection masks;
these sessions do not establish a controlled accuracy or anti-aim comparison.

The record scan previously searched only the current resolver candidate. When
that pose had no usable head point, no shot could advance the resolver. A failed
preferred pose now permits two rotating alternative candidates, each limited to
the height point and center, within the existing scan budget. The two-record
window, revision checks, head-first intersections, safe-point policy, world
penetration rules, and compensated-ray validation remain enforced. Alternatives
are also considered after the preferred pose fails its engine check. No-choke
hints retain their explicit override behavior.

A newest-record alternative is temporarily applied and its bones rebuilt for
the engine's parity check. The rendered resolver pose is restored on every
exit. Accepted shots record the selected snapshot angle/index and advance from
that candidate, so feedback cannot be assigned to the original rejected pose.
RESOLVER PROBE logs identify successful alternate-pose recovery. The probe cursor
resets with the target's record history.

Untrained yaw-state transitions no longer discard a confirmed memorized angle.
Six relevant outcomes in the new state are required for that state change to
invalidate memory; the existing context-change rule still applies.

Yaw_Pattern defaults to 6 again. Mode 10 remains selectable. Prediction_Poses
now defaults to 0, retaining the prior distribution predictor. Its experimental
pose model remains selectable. The log does not identify that model as the
primary cause of the long point-selection stall. No shot holds were added.

AIM DETAIL distinguishes geometric options, world-blocked checks, low wall
damage, full-coverage rejections, engine-check rejections, incompatible records,
and budget stops for the last scan. AIM WAIT continues to aggregate rejection
bits across its reporting interval. These counts do not claim that an enemy
behind cover should be shootable.

Validation follows the requested build-only policy. The previous latest output
could not be overwritten at link time, so the versioned build target is
Release/Compitator_Ware_v6_1.cpl. Live firing, hit rate, and anti-aim effectiveness
remain unverified.

Release Win32 build succeeded. Compitator_Ware.cpl was updated and hash-verified against Compitator_Ware_v6_1.cpl. Compitator_Ware_latest.cpl is still locked by another process and remains the previous build. Use the versioned v6.1 file or the updated main file after restarting the game.


## 2026-11-25 v6.2 anti-aim group consistency and side feedback

The v6.1 session beginning 00:22:28, sampled through 00:26:34, recorded 79 shot
results, nine head hits, eight kills, 38 incoming shot bundles, 17 incoming damage
events, and five headshot deaths. The preceding v6.0 session had six outgoing
results and one head hit/kill. Durations and encounters differ; this is evidence
that firing resumed, not a controlled estimate of resolver accuracy. Existing
incoming state labels report some current-event state and cannot establish that
a headshot was caused by a zero-choke firing packet.

The final signed desync target, magnitude, pitch, and yaw reference are held
through the anti-aim packet group's send command. Previously a timed or hit-driven
base-state switch could change the inherited sign halfway through the three-step
turn sequence even though the magnitude and yaw reference remained held. After
shot/use interrupts, the local anti-aim phase starts at zero rather than using
an unrelated position in the engine's choke count.

Requested magnitudes from 45 degrees upward now use the existing first two turn
guides. The lower range then guides to 90 + requested magnitude + one modeled
yaw step before settling. The existing near-90-degree path is unchanged. The
old lower range converged directly, which could spend a short group crossing
zero after a side switch in the existing animation model. Explicit magnitudes
below 45 retain their prior path and are excluded from side learning. Server
animation equivalence of the extended guide remains unverified.

Final send decisions record a bounded 256-entry defense history with movement
condition, speed, intended final side, choke count, distance, firing marker,
yaw-family arm, and choke/pose-policy arms. Side labels require at least three
uninterrupted anti-aim commands. Event attribution uses the existing estimated
feedback time over [time - 150 ms, time + 30 ms]. Unknown history, stale gaps,
partial sequences, and firing/view-preserving entries retain unknown mass.
The timestamps and final-side targets are estimates, not server acknowledgements.

Shot and outcome learning now occur together on the snapshot captured at the
first incoming event. Choke and pose-policy feedback no longer split denominator
and hit updates across separate event-time lookups. Death marks an existing
pending bundle and does not create another shot after its hurt was already
flushed. Per-packet bundling still cannot prove that every burst or delayed
impact corresponds to a unique enemy bullet.

Anti_Aim_Side_Learn defaults to 1 and is exposed on the Anti-aim page. It applies
after random Pose_Break mirroring in mode 1, with walking movement and no active
freestanding side. Other explicit pose modes retain their choices. The model
conditions on opponent and movement state, falls back to pooled evidence, and
requires at least three weighted observations of each side before adapting.
Head/fatal outcomes carry risk 1; other damage carries up to .35, and body damage
on a headshot-only server is excluded. Priors shrink sparse evidence. A side's
selection probability remains within 25-75%; no deterministic post-hit flip is
introduced. Evidence halves above 64 personal or 128 pooled observations per
movement condition. Opponent reconnect and map boundaries reset the relevant
new model state. The history also resets on local spawn.

AA SIDE reports the held target, completed choked-command count, model readiness,
and probability. DEFENSE FEEDBACK reports matched packet state and attributed
negative/positive/unknown mass. These supplement the older event-state labels.

Resolver and aimbot implementation hashes match the pre-change snapshot for
Aimbot.hpp, Lag_Records.hpp, Bruteforce.hpp, Post_Data_Update.hpp, Priority.hpp,
Update_Animation.hpp, Combat_Delivery.hpp, and Prediction_Poses.hpp. No aiming,
shot-delay, or packet-length policy changes were introduced. New work uses fixed
arrays and adds no world traces. Validation remains build-only by request;
combat improvement and frame-time benefit require subsequent gameplay evidence.

Release Win32 v6.2 built successfully. Compitator_Ware_latest.cpl was updated and hash-verified against Compitator_Ware_v6_2.cpl. The main Compitator_Ware.cpl remains locked by another process and was not replaced. SHA256 CF288BF861F5AF9F1439C3D0F6AC03F8E143FDCA05F358DA441D505D5B606906.
