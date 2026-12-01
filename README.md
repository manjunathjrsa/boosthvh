# COMPITATOR WARE

Current source and build: **v7.6.1-r16** (r11 plus resolver memory kept through reconnects, yaw evidence split by learned pitch arm, and resolver probes that no longer take over the resolver or fire at angles the evidence rules out), with the classic anti-aim and fakelag from the old Segregation source enabled by default (`Anti_Aim_Classic 1`). r6 keeps it on while no enemy is sent. r10 learns a fake pitch from close extrapolated passes and remembers it by player name, sends a fake-up pitch, and holds slow takeoffs in sight. r9 keeps the pitch learned for an enemy's fake pitch through round starts. r8 adds 0-2 random extra choked commands past 64 units to the classic fakelag. r7 learns which side each shooter hits less, and lets the resolver learn from shots at lag-comp breakers. The r4 predictive-defense pipeline is still in the build and comes back with `Anti_Aim_Classic 0`. The saved v7.6.1 BEST build remains available for rollback.

- [Current CPL](Release/Compitator_Ware.cpl)
- [Saved BEST CPL](Release/baseline/Compitator_Ware_v7_6_1_BEST.cpl)
- [Baseline configuration and build instructions](docs/CONFIGURATION.md)

The saved BEST CPL remains unchanged, with SHA256 `EE96D26D031CF0C9A7AE500937B75E55514BD7A578EF3F2936C7567846129C43`. The current CPL identifies itself as `v7.6.1-r16` in its session header; its SHA256 is `29CA6A5D715BCB52E02E908F7CFD84D8E0159BAC74A0CCE3E02512076FA349DA`. r11 was `4F68F431C67B89D5714314420CA8A12ADA39C9F76DB45234794B0E43387BF1C2`. r10.3 was `7C7E30D8656DCA22FA159FFE0B878CF8D55D37218BBB69025E18368C4380C4AA`. r10.2 was `9A63769F717F8FFB1ADFA90E28E181AC42DEA19FCA77A873196A2C78658B1BBB`. r10.1 was `7437CC9051819002417BB97F2338A0DDE621A6B7EA0B413CC1BAE31506B353AE`. The first r10 build (`F38D794F820A3230CA4389649A22A4FCC1A65AA4F3BE3883DD3E4DF39CA47FF8`) crashed while joining a server. The r9 CPL (SHA256 `4035A5181FB06BAC90BAA68A3E4B261FFD88FB6A0A567351536F7E6D6B13F122`) is kept in `logs/rollback/20261130-r9/`. The r8 CPL (SHA256 `6F9FA687FA4A309A7CBE9288C8568A97D4C75C6B8D076571961421C28E778A6C`) is kept in `logs/rollback/20261130-r8/`. The r7.1 CPL had SHA256 `6948F515740C933E3462B6438DBFD40CC5E20AB545FDC80D3C46865CBD78362A`; it was replaced by the r8 build without a copy. The r7 CPL (SHA256 `983EEE96FADE970C6BB65A98FC85A8E463A04E3237D2A21687A63DC2B8AFB5D0`) is kept in `logs/rollback/20261128-classic-r7/`. The r6 CPL (SHA256 `A1A842CBE77A0215F4F214720970A8F0E0C188CA7599A30FBC5DD60F506C5A48`) is kept in `logs/rollback/20261128-classic-r6/`. The r5 CPL (SHA256 `89DDA897D205AA38F217B26A978E8C0891633C1955E9D7A34BAED280311B3E5E`) is kept in `logs/rollback/20261128-classic-r5/`. The r4 CPL (SHA256 `3577C3410F8D54BE106AF54E170C86058D389D8551E596BB04719AE7C8211346`) was overwritten by the r5 build without a copy; r4's anti-aim is reproduced by the settings line in the r5 section. The r1 CPL (SHA256 `D1BA8EDA443D3247F4C5F60DF5C28A68EEDCDB673D8F7940C5ACFCF5EFEB9613`) and its source are kept in `logs/rollback/20261128-aa-r2/`.

## r16 - Against celebrity$models and the players who out-kill me (resolver memory, pitch split, probes)

Built on r11 (r12-r15 stay reverted). Every raw log, counted per opponent:

| | celebrity$models | everyone else |
|---|---|---|
| Kills / deaths between us | 5 / 16 | |
| My shots lost because I died before the server ran them | 21% (14 of 66) | 3% |
| My head hits per resolved shot | 20% (7 head, 15 body, 13 resolver misses) | ~27% |

He stands still (choke 13, moved 0 units) and holds long angles at 700-1500 units. At 210 ms ping my follow-up shots
rarely land before he kills me, so my first shot or two decide the duel. His network pitch is always 179.91: at 90 my
last hits on him were 0 head / 4 chest, after the pitch arm moved to -90 2 head / 1 chest (both at yaw -90). Pitch
memory already starts him at -90 (`Compitator_Ware_Pitch.bin`: arm 1, 2 heads 1 body). Two things still worked
against the first shots:

- **`Resolver_Memory_Keep`** (default 1): a connect into a slot zeroed the saved resolver memory of whoever had it
  last (his: 10 remembered shots on 27 Nov, 4 on 30 Nov). Now his counters stay under his name, and resolver and
  pitch memory are saved every minute through a temporary file (the r13 fix, which went out with the r12-r15 revert).
  `0` is r11.
- **`Resolver_Pitch_Context`** (default 1): yaw evidence was keyed by the network pitch only, so his shots modeled at
  90 (27-29 Nov head hits at yaw 90, 0, 45, 135) and at -90 (30 Nov, -90 only) shared one table. Memory restarted him
  at 0, and probes went to 90 and 0, all misses. With a learned -90 arm his shots now count in the "looking up" pitch
  contexts. Arms 0 and 2 (darkniger, everyone with a real pitch) are unchanged. No new contexts, same
  `Compitator_Ware_Resolver.bin` format. `0` is r11.

The first shot of the next game against him still starts from his whole history (the -90 contexts are empty for
him).

### r16 against everyone who out-kills me (offline replay)

45 players have killed me more than I killed them (1166 deaths, 575 kills). Against them my head hits per resolved
shot are 15.2% (4217 shots), against everyone 18.3%; their head hits per shot on me are 9.8% (everyone 8.0%), so the
gap is on my side. `tests/resolver_policy_replay.py` replays every head-aimed shot of all ten logs in order: each
resolver variant picks the angle it would fire, all learn from the same logged results, and a pick is scored by the
player's leave-one-out head rate at that angle and pitch (model; the angles actually fired score 28.7% against an
actual 27.5%) and by the real result where the pick equals the fired angle (replay). On r11+ shots its r11 learner
picks what the live bot fired (46.9% vs 46.1% model, same angle 58% of the time).

| head hits per resolved shot, adverse players (1705 shots) | model | first shot of an encounter |
|---|---|---|
| r11 | 32.69% | 37.03% |
| r16 resolver (memory kept + pitch split) | 33.84% (+1.15) | 39.03% (+2.0) |
| memory kept only / pitch split only | +1.08 / +0.17 | +1.86 / +0.14 |

Prior weight, exploration, halving, failure halving, a population prior and fewer contexts all stayed within 0.5 of
r16, so the learner was left as it is. The loss was in the probes (when the resolver's angle shows no head, a probe
fires at another angle). All logs, real results:

| shots | n | head % | adverse n | adverse head % |
|---|---|---|---|---|
| normal | 2842 | 32.0 | 1444 | 27.4 |
| probe, evidence-ranked | 257 | 37.7 | 107 | 34.6 |
| probe, rotating, angle at 0.6+ of the resolver's | 59 | 33.9 | 30 | 26.7 |
| **probe, rotating, angle under 0.6 of the resolver's** | **143** | **25.2** | **79** | **19.0** |
| **after a probe, at its angle** | **128** | **24.2** | 45 | 26.7 |

- **`Probe_Isolate`** (default 1): a probe used to become the resolver's angle and drop the memorized one, so the next
  shots followed it. Now the probe is one shot; a head hit with it still moves the resolver there. `0` is r11.
- **`Probe_Evidence`** (default 1): the rotating probe skips angles the resolver rates under 0.6 of its own angle
  (`Boost_Combat_Policy::Probe_Evidence_Allows`). The evidence-ranked probe is unchanged. `0` is r11.

Estimated together, adverse players: about +1.9 head hits per 100 resolved shots (27.5% to about 29.4%); everyone
about +2.0. `python tests/resolver_policy_replay.py --adverse --probes LOGS` reproduces the probe table on new logs. Anti-aim is untouched: his 10-of-14 hit rate came on r13.1/r14 with the reverted forced short choke groups, and
he hasn't played r11's defense yet. Low-damage wall shots hit the head more often than open ones (17.6% vs 6.6%,
all opponents), so wall shots are untouched too.

Validation: `tests/run_tests.ps1` 25 suites pass (new r16 context and probe checks in `boost_combat_policy`); Release/Win32
rebuild without warnings (`logs/build/V7_6_1_R16_BUILD.log`, `V7_6_1_R16_CHECKS.log`). Not yet played.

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
