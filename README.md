# COMPITATOR WARE

Counter-Strike: Source v34 application. Current retained build: **v7.6.38**.

v7.6.38 fixes the v7.6.37 forecast. Forecast hits now teach the pose model
using the target's true position when the shot ran. Before, that happened only
when the path guess was within 8 units, which was 6.5% of logged checks. A
grounded fast target now jumps with gravity. The hedge path runs only when it
can differ, and on the ground the no-jump hedge slows with the game's friction.
Copies no longer cost timing slots or anti-aim planner budget.

v7.6.37 enables forecast pose selection over valid cached yaw geometry and up to
six timing/path hypotheses. A bounded turn or landing alternative uses remaining
command budget. Forecast contacts learn separate pose evidence only after a
matching reliable position grade; large path errors and misses do not punish yaw.
No extra firing cooldown is added. Scores rank client hypotheses and require
live verification against Kaise and other opponents.

v7.6.36 removes the additional accuracy-recovery delay, adjacent-input delay and
automatic precision/slow-weapon forecast floors. Only the explicit forecast
minimum remains (default 4%), with native readiness and head-first/world checks.
The optional forecast range cap now defaults to zero; predicted points are still
checked against the native weapon range. Firing blockers now identify forecast
confidence, range, timing and motion instead of masking them as record validity.

v7.6.35 adds precision single-shot firing: native-ready attack pulses, at most
six additional ready ticks for worsening measured spread, and a 25% modeled
head-forecast floor. It permits only one attack in a generated burst. Arrival
calibration can explore +8/+12 timing hypotheses only after repeated boundary
under-counts. Near-equal AA actions gain a small independent mixture while
retaining learned preferences. Auto stops combat retries when a correction
absorbs the whole extra-command window. Offline arrival comparisons now respect
the time feedback actually arrived. Runtime hit/health gains remain unmeasured.

v7.6.34 validates compensated forecast head rays even with spread sampling off,
uses the saved pose's origin for translated geometry, and stops Auto combat
shift retries after corrections beyond the extra-command window. Low-speed AA
groups shorten under visible, incoming or post-shot pressure. ESP now paints
through the main HUD, with weapon names, readable distant boxes, offscreen
markers and expiring, labelled last-seen positions. Cosmetic refresh work stays
bounded. The v7.6.33 scan structure, arrival calibration and v7.6.32 command-time
budget remain. Gameplay improvement and server hitboxes cannot be reconstructed
from these client logs.

v7.6.33 learns, per opponent, how far the lag-compensation-breaker forecast
under-counts his packets before a shot runs (0-4 ticks, graded on every forecast
shot), lets combat shift bursts climb their own size ladder instead of reusing
the idle-trial window, and stops a single in-air position correction from
disabling shifting. The 1,940-line aimbot scan is split into phase functions with
unchanged logic. The world-trace cache, which never repeated a ray, is removed.
Frame spikes at a level change or quit are labelled as such, and position/velocity
corrections now log their size. Headshot_Only 1 stays forced.

v7.6.32 charges only the application's own command-hook time to the shared
2 ms optional-work budget, so the second command of a low-FPS frame no longer
starts with the budget spent (one-record aim scans, trimmed records, planner
fallbacks). Head-point preparation now runs until the fire gate opens, and the
planner/preparation log counters separate their causes.

v7.6.31 uses registered shot conversion to rank head-aim poses and adjust
wall-shot damage estimates. Evidence is separated by weapon, opponent, applied
pitch and path. Untried yaw probes and successful alternatives remain available.
AA side learning now accounts fully for body health damage. Frame budgets,
final geometry checks and compact HUD cards remain. Client-only estimates cannot
reveal authoritative server hitboxes or guarantee immunity.
See [changes and validation](CHANGES.md).
Gameplay gains for this release have not yet been measured.

## Layout

```text
src/
  aim/          Aiming, resolver, backtrack and weapon policies
  anti_aim/     Anti-aim patterns and defensive history
  core/         Initialization, configuration and utility keys
  diagnostics/  Statistics and path logging
  movement/     Strafe and movement hooks
  network/      Commands, packets and game events
  prediction/   Motion, animation and prediction
  render/       Menu, HUD, visuals and materials
  Entry_Point.cpp
third_party/    Byte_Manager and Redirection_Manager helpers
tests/          C++ checks and Python log-analysis tools
docs/           Configuration, implementation notes and references
logs/           Preserved runtime logs and build/audit records
build/          Generated compiler intermediates
Release/        The two retained application binaries and runtime data
```

## Retained builds

- [Current application (v7.6.38)](Release/Compitator_Ware.cpl)
- [Staged application (v7.6.38)](build/review/v38_build/Compitator_Ware.cpl)
- [Best baseline (v7.6.1)](Release/baseline/Compitator_Ware_v7_6_1_BEST.cpl)

Keep these two `.cpl` files. The main filename is the current build; build directly
into it instead of creating additional versioned or `latest` copies. Both retained
binaries were preserved byte for byte during this reorganization. Git history
contains previous source revisions and releases.

`Compitator_Ware_Resolver.bin` contains learned resolver data and is retained.
The application writes its live log and resolver data beside the loaded binary.
Earlier runtime logs are preserved in `logs/runtime/`.

The v7.6.1 baseline is kept in `Release/baseline/` for that reason. It rejects
the current 8-angle resolver file, starts empty, and on exit used to overwrite
the shared `Compitator_Ware_Resolver.bin` with only that session's players. That
happened four times on 27 November. Loaded from its own folder, it keeps its own
log and resolver file there. Its sessions no longer appear in the main log either.

## Build

Open `Compitator_Ware.vcxproj` in Visual Studio 2022 with the ClangCL toolset and
Windows SDK installed. Select **Release / Win32** and build. The output is
`Release/Compitator_Ware.cpl`; intermediates and import libraries go under `build/`.

PowerShell:

```powershell
& 'C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/MSBuild.exe' Compitator_Ware.vcxproj /t:Build /m /p:Configuration=Release /p:Platform=Win32
```

Run regression checks and the deduplicated historical audit with:

```powershell
./tests/run_checks.ps1 -Replay
```

Restart an already injected game before loading a different build.

## Controls and documentation

**Home** opens the menu, **V** toggles third person, **P** requests `cl_cmdrate 1`,
**Space** uses the selected v6.2 autostrafe, and **C** activates circle strafe.
The engine can clamp the requested command rate.

See [configuration and historical options](docs/CONFIGURATION.md),
[implementation notes](docs/V7_IMPLEMENTATION.md),
[circle-strafe adaptation](docs/V7_2_INSOMNIA_CIRCLE.md), and [change history](CHANGES.md).
The source layout changed; gameplay logic and the retained binaries were preserved.
