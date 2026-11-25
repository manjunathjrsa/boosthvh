# V7.1 circle strafe and frame-time changes

The circle controller below was replaced in v7.2 with the
[requested Insomnia adaptation](V7_2_INSOMNIA_CIRCLE.md). The frame-time changes remain.

25 November 2026. This release follows the v7.0 log ending at 12:46:04.
Validation is static inspection and Release Win32 compilation/linking only.
No gameplay, simulator or regression executable was run.

## What the latest log establishes

- At 12:44:10 the ten-second window recorded a 100 ms foreground frame,
  21.29 ms maximum command/send work and 26.04 ms maximum packet-reading work.
  Automatic shift trials were running during this period.
- Active movement windows at 12:44:30–12:46:00 generally reported about
  148–157 FPS. Movement work was roughly 2.35–2.57 ms per tick, predominantly
  packet reading and prediction; aimbot scan work was small in these windows.
- The 12:45:29 combat shift received a **-15 tick tickbase correction** and
  rolled back. Idle acknowledgements had not proved combat support.
- Another 100 ms foreground frame appears at 12:46:04, after rollback. Shifts
  therefore cannot explain every hitch. The logs do not isolate rendering,
  scheduling or other engine costs, or establish a measured FPS gain for v7.1.

## Circle strafe

Hold **C** during normal gameplay. Change or clear the key on **Settings → Circle
strafe key**. C is reserved by the window input hook while the feature is enabled
and gameplay owns keyboard input; its saved `radio3` binding is not rewritten.
Console, pause/menu, native VGUI keyboard focus (including chat), the application's
menu and loss of foreground focus suspend the feature. Native input calls are
checked against the installed v34 engine/vgui2 layouts and signatures.

Steering uses velocity direction, tick interval, replicated `sv_airaccelerate`,
weapon-limited wish speed and the existing predicted surface-friction field.
Below 30 u/s it builds forward speed; afterward it maintains the chosen turning
side. A/D or recent view turn supplies the initial preference. Normal steering
uses the speed-gain angle; near an obstruction the planner tries tighter angles
on the same side before considering a reversal. Reversals require better
clearance and a 300 ms hold. An imminent wall permits a short outward braking
input. The movement intent survives later aim/anti-aim angle correction.

The collision forecast integrates air acceleration per tick and uses up to six
swept-hull segments per candidate, enclosing intermediate curvature. Its normal
horizon is about 180 ms, capped at 36 simulated ticks. A clear held side needs
six traces; a plan has at most 24. The planner checks a 0.35 ms soft time budget
before each trace, which cannot interrupt an individual engine trace. Incomplete
forecasts do not count as clearance. Cache reuse is capped at 40 ms and
invalidates with movement, heading/speed/vertical changes, ground or hull changes,
physics parameters and command discontinuities.

This is collision avoidance, not navigation around a map or an exact server
movement replay. Gravity/jump estimates retain the project's existing constants.
Turning radius grows with speed, and server acceleration limits still apply.
`CIRCLE START` records activation/physics inputs; `CIRCLE PERF` records planning
cost, cache reuse, trace counts, budget stops and side changes.

## Frame-time changes

- Experimental shifts now default **off** (`V7_Shift_Mode 0`). They remain opt-in
  in Exploits; an old profile can explicitly enable them. Charging also yields
  to the circle key. This removes automatic startup trials and their burst work
  from the default path following the observed combat correction.
- Closed menus no longer remap all controls or scan the setting registry every
  paint. Open-menu mappings update only when their weapon/condition changes.
- HUD text/counters/measurement refresh at 10 Hz, with immediate shot-result
  updates; the watermark refreshes at 20 Hz. HUD panels use a small set of fills
  while the open menu retains its glass styling.
- Text widths use a larger hashed cache. Label shortening uses a bounded search
  instead of measuring every removed character.
- Auto-stop and auto-peek now run before movement intent is captured. Previously
  the correction step discarded their edits. Auto-stop yields to circle strafe.

No packet reading, prediction or server update processing was skipped to obtain
these reductions. No post-change FPS percentage is claimed before gameplay.

## References and local verification

The algorithm was checked against Valve's published
[air acceleration and jump handling](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/gamemovement.cpp),
[engine console API](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/cdll_int.h),
[engine UI API](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/ienginevgui.h)
and [VGUI input API](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/vgui/IInput.h).
These are movement/API references; their newer binary layouts were not copied
into v34. Local disassembly verified the packed hull layout and native UI getters:
engine console 0x20023FC0, engine UI 0x201A72F0, and relocated vgui2 GetFocus
RVA 0x9660 (singleton 0x6C420, table 0x5B0EC; timestamp 0x473A5866, image 0x75000).

Output: `Release/Compitator_Ware_v7_1.cpl`. Main/latest aliases are updated if
writable; versioned v7.0 and v6.2 binaries are retained. Build details and hashes
are in `Release/V7_1_BUILD_MANIFEST.json`. Restart an already injected game before
loading this version so the previous pinned module is not still running.
