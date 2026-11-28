// Compile-time model and state-transition regressions. No game or external
// simulator is launched; passing these does not prove remote-server behavior.
#include "../src/anti_aim/Defense_Controller.hpp"

constexpr bool Inverse_Crosses_Both_Sides()
{
    for (float feet : {-179.f, -90.f, -20.f, 0.f, 90.f, 179.f})
        for (float target : {-179.f, -90.f, -30.f, 0.f, 65.f, 179.f})
            for (float interval : {.005f, .01f, .015625f})
            {
                float actual = feet;
                for (int command = 0; command < 2; ++command)
                    actual = Defense_Turn(actual, Defense_Steer(actual, target, interval), interval);
                if (Defense_Abs(Defense_Wrap(actual - target)) > .25f) return false;
            }
    return true;
}
static_assert(Inverse_Crosses_Both_Sides(), "Two state-aware guides cross either side and handle angle wrap.");

constexpr bool Short_Group_Recovery()
{
    Defense_Animation_Controller model;
    model.Continue(1, 1, 1, -80.f);
    for (int command = 0; command < 2; ++command)
        model.Advance_Model(model.Plan(0.f, 75.f, .01f, 2 - command), .01f);
    model.Advance_Model(0.f, .01f);
    const float adaptive_error = Defense_Abs(Defense_Wrap(model.Feet - 75.f));
    // The previous first two scripted guides were +75, +150 regardless of seed.
    float scripted = Defense_Turn(-80.f, 75.f, .01f);
    scripted = Defense_Turn(scripted, 150.f, .01f);
    scripted = Defense_Turn(scripted, 0.f, .01f);
    const float scripted_error = Defense_Abs(Defense_Wrap(scripted - 75.f));
    return adaptive_error < 10.f && scripted_error > 20.f && adaptive_error < scripted_error;
}
static_assert(Short_Group_Recovery(), "Improve the modeled short post-interruption group from the actual seed.");

constexpr bool Packet_Final_Pose()
{
    for (float seed : {-160.f, -75.f, 0.f, 70.f, 160.f})
        for (float base : {-170.f, 0.f, 175.f})
            for (float desired : {-90.f, -75.f, -65.f, 65.f, 75.f, 90.f})
            {
                Defense_Animation_Controller model;
                model.Continue(1, 1, 1, seed);
                for (int step = 0; step < 4; ++step)
                    model.Advance_Model(model.Plan(base, desired, .01f, 4 - step), .01f);
                model.Advance_Model(base, .01f);
                if (Defense_Abs(Defense_Wrap(model.Feet - base - desired)) > 12.f) return false;
            }
    return true;
}
static_assert(Packet_Final_Pose(), "Final modeled pose remains near the request over seeds, signs and wrapped bases.");

constexpr bool Worst_Case_Is_Not_Worse_Than_Hold()
{
    for (float seed : {-170.f, -80.f, 0.f, 80.f, 170.f})
        for (int remaining : {1, 2, 4, 7})
        {
            Defense_Animation_Controller model;
            model.Continue(1, 1, 1, seed);
            const float hold_error = model.Worst_Error(model.Last_Eye, 25.f, -75.f, .01f, remaining);
            const float chosen = model.Plan(25.f, -75.f, .01f, remaining);
            const float chosen_error = model.Worst_Error(chosen, 25.f, -75.f, .01f, remaining);
            if (chosen_error > hold_error + .002f) return false;
        }
    return true;
}
static_assert(Worst_Case_Is_Not_Worse_Than_Hold(), "Candidate selection respects the five-hypothesis worst-case objective.");

constexpr bool Continuity_Includes_Firing()
{
    Defense_Animation_Controller model;
    model.Continue(1, 7, 2, 80.f);
    model.Advance_Model(-20.f, .01f); // A real shot's angle is an animation input.
    const float after_fire = model.Feet;
    model.Continue(2, 7, 2, 170.f); // A consecutive native sample must not reset it.
    if (model.Feet != after_fire) return false;
    model.Continue(4, 7, 2, 170.f); // Missing command: re-seed rather than invent it.
    if (model.Feet != 170.f) return false;
    model.Continue(5, 8, 2, -80.f);
    if (model.Feet != -80.f) return false;
    model.Continue(6, 8, 3, 30.f);
    return model.Feet == 30.f;
}
static_assert(Continuity_Includes_Firing(), "Track shots, re-seed command gaps, sessions and configuration changes.");

constexpr bool Command_Wrap_And_Reset()
{
    Defense_Animation_Controller model;
    model.Continue(~0u, 1, 1, 60.f);
    model.Advance_Model(0.f, .01f);
    const float feet = model.Feet;
    model.Continue(0u, 1, 1, -170.f);
    if (model.Feet != feet) return false;
    model.Reset();
    return !model.Valid && model.Feet == 0.f;
}
static_assert(Command_Wrap_And_Reset(), "Unsigned wrap retains continuity; explicit resets clear modeled state.");

constexpr bool Packet_Bounds()
{
    for (int cap = 1; cap <= 21; ++cap)
        for (int minimum = 1; minimum <= cap; ++minimum)
            for (float speed : {0.f, 2.f, 300.f, 650.f, 940.f, 1000.f, 1300.f})
                for (unsigned int draw = 0; draw < 16; ++draw)
                {
                    const int choice = Defense_Packet_Controller::Choose(cap, minimum, speed, .01f, true, draw);
                    if (choice < minimum || choice > cap || (minimum <= 7 && choice > 7)) return false;
                }
    return true;
}
static_assert(Packet_Bounds(), "Respect user caps/minima and seven-command default exposure ceiling.");

constexpr bool Packet_Diversity_And_Reachability()
{
    unsigned int mask = 0;
    for (unsigned int draw = 0; draw < 64; ++draw)
        mask |= 1u << Defense_Packet_Controller::Choose(14, 1, 1300.f, .01f, true, draw);
    return (mask & (1u << 4)) && (mask & (1u << 5)) && (mask & (1u << 6)) && (mask & (1u << 7));
}
static_assert(Packet_Diversity_And_Reachability(), "Mix short exposure with feasible break groups instead of a fixed ten-second arm.");

static_assert(Defense_Packet_Controller::Choose(2, 1, 1300.f, .01f, true, 17) == 2);
static_assert(Defense_Pre_Send(0.f, .01f) == 0.f);

constexpr bool Model_Spread_Tracks_Commands()
{
    Defense_Animation_Controller model;
    model.Continue(1, 1, 1, -80.f);
    const float initial = model.Radius;
    model.Advance_Model(85.f, .01f);
    return model.Radius < initial && model.Radius >= 1.5f;
}
static_assert(Model_Spread_Tracks_Commands(), "A common converged outcome reduces model spread without pretending certainty.");

constexpr bool Finish_Never_Worsens_Modeled_Error()
{
    for (float seed : {-175.f, -90.f, -10.f, 0.f, 70.f, 175.f})
        for (float base : {-170.f, 0.f, 175.f})
            for (float desired : {-90.f, -75.f, 65.f, 90.f})
            {
                Defense_Animation_Controller m;
                m.Continue(1, 1, 1, seed);
                const float before = m.Final_Error(base, desired, .01f);
                const float eye = m.Finish(base, desired, .01f);
                if (m.Final_Error(eye, desired, .01f) > before + .002f
                    || Defense_Abs(Defense_Wrap(eye - base)) > 90.f) return false;
            }
    return true;
}
static_assert(Finish_Never_Worsens_Modeled_Error(), "Final-command correction improves the same objective within the bearing bound.");

constexpr bool Repeated_Send_Requests_Do_Not_Drain_Pose()
{
    Defense_Animation_Controller m;
    m.Continue(1, 1, 1, 80.f);
    float fixed = 80.f;
    for (int command = 0; command < 8; ++command)
    {
        m.Advance_Model(m.Finish(0.f, 75.f, .01f), .01f);
        // The robust controller may choose the saturated 90-degree branch
        // when seed ambiguity straddles the model's non-continuous snap.
        const float offset = Defense_Wrap(m.Feet - m.Last_Eye);
        if (offset < 60.f || offset > 90.01f) return false;
        fixed = Defense_Turn(fixed, 0.f, .01f);
    }
    return Defense_Abs(fixed - 75.f) > 30.f;
}
static_assert(Repeated_Send_Requests_Do_Not_Drain_Pose(), "Repeated send requests over the short planned group preserve the modeled offset.");

constexpr bool Long_Postponement_Respects_Bearing_Bound()
{
    Defense_Animation_Controller m;
    m.Continue(1, 1, 1, 80.f);
    float fixed = 80.f;
    for (int command = 0; command < 22; ++command)
    {
        const float eye = m.Finish(0.f, 75.f, .01f);
        if (Defense_Abs(eye) > 90.f) return false;
        m.Advance_Model(eye, .01f);
        fixed = Defense_Turn(fixed, 0.f, .01f);
    }
    // Under a long engine hold the bearing limit can make the requested
    // offset unreachable. Preserve that limit and improve on fixed yaw;
    // never claim an exact pose can be maintained indefinitely.
    return Defense_Abs(Defense_Wrap(m.Feet - m.Last_Eye - 75.f)) < Defense_Abs(fixed - 75.f);
}
static_assert(Long_Postponement_Respects_Bearing_Bound(), "Long native postponements remain bounded and improve the modeled fixed-yaw outcome.");
