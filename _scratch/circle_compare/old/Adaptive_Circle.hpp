#pragma once
#include <algorithm>
#include <cmath>
#include "../prediction/Prediction_Timing.hpp"

// A short local movement forecast, independent of ping and packet choking.
// Acceleration and hull dimensions come from the local player's current state.
struct Adaptive_Circle_Input
{
    float Origin[3]{}, Velocity[3]{};
    float View_Yaw = 0.f, Interval = .01f, Wish_Speed = 250.f;
    float Air_Accelerate = 10.f, Friction = 1.f, Height = 72.f;
    bool Grounded = false;
};

struct Adaptive_Circle_Trace
{
    float Fraction = 1.f, Normal_Z = 0.f;
    bool Solid = false;
    float Normal_X = 0.f, Normal_Y = 0.f;
};

struct Adaptive_Circle_Control
{
    float Yaw = 0.f, Forward = 0.f, Side_Move = 0.f;
};

struct Adaptive_Circle_Plan
{
    int Side = 1;
    float Strength = 1.f, Clear_Time = 0.f, Launch_Offset = 0.f;
    int Traces = 0, Candidates = 0, Failure = 0; // 1 solid start, 2 invalid trace, 3 wall, 4 ceiling, 5 landing sweep, 6 speed loss
    bool Complete = false, Blocked = false, Limited = false;
    // Where the forecast ended (the horizon, or the last clear command before an obstruction)
    float End_Position[3]{}, End_Velocity[3]{};
};

inline bool Adaptive_Circle_Valid(const Adaptive_Circle_Input& in)
{
    for (int axis = 0; axis < 3; ++axis)
        if (!Prediction_Time_Finite(in.Origin[axis]) || !Prediction_Time_Finite(in.Velocity[axis])) return false;
    return Prediction_Time_Finite(in.View_Yaw) && Prediction_Time_Finite(in.Interval)
        && in.Interval >= .001f && in.Interval <= .1f
        && Prediction_Time_Finite(in.Wish_Speed) && in.Wish_Speed > 0.f && in.Wish_Speed <= 450.f
        && Prediction_Time_Finite(in.Air_Accelerate) && in.Air_Accelerate >= 0.f && in.Air_Accelerate <= 1000.f
        && Prediction_Time_Finite(in.Friction) && in.Friction >= 0.f && in.Friction <= 2.f
        && Prediction_Time_Finite(in.Height) && in.Height >= 36.f && in.Height <= 80.f;
}

inline Adaptive_Circle_Control Adaptive_Circle_Wish(const Adaptive_Circle_Input& in,
    const float* velocity, int side, float strength, float launch_offset = 0.f)
{
    const float speed = std::hypot(velocity[0], velocity[1]);
    if (speed < (std::min)(30.f, in.Wish_Speed) * .98f) return {std::remainder(in.View_Yaw + launch_offset, 360.f), 450.f, 0.f};
    const float cap = (std::min)(30.f, in.Wish_Speed);
    const float acceleration = (std::min)(cap, in.Air_Accelerate * in.Wish_Speed * in.Interval * in.Friction);
    // With Source's capped add-speed test, a wish projecting backwards by
    // up to cap can still preserve speed: change in speed squared = impulse * (2*cap-impulse).
    // This permits an emergency turn of up to twice the old sideways impulse
    // on high-airaccelerate servers without a modeled loss of horizontal speed.
    const float neutral = (std::max)(acceleration, (std::min)({2.f * cap,
        in.Air_Accelerate * in.Wish_Speed * in.Interval * in.Friction, speed * .34729636f}));
    // Strength 2 turns at constant speed. Above it the wish points further back and bleeds speed for a tighter turn, up to
    // four caps of impulse (strength 4): the graded step between the constant-speed turn and an all-out brake (r12.9.30).
    const float bleed = (std::max)(neutral, (std::min)(in.Air_Accelerate * in.Wish_Speed * in.Interval * in.Friction, 4.f * cap));
    const float impulse = strength <= 1.f ? acceleration * std::clamp(strength, 0.f, 1.f)
        : strength <= 2.f ? acceleration + (neutral - acceleration) * std::clamp(strength - 1.f, 0.f, 1.f)
        : neutral + (bleed - neutral) * (std::min)(strength - 2.f, 2.f) * .5f;
    const float angle = std::acos(std::clamp((cap - impulse) / speed, -1.f, 1.f)) * 57.2957795f;
    const float heading = std::atan2(velocity[1], velocity[0]) * 57.2957795f;
    const float sign = side < 0 ? -1.f : 1.f;
    return {std::remainder(heading + sign * (angle - 90.f), 360.f), 0.f, -450.f * sign};
}

inline void Adaptive_Circle_Accelerate(const Adaptive_Circle_Input& in,
    const Adaptive_Circle_Control& control, float* velocity)
{
    const float yaw = control.Yaw * .0174532925f;
    const float magnitude = std::hypot(control.Forward, control.Side_Move);
    if (magnitude < 1.f) return;
    const float x = (std::cos(yaw) * control.Forward + std::sin(yaw) * control.Side_Move) / magnitude;
    const float y = (std::sin(yaw) * control.Forward - std::cos(yaw) * control.Side_Move) / magnitude;
    const float add = (std::min)(30.f, in.Wish_Speed) - velocity[0] * x - velocity[1] * y;
    const float impulse = (std::min)((std::max)(0.f, add), in.Air_Accelerate * in.Wish_Speed * in.Interval * in.Friction);
    velocity[0] += impulse * x; velocity[1] += impulse * y;
}

inline float Adaptive_Circle_Modulated_Strength(const Adaptive_Circle_Input& in, const Adaptive_Circle_Plan& plan,
    unsigned int step_index)
{
    if (!plan.Complete || std::fabs(plan.Strength - 1.f) > 1e-3f) return plan.Strength;
    const float speed = std::hypot(in.Velocity[0], in.Velocity[1]);
    if (speed < 250.f) return plan.Strength;
    const float cap = (std::min)(30.f, in.Wish_Speed);
    const float raw_accel = in.Air_Accelerate * in.Wish_Speed * in.Interval * in.Friction;
    if (raw_accel < cap * 1.35f) return plan.Strength;
    // Oscillate smoothly between 0.68 and 1.32 (~90% of max d(v^2)) so turn rate continuously varies cleanly.
    static constexpr float Weights[8] = { 0.68f, 0.80f, 1.00f, 1.20f, 1.32f, 1.20f, 1.00f, 0.80f };
    return Weights[(step_index / 4u) & 7u];
}

// How many native queries one command may spend, and what a forecast used
struct Adaptive_Circle_Budget
{
    int Traces = 0, Candidates = 0, Maximum_Traces = 96;
    bool Limited = false;
};

// Forecast of one steering policy over `ticks` commands: Steer(velocity) returns the command for a given velocity. Four-tick
// swept envelopes conserve native queries; if an envelope touches geometry its individual ticks are refined with the exact
// hull. Indexed policies receive the simulated command index, including during refinement;
// velocity-relative policies keep the original one-argument interface.
template <bool Indexed = false, typename Steer, typename Trace>
inline bool Adaptive_Circle_Forecast(const Adaptive_Circle_Input& in, int ticks, Steer steer, Trace& trace,
    Adaptive_Circle_Budget& budget, Adaptive_Circle_Plan& path, float minimum_speed = 0.f)
{
    auto sweep = [&](const float* from, const float* to, float height, float padding, Adaptive_Circle_Trace& hit)
    {
        if (budget.Traces >= budget.Maximum_Traces) { budget.Limited = true; return false; }
        ++budget.Traces;
        if (!trace(from, to, height, padding, hit)) { budget.Limited = true; return false; }
        return true;
    };
    auto valid = [](const Adaptive_Circle_Trace& hit)
    {
        return Prediction_Time_Finite(hit.Fraction) && Prediction_Time_Finite(hit.Normal_Z)
            && hit.Fraction >= 0.f && hit.Fraction <= 1.f;
    };
    float position[3], velocity[3];
    for (int axis = 0; axis < 3; ++axis)
    { position[axis] = in.Origin[axis]; velocity[axis] = in.Velocity[axis]; }
    position[2] += .03125f;
    if (in.Grounded) velocity[2] = 301.993377f;
    ++budget.Candidates;
    int completed = 0;
    while (completed < ticks && !path.Blocked && !budget.Limited)
    {
        const int group = (std::min)(4, ticks - completed);
        float points[5][3], speeds[5][3];
        for (int axis = 0; axis < 3; ++axis) { points[0][axis] = position[axis]; speeds[0][axis] = velocity[axis]; }
        auto integrate = [&](const float* from, const float* start_velocity, float* end, float* next_velocity, int tick)
        {
            for (int axis = 0; axis < 3; ++axis) next_velocity[axis] = start_velocity[axis];
            if constexpr (Indexed) Adaptive_Circle_Accelerate(in, steer(start_velocity, tick), next_velocity);
            else Adaptive_Circle_Accelerate(in, steer(start_velocity), next_velocity);
            next_velocity[2] -= 400.f * in.Interval;
            for (int axis = 0; axis < 3; ++axis) end[axis] = from[axis] + next_velocity[axis] * in.Interval;
            next_velocity[2] -= 400.f * in.Interval;
        };
        for (int step = 1; step <= group; ++step)
            integrate(points[step-1], speeds[step-1], points[step], speeds[step], completed + step - 1);
        bool speed_lost = false;
        for (int step = 1; step <= group; ++step)
            speed_lost = speed_lost || std::hypot(speeds[step][0], speeds[step][1]) < minimum_speed;
        if (speed_lost) { path.Blocked = true; path.Failure = 6; break; }
        float padding = 0.f, lower = 0.f, upper = 0.f;
        for (int step = 1; step < group; ++step)
            for (int axis = 0; axis < 3; ++axis)
            {
                const float chord = points[0][axis] + (points[group][axis] - points[0][axis]) * step / group;
                const float deviation = points[step][axis] - chord;
                if (axis < 2) padding = (std::max)(padding, std::fabs(deviation));
                else { lower = (std::min)(lower, deviation); upper = (std::max)(upper, deviation); }
            }
        float from[3], to[3];
        for (int axis = 0; axis < 3; ++axis) { from[axis] = position[axis]; to[axis] = points[group][axis]; }
        from[2] += lower; to[2] += lower;
        Adaptive_Circle_Trace envelope;
        if (!sweep(from, to, in.Height + upper - lower, padding, envelope)) break;
        if (valid(envelope) && !envelope.Solid && envelope.Fraction == 1.f)
        {
            for (int axis = 0; axis < 3; ++axis) { position[axis] = points[group][axis]; velocity[axis] = speeds[group][axis]; }
            completed += group; path.Clear_Time += group * in.Interval;
            continue;
        }
        // A padded envelope can touch a corner that the real curved
        // path clears. Refine before rejecting or reversing.
        for (int step = 0; step < group && !path.Blocked && !budget.Limited; ++step)
        {
            float end[3], next_velocity[3];
            integrate(position, velocity, end, next_velocity, completed);
            Adaptive_Circle_Trace hit;
            if (!sweep(position, end, in.Height, 0.f, hit)) break;
            if (!valid(hit) || hit.Solid) { path.Blocked = true; path.Failure = hit.Solid ? 1 : 2; break; }
            if (hit.Fraction < 1.f)
            {
                if (std::fabs(hit.Normal_Z) < .7f)
                { path.Clear_Time += hit.Fraction * in.Interval; path.Blocked = true; path.Failure = 3; break; }
                if (hit.Normal_Z < 0.f || end[2] > position[2])
                {
                    // r12.9.32: a ceiling bonk, or a walkable slope met while rising, clips the velocity along the surface
                    // (Source's TryPlayerMove) and the arc goes on; only walls end a path. Low ceilings (44% of
                    // cs_office_hvh's floor, 21% of cs_italy_hvh's, by tools/map_survey) are not dead ends.
                    for (int axis = 0; axis < 3; ++axis) position[axis] += (end[axis] - position[axis]) * hit.Fraction;
                    position[2] += hit.Normal_Z < 0.f ? -.03125f : .03125f;
                    const float normal[3] = {Prediction_Time_Finite(hit.Normal_X) ? hit.Normal_X : 0.f,
                        Prediction_Time_Finite(hit.Normal_Y) ? hit.Normal_Y : 0.f, hit.Normal_Z};
                    // Clip the mid-tick velocity before applying the second gravity half-step.
                    if constexpr (Indexed) next_velocity[2] += 400.f * in.Interval;
                    const float into = next_velocity[0] * normal[0] + next_velocity[1] * normal[1] + next_velocity[2] * normal[2];
                    if (into < 0.f) for (int axis = 0; axis < 3; ++axis) next_velocity[axis] -= normal[axis] * into;
                    if constexpr (Indexed)
                    {
                        const float remaining = (1.f - hit.Fraction) * in.Interval;
                        for (int axis = 0; axis < 3; ++axis) end[axis] = position[axis] + remaining * next_velocity[axis];
                        Adaptive_Circle_Trace slide;
                        if (!sweep(position, end, in.Height, 0.f, slide)) break;
                        if (!valid(slide) || slide.Solid || slide.Fraction < 1.f)
                        {
                            path.Clear_Time += hit.Fraction * in.Interval;
                            if (valid(slide) && !slide.Solid) path.Clear_Time += remaining * slide.Fraction;
                            path.Blocked = true; path.Failure = slide.Solid ? 1 : !valid(slide) ? 2 : 3;
                            break;
                        }
                        for (int axis = 0; axis < 3; ++axis) position[axis] = end[axis];
                        next_velocity[2] -= 400.f * in.Interval;
                    }
                    for (int axis = 0; axis < 3; ++axis) velocity[axis] = next_velocity[axis];
                    ++completed; path.Clear_Time += in.Interval;
                    continue;
                }
                for (int axis = 0; axis < 3; ++axis) position[axis] += (end[axis] - position[axis]) * hit.Fraction;
                position[2] += .03125f;
                float landed_end[3] = {end[0], end[1], position[2]};
                Adaptive_Circle_Trace remainder;
                if (!sweep(position, landed_end, in.Height, 0.f, remainder)) break;
                if (!valid(remainder) || remainder.Solid || remainder.Fraction < 1.f)
                {
                    path.Clear_Time += hit.Fraction * in.Interval;
                    if (valid(remainder) && !remainder.Solid)
                        path.Clear_Time += (1.f - hit.Fraction) * in.Interval * remainder.Fraction;
                    path.Blocked = true; path.Failure = 5;
                    break;
                }
                for (int axis = 0; axis < 3; ++axis) { position[axis] = landed_end[axis]; velocity[axis] = next_velocity[axis]; }
                velocity[2] = 301.993377f;
            }
            else
                for (int axis = 0; axis < 3; ++axis) { position[axis] = end[axis]; velocity[axis] = next_velocity[axis]; }
            ++completed; path.Clear_Time += in.Interval;
        }
    }
    path.Complete = completed == ticks;
    for (int axis = 0; axis < 3; ++axis) { path.End_Position[axis] = position[axis]; path.End_Velocity[axis] = velocity[axis]; }
    return true;
}

struct Adaptive_Circle_State
{
    int Side = 1;
    float Strength = 1.f;
    int Clear_Normal_Commands = 0;
    Adaptive_Circle_Plan Last{};
    void Reset() { *this = {}; }

    // Four-tick swept envelopes conserve native queries. If an envelope
    // touches geometry, refine its individual ticks with the exact hull.
    // Trace receives an extra horizontal padding for that envelope.
    template <typename Trace> Adaptive_Circle_Plan Plan(const Adaptive_Circle_Input& in, Trace trace,
        bool variation = false, unsigned int step_index = 0)
    {
        Adaptive_Circle_Plan best;
        best.Side = Side; best.Strength = Strength;
        if (!Adaptive_Circle_Valid(in)) { Last = best; return best; }
        const float speed = std::hypot(in.Velocity[0], in.Velocity[1]);
        const float horizon = std::clamp(.20f + speed * .0002f, .24f, .48f);
        const int ticks = std::clamp(static_cast<int>(std::ceil(horizon / in.Interval)), 3, 64);
        Adaptive_Circle_Budget budget;
        int& traces = budget.Traces;
        int& candidates = budget.Candidates;
        bool& limited = budget.Limited;
        const bool launching = speed < (std::min)(30.f, in.Wish_Speed) * .98f;
        const bool hold_tight = !launching && Strength > 1.f;
        // One forecast of a steering choice. Returns false for a launch
        // direction that would lose speed on its first command (not run).
        auto run = [&](int side, float strength, float launch_offset, Adaptive_Circle_Plan& path) -> bool
        {
            path = Adaptive_Circle_Plan{};
            path.Side = side; path.Strength = strength; path.Launch_Offset = launch_offset;
            if (launching)
            {
                float launch_velocity[3] = {in.Velocity[0], in.Velocity[1], in.Velocity[2]};
                Adaptive_Circle_Accelerate(in, Adaptive_Circle_Wish(in, launch_velocity, side, strength, launch_offset), launch_velocity);
                if (std::hypot(launch_velocity[0], launch_velocity[1]) + .001f < speed) return false;
            }
            return Adaptive_Circle_Forecast(in, ticks,
                [&](const float* velocity) { return Adaptive_Circle_Wish(in, velocity, side, strength, launch_offset); },
                trace, budget, path);
        };
        bool any = false;
        auto consider = [&](const Adaptive_Circle_Plan& path)
        {
            const float margin = path.Side == Side ? .00001f : 2.f * in.Interval;
            if (!any || (path.Complete && !best.Complete)
                || path.Clear_Time > best.Clear_Time + margin) best = path;
            any = true;
        };
        Adaptive_Circle_Plan path;
        if (launching)
        {
            const float launch_offsets[8] = {0.f, 45.f, 90.f, -90.f, 135.f, -135.f, 180.f, -45.f};
            Clear_Normal_Commands = 0;
            for (int candidate = 0; candidate < 8 && !limited; ++candidate)
            {
                const float launch_offset = launch_offsets[candidate] * Side;
                const int side = launch_offset < 0.f ? -1 : launch_offset > 0.f ? 1 : Side;
                if (!run(side, candidate == 0 ? 1.f : .3f, launch_offset, path)) continue;
                consider(path);
                if (path.Complete) break;
            }
        }
        else
        {
            // r12.9.17: with airaccelerate 1000 a command at strength 1 adds
            // 900 to speed squared, strength 1 + k adds 900 * (1 - k * k) and
            // strength 2 adds nothing. r12.9.16 jumped from 1 straight to 2
            // and held 2 for six clear commands: 40% of held circle commands
            // gained no speed. Use the gentlest verified curve instead.
            run(Side, 1.f, 0.f, path);
            consider(path);
            Clear_Normal_Commands = path.Complete ? (std::min)(Clear_Normal_Commands + 1, 6) : 0;
            if (path.Complete)
            {
                // After an obstruction, ease off the held curve a quarter step
                // per verified command; full gain after six clear commands.
                if (hold_tight && Clear_Normal_Commands < 6 && !limited)
                {
                    const float relaxed = (std::max)(1.25f, Strength - .25f);
                    Adaptive_Circle_Plan held;
                    bool chosen = false;
                    if (relaxed < Strength && run(Side, relaxed, 0.f, held) && held.Complete) { best = held; chosen = true; }
                    // Prefer the old tight curve only after verifying it again.
                    // If it is obstructed or untested, use the clear normal path.
                    if (!chosen && !limited && run(Side, Strength, 0.f, held) && held.Complete) best = held;
                }
            }
            else if (!limited)
            {
                Adaptive_Circle_Plan tight;
                run(Side, 2.f, 0.f, tight);
                consider(tight);
                if (tight.Complete)
                {
                    // Bisect to the gentlest strength (quarter steps) that clears
                    float low = 1.f, high = 2.f;
                    Adaptive_Circle_Plan gentlest = tight;
                    for (int step = 0; step < 2 && !limited; ++step)
                    {
                        const float middle = (low + high) * .5f;
                        Adaptive_Circle_Plan trial;
                        run(Side, middle, 0.f, trial);
                        if (trial.Complete) { high = middle; gentlest = trial; }
                        else low = middle;
                    }
                    best = gentlest;
                }
                else
                {
                    // Reverse at full gain first, then tighter, then wider arcs
                    const int sides[5] = {-Side, -Side, Side, Side, -Side};
                    const float strengths[5] = {1.f, 2.f, .65f, .3f, .65f};
                    for (int candidate = 0; candidate < 5 && !limited; ++candidate)
                    {
                        run(sides[candidate], strengths[candidate], 0.f, path);
                        consider(path);
                        if (path.Complete) break;
                    }
                }
            }
        }
        bool varied_applied = false;
        if (variation && best.Complete && std::fabs(best.Strength - 1.f) <= 1e-3f)
        {
            const float modulated = Adaptive_Circle_Modulated_Strength(in, best, step_index);
            if (std::fabs(modulated - best.Strength) > 1e-3f && !limited)
            {
                Adaptive_Circle_Plan varied;
                if (run(best.Side, modulated, 0.f, varied) && varied.Complete)
                {
                    best = varied;
                    varied_applied = true;
                }
            }
        }
        Side = best.Side; Strength = varied_applied ? 1.f : best.Strength;
        best.Traces = traces; best.Candidates = candidates; best.Limited = limited;
        Last = best;
        return best;
    }
};

// r12.9.19 ground pre-speed. Air strafing adds a fixed 900 to speed squared per command (airaccelerate 1000, the
// 30-unit wish cap); running on the ground adds more than that from about 60 to 245 u/s. Against strong shooters a
// slow air spin-up (under 300 u/s) took 16% head hits per shot, ground under 300 u/s 8.7%. So from a standstill the
// circle strafe runs first and jumps near ground speed: while grounded under 95% of the run speed, while the last
// ground command's measured speed-squared gain beats one air command (or I am still under 60 u/s, where no
// measurement exists yet worth trusting), while the path ahead is clear, for at most Prespeed_Maximum_Time.
// The gain is measured through the game's own prediction, so sv_accelerate and friction need no address.

constexpr float Adaptive_Circle_Prespeed_Air_Gain = 900.f;
constexpr float Adaptive_Circle_Prespeed_Maximum_Time = .5f;

// The ground run is for the first jump out of a standstill. After the circle has left the ground once, a landing is a bhop
// landing: running there only adds a tick of friction (Strafe.hpp, Circle_Prespeed_Flown).
inline bool Adaptive_Circle_Prespeed_Flown(bool flown, bool grounded) { return flown || !grounded; }

inline bool Adaptive_Circle_Prespeed_Continue(bool grounded, float speed, float maximum_speed, bool gain_measured,
    float last_gain, float ground_time, bool path_clear)
{
    if (!grounded || !path_clear || !Prediction_Time_Finite(speed) || !Prediction_Time_Finite(maximum_speed)
        || !Prediction_Time_Finite(ground_time) || maximum_speed <= 0.f) return false;
    if (speed >= .95f * maximum_speed || ground_time >= Adaptive_Circle_Prespeed_Maximum_Time) return false;
    if (speed < 60.f || !gain_measured) return true;
    return Prediction_Time_Finite(last_gain) && last_gain >= Adaptive_Circle_Prespeed_Air_Gain;
}

