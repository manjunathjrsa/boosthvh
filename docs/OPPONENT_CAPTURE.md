# Focused opponent capture (r12.9.2)

As of r12.9.4 capture is enabled for **Maxpro and Kaise** by default. Load the current CPL before the
session; an already running older build cannot produce these new records.

| Setting | Default | Meaning |
| --- | --- | --- |
| `Opponent_Capture` | 1 | Enables diagnostic capture. Also on the AA menu. |
| `Opponent_Capture_Name` | Maxpro,Kaise | Comma-separated case-insensitive substrings used to find initial player names. |
| `Statistics_Log` | 1 | Existing buffered file logger must be enabled. |

A matched player stays bound for that connection, so renaming does not lose
capture. Name labels refresh at most twice per second. Connection resets,
disconnects, session changes and focus-setting changes clear bindings. Every
JSON row has a process-run ID, session, slot and connection generation; another
player reusing the slot is not merged into the old identity. This state belongs
only to diagnostics. It never selects an AA side, resolver angle or shot.

## Captured observations

`OPP CAP BIND` confirms that a player matched. `OPP CAP JSON` records:

- Networkable snapshots before the original PostDataUpdate call: pitch, yaw,
  yaw relative to the bearing toward us, simulation time and its gap, origin,
  velocity and movement flags. Same-simulation-time angle changes survive;
  exact duplicate snapshots are skipped.
- If our pitch resolver already replaced the entity pitch, the snapshot uses
  its preserved network pitch and sets `pitch_preserved=1`. This cached value
  must not be confused with a newly received pitch field. Native goal/current
  feet yaw and rendered yaw are explicitly labeled **local** reconstruction;
  rendered yaw can include our resolver's own changes.
- Every matching `weapon_fire`, `bullet_impact`, `player_hurt` and
  `player_death` event, including weapon, participants, hitgroup, damage and
  headshot flag. Shots directed at other players remain observable too.
- Floating-point impact positions and reconstructed client eye positions, so
  the report can estimate bullet direction. `latest_fire`/`fire_age` are temporal
  hints, not guaranteed unique associations between a bullet and a fire event.
- Our historical submitted pitch/yaw, movement, choke, firing status and AA
  model/guidance flags, where history is available. The event-to-packet timing
  remains estimated, as in the existing defensive feedback.

The installed v34 engine's event vtable was checked locally: slot 1 GetName
`200ACF10`, slot 6 GetInt `200ACE80`, slot 7 GetFloat `200ACE90`, slot 8
GetString `200ACEA0`. Capture checks these bindings before using optional
readers. Gameplay's existing event reader and bullet-distance calculation are
unchanged. Capture does not replace an integer-rounded gameplay impact with
new values that could change existing decisions.

Snapshots and events use the existing asynchronous logger. A shared rate
budget accepts up to 192 snapshot records per second and reserves headroom for
events up to 256 total accepted observations per second. Cumulative capture
drops and snapshot sequence gaps expose missing data. The existing logger can
also report its own buffer drops. Capture adds no traces, bone builds, pose or
network-field writes, movement changes, send rules or firing gates.

## After the session

The normal log remains `Release/Compitator_Ware_Log.txt`. Generate a report:

```powershell
python tools/opponent_capture_report.py Release/Compitator_Ware_Log.txt --name Maxpro --output build/review/maxpro-capture.json
```

The report follows connection keys through aliases, summarizes received
pitch/yaw and relative-yaw distributions, pairs fire events with preceding
received snapshots, and estimates impact-ray angles. It separates incoming
and outgoing damage and reports incoming head contacts by our estimated AA
context and by weapon.

**Head share** means head `player_hurt` events divided by all incoming
`player_hurt` events in that cohort. It is not head hits per enemy shot. The
report never treats all observed weapon-fire events as shots at us. Existing
`SHOT AT ME`, `MY SHOT`, `PREDICT CHECK` and `AA MODEL OUTCOME` records remain
available for deeper analysis and miss attribution.

Received eye angles omit untransmitted commands. Simulation gaps can include
loss or dormancy. A client cannot see the opponent's private resolver choices,
its code, or the authoritative hidden head pose from these observations.
Successful shots alone do not identify the algorithm. The useful next step is
to form testable hypotheses about visible AA patterns and which of our poses
are getting hit, then validate candidate changes across the shared global
policy before adopting them.

## Verification

`opponent_capture.cpp` tests focus matching, rename tracking, slot/session
isolation, deduplication and event-reserved rate limiting.
`opponent_capture_runtime.cpp` maps private fixture memory in its own process
and exercises the actual adapter with mocked engine dependencies. It verifies
preserved pitch, float impact/eye coordinates, outgoing participant direction,
weapon labels, JSON line sizes and unchanged entity bytes. It neither loads
game DLLs nor touches a running game. Python tests check alias isolation, hurt
denominators, preceding-only snapshot pairing and incomplete UTF-16 log rows.

The r12.9.1 CPL and source snapshot are preserved under
`logs/rollback/20261206-r12.9.1-before-opponent-capture/`. The AA/resolver and
movement implementations from r12.9.1 are unchanged by this telemetry build.

As of r12.9.5, event rows also include `my_configured` and `my_mixed` for AA mode attribution. The report separates mixed-mode packets; older rows retain unknown mode attribution. These observations are not a controlled effectiveness comparison.
