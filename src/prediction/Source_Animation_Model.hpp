#pragma once
#include "../aim/Combat_Angles.hpp"
#include <algorithm>
#include <cmath>

// Moving-player feet convergence from Valve's base_playeranimstate.cpp.
// This is a client estimate of command processing, seeded from the local
// animation state. Server processing and server hitboxes require live feedback.
inline float Source_Animation_Converge(float feet, float eye, float interval, float rate = 720.f)
{
    const float delta = std::remainder(eye - feet, 360.f);
    const float distance = std::fabs(delta);
    const float scale = std::clamp(distance / 45.f, .01f, 1.f);
    const float move = distance > 90.f ? distance - 90.f : rate * interval * scale;
    return std::remainder(distance < move ? eye : feet + std::copysign(move, delta), 360.f);
}

inline float Source_Animation_Legacy_Offset(float desired, float interval, int index)
{
    const float step = 720.f * interval;
    const float amount = std::clamp(std::fabs(desired), 0.f, 90.f);
    float offset;
    if (amount >= 45.f)
    {
        if (index == 0) offset = 75.f;
        else if (index == 1) offset = 150.f;
        else if (index == 2) offset = amount > 90.f - step ? 200.f : 90.f + amount + step;
        else offset = amount > 90.f - step ? 150.f : amount + step;
    }
    else
    {
        offset = amount + step;
        if (offset < 45.f) offset = amount / (1.f - step / 45.f);
    }
    return std::copysign(offset, desired);
}

struct Source_Animation_Model
{
    float Feet = 0.f;
    unsigned int Command = 0, Session = 0;
    int Samples = 0;
    bool Valid = false;

    void Reset() { *this = {}; }
    // One replayed command establishes continuity from the validated native
    // seed. Waiting for three prevented correction in short post-reset groups.
    bool Ready() const { return Valid && Samples >= 1; }
    void Prepare(unsigned int command, unsigned int session, float seed, bool moving, float interval)
    {
        // Keep validation ahead of arithmetic under the release fast-math
        // assumptions, including when the seed's bits are known to the caller.
        volatile float observed_seed = seed;
        seed = observed_seed;
        if (!moving || !Combat_Angle_Finite(seed) || !Combat_Angle_Finite(interval)
            || interval <= 0.f || interval > .05f)
        { Valid = false; return; }
        if (!Valid || Session != session || command != Command + 1u)
        {
            Feet = std::remainder(seed, 360.f);
            Samples = 0;
        }
        Command = command;
        Session = session;
        Valid = true;
    }
    float Guide(float base, float desired, float interval, float legacy, int index = 0, int remaining = 1) const
    {
        if (!Ready() || !Combat_Angle_Finite(base) || !Combat_Angle_Finite(desired)
            || !Combat_Angle_Finite(legacy) || !Combat_Angle_Finite(interval)
            || interval <= 0.f || interval > .05f) return legacy;
        desired = std::clamp(desired, -90.f, 90.f);
        const auto error = [&](float offset)
        {
            float choked = Source_Animation_Converge(Feet, base + offset, interval);
            for (int follow = 1; follow < std::clamp(remaining, 1, 21); ++follow)
                choked = Source_Animation_Converge(choked,
                    base + Source_Animation_Legacy_Offset(desired, interval, index + follow), interval);
            const float sent = Source_Animation_Converge(choked, base, interval);
            return std::fabs(std::remainder(sent - base - desired, 360.f));
        };
        float selected = legacy;
        float lowest = error(legacy);
        // Include the existing guide, then choose a command that improves the
        // modeled result at the planned send. No world or bone traces.
        for (int sample = 0; sample < 24; ++sample)
        {
            const float offset = sample * 15.f;
            const float candidate = error(offset);
            if (candidate + .001f < lowest) { lowest = candidate; selected = offset; }
        }
        // Solve the fade-rate branch for an exact pre-send pose when it is
        // reachable in one command. This avoids a grid-size residual at small
        // magnitudes once the feet have crossed to the intended side.
        const float step = 720.f * interval;
        const float before_send = std::fabs(desired) < 45.f
            ? desired / (1.f - step / 45.f) : desired + std::copysign(step, desired);
        const float delta = std::remainder(base + before_send - Feet, 360.f);
        float goal_delta = delta;
        if (std::fabs(delta) >= step * .01f)
        {
            if (std::fabs(delta) <= step) goal_delta = delta * 45.f / step;
            else goal_delta = delta + std::copysign(90.f, delta);
        }
        const float exact = Feet + goal_delta - base;
        if (error(exact) + .001f < lowest) selected = exact;
        return selected;
    }
    void Advance(float eye, float interval)
    {
        if (Valid && Combat_Angle_Finite(eye) && Combat_Angle_Finite(interval) && interval > 0.f && interval <= .05f)
        {
            Feet = Source_Animation_Converge(Feet, eye, interval);
            Samples = (std::min)(Samples + 1, 3);
        }
        else Valid = false;
    }
    float Desync(float eye) const { return std::remainder(Feet - eye, 360.f); }
};
