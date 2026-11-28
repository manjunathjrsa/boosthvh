# V7.0 implementation — 25 November 2026

For the current v7.2 release, see [Insomnia circle strafe](V7_2_INSOMNIA_CIRCLE.md)
and [v7.1 performance changes](V7_1_MOVEMENT_PERFORMANCE.md).
In particular, shifts now default off; the settings below describe the v7.0 baseline.

This release implements the GUI, aiming/resolver, anti-aim and network plan in the
existing CS:S v34 client. Compilation and static source/binary inspection are the
validation performed for this release. No simulator, regression executable,
injection or gameplay run was performed. Hit-rate gains, server exploit support
and live menu behavior remain unmeasured.

## Menu and profiles

Press **Home**. The Midnight menu has eight pages: Aimbot, Resolver, Anti-aim,
Network, Exploits, Visuals, Profiles and Settings. Long pages scroll with the
mouse wheel or arrow selection. Named dropdowns replace numeric mode selectors.
Key rows capture a keyboard or mouse button; Escape clears a binding. Gameplay
binds are suspended while editing, while the menu is open or without focus.

Profiles accept 1–32 letters, digits, underscores or dashes. Save/load uses
`Profiles/<name>.ini` beside the loaded module, with format version 1. Saving
writes a fresh `.pending` snapshot before replacing the named profile; loading
validates names, finite numbers and bounds, and applies native console setters.
Weapon profiles are matched by the verified network class name rather than a
runtime address or the order weapons were encountered. Select an encountered
weapon in the Aimbot editor, enable its overrides, and use `-1` to inherit a
global field. A profile can restore previously encountered weapon classes before
they are equipped. Runtime cooldown observations are never saved.

## Aiming and resolver

- Head geometry comes from the active studio model's hitgroup-1 box and verified
  v34 hitbox-set field. Aiming and ESP share the model definition; head bone 14 is
  no longer assumed in those paths. Metadata uses a fixed 32-entry cache.
- Minimum wall damage, point scale, resolver coverage, optional spread threshold,
  grounded braking and sniper scope can be overridden per weapon. The damage
  key overrides wall-damage requirements; the body key respects forced head-only
  server policy. `Headshot_Only 1` stays authoritative even after body-kill events.
- A rejected current resolver pose permits at most two alternative probes: the
  best learned alternative after pending-shot reservations, then a rotating
  alternative. Each alternative tries at most two points. Record scanning keeps
  the two newest compatible records and its existing per-command budget.
- A pitch-arm, model/set or resolver-layout change can rebuild the newest record
  without inventing a new simulation update, arrival time or choke sample.
  Feedback and pending reservations carry model epochs and resolver revisions;
  reconnects discard pending shots for the recycled slot. Spawn invalidates
  feedback from the prior life.
- Optional spread scoring uses 64 stratified private RNG seeds and geometric
  intersections, with early acceptance/rejection. It verifies the installed
  vstdlib layout, exports, client seed site and existing seed-32 coefficients
  before use. It never seeds the engine's shared stream. Missing verification or
  an exhausted budget retains the mandatory compensated-ray check and reports
  the fallback. This is a conditional geometry score, not a measured hit rate;
  sampled rays do not repeat penetration traces or prove the enemy's pose.
- Auto-peek anchors on grounded key hold and starts returning after the shot's
  command is serialized. It uses a hull trace, cancels on manual movement or
  jumping, and abandons blocked paths or distances over 256 units. Automatic
  micro-movement is distinguished from manual input. It is not pathfinding.

Optional braking, scope, peek bindings and spread threshold start off. Braking
acts on grounded movement and skips jump commands. Since v7.6.1-r2 it needs a
gun with ammo that is ready within two ticks and a clear line from the eyes to
the head of one of the three nearest enemies; before, any enemy in the PVS
triggered it, which replaced WASD for whole rounds.
Scope requests are limited to recognized sniper classes and one per 500 ms.
The existing shot confirmation and weapon cooldown gates remain authoritative;
there is no new mandatory wait for an ordinary valid shot.

## Anti-aim

Manual left/right/back are relative to the player's view; the most recently
activated direction wins. Manual direction takes precedence over cover and
automatic yaw patterns. The inverter changes the final held side at a packet
group boundary. Pitch, base yaw and desync target remain coherent through the
group. Manual/inverted groups do not train the automatic side learner.

The existing random-quarter yaw, random desync magnitude, pose break and bounded
side-learning defaults remain. Named pattern families and standing/moving/duck/
air range overrides are exposed in the menu; `-1` inherits the global range.
Visibility weights and freestanding penetration comparisons are cached for no
more than 50 ms, invalidating on entity/weapon/threat changes, movement beyond
4 units, bearing changes beyond 3 degrees, reset or time rewind. No LBY mechanism
was added, and no pattern is claimed to make angles unrecoverable.

## Timing and experimental command shifts

Each command snapshots raw outgoing/incoming latency, execution time, tick
interval, interpolation, measured jitter and event delay. The monitor samples
outgoing latency at most every 100 ms into 32 samples, reporting median, scaled
median absolute deviation and p95. Jitter expands prediction uncertainty and
confirmation timeouts. Event delay is reported separately from raw flow latency;
it includes processing and event timing and is not an exact network RTT. These
changes do not reduce physical ping.

`V7_Shift_Mode`: **0 Off**, **1 Double tap**, **2 Shifted hide-shots**,
**3 Auto / trial** (default). `V7_Shift_Maximum` caps extra commands at 14.

The experimental controller validates the installed CL_Move, latency,
PacketStart and command-writer paths. It charges only while stationary,
grounded, focused, without combat/recent damage, and with conservative cover
checks. Movement, attack/use/reload input, an active peek or an unsafe threat
takes priority. Idle trials use 2, 4, 8, then 14 extra commands, with three clean
acknowledged prediction observations at each tested size. Charge skips command
generation; a trial/burst generates actual commands through CL_Move and the
existing prediction/writer/send paths. Existing choke plus the base and extras
must fit within 15 new commands. A tagged sequence map associates wire
acknowledgements with physical command identities independently of the aimbot's
existing seed-related command-number rewrite.

Double tap requires an observed predicted weapon cycle that fits the available
window. Every second attempt still passes the cooldown, prediction and geometry
checks; it cannot override server weapon cooldowns. Auto uses a single shot and
trailing anti-aim commands when a second attempt does not fit. Generated combat
scans share a 4 ms budget, after which further scans are skipped. This is not a
4 ms bound on all engine command generation or bone work.

Missing command generation/serialization, acknowledgement timeout, time rewind,
tickbase disagreement over two ticks, missing acknowledged prediction data, or
an acknowledged movement correction disables shifting for the connection and
returns to ordinary commands. Respawn clears a pending burst and charge while
retaining clean observations/fault status; server/map reset starts capability
observations over. Failed trials do not disable the ordinary aimbot.

Logs distinguish `SHIFT ATTEMPT`, `SERIALIZED`, `ACK`, `OBSERVED`, `OUTCOME`,
`SHOT RESULT` and `ROLLBACK`. Observed fire events are explicitly ambiguous and
are not unique per-shot attribution. Acknowledging commands with consistent
prediction does not establish extra damage, a successful double shot, or server
support for hiding a shot. Inspect those outcomes in game later.

## Diagnostics, build and rollback

The HUD shows raw flows, jitter/event delay, shot gate, record/context and shift
charge/status. Resolver's **Log current resolver evidence** action logs each
candidate's learned score, contextual attempts/heads and in-flight reservations.
Network and Exploits pages have snapshot actions. Startup identifies **v7.0** and
logs defaults; map/server resets carry a session ID.

Build Release Win32 with the installed ClangCL toolset:

```powershell
& 'C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/MSBuild.exe' Compitator_Ware.vcxproj /t:Build /m /nologo /v:minimal /p:Configuration=Release /p:Platform=Win32 /p:TargetName=Compitator_Ware_v7_0
```

The versioned output is `Release/Compitator_Ware_v7_0.cpl`. The main and latest
aliases are updated only if writable, without stopping the game. SHA256 hashes
are recorded in `Release/V7_BUILD_MANIFEST.json`. The existing
`Release/Compitator_Ware_v6_2.cpl` remains the binary rollback; selected original
sources are retained in `_v7_rollback/`. Set `V7_Shift_Mode 0` to disable automatic
trials without changing the rest of the release. Live behavior, performance and
accuracy need separate in-game evaluation; no percentage gain is asserted.
