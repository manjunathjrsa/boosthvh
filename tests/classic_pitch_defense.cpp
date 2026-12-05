#include "../src/anti_aim/Classic_Pitch_Defense.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <limits>

void Check(bool value, const char* message)
{
    if (!value) { std::printf("FAIL: %s\n", message); std::exit(1); }
}

Defense_Context Pose(float time, int pitch, int movement = 3)
{
    Defense_Context context;
    context.Time = time; context.Classic = true; context.Configuration = 7;
    context.Movement = movement; context.Classic_Side = -1.f; context.Classic_Pitch_Down = pitch;
    return context;
}

int main()
{
    Classic_Pitch_Defense_Learner learner;
    Defense_History history;
    Classic_Defense_Feedback feedback;
    Check(!learner.Active(2, 3) && !learner.Choose(2, 3, false, 0)
        && learner.Choose(2, 3, true, ~0u), "cold opponent retains either legacy fallback");

    history.Record_Context(Pose(10.f, 0));
    feedback.Capture(history, 10.01f, 10.2f, 7);
    Check(learner.Observe(2, feedback, false) && !learner.Active(2, 3), "a miss/body hit does not arm pitch defense");
    Check(learner.Observe(2, feedback, true) && learner.Active(2, 3), "first historical head hit arms the airborne defense");
    Check(!learner.Active(2, 0) && !learner.Active(2, 1) && !learner.Active(3, 3),
        "airborne hits do not arm standing, walking or another opponent");
    Check(learner.Down_Probability(2, 3) > .5f && learner.Down_Probability(2, 3) <= .7f,
        "the unhit pitch is favored without a deterministic flip");

    int down = 0;
    for (unsigned int group = 0; group < 16384; ++group)
        down += learner.Choose(2, 3, false, group << 18);
    Check(down > 8192 && down <= 11469 && down >= 4915, "group draws use both concealed pitches within the 30-70 percent bounds");
    Check(!learner.Choose(2, 1, false, 0) && learner.Choose(2, 1, true, ~0u),
        "walking keeps its existing choice until it has its own head-hit evidence");

    // A timing window covering two different pitches is usable as fractional
    // evidence while the strict single-pitch learner correctly rejects it.
    history.Reset(); history.Record_Context(Pose(11.f, 0)); history.Record_Context(Pose(11.1f, 1));
    feedback.Capture(history, 11.02f, 11.2f, 7);
    Check(!feedback.Pitch_Known && feedback.Cohort == Classic_Defense_Cohort::Air,
        "mixed-pitch history remains ambiguous for strict attribution");
    Classic_Pitch_Defense_Learner mixed;
    Check(mixed.Observe(2, feedback, true), "complete mixed history supports uncertainty-weighted learning");
    const auto& row = mixed.Rows[2][3];
    Check(std::fabs(row.Shots[0] + row.Shots[1] - 1.f) < .0001f
        && std::fabs(row.Heads[0] + row.Heads[1] - 1.f) < .0001f,
        "one head event contributes one observation across both arms");
    Check(row.Shots[0] > .4f && row.Shots[0] < .5f && row.Shots[1] > .5f && row.Shots[1] < .6f,
        "weights preserve actual historical interval coverage");

    for (int kind = 0; kind < 5; ++kind)
    {
        history.Reset(); history.Record_Context(Pose(12.f, 0));
        auto stop = Pose(12.1f, 1);
        if (kind == 0) stop = {};
        if (kind == 1) stop.Configuration = 8;
        if (kind == 2) stop.Firing = true;
        if (kind == 3) { stop.Classic_Side = 0.f; stop.Classic_Pitch_Down = -1; }
        if (kind == 4) stop.Movement = 1;
        stop.Time = 12.1f; history.Record_Context(stop);
        feedback.Capture(history, 12.02f, 12.2f, 7);
        Check(!mixed.Observe(3, feedback, true) && !mixed.Active(3, 3),
            "missing, stale-epoch, firing, manual and movement-transition evidence cannot arm another opponent");
    }
    history.Reset(); auto firing = Pose(13.f, 1); firing.Firing = true; history.Record_Context(firing);
    feedback.Capture(history, 13.01f, 13.2f, 7);
    Check(!mixed.Observe(3, feedback, true), "a complete firing window does not train pitch defense");
    feedback.Capture(history, 13.2f, 13.4f, 7);
    Check(!mixed.Observe(3, feedback, true), "missing time is never renormalized into confidence");

    history.Reset(); history.Record_Context(Pose(14.f, 1, 1));
    feedback.Capture(history, 14.01f, 14.2f, 7);
    Check(mixed.Observe(3, feedback, true) && mixed.Active(3, 1) && !mixed.Active(3, 3),
        "grounded movement has independent head-risk evidence");
    const float other = mixed.Rows[3][1].Shots[1];
    mixed.Reset_Enemy(2);
    Check(!mixed.Active(2, 3) && mixed.Active(3, 1) && mixed.Rows[3][1].Shots[1] == other,
        "slot reset preserves other opponents");
    for (int i = 0; i < 2000; ++i) mixed.Observe(3, feedback, i % 3 == 0);
    Check(mixed.Rows[3][1].Shots[1] < 34.f && mixed.Rows[3][1].Heads[1] <= mixed.Rows[3][1].Shots[1],
        "decayed evidence stays bounded in a long session");
    Check(mixed.Down_Probability(3, 1) >= .3f && mixed.Down_Probability(3, 1) <= .7f,
        "a heavily hit arm cannot eliminate random exploration");
    Check(!mixed.Observe(65, feedback, true) && !mixed.Active(-1, 3) && !mixed.Active(3, 4), "invalid indices are rejected");
    auto invalid = feedback; invalid.Pitch_Weight[1] = std::numeric_limits<float>::quiet_NaN();
    Check(!mixed.Observe(3, invalid, true), "nonfinite weights are rejected under release floating-point settings");
    mixed.Reset(); Check(!mixed.Active(3, 1), "session/configuration reset clears armed state");

    Check(Classic_Defense_Movement(true, false, true, 950.f) == 3, "air takes precedence over duck");
    Check(Classic_Defense_Movement(true, true, true, 0.f) == 2, "grounded duck is separate");
    Check(Classic_Defense_Movement(true, true, false, 0.f) == 0
        && Classic_Defense_Movement(true, true, false, 5.f) == 0
        && Classic_Defense_Movement(true, true, false, 5.1f) == 1, "selection and reporting share the standing threshold");
    Check(Classic_Defense_Movement(false, true, false, 0.f) == -1
        && Classic_Defense_Movement(true, true, false, std::numeric_limits<float>::quiet_NaN()) == -1,
        "unsupported movement and invalid speed stay unknown");
    std::puts("Classic pitch defense passed: first-head activation, per-condition evidence, historical mixtures, bounded selection and resets");
}
