#pragma once
#include <algorithm>
#include "Prediction_Timing.hpp"

// Timing calibration follows the simulated horizontal curve, rather than
// translating every hypothesis along the initial velocity. Vertical motion
// retains the original tick: only horizontal timing bias is learned.
inline bool Prediction_Path_Point(const float (*path)[3], int last, float tick, float correction, float* point)
{
    if (!path || last < 0 || !Prediction_Time_Finite(tick) || !Prediction_Time_Finite(correction)
        || tick < 0.f || tick > last) return false;
    const float selected = tick == 0.f ? 0.f : std::clamp(tick + correction, 0.f, static_cast<float>(last));
    const int first = static_cast<int>(selected), second = (std::min)(last, first + 1);
    const float fraction = selected - first;
    for (int axis = 0; axis < 2; ++axis)
        point[axis] = path[first][axis] + (path[second][axis] - path[first][axis]) * fraction;
    point[2] = path[static_cast<int>(tick)][2];
    return true;
}
