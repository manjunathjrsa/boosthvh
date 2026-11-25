# Combat delivery and waiting fixes — 23 November 2026

The latest inspected session ran from 18:40:14 through 19:24:12. Changes are in
the client source and built into `Release/Compitator_Ware.cpl`. They have not
been tested against the live server. A 20% combat improvement is **not verified**.

## Changes

- `Combat_Delivery.hpp`, `Aimbot.hpp`, `Extended_Interface.hpp`: single-phase,
  mixture and synchronization holds share a per-opponent budget. The new
  `Extrapolate_Wait_Ticks` defaults to 2 and is clamped to 0–6. At 100 tick,
  the optional budget is 20 ms. Previously the mixture could wait six ticks
  before a separate synchronization hold. Weapon readiness, confidence,
  geometry and obstruction checks still apply; this is not a guarantee of a
  shot within 20 ms. Frame scheduling and rejected points can add latency.
  Timers reset on a shot, spawn, server transition, clock rewind or a gap
  over half a second between hold requests. Shorter waits may reduce accuracy.
- `Statistics.hpp`: newer-shot feedback no longer prematurely closes an older
  shot. Missing feedback is reported as UNKNOWN, not proof the server failed
  to fire. It no longer trains an extra firing margin or rewinds the resolver.
  The existing conservative one-tick margin remains. The pending queue grows
  from 8 to 32; deadlines still bound retention. Legacy statistics counters
  named Unregistered now include these unconfirmed outcomes.
- `Copy_Command.hpp`: process pending feedback while dead as well as alive.
  Existing anti-aim application during non-firing commands is retained and
  measured directly. Firing angles and use/grenade view-preservation remain.
  The legacy impact-wait timeout no longer restores old resolver state.
- `Send_Move.hpp`: check command serialization success before submitting a
  packet. Log the shot serial and original input sequence when its commands
  are serialized and submitted. Submission is not server acknowledgement.
- `Event_Processor.hpp`, `Write_Events.hpp`: reset shared waits at lifecycle
  boundaries, clear pending feedback across servers, count local weapon-fire
  and impact events. Weapon-fire events are diagnostic and are not guessed
  into per-shot confirmations.

## Diagnostics for the next run

- `SHOT COMMAND`: shot serial, input sequence, target, tick, hide-shot state.
- `SHOT DELIVERY`: serialization/submission or serialization failure.
- `SHOT FIRE EVENT`: actual received local weapon_fire event; its association
  with a particular queued shot is still unproven.
- `COMMAND DEFENSE`: once per second, actual command counts with anti-aim
  applied, firing, preserving view, or lacking a base. Also reports local fire,
  impact and unmatched-impact counts. Angles on this line are the last command,
  not a reconstruction of server hitboxes.
- `FIRE WAIT`: sampled weapon-cooldown or previous-shot prediction guard.
- `AIM WAIT`: once-per-second sampled rejection mask across scanned candidates:
  1 invalid record, 2 point/safe-point rejection, 4 final ray verification,
  8 no extrapolation eligibility, 16 confidence, 32 optional wait,
  64 obstruction, 128 timing/range/identifier eligibility, 256 motion,
  512 bones/head-center construction. Multiple bits can be set. These messages
  are samples, not continuous wait-duration measurements.

## Validation and limits

- Release Win32 build with ClangCL.
- `tests/combat_delivery.cpp`: feedback arriving out of shot order, deadline
  boundaries, packet sequence wrap, firing/use exceptions, independent enemy
  timers, lifecycle resets, and repeated timing scenarios using production
  helpers. Five seeds (101, 202, 303, 404, 505), 20,000 scenarios each, passed.
- `tests/boost_combat_policy.cpp`: 60 checks passed.
- `tests/distribution_prediction.cpp`: 16 checks passed. Its synthetic model
  compares older prediction methods; its printed gains are not gains from this
  patch and are not a replay against NIGHT1717 or Kaise.
- `tests/prediction_timing.cpp`: passed.
- `tests/recent_combat_baseline.py`: read-only latest-session baseline,
  reproduced in `Release/Combat_Baseline_2026-11-23.json`.

The baseline records NIGHT1717 as the opponent responsible for the most local
deaths (12): 195 recorded shot outcomes, 11 head contacts, 43 body contacts,
134 logged misses and 7 unconfirmed outcomes. Cawok Gaming has 17 unconfirmed
outcomes among 36. These counts describe the old build and are not authoritative
server verdicts. Delayed event labels can be wrong.

The logs lack authoritative hitboxes, per-command visibility and server command
acceptance, so they cannot provide counterfactual kills for changed commands.
Repeatedly running their summaries or the existing Monte Carlo scripts cannot
establish a 20% performance gain. The shot-delivery root cause remains unverified
until the new diagnostics are exercised.

For a defensible comparison, capture separate baseline and changed-build
sessions on the same server with the same weapons, opponents and movement
conditions. Choose the metric before evaluation (for example head hits per
minute of alive engagement), retain all attempts and unknown feedback, and
report sample sizes and uncertainty. Use independent evaluation sessions, not
the sessions used to tune parameters. A 20% relative gain means a ratio of 1.20;
reducing an optional timer is a different metric and cannot substitute for it.

## Follow-up fixes (23 November 2026, after review)

- `Combat_Delivery.hpp`: the wait budget is per continuous wait episode. A gap of
  more than 0.15 s without a hold request (was 0.5 s) starts a new episode, so a
  later "better moment" is no longer skipped because an earlier one spent the budget.
- `Aimbot.hpp`: when the single-phase lead fires only because its budget ran out,
  it needs the exact packet-count confidence (`Extrapolate_Minimum_Confidence`),
  not the looser temporal-safe one. A forced shot is never weaker than one the old
  unlimited wait would have fired.
- `Statistics.hpp`: newer shots that already have their feedback are finished at
  once, even while an older shot is still waiting for its own (queue order kept).
  Resolver learning no longer lags up to 1 s behind an open shot.
- `Statistics.hpp`: UNKNOWN shots give their bruteforce step back again (same
  guards as before: no later shot moved on, nothing memorized, no hint shot).
  An untested angle is retried instead of skipped.
- `Statistics.hpp`: the fire-gate margin learner is back on, fed only by shots
  whose command was serialized and submitted. The 1-tick floor stays.
- Logging: `AIM WAIT` (reasons combined over the interval, with a scan count),
  `COMMAND DEFENSE` (counts summed) and `FIRE WAIT` are written every 5 s instead
  of every second.

## Round from the 23 Nov 21:33 log (first session on the 21:31 build)

What the log showed: FPS 57 -> 97 average, 50 ms+ frames 22.2 -> 2.7 per 10 s
(`Wall_Alpha 1`). 16 of 73 shots UNKNOWN; 19 MISS (record timing), all on stale records.

- `Statistics.hpp`: per-shot result deadline `Statistics_Shot_Deadline`: the learned
  delay, but never under 2 x the shot's latency + 0.25 s (cap 1.5 s). Ping spikes
  (356-512 ms) had events arriving after the deadline; several "UNKNOWN" shots had
  their `weapon_fire` logged right after.
- `Statistics.hpp`: a shot with no feedback fired before an enemy killed me is logged
  `UNKNOWN (I died before the server ran it ...)` and kept out of the fire-gate learner
  (4 of the 16 UNKNOWN were this).
- `Boost_Combat_Policy.hpp` `Classify_Miss`: a stale record counts as a timing miss
  only if his last update moved him more than 0.25 units per tick. A miss on a stale
  record of a standing target is resolver evidence. Before, every stale miss was kept
  from Bruteforce_Adaptive while stale hits were learned (stale 8/42 head, fresh
  6/26: not a timing problem). 5 new checks in `tests/boost_combat_policy.cpp`.

## Round from the 23 Nov 22:12 log (public server)

Previous round confirmed: unmatched UNKNOWN 16 -> 0 (only "died before" left);
record-timing misses 19 -> 1, resolver misses 2 -> 3 (stale misses now reach the resolver).

- Body damage counted on this server (3 of my 6 deaths and 1 of my 3 kills were body
  shots), but `Headshot_Only 1` kept the aimbot off the body: whenever the head was
  hidden nothing was fired (AIM WAIT bit 2 in all 45 lines), and 5 of 6 deaths came
  right after my first shot.
- `Event_Processor.hpp`, `Extended_Interface.hpp`, `Write_Events.hpp`: every gun kill
  without a headshot on the server is counted (knife/grenade/world excluded; the weapon
  is read through IGameEvent::GetString only after the vtable's GetName/GetInt slots
  are verified). From 2 such kills `Headshot_Only_Active()` returns 0 for this server:
  body aim, lethal body and body hitscan come back. Logged as `BODY COUNTS`. Reset on
  connect. The friends' head-only server has no body kills in any session, so it stays
  head-only.

## Enemy path logging for offline replay (24 Nov)

- `Path_Log.hpp` (new), hooked in `Post_Data_Update.hpp`, `Aimbot.hpp`, `Event_Processor.hpp`,
  `Write_Events.hpp`; setting `Path_Log` (default 1). Raw updates of enemies I extrapolate
  (`PATH UPDATE`: sim time, arrival time, packet length, position, ground, break) and each
  extrapolated shot (`PATH SHOT`: server time, eye, direction, aim point, predicted feet,
  lead, mode, confidence). Written only around extrapolated shots; behaviour unchanged.
- `Statistics.hpp`: rotated logs keep a timestamped name and never replace an older file
  (the 14-22 Nov archive in `Compitator_Ware_Log.1.txt` was one rotation from being lost).
- `tests/path_replay.py`: rebuilds each shot's history and his true spot when it ran, scores
  predictors (client baseline, no lead) with a train/test split by date.
