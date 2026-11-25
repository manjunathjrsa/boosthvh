# V7.6: bhop steering and performance

The latest v7.5 log segment runs from 16:15:59 to 16:17:26 on 25 November
2026. Six fully foreground performance windows ranged from 126 to 173 FPS
(median 150.5). Airborne movement averaged 986 and 1202 units/s in two Space
bhop windows. The short session contains no combat. Menu paint rose from about
0.10 ms to 0.70-0.73 ms in the menu-heavy windows; native packet processing
and prediction made up most of the measured Move time. These are mixed
workloads, so they do not quantify a controlled version-to-version regression.
The audit and original log hash are in
`Release/V7_6_MOVEMENT_BASELINE.json`.

## Movement

Previously, slow mouse movement used a computed velocity-relative wish angle,
but faster mouse movement switched to a fixed sidemove relative to the camera.
When the camera was far enough behind the desired acceleration direction,
that could apply a braking impulse. The branch also discarded forward input
and ignored the direction the user selected with WASD.

Space bhop now derives the wish direction from horizontal velocity on every
command. Input keys select the intended heading; the controller chooses a
turn side towards it while retaining the gain-optimal air wish angle. Under
strong air acceleration that angle is perpendicular to velocity. With weaker
acceleration, it uses the existing acceleration/tick/wish-speed/friction
calculation. The equations are based on Valve's
[AirAccelerate and AirMove implementation](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/shared/gamemovement.cpp#L1584).
The published SDK is a physics reference; binary offsets remain specific to
the installed v34 client.

Changes include:

- Full 450-unit movement input, WASD-relative target heading and forward
  launch assistance below 30 units/s.
- Balanced side selection close to the desired heading. Camera angles remain
  independent; steering has no frame-rate-dependent smoothing filter.
- Repeated callbacks for the same input command reuse the same movement
  result. Release, spawn, session changes and leaving ordinary bhop reset it.
- Jump timing continues through the existing ground/air button handling.
  Grounded jump-reset ticks preserve manual movement; auto-stop and auto-peek
  yield while jump is held, including C's automatic jump input.
- Ordinary air-strafe assistance is restricted to walking movement outside
  deep water. C's accepted Insomnia circle algorithm is retained.
- `BHOP STRAFE` logs actual horizontal speed and its sampled peak, effective
  wish speed, friction and angle every ten seconds during use.

Speed remains governed by the server's acceleration, friction, collisions and
caps. The latest replicated air-acceleration read was about 1.98 billion,
which already saturates the optimal-angle calculation. Increasing client
speed fields would not establish additional server-authoritative speed.
The native maximum-speed/base-velocity handling from v7.5 is retained.

## Performance

- Motion-arc collection keeps its fixed position window, but the fit is
  computed only on the first eligible extrapolation query after an update.
  Further commands reuse that result. Idle scenes avoid all arc fitting.
- Our own entity bypasses opponent motion/history processing. Native local
  prediction and network processing continue normally.
- Air-acceleration reads share one validated snapshot per rendered frame,
  avoiding repeated ConVar-parent memory queries in movement/combat code.
- Rounded menu/HUD geometry now submits its existing nonoverlapping strips
  through `ISurface::DrawFilledRectArray` in one call per shape (64-rectangle
  chunks for unusually large future shapes). Existing colors and geometry
  are retained. No textures or persistent GPU resources are allocated.

The rectangle-array layout follows Valve's
[ISurface IntRect contract](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/vgui/ISurface.h#L103).
The installed `vguimatsurface.dll` was inspected statically: timestamp
`0x46709861`, image size `0xD0000`, surface slot 13 at byte offset `0x34`,
direct implementation RVA `0x109C0`, forwarding thunks `0x14190`/`0x13930`.
The implementation reads two stack arguments, walks 16-byte rectangles and
submits one mesh batch. Runtime module/signature/slot checks gate this call;
other layouts use the existing individual-rectangle path. `UI BATCH` logs
which path is enabled.

## Validation and loading

Validation: Release Win32 build/linking, static source review and native
disassembly, plus a read-only log audit. No gameplay, injection, simulator or
regression executable was run. Speed, steering feel and FPS improvements
still require in-game confirmation.

Output: `Release/Compitator_Ware_v7_6.cpl`. Build hashes and alias status:
`Release/V7_6_BUILD_MANIFEST.json`. V7.5 remains available as rollback, with
pre-change source files under `_v7_6_rollback`. Restart the game before loading
the new module so the pinned previous DLL is replaced.
