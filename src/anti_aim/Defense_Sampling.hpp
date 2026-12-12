#pragma once
#include "../prediction/Prediction_Timing.hpp"
#include <algorithm>
#include <cmath>

inline bool Defense_Vector_Valid(const float* p, float bound = 1000000.f)
{
    if (!p) return false;
    for (int i = 0; i < 3; ++i)
        if (!Prediction_Time_Finite(p[i]) || std::fabs(p[i]) > bound) return false;
    return true;
}

// Both sides must have comparable, complete samples. No evidence means no override.
struct Defense_Cover_Risk
{
    float Worst[2]{};
    int Samples = 0;
    bool Known = true;
    void Add(float left, float right)
    {
        if (!Prediction_Time_Finite(left) || !Prediction_Time_Finite(right) || left < 0.f || right < 0.f)
        { Known = false; return; }
        Worst[0] = (std::max)(Worst[0], left); Worst[1] = (std::max)(Worst[1], right); ++Samples;
    }
    int Side(int previous = 0) const
    {
        if (!Known || Samples == 0) return 0;
        const float margin = (std::max)(3.f, .08f * (std::max)(Worst[0], Worst[1]));
        if (Worst[0] + margin < Worst[1]) return 1;
        if (Worst[1] + margin < Worst[0]) return -1;
        // Keep a side only when it still has a measurable advantage.
        if (previous == 1 && Worst[0] + 1.f < Worst[1]) return 1;
        if (previous == -1 && Worst[1] + 1.f < Worst[0]) return -1;
        return 0;
    }
};

struct Defense_Peek_State
{
    bool Known = false, Now = false, Networked = false, Ahead = false;
    bool Send() const { return Known && !Now && Ahead; }
    bool Hold() const { return Known && Now && !Networked; }
};

template <typename Probe>
Defense_Peek_State Defense_Sample_Peek(int threats, Probe probe)
{
    Defense_Peek_State result;
    if (threats < 1 || threats > 3) return result;
    for (int enemy = 0; enemy < threats; ++enemy)
        for (int sample = 0; sample < 3; ++sample)
            for (int height = 0; height < 3; ++height)
            {
                bool visible = false;
                if (!probe(enemy, sample, height, visible)) return {};
                if (sample == 0) result.Now |= visible;
                if (sample == 1) result.Networked |= visible;
                if (sample == 2) result.Ahead |= visible;
            }
    result.Known = true;
    return result;
}

// Short tick-by-tick forecast. The caller supplies a player hull sweep; a
// collision stops extrapolation at the verified point instead of passing through walls.
template <typename Sweep>
bool Defense_Project(const float* origin, const float* velocity, float interval, int ticks,
    bool airborne, Sweep sweep, float* out)
{
    if (!Defense_Vector_Valid(origin) || !Defense_Vector_Valid(velocity, 4000.f)
        || !Prediction_Time_Finite(interval) || interval < .001f || interval > .05f || ticks < 0 || ticks > 8) return false;
    float p[3] = {origin[0], origin[1], origin[2]}, v[3] = {velocity[0], velocity[1], velocity[2]};
    if (!airborne) v[2] = 0.f;
    for (int tick = 0; tick < ticks; ++tick)
    {
        if (airborne) v[2] -= 400.f * interval;
        float end[3]; for (int axis = 0; axis < 3; ++axis) end[axis] = p[axis] + v[axis] * interval;
        float fraction = 1.f;
        if (!sweep(p, end, fraction) || !Prediction_Time_Finite(fraction) || fraction < 0.f || fraction > 1.f) return false;
        for (int axis = 0; axis < 3; ++axis) p[axis] += (end[axis] - p[axis]) * fraction;
        if (fraction < 1.f) break;
        if (airborne) v[2] -= 400.f * interval;
    }
    for (int axis = 0; axis < 3; ++axis) out[axis] = p[axis];
    return true;
}

struct Defense_Fire_Timeline
{
    struct Entry { float Received = -1.f, Feedback = 0.f, Eye[3]{}; unsigned Generation = 0; };
    Entry Entries[8]{};
    unsigned Next = 0;
    float Last = -1.f;
    void Reset() { *this = {}; }
    void Note(float now, float feedback, const float* eye, unsigned generation)
    {
        if (!Prediction_Time_Finite(now) || !Prediction_Time_Finite(feedback) || now < 0.f
            || feedback < 0.f || feedback > now || !Defense_Vector_Valid(eye)) return;
        if (Last > now) Reset();
        Last = now;
        auto& entry = Entries[Next++ % 8];
        entry.Received = now; entry.Feedback = feedback; entry.Generation = generation;
        for (int i = 0; i < 3; ++i) entry.Eye[i] = eye[i];
    }
    bool Match(float impact_time, unsigned generation, Entry& out) const
    {
        if (!Prediction_Time_Finite(impact_time)) return false;
        int matches = 0;
        for (const auto& entry : Entries)
            if (entry.Received >= 0.f && entry.Generation == generation
                && impact_time - entry.Received >= -.03f && impact_time - entry.Received <= .1f)
            { out = entry; ++matches; }
        return matches == 1; // overlapping fire events cannot be assigned reliably
    }
};
