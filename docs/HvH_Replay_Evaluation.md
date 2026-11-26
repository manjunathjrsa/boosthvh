# Implementation plan for anti-aim pose and movement prediction evaluation

## Starting point

The November 21 Kaise session contains 47 outgoing shots. The client recorded 16 hits (14 chest and 2 arm), 24 misses labeled prediction, one miss labeled record timing, and six unregistered shots. One outgoing shot used a 190 ms forecast. The log records the client's diagnosis. Determining which estimates were wrong requires an independent reference. [Session log](../logs/runtime/Compitator_Ware_Log.1.txt)

Evaluate three quantities separately. Movement prediction estimates the opponent's position. The facing-angle resolver estimates the opponent's body yaw. The anti-aim check compares the local player's expected body yaw with the body yaw the server applied. A movement improvement can help the first metric while leaving the other two unchanged.

## 1. Collect normal matches

Use your own match logs against Kaise and other opponents, plus logs friends choose to share from their own perspective. Everyone plays normally. For each file, record its owner, session, build if known, map, and settings if available. Keep one entire later session aside for validation. A second recording of the same match belongs to the same split.

## 2. Parse the existing text log

Split at session headers. Read outgoing shots from `MY SHOT`, incoming shots from `SHOT AT ME`, and follow-up position estimates from `PREDICT CHECK`. Preserve the source line and original text. Map player slot to name within that session and time interval. Mark uncertain mappings as unknown. Friends' logs may use different slots, clocks, and viewpoints. Count overlapping recordings once for match totals and keep each viewpoint distinct when comparing its predictions.

**Reader acceptance check.** For the earlier Kaise exchange, reproduce 47 outgoing shots and their outcome counts above. Between the first and last named Kaise events there are 23 position checks for slot 2, with a median logged feet-position error of 33 game units. Use the individual error field in each row. The cumulative mean printed at the end of a row already includes earlier checks.

## 3. Measure what each log can establish

| Question | Evidence available during normal play |
|---|---|
| How accurate was movement prediction? | For position checks, summarize median and 95th-percentile logged error alongside the sample count. Compare predicted and observed packet counts. These are client reconstructions from later updates. |
| How did outgoing shots turn out? | Report hits, hit locations, classified misses, and unregistered shots. Use all outgoing shots as the denominator for overall hit rate. Record the exact denominator for every other rate. |
| How did incoming shots turn out? | Count incoming shot records and the subset marked as hits. Report hurt and death events separately because several event types can describe one shot. |
| How accurate were the estimated body angles? | An ordinary hit or miss leaves the actual body yaw unknown. If a server recording already contains tick-aligned body yaw, compare matching samples using the shortest angular distance. Otherwise leave angular error unscored. |

Do not pair shots across files solely because their displayed seconds match. If several candidates share a slot and timestamp without a unique identifier, report session-level totals and leave the event pairing unresolved.

## 4. Compare versions fairly

Build one summary per log owner, opponent, build, and session. Show counts beside rates. Where sample sizes allow, compare sessions with similar ping, movement conditions, and forecast horizons. A friend's result with a different build or settings provides context. It cannot stand in for your own before-and-after result. Mark unknown builds explicitly.

Choose the measurement before reviewing the reserved session. For movement prediction, one example is median logged position error together with its 95th percentile and number of checks. For match outcomes, also show shots without position checks so readers can see how much of the session the error estimate covers. Check whether a pattern seen against Kaise also appears in other matches and whether it repeats in the held-out session.

**Deliverable for later implementation.** An offline log reader, a Kaise fixture with the counts above, and a per-session comparison table. Include missing fields, ambiguous matches, and sample sizes. This workflow can start with the existing text logs alone.
