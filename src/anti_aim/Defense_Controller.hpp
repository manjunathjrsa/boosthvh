#pragma once
#include "../aim/Combat_Angles.hpp"
#include <algorithm>

// These functions model the moving-animation convergence used by the existing
// build. They estimate client command processing, not authoritative server pose.
constexpr float Defense_Wrap(float value)
{
    // Callers validate finite, bounded angles before using this arithmetic.
    while (value > 180.f) value -= 360.f;
    while (value < -180.f) value += 360.f;
    return value;
}
constexpr float Defense_Abs(float value) { return value < 0.f ? -value : value; }
constexpr float Defense_Turn(float feet, float eye, float interval, float rate = 720.f)
{
    const float delta = Defense_Wrap(eye - feet);
    const float distance = Defense_Abs(delta);
    const float scale = std::clamp(distance / 45.f, .01f, 1.f);
    const float move = distance > 90.f ? distance - 90.f : rate * interval * scale;
    return Defense_Wrap(distance < move ? eye : feet + (delta < 0.f ? -move : move));
}
constexpr float Defense_Pre_Send(float desired, float interval)
{
    const float step = 720.f * interval;
    if (Defense_Abs(desired) < 45.f - step) return desired / (1.f - step / 45.f);
    return desired + (desired < 0.f ? -step : step);
}
constexpr float Defense_Steer(float feet, float target, float interval)
{
    const float delta = Defense_Wrap(target - feet);
    const float distance = Defense_Abs(delta);
    const float step = 720.f * interval;
    float goal;
    // Two commands can cross any initial side without restarting a scripted
    // 75/150/200 sequence at every new packet or after a firing interruption.
    if (distance > 89.9f) goal = delta < 0.f ? -179.9f : 179.9f;
    else if (distance > step) goal = delta + (delta < 0.f ? -90.f : 90.f);
    else if (distance >= step * .01f) goal = delta * 45.f / step;
    else goal = delta;
    return Defense_Wrap(feet + goal);
}

struct Defense_Animation_Controller
{
    float Feet = 0.f, Last_Eye = 0.f, Last_Worst_Error = 0.f, Radius = 12.f;
    float Hypotheses[4]{};
    unsigned int Command = 0, Session = 0, Epoch = 0;
    bool Valid = false;
    constexpr void Reset() { *this = {}; }
    constexpr void Continue(unsigned int command, unsigned int session, unsigned int epoch, float native_feet)
    {
        if (!Valid || command != Command + 1u || Session != session || Epoch != epoch)
        {
            Feet = Last_Eye = Defense_Wrap(native_feet);
            Radius = 12.f;
            Hypotheses[0] = Defense_Wrap(Feet - Radius); Hypotheses[1] = Defense_Wrap(Feet + Radius);
            Hypotheses[2] = Hypotheses[3] = Feet;
        }
        Command = command; Session = session; Epoch = epoch; Valid = true;
    }
    void Prepare(unsigned int command, unsigned int session, unsigned int epoch,
        float native_feet, bool moving, float interval)
    {
        if (!moving || !Combat_Angle_Finite(native_feet) || Defense_Abs(native_feet) > 4096.f
            || !Combat_Angle_Finite(interval) || interval <= 0.f || interval > .05f)
        { Reset(); return; }
        Continue(command, session, epoch, native_feet);
    }
    constexpr float Worst_Error(float first_eye, float base, float desired, float interval, int remaining) const
    {
        const int count = std::clamp(remaining, 1, 7);
        float goals[7] = {first_eye};
        float nominal = Defense_Turn(Feet, first_eye, interval);
        const float target = Defense_Wrap(base + Defense_Pre_Send(desired, interval));
        for (int step = 1; step < count; ++step)
        {
            goals[step] = Defense_Steer(nominal, target, interval);
            nominal = Defense_Turn(nominal, goals[step], interval);
        }
        // Every hypothesis receives the SAME planned commands. The planner
        // cannot pretend to know which seed/rate is correct in future ticks.
        float worst = 0.f;
        constexpr float rates[5] = {720.f, 720.f, 720.f, 612.f, 828.f};
        for (int hypothesis = 0; hypothesis < 5; ++hypothesis)
        {
            float feet = hypothesis == 0 ? Feet : Hypotheses[hypothesis - 1];
            for (int step = 0; step < count; ++step)
                feet = Defense_Turn(feet, goals[step], interval, rates[hypothesis]);
            feet = Defense_Turn(feet, base, interval, rates[hypothesis]);
            worst = (std::max)(worst, Defense_Abs(Defense_Wrap(feet - base - desired)));
        }
        return worst;
    }
    constexpr float Plan(float base, float desired, float interval, int remaining)
    {
        base = Defense_Wrap(base);
        desired = std::clamp(desired, -90.f, 90.f);
        const float target = Defense_Wrap(base + Defense_Pre_Send(desired, interval));
        float selected = Defense_Steer(Feet, target, interval);
        float lowest = Worst_Error(selected, base, desired, interval, remaining);
        float progress = Defense_Abs(Defense_Wrap(Defense_Turn(Feet, selected, interval) - target));
        for (int candidate = 0; candidate < 11; ++candidate)
        {
            // Bridges stay away from the ambiguous 180-degree turn boundary
            // for the +/-12 degree seed hypotheses. A nominal inverse alone
            // can turn one plausible starting pose in the opposite direction.
            const float bridge = (std::max)(95.f, 178.f - Radius);
            const float eye = candidate == 8 ? Last_Eye
                : candidate == 9 ? Defense_Wrap(Feet + bridge)
                : candidate == 10 ? Defense_Wrap(Feet - bridge)
                : Defense_Wrap(base + candidate * 45.f);
            const float error = Worst_Error(eye, base, desired, interval, remaining);
            const float next_progress = Defense_Abs(Defense_Wrap(Defense_Turn(Feet, eye, interval) - target));
            // Equal terminal scores must make progress now, instead of
            // postponing every turn until a short group has no time left.
            if (error + .001f < lowest || (Defense_Abs(error - lowest) <= .001f && next_progress < progress))
            { lowest = error; selected = eye; progress = next_progress; }
        }
        Last_Worst_Error = lowest;
        return selected;
    }
    constexpr float Final_Error(float eye, float desired, float interval) const
    {
        constexpr float rates[5] = {720.f, 720.f, 720.f, 612.f, 828.f};
        float worst = 0.f;
        for (int i = 0; i < 5; ++i)
        {
            const float feet = Defense_Turn(i == 0 ? Feet : Hypotheses[i - 1], eye, interval, rates[i]);
            worst = (std::max)(worst, Defense_Abs(Defense_Wrap(feet - eye - desired)));
        }
        return worst;
    }
    constexpr float Finish(float base, float desired, float interval)
    {
        base = Defense_Wrap(base);
        desired = std::clamp(desired, -90.f, 90.f);
        float selected = base;
        Last_Worst_Error = Final_Error(base, desired, interval);
        if (Last_Worst_Error <= 12.f) return base;
        // A wide uncertainty envelope must not improve its worst hypothesis by
        // sacrificing the known nominal pose. Penalize nominal errors beyond
        // the normal landing tolerance while retaining rate/seed robustness.
        auto nominal_penalty = [&](float eye)
        {
            const float error = Defense_Abs(Defense_Wrap(Defense_Turn(Feet, eye, interval) - eye - desired));
            return 4.f * (std::max)(0.f, error - 10.f);
        };
        float best = Last_Worst_Error + nominal_penalty(base);
        for (int i = 0; i < 14; ++i)
        {
            const float eye = i == 13 ? Defense_Wrap(Feet - Defense_Pre_Send(desired, interval))
                : Defense_Wrap(base + (i - 6) * 15.f);
            const float departure = Defense_Abs(Defense_Wrap(eye - base));
            if (departure > 90.f) continue;
            const float error = Final_Error(eye, desired, interval);
            const float cost = error + departure * .03f + nominal_penalty(eye);
            if (cost + .001f < best)
            { best = cost; selected = eye; Last_Worst_Error = error; }
        }
        return selected;
    }
    void Advance(float eye, float interval)
    {
        if (!Valid || !Combat_Angle_Finite(eye) || Defense_Abs(eye) > 4096.f
            || !Combat_Angle_Finite(interval) || interval <= 0.f || interval > .05f)
        { Reset(); return; }
        Advance_Model(eye, interval);
    }
    constexpr void Advance_Model(float eye, float interval)
    {
        const float next = Defense_Turn(Feet, eye, interval);
        float spread = 1.5f; // Model spread only; not a server-pose guarantee.
        // Propagate each seed/rate hypothesis along its own trajectory. Re-
        // expanding a radius around every nominal step invents combinations
        // of incompatible histories and can grow to a full-circle envelope.
        constexpr float rates[4] = {720.f, 720.f, 612.f, 828.f};
        for (int i = 0; i < 4; ++i)
        {
            Hypotheses[i] = Defense_Turn(Hypotheses[i], eye, interval, rates[i]);
            spread = (std::max)(spread, Defense_Abs(Defense_Wrap(Hypotheses[i] - next)));
        }
        Radius = (std::min)(spread, 180.f);
        Feet = next;
        Last_Eye = Defense_Wrap(eye);
    }
    float Desync(float eye) const { return Defense_Wrap(Feet - Defense_Wrap(eye)); }
};

struct Defense_Packet_Controller
{
    int Target = 4;
    bool Active = false;
    constexpr void Reset() { Active = false; Target = 4; }
    constexpr static int Choose(int configured, int minimum, float speed, float interval,
        bool pressure, unsigned int random)
    {
        configured = std::clamp(configured, 1, 21);
        minimum = std::clamp(minimum, 1, configured);
        const int high = (std::min)(configured, (std::max)(minimum, 7));
        int low = (std::min)(high, (std::max)(minimum, 4));
        int top = high;
        if (interval > 0.f && interval <= .05f && speed > 1.f)
        {
            const float ticks = 66.f / (speed * interval);
            // Do not convert an unbounded quotient to an integer.
            if (ticks <= static_cast<float>(high) && ((random >> 3) & 3u) != 0u)
            {
                int needed = static_cast<int>(ticks);
                if (static_cast<float>(needed) < ticks) ++needed;
                low = (std::max)(low, needed);
                top = (std::min)(high, low + 1);
            }
            else if (pressure) top = (std::min)(high, low + 1);
        }
        else if (pressure) top = (std::min)(high, low + 1);
        return low + static_cast<int>(random % static_cast<unsigned int>(top - low + 1));
    }
};
