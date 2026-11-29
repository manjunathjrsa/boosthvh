# COMPITATOR WARE

Current source and build: **v7.6.1-r7**, with the classic anti-aim and fakelag from the old Segregation source enabled by default (`Anti_Aim_Classic 1`). r6 keeps it on while no enemy is sent. r7 learns which side each shooter hits less, and lets the resolver learn from shots at lag-comp breakers. The r4 predictive-defense pipeline is still in the build and comes back with `Anti_Aim_Classic 0`. The saved v7.6.1 BEST build remains available for rollback.

- [Current CPL](Release/Compitator_Ware.cpl)
- [Saved BEST CPL](Release/baseline/Compitator_Ware_v7_6_1_BEST.cpl)
- [Baseline configuration and build instructions](docs/CONFIGURATION.md)

The saved BEST CPL remains unchanged, with SHA256 `EE96D26D031CF0C9A7AE500937B75E55514BD7A578EF3F2936C7567846129C43`. The current CPL identifies itself as `v7.6.1-r7.1` in its session header; its SHA256 is `6948F515740C933E3462B6438DBFD40CC5E20AB545FDC80D3C46865CBD78362A`. The r7 CPL (SHA256 `983EEE96FADE970C6BB65A98FC85A8E463A04E3237D2A21687A63DC2B8AFB5D0`) is kept in `logs/rollback/20261128-classic-r7/`. The r6 CPL (SHA256 `A1A842CBE77A0215F4F214720970A8F0E0C188CA7599A30FBC5DD60F506C5A48`) is kept in `logs/rollback/20261128-classic-r6/`. The r5 CPL (SHA256 `89DDA897D205AA38F217B26A978E8C0891633C1955E9D7A34BAED280311B3E5E`) is kept in `logs/rollback/20261128-classic-r5/`. The r4 CPL (SHA256 `3577C3410F8D54BE106AF54E170C86058D389D8551E596BB04719AE7C8211346`) was overwritten by the r5 build without a copy; r4's anti-aim is reproduced by the settings line in the r5 section. The r1 CPL (SHA256 `D1BA8EDA443D3247F4C5F60DF5C28A68EEDCDB673D8F7940C5ACFCF5EFEB9613`) and its source are kept in `logs/rollback/20261128-aa-r2/`.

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
