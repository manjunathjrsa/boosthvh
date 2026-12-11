#include "../src/movement/Circle_Steering.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

static Adaptive_Circle_Input Moving(float speed = 900.f)
{
    Adaptive_Circle_Input in;
    in.Origin[2] = 500.f; in.Velocity[0] = speed; in.Air_Accelerate = 1000.f;
    return in;
}

int main()
{
    auto clear = [](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return true; };
    // Across actual server tick rates, speeds and acceleration settings,
    // open-space wishes add speed instead of rotating independently into braking.
    for (float dt : {.01f, 1.f/64.f, .02f})
        for (float speed : {0.f, 10.f, 30.f, 250.f, 900.f, 1300.f, 2000.f})
            for (float air : {0.f, 10.f, 100.f, 1000.f})
                for (int side : {-1, 1})
                for (float strength : {.3f, .65f, 1.f, 1.5f, 2.f})
                for (float friction : {0.f, .25f, 1.f})
                {
                    auto in = Moving(speed); in.Interval = dt; in.Air_Accelerate = air; in.Friction = friction;
                    Adaptive_Circle_State state; state.Side = side;
                    auto plan = state.Plan(in, clear);
                    assert(plan.Complete && plan.Side == side && plan.Strength == 1.f && plan.Traces <= 16);
                    for (int tick = 0; tick < 300; ++tick)
                    {
                        const float before = std::hypot(in.Velocity[0], in.Velocity[1]);
                        const auto control = Adaptive_Circle_Wish(in, in.Velocity, plan.Side, strength);
                        assert(Prediction_Time_Finite(control.Yaw));
                        Adaptive_Circle_Accelerate(in, control, in.Velocity);
                        assert(std::hypot(in.Velocity[0], in.Velocity[1]) + .001f >= before);
                    }
                }
    auto in = Moving();
    // A full-strength left arc meets a wall; a shallower arc stays clear.
    auto left_wall = [](const float*, const float* to, float, float, Adaptive_Circle_Trace& hit)
    { if (to[1] > 100.f || to[1] < -.01f) hit.Fraction = 0.f; return true; };
    Adaptive_Circle_State state;
    const auto open = Circle_Steering_Choose(in, -1, clear);
    assert(open.Path.Complete && open.Path.Candidates == 1 && open.Path.Side == -1);
    assert(open.Control.Forward == 0.f && open.Control.Side_Move == 450.f);
    auto beyond_old_horizon = [](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
    {
        const float wall = 220.f - padding;
        if (from[0] > wall) hit.Solid = true;
        else if (to[0] > wall)
        { hit.Fraction = (wall - from[0]) / (to[0] - from[0]); hit.Normal_X = -1.f; }
        return true;
    };
    const auto early_turn = Circle_Steering_Choose(in, 1, beyond_old_horizon);
    assert(early_turn.Path.Strength != 1.f || early_turn.Braking || early_turn.Control.Forward != 0.f);
    auto wall_at = [](float position)
    {
        return [position](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
        {
            const float wall = position - padding;
            if (from[0] > wall) hit.Solid = true;
            else if (to[0] > wall)
            { hit.Fraction = (wall - from[0]) / (to[0] - from[0]); hit.Normal_X = -1.f; }
            return true;
        };
    };
    // r12.9.31: a wall three units ahead at 900 u/s cannot be avoided, and nothing may brake for it: the player keeps
    // strafing (a wish across his velocity, never against it) on the curve that stays clear longest.
    const auto recovery = Circle_Steering_Choose(in, 1, wall_at(3.f));
    assert(!recovery.Braking && !recovery.Escaping && recovery.Control.Forward == 0.f && recovery.Path.Traces <= 192);
    {
        float velocity[3] = {900.f, 0.f, 0.f};
        Adaptive_Circle_Accelerate(in, recovery.Control, velocity);
        assert(std::hypot(velocity[0], velocity[1]) >= 899.99f); // the push does not slow him
    }
    Circle_Steering_State held_escape;
    for (int tick = 0; tick < 40; ++tick)
    {
        const auto decision = held_escape.Choose(in, wall_at(3.f), 1.f + tick * .01f);
        assert(!decision.Escaping && !decision.Braking && decision.Control.Forward == 0.f);
    }
    // A slow player pinned against a wall still pushes off it
    auto pinned = Moving(100.f);
    const auto pinned_choice = Circle_Steering_Choose(pinned, 1, wall_at(1.f));
    assert(!pinned_choice.Braking);
    auto next = pinned;
    Circle_Steering_State recovery_state;
    for (int tick = 0; tick < 64; ++tick)
    {
        const auto decision = recovery_state.Choose(next, wall_at(3.f), tick * next.Interval);
        assert(!decision.Braking);
        Adaptive_Circle_Accelerate(next, decision.Control, next.Velocity);
        for (int axis = 0; axis < 2; ++axis)
            next.Origin[axis] += next.Velocity[axis] * next.Interval;
        assert(next.Origin[0] <= 3.5f);
    }
    assert(std::hypot(next.Origin[0], next.Origin[1]) > 10.f);
    // Match the low-acceleration / low-friction state seen in the runtime log.
    // Plane distances represent the allowable player-origin bounds after hull expansion.
    auto corner = [](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
    {
        for (int axis = 0; axis < 2; ++axis)
        {
            const float limit = 32.f - padding;
            if (from[axis] > limit) { hit.Solid = true; return true; }
            if (to[axis] > limit)
            {
                const float fraction = (limit - from[axis]) / (to[axis] - from[axis]);
                if (fraction < hit.Fraction)
                {
                    hit.Fraction = fraction;
                    hit.Normal_X = axis == 0 ? -1.f : 0.f;
                    hit.Normal_Y = axis == 1 ? -1.f : 0.f;
                }
            }
        }
        return true;
    };
    // A corner 32 units away at 250 u/s on a low (21) and a boost (1000) airaccelerate server. Low acceleration cannot always
    // turn in 32 units, so the wall may be touched (the game then slides him along it), but he is never braked to a stop:
    // he leaves the corner and is still moving 4 s later.
    for (float air : {21.f, 1000.f})
        for (float dt : {.01f, 1.f / 64.f, .02f})
        {
            auto moving = Moving(250.f);
            moving.Air_Accelerate = air; moving.Friction = .25f; moving.Interval = dt;
            Circle_Steering_State controller;
            int contacts = 0;
            const int ticks = static_cast<int>(4.f / dt);
            for (int tick = 0; tick < ticks; ++tick)
            {
                const auto decision = controller.Choose(moving, corner, tick * dt);
                assert(decision.Path.Traces <= 192 && !decision.Braking);
                Adaptive_Circle_Accelerate(moving, decision.Control, moving.Velocity);
                for (int axis = 0; axis < 2; ++axis)
                {
                    moving.Origin[axis] += moving.Velocity[axis] * dt;
                    if (moving.Origin[axis] > 32.f)
                    { moving.Origin[axis] = 32.f; if (moving.Velocity[axis] > 0.f) moving.Velocity[axis] = 0.f; ++contacts; }
                }
            }
            assert(contacts <= 40);
            assert(std::hypot(moving.Velocity[0], moving.Velocity[1]) > 60.f); // low airaccelerate cannot regain what the wall took
            assert(std::hypot(moving.Origin[0], moving.Origin[1]) > 16.f);
        }
    const auto refused_side = Circle_Steering_Choose(in, -1,
        [](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return false; });
    assert(refused_side.Path.Side == -1 && refused_side.Control.Side_Move == 450.f);
    const auto launch = Circle_Steering_Choose(Moving(0.f), 1, wall_at(.1f));
    assert(launch.Path.Complete && launch.Path.Launch_Offset != 0.f && !launch.Braking);
    const auto untested = Circle_Steering_Choose(in, 1,
        [](const float*, const float*, float, float, Adaptive_Circle_Trace&) { return false; });
    assert(untested.Path.Limited && !untested.Path.Complete && untested.Path.Traces == 1);
    auto plan = state.Plan(in, left_wall);
    assert(plan.Complete && plan.Side == 1 && plan.Strength < 1.f && plan.Traces <= 96);
    // A wall immediately to the left requires the other direction.
    auto tight_left = [](const float*, const float* to, float, float, Adaptive_Circle_Trace& hit)
    { if (to[1] > .01f) hit.Fraction = 0.f; return true; };
    const auto turn_away = Circle_Steering_Choose(in, 1, tight_left);
    assert(turn_away.Path.Complete && turn_away.Path.Side == -1 && !turn_away.Braking);
    state.Reset(); plan = state.Plan(in, tight_left);
    // r12.9.17: the reversal is tried at full gain before a tight curve.
    assert(plan.Complete && plan.Side == -1 && plan.Strength == 1.f);
    // Clear space keeps full acceleration; direction does not oscillate.
    for (int clear_command = 0; clear_command < 6; ++clear_command)
    {
        plan = state.Plan(in, clear); assert(plan.Side == -1 && plan.Strength == 1.f);
    }
    auto solid = [](const float*, const float*, float, float, Adaptive_Circle_Trace& hit)
    { hit.Solid = true; return true; };
    state.Reset(); plan = state.Plan(in, solid);
    assert(!plan.Complete && plan.Blocked && plan.Side == 1 && plan.Traces <= 96);
    int calls = 0;
    auto timeout = [&](const float*, const float*, float, float, Adaptive_Circle_Trace&)
    { return ++calls <= 2; };
    plan = state.Plan(in, timeout);
    assert(plan.Limited && !plan.Complete && calls == 3 && plan.Clear_Time > .04f);
    // A descending landing is followed by a horizontal sweep and another hop.
    int landings = 0, floor_sweeps = 0; bool descending = false, rising = false;
    auto floor = [&](const float* from, const float* to, float, float, Adaptive_Circle_Trace& hit)
    {
        descending |= to[2] < from[2]; rising |= to[2] > from[2];
        if (std::fabs(to[2] - from[2]) < .0001f) ++floor_sweeps;
        if (to[2] < 0.f)
        { hit.Fraction = from[2] / (from[2] - to[2]); hit.Normal_Z = 1.f; ++landings; }
        return true;
    };
    in.Origin[2] = 2.f; in.Velocity[2] = -200.f;
    state.Reset(); plan = state.Plan(in, floor);
    assert(plan.Complete && landings && floor_sweeps && descending && rising);
    // Grounded launch goes up immediately. A ceiling bonk clips the vertical speed and the arc goes on (r12.9.32: Source's
    // TryPlayerMove; it used to end the path, which made every low ceiling a dead end): never through it.
    in.Grounded = true; bool went_up = false, through = false;
    auto ceiling = [&](const float* from, const float* to, float height, float, Adaptive_Circle_Trace& hit)
    {
        went_up |= to[2] > from[2]; through |= from[2] + height > 80.01f;
        if (to[2] + height > 80.f) { hit.Fraction = 0.f; hit.Normal_Z = -1.f; }
        return true;
    };
    plan = state.Plan(in, ceiling); assert(went_up && !through && plan.Complete && !plan.Blocked);
    // Worst-case late obstruction still obeys the global trace cap.
    in = Moving(); calls = 0;
    auto late_wall = [&](const float*, const float* to, float, float, Adaptive_Circle_Trace& hit)
    { ++calls; if (to[0] > 190.f) hit.Fraction = 0.f; return true; };
    plan = state.Plan(in, late_wall); assert(calls <= 96 && plan.Traces == calls);
    // A front wall needs tighter curvature, not a reduction in turn rate.
    // Include hull padding in plane sweeps so grouped paths cannot cut corners.
    in = Moving();
    auto front_wall = [](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
    {
        const float limit = 180.f - padding;
        if (from[0] > limit) { hit.Solid = true; hit.Fraction = 0.f; }
        else if (to[0] > limit) hit.Fraction = (limit-from[0])/(to[0]-from[0]);
        return true;
    };
    state.Reset(); plan = state.Plan(in, front_wall);
    assert(plan.Complete && plan.Strength > 1.f && plan.Side == 1);
    // r12.9.17: the gentlest quarter-step curve that clears, not always 2
    // (strength 2 adds no speed). The next gentler quarter step is blocked.
    {
        const float chosen = plan.Strength;
        assert(chosen == 1.25f || chosen == 1.5f || chosen == 1.75f || chosen == 2.f);
        Adaptive_Circle_State probe; probe.Strength = chosen - .25f;
        if (chosen - .25f > 1.f)
        {
            // Holding the gentler curve and finding it blocked must not keep it
            auto gentler = probe.Plan(in, front_wall);
            assert(gentler.Complete && gentler.Strength >= chosen);
        }
    }
    // A wall just past a gentle curve needs less than full tightness.
    auto near_wall = [](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
    {
        const float limit = 220.f - padding;
        if (from[0] > limit) { hit.Solid = true; hit.Fraction = 0.f; }
        else if (to[0] > limit) hit.Fraction = (limit-from[0])/(to[0]-from[0]);
        return true;
    };
    state.Reset(); plan = state.Plan(in, near_wall);
    assert(plan.Complete && plan.Side == 1 && plan.Strength > 1.f && plan.Strength < 2.f);
    // After the obstruction clears, the held curve eases a quarter step per
    // verified command and returns to full gain after six clear commands.
    state.Reset(); plan = state.Plan(in, front_wall);
    {
        float previous = plan.Strength;
        for (int clear_command = 0; clear_command < 6; ++clear_command)
        {
            plan = state.Plan(in, clear);
            assert(plan.Complete && plan.Side == 1);
            if (clear_command < 5)
                assert(plan.Strength == (std::max)(1.25f, previous - .25f));
            previous = plan.Strength;
        }
        assert(plan.Strength == 1.f);
    }
    // Tight steering turns farther while preserving horizontal speed with
    // the actual capped add-speed calculation, not a constant-speed shortcut.
    float gentle[3] = {900.f,0.f,0.f}, tight[3] = {900.f,0.f,0.f};
    for (int tick = 0; tick < 20; ++tick)
    {
        Adaptive_Circle_Accelerate(in, Adaptive_Circle_Wish(in, gentle, 1, 1.f), gentle);
        Adaptive_Circle_Accelerate(in, Adaptive_Circle_Wish(in, tight, 1, 2.f), tight);
        assert(std::fabs(std::hypot(tight[0],tight[1])-900.f) < .01f);
    }
    assert(std::atan2(tight[1],tight[0]) > std::atan2(gentle[1],gentle[0]) * 1.8f);
    // False positives from a padded envelope are refined before a reversal.
    int envelopes = 0, refined = 0;
    auto padded_corner = [&](const float*, const float*, float, float padding, Adaptive_Circle_Trace& hit)
    {
        if (padding > .0001f) { ++envelopes; hit.Solid = true; }
        else ++refined;
        return true;
    };
    state.Reset(); plan = state.Plan(in,padded_corner);
    assert(plan.Complete && plan.Side == 1 && envelopes && refined);
    // Speed-dependent lookahead sees beyond the old 240 ms limit while
    // grouped open-space sweeps use fewer queries than the old 24 traces.
    in = Moving(1300.f); state.Reset(); plan = state.Plan(in,clear);
    assert(plan.Complete && plan.Clear_Time >= .45f && plan.Traces < 24);
    // Low-speed launch candidates must actually differ. The old planner
    // tried the same view direction eight times and could stick at this wall.
    auto close_wall = [](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
    {
        const float limit = .4f - padding;
        if (from[0] > limit) { hit.Solid = true; hit.Fraction = 0.f; }
        else if (to[0] > limit) hit.Fraction = (limit-from[0])/(to[0]-from[0]);
        return true;
    };
    for (float launch_speed : {0.f, 20.f})
    {
        in = Moving(launch_speed); state.Reset(); plan = state.Plan(in,close_wall);
        assert(plan.Complete && plan.Launch_Offset != 0.f);
        const auto escape = Adaptive_Circle_Wish(in,in.Velocity,plan.Side,plan.Strength,plan.Launch_Offset);
        assert(std::fabs(std::remainder(escape.Yaw-in.View_Yaw,360.f)) > 1.f);
        Adaptive_Circle_Accelerate(in,escape,in.Velocity);
        assert(std::hypot(in.Velocity[0],in.Velocity[1]) >= launch_speed);
    }
    // A one-command clear reading must not release a useful tight turn.
    in = Moving(); state.Reset(); plan = state.Plan(in,front_wall); assert(plan.Strength > 1.f);
    for (int sample = 0; sample < 4; ++sample)
    {
        plan = state.Plan(in,clear); assert(plan.Complete && plan.Strength > 1.f);
        plan = state.Plan(in,front_wall); assert(plan.Complete && plan.Strength > 1.f);
    }
    // Holding the old curve is conditional on a fresh check: if it is now
    // obstructed, the fully checked normal path must win immediately.
    state.Reset(); state.Strength = 2.f;
    auto tight_only_wall = [](const float*, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
    { if (to[1]+padding > 200.f) hit.Fraction = 0.f; return true; };
    plan = state.Plan(in,tight_only_wall);
    assert(plan.Complete && plan.Strength == 1.f);
    state.Reset(); plan = state.Plan(in,solid); assert(plan.Failure == 1);
    // Nonfinite/invalid inputs never invoke a native trace.
    volatile unsigned payload = 0x7fc00000u; const unsigned bits = payload;
    std::memcpy(&in.Origin[0], &bits, sizeof(bits)); calls = 0;
    assert(!Adaptive_Circle_Valid(in)); plan = state.Plan(in, late_wall); assert(calls == 0);
    // r12.9.19 ground pre-speed rule
    assert(Adaptive_Circle_Prespeed_Continue(true, 0.f, 250.f, false, 0.f, 0.f, true));     // standstill: run
    assert(Adaptive_Circle_Prespeed_Continue(true, 40.f, 250.f, true, 400.f, .05f, true));  // under 60: run on a low gain
    assert(Adaptive_Circle_Prespeed_Continue(true, 150.f, 250.f, true, 2400.f, .1f, true)); // ground beats air: run
    assert(!Adaptive_Circle_Prespeed_Continue(true, 150.f, 250.f, true, 899.f, .1f, true)); // air beats ground: jump
    assert(!Adaptive_Circle_Prespeed_Continue(true, 238.f, 250.f, true, 2400.f, .1f, true)); // near run speed: jump
    assert(!Adaptive_Circle_Prespeed_Continue(true, 150.f, 250.f, true, 2400.f, .1f, false)); // blocked: jump
    assert(!Adaptive_Circle_Prespeed_Continue(true, 150.f, 250.f, true, 2400.f, .5f, true)); // time limit: jump
    assert(!Adaptive_Circle_Prespeed_Continue(false, 30.f, 250.f, false, 0.f, 0.f, true));  // never while airborne
    assert(!Adaptive_Circle_Prespeed_Continue(true, 900.f, 250.f, true, 2400.f, 0.f, true)); // a bhop landing jumps
    assert(!Adaptive_Circle_Prespeed_Continue(true, 100.f, 0.f, true, 2400.f, 0.f, true));  // no run speed: jump

    // Phase 4: speed-preserving turn variation on boost airaccelerate servers
    {
        auto mod_in = Moving(900.f);
        mod_in.Air_Accelerate = 1000.f;
        Adaptive_Circle_State mod_state;
        bool saw_low = false, saw_high = false;
        const float start_speed = std::hypot(mod_in.Velocity[0], mod_in.Velocity[1]);
        for (unsigned int step = 0; step < 32; ++step)
        {
            const auto mod_plan = mod_state.Plan(mod_in, clear, true, step);
            assert(mod_plan.Complete && mod_state.Strength == 1.f);
            if (mod_plan.Strength < 0.8f) saw_low = true;
            if (mod_plan.Strength > 1.2f) saw_high = true;
            const auto control = Adaptive_Circle_Wish(mod_in, mod_in.Velocity, mod_plan.Side, mod_plan.Strength);
            Adaptive_Circle_Accelerate(mod_in, control, mod_in.Velocity);
        }
        assert(saw_low && saw_high);
        assert(std::hypot(mod_in.Velocity[0], mod_in.Velocity[1]) > start_speed + 5.f);

        // Low-airaccelerate servers keep constant 1.0 strength (do not drop speed gain)
        auto low_accel = Moving(900.f);
        low_accel.Air_Accelerate = 10.f;
        Adaptive_Circle_State low_state;
        for (unsigned int step = 0; step < 8; ++step)
        {
            const auto low_plan = low_state.Plan(low_accel, clear, true, step);
            assert(low_plan.Strength == 1.f);
        }

        // Wall ahead where the shallower 0.68 arc fails clearance must fall back to verified 1.0 arc
        auto front_edge = [](const float*, const float* to, float, float, Adaptive_Circle_Trace& hit)
        { if (to[0] > 278.f) hit.Fraction = 0.f; return true; };
        Adaptive_Circle_State edge_state;
        const auto edge_plan = edge_state.Plan(Moving(900.f), front_edge, true, 0);
        assert(edge_plan.Complete && edge_plan.Strength == 1.f);
    }

    // r12.9.30: graded speed bleed. Strength 2 turns at constant speed; above it each step turns tighter for a small, bounded
    // speed loss (never the all-out brake), and the tightest strength still turns less than a brake.
    {
        auto fast = Moving(1000.f);
        fast.Friction = .25f; fast.Interval = .01f;
        float previous_turn = 0.f;
        for (float strength : {1.f, 2.f, 2.5f, 3.f, 3.5f, 4.f})
        {
            float velocity[3] = {1000.f, 0.f, 0.f};
            const auto control = Adaptive_Circle_Wish(fast, velocity, 1, strength);
            Adaptive_Circle_Accelerate(fast, control, velocity);
            const float speed = std::hypot(velocity[0], velocity[1]);
            const float turn = std::atan2(velocity[1], velocity[0]);
            assert(std::fabs(turn) > previous_turn - 1e-6f);
            previous_turn = std::fabs(turn);
            if (strength <= 2.f) assert(speed >= 999.99f);
            assert(speed > 995.f); // four caps of impulse bleed a few u/s per command at most
        }
        assert(previous_turn > .06f); // 4: well over the 0.03 rad of the natural turn
    }

    // A square room 700 wide, entered at 1100 u/s: the circle (770 wide at the natural rate) does not fit, so it must tighten
    // up to the constant-speed turn and bleed what is left, not brake or escape against the wall. Before the graded bleed this
    // room dropped the player from 1100 to about 840 u/s.
    {
        constexpr float half = 350.f;
        auto room = [](const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
        {
            const float limit = half - 16.f - padding;
            float best = 1.f, nx = 0.f, ny = 0.f;
            for (int axis = 0; axis < 2; ++axis)
                for (int sign = -1; sign <= 1; sign += 2)
                {
                    const float wall = sign * limit;
                    const bool outside_to = sign > 0 ? to[axis] > wall : to[axis] < wall;
                    if (!outside_to) continue;
                    const bool outside_from = sign > 0 ? from[axis] > wall : from[axis] < wall;
                    if (outside_from) { hit.Solid = true; return true; }
                    const float fraction = (wall - from[axis]) / (to[axis] - from[axis]);
                    if (fraction < best) { best = fraction; nx = ny = 0.f; (axis == 0 ? nx : ny) = -static_cast<float>(sign); }
                }
            hit.Fraction = best; hit.Normal_X = nx; hit.Normal_Y = ny;
            return true;
        };
        for (float start : {600.f, 1100.f})
            for (float heading : {0.f, 40.f, 135.f, -100.f})
            {
                Adaptive_Circle_Input flight;
                flight.Air_Accelerate = 1000.f; flight.Friction = .25f; flight.Interval = .01f; flight.Origin[2] = 100.f;
                flight.Velocity[0] = start * std::cos(heading * .0174532925f); flight.Velocity[1] = start * std::sin(heading * .0174532925f);
                Circle_Steering_State steering;
                float lowest = 1e9f;
                for (int tick = 0; tick < 1500; ++tick)
                {
                    const auto result = steering.Choose(flight, room, tick * .01f, true, static_cast<unsigned>(tick));
                    Adaptive_Circle_Accelerate(flight, result.Control, flight.Velocity);
                    for (int axis = 0; axis < 2; ++axis)
                    {
                        flight.Origin[axis] += flight.Velocity[axis] * .01f;
                        assert(std::fabs(flight.Origin[axis]) < half - 16.f + 1.5f); // never more than a graze of a wall (envelope rounding)
                    }
                    if (tick > 300) lowest = (std::min)(lowest, std::hypot(flight.Velocity[0], flight.Velocity[1]));
                }
                assert(lowest > start * .85f); // keeps the speed it came in with
            }
    }

    // Ground pre-speed only before the first flight
    assert(!Adaptive_Circle_Prespeed_Flown(false, true));
    assert(Adaptive_Circle_Prespeed_Flown(false, false));
    assert(Adaptive_Circle_Prespeed_Flown(true, true));

    std::puts("Adaptive circle: recovery launch directions, stable verified tight turns, speed retention and bounded obstacle forecasts passed");
}
