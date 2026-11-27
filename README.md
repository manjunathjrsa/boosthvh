# COMPITATOR WARE

Counter-Strike: Source v34 application. Current retained build: **v7.6.24**.

This release builds the aimed (first valid) target's lag records first without
starving the others when one build overruns the budget, starts
untried resolver angles at each opponent's pooled head rate instead of 0.5,
keeps pitch slots that hold a learned arm, and summarizes enemy fire events
per 10 s. The v7.6.23 eight-angle resolver, defense profiles and top-centre
telemetry remain. See [changes](CHANGES.md). Gameplay gains are unmeasured.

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

- [Current application (v7.6.24)](Release/Compitator_Ware.cpl)
- [Best baseline (v7.6.1)](Release/Compitator_Ware_v7_6_1_BEST.cpl)

Keep these two `.cpl` files. The main filename is the current build; build directly
into it instead of creating additional versioned or `latest` copies. Both retained
binaries were preserved byte for byte during this reorganization. Git history
contains previous source revisions and releases.

`Compitator_Ware_Resolver.bin` contains learned resolver data and is retained.
The application writes its live log and resolver data beside the loaded binary.
Earlier runtime logs are preserved in `logs/runtime/`.

## Build

Open `Compitator_Ware.vcxproj` in Visual Studio 2022 with the ClangCL toolset and
Windows SDK installed. Select **Release / Win32** and build. The output is
`Release/Compitator_Ware.cpl`; intermediates and import libraries go under `build/`.

PowerShell:

```powershell
& 'C:/Program Files/Microsoft Visual Studio/2022/Community/MSBuild/Current/Bin/MSBuild.exe' Compitator_Ware.vcxproj /t:Build /m /p:Configuration=Release /p:Platform=Win32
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
