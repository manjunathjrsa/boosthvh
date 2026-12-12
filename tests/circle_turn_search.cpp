#include "../src/movement/Circle_Turn_Search.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

int main()
{
    auto clear = [](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return true; };
    Adaptive_Circle_Input in;
    in.Velocity[0] = 900.f; in.Air_Accelerate = 1000.f;
    for (bool stale : {false, true})
    {
        auto moving = in;
        Circle_Turn_State turn;
        if (stale)
        {
            turn.Active = turn.Expected = true;
            turn.Yaw = 180.f; turn.Expected_Position[0] = 10.f;
        }
        int peak = 0;
        for (int tick = 0; tick < 60; ++tick)
        {
            int calls = 0;
            auto pick = turn.Choose(moving, [&](const float*, const float*, float, float, Adaptive_Circle_Trace&)
            { return ++calls <= 15 || stale; });
            assert(pick.Path.Complete && pick.Reanchored == (tick == 0));
            peak = (std::max)(peak, calls);
            Adaptive_Circle_Accelerate(moving, pick.Control, moving.Velocity);
            moving.Velocity[2] -= 4.f;
            for (int i = 0; i < 3; ++i) moving.Origin[i] += moving.Velocity[i] * moving.Interval;
            moving.Velocity[2] -= 4.f;
        }
        std::fprintf(stderr, "stale %d lateral %.1f peak %d\n", stale, moving.Velocity[1], peak);
        assert(std::fabs(moving.Velocity[1]) > 700.f && peak < 195);
    }
    // Count distinct first sweeps, including coast after a nonzero incumbent.
    int regressions = 0;
    for (float dt : {.0078125f, .01f, .015625f})
    {
        auto sample = in; sample.Interval = dt;
        Circle_Turn_State probe;
        probe.Active = probe.Expected = true; probe.Delta = 9.f;
        int positive = 0, negative = 0, coast = 0;
        auto observe = [&](const float* from, const float* to, float, float, Adaptive_Circle_Trace& hit)
        {
            hit.Fraction = .5f; hit.Normal_X = -1.f;
            if (from[0] == 0.f && to[0] < sample.Velocity[0] * dt * 2.f)
            {
                if (to[1] > 0.f) ++positive;
                else if (to[1] < 0.f) ++negative;
                else ++coast;
            }
            return true;
        };
        const auto grid = probe.Choose(sample, observe);
        const bool dense = positive >= 9 && negative >= 9 && coast == 1 && std::abs(positive - negative) <= 1;
        probe.Reset(); probe.Active = probe.Expected = true; probe.Delta = 9.f;
        int calls = 0;
        auto stop = [&](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return ++calls <= (dt > .01f ? 10 : dt < .01f ? 19 : 15); };
        const auto bounded = probe.Choose(sample, stop);
        const bool bound = bounded.Path.Complete && std::fabs(bounded.Delta) <= 500.f * dt + .0001f;
        std::fprintf(stderr, "grid %.6f +%d -%d coast %d traces %d bound %d\n", dt, positive, negative, coast, grid.Path.Traces, bound);
        regressions += !dense || !bound || grid.Path.Traces > 384;
    }
    Circle_Turn_State drift;
    drift.Active = drift.Expected = true; drift.Yaw = 37.f; drift.Expected_Position[0] = 5.1f;
    const auto corrected = drift.Choose(in, clear);
    const bool continuity = corrected.Reanchored && std::fabs(corrected.Control.Yaw - corrected.Delta - 37.f) < .001f;
    // Seed a verified slightly suboptimal arc by ending the query service after it.
    Circle_Turn_State refresh;
    refresh.Active = refresh.Expected = true; refresh.Delta = 1.75f;
    int queries = 0;
    auto one = [&](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return ++queries <= 15; };
    const auto seed = refresh.Choose(in, one);
    auto next = in;
    Adaptive_Circle_Accelerate(next, seed.Control, next.Velocity);
    for (int i = 0; i < 3; ++i) next.Origin[i] = refresh.Expected_Position[i];
    auto restricted = refresh;
    queries = 0;
    const auto held = restricted.Choose(next, one);
    const auto renewed = refresh.Choose(next, clear);
    std::fprintf(stderr, "yaw continuity %d refresh %.4f -> %.4f speeds %.3f %.3f\n", continuity, seed.Delta, renewed.Delta, seed.Speed, renewed.Speed);
    assert(!regressions && continuity && seed.Path.Complete && renewed.Path.Complete && held.Delta == seed.Delta && renewed.Delta > seed.Delta
        && renewed.Speed > held.Speed && renewed.Speed < held.Speed + 5.f);
    // A ceiling at x=2.25 must not swallow the remaining 6.75 units of travel.
    Adaptive_Circle_Input rising = in;
    rising.Velocity[2] = 104.f;
    auto bonk = [&](bool wall)
    {
        auto trace = [wall](const float* from, const float* to, float, float, Adaptive_Circle_Trace& hit)
        {
            if (to[2] > .28125f) { hit.Fraction = (.28125f - from[2]) / (to[2] - from[2]); hit.Normal_Z = -1.f; }
            else if (wall && to[0] > 6.f) { hit.Fraction = (6.f - from[0]) / (to[0] - from[0]); hit.Normal_X = -1.f; }
            return true;
        };
        Adaptive_Circle_Budget budget;
        Adaptive_Circle_Plan path;
        Adaptive_Circle_Forecast<true>(rising, 1, [](const float*, int) { return Adaptive_Circle_Control{}; }, trace, budget, path);
        return path;
    };
    const auto ceiling = bonk(false), corner = bonk(true);
    // Contact after 25% of a tick, then a wall 75% through the remaining sweep.
    for (float nz : {-1.f, 1.f})
    {
        Adaptive_Circle_Input contact = in;
        contact.Interval = .01f; contact.Velocity[2] = -100.f * nz;
        auto trace = [nz](const float* from, const float*, float, float, Adaptive_Circle_Trace& hit)
        {
            if (from[0] == 0.f) { hit.Fraction = .25f; hit.Normal_Z = nz; }
            else { hit.Fraction = .75f; hit.Normal_X = -1.f; }
            return true;
        };
        Adaptive_Circle_Budget budget;
        Adaptive_Circle_Plan path;
        Adaptive_Circle_Forecast<true>(contact, 1, [](const float*, int) { return Adaptive_Circle_Control{}; }, trace, budget, path);
        assert(path.Blocked && !path.Complete && path.Failure == (nz > 0.f ? 5 : 3));
        assert(std::fabs(path.Clear_Time - .008125f) < .000001f);
    }
    Circle_Turn_Result shorter, longer;
    shorter.Speed = 900.f; shorter.Path.Clear_Time = .002f; longer.Path.Clear_Time = .006f;
    Circle_Turn_State recovery;
    const auto horizon = recovery.Choose(in, clear);
    recovery.Choose(in, [](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return false; });
    const auto resumed = recovery.Choose(in, clear);
    std::fprintf(stderr, "ceiling x %.2f wall blocked %d longer wins %d horizon %.3f resumed anchor %d\n",
        ceiling.End_Position[0], corner.Blocked, Circle_Turn_Better(longer, shorter, in.Interval), horizon.Path.Clear_Time, resumed.Reanchored);
    assert(ceiling.Complete && std::fabs(ceiling.End_Position[0] - 9.f) < .001f);
    assert(corner.Blocked && !corner.Complete && std::fabs(corner.Clear_Time - .00666667f) < .00001f);
    assert(Circle_Turn_Better(longer, shorter, in.Interval));
    assert(std::fabs(horizon.Path.Clear_Time - .6f) < .00001f && resumed.Reanchored);
    Circle_Turn_State state;
    auto result = state.Choose(in, clear);
    assert(result.Path.Complete && result.Speed > 900.f && result.Delta != 0.f);
    assert(result.Path.Traces <= 45 && result.Path.Candidates >= 2);
    assert(std::fabs(result.Control.Side_Move) == 450.f);

    // Forecast indexes must restart identically when an envelope is refined.
    auto refined = [](const float*, const float*, float, float padding, Adaptive_Circle_Trace& hit)
    { if (padding > 0.f) { hit.Fraction = .5f; hit.Normal_X = -1.f; } return true; };
    Adaptive_Circle_Budget a, b;
    a.Maximum_Traces = b.Maximum_Traces = 300;
    Adaptive_Circle_Plan pa, pb;
    auto steer = [&](const float* v, int tick) { return Circle_Turn_Control(in, v, 0.f, 1.5f, tick); };
    Adaptive_Circle_Forecast<true>(in, 50, steer, clear, a, pa);
    Adaptive_Circle_Forecast<true>(in, 50, steer, refined, b, pb);
    assert(pa.Complete && pb.Complete);
    for (int axis = 0; axis < 3; ++axis) assert(std::fabs(pa.End_Position[axis] - pb.End_Position[axis]) < .001f);

    // Completion has priority even when a colliding candidate ends faster.
    Circle_Turn_Result safe, fast;
    safe.Path.Complete = true; safe.Speed = 400.f;
    fast.Speed = 1500.f; fast.Path.Clear_Time = .5f;
    assert(Circle_Turn_Better(safe, fast, .01f));
    assert(!Circle_Turn_Better(fast, safe, .01f));

    // Tick rate, air acceleration, friction and speed come from this game.
    for (float dt : {.0078125f, .01f, .015625f})
        for (float air : {10.f, 100.f, 1000.f})
            for (float speed : {100.f, 900.f, 1500.f})
            {
                Adaptive_Circle_Input varied;
                varied.Interval = dt; varied.Air_Accelerate = air;
                varied.Velocity[0] = speed; varied.Friction = .8f;
                Circle_Turn_State fresh;
                auto pick = fresh.Choose(varied, clear);
                assert(pick.Path.Complete && pick.Path.Traces <= 384);
                Adaptive_Circle_Accelerate(varied, pick.Control, varied.Velocity);
                assert(std::hypot(varied.Velocity[0], varied.Velocity[1]) >= speed - .1f);
            }

    // Reject speed loss with the correct sign, even before the horizon ends.
    Adaptive_Circle_Budget loss_budget;
    Adaptive_Circle_Plan loss_path;
    auto brake = [](const float*, int) { return Adaptive_Circle_Control{180.f, 450.f, 0.f}; };
    Adaptive_Circle_Forecast<true>(in, 60, brake, clear, loss_budget, loss_path, 450.f);
    assert(!loss_path.Complete && loss_path.Blocked && loss_path.Failure == 6);

    // Actual first commands keep speed and the accumulated yaw is stable.
    state.Reset();
    int reversals = 0, reanchors = 0;
    for (int tick = 0; tick < 200; ++tick)
    {
        const int side = state.Side;
        const float before = std::hypot(in.Velocity[0], in.Velocity[1]);
        result = state.Choose(in, clear);
        reversals += side != state.Side; reanchors += result.Reanchored;
        Adaptive_Circle_Accelerate(in, result.Control, in.Velocity);
        in.Velocity[2] -= 400.f * in.Interval;
        for (int axis = 0; axis < 3; ++axis) in.Origin[axis] += in.Velocity[axis] * in.Interval;
        in.Velocity[2] -= 400.f * in.Interval;
        assert(std::hypot(in.Velocity[0], in.Velocity[1]) >= before - .1f);
    }
    assert(reversals < 4 && reanchors == 1);
    in.Origin[0] += 20.f;
    assert(state.Choose(in, clear).Reanchored);

    // Start from rest, reset on invalid data, and never certify a timed-out trace.
    state.Reset(); in = {}; in.Air_Accelerate = 1000.f;
    result = state.Choose(in, clear);
    assert(result.Control.Forward == 450.f);
    auto timeout = [](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return false; };
    result = state.Choose(in, timeout);
    assert(!result.Path.Complete && result.Path.Limited);
    in.Interval = 0.f;
    state.Choose(in, clear); assert(!state.Active);

    // Mirrored walls force opposite angular velocities, with full hull sweeps.
    for (int sign : {-1, 1})
    {
        state.Reset(); in = {}; in.Velocity[0] = 600.f; in.Air_Accelerate = 1000.f;
        auto wall = [sign](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
        {
            const float end = sign * to[1] + padding;
            if (end >= 35.f)
            {
                const float start = sign * from[1] + padding;
                hit.Fraction = std::clamp((35.f - start) / (end - start), 0.f, 1.f);
                hit.Normal_Y = -static_cast<float>(sign);
            }
            return true;
        };
        result = state.Choose(in, wall);
        assert(result.Path.Complete && result.Delta * sign < 0.f);
    }
    // A trace service that disappears midway preserves an already verified path.
    state.Reset(); in = {}; in.Velocity[0] = 900.f; in.Air_Accelerate = 1000.f;
    int calls = 0;
    auto partial = [&](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return ++calls <= 16; };
    result = state.Choose(in, partial);
    assert(result.Path.Limited && result.Path.Complete && result.Path.Traces <= 17);
    std::puts("Circle turn search: speed, stable yaw, collision priority, refinement, launch, timeout and reset passed");
}
