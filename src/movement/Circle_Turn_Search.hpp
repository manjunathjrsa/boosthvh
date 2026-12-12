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
    float Remaining = 0.f, Gain = 0.f;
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
        if (reanchor) Remaining = 0.f;
        const float heading = speed >= 1.f ? std::atan2(in.Velocity[1], in.Velocity[0]) * 57.2957795f : in.View_Yaw;
        if (!Active || !Expected || (reanchor && std::fabs(std::remainder(Yaw - heading, 360.f)) >= 90.f))
        {
            Yaw = heading;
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
        const float limit = 5.f * scale;
        // Only the incumbent and ideal pair can overlap the uniform grid.
        float sampled[3]{};
        int count = 0;
        auto run = [&](float delta, bool current, int reverse = 0)
        {
            delta = std::clamp(delta, -limit, limit);
            for (int i = 0; !reverse && i < count; ++i)
                if (std::fabs(sampled[i] - delta) < .00001f) return;
            if (count < 3) sampled[count++] = delta;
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
                [&](const float* velocity, int tick)
                {
                    if (reverse && tick >= reverse)
                        return Circle_Turn_Control(in, velocity, Yaw + delta * reverse, -delta, tick - reverse);
                    return Circle_Turn_Control(in, velocity, Yaw, delta, tick);
                },
                query, budget, trial.Path, speed * .5f);
            total.Traces += budget.Traces; ++total.Candidates;
            // A timeout is unknown space, never a completed safe path.
            if (budget.Limited) { total.Limited = true; return; }
            trial.Speed = std::hypot(trial.Path.End_Velocity[0], trial.Path.End_Velocity[1]);
            if (current) { incumbent = trial; incumbent_valid = true; }
            if (!any || Circle_Turn_Better(trial, best, in.Interval)) best = trial;
            any = true;
        };
        // Reserve the first full forecast for steering, not an initial or inherited coast.
        if (Delta != 0.f) run(Delta, true);
        const float impulse = (std::min)(30.f, in.Air_Accelerate * in.Wish_Speed * in.Interval * in.Friction);
        const float ideal = std::atan2(impulse, (std::max)(speed, 1.f)) * 57.2957795f;
        run(Side * ideal, false); run(-Side * ideal, false);
        auto good_turn = [&]()
        {
            return best.Path.Complete && !best.Braking && best.Delta != 0.f && best.Speed > speed + .01f;
        };
        if (!good_turn()) run(0.f, Delta == 0.f);
        // Spread early pairs across the range before filling the half- and quarter-degree gaps.
        const float rates[] = {5.f, 2.5f, 1.f, 4.f, 1.5f, 3.f, .5f, 3.5f, 2.f, 4.5f,
            .25f, 2.75f, 4.75f, 1.25f, 3.75f, .75f, 3.25f, 2.25f, 4.25f, 1.75f};
        for (float rate : rates)
        {
            if (unavailable || good_turn() || total.Traces >= total.Maximum_Traces) break;
            run(Side * rate * scale, false); run(-Side * rate * scale, false);
        }
        // A narrow opening may need countersteering before the first predicted contact.
        if (!best.Path.Complete && best.Path.Clear_Time * limit < 90.f * in.Interval
            && !unavailable && total.Traces < total.Maximum_Traces)
        {
            const int span = static_cast<int>(best.Path.Clear_Time / in.Interval);
            for (int pivot = 1; pivot < span && !best.Path.Complete && !unavailable; ++pivot)
            {
                if (total.Traces >= total.Maximum_Traces) break;
                run(Side * limit, false, pivot); run(-Side * limit, false, pivot);
            }
        }
        // Compare the fresh winner with the accepted arc's unconsumed forecast.
        // A marginal speed improvement alone shouldn't reverse a safe turn.
        if (incumbent_valid && incumbent.Path.Complete && best.Path.Complete
            && incumbent.Braking == best.Braking && best.Delta != incumbent.Delta
            && Remaining > 0.f && best.Speed < incumbent.Speed + 5.f
            && (best.Path.Side != incumbent.Path.Side || best.Path.Clear_Time <= Remaining
                || best.Speed - speed <= Gain - 5.f)) best = incumbent;
        if (!any)
        {
            best.Control = Adaptive_Circle_Wish(in, in.Velocity, Side, 1.f);
            best.Path.Side = Side;
            best.Path.Limited = true;
            Expected = false;
        }
        else
        {
            if (reanchor || Remaining <= 0.f || best.Delta != Delta || !best.Path.Complete || !incumbent_valid)
            {
                Remaining = best.Path.Complete ? best.Path.Clear_Time : 0.f;
                Gain = best.Speed - speed;
            }
            Remaining = (std::max)(0.f, Remaining - in.Interval);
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
        best.Path.Limited = best.Path.Limited || total.Limited || total.Traces >= total.Maximum_Traces;
        best.Reanchored = reanchor;
        return best;
    }
};
