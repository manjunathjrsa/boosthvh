#pragma once

#include "Adaptive_Circle.hpp"
#include "Circle_Field.hpp"

struct Circle_Steering_Result
{
    Adaptive_Circle_Plan Path;
    Adaptive_Circle_Control Control;
    bool Braking = false;
    bool Escaping = false;
    bool Duck = false;        // hold the duck button: the in-air tuck that lifts the feet over a lip (r12.9.32)
    bool Far = false;         // chosen by the map field's far forecast
    float Far_Clear = -1.f;   // that forecast's clear time, seconds (-1: no field)
};

// Replan a swept hull path using the current velocity and air acceleration. Above the air wish cap it never brakes: the
// gentlest curve that clears and keeps a way out, or, when every curve is blocked, the one that stays clear longest.
// Under the cap (launch) and in a slow pin against a wall it pushes along an outward-biased tangent.
//
// r12.9.32, with the map field (Map_Field.hpp, the map's own collision from its .bsp): the curve is picked .8 s ahead
// over the field, where a wall shows up early enough to turn gently instead of bleeding speed late, and ledges the arc
// clears are floors to land on. The hull traces then verify that curve over the near horizon. duck_lift > 0 (the feet's
// rise from an in-air duck) lets a path tuck over a lip a standing hull would hit.
template <typename Trace>
Circle_Steering_Result Circle_Steering_Choose(const Adaptive_Circle_Input& in, int side,
    Trace trace, bool variation = false, unsigned step = 0,
    const Adaptive_Circle_Control* recovery = nullptr, const Map_Field* field = nullptr, float duck_lift = 0.f)
{
    Circle_Steering_Result best{};
    if (!Adaptive_Circle_Valid(in)) return best;

    const float speed = std::hypot(in.Velocity[0], in.Velocity[1]);
    const float horizon = std::clamp(320.f / (std::max)(speed, 1.f), .35f, .75f);
    const int ticks = std::clamp(static_cast<int>(std::ceil(horizon / in.Interval)), 3, 96);
    const float launch_speed = (std::min)(30.f, in.Wish_Speed) * .98f;
    Adaptive_Circle_Budget budget;
    budget.Maximum_Traces = 192;
    bool wall_known = false;
    float wall_yaw = 0.f;
    auto observe_trace = [&](const float* from, const float* to, float height, float padding, Adaptive_Circle_Trace& hit)
    {
        if (!trace(from, to, height, padding, hit)) return false;
        // Only refined player-hull contacts identify a wall. A padded envelope
        // can touch geometry even when the actual curved path stays clear.
        if (!wall_known && padding == 0.f && hit.Fraction < 1.f && std::fabs(hit.Normal_Z) < .7f
            && Prediction_Time_Finite(hit.Normal_X) && Prediction_Time_Finite(hit.Normal_Y)
            && std::hypot(hit.Normal_X, hit.Normal_Y) > .5f)
        {
            wall_yaw = std::atan2(hit.Normal_Y, hit.Normal_X) * 57.2957795f;
            wall_known = true;
        }
        return true;
    };

    // The in-air duck: only from a standing hull in the air (on the ground a duck lowers the head, it lifts nothing)
    const bool can_duck = duck_lift > 0.f && duck_lift <= 18.5f && !in.Grounded && in.Height > 60.f;
    Adaptive_Circle_Input tucked = in;
    if (can_duck) { tucked.Origin[2] += duck_lift; tucked.Height = 54.f; }
    auto evaluate = [&](int direction, float strength, float offset, bool escape = false, bool duck = false)
    {
        const Adaptive_Circle_Input& start = duck && can_duck ? tucked : in;
        Circle_Steering_Result trial{};
        trial.Path.Side = direction;
        trial.Path.Strength = strength;
        trial.Path.Launch_Offset = offset;
        trial.Escaping = escape;
        trial.Duck = duck && can_duck;
        auto control = [&](const float* velocity)
        {
            if (escape) return Adaptive_Circle_Control{std::remainder(offset, 360.f), 450.f, 0.f};
            return Adaptive_Circle_Wish(start, velocity, direction, strength, offset);
        };
        trial.Control = control(start.Velocity);
        Adaptive_Circle_Forecast(start, ticks, control, observe_trace, budget, trial.Path);
        return trial;
    };
    auto consider = [&](const Circle_Steering_Result& trial)
    {
        const float margin = trial.Path.Side == side ? .25f : 1.f;
        if (trial.Path.Complete || trial.Path.Clear_Time > best.Path.Clear_Time + margin * in.Interval)
            best = trial;
    };
    auto end_speed = [](const Circle_Steering_Result& trial)
    { return std::hypot(trial.Path.End_Velocity[0], trial.Path.End_Velocity[1]); };

    // A plan that clears the horizon but ends where even the tightest constant-speed turn (strength 2, either way) hits
    // something is a dead end: refused while another plan exists (r12.9.31). Not judged when the trace budget is short.
    auto viable = [&](const Circle_Steering_Result& trial)
    {
        const int escape_ticks = std::clamp(static_cast<int>(std::ceil(.3f / in.Interval)), 3, 48);
        if (budget.Limited || budget.Traces + 2 * (escape_ticks / 4 + 3) > budget.Maximum_Traces) return true;
        Adaptive_Circle_Input end = trial.Duck ? tucked : in;
        for (int axis = 0; axis < 3; ++axis) { end.Origin[axis] = trial.Path.End_Position[axis]; end.Velocity[axis] = trial.Path.End_Velocity[axis]; }
        end.Grounded = false;
        const int candidates = budget.Candidates; // the escape probes are not steering candidates
        struct Restore { int& Target; int Value; ~Restore() { Target = Value; } } restore{budget.Candidates, candidates};
        for (int direction : {trial.Path.Side, -trial.Path.Side})
        {
            Adaptive_Circle_Plan probe{};
            Adaptive_Circle_Forecast(end, escape_ticks,
                [&](const float* velocity) { return Adaptive_Circle_Wish(end, velocity, direction, 2.f); },
                observe_trace, budget, probe);
            if (probe.Complete || budget.Limited) return true;
        }
        return false;
    };

    bool have_base = false;
    Circle_Steering_Result base_value{};
    auto base = [&]() -> const Circle_Steering_Result&
    {
        if (!have_base) { base_value = evaluate(side, 1.f, 0.f); have_base = true; }
        return base_value;
    };

    if (speed >= launch_speed)
    {
        // Keep bhop strafing at speed (r12.9.31): the gentlest curve that clears and still leaves a way out. Strength 1 gains
        // speed, up to 2 keeps it, 2.5-4 bleed a little for a tighter turn. The same side is tried first at each strength,
        // then the other; nothing here brakes. An unavoidable obstruction takes the path that stays clear longest.
        Circle_Steering_Result chosen{}, dead_end{}, partial{};
        bool have = false, have_dead_end = false, have_partial = false;
        auto note_partial = [&](const Circle_Steering_Result& trial)
        {
            if (!have_partial || trial.Path.Clear_Time > partial.Path.Clear_Time + .25f * in.Interval
                || (std::fabs(trial.Path.Clear_Time - partial.Path.Clear_Time) <= .25f * in.Interval && end_speed(trial) > end_speed(partial)))
            { partial = trial; have_partial = true; }
        };
        if (recovery && speed < 150.f)
        {
            // A slow player pinned on a wall: escape along the held direction first
            const auto escape = evaluate(side, 1.f, recovery->Yaw, true);
            if (escape.Path.Complete) { chosen = escape; have = true; }
            else note_partial(escape);
        }
        // Strength ladder, gentlest first. Clearing is monotonic in it (a tighter curve clears whatever a gentler one does),
        // so the first clear rung per side is found by bisection: a few forecasts, not all sixteen.
        const float ladder[] = {1.f, 1.25f, 1.5f, 1.75f, 2.f, 2.5f, 3.f, 4.f};
        constexpr int rungs = 8;
        // r12.9.32 climb: the gaining curve runs into a wall that an in-air duck clears (a crate, a ledge, a window sill):
        // tuck and take it, rather than turn away or bleed speed
        auto climb = [&](int direction, float strength)
        {
            if (!can_duck || have || budget.Limited) return;
            const auto& standing = direction == side && strength == 1.f ? base() : evaluate(direction, strength, 0.f);
            if (standing.Path.Complete || standing.Path.Failure != 3) return;
            const auto tuck = evaluate(direction, strength, 0.f, false, true);
            if (tuck.Path.Complete && viable(tuck)) { chosen = tuck; have = true; }
        };
        // r12.9.32 far pick over the map field: per side, the gentlest rung whose curve stays clear for .8 s (map_survey:
        // on cs_italy_hvh and de_inferno_hvh only 9-12% of the floor holds a 900 u/s circle at strength <= 2, so most
        // walls there must be met by an early, gentle turn). The hull forecast verifies it before it is used. In twelve
        // seeded cluttered rooms (tests/circle_map_field.cpp) it raised the average held speed 1137 -> 1190 u/s with no
        // wall contact, and 2-4% in rooms with a pillar; it costs 1-1.5% in a bare room smaller than the circle. Longer
        // horizons demand too much of one constant curve (1 s: -4% in the bare 700-wide room; 1.5 s: -3% lowest in the
        // 900-wide one); a side-only pick gained 1%.
        float far_clear = -1.f;
        bool far_duck = false;
        if (!have && field != nullptr && field->Ready() && !budget.Limited)
        {
            const int far_ticks = std::clamp(static_cast<int>(std::ceil(.8f / in.Interval)), 10, 200);
            struct Pick { int Rung = -1, Best = 0; float Clear = -1.f; bool Ducked = false; };
            auto scan = [&](int direction)
            {
                Pick pick;
                for (int rung = 0; rung < rungs; ++rung)
                {
                    const auto result = Circle_Field_Curve(*field, in, far_ticks, direction, ladder[rung], can_duck ? duck_lift : 0.f);
                    if (result.Complete) { pick.Rung = rung; pick.Best = rung; pick.Clear = result.Clear_Time; pick.Ducked = result.Ducked; break; }
                    if (result.Clear_Time > pick.Clear + 1e-4f) { pick.Clear = result.Clear_Time; pick.Best = rung; pick.Ducked = result.Ducked; }
                }
                return pick;
            };
            const Pick same_pick = scan(side), other_pick = scan(-side);
            int direction = side; Pick pick = same_pick;
            if (same_pick.Rung < 0 && other_pick.Rung >= 0) { direction = -side; pick = other_pick; }
            else if (same_pick.Rung >= 0 && other_pick.Rung >= 0 && other_pick.Rung < same_pick.Rung) { direction = -side; pick = other_pick; }
            else if (same_pick.Rung < 0 && other_pick.Rung < 0 && other_pick.Clear > same_pick.Clear + 2.f * in.Interval)
            { direction = -side; pick = other_pick; }
            far_clear = pick.Clear; far_duck = pick.Ducked;
            const int rung = pick.Rung >= 0 ? pick.Rung : pick.Best;
            const auto trial = rung == 0 && direction == side ? base() : evaluate(direction, ladder[rung], 0.f);
            if (trial.Path.Complete && viable(trial)) { chosen = trial; have = true; }
            else if (far_duck || trial.Path.Failure == 3) climb(direction, ladder[rung]);
            if (have) { chosen.Far = true; chosen.Far_Clear = far_clear; }
        }
        climb(side, 1.f);
        // Smallest rung below `limit` that clears and is viable on one side; -1 when none does
        auto find = [&](int direction, int limit, Circle_Steering_Result& out)
        {
            auto good = [&](int rung, Circle_Steering_Result& trial)
            {
                trial = rung == 0 && direction == side ? base() : evaluate(direction, ladder[rung], 0.f);
                if (trial.Path.Complete)
                {
                    if (viable(trial)) return true;
                    if (!have_dead_end) { dead_end = trial; have_dead_end = true; }
                }
                else note_partial(trial);
                return false;
            };
            if (limit <= 0 || budget.Limited) return -1;
            Circle_Steering_Result top{};
            if (!good(0, top)) { if (limit == 1 || budget.Limited) return -1; }
            else { out = top; return 0; }
            if (!good(limit - 1, top)) return -1;
            out = top;
            int low = 1, high = limit - 1;
            while (low < high && !budget.Limited)
            {
                const int middle = (low + high) / 2;
                Circle_Steering_Result trial{};
                if (good(middle, trial)) { high = middle; out = trial; }
                else low = middle + 1;
            }
            return high;
        };
        if (!have)
        {
            Circle_Steering_Result same{}, other{};
            const int same_rung = find(side, rungs, same);
            const int other_rung = find(-side, same_rung >= 0 ? same_rung : rungs, other);
            if (other_rung >= 0) { chosen = other; have = true; }
            else if (same_rung >= 0) { chosen = same; have = true; }
        }
        if (!have && !budget.Limited && !recovery && speed < 150.f && wall_known)
            for (float offset : {75.f * side, -75.f * side, 0.f})
            {
                if (have || budget.Limited) break;
                const auto escape = evaluate(side, 1.f, wall_yaw + offset, true);
                if (escape.Path.Complete) { chosen = escape; have = true; }
                else note_partial(escape);
            }
        if (have && !chosen.Escaping && !chosen.Duck && variation && chosen.Path.Strength == 1.f && !budget.Limited)
        {
            const float modulated = Adaptive_Circle_Modulated_Strength(in, chosen.Path, step);
            if (modulated != 1.f)
            {
                auto trial = evaluate(chosen.Path.Side, modulated, 0.f);
                if (trial.Path.Complete && viable(trial)) { trial.Far = chosen.Far; trial.Far_Clear = chosen.Far_Clear; chosen = trial; }
            }
        }
        best = have ? chosen : have_dead_end ? dead_end : have_partial ? partial : base();
        if (!best.Far) best.Far_Clear = far_clear;
    }
    else
    {
        // Under the air wish cap there is no heading to steer from: launch in whichever direction clears
        if (recovery)
        {
            best = evaluate(side, 1.f, recovery->Yaw, true);
            if (!best.Path.Complete && !budget.Limited) consider(base());
        }
        else best = base();
        if (!best.Path.Complete && wall_known)
            for (float offset : {75.f * side, -75.f * side, 0.f})
            {
                if (best.Path.Complete || budget.Limited) break;
                consider(evaluate(side, 1.f, wall_yaw + offset, true));
            }
        if (!best.Path.Complete)
            for (float offset : {90.f, -90.f, 45.f, -45.f, 135.f, -135.f, 180.f})
            {
                if (best.Path.Complete || budget.Limited) break;
                consider(evaluate(offset < 0.f ? -side : side, .4f, offset * side));
            }
    }
    best.Path.Traces = budget.Traces;
    best.Path.Candidates = budget.Candidates;
    best.Path.Limited = budget.Limited;
    return best;
}

struct Circle_Steering_State
{
    int Side = 1;
    bool Recovering = false;
    bool Duck_Held = false; // a climb's duck is held from the tuck until the next landing
    float Recovery_Time = 0.f, Recovery_Origin[2]{};
    Adaptive_Circle_Control Recovery_Control{};

    void Reset() { *this = {}; }

    template <typename Trace>
    Circle_Steering_Result Choose(const Adaptive_Circle_Input& in, Trace trace, float now,
        bool variation = false, unsigned step = 0, const Map_Field* field = nullptr, float duck_lift = 0.f)
    {
        if (!Prediction_Time_Finite(now) || !Adaptive_Circle_Valid(in))
        { Reset(); return {}; }
        const float yaw = Recovery_Control.Yaw * .0174532925f;
        const float progress = (in.Origin[0] - Recovery_Origin[0]) * std::cos(yaw)
            + (in.Origin[1] - Recovery_Origin[1]) * std::sin(yaw);
        // A wish pushed along a fixed escape yaw brakes a fast player (it opposes his velocity), so it is held for a few
        // commands only; a slow one gets the full .75 s to get clear of the wall
        const float hold = std::hypot(in.Velocity[0], in.Velocity[1]) < 150.f ? .75f : .12f;
        if (now < Recovery_Time || now - Recovery_Time >= hold || progress >= 16.f)
            Recovering = false;
        auto result = Circle_Steering_Choose(in, Side, trace, variation, step,
            Recovering ? &Recovery_Control : nullptr, field, duck_lift);
        // Letting go of the duck in the air drops the feet back by the lift, onto the lip it just cleared
        if (in.Grounded) Duck_Held = false;
        if (result.Duck) Duck_Held = true;
        result.Duck = Duck_Held && !in.Grounded;
        if (result.Escaping && (!Recovering
            || std::fabs(std::remainder(result.Control.Yaw - Recovery_Control.Yaw, 360.f)) > 5.f))
        {
            Recovery_Time = now;
            Recovery_Origin[0] = in.Origin[0]; Recovery_Origin[1] = in.Origin[1];
            Recovery_Control = result.Control;
        }
        Recovering = result.Escaping;
        Side = result.Path.Side;
        return result;
    }
};
