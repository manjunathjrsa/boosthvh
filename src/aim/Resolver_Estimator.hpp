#pragma once
#include <algorithm>
#include <cmath>

// Head-hit estimate and selection score of one resolver angle for one enemy (Bruteforce.hpp).
//
// Calibration against the logged shots (Release/Compitator_Ware_Log*.txt, 4144 record-path head-aimed shots whose
// result says something about his angle: head, body hit, resolver or unknown miss; timing, penetration and
// extrapolated shots excluded). Each shot is predicted from the counters as they stood before it, per enemy, with
// the same halving at 40 shots, and scored with the Brier score; the last 40% of the shots are held out:
//
//   constant head rate (no model)              0.1852
//   previous estimate (prior weight 2 / 4)     0.1929   worse than no model
//   prior weight 8 / 16 (this header)          0.1833
//   prior weight 12 / 24                       0.1828
//
// Per-enemy counts of one angle carry little information: the whole-log head rate is 26% and the best angle (0,
// 30.7%) beats the worst common one (135, 19.1%) by 11 points, while a shot index inside a session does not change
// the rate (26.0% in the first ten shots, 24.6% after 60). The previous prior weights let two or three results move
// an angle's estimate by more than the whole difference between angles, so the choice followed noise; with the
// exploration term (0.16 * sqrt(log(total + 2) / (shots + 1)), up to 0.28 for an untried angle) larger than every
// difference in the estimates it was close to round robin: record shots by angle -90 1384, 0 1520, 45 990, 90 1269,
// 135 1279, so 18% of them went to the worst angle.
//
// Simulated enemies whose per-angle rates scatter around the logged pooled rates (Beta, 16-40 pseudo-shots), 120
// shots each, three shots in flight (counted as misses as before), mean head rate per shot:
//   previous weights and exploration 0.312-0.353   this header 0.325-0.358 (+0.5 to +1.4 points, more at high ping)
// Bursts stay on the two best prior angles instead of walking the list, because one pending miss no longer drops
// an angle below an untried one.

constexpr float Resolver_Global_Weight = 8.f;
constexpr float Resolver_Context_Weight = 16.f;
constexpr float Resolver_Explore_Weight = 0.06f;

// Context rate shrunk toward the angle's global rate, which is shrunk toward the angle prior.
inline float Resolver_Shrunk_Mean(float Global_Shots, float Global_Hits, float Context_Shots, float Context_Hits,
	float Prior = 0.5f)
{
	const float Global_Mean = (Global_Hits + Resolver_Global_Weight * Prior) / (Global_Shots + Resolver_Global_Weight);
	return (Context_Hits + Resolver_Context_Weight * Global_Mean) / (Context_Shots + Resolver_Context_Weight);
}

// The estimate plus a small bonus for angles tried rarely in this context (so no angle is dropped for good).
inline float Resolver_Shrunk_Score(float Global_Shots, float Global_Hits, float Context_Shots, float Context_Hits,
	float Context_Total, float Prior = 0.5f)
{
	const float Mean = Resolver_Shrunk_Mean(Global_Shots, Global_Hits, Context_Shots, Context_Hits, Prior);
	const float Explore = Resolver_Explore_Weight
		* std::sqrt(std::log((std::max)(Context_Total, 0.f) + 2.f) / ((std::max)(Context_Shots, 0.f) + 1.f));
	return Mean + Explore;
}
