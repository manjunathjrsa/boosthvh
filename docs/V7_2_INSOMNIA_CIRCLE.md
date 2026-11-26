# V7.2: Insomnia circle-strafe adaptation

Reference: deathcore2013/insomnia-css-v34, commit
`22513b9f74b53582c0a18da7cfadbe801b82eb8e`,
[Stuff.cpp: BigPolishAutostrafer and its helpers](https://github.com/deathcore2013/insomnia-css-v34/blob/22513b9f74b53582c0a18da7cfadbe801b82eb8e/Stuff.cpp#L858-L936).

The reference keeps an accumulated movement yaw, adds a speed-based angular
step, uses a fixed negative sidemove, and adds a correction based on remaining
time before a predicted obstruction. The prior v7.1 side-selection controller
has been replaced with this approach.

## Controls and integration

Hold **C**. Settings still provides the circle toggle and key capture. This
application retains automatic jump timing on C; the reference activation is
V inside its Space-held auto-strafe path. Ordinary Space strafing is unchanged.

On activation the movement yaw starts at the current view yaw. It then advances
by `degrees(atan(30 / horizontal_speed))` plus the squared remaining collision
time. Zero speed uses a finite 90-degree step. Sidemove is `-450`, forwardmove
is zero, and the accumulated yaw drives the existing movement correction.
Camera and aim angles can change independently. Duplicate command callbacks
do not advance the phase; release, respawn, focus loss, clock rewind or command
discontinuity resets activation. There are no side reversals, tighter-turn modes
or outward-braking controller left from v7.1.

## Bounded lookahead

The adaptation keeps a 1.5-second horizontal lookahead and the solid-content
collision mask. It uses this project's feet-based hull and coordinate system.
Forecast headings advance once per step; the reference helper doubles its
absolute heading and relies on a floating-point equality inside an open loop.
Those implementation errors were corrected during integration.

Closed-form circular endpoints allow at most 12 coarse hull sweeps, with up to
four more for the first obstruction. Hull padding encloses intermediate bends.
Each plan checks a 0.35 ms soft budget before a trace; an individual engine trace
cannot be interrupted. Cache reuse is limited to 40 ms and invalidates after
position, direction, speed, hull or interval changes. An incomplete clear scan
does not count as a clear path. Stale corrections expire after 100 ms.

`CIRCLE START` identifies the Insomnia adaptation. `CIRCLE SOURCE` reports yaw,
step, correction, trace/cache/budget counters and average/maximum controller
time. This forecast is horizontal collision assistance, not navigation or an
exact future server movement replay.

## Release

The menu/HUD work reductions and opt-in shift setting from v7.1 remain.
Only the circle implementation, its integration, version markers and docs change
in v7.2. The reference checkout in `_references/` is read-only project research;
its build scripts and unrelated features were not executed or integrated.

Build: Release Win32, installed ClangCL/MSBuild. Output:
`Release/Compitator_Ware_v7_2.cpl`; details and SHA256 hashes:
`Release/V7_2_BUILD_MANIFEST.json`. The v7.1 binary is retained for rollback.
Main/latest aliases are copied only if writable, without stopping the game.

Validation is compilation/linking and static source inspection only. No gameplay,
simulator or regression executable was run. Movement feel and FPS remain
unmeasured in game. Restart an already injected game before loading the new build.
