# CSS v34 engineering audit — 6 December 2026

r12.9.6 is a diagnostics and correctness release. All 46 files under `aim`, `anti_aim` and `movement` match the task-start snapshot byte for byte. Changes elsewhere observe existing hooks, correct reporting, validate file inputs and publish worker timing safely. No targeting, resolver, anti-aim, movement or packet-scheduling policy was added or adjusted.

## Coverage and architecture

All **98 source/vendor files, 28,644 lines**, received an automated full-content scan for includes, symbols, allocation, threading, synchronization, IO and container sites. Manual inspection focused on entry/engine guards, hook boundaries, network and prediction timing, movement observations, material lifetime, profiles, logging, shutdown and performance reporting. The source inventory records every scanned file and its hash. This is broad coverage with focused manual review, not exhaustive formal verification of every line or raw offset.

| Area | Architecture and assessment |
|---|---|
| Build/dependencies | One Win32 ClangCL translation unit, `src/Entry_Point.cpp`, includes implementation headers in a required order. Windows SDK, CRT, WinMM and two local patching utilities. No downloaded Source SDK/package dependency. Existing modern C++ facilities require the current toolchain; compatibility means the v34 binary ABI, not a 2009 compiler. |
| Engine compatibility | Fixed engine/client addresses, PE timestamp/image-size/base guards and x86 calling conventions. Installed engine, client, MaterialSystem and vaudio_speex files match all four PE guards. [Game_Memory_Map.md](Game_Memory_Map.md) documents existing interfaces and offsets. Matching metadata does not verify every pointer, function signature or community-server plugin. |
| Networking | Move polls ReadPackets, with duplicate suppression for another engine call site. SendMove serializes commands; SendDatagram maps sequences to commands; PacketStart observes acknowledgements. These callbacks are not packet capture. Existing command/send/choke rules are unchanged. |
| Movement observations | PostDataUpdate captures simulation time, position, velocity, ground state and same-time changes. Existing bounded histories, curve fits and clock calibration feed other subsystems. New measurements read existing fields before resolver/animation processing. |
| Local prediction | PostNetworkDataReceived compares acknowledged history through native prediction-copy code and field tolerances. An `unordered_map` caches flattened field offsets and can allocate when discovering entries. Native transfer/tolerance behavior is unchanged. |
| Combat features | Record selection, extrapolation, aim points, resolver histories, AA controllers and spread logic exist. Their integration was inventoried and existing regression tests were run; their implementations were preserved. |
| Rendering/input | PaintTraverse/crosshair hooks draw UI and visuals. Material vectors retain lifetime/vtable checks and deferred application, and may allocate while discovering materials. Rendering and input implementations are unchanged. |
| Threading/lifetime | Most engine state assumes game-thread callbacks. Logging uses two 1 MiB buffers, a short pending-buffer lock and a serialized writer lock. Disconnect flushing intentionally waits for disk. Sound uses an interlocked request pointer. Workers and two prediction descriptors have process lifetime; the module is pinned and live unload is unsupported. |
| Performance | Section timers measure wall time, including descheduling. New Windows counters measure process/callback-thread CPU. Neither isolates GPU time or exclusive module CPU. Allocation frequency and engine callback concurrency were not traced live. |

## Confirmed defects and root causes

“Confirmed” identifies a demonstrated code defect or limitation, not proof that every associated failure occurred during play.

| Priority / ID | Root cause | Correction/status |
|---|---|---|
| P1 E01 | Slow frames increment once per Move tick without checking frame identity. Six ticks in one render count six slow frames. | Fixed: one valid sample per frame number, separate tick/section accounting, sampled frame mean/deviation/max and p95/p99. |
| P1 E02 | Reporting-window origins reset on clock rewind while preceding counters can survive. Map boundaries can mix statistics. | Fixed: explicit performance/prediction epochs on map/session changes, disconnect and clock rewinds. Ordinary rollover preserves frame identity to avoid counting the boundary frame twice. |
| P1 E03 | Every out-of-tolerance prediction field is labeled rubber-banding, including HUD, inventory and muzzle-flash fields. | Fixed: report acknowledged field differences and overlapping origin/velocity/tickbase/other snapshot counts. No change to native prediction copying. |
| P1 E04 | Header/chunk writes and flushes ignore failures, allowing incomplete logs to appear healthy. | Fixed: check write/flush/error results, publish failure and stop accepting log output after failure. Partial output can still be lost; no automatic storage-recovery claim. |
| P2 E05 | Snapshot helper dereferences null paths and passes excessive lengths to a checked CRT copy. Logger module/path lookup and truncation are unchecked. | Fixed: bounded path/payload checks, checked module-path results and filename capacity. Current bounded callers were not proven to encounter these failures. |
| P2 E06 | Worker maxima mix plain volatile reads with interlocked publication/reset. | Fixed: consistent interlocked compare/exchange publication for sound/log timing maxima. Reports still atomically consume the values. |
| P2 G01 | Network distributions cover outgoing latency only; read polls can be mistaken for packets. Continuous cadence/age/movement/CPU reports are missing. | Added bounded passive measurements; renamed read counters as polls. Unknown packet loss remains unknown. |
| P1 E07, remaining | DllMain performs substantial initialization, LoadLibrary/UI work and an infinite external-thread wait under loader-lock restrictions. | Confirmed lifecycle risk; no deadlock reproduced. Safe correction requires a separately tested entry/export/launcher lifecycle, rather than an incidental thread rewrite. |

The loader restrictions and potential deadlocks are documented in [Microsoft’s DLL best practices](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-best-practices). This supports E07; it does not establish that E07 caused the recorded spikes.

## Evidence and suspected causes

The frozen log contains r12.9.3, r12.9.4 and a later r12.9.5 session. The latest session has 27 ten-second performance/prediction reports: median reported window FPS **134**, median foreground share **100% of sampled ticks**, and worst focused frame **100 ms**. These historical windows are not a matched before/after benchmark.

The latest session reports **897 / 7,267 compared snapshots (12.34%) with field differences**. Per-field totals include 96 network-origin, 513 velocity, 306 tickbase, 51 muzzle-flash and 24 HideHUD differences. Totals overlap and may include repeated fields within a snapshot. This does not establish 897 visible movement corrections; comparisons also occur around spawn/death/weapon transitions.

Recorded section maxima include command work **12.12 ms**, aim scan **3.90 ms**, and packet processing **20.86 ms**. One 100 ms frame includes a read poll processing 104 snapshot callbacks and 124 entity updates: 17.83 ms total, with 2.63 ms in measured hooks. This establishes processing/delivery bunching, without determining whether its origin was the network, server, client scheduling or already queued work. The timers do not cover every part of the frame.

| Suspected issue | Evidence/limit | Needed evidence |
|---|---|---|
| Physical loss/jitter | User reports intermittent loss; callbacks can arrive bunched. | Verified packet receive sequences/denominator or external packet capture, aligned with server evidence. Gaps alone cannot distinguish loss, choke, scheduling and server pauses. |
| Server overload/plugins | Bursts are consistent with several possible causes. | Aligned server tick/plugin telemetry. No server access was available. |
| Application hot paths | Some command and packet wall-time maxima are substantial. | Live CPU/stack and allocator traces showing exclusive work. Wall time is not exclusive CPU time. |
| Movement mismatch | Acknowledged origin and velocity fields differ; same-time movement exists in existing tracking. | Classified reports and residual/transition observations. Position-difference velocity is an interval average, not authoritative instantaneous velocity. |
| Material concurrency/cache growth | Vectors and field-offset caches allocate while learning entries. | Callback-thread and allocator traces. No leak, unbounded growth or callback race was reproduced. |
| Raw pointer/offset assumptions | Numerous direct dereferences depend on build/context contracts. | Runtime object-lifetime and callback-contract verification; metadata guards alone do not validate pointers. |

No single network, server or prediction cause is assigned to all failures.

## Modified files and behavior

| Files | Important modification |
|---|---|
| `src/diagnostics/Runtime_Diagnostics.hpp` | Engine-independent cadence, CPU, frame and movement measurements, fast-float-safe finite checks and prediction-field categories. Bounded storage; no heap allocation. |
| `src/diagnostics/Diagnostic_IO.hpp` | Checked writes/flushes and interlocked maximum helper. |
| `src/diagnostics/Statistics.hpp` | IO/path failure handling, unique-frame accounting, epoch resets and ten-second CPU/network/update/movement/frame reports. |
| `src/core/Write_Binary_Snapshot.hpp` | Reject invalid paths, excessive lengths and invalid payload pointers before copying/writing. |
| `src/core/V7_State.hpp`, `Extended_Interface.hpp` | Diagnostic state, `Runtime_Diagnostics` setting and r12.9.6 identification. |
| `src/network/Copy_Command.hpp`, `Send_Datagram.hpp` | Observe existing latency values and completed send-call timing/returns. No send/angle decisions change. |
| `src/prediction/Post_Data_Update.hpp` | Read received entity state using existing networkable-relative offsets; no entity writes added. |
| `src/prediction/Post_Network_Data_Received.hpp` | Observe snapshot timing and classify/reset prediction reporting. |
| `src/network/Move.hpp`, `Write_Events.hpp`, `src/core/Shutdown.hpp` | Poll/reset reporting and correct window semantics. |
| `src/network/Event_Processor.hpp` | Atomic sound-worker maximum publication only. |
| `tests/binary_snapshot.cpp`, `diagnostic_io.cpp`, `runtime_diagnostics.cpp` | Invalid input, failed IO/save recovery, concurrent maxima, duplicate frames, clocks, cadence, slot lifetimes, CPU and classification tests. |
| `tools/runtime_diagnostics_benchmark.cpp`, project/docs | Standalone reproducible overhead probe, project registration and documentation. |

With `Runtime_Diagnostics 1` (default), these reports appear every ten seconds with an active channel:

- **NETWORK DIAG:** outgoing/incoming engine-reported latency mean/max and sample changes. At most ten samples per second avoid overweighting command bursts. Engine values are not verified physical one-way delays; sample changes are explicitly not packet-level jitter.
- **UPDATE DIAG:** snapshot callback/send-call interval mean/max/deviation, sub-1-ms bunching, gaps over 250 ms, ages and nonpositive send returns. Callbacks are not wire datagrams, and no undocumented return code is asserted to mean failure.
- **MOVEMENT DIAG:** unchanged-sim-time movement, simulation rewinds, ground transitions and position-difference/observed-velocity residual. Identity/fresh-state resets prevent cross-slot/life comparisons. Recently observed slots aged 250–1000 ms are counted without assuming they are alive/visible.
- **CPU DIAG:** Windows process and callback-thread CPU deltas. 100% means one logical CPU; process totals include the game and other modules. Invalid baselines are marked.
- **FRAME HEALTH:** unique sampled frames, mean/deviation/max and nearest-rank p95/p99 over the last at most 2,048 samples. Frames with no Move callback are absent; this is not a full render/GPU trace. Existing FPS uses engine frame-count deltas.
- **PREDICTION:** overlapping origin/velocity/tickbase/other snapshot counts, without claiming every difference was visible rubber-banding.

`Runtime_Diagnostics 0` disables the new network/movement/CPU observers. Corrected frame/prediction reporting remains in existing statistics. `Statistics_Log 0` suppresses formatted file output. The 250 ms threshold and storage caps define diagnostic categories only; no gameplay thresholds were retuned. Missing ages are -1. Zero samples do not establish zero latency/jitter.

## Build, compatibility and measurements

| Check | Actual result |
|---|---|
| Task-start baseline | 50 test groups passed. |
| Final suite | **52 test groups passed**, including existing combat/native-oracle checks and 15 Python cases. The existing `distribution_prediction.cpp:238` unused-variable warning remains in the test suite. |
| Forced clean rebuild | Release/Win32, ClangCL: **0 warnings, 0 errors**. |
| Actual frame-report replay | Both versions’ reporting functions compiled with a fixture clock pointer. One 60 ms render with six ticks: **old 6 counts → final 1**. After clock rewind: **old retains 6 → final 0**. |
| Actual prediction-report replay | Both versions compiled with the same field sequence. Final summary correctly reports origin 1 / velocity 1 / tickbase 1 / other 1, counting repeated velocity fields once per snapshot. Old output universally labels differences rubber-banding. |
| Synthetic overhead | Five rounds of 1,000,000 combined samples, optimized Win32/fast-float/SSE2, including four timestamp queries. Baseline workload **0.834 ns/sample**, instrumented **218.239 ns/sample**, added **0.217 µs/sample**. A percentile report measured **14.861 µs**. These are synthetic results, not live FPS gains. |
| Storage/allocation | Network/movement state 2,912 bytes; frame state 8,264 bytes; additional CPU/scalar state is small. Percentiles use an 8 KiB stack copy once per report. Observer paths add no heap allocation. |
| Binary | Win32 PE machine 0x14c; r12.9.6 header and diagnostic strings present. Installed main/versioned copies have identical hashes. |

No live r12.9.6 session, matched FPS comparison, packet-loss reduction, hit-registration gain, exclusive module CPU profile, sanitizer run or runtime race trace was performed. Application changes cannot eliminate propagation delay. Gameplay/targeting effectiveness was not optimized or claimed by this release.

## Release and evidence

Installed [current CPL](../Release/Compitator_Ware.cpl) and [versioned CPL](../Release/Compitator_Ware_r12_9_6.cpl).

SHA256: `5A31E7A8FC2C1DD4C472300F52F8AAC2C7E79C9EA24FBC76A3219072A0A9331A`.

Rollback: `logs/rollback/20261206-r12.9.5-before-engineering-audit/`, including exact task-start source/user changes and the prior installed binary. No commit was created.

Evidence is archived under `logs/build/V7_6_1_R12_9_6_*`: suite, clean build, benchmark, module guards, source inventory/comparison and compiled replay results. Reproduction drivers and generated C++ fixtures are included. The frozen runtime log is `logs/analysis/20261206-engineering-audit-baseline.log`, with historical/latest JSON summaries. Benchmark source builds independently of the game.

## Remaining work, in priority order

1. Load r12.9.6 in a fresh session and compare matched map/server/foreground windows. Read CPU, cadence and field categories together; do not assign every miss or spike to prediction.
2. Pair client packet capture and server tick/plugin telemetry to establish actual loss/burst loss and distinguish network/server/client delays. Do not invent loss percentages from callback gaps.
3. Trace representative spikes and allocations, then optimize a demonstrated hot path. Add callback-thread tracing if concurrency is suspected; offline tests do not prove the absence of races.
4. Design and test initialization outside DllMain, including launcher, failure, shutdown and compatibility behavior. This remains the principal structural reliability risk.
