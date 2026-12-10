# Native v34 AA model (introduced r12.9.1; activation corrected r12.9.3)

The active global classic yaw path now uses the animation planner. Previously
that path bypassed the predictive controller, whose model also excluded zero
speed. Existing pitch selection and the four shared movement-policy rows remain
in place; opponent identity does not select this controller's behavior.

`AA_Model_Mode` selects 0 (existing r12.9 yaw sequence), 1 (shadow evaluation),
or 2 (control, the default). Control requires the verified client code profile,
readable animation state, named native cvars, sane clock/velocity and a known
submitted observer state. Invalid state, discontinuity, unknown final input,
serialization failure or a planner overrun falls back to the existing sequence.
Manual directions, invert, shots, use and other view-preserving actions retain
their existing priority. The update adds no movement or packet-send decision.

## r12.9.5 air default

`AA_Model_Air_Mode` defaults to 1. In air the effective mode is the minimum of this setting and `AA_Model_Mode`; ground movement still uses the global setting (default 2). Air mode 0 retains legacy yaw without planning, 1 computes proposals while retaining legacy yaw, and 2 permits control subject to the existing checks. Mode 2 is experimental; native animation agreement does not establish remote head protection.

A packet spanning different effective modes is marked `mixed mode 1`; a ground-guided command can precede takeoff in that same packet. `AA MODEL OUTCOME` reports configured/effective mode and proposed/guided state. Opponent event rows include `my_configured` and `my_mixed`; reports keep mixed packets separate and label absent historical fields as unknown. Neither these cohorts nor the guided/fallback split are randomized comparisons.

## Model and selection

The typed adapter reads eye yaw/pitch, goal/current feet yaw, initialization,
last turn time, maximum body yaw and leg mode. Render yaw at state +0x40 is a
copy of current feet yaw, not goal yaw. It reads `mp_feetyawrate` and
`mp_facefronttime` rather than assuming their defaults. The body-yaw model
includes native idle timeout, idle goal adjustment, walking convergence and
velocity/backward-facing leg modes. Pitch is carried as context; this update
does not replace the existing fake-up pitch behavior with a new pitch model.

Eight uncertain initial yaw states receive the same generated commands. A
separate observer state receives only the exact final input matched after
serialization and message submission. Submission is not acknowledgement.
Candidate scoring also checks an observer that reconstructs continuously at its
last public eye yaw. These are hypotheses about update schedules; the remote
server's animation schedule and packet reception are not observable here.

The public sent yaw stays at the existing packet-held base plus sent offset.
The planner evaluates the original sequence and three signed torso targets
(60, 75, 89 degrees, clamped to native maximum). A bounded greedy angle search
builds each sequence, including its final public command. Selection maximizes
minimum modeled processing/observer feet-yaw separation; ties prefer smaller
terminal target error, then smaller command changes. Control requires a modeled
separation improvement over baseline exceeding 0.25 degrees. A 0.25 ms time
budget is checked during the search. Early sends and firing interruptions never
wait for a sequence to finish. Duplicate inputs do not advance the model twice.

Generated shots and explicit view actions advance the model with their actual
angles. Neither this planner nor the probe writes local pose/animation fields.
Standing divergence is an animation hypothesis, not an extra rendered character
or a guarantee that an opponent cannot hit the head.

## Exact installed binary checks

| Module | PE timestamp | Image size | Body yaw | ConvergeAngles |
| --- | --- | --- | --- | --- |
| client.dll | 4A9590E7 | 479000 | 2400A6E0 | 24009CE0 |
| server.dll | 4A959276 | 642000 | 220C5980 | 220C4AA0 |

SHA256 of the installed verification inputs:

- Client: `2d1abc6c4464d38da32ff4b2593f6e4169f8e0a6ccec252f4bd264d9a4a716a5`
- Server: `c60485d74fb9ac24ef2aa2a4cd86db4fb6ffce36ac4b1f39891cd906c9d2340b`

`tests/native_animation_oracle.cpp` maps these DLLs without initialization in an
isolated Win32 process. The client BodyYaw is exercised through the actual
project six-byte detour and seven-byte trampoline; its native math, server
BodyYaw, ConvergeAngles and AngleNormalize remain intact. The CRT remainder
thunk is connected to the system x87 `_CIfmod`;
engine clock, cvars, velocity, sqrt and final pose-setter dependencies are
replaced with fixtures. 192,000 native animation steps cover idle periods beyond
the timeout, initialization, movement transitions, backward leg modes, different
body limits, rates, frame times and wrapped angles. Feet/goal/turn timer and
torso output are compared. A separate check covers the runtime state adapter
and rejection of an incorrect cvar name. No live game or server is injected by
the test. Runtime code hashes exclude all six bytes of the resolver's detour.
The hook is installed before the runtime adapter is tested; the previous +5
check is shown to fail, the corrected +6 check passes, and a mutation outside
the detour remains rejected.

These checks establish the body-yaw math for the installed stock binaries.
They do not establish remote server modifications, lag-compensation storage,
client/server update cadence, authoritative head boxes or immunity to resolvers.

## r12.9.3 activation correction

The first live r12.9.2 capture showed `profile 0` throughout. The original
profile hash began at +5 while `Redirection_Manager` writes six bytes
(PUSH immediate address; RET). It included the patched RET and therefore
rejected every hooked client. Earlier unhooked native tests did not catch
this integration error. The corrected hash starts at `2400A6E6`, covers 485
bytes and expects `687492B3`. The complete convergence hash remains unchanged.
The original r12.9.2 CPL is retained for rollback.

`AA MODEL` now includes `native status`: 0 ready, 1 code profile, 2 unreadable
state, 3 initialization byte, 4 wrong state owner, 5 invalid native state values,
6 clock pointer, 7 feet-rate cvar, 8 face-front cvar, 9 invalid clock/interval/
velocity/cvar input, 10 eligibility guard. This distinguishes another adapter
problem from normal waiting for an observer submission or solver fallback.

## Head-box capture and diagnostics

`AA MODEL` logs mode/profile/observer validity, intended target, terminal
processing and observer feet estimates, conservative gap, baseline gap, terminal
error, guidance and fallback. Fallback codes: 0 selected, 1 invalid/inactive
state, 2 observer unknown, 3 no gap improvement, 4 time budget, 5 ineligible/send.
`AA MODEL SUBMIT` records exact submitted yaw, input, firing status and model
context. `AA MODEL OUTCOME` attaches the historical mode, guided-packet flag,
movement row and firing status to incoming shot results; attribution timing
remains estimated. No per-command disk writes are added in normal operation.

`AA_Model_Probe 1` enables an optional read-only native head-box capture twice
per second. It requires fresh cached hitbox bones, uses the model's actual head
hitbox/bone, and exports its full matrix and local bounds. Stale/missing caches
are rejected; the probe does not force bones or change a pose to obtain data.
Turn it off with `AA_Model_Probe 0` (default).

Export and validate captured native geometry with:

```powershell
python tools/aa_rig_probe.py Release/Compitator_Ware_Log.txt --output build/review/native-head-boxes.json
```

The exporter checks transform validity and produces world corners, centers and
native/model yaw differences. Its synthetic unit fixtures test the exporter
only. A read-only local capture cannot build both an authoritative server head
box and an observer head box for the same command; that two-rig comparison and
live head-hit reduction remain unverified. Geometry captures are not substituted
with rotated synthetic head points or treated as proof of a safe real head.

The pre-update CPL, source snapshot, user diff and memory files are in
`logs/rollback/20261206-r12.9-before-aa-model/`. All aiming/resolver changes,
movement fixes and visuals present in that snapshot are retained.
