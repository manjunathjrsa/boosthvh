# Night1717 audit — 28 November 2026

The relevant session is **17:05:35–17:25:10 IST**, from
`C:/Users/Home/Downloads/Compitator_Ware_Log.txt`. Its session header reports
v7.6.1, and the neighboring `Compitator_Ware_v7_6_1_BEST.cpl` matches the saved
BEST SHA256. The project's Release log ends at 16:21 and describes other builds;
it was not used to attribute this fresh session's deaths.

The runtime log was copied without modification into
`logs/rollback/20261128-night1717-r1/Downloads_Compitator_Ware_Log.20261128-172510.txt`.

## What changed during this session

These counts refer only to events naming NIGHT1717. They are logged outcomes,
not a controlled accuracy measurement; incoming events may be grouped and
unknown shot results are kept separate from misses.

| Window (IST) | Logged shots at him | Head hits | Body hits | Unknown results | Deaths to him |
| --- | ---: | ---: | ---: | ---: | ---: |
| 17:05–17:15 | 74 | 8 | 15 | 3 | 4 |
| 17:15–17:20 | 34 | 3 | 6 | 2 | 1 |
| 17:20–17:23 | 43 | 1 | 5 | 4 | 3 |
| 17:23–17:25 | 44 | 1 | 10 | 7 | 7 |

There are 195 logged shots, 13 head hits, and 15 deaths to him across the session.
In the final window, all 44 shots are extrapolated shots, with resolver angle
`none`. His reported pitch is 179.91 degrees throughout that window. Improving
the direct-record yaw ranking alone would not address those shots.

The final seven deaths are headshots, at 17:23:22, 17:23:51, 17:24:18,
17:24:33, 17:24:47, 17:24:55, and 17:25:06. At 17:25:06 the last hit was booked
on a firing packet with zero choked commands; some other fatal hits followed
non-firing packets. Anti-aim is deliberately interrupted to aim a shot, so it
cannot protect every firing command.

The final shots report approximately 179 ms client latency. An observed
prediction check at 17:25:05 was 80 units off, with both along-path and sideways
error; another check at 17:25:06 was 12 units off and accompanied a chest hit.
These are client reconstructions, not authoritative remote hitbox measurements.
The logs support degraded forecasting and lost shot races under latency, but
cannot establish the opponent's internal resolver or a single cause for every
death. Post-death unknown outcomes do not prove a particular server execution
order.

P requested `cl_cmdrate 1` at 17:05:56 and 17:13:01; the client stored 10.
That setting does not remove network latency. Its binding is preserved rather
than silently changed, and actual submission context now has separate logging.

## Focused corrections in v7.6.1-r1

1. **Head-first forecast verification.** The ordinary extrapolation path
   previously checked its compensated ray's first hitgroup only inside optional
   spread sampling. With the default spread minimum of zero, a ray could reach a
   body hitbox before the intended head point. The same translated client pose
   now receives one mandatory first-hitgroup check for head forecasts. Optional
   pose forecasts also require a positive compensated head score. This uses
   existing bones; it adds no bone build, world trace, firing hold, or cooldown.
   A rejected client ray is not proof of what the server would have hit.
2. **Submission-based defensive evidence.** Every input stages its context, but
   defense history and packet-distance statistics are committed only after all
   commands serialize and the native send-message function is called. The final
   input in that packet supplies the context. Missing final inputs create an
   unknown interval, and failed serialization creates no submitted evidence.
   Submission remains distinct from server acknowledgement.
3. **Reconnect isolation.** Existing reconnect resets omitted the legacy
   per-opponent anti-aim and break-lag result rows, current threat selection,
   and cover/bearing caches. Those slot-bound values now reset while pooled
   evidence and other players' rows are retained. The fresh session includes
   repeated reconnects, including slot 3 reconnecting at 17:20:39 and
   NIGHT1717's resolver memory binding to that slot at 17:21:43.

The baseline's direct-record resolver, motion and packet-arrival model, spread
threshold, optional waits, native fire gate, movement, choke decisions, and
key bindings are not retuned. In particular, r1 does not claim to fix all path
prediction error or eliminate the measured latency.

## Validation and rollback

Seven compile-time regression scenarios exercise final-input selection,
serialization failure, unknown intervals, packet bounds, reset, ring/command
wrap, and isolated reconnect clearing. They compile without executing a
simulator or launching the game. The Release / Win32 application build is also
checked separately, and source hashes verify that the baseline prediction,
movement, resolver-ranking, timing, and fakelag files are unchanged.

The saved BEST binary remains at
`Release/baseline/Compitator_Ware_v7_6_1_BEST.cpl`. The source checkpoint and
audit artifacts are in `logs/rollback/20261128-night1717-r1/`. Neither the
downloaded BEST CPL nor MM Server HvH is replaced. In-game improvement and
non-regression remain unmeasured until r1 is played with comparable settings.
