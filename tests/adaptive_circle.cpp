#include "../src/movement/Adaptive_Circle.hpp"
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
    auto plan = state.Plan(in, left_wall);
    assert(plan.Complete && plan.Side == 1 && plan.Strength < 1.f && plan.Traces <= 96);
    // A wall immediately to the left requires the other direction.
    auto tight_left = [](const float*, const float* to, float, float, Adaptive_Circle_Trace& hit)
    { if (to[1] > .01f) hit.Fraction = 0.f; return true; };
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
    // Grounded launch goes up immediately, while a ceiling is a real obstruction.
    in.Grounded = true; bool went_up = false;
    auto ceiling = [&](const float* from, const float* to, float height, float, Adaptive_Circle_Trace& hit)
    { went_up |= to[2] > from[2]; if (to[2] + height > 80.f) { hit.Fraction = 0.f; hit.Normal_Z = -1.f; } return true; };
    plan = state.Plan(in, ceiling); assert(went_up && plan.Blocked && !plan.Complete);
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

    std::puts("Adaptive circle: recovery launch directions, stable verified tight turns, speed retention and bounded obstacle forecasts passed");
}
