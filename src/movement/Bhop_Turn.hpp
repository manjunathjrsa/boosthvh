#pragma once
#include "Adaptive_Circle.hpp"

// Tight turns and wall evasion for the bhop strafe (Bhop_Strafe_State in Strafe.hpp). Engine-free: tests/bhop_turn.cpp.
//
// The plain strafe pushes at the gain-optimal angle, acos((30 - a) / speed) (90 degrees whenever a >= 30), which turns the
// velocity only about atan(30 / speed) per tick: 90 degrees at 800 u/s takes 43 ticks and sweeps a 200+ unit arc, and a
// U-turn takes 90. A wall inside that arc ends the bhop.
//
// Reference (HLStrafe, hlstrafe.cpp MaxAccelTheta / ConstSpeedTheta): with a = airaccelerate * wishspeed * friction * tick,
//   max gain       cos(theta) = (30 - a) / speed
//   constant speed cos(theta) = -a / (2 * speed), and -30 / speed when a > 60 (a push of 2 * 30 projected backwards
//                  exactly cancels the speed it adds, so the velocity only rotates, by 2 * asin(a / (2 * speed)) a tick).
// Adaptive_Circle_Wish at strength 2 is that constant-speed push (impulse 2 * 30, cos = -30 / speed) on servers with a > 60,
// and strength 1 is the max-gain push, so strength between 1 and 2 trades gain for turn rate and never loses speed.
//
// Strength grows with the heading error from Bhop_Turn_Free_Error (plain strafe, full gain) to Bhop_Turn_Full_Error
// (constant speed, fastest rotation that keeps it). On top of that Bhop_Turn_Choose forecasts the path that tracks the
// target with the swept player hull; if it hits something within the horizon it looks for a constant-steering path
// (toward or away from the target, tight or at full gain) that stays clear and uses that until the tracking path is clear
// again. Any turn is allowed, a U-turn included.

constexpr float Bhop_Turn_Free_Error = 12.f;
constexpr float Bhop_Turn_Full_Error = 60.f;

inline float Bhop_Turn_Strength(float error)
{
    if (!Prediction_Time_Finite(error)) return 1.f;
    return 1.f + std::clamp((std::fabs(error) - Bhop_Turn_Free_Error) / (Bhop_Turn_Full_Error - Bhop_Turn_Free_Error), 0.f, 1.f);
}

// Heading at which alternating pushes balance out: inside it the plain strafe goes straight
inline float Bhop_Turn_Band(float speed)
{
    return std::atan2(30.f, speed) * 5.72957795f;
}

// The steering of the tracking strafe at `velocity`, for the forecast (the real command alternates sides inside the band,
// which averages to straight, so the forecast goes straight there)
inline Adaptive_Circle_Control Bhop_Turn_Control(const Adaptive_Circle_Input& in, const float* velocity, float target)
{
    const float speed = std::hypot(velocity[0], velocity[1]);
    if (speed < 30.f) return {std::remainder(target, 360.f), 450.f, 0.f};
    const float heading = std::atan2(velocity[1], velocity[0]) * 57.2957795f;
    const float error = std::remainder(target - heading, 360.f);
    if (std::fabs(error) <= Bhop_Turn_Band(speed)) return Adaptive_Circle_Wish(in, velocity, error > 0.f ? 1 : -1, 0.f);
    return Adaptive_Circle_Wish(in, velocity, error > 0.f ? 1 : -1, Bhop_Turn_Strength(error));
}

struct Bhop_Turn_Decision
{
    int Side = 1;
    float Strength = 1.f;
    bool Evading = false;   // the tracking path was blocked and another steering was chosen
    bool Blocked = false;   // the tracking path was blocked and nothing better was found
    bool Limited = false;   // out of queries or time: not judged
    int Traces = 0;
    float Clear_Time = 0.f;
};

// target: world yaw the strafe is heading for; error: target minus the velocity heading, degrees in [-180, 180];
// previous_side: the side of the last evasion (0 none), kept when two choices are as good.
template <typename Trace>
inline Bhop_Turn_Decision Bhop_Turn_Choose(Adaptive_Circle_Input in, float target, float error, int previous_side,
    Trace trace, int maximum_traces = 48)
{
    Bhop_Turn_Decision decision;
    decision.Side = error > 0.f ? 1 : -1;
    decision.Strength = Bhop_Turn_Strength(error);
    const float speed = std::hypot(in.Velocity[0], in.Velocity[1]);
    if (!Adaptive_Circle_Valid(in) || !Prediction_Time_Finite(target) || !Prediction_Time_Finite(error) || speed < 30.f)
        return decision;

    in.View_Yaw = target;
    const float horizon = std::clamp(.20f + speed * .0002f, .24f, .48f);
    const int ticks = std::clamp(static_cast<int>(std::ceil(horizon / in.Interval)), 3, 64);
    Adaptive_Circle_Budget budget;
    budget.Maximum_Traces = maximum_traces;

    Adaptive_Circle_Plan tracking;
    Adaptive_Circle_Forecast(in, ticks, [&](const float* velocity) { return Bhop_Turn_Control(in, velocity, target); },
        trace, budget, tracking);
    decision.Traces = budget.Traces;
    decision.Clear_Time = tracking.Clear_Time;
    if (tracking.Complete) return decision;
    if (budget.Limited) { decision.Limited = true; return decision; }

    // Blocked: toward the target tight, away from it tight, away at full gain, toward it at full gain
    const int wanted = decision.Side;
    const int sides[4] = {wanted, -wanted, -wanted, wanted};
    const float strengths[4] = {2.f, 2.f, 1.f, 1.f};
    Adaptive_Circle_Plan best = tracking;
    int best_side = 0;
    float best_strength = 0.f;
    for (int candidate = 0; candidate < 4 && !budget.Limited; ++candidate)
    {
        Adaptive_Circle_Plan path;
        const int side = sides[candidate];
        const float strength = strengths[candidate];
        Adaptive_Circle_Forecast(in, ticks, [&](const float* velocity) { return Adaptive_Circle_Wish(in, velocity, side, strength); },
            trace, budget, path);
        if (budget.Limited) break;
        const float margin = side == previous_side ? .00001f : 2.f * in.Interval;
        if ((path.Complete && !best.Complete) || path.Clear_Time > best.Clear_Time + margin)
        {
            best = path; best_side = side; best_strength = strength;
        }
        if (best.Complete) break;
    }
    decision.Traces = budget.Traces;
    decision.Limited = budget.Limited;
    if (best_side == 0) { decision.Blocked = true; return decision; }
    decision.Side = best_side; decision.Strength = best_strength; decision.Evading = true;
    decision.Clear_Time = best.Clear_Time;
    decision.Blocked = !best.Complete;
    return decision;
}
