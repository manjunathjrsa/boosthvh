# COMPITATOR WARE

Default defense now uses Predictive defense with shared cover/peek sampling; Classic AA is off. The saved default profile matches the compiled settings.

Cover/peek sampling, event-aligned impact feedback and the Classic latency budget are implemented; see [the implementation notes](docs/DEFENSE_SAMPLING_IMPLEMENTATION.md).

The circle strafe now uses a Samoware-style constant-turn simulation search. See [the replacement notes](docs/CIRCLE_TURN_SEARCH.md) for behavior, validation and limits.

The working source and the release CPL identify as **v7.6.1-r12.9.8** (the r12.7.9 combat code plus a visuals pack: per-element ESP, an on-screen event log with miss reasons, local indicators and an optional hit sound), carrying r12.7.9's fire-priority global AA, alternate head points and default extrapolated resolver mode 2; private choked-side selection with independent sent yaw and adaptive high-ping group ceilings; weighted global AA feedback, resolver exploration and curved-path calibration; circle wall recovery and stable tight turns; tighter adaptive circle strafe with longer swept lookahead; latency-aware backtracking, interpolation tick alignment, submitted animation reference and a high-ping packet budget; shared global AA; strict head only at every health level; resolver angles start from their logged rates; shots held until their packet breaks lag compensation; enemies with a frozen simulation time are shot again; slow jumps held while an enemy sees me), with the classic anti-aim and fakelag from the old Segregation source enabled by default (`Anti_Aim_Classic 1`). r12.1 tests the r12 changes one at a time, starting with `Classic_Mid_Choke`. r6 keeps it on while no enemy is sent. r10 learns a fake pitch from close extrapolated passes and remembers it by player name, sends a fake-up pitch, and holds slow takeoffs in sight. r9 keeps the pitch learned for an enemy's fake pitch through round starts. r8 adds 0-2 random extra choked commands past 64 units to the classic fakelag. r7 learns which side each shooter hits less, and lets the resolver learn from shots at lag-comp breakers. The r4 predictive-defense pipeline is still in the build and comes back with `Anti_Aim_Classic 0`. The saved v7.6.1 BEST build remains available for rollback.

- [Current CPL](Release/Compitator_Ware.cpl)
- [Saved BEST CPL](Release/baseline/Compitator_Ware_v7_6_1_BEST.cpl)
- [Baseline configuration and build instructions](docs/CONFIGURATION.md)

The saved BEST CPL remains unchanged, with SHA256 `EE96D26D031CF0C9A7AE500937B75E55514BD7A578EF3F2936C7567846129C43`. The current CPL identifies itself as `v7.6.1-r12.9.10`; its SHA256 is `231D1034FED8C8745B91F7011A29D947223B073BDB65ADE28153CC56D74AA7AE`. The task-start r12.9.9 source, CPL, profiles and memories are preserved at `logs/rollback/20261207-r12.9.9-before-replay-aa-plan/`. The preceding r12.9.8 CPL, task-start source, profiles and resolver memories are preserved in `logs/rollback/20261206-r12.9.8-before-pitch-evidence-fix/`. The previous r12.9.7 CPL and exact task-start source are preserved in `logs/rollback/20261206-r12.9.7-before-aa-evidence-fix/`. The r12.7.9 CPL (`8E82F0C34CC996FA369A23B32F3B6B544C9762E082EB121F16FF2A7E92CC92AE`) is kept in `logs/rollback/20261206-r12.7.9-before-visuals/`. The r12.4 CPL (`649993DC6C5E9A1996FF2D5919172A343DFF05A865B4F995F53E45410814818A`, played 3 Dec 17:58) and its resolver and pitch memory files are kept in `logs/rollback/20261203-r12.4/`. The r12.3 CPL (`0213AAF9027943FDDFE9049C8EB1FF970F3E39BCF6BE09C77660F52EF19D1943`, played 3 Dec 17:30) and its resolver and pitch memory files are kept in `logs/rollback/20261203-r12.3/`. The r12.1 CPL it replaced (`9FCBBEC68440625CF9F478232678D1D8C7B2AC9FF5A8361DB89B7F1B548DCFE6`, played 3 Dec from 17:06) was overwritten without a copy. r12.1 behaviour is r12.3 with `Sim_Stall 0` and `Takeoff_Guard 1`, except that body aim can no longer be turned on. r12.2 was never copied to Release or played. The r12 CPL played on 3 Dec (SHA256 `96FF275F16CD383031E52D6A2D5D21029A6D1E8015D0F8E21A1796A80E3B8479`; the earlier r12 build was `AE16D27542AE83649D89529C08112CAAB8253D2D889EA6D7A3EABF352350A21B`), its resolver and pitch memory files and its source diff are kept in `logs/rollback/20261203-r12/`. The r11 CPL had SHA256 `4F68F431C67B89D5714314420CA8A12ADA39C9F76DB45234794B0E43387BF1C2`. r10.3 was `7C7E30D8656DCA22FA159FFE0B878CF8D55D37218BBB69025E18368C4380C4AA`. r10.2 was `9A63769F717F8FFB1ADFA90E28E181AC42DEA19FCA77A873196A2C78658B1BBB`. r10.1 was `7437CC9051819002417BB97F2338A0DDE621A6B7EA0B413CC1BAE31506B353AE`. The first r10 build (`F38D794F820A3230CA4389649A22A4FCC1A65AA4F3BE3883DD3E4DF39CA47FF8`) crashed while joining a server. The r9 CPL (SHA256 `4035A5181FB06BAC90BAA68A3E4B261FFD88FB6A0A567351536F7E6D6B13F122`) is kept in `logs/rollback/20261130-r9/`. The r8 CPL (SHA256 `6F9FA687FA4A309A7CBE9288C8568A97D4C75C6B8D076571961421C28E778A6C`) is kept in `logs/rollback/20261130-r8/`. The r7.1 CPL had SHA256 `6948F515740C933E3462B6438DBFD40CC5E20AB545FDC80D3C46865CBD78362A`; it was replaced by the r8 build without a copy. The r7 CPL (SHA256 `983EEE96FADE970C6BB65A98FC85A8E463A04E3237D2A21687A63DC2B8AFB5D0`) is kept in `logs/rollback/20261128-classic-r7/`. The r6 CPL (SHA256 `A1A842CBE77A0215F4F214720970A8F0E0C188CA7599A30FBC5DD60F506C5A48`) is kept in `logs/rollback/20261128-classic-r6/`. The r5 CPL (SHA256 `89DDA897D205AA38F217B26A978E8C0891633C1955E9D7A34BAED280311B3E5E`) is kept in `logs/rollback/20261128-classic-r5/`. The r4 CPL (SHA256 `3577C3410F8D54BE106AF54E170C86058D389D8551E596BB04719AE7C8211346`) was overwritten by the r5 build without a copy; r4's anti-aim is reproduced by the settings line in the r5 section. The r1 CPL (SHA256 `D1BA8EDA443D3247F4C5F60DF5C28A68EEDCDB673D8F7940C5ACFCF5EFEB9613`) and its source are kept in `logs/rollback/20261128-aa-r2/`.

## r12.9.10 - Identity-safe feedback and offline policy gates

[Implementation, results and limitations](docs/OFFLINE_POLICY_R12_9_10.md). Active feedback identity/clock corrections and bounded head-ray capture; forecast/prefix/hybrid control candidates retain baseline defaults after failed or unavailable validation. 63 test groups pass; Win32 Release has zero warnings/errors.

## r12.9.9 - Bounded pitch evidence and stable height trials

[Latest session, confirmed defects and measured verification](docs/LOG_REVIEW_R12_9_9.md). Corrects historical pitch evidence dominating current results and one-result jumps through untested head heights. Head-only policy and existing AA settings are retained. Release/Win32: zero warnings/errors; 58 test groups passed. [Versioned CPL](Release/Compitator_Ware_r12_9_9.cpl).

## r12.9.8 - AA evidence and non-weakening recovery

[Measured percentages, fixes and verification](docs/AA_RECOVERY_R12_9_8.md). Release/Win32: zero warnings/errors; 57 test groups passed. [Versioned CPL](Release/Compitator_Ware_r12_9_8.cpl).

The long r12.9.7 session had 16% head contacts in tracked airborne firing packets; against NIGHT1717 that subset reached 25%. The new default options learn from eligible generated AA commands inside mixed packets and add three-group pitch recovery. A guard prevents side/pitch recovery from weakening an already stronger learned avoidance. Firing packet tags and unknown mass stay conservative. Controlled pitch-family reuse fell from 30% to 18.75%; this is not a live headshot reduction. Head-only offense, movement, angles and send rules are preserved. Restart before loading the new build.

## r12.9.7 - Verified head-point selection and shared AA combinations

[Implementation, baseline results, tests and limits](docs/HEAD_POINT_JOINT_AA_R12_9_7.md). Release/Win32: zero warnings/errors; 55 test groups passed. [Versioned CPL](Release/Compitator_Ware_r12_9_7.cpl).

`Head_Point_Search 1` shares actual point/height/yaw/timing attribution across record and forecast paths, searches bounded interior alternatives with compensated rays, and verifies the selected pose is head-first. Height feedback cannot credit an unused arm, and per-command spread sampling avoids repeated weapon calls. `Classic_Global_Joint 1` learns side/pitch combinations in the four shared movement rows while preserving existing marginals and packet recovery. Both settings default on; 0 restores their prior selection behavior. Movement, packet scheduling, angle values and air model shadow mode are preserved. No live head-hit or defensive gain is claimed. Restart the game before loading this build.

## r12.9.6 - Passive diagnostics and reporting correctness

[Architecture, defects, measurements and remaining issues](docs/ENGINEERING_AUDIT_2026-12-06.md). Release Win32: zero warnings/errors; 52 test groups passed. [Versioned CPL](Release/Compitator_Ware_r12_9_6.cpl).

Slow frames are counted once per frame, reporting epochs reset cleanly, prediction field differences are classified, log IO failures are reported, and snapshot/path inputs are validated. Worker maxima use consistent interlocked accesses. `Runtime_Diagnostics 1` adds bounded passive latency, callback/send cadence, movement consistency and CPU reports. Packet loss remains unknown without verified packet evidence; no live performance gain is claimed. Aim, AA and movement implementations are preserved byte for byte.

## r12.9.5 - Head-only feedback and air model shadow default

Release SHA256: `321D9C6D786FF2200ED931B7F8BFD22ED481EC15B71C83166F6EA38E8C9B74CD`. Win32 Release: 0 warnings/errors. All 50 test groups passed; the final focused rerun also passed after tightening resolver-success feedback. [Versioned CPL](Release/Compitator_Ware_r12_9_5.cpl).

Head-aimed non-head damage no longer earns head-damage credit, resets head-failure history, or restores a resolver angle through the intersection option. Head-only target ordering ignores body-damage history. Actual hurt/kill logs remain factual, and `HEAD OBJECTIVE` separately records registered head success. Targeting and alternate points remain head only.

Claude's pending conservative aim-height policy is retained: the base arm gets six outcomes before exploration, prior weight is four, and switching requires a 0.04 score advantage. The new near-tie regression fails if the margin is removed. The air model defaults to shadow (`AA_Model_Air_Mode 1`), while the global model stays at 2 for other movement rows. Shadow computes proposals but uses the existing air yaw; logs distinguish mixed-mode packets. Movement, packet-send decisions and firing priority are unchanged.

The reviewed r12.9.4 sessions show **5 registered head hits from 239 known extrapolated outcomes (2.09%)**, with another 22 outcomes unknown. Lower position error does not demonstrate good head accuracy; observational AA cohorts do not prove causation. [Review and limits](logs/analysis/20261206-r12_9_5-head-objective-review.md). Gameplay head-hit and defensive gains for r12.9.5 have not been measured.

## r12.9.4 - Extrapolated resolver and recent-curve correction

Release SHA256: `F1A11B2BD470A913624AC882B6DDBE0C0716C5F4124F80CAAC11FC35DB2852BD`. Win32 Release: 0 warnings/errors; 50 test groups passed, including 15 Python cases.

Record-shot memory now has bounded influence on the extrapolated resolver. The pose-aware path can explore a geometrically near-best head candidate while preserving its real score, body-first rejection and budget fallback. A short endpoint curve can refine horizontal prediction only after improving forecasts of already received positions; `Extrapolate_Recent_Curve 0` restores the previous motion inputs. Combat rules are shared across opponents.

[Implementation and replay limits](docs/OFFENSIVE_PREDICTION.md). Validation includes 126 archived Kaise path cases and 34 recent Maxpro cases. Position-replay gains are modest and are not head-hit/kill percentages. The r12.9.3 AA fix, head-only targeting, movement and firing priority are preserved. Capture defaults to both names with `Opponent_Capture_Name "Maxpro,Kaise"`. [Versioned CPL](Release/Compitator_Ware_r12_9_4.cpl).

## r12.9.3 - Correct AA activation after the actual hook

Release SHA256: `0ED44B5B445064B153C0AFCF89101AE1CF4B6BDB8355B0FD3D409A71382B1F7B`. Win32 Release: 0 warnings/errors; 49 test groups passed, including the hooked native animation oracle.

The Maxpro session exposed a deterministic activation error: the AA profile check skipped five bytes, but the existing resolver detour writes six. The new model therefore stayed on legacy fallback for that entire session. The corrected profile excludes the complete detour and retains native-code verification. The oracle now installs the actual project hook before checking the adapter, proves the old guard fails and the new one passes, and rejects code corruption elsewhere. `AA MODEL` logs a precise native-adapter status.

[Maxpro session analysis](logs/analysis/20261206-r12_9_2-maxpro.md): 26 incoming hurt events, 12 head contacts and 12 headshot deaths; our 34 head-aimed shots produced one head kill, five other hits, 20 prediction misses and eight unknowns. Mean position error across 34 prediction checks was 51.3 units. Offensive prediction/resolver changes are outside this activation correction; aiming, movement, packet decisions and Maxpro capture remain as r12.9.2. [Versioned CPL](Release/Compitator_Ware_r12_9_3.cpl).

## r12.9.2 - Maxpro observation capture

Release SHA256: `6F27985B10AFD5988AA20CB0E0436FFE99468C4DD6EEC4B8EBF00DFE9DD339F1`. Win32 Release: 0 warnings/errors; 49 test groups passed, including 12 Python cases.

Focused opponent capture is enabled by default (`Opponent_Capture 1`, `Opponent_Capture_Name Maxpro`, `Statistics_Log 1`). It records received/preserved pitch, yaw, relative yaw, movement and simulation gaps, plus fire/impact/hurt/death events and our estimated historical AA context. A connection binding follows name changes. Float impacts and reconstructed eye positions support offline ray estimates. All controller, aiming, movement and packet rules remain as r12.9.1.

Use [the capture guide and report tool](docs/OPPONENT_CAPTURE.md) after the session. These observations can support testing AA/resolver ideas; they do not reveal the opponent's private code or untransmitted angles. [Versioned CPL](Release/Compitator_Ware_r12_9_2.cpl).

## r12.9.1 - Native standing and moving AA controller

Release SHA256: `A555B7E4E1BCE17899F063CD975E12CEF691CF5BF3194AFF25EDA96D1AA4BCC1`. Win32 Release: 0 warnings/errors; 47 test groups passed (including 8 Python cases), plus the final focused controller/native rerun. [Versioned CPL](Release/Compitator_Ware_r12_9_1.cpl).

The active global classic AA path now evaluates choked yaw sequences with the installed v34 animation rules, including standing still. It separates generated-command processing from submitted observer angles, retains a fixed public sent reference, and applies a candidate only when its conservative modeled separation improves over the existing sequence within a 0.25 ms budget. Four shared movement rows remain; there is no opponent-specific controller state.

`AA_Model_Mode 2` enables verified-profile control (default); `1` evaluates in shadow; `0` restores the r12.9 sequence. Existing firing, aiming, movement and packet decisions are preserved. Optional `AA_Model_Probe 1` captures fresh native cached head boxes without changing animation or rebuilding bones. Native client/server animation math passed 192,000 comparison steps; this is not a measured reduction in incoming headshots. See [implementation, validation and limits](docs/AA_NATIVE_MODEL.md).

The r12.9 CPL and user source snapshot are preserved in `logs/rollback/20261206-r12.9-before-aa-model/`.

## r12.9 - Head aim height learned per enemy; hit speed logged before the slowdown

Resolver (`Aim_Height_Adaptive`, default 1, menu Aimbot page "Learn head aim height per enemy"):

- Evidence (6 Dec, 269 head-aimed record shots that registered): 87 body hits against 51 head hits, spread over every angle, and for the enemies that look down (pitch arm +-90: `petryk`, `darkniger`, `lewai`) the aimed point is exactly the `Aim_Height` point, because the safe-point coverage does not count at pitch 60+ (`Coverage_Weight`). The pitch arms already learn the pose per enemy (`lewai` went from 1 head / 4 chest at +90 to 12 / 8 at -90), but the height of the point on the head box was one global number, 0.90.
- Each enemy and pitch class (level head, looking down) now has three heights for that point: the configured one, 0.15 lower, 0.35 lower. The arm in use is chosen by the head-hit rate of relevant results (the same rule `Resolver_Feedback_Relevant` uses for the angles: a head hit, or a body hit or relevant miss; never a timing or wall miss), with a small exploration term and halving of old evidence at 48 results. A new enemy starts on the configured height, so behavior is unchanged until his results move it; `AIM HEIGHT ->` lines in the log show every change with the counts.
- Only shots whose chosen head point is the height point (point 0) are credited. `MY SHOT` shows `aim height 0.75 (arm 1)`, `point N` for another head point, or the plain setting for extrapolated shots (which are not learned).
- New engine-free `src/aim/Aim_Height_Arms.hpp` with `tests/aim_height_arms.cpp` (simulated enemies: converges to the better arm, stays on arm 0 when it is best, follows a change, bounded exploration, index and NaN safety; three mutations of the learner each fail it).

Anti-aim: no change, and the evidence for one turned out to be an artifact. Being hit slows me (13:06:42: `HURT BY` at speed 263, the `SHOT AT ME` line a tick later at 190), so the speed on `SHOT AT ME` lines is taken after the slowdown and made slow ground movement look like the weak spot (50-70% of enemy shots hit at 10-200 u/s against 26% at full speed). The `HURT BY` speeds, read first, are the same as the misses at every speed above 120 (fast 24% of hits against 24% of misses, 120-200 14% against 14%). The choke-length trend (ground, lagcomp intact: choke 4 hit 34%, 5-7 hit 53%) is already fixed: all the 5-7 samples are r12.7 (54%), and the builds since the latency budget hold the group at 4 at this ping.

- `SHOT AT ME` and `HURT BY` lines now end with `speed before the hit N` (my speed one round trip earlier, from a 128-entry history filled every command), so the next session's anti-aim statistics are not biased by the slowdown.
- Built to `Release/Compitator_Ware.cpl`, 0 warnings, 45 test groups passed, DLL imports identical to r12.8.1. Rollback snapshot: `logs/rollback/20261206-r12.8.1-before-height-arms/`.

## r12.8.1 - MY SHOT log: target stance and aim height

No combat behavior changed. The 6 Dec log (729 shots, 97 of them from the r12.8 build) did not show a defect that could be fixed without guessing, so this revision adds the two fields that the open questions need.

- `MY SHOT` lines now carry `his stance standing|crouching|unknown, aim height 0.90`. The opponent's complaint that shots hit his chest rather than his head cannot be settled from the old log: 84 of 162 head-aim hits landed on the chest, at every range (32 chest against 28 head under 600 units), which does not fit a height error because 0.9 is already near the top of the head box. A crouching target (head about 18 units lower) would fit; the new field shows whether chest hits cluster on crouching targets, and the height field lets a session at another `Aim_Height` be compared directly.
- Findings that did not need a code change: extrapolated shots hit 7% against 47% for lag-record shots whatever my own state (the earlier air/ground gap came from air shots being the extrapolated ones); through-wall shots hit 40%, better than open shots (22%); the bursts of prediction errors (up to 100% of snapshots) happen while spectating (move type 10) after a death. The `tick delta -1..-3` bucket (3% hit) is one opponent (125 of 142 shots), not a timing fault. Enemies hit me more often while I move slowly on the ground (50-70% under 200 u/s against 32% standing), but the speed is sampled when the shot event arrives, so a hit that slows me may be producing part of that; do not tune on it without the speed at the time of the shot.
- Built to `Release/Compitator_Ware.cpl`, 0 warnings, 44 test groups passed, DLL imports identical to r12.8. Rollback snapshot: `logs/rollback/20261206-r12.8-before-shot-stance/`.

## r12.8 - Visuals pack: per-element ESP, event log with miss reasons, local indicators, hit sound

Combat, anti-aim, resolver and movement code are unchanged from r12.7.9; this patch only adds things to draw, one tone to play, and the settings that control them. The r12.7.9 session of 6 Dec (632 finalized shots, `Release/Compitator_Ware_Log.txt`) was analysed first, to decide where not to touch anything (see "Findings" below).

**ESP elements.** `ESP` stays the master switch; each element now has its own: `ESP_Box` (0 off, 1 corners, 2 new full outlined box), `ESP_Health` (0 off, 1 bar, 2 bar with the number on it), `ESP_Name`, `ESP_Weapon`, `ESP_Info` (health and distance line), `ESP_Skeleton`, `ESP_Head_Dot`, `ESP_Flags` (LC / CHK / DUCK / LOCK / PITCH), `ESP_Offscreen` (arrows), `ESP_Snaplines` (new, off by default: a line from the bottom of the screen to each enemy's feet) and `Bullet_Tracers`. Defaults reproduce the r12.7.9 look, except that the health bar is now colour-graded continuously from red through amber to green instead of three steps. Console values outside a style's range are clamped.

**Event log** (`Event_Log`, `Event_Log_Time`, default on, 6 s). A feed at the top left, newest at the bottom, sliding in and fading out: `Hit lewai in the chest for 27 (73 hp left)`, head hits in yellow, `Killed lewai - head, 109 dmg`, `lewai hit you in the chest for 27`, `Killed by lewai - headshot`, and `Missed lewai due to prediction error` / `resolver` / `lag record timing` / `wall penetration` / `spread`. Pellets of one shot merge into one line, and the kill event converts the hit that caused it instead of adding a second line. Hits come from the `player_hurt` events the hit marker already reads; misses come from the existing shot classifier, so they say what the log file says. Unknown results (no feedback, or I died first) are not shown. Nothing is added to the log file.

**Local indicators** (`Indicators`, default on). A panel at the left with lag compensation (`BROKEN` in green when my last sent packet moved more than 64 units, otherwise the distance in red when I am fast and amber when I am slow), choke with a bar, ping, speed with a bar, and fake duck / double-tap charge. When on, it replaces the old `FD` and `DT` text lines.

**Hit sound** (`Hit_Sound`, default off). A short synthesized tone when my shot hurts someone: 800 Hz for the body, 1800 Hz for the head. It is generated on the first hit into static buffers (no embedded audio) and played through the existing commentator sound thread, so the game thread does not wait for the audio device. Kills are left to the commentator.

All new settings are rows on the Visuals page, are saved and loaded by profiles like the others, and are listed in `docs/CONFIGURATION.md`.

**Findings from the r12.7.9 session log** (client observations, not server-authoritative; nothing below was changed):

| | Shots | Any hit | Head |
|---|---|---|---|
| Record (fresh) | 91 | 48% | 14% |
| Record (stale) | 138 | 38% | 17% |
| Extrapolated (no record) | 403 | 7.2% | 1.8% |

64% of my shots are extrapolations at about 250 ms against targets that break lag compensation, at a ping of 173-219 ms. The 401 prediction checks show no systematic bias (mean error along motion +6 units, sideways +3.6, against absolute errors of 28 and 30), so the loss is timing and steering uncertainty, not an offset a constant could fix; there is no extrapolation-time, range or target-speed cutoff past which shots stop hitting (2-14% in every bucket). Extrapolated shots used resolver angle 0 on 88% of attempts and the angle barely matters there. Shots at records with the learned `aimed as -90` pitch arm turned 6 of 7 hits into head hits, against 8 of 27 without it, which is the per-player pitch learner doing its job. Incoming: 215 of 790 shots hit me; in the air with lag compensation broken 21.5% (557 shots), on the ground with it intact 44% (standing 35%, slow walking 57%). 61 of my 73 deaths were headshots, all 21 air deaths among them. The ground-and-slow case is where the anti-aim is weakest, but changing it needs a live A/B session, not a log replay.

**Checks.** Added `tests/visuals_overlay.cpp` (health colour continuity and range, pellet merging, hit-to-kill conversion, stale and cross-player kills, expiry and fade, ring wrap, miss parsing, indicator tones and hostile inputs, NaN/Inf built from runtime bits) and `tests/hit_sound_wave.cpp` (WAV header, sizes, no click at either end, decay, pitch by zero crossings, argument rejection). Both were mutation-checked: breaking the byte rate and removing the attack ramp each make them fail. They found one real bug before it shipped: `std::isfinite` is folded to true under the build's `/fp:fast`, so the new code uses the same exponent-bit test as `Prediction_Time_Finite`. All 43 offline groups plus the Python tests pass (`logs/build/V7_6_1_R12_8_CHECKS.log`). Release/Win32 built with zero warnings or errors (`logs/build/V7_6_1_R12_8_BUILD.log`), and the new CPL's import table is identical to r12.7.9's (no new DLL or function). Static analysis (`clang --analyze`, `-Wuninitialized` and related warnings) over the whole project found nothing but an already length-checked `strcpy`. The overlays could not be run in-game from this environment; their layout is unverified on screen.

A startup line `SETTINGS -> N registered of 512 ... D dropped` was added at the end: the menu and profiles only know settings that fit in the 512-entry table (about 380 are used), and a dropped one would otherwise fail silently. The previous r12.7.9 CPL, memories and source patch are preserved at `logs/rollback/20261206-r12.7.9-before-visuals/`. The game was already running when the build finished, so `Release/Compitator_Ware.cpl` and `Release/Compitator_Ware_r12_8.cpl` are the first r12.8 build; copy `build/review/r12-8/Compitator_Ware.cpl` over them after closing the game, and start a fresh session. The crash dump `Steam_2026_12_05__17_23_36_582.mdmp` (read access violation inside `engine.dll`) was produced by the abandoned r12.14 build (module timestamp matches `logs/rollback/20261205-r12.14-before-fire-fix`), not by the current line.

## r12.7.9 - Remove defensive firing delay and recover alternative head points

The r12.7.8 session beginning 6 Dec at 12:06:11 contains 11 finalized aim attempts, one head kill, eight prediction misses, one timing-labelled miss and one unconfirmed outcome. Seven shots were explicitly held for 3-5 commands by the defensive shot-break hold. The weapon-ready scanner also logged long gaps with ray, motion, confidence and obstruction rejections. Submitted aim commands had about 10-11 ms delivery delay; the reported firing symptom is therefore not explained by a long serialization queue alone. Petryk produced 58 incoming event bundles, three head contacts and three headshot deaths. These are short-session client observations, not a controlled defense-rate comparison. Snapshot: `build/review/firing-latest-session.txt`.

Global AA now bypasses the pre-scan shot-break hold, including a saved nonzero `Shot_Break_Hold` value. The default legacy hold is also changed from 5 to 0. The aim scan can run as soon as its existing weapon/input gates permit instead of waiting for a speculative future LC break. Explicit legacy holds remain available outside global AA. Native cooldowns, ammunition checks, the confidence thresholds and obstruction tests are retained.

The previous extrapolated-resolver exploration was implemented for mode 2 while the default and played sessions still used mode 1. The default is now mode 2 so fresh sessions use its separate table and bounded exploration trials. `AIM POLICY` and periodic `AIM DETAIL` report the actual current mode. An explicitly loaded old profile can still select mode 1; startup/runtime mode diagnostics identify that case. Head-only policy remains enforced.

Forecast shooting now tries the configured point and up to four other interior heights in the same resolved head box. Each candidate receives recoil/spread compensation, a mandatory head-first model ray, weapon-range validation and the existing world-obstruction check. The center fallback receives one opportunity even after the soft scan budget; further points respect that budget. A body-first preferred ray no longer rejects the target without checking a clear head-center alternative. Experimental pose-mixture geometry retains its single selected hypothesis. No body aim or blind-through-wall fallback is introduced. `AIM DETAIL` counts forecast points and accepted alternatives; `AIM BLOCK COUNTS` reports overlapping per-reason counts across weapon-ready scans.

For three new packet groups after a compatible head hit, the shared movement row briefly biases side selection away from the captured historical exposure. The recovery target is derived from negative/positive duration mass with unassigned time retained as neutral; it does not declare a majority side to be the exact hit pose. Recovery is blended with the ordinary pooled risk and consumed once per packet selection. The standing/moving/ducking/air rows remain global, and the existing public-yaw mapping, pitch values, movement and packet rules are retained.

All 42 offline groups passed (`logs/build/V7_6_1_R12_7_9_CHECKS.log`), including saved-hold bypass, arm-obscured preferred point versus clear head-center geometry, and the three-group global recovery lifecycle. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_9_BUILD.log`); the suite retains its existing unused-variable warning. Audit: `build/review/r12-7-9-audit.json`. The pre-scan movement and packet code is unchanged. Live firing availability and headshot reduction for this patch have not yet been measured.

The previous r12.7.8 CPL, memories, source patch and then-untracked files are preserved at `logs/rollback/20261206-r12.7.8-before-fire-priority/`.

The verified build is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_9.cpl`. Load it in a fresh game session so the new resolver default takes effect.

## r12.7.8 - Independent sent yaw and private global side selection

The saved r12.7.7 session beginning 6 Dec at 11:26:46 records 109 incoming event bundles against petryk, 11 head contacts and ten headshot deaths. Seven head contacts were logged with broken lag compensation and four with intact lag compensation. Global duration-weighted feedback is reaching the learner, including eligible portions of mixed firing/movement windows. Raw `my anti-aim angle ... none` refers to the separate pattern-history field and is not proof that classic AA was disabled; the same lines show the actual classic pitch/yaw settings. Snapshot: `build/review/defense-latest-session.txt`. These observations are not authoritative per-bullet probabilities.

In the prior global yaw mapping, the same selected side multiplied the choked offsets and sent offset. The sent command therefore directly encoded that side in the formula. Global mode now keeps sent yaw at base plus the configured sent offset for both sides. The opposite choked family reflects the existing offsets around this reference. With defaults, the positive-side choked offsets remain 46/136 degrees; the opposite family becomes 44/-46 degrees; both send -135 degrees relative to the held base. Choked phase still swaps once per packet. Sent yaw is algebraically independent of both hidden side and phase. This does not establish that other animation fields conceal every pose cue.

The hidden side now draws once per packet from the four shared movement rows, starting at 50/50 and remaining within 30-70 percent based on pooled side risk. Pitch uses the existing separate draw and signed values. Original-input packet latching keeps repeated processing from redrawing choices. No opponent identifier selects these decisions. Manual/invert and non-global behavior retain their previous yaw mapping; firing/view-preserving commands remain on their existing paths. This is command/animation sequencing: it does not send an arbitrary head coordinate or remove the server's hittable head hitbox.

At native round-trip latency of at least 120 ms, the fast-movement ceiling now allows the estimated 64-unit crossing plus two or three commands, bounded by the explicit minimum/maximum. At 1,250 u/s and 100 Hz this gives an 8-9 command ceiling instead of an unconditional 21; the actual displacement rule can send earlier. During a high-ping group, the ceiling may shrink if current movement changes, using the same latched draw; it never lengthens the group. A stopped group can therefore flush at its short budget rather than wait for an old fast-movement limit. Low-ping behavior, explicit configured minima, actual displacement reporting and forced shot-send rules remain. A flushed packet is not automatically labelled as breaking lag compensation.

`AA PRIVATE` and the incoming-state formatter report the actual global offsets, selected side, phase, ceiling and prior submitted displacement. No offensive aim/resolver or movement source is changed in this patch. Audit: `build/review/r12-7-8-audit.json`. All 42 offline groups passed (`logs/build/V7_6_1_R12_7_8_CHECKS.log`). An additional focused check (`logs/build/V7_6_1_R12_7_8_POSE_MODEL.log`) verifies that identical advertised final yaw retains distinct terminal feet estimates for both choked families across seed angles, phases and rates in the existing client moving-animation model. This is not an authoritative server head-geometry test. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_8_BUILD.log`); the offline suite retains its existing unused-variable warning. In-game headshot reduction is unmeasured.

The previous r12.7.7 CPL, memories, source patch and then-untracked files are preserved at `logs/rollback/20261206-r12.7.7-before-private-aa/`.

The verified build is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_8.cpl`. Load it in a fresh game session.

## r12.7.7 - Combat corrections from the lewai and petryk session

The r12.7.5 session beginning 6 Dec at 10:52:13 logs 262 aim attempts against lewai, eight head contacts/kills (3.05%), 20 deaths, and 22 incoming head contacts. Annotated record attempts hit the head 8/30; extrapolated attempts hit it 0/231, with ten non-head contacts. Against petryk (the logged spelling), 35 attempts produced five head contacts/kills (14.29%) and two deaths; annotated records hit the head 3/12 and predictions 2/23. Prediction checks report mean feet error of 45.2 units for lewai and 78.3 for petryk; mean absolute sideways error was 28.5 and 36.2 units respectively. These are client observations and checks, not server-authoritative bullet probabilities. The saved session is `build/review/opponents-latest-session.txt`; counts are in `build/review/lewai-petryk-analysis.json`.

The extrapolated resolver used angle 0 on 210 of lewai's 231 predicted attempts. Trajectory misses correctly did not count as yaw failures, but the active index also stayed fixed until a confirmed outcome moved it. Selection now uses separate bounded exploration-trial counts alongside confirmed head/body evidence and the existing record-angle prior. A fired forecast or a body-first rejected pose advances exploration at most once per original input and target; rejected probes cannot pin selection indefinitely. Prediction misses still do not manufacture confirmed yaw failures. Slot/session resets clear the new trial data, and disabling adaptive resolution retains the previous selection behavior.

Distribution-mode lead calibration now samples the simulated horizontal path at the corrected fractional tick, with enough traced future points for positive correction. Previously it translated every hypothesis along the initial velocity even when the path curved. Vertical phase is retained because calibration learns only horizontal error. The no-new-packet hypothesis remains exactly at the latest known position, and zero-packet checks no longer teach a moving-time correction. Feedback projects error onto the predicted endpoint tangent instead of the initial tangent. The existing curve fitter remains unchanged. The isolated endpoint-fit replacement replay did not establish a consistent improvement and was not included; audit results are retained in `build/review/r12-7-7-endpoint-replay.json`.

Global AA capture retains eligible duration separately for standing, walking, ducking and air, with side/pitch exposure within each row. A movement transition no longer discards all usable feedback. Firing, manual/unsupported/legacy portions remain unassigned; missing time is never normalized into extra evidence. Complete compatible history is still required, and all weighted rows are validated before policy mutation. Shared yaw responds only when the current side has exposure and its weighted risk exceeds the alternative. The active policy still contains four shared rows and no opponent-specific AA selection. Legacy whole-window learners retain their strict classification. `GLOBAL DEFENSE` reports each trained row and its eligible mass.

The existing shot-break hold now projects horizontal displacement along the observed local bhop turn, bounded by the established turn-rate limit. A straight-line projection could incorrectly predict that the forced send after a shot had crossed 64 units. Standing/straight cases retain their previous calculations, and existing hold/configured choke ceilings remain enforced. This is a local forecast correction, not a claim that every submitted packet breaks server lag compensation.

All 42 offline groups passed (`logs/build/V7_6_1_R12_7_7_CHECKS.log`), including mixed-window AA mass/exclusions and atomic validation, resolver exploration without outcome pollution, duplicate-input trial guards, corrected curved-path sampling, exact no-packet positions and the curved 64-unit boundary. Existing head-only and firing-availability checks passed. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_7_BUILD.log`). The offline suite retains its existing unused-variable warning in `distribution_prediction.cpp`; its invalid-time test now supplies runtime NaN bits under the release floating-point flags. Audit: `build/review/r12-7-7-audit.json`. No new confidence floor or optional wait is introduced; the movement controller is unchanged. Live head-hit, headshot-death and win-rate improvements for this patch remain unmeasured.

The r12.7.6 CPL, memories, source patch and then-untracked files are preserved at `logs/rollback/20261206-r12.7.6-before-lewai-petryk/`.

The verified artifact is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_7.cpl`. Load it in a fresh game session.

## r12.7.6 - Circle-strafe wall recovery and stable tight turns

The saved r12.7.5 session snapshot contains 45 completed circle reports covering 18,756 commands. Budget stops occurred on 386 reported commands (2.06%); 2,539 selected paths still had a predicted obstruction (13.54%). The r12.7.4 reports had 8.05% budget stops. These are different sessions/routes and controller counters, not a controlled collision-rate comparison. The snapshot and previous CPL are preserved at `logs/rollback/20261206-r12.7.5-before-circle-recovery/`.

Below the capped air-wish speed, every old candidate used the same view-relative launch. Trying a different side or strength therefore did not produce a different initial direction when stuck. Recovery now checks eight distinct launch offsets and gives alternative launches a shallow forecast turn so they can move away from the nearby wall before circling. A first-step speed check rejects braking launch choices in the local model. The transition to velocity-relative steering also uses a small rounding margin, preventing a velocity just below 30 due to floating-point rounding from remaining in launch mode.

A selected tight turn now waits for six consecutive complete, clear normal-turn predictions before returning to normal curvature. During that interval the retained tight path is traced again each command. If it is blocked or unverified, the already-checked clear normal path wins immediately. This reduces early widening at an obstacle without trusting stale clearance or forcing an unchecked curve.

`CIRCLE ADAPTIVE` adds low-speed escape and zero-clearance counts plus the last selected path's failure reason (1 solid start, 2 invalid trace, 3 wall, 4 ceiling, 5 landing remainder) and launch offset. Trace/time bounds, the existing bind, ordinary Space bhop and fake-duck input remain intact. `Copy_Command.hpp` is byte-for-byte unchanged against r12.7.5; the ordinary movement/input-helper prefix of `Strafe.hpp` is also unchanged. Combat selection, firing and global AA are untouched by this patch.

All 40 offline groups passed (`logs/build/V7_6_1_R12_7_6_CHECKS.log`). Added regressions reproduce low-speed wall trapping, verify actual alternative launch output, exercise intermittent clear predictions without releasing the tight turn, and reject a retained curve as soon as its fresh check fails. Existing speed-retention, obstacle, floor/ceiling and incomplete-budget tests also pass. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_6_BUILD.log`). The offline suite retains its existing unused-variable warning in `distribution_prediction.cpp`. Audit: `build/review/r12-7-6-audit.json`. Live collision improvement for this patch is unmeasured.

The verified build is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_6.cpl`. Load it in a fresh game session.

## r12.7.5 - Earlier obstacle checks and tighter circle turns

The r12.7.4 session beginning 6 Dec at 10:28:54 includes 14 completed circle reports covering 5,742 commands, 462 budget stops (8.05%) and 104 direction reversals. Reported controller times stayed below its 0.45 ms trace-launch deadline, indicating trace-count exhaustion in those reported stops. These counters are not wall-contact counts; the player reported hitting walls and objects. The complete log snapshot and prior artifact are preserved at `logs/rollback/20261206-r12.7.4-before-circle-collision-fixes/`.

The old controller limited turns to a wish projection of at least zero and at most 30 units of impulse. On the existing Source air-acceleration model, the capped add-speed check permits an impulse up to twice that cap with a backward projection while still retaining horizontal speed. The new stronger candidates use that range when native acceleration permits, with an additional low-speed angular bound. Full-speed-gain steering remains the first choice in clear space; tight turns are selected when they offer a clear route around an obstacle. Tests verify speed retention using the actual acceleration calculation, including friction 0.25 seen in the session, rather than imposing constant velocity in the forecast.

The forecast horizon grows with speed from 240 ms to 480 ms, bounded to 64 ticks. Four-tick hull envelopes include the horizontal/vertical deviation of the predicted curve from each swept chord. Clear envelopes save trace work; geometry contact triggers exact per-tick hull refinement, including the existing landing/remainder sweep. Padded-envelope contact alone cannot force a reversal. Eight candidate paths prioritize tighter current-direction and opposite-direction escapes before shallow alternatives exhaust the budget. A shared 96-attempt cap and the existing 0.45 ms trace-launch deadline bound the work; incomplete forecasts remain incomplete. At 1,300 u/s and 100 Hz, the clear-space regression verifies at least 450 ms of lookahead with fewer than the old 24 hull queries.

`CIRCLE ADAPTIVE` now also counts tight turns and selected paths that remain blocked. The bind, normal Space-bhop branch, input helpers, jump rules, hold-to-fake-duck, global AA and firing behavior are preserved. `Copy_Command.hpp` is byte-for-byte unchanged against r12.7.4. The forecast still uses the project's existing gravity/jump assumptions, and an obstacle with no physically reachable escape can still be hit.

All 40 offline groups passed (`logs/build/V7_6_1_R12_7_5_CHECKS.log`). Expanded circle regressions cover tighter-turn speed retention, a front-wall escape, conservative envelope refinement, longer high-speed lookahead, friction variations, floors, ceilings and incomplete budgets. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_5_BUILD.log`); the test suite retains its existing unused-variable warning in `distribution_prediction.cpp`. Scope and build audit: `build/review/r12-7-5-audit.json`. Live collision reduction is not yet measured.

The verified build is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_5.cpl`. Load it in a fresh game session.

## r12.7.4 - Adaptive circle strafe

The existing hold bind (`Circle_Strafe_Key`, C by default) now runs adaptive circle steering. `Adaptive circle strafe` replaces the old menu entry; configuration names and bind ownership remain compatible. The accumulated-yaw / squared flat-path correction controller is removed. Each command constructs its wish direction from current velocity, replicated air acceleration, weapon movement speed and surface friction. Low-speed starts accelerate towards the view first. Airborne wishes avoid backward acceleration; shallower turns limit add-speed instead of forcing a braking yaw.

A short tick-by-tick forecast checks the local standing/ducked player hull using the existing player-solid mask, including player clips. It models horizontal air acceleration, vertical motion, landings and another hop. Descending floor contacts check the remaining horizontal sweep before the next hop; walls and ceilings reject that candidate. Up to six paths compare full or reduced turning in the current or opposite direction. Full-strength clear paths are preferred; a reversal needs more verified clearance, and open space restores full strength. All candidates share at most 72 hull attempts. New trace launches stop after 0.45 ms; an individual native trace can exceed that deadline. Budget exhaustion remains incomplete, never a claim that the untested path is clear.

Only the held-circle movement branch is replaced. The ordinary Space-bhop branch, input gating, jump behavior, hold-to-fake-duck, packet rules, global AA and firing logic are preserved. No edge-stop behavior, automatic ducking or camera steering is added. Lifecycle/command gaps reset the controller, and repeated processing of one input reuses its movement output. `CIRCLE ADAPTIVE` logs direction, strength, verified clearance, hull attempts, reversals and elapsed work. The forecast retains the project's existing 800 gravity and 301.993377 jump-speed assumptions; it is a local estimate, not a guarantee of avoiding every collision on a modified server.

All 40 offline groups passed (`logs/build/V7_6_1_R12_7_4_CHECKS.log`), including new tests for open-air speed retention across tick rates/speeds/acceleration settings, shallower turns, obstacle-driven reversals, restoration in clear space, floors, ceilings, blocked paths, nonfinite inputs and shared trace/time exhaustion. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_4_BUILD.log`). The suite retains its existing unused-variable warning in `distribution_prediction.cpp`. Scope audit: `build/review/r12-7-4-audit.json`. In-game movement and performance results have not been measured.

The verified artifact is installed at `Release/Compitator_Ware.cpl`, with a versioned copy at `Release/Compitator_Ware_r12_7_4.cpl`. Load it in a fresh game session. The previous r12.7.3 CPL, memories, source patch and then-untracked files are preserved at `logs/rollback/20261206-r12.7.3-before-adaptive-circle/`.

## r12.7.3 - Backtrack delivery timing and high-ping packet budget

Backtrack command ticks now round simulation time and interpolation separately. Subtracting the interpolation ticks then recovers the intended simulation tick; rounding their sum could select an adjacent tick. Record correction checks use the same quantized interpolation. This follows the general [Source lag-compensation reference](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/server/player_lagcompensation.cpp), rather than asserting the custom v34 server has identical internals. The existing one-second history ceiling and 200 ms correction tolerance remain assumptions; no server cvar address is invented or interpolation setting forced.

The scanner preserves its first two usable records and can add two valid snapshots closest to the estimated correction window. Model/layout checks, newest-only recovery and lag-compensation break boundaries remain enforced. Extra records get at most two head points each and respect the scan time budget. Previously all eight penetration probes could be spent on the newest snapshot before an older clear point was tested. The probe order now tries the best point from each selected record while budget remains, then fills by the existing score, with the same eight-probe maximum. `AIM DETAIL` reports extra history records and older record probes.

`Classic_Latency_Budget 1` is enabled by default and exposed as `Classic: high-ping packet budget`. With global classic AA and mid-choke enabled, native outgoing plus incoming latency of at least 120 ms activates a bounded queue heuristic using measured variation. The original four-command floor and explicit minimum/maximum settings are retained. For standing/walking at 100 Hz, 180 ms measured round trip without jitter gives four or five choked commands; 215 ms gives four. The 60 ms queue allowance and 250 ms combined budget are local heuristics, not network guarantees. Low-ping behavior and the existing fast displacement-break path retain their original cap. Shot-triggered sends and hold-to-duck behavior retain their existing rules. The global four-row AA selection remains shared across opponents.

The local animation eye-angle reference now commits from the final serialized command after message submission, instead of the earlier intended send decision. Failed serialization, missing final-command context and nonfinite angles do not commit a fabricated reference. This improves local reference attribution; submission is not server acknowledgement, and client interpolation does not directly control the server's animation or hitboxes.

All 39 offline groups passed (`logs/build/V7_6_1_R12_7_3_CHECKS.log`). New regressions exercise the adjacent-tick error, correction-window selection, discontinuity/newest-only barriers, older-record probe starvation, high-ping limits, low-ping/fast-path preservation and final-command animation commits. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_3_BUILD.log`). The offline suite retains one existing unused-variable warning in `distribution_prediction.cpp`. Audit: `build/review/r12-7-3-audit.json`. Head-only targeting and existing fire availability checks passed. Live headshot and win-rate changes have not been measured.

The verified build is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_3.cpl`. Load it in a fresh game session. The r12.7.2 CPL, memories, source patch and then-untracked files are preserved at `logs/rollback/20261206-r12.7.2-before-latency-backtrack/`.

## r12.7.2 - One shared AA policy across opponents

`Classic_Global_Defense 1` is enabled by default and exposed as `Classic: shared global defense`. The active policy contains four shared rows for standing, walking/moving, ducking and air. Opponent identities, names and slot numbers do not select or own those decisions. Compatible events from every shooter update the same movement row. New players and connection resets do not clear this global evidence. The personal selected-side state introduced in r12.7.1 is removed. Existing per-opponent diagnostics and optional legacy learners remain outside the active global selection path.

The two existing signed fake pitches are mixed from the first supported packet, starting at 50/50 and retaining 30-70 percent selection bounds as pooled recent/long evidence accumulates. Shared yaw preference responds to captured head contacts, while delayed feedback for an older side cannot flip the current preference back. Evidence must cover a compatible global-profile window in one movement condition; firing, manual, missing, old-epoch and mixed-family/movement history does not train a row. The global policy resets at configuration and server/map boundaries.

The order of the existing 46/136-degree choked yaw offsets now receives a fresh private phase per input packet. The sent eye-yaw formula does not depend on that draw; no new yaw-offset family is introduced. Base yaw is held within the packet for coherent sequencing while the nearest-target bearing changes. An input clock reads the original command number before firing reseeds its wire command, so a firing interruption cannot impersonate a new packet or redraw the phase. Reprocessing the same input retains its draw. Packets containing firing or excluded view input are marked ineligible for adaptive feedback; this is a history flag and does not restrict weapon firing.

Global mode uses classic AA, fake-up pitch, pitch learning, learned-side mode 2 and ground-jitter mode 0, matching the current defaults. `Classic_Global_Defense 0` exposes the existing legacy behavior. The active global branch returns before opponent-specific legacy selection executes. `AA GLOBAL` and `GLOBAL DEFENSE` identify shared selection and pooled feedback in the local log. The policy adds no traces, bone builds, movement automation, choke-limit changes or firing delays. The offensive aiming, head-only policy, record geometry and enemy prediction implementations were verified unchanged against the r12.7.1 rollback snapshot.

Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_2_BUILD.log`); all 37 offline groups passed (`logs/build/V7_6_1_R12_7_2_CHECKS.log`). New tests cover fixed global state size, first-packet mixing, shared observations, movement separation, stale-side feedback, invalid/firing/mixed history, bounded long-session evidence, real-input packet latching and sent-yaw independence from the private phase. The prior firing-availability regressions also passed. Audit: `build/review/r12-7-2-global-aa-audit.json`. Live headshot-rate reduction is unmeasured; no AA can make a hittable head immune to bullets, and sent-yaw independence does not prove that every animation field conceals the pose.

The verified build is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_2.cpl`. Load it in a fresh game session to apply the global policy. The r12.7.1 CPL, memories, source patch and then-untracked files are preserved at `logs/rollback/20261206-r12.7.1-before-global-aa/`.

## r12.7.1 - AA and resolver corrections on the reverted Better Version

This patch starts from clean commit `3c79120` (Better Version, r12.7). The 6 Dec 01:10-01:44 snapshot contains 88 finalized attempts against 4x1: two head contacts, eight body contacts, 72 prediction misses, eight deaths and eight incoming head contacts. Of 87 predicted attempts, 27 used the recent arc and 60 used the velocity path. No pose-prediction lines were present. Snapshot: `build/review/reverted-night-4x1-session.txt`; structured observations: `build/review/r12-7-1-analysis.json`. Historical NIGHT1717 entries from `logs/runtime/Compitator_Ware_Log.txt` are context from another build, not a controlled comparison. Counts are client event observations rather than authoritative per-bullet probabilities.

AA retains r12.7's existing yaw families, packet limits and movement behavior. In learned-side mode 2, the selected side now belongs to the opponent and is latched for the packet group. One opponent's head contact no longer replaces everyone's selected side. Existing side-rate scoring and its pooled prior remain. Adaptive pitch retains the same 30-70 percent selection bounds and historical-cohort checks, with an additional recent estimate so a fresh cluster of head contacts can outweigh older quiet periods. Configuration, connection and session resets clear the appropriate selected-side state.

Prediction first tries the existing full eight-sample curve fit unchanged. If that fails, it tries progressively shorter recent windows down to five samples under the same fit and movement plausibility checks. A valid full-window fit produces identical velocity and turn values; the new fallback can recover a coherent recent turn after older positions spoil the fit. This changes enemy forecasting only. Diagnostics append the selected fit-window size.

Pose prediction now records the yaw that supplied its chosen point; result attribution uses that record's angle rather than the unrelated preselected extrapolation index. Unresolved displayed poses do not train a learned resolver angle. The head-height point is generated inside the actual oriented box, using inset bounds for pose prediction. At the shipped height 0.9 the old full-box point could lie outside the inset used to score it. Pose search also checks remaining stored yaws at the first timing hypothesis before a spent budget returns zero. Body-first rejection and existing confidence thresholds remain; no majority-vote veto or new firing wait is introduced. The pose attribution defect is independently reproduced offline; it is not claimed as the explanation for the 87 non-pose-predicted attempts in this log.

Targeting is strictly head-only, including low enemy health; the lethal-chest path and menu entry are removed. Its old console setting is retained as an ignored compatibility registration. The optional predicted-shot distance limit now defaults to zero (weapon range); a positive explicit limit still applies. Range is checked from the eye to the final predicted point against the actual weapon reach, rather than the current feet position. Shared record data and ray helpers are extracted without changing their layout or intersection algorithm so the production geometry can be exercised offline.

Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_1_BUILD.log`); all 36 offline groups passed (`logs/build/V7_6_1_R12_7_1_CHECKS.log`). Tests cover personal-side/reset isolation, recent pitch response, preservation of valid curve fits, recovery after a path change, actual default head height and oblique-box containment, selected-yaw attribution, head-first rejection, low-weight head-ray availability and weapon/optional range bounds. The nonfinite pitch test now constructs runtime input bits to avoid constant-NaN assumptions under the release floating-point flags. Live kill/headshot-rate improvements have not been measured for this build.

The verified build is installed at `Release/Compitator_Ware.cpl` and duplicated at `Release/Compitator_Ware_r12_7_1.cpl`. Start a fresh game session and load it to apply these changes. The reverted r12.7 CPL, memory files and baseline commit/hash manifest are preserved at `logs/rollback/20261206-r12.7-before-night-4x1/`.

## r12.7 - Adaptive concealed pitch defense after a head hit

The 5 Dec 16:20 session records 30 incoming event bundles against maxpro, eight head contacts, two chest contacts and four headshot deaths. Every hurt was airborne, including head hits with broken lag compensation at 329-1101 u/s. The old pitch response stayed on each of its two positions until two head hits switched it; four switches followed four pairs of head hits.

`Classic_Pitch_Defense 1` (default, also in the AA menu) arms a separate defensive pitch learner after the first historical head hit from that opponent in that movement condition. Standing, moving, ducking and air have independent evidence. Once armed, each packet group privately draws up/down with a 30-70 percent bound favoring the position with fewer weighted head hits. The selected pitch is latched for the group. Both existing signed pitch values retain their existing network quantization; no new angle family is introduced. Opponents/conditions with no head evidence retain their existing choice. `Classic_Pitch_Defense 0` restores the r12.6.1 path; legacy `Classic_Pitch_Mix` stays off by default.

Feedback spanning both pitches contributes its historical duration weights to both arms, totaling one observation, rather than assigning the hit to the current pitch or dropping all mixed-pitch feedback. Complete valid history and a consistent movement cohort are required. Missing time is not renormalized; firing, manual/view, unsupported movement, mixed movement and incompatible configuration history are excluded. Head hits arm the defense; body damage does not. These weights describe uncertainty and are not server-authoritative pose probabilities.

Learning persists across local deaths, so the same opponent does not get the old two-head-hit grace period after every respawn. Slot/session/configuration resets clear the corresponding new state. `PITCH DEFENSE` reports activation, historical up/down weights and the next-group selection weight. The kernel adds no world traces or bone builds. Firing gates, strafing, duck input and choke defaults are retained.

The r12.6.1 CPL, memory files and working source patch are preserved in `logs/rollback/20261205-r12.6.1-before-pitch-defense/`. After the game closed, the verified r12.7 artifact replaced `Release/Compitator_Ware.cpl`; the versioned copy remains available as `Release/Compitator_Ware_r12_7.cpl`. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_7_BUILD.log`); all 33 offline checks passed (`logs/build/V7_6_1_R12_7_CHECKS.log`). New regression coverage checks first-head activation, independent opponents/conditions, historical mixed-pitch weights, exclusion of incomplete/firing/manual history, bounded selection and lifecycle resets. The logged baseline is observational; this patch's in-game head-hit reduction is not yet measured.

## r12.6.1 - Record validation isolation and last-seen pitch

The 4 Dec 22:05-22:27 r12.6 session contains two separate opponents: Player #3709 and 99. Against 99 alone: one logged kill, six deaths (all headshots), 23 aim attempts with no head hit, 15 penetration-labelled misses, three timing-labelled misses, three chest contacts, and two unconfirmed outcomes after death. Miss labels are client estimates. Fourteen side and twelve pitch observations were accepted; learning coverage was available but did not establish head protection.

At 22:21:00 the pooled native hitbox check reached 35/44 agreement and permanently disabled records for all opponents. All of the recorded fight with 99 followed that disable. Validation is now isolated by opponent and model/angle layout. A failing target pauses for three seconds, then permits rate-limited newest-only probes; three distinct newest updates must pass the native head check before its record path resumes. Failed rays stay rejected, other opponents continue using their own validated records, and pose-aware prediction respects the target's pause. Names, map/server changes and layout changes reset incompatible validation. Paused targets' bone builds are throttled with their probes.

Classic last-seen yaw now retains its opponent index, so its learned pitch remains selected while that last-seen fallback is valid. Disconnect/slot reset clears the cached target; server changes reset it, and expiry still returns to the view fallback. Fatal body hits no longer count as head hits in the head-placement side learner; deaths and damage remain reported separately.

Validation: Release/Win32 zero warnings/errors (`logs/build/V7_6_1_R12_6_1_BUILD.log`); all 32 offline checks passed (`logs/build/V7_6_1_R12_6_1_CHECKS.log`). Regression coverage replays the 35/44 trip, independent opponents, probe deadlines, distinct-update recovery, failed probes, layout/name/clock resets and last-seen learned pitch. The r12.6 CPL, memory files and source patch are preserved in `logs/rollback/20261204-r12.6-before-99-fixes/`. This patch has not been played; fewer headshots or more wins are not yet measured.

## r12.6 - Ground defense, first stage: historical feedback and reporting

Classic side and pitch learning now use the submitted packet history captured at the first incoming event. The timestamp remains an estimate based on our measured event delay; it is not the enemy's exact rewind time. The existing -150/+30 ms uncertainty window widens on each side by twice measured event-delay/network variation (at most 150 ms extra), and ends no later than event receipt. Each side/pitch needs agreement across the complete window; missing, firing, manual/view, non-classic, stale, or incompatible contexts contribute no learning. Side and pitch are checked independently. A delayed hit on an earlier side cannot be assigned to the currently active side. Legacy flip mode also keeps a side already changed away from the one hit.

Classic mode, pitch, yaw, choke and micro-move options are now part of the configuration epoch. A setting change clears incompatible classic learner/report rows and rejects pending feedback from the previous epoch. Spawn/session and slot reuse retain their existing history boundaries.

`CLASSIC DEFENSE` logs per-opponent standing (up to 5 u/s), walking/moving, ducking, air, firing and unknown/mixed cohorts. Cohorts come from the historical commands, not the corpse or current movement. Counters include incoming event-bundle observations, hurt bundles, head-contact bundles, damage, and accepted side/pitch updates. These observations may coalesce several enemy shots/pellets; they are not an authoritative shot count or a hit probability. Mixed/missing history stays in the unknown cohort.

`CLASSIC DEATH` counts each player_death separately without creating another shot observation or repeating damage. A death without an unflushed hurt remains unknown. `Get_Statistics` prints pooled cohort totals. Reporting resets on session/configuration/statistics reset; reconnect clears the reused opponent slot while retaining session totals.

This stage adds no bone builds or world traces. Existing angle families, movement controls, short choke defaults and firing gates are retained. Cover-aware classic ground AA and isolated pose-control trials are later stages, after checking historical coverage in a new walking/standing session.

The r12.5.1 CPL and memory files are preserved in `logs/rollback/20261204-r12.5.1-before-ground-defense/`. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_6_BUILD.log`); all 31 offline checks passed (`logs/build/V7_6_1_R12_6_CHECKS.log`). New regressions cover delayed poses, independent side/pitch ambiguity, firing and manual actions, configuration isolation, timing gaps, ring wrap, clock rewind, cohort separation and death accounting. In-game defense improvement is not yet measured.

## r12.5.1 - Session clock reset and confirmed lethal-chest health

Server/map changes clear the snapshot-clock offset, sample count and trusted flag. Stalled enemies use fallback timing until 20 fresh samples validate the new session's clock.

Lethal chest requires health confirmed by a `player_hurt` event in the current life. Spawn keeps the assumed 100 for display/scoring but clears confirmation; death and connection resets also clear it. A high-damage chest shot cannot qualify using assumed spawn health.

The previous r12.5 CPL and memory files are preserved in `logs/rollback/20261204-r12.5-before-review-fixes/`. Release/Win32 built with zero warnings/errors (`logs/build/V7_6_1_R12_5_1_BUILD.log`); all 30 offline checks passed (`logs/build/V7_6_1_R12_5_1_CHECKS.log`), including clock reset and recalibration coverage. This patch has not been played in-game.

## r12.5 - Lethal chest, a resolver that settles sooner, and a log fix

The r12.4 session (17:58, deagle, mostly walking) ended 29 kills and 28 deaths. Half of the enemy shots hit me (72 of 142). `none` killed me 11 times with two chest hits each (67-73 damage) while I walked: at walking speed the classic fakelag can't reach 64 units within 21 commands, so every packet is a record, and anti-aim doesn't move the chest. `SHOT HOLD` never fired (I was never fast).

**Log fix: fatal hits were logged with my corpse's state.** `player_hurt` for a killing shot arrives after my player died, and `Statistics_Format_My_State` read move type 0 and "air, speed 0" (or the death fall). Every log through r12.4 put those shots in the slow-air regime:

| Slow air (under 290 u/s), lag compensation intact | Shots | Head hits |
|---|---|---|
| r5-r11, logged after my death (move type 0) | 79 | 38 (48%) |
| r5-r11, alive | 33 | 1 (3.0%) |
| r12+, logged after my death | 60 | 35 (58%) |
| r12+, alive | 10 | 2 |

Copy_Command now remembers my state each command while I am alive; a hit read while dead uses that state and ends with `state N ms before death`.

**`Takeoff_Guard` back to 1.** The r12.3 change to 2 rested on those dead-state numbers (and so did r10's original evidence), and mode 2 held bhop starts in an enemy's sight. 0 is worth its own test.

**`Lethal_Chest` (default 2).** Head only, except a chest shot that kills: his health is known (a `player_hurt` since he spawned), and the autowall damage to the centre of his chest box, after armor, is at least that health (through a wall only with `Autowall_Minimum_Damage`, 30, met). The bullet's first box on him must be the chest; stomach, arms and legs never count. 2 takes the chest first whenever it kills (no head record search for that target on that scan); 1 only when no head point can be hit; 0 is r12.4. My head-aimed deagle shots at records hit something 45% of the time and the head 17.6%, so on a low-health enemy the chest is the surer kill. Logged as `aim body` in `MY SHOT`; chest shots don't move the resolver.

**`Resolver_Angle_Prior` (default 1).** The resolver's score started every untried angle at a 50% head-hit chance, so one miss sent it through every untried angle in list order (0, 90, 45, -90, 135) before the evidence counted. Record shots in r7-r12.4 by resolver angle: 0 21.4% (514), 45 20.7% (416), 90 14.7% (525), -90 14.4% (514), 135 11.6% (584). Untried angles now start at those rates (0 and 45 about 21%, 90 14.5%, 135 11.6%): after a miss at 0 it tries 45 next and 135 last, and one head hit still wins an angle at once. The angle list and the resolver memory file are unchanged. 0 is the old flat prior.

Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R12_5_BUILD.log`) and all 30 checks (`logs/build/V7_6_1_R12_5_CHECKS.log`). Not played yet.

## r12.4 - Shots held until their packet breaks lag compensation (`Shot_Break_Hold`, default 5)

From the r12.3 session against NIGHT1717 (7 kills, 15 deaths). Per shot the two of us were close (my head hits 11 of 163, his 15 of 204). Most of the gap is structural: he chokes 20-22 commands while boosting, and with my 190 ms ping my shot runs about 260 ms after his update, after his next packet. Extrapolated head shots hit 3 of 141 against him, and 2.2% of 2615 over all logs, whatever the model's chance said. Record shots hit 8 of 22.

One part was mine to fix. With `Hide_Shot` the command after a shot is sent at once, wherever I am. While fast, that packet often lands under 64 units from my last one and leaves a record enemies can shoot. Over all r logs, with me at 290 u/s or more:

| My lag compensation when he fired | Shots | Head hits |
|---|---|---|
| Broken | 5719 | 224 (3.9%) |
| Intact, last packet choked 0-2 | 205 | 16 (7.8%) |
| Intact, choked 3+ | 254 | 24 (9.4%) |

66% of the intact ones came within a second of one of my shots (49% of the broken ones). Now, with the classic fakelag and `Hide_Shot`, the aimbot isn't run on a command whose shot packet would stay under 64 units if up to `Shot_Break_Hold` more commands (default 5, 50 ms) carry me past it, and only while that comes before the fakelag's cap. It never holds more than 8 commands in a row. At 1280 u/s a group breaks in 5-6 commands, so a shot waits about 25 ms on average. Standing and slow movement are never held unless the break is that close. Logged as `SHOT HOLD`. Engine-free logic in `src/anti_aim/Shot_Break_Hold.hpp`, tested in `tests/shot_break_hold.cpp`. 0 restores r12.3.

Checked and left alone: the classic pitch (91 against ±180, same opponents, lag compensation intact: 9.3% against 9.4%), the 0-2 extra choked commands past 64 units (no consistent effect within a speed band), and `Extrapolate_Sync` (needs his groups to outlast my ~23-tick delay; he chokes at most 22).

Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R12_4_BUILD.log`) and all 30 checks (`logs/build/V7_6_1_R12_4_CHECKS.log`). Not played yet.

## r12.3 - Enemies I couldn't shoot, and slow jumps

**Frozen simulation time (`Sim_Stall`, default 1).** In the 3 Dec 16:47 session Гитлер Капут! shot at me 37 times and I shot at him twice. The `TARGET STUCK` lines show why: his simulation time sat on a whole second (14387.000 with the server at 14387.41; 477.000 in older logs) while most snapshots moved him. The server sends a simulation time as an 8-bit tick offset from a 100-tick base. One more than ~1 s old can't be encoded, so the client reads the bare base, which changes only once a second. `Post_Data_Update` skipped every update whose simulation time hadn't changed, so he had no records and nothing to extrapolate from (rejection masks 1435: 1 record, 8 no extrapolation, 128 timing, 1024 range). The same pattern is in r7.1-r10 logs (#6: 12467 of 14539 updates skipped).

Three snapshots within 1 s that move him without a new simulation time now mark him stalled (`SIM STALL` in the log). A sane step of his own time (1-32 ticks) ends it (`SIM STALL END`). While he is stalled:

- His records are dropped and none are stored, because a time that old is past `sv_maxunlag` and the server keeps only his current position.
- Each snapshot that moves him (or one after 0.3 s standing) is taken as an update. Its time is the snapshot's server tick once that clock has been checked against unchoked enemies (`SNAPSHOT CLOCK` in the log), otherwise whole ticks of my clock since his last update.
- His updates are marked as breaking lag compensation, so the aimbot extrapolates from his latest snapshot.

`TARGET STUCK` lines now end with `stalled 0/1`. 0 restores r12.2. Engine-free logic in `src/prediction/Sim_Stall.hpp`, tested in `tests/sim_stall.cpp`.

**Takeoff guard default 2 (was 1).** Head hits per shot at me, by my movement when the shot was fired:

| Regime | r5-r11 | 3 Dec (r12, r12.1) |
|---|---|---|
| Lag compensation broken | 3.4% (143/4166) | 15.8% (9/57) |
| Standing | 10.8% (44/408) | 12.0% (10/83) |
| Moving on the ground | 6.8% (65/955) | 12.5% (10/80) |
| In the air under 290 u/s | 34.9% (76/218) | 75.0% (9/12) |
| In the air at 290 u/s or more | 5.0% (15/303) | 1 of 3 |

Mode 1 held only jumps from under 100 u/s. Mode 2 holds any jump from the ground under 290 u/s while one of the three nearest enemies can see my head, so I stay on the ground (6.8-12.5%) instead. A bhop chain lands at 290 or more and is never held. The cost is that a bhop can't be started in an enemy's sight. Set `Takeoff_Guard 1` to get r12.2 back.

Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R12_3_BUILD.log`) and all 29 checks (`logs/build/V7_6_1_R12_3_CHECKS.log`). Played 3 Dec 17:30: one `SIM STALL` on NIGHT1717 (7 s), in which my shots at him hit 5 of 6, the last a killing headshot.

## r12.2 - Head only

The aimbot never aims at the body. `Headshot_Only_Active()` is always on, so `Headshot_Only`, `Body_Aim`, the body override key and `Body_Aim_Lethal` can't turn body aim back on, and the bullet's first box on him must be the head whatever `Aim_Intersection` says. The body aim point, the lethal body scan (stomach, chest, legs) and their menu rows are gone. When the head centre is blocked, the head-edge scan stops at the first point in the open instead of tracing all 14: the same point the old max-damage pick chose, with fewer autowall traces. Firing waits stay at 0 (`Extrapolate_Wait_Ticks 0`, `Wait_For_Impact 0`).

This doesn't remove chest hits. Over all logs every one of my shots was already head-aimed, and the chest hits are head-aimed shots that met the chest: records 546 head and 672 chest, extrapolated 112 head and 626 chest (plus 2794 extrapolated prediction misses). They come from where the head is modeled (his pitch, his yaw, his path), not from the aim choice.

Built to `build/review/head-only/Compitator_Ware.cpl` (SHA256 `212E801BAB6B50836B75C0B57B2E62B813A3C5FE1FF6FFD0809ABE541CB2B0B8`) because the game had `Release/Compitator_Ware.cpl` (r12.1) loaded. It was never copied over or played, and the r12.3 test build later replaced it in that folder; r12.3 includes it. Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R12_2_BUILD.log`), and all 28 checks (`logs/build/V7_6_1_R12_2_CHECKS.log`). Not played yet; its log banner is `v7.6.1-r12.2`.

## r12.1 - The r12 changes, one at a time

r12 changed the classic anti-aim in five ways and seven other defaults at once. In its four sessions (3 Dec, today's `Compitator_Ware_Log.txt`) enemies hit my head on 27 of 149 shots (18.1%), against 6.8% over r7.1-r11:

| Head hits per shot at me | r7.1-r11 | r12 |
|---|---|---|
| lagcomp broken | 3.9% (80 of 2075) | 15.9% (7 of 44) |
| lagcomp intact, choke 7 or less | 9.1% (53 of 582) | 17.5% (18 of 103) |
| lagcomp intact, choke 8 or more | 12.6% (107 of 852) | 2 of 2 |

Most of it is NIGHT1717 (17 head hits in 79 shots; 5 in 32 on r11, 1 in 38 on r7.1); noctorix did worse against r12 than before (9.1% against 14.2%). With everything changed together the log can't say which change did it, so each is now its own test:

- **On for the next session: `Classic_Mid_Choke 1`.** When 64 units can't be reached within the maximum choke (standing, walking, slow air), groups are 4-7 commands instead of 22. Before r12, choke 7 or less with lagcomp intact was hit in the head less than longer chokes (9.1% against 12.6%).
- **Off, next in line:** `Classic_Ground_Jitter` (sent-yaw jitter, per-group choked desync side and size, micro-move), `Classic_Pitch_Mix` (up/down drawn per group behind 179.91; it sends "down", the pitch most cheats model, on 30-70% of groups, and the r12 head hits came on both pitches), `Pitch_Arm_Decay`, and the new **`Classic_Peek_Send`**: r12's early send in cover before a peek, which had no setting and was on whenever `Cover_Lag` was 1.
- **Back to r11:** `V7_Auto_Peek_Key 0` (r12's 160 is Left Shift, the walk key), `Bruteforce_Angles "0, 90, 45, -90, 135"` (the resolver memory file is only read with the angle list it was saved with, so r12's seven angles discarded it), `Resolver_Extrapolated 1`, `Resolver_On_Shot 0`, `Autowall_Minimum_Damage 30`, `Prediction_Poses 0` (0 heads in 60 extrapolated shots in v7.6.37-v7.6.44). With the classic anti-aim the duck key crouches normally again; r12 ran fake duck on it.
- **Fix for `Classic_Ground_Jitter`:** with it the sent yaw stays on the learned side and the choked desync side is drawn per group from the side learner's rates. r12 counted each shot at me for the sent side, so the learner's rates described a different side than the one it drew. Shots now count for the drawn side (`Classic_Feedback_Side`), and the `me:` text says what was sent (`ground jitter sent ... jitter ... choked desync ...`) instead of the classic offsets.

Still in the build without a setting (aim side, not the head hits above): the resolver's cold-start jitter and wall priors, the enemy yaw state measured against the direction to me, the yaw-state readiness at 3 shots instead of 6, the angle re-pick when an enemy's resolver context changes, extrapolated head points at `Aim_Height`, and up to 8 prediction checks per target (every shot of a burst now feeds the lead calibration).

Historical test instruction: compare head hits per shot with lagcomp intact and choke 7 or less against 9.1%. The profile at that time selected `Prediction_Poses 1`, `Resolver_On_Shot 1` and `Fake_Duck 2` and was to remain unloaded for that test. The current `Release/Profiles/default.ini` has since been refreshed to the r12.9.8 defaults; see [recommended current defaults](docs/CONFIGURATION.md#recommended-current-defaults).

Validation: Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R12_1_BUILD.log`), and all 28 checks (`logs/build/V7_6_1_R12_1_CHECKS.log`). `tests/anti_aim_classic.cpp` checks the feedback side and that a learner fed the drawn side leans to the side the shooter misses. Not played yet.

## r11 - Pitch learned per enemy, up or down behind 179.91 (`Classic_Pitch_Learner`, default 1)

First session on r10.3 (30 Nov 17:02-17:15, darkniger): his 35 shots at me hit 2 times (6%) and never the head; before, his shots hit 21-33% and the head 4-11% of the time. My 38 shots at him hit the head 11 times (29%, 11 kills; before 9-11%). Small sample, all on the ground, but the fake-up pitch (`last pitch -180.01`) does what wd40's and Kaise's did to me.

A resolver that learns pitch, as ours learned wd40's and Kaise's, would find it after a few chest hits. Two pitches arrive as the same 179.91 on every client: -180.0055 (the server clamps it to -90, head up) and +179.9945 (clamped to +90, head down; darkniger plays this one, our pitch memory has him at 90). The classic anti-aim now picks one per enemy it faces (`Classic_Pitch_Learner` in `src/anti_aim/Anti_Aim_Classic.hpp`):

- everyone starts up (most cheats model 179.91 as down);
- two head hits in a shooter's last 10 shots on the pitch used against him switch it while facing him, and back the same way; both histories start over at each switch;
- `PITCH SIDE -> name (#N) hit my head 2 times in his last 10 shots on pitch up | now down while facing him` in the log, and the `me:` text shows `aa classic pitch -180` or `180`;
- the defense configuration key keeps the fake-up value, so a switch doesn't start a new learner epoch.

A naive shooter at 1 head in 10 never switches it (test). `0` is r10.3 (always up).

## r10.3 - Pitch evidence through walls (`Pitch_Wall_Feedback`, default 1)

Against Kaise (28 Nov 22:41, r6), 12 of my hits were head-aimed through a wall on lag records, at his 179.91 pitch, while he stood (moved 9 units): every one hit the chest. The pitch learner skipped all of them, because wall shots were never counted as evidence (`Boost_Combat_Policy::Pitch_Feedback_Relevant`), with no recorded reason. A bullet keeps its line through a wall, so a head-aimed chest hit there says the same as one in the open: his head is not where pitch 90 puts it. With them counted, he would have switched to -90 after about 3 hits. Now head-aimed chest/stomach hits through a wall on records count. Arm hits (his body turned, a yaw question) and extrapolated wall shots still don't. `0` is r10. Found by a Gemini review; its other proposals were checked against the logs and left out (see the conversation of 30 Nov).

## r10.2 - Fix: packets ending on a shot were not matched

When I fire, the aimbot rewrites the command number to `-2076434770` (spread seed 32). The defense record of each command was staged under that rewritten number (`src/network/Copy_Command.hpp`), while `Send_Move.hpp` looks up the real final number. So every packet ending on a firing command was booked as unknown: no MY PATH line, and the send distance, choke and broken-send counts were not updated for it. It now stages under the real input number (`V7_Command.Input`). The anti-aim itself never ran on those commands (it is skipped while attacking), so only the logs change. Found by a Gemini code review; the other points of that review were checked and are not real problems in practice.

## r10.1 - Fix: crash while joining a server

The r10 build froze and closed the game while joining. The new enemy-yaw diagnostic (`src/prediction/Post_Data_Update.hpp`) read my own position from the local-player pointer for every enemy update. While joining, enemy updates arrive before my own player exists, so that pointer is null and the read crashed. It now skips the direction-to-me (and the ENEMY YAW count) until my player exists. Nothing else changed.

## r10 - Against wd40 and Kaise

The two strongest players in the logs. Both sessions read the same way:

| | wd40 (29 Nov, r7.1) | Kaise (28 Nov, r6) |
|---|---|---|
| He killed me | 17 times (I killed him 3) | 20 times |
| His shots at me, head hits | 739, 54 (7.3%) | 611, 25 (4.1%) |
| My shots at him, head hits | 206, 3 (1.5%) | 147, 3 (2.0%) |
| My shots extrapolated | 178 | 126 |
| His network pitch | 179.91 on 179 shots | 179.91 on 145 of 147 |
| My bullet within 8 units of his real feet, at the aimed height | 0 head, 8 chest/arm, 9 misses | 0 head, 10 chest/arm, 6 misses |
| His head hits per shot when I'm fast (lag comp broken) | 6.5% (38 of 589) | 3.9% (20 of 514) |

(A prediction check follows only the first shot of a burst; the close-pass counts pair each check with that shot.)

**Offense is where these games are lost.** When my bullet went through his real position at head height, it hit his chest, never his head. The head model for 179.91 (pitch 90, head 54-59 units up) is too low for them. It isn't for everyone: darkniger also sends 179.91 and takes head hits at 90 (40 head / 35 body on records).

**The likely reason is a pitch trick.** One network value with two server pitches fits wd40 and Kaise sending a negative pitch, about -180.1. The server keeps it and clamps it to -90 (head up), while every client receives it mod 360 as 179.91 and models +90 (head down). This cheat wrapped its own pitch into 0-360 before sending (`Compress_Angle`, `Copy_Command.hpp`), so it had never sent one. The fourteenth-round `Fake_Pitch` test used 180 and 180.0055, both positive, so it doesn't settle this.

**Defense at speed is normal.** Their head hits per shot when I'm fast are close to everyone's 3.8%. They win through volume and my accuracy.

**The slow window.** Over r5-r8, in the air under 290 u/s (lag comp intact; 22 commands can't cover 64 units), enemies hit my head on 43.9% of shots (61 of 139); 0-99 u/s was 29 of 43. Standing was 2.6%, fast in the air 3.8%. The r4 pipeline was just as bad there (37.0%), and moving further between packets didn't help (42.1% at 44-64 units), so no anti-aim fixes it.

Changes, each with its own setting:
- **`Pitch_Close_Pass 1`**: an extrapolated chest/stomach hit counts for the pitch arm when `PREDICT CHECK` saw the bullet pass within 8 units of his real feet at the aimed height. The shot's result and its check can come in either order and are linked by the shot serial (`Post_Data_Update.hpp`). Log: `PITCH EVIDENCE`.
- **`Pitch_Memory 1`**: his fake-pitch arm and hit counts are kept by name and in `Compitator_Ware_Pitch.bin`, and restored when the slot gets his name (`Bruteforce.hpp`). Log: `PITCH MEMORY`.
- **`Classic_Fake_Up 1`**: the classic anti-aim sends -180.0055, quantized to 16 bits without the wrap (`Compress_Angle_Signed`). Firing and real-view commands are unchanged. If the server wraps it after all, it gets 179.99 (down), the same as `Angle_X 91`. The pitch sent is part of the side learner's configuration epoch.
- **`Takeoff_Guard 1`**: no jump from the ground under 100 u/s while one of the three nearest enemies sees my head (`V7_Enemy_Sees_Me`, factored out of auto-stop). A running takeoff and every bhop chain go as before. Mode 2 (under 290 u/s) is there but off.
- Diagnostics: `move type` and `water` on every `me:` text (are the "air, speed 0" deaths ladders?), and a `TAKEOFF` line per takeoff under 290 u/s with the commands to 290 next to the fastest possible. Their fakelag needs nothing new (at speed wd40 sends on the first command past 64 units, as r7.1 did; Kaise about one command later, median 78 units, as r8 does), but their yaw was never logged. So: `PATH UPDATE` (format v2) adds his networked eye yaw and that yaw against the direction to me; an `ENEMY YAW` line per enemy every 10 s gives where it points (facing me, his left, his right, back) and how far it moves per update (under 10, 10-60, 60-150 jitter, over 150 flip). That is the visible half of their anti-aim, the half that can be copied. `MY PATH` writes my own packets in the same format during fights (within 2 s of a shot at me or mine), so the offline replay can grade my path the way it graded theirs (their prediction error: median 36-38 units; both turn about 130 deg/s and reverse on 12-16% of packets).

Not changed: classic yaw, side and choke rules, the r8 jitter (not played against them yet), and the extrapolation path model.

What to look for in the next log against them: `PITCH EVIDENCE` / `PITCH ARM` early, then `pitch arm: aimed as -90` on most shot lines, and head hits per extrapolated shot against 1.5% and 2.0%. For the fake-up pitch: enemies' head share of their hits on me (classic so far 222 of 704, 32%) and head hits per shot (7.0%). If their hits move to the chest, the server keeps the sign. The `COMMAND DEFENSE` line's `last pitch` shows -180.01 when it is being sent.

Validation: Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R10_BUILD.log`), and all 25 checks (`logs/build/V7_6_1_R10_CHECKS.log`). New checks cover the close-pass geometry, the takeoff guard and its tick minimum, and the signed quantization. Not played yet.

## r9 - Against wd40

wd40 (#3) played the 29 Nov session from 14:57 to 15:07 on r7.1. He killed me 17 times and I killed him 3 times.

| | Shots | Hits | Head hits | Head hits per shot |
|---|---|---|---|---|
| wd40 at me | 739 | 123 | 54 | 7.3% |
| Me at wd40 | 206 | 50 | 3 | 1.5% |

**Defence: no cause found.** His 7.3% head hits per shot is in the usual range for this anti-aim (darkniger 7.3% in r5, maxpro 8.7% in r6). He won by volume: he fired 739 times, more than anyone else in the logs. His hit rate was the same at every choke length of mine (about 15%). The side learner already held the better side, -1 (6.4% head per shot against 12.7% on +1). No anti-aim change.

**Offence: his fake pitch.** 178 of my 206 shots were extrapolated, because he breaks lag compensation (choke 4-5, 64-65 units, about 1300 u/s in the air). His network pitch was 179.91 on 179 shots. The client models that pitch as 90 (looking down), which puts his head 54-59 units above his feet.
- Shots from records, aimed at the head at 90: 0 head hits, 8 chest/arm hits.
- Extrapolated shots whose bullet passed within 8 units of his real feet, 52-66 units up: 0 head hits, 9 chest/arm hits, 10 misses. Bullets at the aimed height hit his chest, so on the server his head is higher than the model puts it. (Corrected in r10: an earlier note here said this was not a pitch trick to copy, because the server would only see 0-360. That was never verified, and the wrap it pointed to, `Compress_Angle`, is this cheat's own. darkniger also sends 179.91 and takes head hits at 90, so the same network value means two server pitches. See r10.)
- All logs, head-aimed record shots at 179.91: aimed as 90, 90 head / 114 body hits; aimed as -90, 10 head / 3 body hits. darkniger is 53% head at 90, so this differs per player and has to be learned.

The pitch-arm learner did switch him to -90 at 14:57:52, after 3 chest hits. That lasted 3 shots. After my next spawn his shots were back at 90, and they stayed there: 203 of 206 shots at 90. The learner needs record body hits to switch, and only 28 of my shots used records, so it never switched again.

**Cause.** Each enemy has 4 pitch slots, one per network value, and a new value replaced the least recently seen slot. In freeze time an enemy's real pitch arrives as a new value nearly every update. That pushed out his 179.91 slot, together with its learned arm and hit counts. Of 13 switches to -90 at 179.91 in the 27-29 Nov logs, 6 were lost later, each right after a local spawn (one also after a reconnect). Nothing else clears these slots.

**Fix (`Pitch_Arm_Keep 1`, menu: "Keep learned pitch through round starts").** A new value replaces a slot with no hits first, then one with hits still on its first arm. A slot that switched arm is replaced only when all four have. `Pitch_Arm_Keep 0` is the r8 rule. Nothing else changed: the learner's evidence, its thresholds, the aimbot and the anti-aim are the same.

**Not changed, worth knowing.** My extrapolation of him missed his feet by a median of 38 units (25 sideways), with 186 ms ping and 200 ms of lead at 1300 u/s. In an offline replay of his logged path, a 3-update constant-turn arc put his feet within 8 units 12 times out of 136, against 5 for the current predictor. The median was no better, so I left the predictor alone. If he still beats r9, that is the next thing to look at, together with counting extrapolated chest hits as pitch evidence when the bullet is known to have passed close to him.

Validation: Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R9_BUILD.log`), and all 25 checks (`logs/build/V7_6_1_R9_CHECKS.log`). `tests/combat_angles.cpp` replays a learned slot through a stream of new values under both rules. Not played yet. In the next log, look for `pitch arm: aimed as -90` on his shot lines after a round start.

## r7.1 - "Not shooting" in the r7 session

The 4-minute r7 session (23:12-23:16) has 9 shots. From 23:13:10 to 23:14:48 there were none, while MR.P.U.T.I.N (#1) shot at me 183 times. Every scan in that time ended with rejection mask 9: no usable record of him (1), and nothing for Extrapolate (8), whose first check needs an accepted update from him and a predicted lag-comp break. So his updates never registered as usable. That gate is before any r7 code and unchanged since r5, so r5 and r6 would have stalled on him too. He appears in no earlier log. In the same session the aimbot fired normally at the others: 8 extrapolated shots at BY Insomnia in 3 s, and a record shot at tiktok.

The logs can't say yet whether his simulation time stays frozen (the update hook skips those updates) or runs outside the lag-compensation window. r7.1 logs a `TARGET STUCK` line for any enemy that no aim path can take for over a second. It gives his current, previous and last accepted simulation times, the server clock, whether his record time is valid, and how many of his updates kept the same simulation time while still moving him. A fix should wait for that line. No aim behaviour changed.

## r7 - Against Kaise (maxpro)

From the r6 session (22:11-22:53). Kaise and maxpro are one player (#3, renamed at 22:37). In 16 minutes he fired 749 shots at me and hit 86, 37 of them in the head, and killed me 30 times. I hit him 56 times in 163 shots, but only 5 in the head. Both of us bhop at about 1280 u/s and break lag compensation on nearly every packet.

r6's fix worked: no anti-aim on 0% of commands, against 42% in r5.

| Against Kaise, r6 | his shots | head hits | per shot |
|---|---|---|---|
| my side +1 (old offsets) | 180 | 19 | 10.6% |
| my side -1 (mirrored) | 569 | 18 | 3.2% |
| everyone else, +1 / -1 | 250 / 307 | 9 / 11 | 3.6% / 3.6% |

**Anti-aim: `Anti_Aim_Classic_Flip 2` (default).** r6 flipped after every head hit, so each head hit on -1 handed him back +1, his best side. Now every shot at me counts for the side that was on, per shooter. After a head hit the side changes only if his own head rate on the other side is no higher, with everyone's rates as the prior and old shots fading. It starts on -1: both players who beat the classic anti-aim hit +1 far more, and nobody else showed a difference. The log shows `AA CLASSIC FLIP` or `AA CLASSIC KEEP` with his rates on both sides. 1 is r6's behaviour; 0 is the old fixed offsets.

**Resolver: `Resolver_Extrapolated 1` (default).** Against a lag-comp breaker my shots are extrapolated (138 of 163 at him), and they were registered with no resolver angle. So the resolver never learned from them, although their head point is built with its angle. In r5-r6, head-aimed extrapolated shots hit the head 13 times and the body 128 times. When his feet were predicted within 8 units it was 0 head and 7 body in 21: the position was right, the head wasn't where the angle put it. Now these shots carry their angle (also shown on `MY SHOT`):
- a head hit counts for the angle;
- a body hit from a head aim counts against it and picks the next angle;
- a plain miss still counts for nothing, because it can be a path error.

The angle is also set on the torso right before the extrapolated bones are built, as the record path already did. `Resolver_Extrapolated 0` is r6.

**For the next log:** `PREDICT CHECK` now says whether he was ducked when the head point was built and when the shot ran. That will show whether the chest hits on bhoppers come from crouch-jumping, a cause the r6 log couldn't rule out.

Not changed: pose-aware prediction stays off. In v7.6.37-v7.6.44 it hit 0 heads in 60 extrapolated shots.

Validation: Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R7_BUILD.log`), and all 25 checks (`logs/build/V7_6_1_R7_CHECKS.log`). `tests/anti_aim_classic.cpp` replays Kaise's r6 counts through the side learner. `tests/boost_combat_policy.cpp` covers which extrapolated outcomes reach the resolver. Not played yet.

## r6 - Classic anti-aim against [T-B] Gamer CSS v34

Why: in the r5 log, the classic anti-aim did well against most players but badly against [T-B] Gamer CSS v34. Leaving out BY Insomnia's 562 shots, enemies hit 24% of their shots at me, the lowest of any build in the logs (r2 57%, r3 25%, v7.6.40 32%, v7.6.44 37%). Head hits were 22% of the hits I took, against 36-48% before.

| Against [T-B] | his shots | hits | head hits | my deaths |
|---|---|---|---|---|
| r5, 21:42-21:47 | 25 | 14 (56%) | 10 | 8, all headshots |
| BEST v7.6.1, 21:47-21:50 | 11 | 4 (36%) | 3 | 3 |
| v7.6.40, 14:27-14:40 | 26 | 7 (27%) | 2 | 2 |

Two causes, two fixes:

- **No anti-aim while no enemy was sent.** In r5, `COMMAND DEFENSE` counted "no base" on 42% of the commands I was alive (r2-r4: 0%). He killed me twice right after a 5 s window with no anti-aim at all (21:44:28, 21:45:10), so on this server an enemy I'm not receiving can still shoot me. The old source had this gap. Classic mode now follows `Anti_Aim_Always` like r4: it faces the last enemy for 10 s, then the view, with the same classic offsets. `Anti_Aim_Always 0` restores the old behaviour.
- **The offsets never changed.** Sent -135 and choked +46/+136 are fixed relative to the faced enemy, and once he found them he hit 6 of his last 7 shots, all headshot kills. `Anti_Aim_Classic_Flip 1` (default) mirrors them after each head or fatal hit on me: sent +135, choked -46/-136, then back on the next one. Misses and body hits keep the side that worked. `Anti_Aim_Classic_Flip 0` keeps them fixed.

Both have menu rows under "Classic AA". The log shows `AA CLASSIC -> facing #N (enemy|last seen|view|none) | side +1, flips N`, an `AA CLASSIC FLIP` line on each flip, and the side in the `aa classic` state of `SHOT AT ME` / `HURT BY`.

Not changed: the 21-command choke. Packets with lag compensation intact were hit 37% in r5, still lower than r2 (64%) or v7.6.40 (45%). Also not changed: `Hide_Shot`. My hits on him were 5/23 in r5 against 14/28 in v7.6.40, but "record timing" misses are a similar share in both builds (9/23 against 8/28).

Validation: Release/Win32 with zero warnings/errors (`logs/build/V7_6_1_R6_BUILD.log`), and all 25 checks (`logs/build/V7_6_1_R6_CHECKS.log`). `tests/anti_aim_classic.cpp` adds the mirrored yaws and the fallback choice to its old-source comparisons. What to check in play: the "no base" count should be about 0, and his head hits should come one at a time, each followed by a flip.

## r5 - Classic anti-aim

Why: in the r2-r4 sessions of `Release/Compitator_Ware_Log.txt`, enemies hit the head on 32 of 178 logged shots at me (18%; r4 alone 4 of 12), and the recent deaths are headshots.

`Anti_Aim_Classic 1` (default, top of the Anti-aim menu page) runs the anti-aim and fakelag of the old Segregation source (`Segregation-master old`, `Copy_User_Command.hpp`), ported in [Anti_Aim_Classic.hpp](src/anti_aim/Anti_Aim_Classic.hpp):

- Faces the highest-priority, then nearest, enemy the server sends; no anti-aim while none is sent.
- Pitch `Angle_X` **91**. Choked commands: that direction + `First_Choked_Angle_Y` **46** on even command numbers, + `Second_Choked_Angle_Y` **136** on odd ones. The sent command: + `Angle_Y` **-135**.
- Fakelag: at least `Minimum_Choked_Commands` **2** choked, then sent once the player is more than 64 units from the last sent spot (lag compensation broken), or at `Maximum_Choked_Commands` **21**. Standing still that makes 22-command groups.
- Off in this mode: the desync solver and predictive defense, anti-bruteforce states, pose break, yaw/desync patterns, side and state learners, freestanding, fake pitch, roll, micro-move, fake duck, and the choke caps, jitter, pressure rules, cover lag and lag exploit. Their settings are kept, and classic packets don't train their learners.
- Kept from this build: no anti-aim while +use, a knife, a grenade or C4 needs the real view (the old source couldn't throw grenades at all), and the aimbot's own send rules.

One change beyond the source: **`Hide_Shot` defaults to 1 again.** The old source only fired on the last choked command of a group, so enemies never saw your real angles. With `Alternative 1` and `Hide_Shot 0`, every shot went out on its own with your aim angles, followed by a forced extra send. In the third round's log, enemies hit 43% on those choke-0 packets. Hide_Shot chokes the shot and sends it with the next anti-aim command: the same fire rate, one tick later. `Hide_Shot 0` turns it off.

The log says which anti-aim ran: `AA MODE` at startup, `AA CLASSIC` every 5 s, and `aa classic` on `SHOT AT ME` / `HURT BY` lines. `COMMANDS LOST` lines or rubber-banding mean `Maximum_Choked_Commands` 21 is too long for the connection; lower it on the Network page.

To return to r4's anti-aim: `Anti_Aim_Classic 0; Angle_X 180; First_Choked_Angle_Y 180; Second_Choked_Angle_Y 180; Angle_Y 180; Minimum_Choked_Commands 1; Maximum_Choked_Commands 14; Hide_Shot 0`.

Validation: Release/Win32 build with zero warnings/errors (`logs/build/V7_6_1_R5_BUILD.log`), and all 25 checks in `tests/run_tests.ps1` (`logs/build/V7_6_1_R5_CHECKS.log`). `tests/anti_aim_classic.cpp` checks the port against a transcription of the old source's code on 90,000+ commands. Whether it gets hit less has to come from a play session.

## r4 - Predictive defense

[Design and validation](docs/PREDICTIVE_DEFENSE.md). Enabled in the AA menu as **Predictive defense**, or with `Defense_Controller 1`. `Defense_Controller 0` selects the r3 control path.

- A continuous animation estimate tracks every generated command, including shots, rather than restarting a three-command yaw script.
- The command planner evaluates five possible initial-state/rate cases and chooses commands for the final packet pose. It also checks the final send angle, with bounded correction when fixed yaw would collapse the modeled offset.
- Packet groups are selected from speed, reachable displacement and recent pressure, once per actual native message submission. Default plans use 4-7 choked commands and mix short exposure with feasible movement breaks.
- Submission logs distinguish requested desync, modeled desync, planned choke, observed displacement and solver cost. Model estimates are never labeled as authoritative server hitboxes.

Release/Win32 compilation passes with zero warnings/errors; 36 compile-time assertions pass. These checks establish model/state correctness, not an in-game survival gain. No game or simulator executable was run. The r3 source, binary and log are preserved in `logs/rollback/20261128-defense-controller-r4/`.

## r3 ? AA and fakelag

Based on the 20:03?20:11 r2 session: 40 hurt events and 14 deaths naming the opponent. Pitch/yaw were changed during play (180/180, 91/-135, 91/180), while the same side/profile learners retained their earlier evidence.

- AA setting changes reset side/profile learning and tag submitted contexts with a configuration epoch; delayed incompatible outcomes remain unknown.
- Body damage contributes a bounded defensive cost independent of forced head-only aiming. Head/fatal outcomes retain the highest cost.
- Recent incoming fire or firing, with reported outgoing latency at least 120 ms, limits low-speed exposure to 4?5 choked commands. The automatic fast short-choke option also varies 4?5 rather than staying fixed at four. Quiet periods, active fake duck, explicit caps, long break attempts and opt-in lag exploit retain their paths. No additional world trace is added.

Validation: Release/Win32 build, zero warnings/errors; 22 compile-time assertions/scenarios passed. No gameplay or simulator was executed. The BEST binary is unchanged; the prior source, CPL and relevant log are in `logs/rollback/20261128-aa-r3/`. These fixes do not guarantee invulnerability or remove network latency.

## r2

Anti-aim learning:

- **Side learning starts earlier.** Before three weighted outcomes per side exist, an opponent's own hits can lean the desync side, within 40-60%. With more evidence the existing 25-75% bound applies. Firing, unknown and partial packets still give no side evidence.
- **Yaw-family learner.** The pooled prior leaves out the opponent's own rows and counts for at most four shots, so his own feedback acts from the first shots. Before, the pool alone was used until he had eight.
- **`Yaw_Pattern` defaults to 10** (adaptive family selection) again. v6.1 had rolled it back to 6 because the only v6.0 session was too small to judge, so this default is still unvalidated in play. Set `Yaw_Pattern 6` to return to the r1 behavior.

Fixes:

- **Grounded auto-stop** brakes only when the gun is ready within two ticks and one of the three nearest enemies has a clear line to the head. Before, it braked whenever any enemy was in the PVS (using the previous command's list), which replaced WASD for whole rounds. It stays off by default.
- **V/P no longer rebind your keys.** Earlier builds ran `bind v cw_thirdperson_toggle` and `bind p cw_cmdrate_one` on load, which replaced your own V/P bindings and was saved to `config.cfg`. The keys still work through the window hook and frame polling. If you had something else on V or P, rebind it once, since your `config.cfg` still holds the old builds' binds.
- **Disconnect reason.** The game's own disconnect reason is sent again; it used to be replaced with "COMPITATOR WARE", which the server shows to everyone.
- **Fast-math guards.** The release build's `/fp:fast` let clang delete the `std::isfinite` checks in the heading filter and motion window. They now use bit tests, like the rest of the code. Pattern yaw offsets are clamped to `Yaw_Range` (the outer positions came out about 0.000002° past it).
- **Docs.** `Body_Aim` 2/3 (retired on 24 Nov for head priority) and the current Space strafer are now described as they behave.

No gameplay gain is claimed from compilation and offline tests alone.

## Building and testing

Open `Compitator_Ware.vcxproj` with Visual Studio and build Release / Win32 using ClangCL. The restored code keeps the organized `src/`, `third_party/`, `tests/`, and `docs/` folders; relative includes and project paths are adjusted for this layout. Build intermediates go in `build/obj/`.

Offline regressions: `powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1` compiles every `tests\*.cpp` with the release floating-point settings, runs it, and runs the Python `test_*.py` files. The r2 build and check logs are `logs/build/V7_6_1_R2_BUILD.log` and `logs/build/V7_6_1_R2_CHECKS.log`. The older logs in `logs/build/` (`LAYOUT`, `V7_6_13` to `V7_6_44`) were produced in a different source tree (`Whiteboostmagic`) and do not describe this one.

## Use

Home opens the menu. V toggles third person, P requests `cl_cmdrate 1` (the engine stores 10, its minimum), Space uses bhop/autostrafe, and C holds circle strafe.

Runtime logs, profiles, and resolver data remain beside the current CPL in `Release/`. Previous rollback records remain in `logs/rollback/`.

The recent gameplay log was found beside the BEST CPL in `C:/Users/Home/Downloads/`. Launch the current CPL linked above to use r7; launching that downloaded BEST file continues to run the baseline.
