#pragma once
#include "Adaptive_Circle.hpp"

// Samoware's samoware.lua / threaded_simulation.cpp architecture, reimplemented
// for v34: forecast constant yaw increments, rank survival then speed, retain
// a useful incumbent, and re-anchor when actual movement leaves the prediction.
// Native traces stay on the command thread; no engine objects go to workers.
struct Circle_Turn_Result
{
    Adaptive_Circle_Plan Path{};
    Adaptive_Circle_Control Control{};
    float Delta = 0.f, Speed = 0.f;
    bool Reanchored = false;
    bool Braking = false;
};

inline Adaptive_Circle_Control Circle_Turn_Control(const Adaptive_Circle_Input& in,
    const float* velocity, float yaw, float delta, int tick)
{
    if (std::hypot(velocity[0], velocity[1]) < (std::min)(30.f, in.Wish_Speed) * .98f)
        return {in.View_Yaw, 450.f, 0.f};
    // A zero-rate candidate coasts, as in the reference.
    return {std::remainder(yaw + delta * (tick + 1), 360.f), 0.f,
        delta > .00001f ? -450.f : delta < -.00001f ? 450.f : 0.f};
}

inline bool Circle_Turn_Better(const Circle_Turn_Result& a, const Circle_Turn_Result& b, float interval)
{
    if (a.Path.Complete != b.Path.Complete) return a.Path.Complete;
    if (a.Path.Complete && a.Braking != b.Braking) return !a.Braking;
    if (!a.Path.Complete && std::fabs(a.Path.Clear_Time - b.Path.Clear_Time) > interval * .0001f)
        return a.Path.Clear_Time > b.Path.Clear_Time;
    return a.Speed > b.Speed + .01f;
}

struct Circle_Turn_State
{
    bool Active = false, Expected = false;
    int Side = 1;
    float Yaw = 0.f, Delta = 0.f, Expected_Position[3]{};
    void Reset() { *this = {}; }

    template <typename Trace>
    Circle_Turn_Result Choose(const Adaptive_Circle_Input& in, Trace trace)
    {
        Circle_Turn_Result best{};
        if (!Adaptive_Circle_Valid(in)) { Reset(); return best; }
        float error = 0.f;
        for (int axis = 0; axis < 3; ++axis)
            error += (in.Origin[axis] - Expected_Position[axis]) * (in.Origin[axis] - Expected_Position[axis]);
        const float speed = std::hypot(in.Velocity[0], in.Velocity[1]);
        const bool reanchor = !Active || !Expected || error > 25.f;
        if (reanchor)
        {
            Yaw = speed >= 1.f ? std::atan2(in.Velocity[1], in.Velocity[0]) * 57.2957795f : in.View_Yaw;
            Delta = 0.f;
            Active = true;
        }
        // Per-second bounds preserve the reference's +/-5 degrees at 100 Hz.
        const float scale = in.Interval / .01f;
        const int ticks = std::clamp(static_cast<int>(std::floor(.6f / in.Interval + .0001f)), 6, 96);
        Adaptive_Circle_Budget total;
        total.Maximum_Traces = 384;
        bool any = false;
        bool unavailable = false;
        Circle_Turn_Result incumbent{};
        bool incumbent_valid = false;
        auto run = [&](float delta, bool current)
        {
            if (total.Traces >= total.Maximum_Traces) total.Limited = true;
            if (unavailable || total.Traces >= total.Maximum_Traces) return;
            Circle_Turn_Result trial{};
            trial.Delta = delta;
            trial.Path.Side = delta < 0.f ? -1 : delta > 0.f ? 1 : Side;
            trial.Control = Circle_Turn_Control(in, in.Velocity, Yaw, delta, 0);
            float first_velocity[3] = {in.Velocity[0], in.Velocity[1], in.Velocity[2]};
            Adaptive_Circle_Accelerate(in, trial.Control, first_velocity);
            trial.Braking = std::hypot(first_velocity[0], first_velocity[1]) < speed - .1f;
            Adaptive_Circle_Budget budget;
            // Give each candidate a bounded, independent opportunity to finish.
            budget.Maximum_Traces = (std::min)(64, total.Maximum_Traces - total.Traces);
            auto query = [&](const float* from, const float* to, float height, float padding, Adaptive_Circle_Trace& hit)
            {
                if (!trace(from, to, height, padding, hit)) { unavailable = true; return false; }
                return true;
            };
            Adaptive_Circle_Forecast<true>(in, ticks,
                [&](const float* velocity, int tick) { return Circle_Turn_Control(in, velocity, Yaw, delta, tick); },
                query, budget, trial.Path, speed * .5f);
            total.Traces += budget.Traces; ++total.Candidates;
            // A timeout is unknown space, never a completed safe path.
            if (budget.Limited) { total.Limited = true; return; }
            trial.Speed = std::hypot(trial.Path.End_Velocity[0], trial.Path.End_Velocity[1]);
            if (current) { incumbent = trial; incumbent_valid = true; }
            if (!any || Circle_Turn_Better(trial, best, in.Interval)) best = trial;
            any = true;
        };
        // Check the existing path first so a time-limited search can keep it.
        run(Delta, true);
        const float impulse = (std::min)(30.f, in.Air_Accelerate * in.Wish_Speed * in.Interval * in.Friction);
        const float ideal = std::atan2(impulse, (std::max)(speed, 1.f)) * 57.2957795f;
        run(Side * ideal, false); run(-Side * ideal, false);
        const float rates[] = {.5f, 1.f, 2.f, 3.5f, 5.f};
        for (float rate : rates) { run(Side * rate * scale, false); run(-Side * rate * scale, false); }
        // Prefer the verified incumbent unless a new path improves clearance
        // or gains enough speed to justify changing the angular velocity.
        if (incumbent_valid && incumbent.Path.Complete && best.Path.Complete
            && incumbent.Braking == best.Braking
            && best.Speed < incumbent.Speed + 5.f) best = incumbent;
        if (!any)
        {
            best.Control = Adaptive_Circle_Wish(in, in.Velocity, Side, 1.f);
            best.Path.Side = Side;
            best.Path.Limited = true;
            Expected = false;
        }
        else
        {
            Delta = best.Delta;
            Yaw = best.Control.Yaw;
            Side = best.Path.Side;
            float velocity[3] = {in.Velocity[0], in.Velocity[1], in.Velocity[2]};
            Adaptive_Circle_Accelerate(in, best.Control, velocity);
            if (in.Grounded) velocity[2] = 301.993377f;
            velocity[2] -= 400.f * in.Interval;
            for (int axis = 0; axis < 3; ++axis)
                Expected_Position[axis] = in.Origin[axis] + velocity[axis] * in.Interval;
            Expected = true;
        }
        best.Path.Traces = total.Traces; best.Path.Candidates = total.Candidates;
        best.Path.Limited = best.Path.Limited || total.Limited;
        best.Reanchored = reanchor;
        return best;
    }
};
