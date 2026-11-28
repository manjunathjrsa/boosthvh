# Predictive defense (r4)

The 28 November r3 session at 20:16-20:20 still recorded nine deaths and 24 hurt
events naming the opponent, across 84 incoming shot groups. Non-firing packets
and packets beyond 64 units both took fatal headshots. These events do not
identify the enemy resolver's implementation; they show that group jitter and
side probability changes did not establish reliable protection.

## Control path

The new AA menu toggle **Predictive defense** defaults on. Its console setting
is `Defense_Controller 1`. Setting it to zero selects the previous control path.

`Defense_Animation_Controller` is seeded from the existing build's local
animation-state feet yaw, after the entity/vtable and readable-state checks. It
tracks all subsequent command angles, including actual firing and view actions.
Missing commands, respawns, session changes and AA configuration epochs trigger
a fresh seed. It does not equate local rendering with authoritative server pose.

Each choked-command decision projects a short command sequence and its final
send through five model cases: the nominal state, two nearby starting poses and
two animation rates. All cases receive the same proposed command sequence.
Model spread is carried through subsequent commands with a nonzero floor.
The controller chooses a low worst-case terminal error and makes immediate
progress when terminal scores tie. Bridge commands avoid ambiguous turns near
180 degrees. This replaces the repeated 75/150/200 degree guide on the supported
path; existing yaw-family and side policies supply the desired pose.

The final non-firing send command receives a separate check. If the preferred
bearing would lose the modeled offset, the controller can adjust it by at most
90 degrees. This correction is disabled for explicit manual/inverted control
and a selected freestanding cover side. Its objective includes a penalty for
departing from the preferred bearing. Repeated native send attempts are tracked
as commands rather than being assumed to have submitted a packet. With a long
native hold, the bearing bound may prevent the requested pose from being
reachable; the controller cannot remove that physical constraint.

`Defense_Packet_Controller` chooses a group at its start and releases the plan
only after the native send-message call. With default settings, the range is
4-7 choked commands, within the user's maximum. It uses speed and tick interval
to estimate whether 66 units are reachable within that range. It mixes feasible
break groups with shorter exposures instead of selecting one arm for ten
seconds. Recent pressure favors 4-5 when a short movement break is unavailable.
Braking under pressure can shorten an existing moving plan. Actual collisions,
turns and native rate limits can invalidate the displacement estimate; submitted
displacement is logged separately rather than treated as a successful break.

Active fake duck, experimental shifts, opt-in lag exploit, non-walking movement,
explicit manual direction/inversion, unsupported intervals and explicit minima
above seven retain their previous packet paths. Invalid local animation seeds
retain the prior yaw guide. Shot submission, firing gates, aimbot, head-only
targeting, movement and V/P behavior are not retuned.

## Feedback and cost

Submitted contexts record the planned group, requested desync and modeled final
desync. Controlled side feedback is accepted only when the model has sufficient
offset and is close to the request. Unknown model state remains unknown. New
packet policies do not contaminate the legacy choke-arm results.

The new kernel adds bounded angle arithmetic and guarded local state reads. It
adds no bone build or world trace. Existing explicit Cover_Lag traces remain on
their path. `DEFENSE COST` reports the planner's measured average and maximum
solve time; normal Copy_Command performance reporting includes the whole hook.
`DEFENSE RESULT` reports planned/actual choke and submitted displacement.
Neither diagnostic is a server acknowledgement or proof of remote hitboxes.

## Validation

The Release/Win32 build passes with zero warnings and errors. Thirty-six
compile-time assertions cover command continuity, firing interruptions, angle
wrap, both side changes, the five-case objective, final-command correction,
packet bounds, model spread, configuration isolation and previous feedback
regressions. A representative short-group case improves the modeled final pose
over the first two fixed guides. That result describes this model, not a
measured improvement against the opponent.

No game or simulator executable was launched. In-game hit avoidance and FPS
effects require subsequent play. AA changes client commands; server-authoritative
hit detection and opponents' valid shots remain able to kill the player.

The full pre-r4 source, CPL backup and r3 session are in
`logs/rollback/20261128-defense-controller-r4/`. The saved BEST CPL remains at
`Release/baseline/Compitator_Ware_v7_6_1_BEST.cpl`.
