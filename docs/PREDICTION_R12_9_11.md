# r12.9.11: chord-turn forecast for extrapolated shots

Built 7 December 2026. Not yet checked in game.

## What the 7 December log showed

On r12.9.10 (session 11:59), 205 of 269 shots were logged as `MISS (prediction)` and 12 hit the head. On r12.9.8 the
night before, the figures were 88 of 304 and 44 head hits. The per-shot rates did not change:

| | r12.9.8 | r12.9.10 |
| --- | ---: | ---: |
| Extrapolated shots, head rate | 4-8% | 4% |
| Record shots, head rate | 22% | 18% |
| Extrapolated share of resolved shots | 107 / 276 | 246 / 257 |

The opponent broke lag compensation almost every packet. He bunny-hopped at about 1,280 u/s and choked 4-5 ticks
(64-80 units per packet). At a 193 ms ping, almost every shot was a forecast about 200 ms ahead.

## Where the forecast loses

This analysis replayed 1,450 extrapolated shots from 13 sessions (`PATH UPDATE` / `PATH SHOT`). It scored the distance
from the bullet ray to his real head, with his position taken from his last update before the shot ran.

* **Timing sets the limit.** The tick of his last packet before the shot can be guessed exactly 21% of the time (44%
  within one tick). One tick is about 13 units at his speed; the head radius is about 4.5.
* **The circle fits made it worse.** Where the client kept its chord-turn model, it matched a plain gated-turn reference
  (10.7% vs 10.6% of shots within 4.5 units). Where `Prediction_Motion_Arc` replaced it ("recent arc", 484 shots), it
  scored 7.4% against 11.0%. The validated short arc (`Prediction_Recent_Curve`, 135 shots) scored 8.9% against 13.3%.
  Within 4.5 units the totals were 48 vs 71: worse in 1 session, better in 6, tied in the rest.
* **Rejected changes:**
  * Raising `Extrapolate_Minimum_Hit`: the predictor's chance does not separate hits from misses (4.4% head at chance
    0.04, 0-4.5% at 0.07-0.10, over 953 shots). On a headshot-only server, a skipped shot is simply lost.
  * A turn model without the sign gate: 10.1-10.6% against 11.0%.
  * A learned packet-gap prior: +0.2 points, which is noise.

## Change

In `Forecast_Build_Parameters` (`src/prediction/Forecast_Runtime.hpp`), the arc and recent-curve fits no longer replace
the live forecast:

* The live forecast is now the chord turn, gated on the sign of the last two turns and clamped by air acceleration, or
  the motion window when it does not turn.
* The arc is still prepared for the `PREDICT MOTION` log.
* The recent curve stays model 3 of the forecast selector, which only runs as a shadow.
* `Extrapolate_Recent_Curve` therefore no longer affects aiming. Its menu row is removed; the console setting and
  profiles keep it.

`tests/forecast_parameters.cpp` checks that fitted circles leave the live model equal to the chord-turn model.

## Expected effect

This is a small gain, not a fix. Replayed, about 4 more shots per 100 arc-override shots pass within head radius, on
roughly 40% of extrapolated shots. Against an opponent who breaks lag compensation constantly, head hits on
extrapolated shots stay in the single digits. Lower ping (a shorter forecast) helps more than any model change.
