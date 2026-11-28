# COMPITATOR WARE

Builds as `Release/Compitator_Ware.cpl` from `Compitator_Ware.vcxproj`. Based on Segregation by qwertyuiop3; its original branches are listed below.

Current release: **v7.6.38**. Record maintenance keeps the aimed target and
waiting targets responsive under `Record_Budget_Ms`. Each record builds three
selected yaw candidates by default; `Safe_Point 2` builds all eight. The current
pose builds first. On a busy frame, optional candidates are trimmed and remain
unknown; partial records can be enriched on a later visit. Native bone matrices
may be reused only within the same command with identical pose/model/time inputs. Candidate
animation inputs are restored before each build and afterward. The existing
pitch-arm trial remains responsible for choosing the applied pitch.

The resolver's final point/pose utility includes relative learned head-contact
quality, bounded to 0.25..1.5 of the opponent's pooled prior. Relevant pending
shots reserve that pose temporarily; they do not add permanent failed outcomes.
Reservations are matched to the applied pitch of the record being scored.
Adaptive mode 0 keeps quality at 1. Cached choices refresh this quality before
reuse. `RESOLVER CHOICE` logs the selected quality and utility for diagnosis.

With adaptive resolving enabled, a separate shot-conversion factor multiplies
head-point utility, bounded to 0.4..1.0. It grades registered record outcomes,
including stale/timing-labeled misses, without treating them as proof of wrong
yaw. Unknown outcomes, extrapolated/frozen shots, overrides and obsolete model
epochs do not update it. Evidence is isolated by weapon definition, opponent,
applied pitch band, yaw candidate and direct/wall path. Turning adaptive mode 0
on keeps these ranking/gating adjustments neutral. This runtime evidence resets
with the existing weapon/player/session cache; the resolver file format remains.

Wall yield additionally compares observed useful damage with the native predicted
damage, using captured target health. After four registered wall outcomes in the
same pitch band, an adjusted damage estimate participates in point ranking and
the existing minimum-damage gate. Factors stay between 0.25 and 1.0. An untried
yaw retains a probe; a candidate's own better yield overrides a worse pooled
path estimate. New pitch trials therefore do not inherit a failed opposite
pitch's wall penalty. Sample mass halves beyond 16 so later successes can recover.
This is observed shot-policy yield, not material calibration or server-pose truth.
`SHOT YIELD`, `RESOLVER CHOICE` conversion and `AIM DETAIL` yield rejections record
its effect; outcome lines now include shot serials for later attribution.

Head scans rank up to 12 valid records and inspect three, without crossing a
teleport/discontinuity. They compare health-capped damage, pose coverage, head
margin, record age and penetration uncertainty. Head-only mode prepares choices
during weapon cooldown with a .35 ms cooperative budget. Cached points tolerate
up to eight units of eye movement over at most 50 ms. Their record age is recalculated
from the current ring; reset, overwritten and unreachable history is rejected.
Final firing checks native readiness, current walls, head-first geometry, record
timing and the compensated bullet ray. A prepared alternative can be reused even
when it differs from the resolver's primary candidate.
Reused choices rank current verified wall damage, current target health, age,
penetration and learned pose quality. Captured geometric hints cannot gain
coverage merely because a later verification covers more candidates.

Forecasts use the explicit `Extrapolate_Minimum_Hit` requirement (default 0.04).
Precision mode and a long native weapon cycle no longer raise it automatically.
The model confidence is not a measured server hit probability. `FORECAST POLICY`
reports candidate declines and the applied threshold. Native readiness, timing,
current-world obstruction and compensated head-first geometry remain required.

Forecast head rays must now pass head-first geometry after compensation even
when spread sampling is disabled. A saved pose is translated from its own
origin to the predicted feet; live geometry uses the render origin. The same
geometry supplies spread samples. `FORECAST GEOMETRY` counts these rejections.

`One_Tap 1` (default) keeps one attack per generated burst and rejects duplicate
processing of the same input. It adds no recovery cooldown or adjacent-input
pause. The native player/weapon ready gates still own fire cadence. Removed
`One_Tap_Recovery_Ticks` and `One_Tap_Forecast_Minimum` controls are no longer
registered or read from old profiles. `PRECISION TAP` logs attacks and duplicate
input checks; it explicitly states that no recovery wait is applied.

`Extrapolate_Maximum_Distance` now defaults to 0 (no extra user range cap).
Forecast points must still lie within the verified weapon-data range read by
the existing aimbot. Explicit nonzero user caps remain available. `FORECAST
LIMITS` separates configured-range, native weapon-range and clock rejections.
The HUD gives these forecast causes priority over the failed record scan when
an enemy has broken lag compensation. `Extrapolate_Wait_Ticks 0` remains the
default, so optional forecast/synchronization holds do not delay firing.

`Yaw_Pattern 11` combines learned profile outcomes with a two-threat risk
estimate at packet-group boundaries (.60 ms cooperative budget). With
`Anti_Aim_Side_Learn 1`, random pose mode, desync enabled and a valid moving
animation seed, it jointly chooses four profiles and two sides. Manual direction,
invert and freestanding keep their established paths. The planner clones the
held pattern state and shares yaw/magnitude samples with command generation,
including the shuffled-yaw bag. It forecasts each candidate through the planned
choked commands and send, then rotates the local head offset to the estimated
feet yaw. This is approximate local geometry, conditional on unchanged choke and
movement; pitch-dependent animation and remote server processing remain unknown.

Candidate head rays, the visible local head, two recent submitted head estimates
and a body-damage row form an adversarial matrix. A mixed policy minimizes
worst-ray expected modeled loss over 48 bounded iterations. Candidates whose
worst loss exceeds the safest by more than eight damage units are excluded.
Repeating a recent relative head position adds at most four modeled damage units
and expires after 350 ms. Packet history stores a projected head only for the
final command actually serialized, using a same-entity/session/model-epoch sample
at most 200 ms old. This does not hide already submitted historical hitboxes.

As outcome evidence grows, smoothed empirical failure rates gain up to 85% of
the loss weight. Sparse opponent evidence uses pooled condition history.
Incomplete calculations keep the learned choice. Joint selection now compares
its worst expected modeled loss with the learned profile and learned side prior.
It retains that profile unless the model improves loss by at least two damage
units. This also retains the learner's exploration of alternatives. The existing
five-model path keeps the same improvement requirement when joint selection is
ineligible. Localized incoming gun body damage grades learning independently
of outgoing head-only aiming. Generic hitgroup zero, known blast, knife and
world damage keep health/event logs and threat updates without grading gun-AA
profiles. `DEFENSE DAMAGE EXCLUDED` records these exclusions. No added world traces are needed
beyond the existing eight head and one body paths per threat; optional work
retains its shared frame deadline. Forecasts check that deadline between
commands; longer choke plans can fall back before completing all candidates.

`HVH CONTRACT` records client-only access and unavailable remote hitboxes.
`DEFENSE GAME` reports joint action counts and modeled loss/coverage every five
seconds. `DEFENSE DIAG` annotates incoming events as firing exposure, uncertain
history, unavailable model, client yaw mismatch, head contact despite client yaw
agreement, or body contact. The history match remains approximate. Model agreement
is not server validation. Existing event logs continue to record actual damage.

The moving animation estimate resumes guidance after one continuous command
from a valid native seed. Invalid seeds, non-walking states and prediction
corrections still reset it. Submitted `Animation_Guided` now records whether the
last choked command actually used guidance, rather than readiness after the
send command. This estimate is not authoritative server animation.
AA side learning assigns nonfatal body hits their fraction of 100 health damage,
instead of 35% of that fraction. Head and fatal hits retain full risk. Generic,
blast and melee events remain excluded from gun-AA evidence.

Optional preparation, extra aim points and the defensive planner share 2 ms of
command-hook time across the commands of one rendered frame. Since v7.6.32 only
time inside the hook is charged; native packet and prediction work between
catch-up commands no longer spends it. The current
head point and final shot validation still run. Native engine calls cannot be
preempted, so this is not a hard frame-time guarantee. Strict safe-point mode
keeps its full coverage requirement.

ESP paints once per rendered frame through the main HUD panel, including when
the crosshair is hidden. Distant boxes have a minimum 18-pixel height. Known
enemies outside the camera get edge markers; dormant enemies retain only their
last received origin for `ESP_Last_Seen` seconds (default 8, 0 disables), dimmed
and explicitly labelled with age. No position is invented for never-received
players. Entity, session and model-epoch changes clear cosmetic observations.
Offscreen and dormant models skip bone/visibility work. Cosmetic head offsets
refresh at up to 30 Hz per enemy, with a maximum of one bone refresh, four
visibility traces and two metadata refreshes per frame under a .30 ms
cooperative budget. Names refresh at 2 Hz and weapon labels at 5 Hz. If a refresh
must wait, boxes use the current origin and a cached head offset or a height
estimate. Cosmetic samples never supply combat hitboxes. A single engine call
can overrun this cooperative budget.
`COMBAT WORK` logs bone reuse, trimmed pose sets and skipped optional work;
`RENDER WORK` logs cosmetic refreshes, reuse, culling and deferrals.

`Hud 1` shows the top-right watermark and compact COMBAT, SHOTS and DEFENSE
cards below it. Detailed diagnostics stay in the log, including `COMBAT PLANNER`
(preparation builds and reuse; fire scans offered a prepared point, with stale
and failed-check counts; defense fallbacks split into no threat, budget and
state; world trace count) and `POSE LIKELIHOOD`. Preparation runs until the fire
gate opens (the later next-attack clock plus the fire margin).
The cards wrap long result text. Dead players show spectating/idle status.

The default resolver list is `0, 90, 45, -90, 135, -45, -135, 180`. Appending
angles preserves compatible saved history. Recent yaw outcomes are separated
by the applied animation pitch band, using existing broader history as a prior.
Late results from another band cannot promote or rotate the current live yaw.
These recent rows reset with opponent/history resets and are not persisted.

**Exploits > Experimental shift mode** defaults to **3 Auto / trial**.
`V7_Shift_Maximum 21` allows staged idle trials at 2, 4, 8, 14 and 21 extra
commands. Three clean authoritative acknowledgements are required per stage.
Charging yields to movement, visible enemies and recent damage. Serialization
failure, timeout or an idle trial's tickbase disagreement disables shifting for
the connection. The native weapon cycle must fit inside the observed window for
a second attack attempt. Otherwise Auto uses one shot with trailing commands.
Server weapon outcomes still require runtime verification. Mode 0 disables these
trials.

Since v7.6.33 combat bursts do not inherit the idle-verified window. Idle trials
shift in the packet right after their charge; every logged combat burst used a
charge held 3-78 s, and all seven were rejected (five corrected by almost exactly
their extra ticks). Combat bursts therefore climb their own ladder (2, 4, 8, 14,
21, never above the idle-verified window). A rejected combat burst lowers the
combat ceiling below its size and restores ordinary commands; shifting stays
available. After three combat rejections on a connection only idle trials run.
A position/velocity correction on a shift's acknowledgement (2.7% of all
snapshots, with or without a shift) is a strike: that shift is not counted as
clean, and two strikes in the last three checked shifts disable shifting.
`SHIFT COMBAT` logs each combat burst with its cap, ceiling and how long the
charge was held; `SHIFT MOVEMENT` logs strikes.

Since v7.6.34 Auto additionally stops combat retries for this connection when
the absolute tickbase correction reaches the burst's extra ticks plus two.
The latest four-extra burst was corrected by seven ticks; the later three-extra
retry was corrected by six. Idle trials and ordinary commands remain available;
explicit manual mode retains the ladder. This avoids repeating a rejected
clock window and does not establish faster server firing.

v7.6.35 also recognizes corrections exactly equal to the extra window: the
latest eight-extra/-8 and seven-extra/-7 failures were missed by the older
extra-plus-two rule. Auto stops further combat retries after full absorption;
manual mode and clean ladder progression remain.

Arrival calibration retains the ordinary 0..4 hypotheses. It may select +8 or
+12 only after six graded shots, an ordinary winner at +4 with a log-score lead
above two over zero, under-counts at that boundary in three of four recent
grades, and a distant hypothesis beating the current best by more than one log
score unit. These are model adjustments, not changes to server time. The two
additional scores update only when feedback arrives; no larger hot scan bank
or extra path search is added. One shared renewal kernel supplies all seven
grading queries, instead of rebuilding that probability process for each.
`PREDICT` and `PREDICT CHECK` log the selected
shift. Historical replay must defer learning until `grade_real`; see
`tests/arrival_feedback_rows.py` and `tests/arrival_feedback_replay.cpp`.

`AA_Safe_Diversity 1` adds a 15% independent mixture among pure actions whose
worst modeled loss is within two damage units of the current policy. This
preserves 85% of the selected policy and bounds the modeled increase to 0.30.
When fewer than two alternatives qualify, it leaves the policy intact. It uses
the planner's existing loss matrix, with no extra traces or animation builds.
`AA SAFE DIVERSITY` records enablement. The bound concerns the client model;
server hitboxes and incoming damage remain unverified by it.

`AA_Exposure_Guard 1` (default) limits requested low-speed packet groups to a
stable per-group cap of four or five commands under recently visible pressure
(120 ms), incoming damage (350 ms), or after firing (250 ms). It uses existing
visibility evidence without extra world traces. It applies to alternative
desync on foot below 300 u/s; explicit minimums above four, fake duck and lag
exploit are respected. A mid-group trim learns an exposure arm only if the
completed group matches its actual cap. `AA PRESSURE` logs trim decisions and
the age of the last real submission. Native rate limits can delay submissions;
shortening requests does not erase the server's earlier history or confer
backtrack immunity.

`FIRE CADENCE` records local weapon-cycle estimates and readiness slack.
`ENEMY FIRE CADENCE` records weapon names and arrival gaps, marking batched
events. Arrival gaps cannot establish an enemy's actual server fire interval.

**Anti-aim > Yaw pattern > Adaptive defense**
(`Yaw_Pattern 11`, default) learns four joint yaw/magnitude profiles per opponent
and movement condition. The default desync range is now 45 to 90 degrees.
Three profiles explore continuous interior ranges, capped using the tick interval
and the existing 720 degrees/s model. A fourth retains the maximum endpoint.
`Animation_Desync 1` (default) evaluates command angles
against a moving-player feet-yaw model seeded from the local animation state.
The model assumes 720 degrees/s and a 90-degree maximum feet gap. Its values are
client estimates. After reseeding it tracks three commands with the existing
guides before enabling model control. `Record_Budget_Ms 1.5` (default, Utilities page) shares record
construction across commands. Zero allows an unlimited maintenance pass. One
native record build can overrun the cooperative budget.

`AA ANIMATION`, `AA GUIDE COST`, `DEFENSE PROFILE` and `ANIMATION WORK` log the
selected profile, submitted packet estimates, guide cost and deferred record work.
`Animation_Desync 0` selects the existing yaw guides. Yaw modes 6 and 10 select
random quarters and adaptive yaw families respectively.

An alternative pitch arm (-90/+90) is graded on
its latest 24 registered head-aimed shots, misses included, and returns to the
received pitch when it reaches the target less often. Alternatives within 20
degrees of the baseline share its arm. Returning after failed contacts also
starts the existing 20/40/80-shot lock. Eight pitch slots are kept per player.
**Network > Send again after shot** (`Send_After_Shot`, default 0) chooses whether
the command after a shot is sent on its own (1, every build up to v7.6.18) or
starts a normal packet group (0). Use **Network > Use fast command rate** or
`cw_network_fast` to request this server's tickrate for cl_cmdrate; P retains its
cl_cmdrate 1 request. Head-only, v7.6.17 computation changes, v6.2 Space
autostrafe and Insomnia C circle steering remain. See the
[latest changes](../CHANGES.md). New gains are unmeasured.
The [v7.6 movement and performance notes](V7_6_BHOP_PERFORMANCE.md) describe
the earlier movement iteration. Rounded UI strips are batched and arc fitting runs on demand.
Recent-position arc fitting handles coherent curved
motion across uneven simulation-time steps, local movement prediction preserves
server inputs, and prediction feedback separates packet-count and path errors.
See the [latest log findings and fixes](V7_5_LOG_FIXES.md).
**V** toggles the actual native first/third-person camera
state. **P** requests `cl_cmdrate 1` and logs the resulting client value, including
any engine clamp. Keys are handled directly, with native bindings refreshed on
the game thread; console/chat/menu input is excluded. See
[hotkey fix details](V7_4_HOTKEY_FIX.md), [Insomnia circle-strafe adaptation](V7_2_INSOMNIA_CIRCLE.md),
[v7.1 performance changes](V7_1_MOVEMENT_PERFORMANCE.md)
and the [v7.0 implementation and controls](V7_IMPLEMENTATION.md)
for the eight-page menu, weapon profiles, resolver changes, timing telemetry,
experimental command shifts, defaults and rollback. This release was validated
by compilation and static inspection; gameplay gains remain unmeasured. The
older tables below include historical behavior and measurements.

# Branches (original Segregation)
* [Counter-Strike: Source](https://github.com/qwertyuiop3/Segregation/tree/css_nosteam) (version 34)  
* [Counter-Strike: Source](https://github.com/qwertyuiop3/Segregation/tree/css_steam) (latest version)  
* [Garry's Mod](https://github.com/qwertyuiop3/Segregation/tree/gmod_x64) (x86_64 version. [@m4tt13](https://github.com/m4tt13))  
* [Counter-Strike: Global Offensive](https://github.com/qwertyuiop3/Segregation/tree/csgo_2018) (2018 version)

The original Russian text of this file is in [README.ru.md](README.ru.md).
# Building and running
1. Install the dependencies: `Visual Studio, Clang, WSDK` (all in one [installer](https://visualstudio.microsoft.com/downloads/)).  
2. Open `Compitator_Ware.vcxproj` in `Visual Studio`.  
3. Turn off "Enhanced Instruction Set" in the project settings if your CPU doesn't support it.
4. Build with Ctrl+Shift+B.  
5. Start the game, then open `Compitator_Ware.cpl`.  
6. In-game menu: `Home` (also works in the main menu and after death). Mouse: click a page or a row, drag a slider, click the left / right half of a value box to step it down / up, `x` closes. Keyboard: up / down arrows select a row, left / right change the value, `Page Up` / `Page Down` change the page, `Enter` runs an action. While the menu is open the mouse doesn't turn the view (`cl_mouseenable 0`); if the view doesn't come back, type `cl_mouseenable 1` in the console.
# [Preliminary configuration](https://developer.valvesoftware.com/wiki/Developer_console#Enabling_the_console)
To line up the target's data snapshot (angles, origin, animation cycles) as closely as possible during RTT lag compensation in the [interpolation fraction](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/server/player_lagcompensation.cpp#L471-L473), which is computed when the [difference](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/server/player_lagcompensation.cpp#L462) between the server's and the client's update timestamp is negative, and to minimise the shift from the last timestamp (limited to ~200 ms, not counting `sv_maxunlag`, which sets the [RTT compensation limit](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/server/player_lagcompensation.cpp#L335-L359)), and so extend the hit window: `cl_updaterate N;cl_interp_ratio 0;cl_interp 0;host_writeconfig`, where `N` is the simulation rate (per second) of the server you play on.  

The server only sends the final result of each simulation, while interpolation is built from intermediate data the client usually never gets. So the goal is to remove interpolation's in-between states as far as possible, which is the foundation that the effects of artificial lag (fakelag) build on.  

For conditional configurations, use the game's own [scripting](https://developer.valvesoftware.com/wiki/CFG) ([`alias`](https://developer.valvesoftware.com/wiki/Alias), [`bind`](https://developer.valvesoftware.com/wiki/Bind)) and config execution ([`exec`](https://developer.valvesoftware.com/wiki/Exec)). For example, switching configs on jump:
```
alias +conditional_jump "exec jump_condition;+jump"
alias -conditional_jump "exec unjump_condition;-jump"
bind space +conditional_jump
```
# Game configuration
|Variable|Description|Range|
|:-:|:-:|:-:|
|`Commentator`|Plays a sound on the `player_death` event ("Lenin in October", 1937).<br>Suicides don't count.|[0, 1]|
|`Bruteforce_Memory_Tolerance`|How many misses on a locked-in `m_flGoalFeetYaw` are allowed. Restored on `player_death`; cleared per player on my own `player_death`.|[0, 2147483647]|
|`Bruteforce_Tolerance`|Shots per bruteforce step (how many shots each angle gets before moving on). Restored on `player_hurt`.|[0, 2147483647]|
|`Bruteforce`|Finds the (colliding) `m_flGoalFeetYaw` by bruteforce, shot by shot.<br>A shot sets the next tolerances and the target `m_flGoalFeetYaw`, then waits for an event.<br>On `player_hurt` or `player_death` that hit the target box: the `m_flGoalFeetYaw` is locked in and the tolerances are restored.<br>If a `bullet_impact` arrives within ~500 ms the shot counts as registered; otherwise the tolerances and target `m_flGoalFeetYaw` roll back to before the shot.|[0, 1]|
|`Bruteforce_Angles`|The `m_flGoalFeetYaw` candidates that replace the reference calculation. Default `0, 90, 45, -90, 135, -45, -135, 180`. With `Bruteforce_Adaptive`, the order only matters for a new opponent. Record construction supports up to eight hypotheses.|[-180.0, 180.0][127]|
|`Bruteforce_Adaptive`|Picks the next `Bruteforce_Angles` entry from registered head-aim outcomes, with exploration for rarely tried angles. Recent results are conditioned on applied pitch, alongside broader yaw/context priors. Broad counters are kept per player name and saved to `Compitator_Ware_Resolver.bin` beside the application. A returning player starts at his best angle (`RESOLVER MEMORY` in the log). A compatible appended angle list preserves saved indices. Reordering, removing or replacing angles requires fresh history.|[0, 1]|
|`Anti_Bruteforce`|Adds the current angle from `Anti_Bruteforce_Angles` to the choked angles (`First_Choked_Angle_Y`, `Second_Choked_Angle_Y`).<br>1 - next angle when I take damage (`player_hurt`);<br>2 - a random (different) angle after every enemy shot (`weapon_fire`), hit or not;<br>3 - a random angle after an enemy shot aimed at me: the bullet path (`bullet_impact`) passed within `Anti_Bruteforce_Distance` of my head in the last second, or `player_hurt`.|[0, 3]|
|`Anti_Bruteforce_Angles`|The desync offsets that `Anti_Bruteforce` cycles through.|[-180.0, 180.0][127]|
|`Anti_Bruteforce_Distance`|Distance (units) from an enemy bullet path to my head within which the shot counts as aimed at me (mode 3 and the `SHOT AT ME` statistic).|[0.0, 3.4028235e38]|
|`Desync`|Controlled desync: the choked angle is computed from `ComputePoseParam_BodyYaw`/`ConvergeAngles` so that the server's `m_flCurrentFeetYaw` after the sent command (the last in the tick, before the lag compensation record is written) is exactly the current `Anti_Bruteforce_Angles` value away from the sent angle (in this mode that value is the desync amount, [-90, 90]).<br>0 - the old behaviour (`First_Choked_Angle_Y`, `Second_Choked_Angle_Y` plus the offset).|[0, 1]|
|`Micro_Move`|Tiny movement on the spot (against the current velocity, with no displacement) that keeps the speed above the 0.5 u/s threshold. The server then stays in the moving branch, where the feet follow each command's angle; standing still, the feet only turn in 90° jumps and snap back to the view after `mp_facefronttime` (3 s). 0 - off.|[0.0, 450.0]|
|`Hide_Shot`|With `Alternative 1`, the shot is choked and sent together with the next command (which has anti-aim angles): the networked view angles don't reveal the aim angles, and the pose at the end of the tick is the anti-aim one.|[0, 1]|
|`Anti_Bruteforce_Interval`|For `Anti_Bruteforce` 2 and 3: the anti-aim state is redrawn every N seconds (each time 0.5 to 1.5 times the value) without waiting for an enemy shot. 0 - off.|[0.0, 10.0]|
|`Pose_Break`|Only with `Desync 1`. Lag compensation restores a record's origin and angles (the yaw is the feet yaw), but this SDK branch doesn't store pose parameters. If the hidden desync side changed after the record the enemy shoots at, the server builds the current pose with the record's feet and the new `body_yaw`, moving the head away from the resolver's point. The side is chosen at the start of each packet group by its own random generator, unrelated to the visible packet-length jitter.<br>0 - off; 1 (default) - independent 50/50 random choice, maximum entropy; 2 - alternating; 3 - choose between 1 and 2 by head hits with lag compensation intact. Pitch no longer changes per group: that caused a visible up / down animation.|[0, 3]|
|`Fake_Pitch`|An extra hidden pitch state (only with `Angle_X 180`). The command carries the pitch in 16 bits; exactly 180 is clamped by the server to +90, one step more to -90. Off by default: changing the real pitch often caused a visible up / down animation. At `0` a steady `Angle_X 180` is sent; at `1` the pitch may only change together with the slower `Anti_Bruteforce` state, never per packet group.|[0, 1]|
|`Anti_Aim_At_Threat`|The anti-aim direction is measured from the enemy who shot at me in the last 3 s (otherwise from the nearest).|[0, 1]|
|`Anti_Aim_Always`|Anti-aim even when no enemy is being sent to me: from the last enemy seen (10 s), otherwise from my view direction. Before, real angles went out in that case, and an enemy entering the PVS saw them until the anti-aim reached the server (ping plus the choke cycle).|[0, 1]|
|`Anti_Aim_Multi`|Direction from all enemies at once: the average of the directions to each, where one who can see my head weighs 4 times more and the threat (`Anti_Aim_At_Threat`) 3 times. If the enemies are on opposite sides (the average is under 0.3 of the total weight), the strongest one decides.|[0, 1]|
|`Freestanding`|From the strongest enemy's weapon, computes the damage left after penetration to points 20 units left and right of my head; picks the side with less damage, with a visibility check as fallback. The head is moved there (`Angle_Y` is replaced with ±90). The side is held for 0.3 s. Off by default until the damage-aware version has been checked in the log.|[0, 1]|
|`Anti_Aim_Learn`|Chooses the anti-aim state (an `Anti_Bruteforce_Angles` angle and the `Fake_Pitch` pitch) from experience: per enemy it counts his shots at me and head hits for each state; the next state is the one with the lowest sampled rate (Thompson sampling); every fourth choice is simply random. A hit is booked on the state I had on the server when he fired (one ping and half a choke earlier). Starting data comes from the log up to 22:15.|[0, 1]|
|`Statistics_Log`|Writes events (shots, hits, performance) to `Compitator_Ware_Log.txt` next to `Compitator_Ware.cpl` (to disk by a thread of its own, so the game never waits for the disk: once a second, on disconnect and on exit; if the game crashes, the last second may be lost). Summary: `Get_Statistics`, reset: `Reset_Statistics`.<br>Since the forty-fifth round: a log over 8 MB becomes `Compitator_Ware_Log.1.txt` at the next session start; `PREDICTION ERROR` / `PREDICTION` lines record client prediction errors (rubber-banding) with my state; `SPIKE` and `SLOW MOVE` are written only while the game is in front.|[0, 1]|
|`Path_Log`|Writes the raw movement of enemies I extrapolate (`PATH UPDATE` / `PATH SHOT` lines in the log) for offline replay with `tests/path_replay.py`: each enemy's last 32 updates are kept in memory and written only when an extrapolated shot is fired at him, plus his updates for 1 s after it. Nothing is written outside such fights. Rotated logs are now kept as `Compitator_Ware_Log.YYYYMMDD-HHMMSS.txt` instead of replacing `Compitator_Ware_Log.1.txt`.|[0, 1]|
|`Target_On_Simulation`|Requires waiting for an `m_flSimulationTime` update before shooting, in addition to breaking the [teleport condition](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/server/player_lagcompensation.cpp#L431-L436).<br>Mode 1 can be distorted by [relative operations](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/client/c_baseentity.cpp#L357-L368); mode 2 can give false negatives or positives because the true intermediate states are missing.<br>3 - like 2, but between updates a shot at the target's last record is allowed if his last update moved him no more than 40 units: he can't break lag compensation (64 units) before the shot arrives, even by jumping. Removes the fire-rate cap imposed by the target's fakelag cycle.|[0, 3]|
|`Wait_For_Impact`|1 - after a shot the aimbot waits for that shot's `bullet_impact` (at most ~500 ms); at ~200 ms latency that's about 5 shots per second.<br>0 (default) - fire at the weapon's rate. Shots waiting for a result are queued; each event is matched to a shot by arrival time (shot time plus the measured event delay), so a hit rolls the bruteforce back to that shot's angle, not the last one's.|[0, 1]|
|`Backtrack`|Shoots at an older update of the target, not only the newest: each accepted update is stored with hitboxes for every `Bruteforce_Angles` angle (up to 8), up to 12 updates. An update is usable inside the lag compensation window (±200 ms, as for the newest) if no newer one moved the target more than 64 units. Hits on a record are checked with my own ray-vs-hitbox math, walls with `Autowall` up to the point (players are skipped). Self-check: shots at the newest update are compared with the game's trace; after 30 checks with under 80% agreement, records turn themselves off for the session (`LAG RECORDS -> off` in the log).|[0, 1]|
|`Safe_Point`|Head points on records: the center (`Aim_Height`), the box center, 6 faces and 8 corners (`Hitscan_Point_Scale`) for the resolver's angle. 1 - prefer a point that also hits the head for the other `Bruteforce_Angles` angles (weighted by their hits on this enemy); 2 - head shots only at a point valid for every angle (without one, only the body via `Hitscan`); 0 - points in order. In the log: `safe point N/M`. Since the forty-fourth round the coverage counts by his pitch: fully for a level head, not at all when he looks down (60+), where it didn't raise head hits (15% at 1/5-3/5, 3.4% at 4/5) and the hitbox order decides.|[0, 2]|
|`Resolver_No_Choke`|The enemy has moved for 8 updates in a row without choked commands: he has no desync (the server's feet follow his view), so angle 0 of `Bruteforce_Angles` is used and the bruteforce doesn't advance.|[0, 1]|
|`Resolver_On_Shot`|Prefer the update his `weapon_fire` came with: in it, his view angles are his aim and his pitch is real.|[0, 1]|
|`Headshot_Only`|For a server that only counts head hits (a plugin, or health restored after body hits): the aimbot doesn't shoot the body. `Body_Aim`, `Body_Aim_Lethal`, the body points of `Hitscan`, and `Extrapolate`'s pelvis aim are turned off.<br>0 - no; 1 (default) - yes; 2 - yes, once detected: a player took more than 250 body damage in one life. Reset on connect. The state shows on the panel (`headshot only` / `body counts`) and in the log (`HEADSHOT ONLY`).|[0, 2]|
|`Alternative`|Normal mode: the shot happens just before the artificial lag is released, its order fixed by reserving the previous data.<br>Alternative mode: the shot releases the artificial lag, including up to the next simulation, which reveals the intermediate states; however, the animation array [`m_flPoseParameter`](https://developer.valvesoftware.com/wiki/Player_Models) is [not part](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/server/player_lagcompensation.cpp#L84-L98) of RTT lag compensation.|[0, 1]|
|`Fake_Duck`|Changes my duck state so the hitboxes the server checks his bullet against differ from the ones his resolver aimed at. Lag compensation restores the record's origin and mins / maxs, but the animation (including the crouch) is the current one. `0` off, `1` (default) only while `Fake_Duck_Key` is held; `2` also always in the air. The automatic mode is no longer on by default, so there is no visible crouch rhythm.|0, 1, 2|
|`Fake_Duck_Key`|Virtual key code for `Fake_Duck` (17 - Ctrl).|1-254|
|`Circle_Strafe`|Hold the configured key for the Insomnia-style accumulated-yaw circle and timed jumps. Uses a speed-based turn step, fixed sidemove and bounded obstacle correction. Pauses for menus, console/chat or focus loss. See [v7.2 details](V7_2_INSOMNIA_CIRCLE.md).|[0, 1]|
|`Circle_Strafe_Key`|Virtual key code, default `67` (C); `0` clears it. The input hook reserves the key during gameplay without rewriting the saved game binding.|[0, 254]|
|`Minimum_Choked_Commands`|Minimum choked commands.<br>From 1 upward, the following can be spoofed: `m_fFlags`, `m_vecOrigin`, `m_vecVelocity`, `m_vecAngles`, `m_flGoalFeetYaw`; and animation cycles lag behind after a [reset](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/shared/sdk/sdk_playeranimstate.cpp#L519-L534).|[0, 21]|
|`Maximum_Choked_Commands`|Maximum choked commands. Default `14` since the forty-fifth round (was `21`): up to 14 choked, every command fits in one packet as a new command; from 15 the rest go in backup slots with faked packet drops, and from 22 they are lost, which rubber-bands (`COMMANDS LOST` in the log).<br>Cut short when the [teleport condition](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/server/player_lagcompensation.cpp#L431-L436) is reached, which is what breaks RTT lag compensation.|[0, 21]|
|`Break_Lag_Maximum`|The longest packet group (in commands) still worth using to break lag compensation. If reaching 64 units needs more commands, no break is attempted: short groups of 4-7 commands, lag compensation intact. `7` breaks from about 940 u/s at 100 tick, `14` from about 470 u/s. Default `0` (since 20 Nov): learn between 7 and 14 per session from enemy hits on me at 450-940 u/s, where the two differ. Values over 14 are not recommended: a 21-command group fills a whole packet (15 new + 7 backup commands), and in testing it rubber-banded. The best value changes with the opponent: against BY Insomnia, whose cheat predicts my packets, 8+ command breaks were hit 20.7% against 13.4% intact; against noctorix intact lag compensation under 940 u/s took 11 head hits in 60 of his shots (18%), broken at 940+ u/s 4 in 290 (1.4%). The log shows `BREAK LAG` lines every 10 booked shots. Since the forty-fourth round it also learns per opponent: the arm is drawn for the enemy who shot at me in the last 3 s, from his own hits on me (starting from the pooled numbers); `BREAK LAG -> against #N` lines. The default really is `0` now (the code had still created it as `7`).|[0, 21]|
|`Lag_Exploit`|Only with `Alternative 1`. Each packet group is choked to a random length between `Lag_Exploit_Minimum` and `Maximum_Choked_Commands` (a new length per group), with no send at 64 units and no `Cover_Lag`. While moving, every packet carries the player far past 64 units: the server can't move him back to an old record, the enemy can only predict, and the random length stops him from working out the packet rhythm. No more than 21: the engine sends at most 15 new and 7 backup commands per packet, and extra ones would be lost. A shot still goes out at once and starts a new group. In the menu (Presets page).<br>Off by default: not tested in the game. At equal speed, breaking with 14+ commands got fewer head hits than intact lag compensation (8.7% vs 20.1% at 300-600 u/s, see `Break_Lag_Maximum`), but the sample is small (23 shots); long groups while standing were never tested. Compare in the log (`LAG EXPLOIT -> on/off`).|[0, 1]|
|`Lag_Exploit_Minimum`|The shortest packet group with `Lag_Exploit 1` (in commands).|[1, 21]|
|`Body_Aim`|Aim at the body (stomach, otherwise chest), which doesn't depend on the target's desync.<br>0 - head only;<br>1 - body only;<br>2 - body after `Body_Aim_Misses` head misses on the target (reset on a head hit or a kill);<br>3 (default) - per enemy: head or body, whichever took more health per registered shot at a record (each side starts with a prior worth 2 shots: head 20, body 15 per shot; old results fade every 30 shots).<br>Body misses don't advance the bruteforce.|[0, 3]|
|`Body_Aim_Misses`|Head misses before switching to the body in `Body_Aim 2`.|[0, 2147483647]|
|`Body_Aim_Lethal`|Aim at the body (stomach or chest, whichever does the most damage) if the predicted damage (`Autowall` with armor, as for `Autowall_Minimum_Damage`) is at least the target's remaining health.<br>Health and armor come from `player_hurt` and reset on `player_spawn`; unknown health counts as 100.|[0, 1]|
|`Autowall`|Shooting through obstacles: a copy of the game's penetration loop `CCSPlayer::FireBullet` (materials, thickness, the round's penetration power and range, damage falloff with distance) along the real bullet path, spread included.|[0, 1]|
|`Autowall_Strict`|1 requires a complete path through known materials, with valid entrance/exit traces. High damage or long distance alone is not a rejection. Unknown surfaces remain conservative. World-only entry and exit filters agree; trace reuse lasts one command.|[0, 1]|
|`Autowall_Minimum_Damage`|Minimum predicted damage for a shot through an obstacle (with the hitgroup multiplier and armor as in `CCSPlayer::OnTakeDamage`: the weapon's armor ratio, a helmet for the head; armor from `player_hurt`, unknown counts as 100 with a helmet; never more than the target's remaining health). Shots without obstacles aren't limited.|[0.0, 3.4028235e38]|
|`Hitscan`|If the chosen point can't be reached even through obstacles (needs `Autowall`), the stomach, chest and legs are tried, and the one with the most predicted damage is taken.|[0, 1]|
|`Hitscan_Time_Limit`|Time limit (ms) for the aimbot's target scan per command: after it, the remaining targets only get their main point tested (one trace), without `Body_Aim_Lethal` and the `Hitscan` points (up to 20 traces per target). 0 - no limit. Scan time is written to the `PERF`/`SPIKE` lines (`aim scan`).|[0.0, 3.4028235e38]|
|`Cover_Lag`|Only with `Alternative 1`. Between two packets the server keeps the player where the last packet put him. If the player is now hidden from every enemy but will be visible in two ticks, the packet is sent at once (the server leaves the player behind cover). If the player is visible but the last packet's spot is hidden, commands are choked up to `Maximum_Choked_Commands` instead of sending at 64 units: the open ground is crossed while the server still has the player behind cover. In the open, nothing changes.|[0, 1]|
|`Extrapolate`|If no record can be shot: a target whose last update moved him more than 64 units (lag compensation broken, the server keeps him at his current position) is shot with a lead. The pelvis is moved along his velocity (with gravity) by the update's age plus my latency, rounded down to a whole number of his choke cycles. Paths that run into the world are skipped. Needs `Target_On_Simulation` 2 or 3 (otherwise the main scan shoots such targets). In the log: `EXTRAPOLATED N ms`.<br>On by default (after the 22:14 log: against a target breaking lag compensation on almost every update, nothing fired without it). It used to be off: against sexregation, 142 such shots did 5.7 damage per shot and no kills (record shots: 14-24). On a headshot-only server (`Headshot_Only`) the head is led instead of the pelvis. There is no pause (cooldown) after failed predictions. The time from the enemy's update to my shot is taken from the server's clock (my tickbase minus his simulation time), not from latency; the `PREDICT` line in the log shows both estimates.|[0, 1]|
|`Extrapolate_Minimum_Confidence`|Minimum computed probability of the chosen number of packet cycles before the shot arrives. From the 00:47 session: predictions under 70% hit 0/5, 70-84% 2/9, 85%+ 6/12. Default 0.75; the Aggressive / Safe presets set 0.65 / 0.85.|[0.0, 1.0]|
|`Extrapolate_Mode`|How a target who breaks lag compensation is led. `2` (default since the forty-third round): his last 32 packet groups (every length, 1-2 tick packets included) give the chance of every tick his last packet before my shot can come on; his path is simulated tick by tick, each tick is a head point with the measured path spread (along his motion 11%, sideways 20% of the distance covered, up 3 units); the aim point with the best head chance over all of them is taken, and a shot can wait up to 6 ticks for a clearly better moment. Needs 8 of his groups, the old guess runs before that. `1`: the old single guess (`Extrapolate_Minimum_Confidence`). The log line is `PREDICT -> ... distribution ... aim chance`. Since v7.6.33 the model's elapsed time is shifted by 0-4 ticks per opponent: every forecast shot is graded on the packet count his next updates show, and the shift with the best recent log score is used from the third graded shot on (the model under-counted: 2.69 predicted against 3.09 observed over 3,826 graded shots). `PREDICT` and `PREDICT CHECK` lines show `arrival shift`.|[1, 2]|
|`Extrapolate_Minimum_Hit`|`Extrapolate_Mode 2`: fire only when the aim point's head chance is at least this (it is the expected head hit rate per shot). Default `0.04`. Against a random 1-22 tick choke at 870 u/s and ~200 ms the test (`tests/distribution_prediction.cpp`) gets 5.7% per shot at 0.05 (expected 6.1%), firing at 79% of the moments; at 0.08 only 2% of moments qualify.|[0, 1]|
|`Extrapolate_Sync`|`Extrapolate_Mode 2`: hold a shot at a lag-compensation breaker for his next update when his packet groups are long enough that a shot fired the moment that update arrives most likely still finds him on it (the server keeps him there until his next packet). Holds while that is 50%+ likely and twice the chance of firing now, at most his mean group + 5 ticks (0.35 s). Against short groups (shorter than my round trip) it never holds. Default `1`. In the log: `sync: N% still at his next update[, held N ms for it]` on PREDICT lines.|[0, 1]|
|`Extrapolate_Maximum_Distance`|Optional head-forecast range cap in units. Default 0 removes the extra cap; the final predicted point must still be within the native weapon range. Explicit positive caps remain enforced.|[0, 8192]|
|`Hitscan_Point_Scale`|How far from the head's center towards the faces (6 points) and corners (8 points) of its box the `Hitscan` points sit, as a fraction.|[0.0, 1.0]|
|`Adaptive_Point_Scale`|Automatically pulls multipoints towards the center when the packet carried a large move, the choke is long, the velocity is unstable or the record is old; on a stable fresh record `Hitscan_Point_Scale` is left as it is.|[0, 1]|
|`Resolve_Pitch`|Fixes an enemy's fake pitch: the server clamps 180 to +90 (down), but the client receives ~180.09 and clamps it to -90 (up). A networked value in (180, 180.5] is replaced with 90 before animation. The original value is written to the log (`his pitch`). Since 20 Nov there are also pitch arms: for a pitch he holds still, if my head-aimed shots keep hitting his chest or stomach (3 body hits, under a quarter on the head), the next possible server pitch is tried (as received, -90, +90). A fake like -298.8 arrives as 61.2 but the server puts him at -90. It is logged as `PITCH ARM`, and the shot lines show `pitch arm: aimed as ...`.|[0, 1]|
|`Aim_Intersection`|Allows aiming at where the target boxes overlap: damage is dealt, but the `CTakeDamageInfo` of the boxes isn't summed.|[0, 1]|
|`Aim_Height`|Aim point between the lowest corner of the box and the highest.<br>For a tilted box the aim point (the center) can fall outside the box.|[0.0, 1.0]|
|`Angle_X`|Vertical head pitch.<br>Clamped to [-90.0, 90.0] in the server's [`FinishMove`](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/server/player_command.cpp#L208-L222), but what others receive is the pre-clamp value, which gets distorted by normalisation and the client's interpolation afterwards.<br>Number compression differs on `Windows`, turning `179.91206` into `180.08794` when the client receives it.|[-180.0, 180.0]|
|`First_Choked_Angle_Y`|First choked yaw of the body relative to the target.<br>While moving, the resulting difference is limited to [`m_flMaxBodyYawDegrees`](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/shared/sdk/sdk_playeranimstate.cpp#L146); while standing, with no [updates](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/shared/base_playeranimstate.cpp#L816-L817) from `m_flEyeYaw`, it is limited by how far [`ConvergeAngles`](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/shared/base_playeranimstate.cpp#L775-L785) can accumulate, up to the working range.|[-180.0, 180.0]|
|`Second_Choked_Angle_Y`|Second choked yaw of the body relative to the target, used to keep up the [standing difference](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/shared/base_playeranimstate.cpp#L840-L849) ([`m_flLastTurnTime`](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/shared/base_playeranimstate.cpp#L833-L837)) while choking.|[-180.0, 180.0]|
|`Angle_Y`|The fake yaw of the body relative to the target, which the receiver uses to [compute](https://github.com/rom4s/hl2sdk-ep1c/blob/game-cstrike-1/game/shared/base_playeranimstate.cpp#L854-L860) `m_flGoalFeetYaw`. The visible part (the desync) can be seen with `thirdperson;sv_showhitboxes N`, where `N` is the local index, or `sv_showanimstate N`, where `body_yaw` shows the offset.|[-180.0, 180.0]|
|`ESP`|Enemy boxes, known health, name, distance and a live cached head dot. Red means recently visible; yellow means unconfirmed visibility; grey means last seen. Paints through the main HUD, with crosshair fallback only if the HUD hook is unavailable.|[0, 1]|
|`ESP_Weapon`|Show the last received active weapon class. Unknown metadata stays labelled unknown. Default 1.|[0, 1]|
|`ESP_Offscreen`|Edge markers for known enemies outside the camera. Default 1.|[0, 1]|
|`ESP_Last_Seen`|Seconds to retain a dim, age-labelled dormant position. Default 8; 0 disables.|[0, 15]|
|`AA_Exposure_Guard`|Shorten exposed low-speed requested packet groups to four/five commands. Default 1; see conditions above.|[0, 1]|
|`Hud`|Top-right watermark (version, FPS, latency, tickrate), with compact combat readiness, shot results and defense cards underneath. Full diagnostics remain in the log.|[0, 1]|
|`Player_Chams`|Enemy team player models (`models/player/`) are drawn through walls (`MATERIAL_VAR_IGNOREZ`) and tinted: T - orange, CT - blue. My own team (including my own model) is unchanged: the material is shared by the whole team, and `IGNOREZ` makes the model look semi-transparent. Applied immediately and on team change.|[0, 1]|
|`Wall_Alpha`|Opacity of world textures (default 1, opaque; was 0.6, and a fixed 0.25 originally). Under 1 every world surface is drawn in the engine's translucent pass, which costs frame rate. Applied immediately.|[0.0, 1.0]|
|`Wall_Tint`|Color of world textures `"R G B"` (was `1 0.5 0.5`). Applied immediately.|[0.0, 1.0][3]|
|`Hit_Marker`|A hit marker at the crosshair: a cross (white - body, yellow - head, red and larger - kill) and the damage to the right of the crosshair: `-93 head  KILL` or `-35 chest  65 hp` (remaining health from `player_hurt`). Pellets of one shot are summed; new lines appear below and older ones move up.<br>0 - off; 1 - my hits; 2 - also damage I take (in red, below the crosshair).|[0, 2]|
|`Hit_Marker_Time`|How long the damage is shown, in seconds (the cross: half of that).|[0.1, 3.4028235e38]|

|Command|Description|Arguments|
|:-:|:-:|:-:|
|`Get_Priorities`|Prints a lookup table with the identifiers used to set or check the current priority.|`Client`<br>`Index`<br>`Priority`|
|`Set_Priority`|Sets the targeting priority: lower values are picked later, higher values first.<br>Special values:<br>* -2 ("clean" list; ignored by the bruteforce; read as zero);<br>* -1 ("white" list; excludes the index from targeting).|`Index`<br>[1, 64]<br>`Priority`<br>[-127, 127]|

## Offline resolver candidates

The offline resolver policies are included in the current application. Historical candidate binaries have been removed from the working tree.
Set `Resolver_Offline_Mode 1` for pooled history, `2` for per-opponent history,
or `3` for recent per-opponent history. Mode `0` is the default adaptive resolver.
Mode changes reset memorized yaw and angle progression.
The candidates require `Bruteforce 1` and `Bruteforce_Adaptive 1`.

These frozen models were trained on sessions before 2026-11-24 19:37:10.
Their offline evaluation failed the 23/23 target. The recent-history candidate
had five observed non-head outcomes among matching choices.
Frozen model counters are compiled into `Offline_Resolver_Model.hpp`.
Regenerate them with `tests/resolver_offline_replay.py LOG SESSION --export-header Offline_Resolver_Model.hpp`.
The runtime checks cover 51 exported-model choices plus invalid inputs.


V7.6.37 forecast changes: `Prediction_Poses` defaults to 1. Explicit profile
values still apply. The selector uses only built yaw matrices and leaves missing
pose/timing mass unknown. At most one alternative hull-tested path is evaluated
inside the existing command budget: half-turn continuation, or grounded landing
instead of immediate jumping. Six joint timing/path slots and three proposed yaw
centers cap the geometry work. The alternate path has a 25% modeling weight;
this is a heuristic hedge, not measured server probability.

`Extrapolate_Minimum_Hit` remains the positional threshold (default 0.04).
Joint pose scores rank rays and require positive head-first overlap; they do
not add a new absolute confidence floor. `FORECAST SELECT` logs chosen yaw,
path, time and both scores. `FORECAST LEARN` requires a registered differential
contact and its serial-matched `PREDICT CHECK`, both within 1.5 seconds. Since
v7.6.38 the hit groups come from the record that supplied the forecast, moved to
his true position when the shot ran (the check's last packet before it), so no
path-error bar applies. The record must still be in the ring, unchanged. Each
graded check logs `FORECAST GRADE`. Learning keeps separate pitch/context rows,
clears on identity or model changes, and never treats a miss as proof of the
wrong pose. This remains client evidence. Final native timing, obstruction,
spread and geometry checks apply.

V7.6.38 hedge path: computed only after the pose model builds, over the ticks it
reads. The no-jump landing is tried only when the main path jumped again (a
landing over 300 u/s). Half the turn is tried only when it can move him at least
4 units. The hedge is kept only when its probability-weighted RMS distance from
the main path is at least 4 units. Otherwise the main path keeps all six timing
slots. On the ground, the no-jump hedge slows with stock `sv_friction` 4 down to
250 u/s. The main path's auto-jump now leaves the ground, so a grounded start
over 300 u/s follows the game's jump arc.
