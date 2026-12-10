#pragma once
#include "Anti_Aim_Classic.hpp"
#include "../prediction/Prediction_Timing.hpp"

inline int Classic_Latency_Choke_Cap(float speed, float interval, int minimum, int maximum,
    float outgoing, float incoming, float jitter, unsigned random)
{
    const int original = Classic_Mid_Choke_Cap(speed, interval, minimum, maximum, random);
    if (!Prediction_Time_Finite(speed) || speed < 0.f || !Prediction_Time_Finite(interval) || interval <= 0.f || interval > .1f
        || !Prediction_Time_Finite(outgoing) || !Prediction_Time_Finite(incoming) || !Prediction_Time_Finite(jitter)
        || outgoing < 0.f || incoming < 0.f || jitter < 0.f || outgoing + incoming < .12f) return original;
    maximum = std::clamp(maximum, 0, 21); minimum = std::clamp(minimum, 0, maximum);
    if (speed * interval * (maximum + 1) > 64.f)
    {
        // Enough room for the estimated 64-unit crossing and native extra
        // choke jitter, rather than an unconditional 21-command ceiling.
        // The send decision still checks actual displacement separately.
        const int crossing = static_cast<int>(std::ceil(64.f/(speed*interval)));
        const int cap = (std::max)((std::max)(minimum,4),crossing+2+static_cast<int>(random&1u));
        return (std::min)(maximum,cap);
    }
    const int low = (std::min)(maximum, (std::max)(minimum, 4));
    // Queue budget is a local delivery heuristic, not a server latency guarantee.
    // Preserve the existing four-command AA floor and respect explicit user limits.
    const float available = (std::min)(.06f, .25f - outgoing - incoming - 2.f * (std::min)(jitter, .05f));
    const int timed = available > 0.f ? static_cast<int>((std::min)(22.f, available / interval + .0001f)) - 1 : low;
    const int high = (std::min)(maximum, (std::max)(low, (std::min)(7, timed)));
    return low + static_cast<int>(random % static_cast<unsigned>(high - low + 1));
}
