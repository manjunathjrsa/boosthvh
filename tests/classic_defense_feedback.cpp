#include "../src/anti_aim/Classic_Defense_Feedback.hpp"
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>

void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

Defense_Context Pose(float time, float side = -1.f, int pitch = 0, int movement = 0)
{
    Defense_Context context;
    context.Time = time; context.Configuration = 7; context.Classic = true;
    context.Classic_Side = side; context.Classic_Pitch_Down = pitch; context.Movement = movement;
    return context;
}

int main()
{
    Defense_History history;
    Classic_Defense_Feedback feedback;
    feedback.Capture(history, 1.f, 1.18f, 7);
    Check(!feedback.Side_Known && !feedback.Pitch_Known && feedback.Cohort == Classic_Defense_Cohort::Unknown,
        "empty history must not train a current pose");

    // Several groups and a side/pitch change pass before the event arrives.
    history.Record_Context(Pose(1.f));
    history.Record_Context(Pose(1.1f));
    history.Record_Context(Pose(1.2f));
    history.Record_Context(Pose(1.3f));
    history.Record_Context(Pose(1.4f, 1.f, 1, 1));
    feedback.Capture(history, 1.05f, 1.23f, 7);
    Check(feedback.Side_Known && feedback.Side == -1.f && feedback.Pitch_Known && feedback.Pitch_Down == 0
        && feedback.Cohort == Classic_Defense_Cohort::Standing, "delayed feedback captures the old standing pose");
    Classic_Side_Learner sides;
    Classic_Pitch_Learner pitches;
    if (feedback.Side_Known) sides.Observe(3, feedback.Side, true);
    if (feedback.Pitch_Known) pitches.Observe(3, feedback.Pitch_Down != 0, true);
    Check(sides.Shots[3][Classic_Side_Learner::Index(-1.f)] == 1.f
        && sides.Shots[3][Classic_Side_Learner::Index(1.f)] == 0.f,
        "an old head hit trains only its historical side");
    Check(pitches.Recent_Heads(3, false) == 1 && pitches.Recent_Heads(3, true) == 0,
        "an old head hit trains only its historical pitch");
    Check(sides.Choose(3, 1.f) == 1.f, "a hit on the old negative side does not flip back from the safer current side");
    const auto captured = feedback;
    history.Record_Context(Pose(1.5f, 1.f, 1, 1));
    Check(captured.Side == -1.f && captured.Pitch_Down == 0, "later submissions cannot alter captured feedback");

    feedback.Capture(history, 1.35f, 1.53f, 7);
    Check(!feedback.Side_Known && !feedback.Pitch_Known && feedback.Cohort == Classic_Defense_Cohort::Unknown,
        "a transition window must not be assigned to the nearest or newest pose");

    history.Reset();
    history.Record_Context(Pose(2.f));
    history.Record_Context(Pose(2.1f, 1.f));
    feedback.Capture(history, 2.02f, 2.2f, 7);
    Check(!feedback.Side_Known && feedback.Pitch_Known && feedback.Pitch_Down == 0
        && feedback.Cohort == Classic_Defense_Cohort::Standing, "side ambiguity does not discard a stable pitch or cohort");
    history.Reset();
    history.Record_Context(Pose(2.f));
    history.Record_Context(Pose(2.1f, -1.f, 1));
    feedback.Capture(history, 2.02f, 2.2f, 7);
    Check(feedback.Side_Known && !feedback.Pitch_Known, "pitch ambiguity does not discard a stable side");

    for (int kind = 0; kind < 5; ++kind)
    {
        history.Reset();
        history.Record_Context(Pose(3.f));
        auto stop = Pose(3.1f);
        if (kind == 0) stop = {}; // unknown final command ends known coverage.
        if (kind == 1) stop.Configuration = 8;
        if (kind == 2) stop.Classic = false;
        if (kind == 3) { stop.Classic_Side = 0.f; stop.Classic_Pitch_Down = -1; } // manual/view action.
        if (kind == 4) stop.Movement = -1;
        stop.Time = 3.1f;
        history.Record_Context(stop);
        feedback.Capture(history, 3.02f, 3.2f, 7);
        Check(!feedback.Side_Known && !feedback.Pitch_Known, "missing, incompatible or manual context cannot inherit a pose");
    }

    history.Reset();
    auto firing = Pose(4.f, -1.f, 0, 1); firing.Firing = true;
    history.Record_Context(firing);
    feedback.Capture(history, 4.01f, 4.2f, 7);
    Check(feedback.Cohort == Classic_Defense_Cohort::Firing && !feedback.Side_Known && !feedback.Pitch_Known,
        "firing has its own cohort and trains neither side nor pitch");

    for (int movement = 0; movement < 4; ++movement)
    {
        history.Reset(); history.Record_Context(Pose(5.f, -1.f, 0, movement));
        feedback.Capture(history, 5.01f, 5.2f, 7);
        Check(feedback.Cohort == static_cast<Classic_Defense_Cohort>(movement + 1), "each movement cohort stays separate");
    }
    feedback.Capture(history, 5.2f, 5.4f, 7);
    Check(!feedback.Side_Known && !feedback.Pitch_Known && feedback.Cohort == Classic_Defense_Cohort::Unknown,
        "history older than 250 ms cannot cover the whole window");
    feedback.Capture(history, 4.9f, 5.1f, 7);
    Check(!feedback.Side_Known, "pre-history gaps stay unknown");
    feedback.Capture(history, 5.2f, 5.1f, 7);
    Check(!feedback.Side_Known && feedback.Coverage == 0.f, "reversed window rejected");
    volatile unsigned payload = 0x7fc00000u; const unsigned bits = payload; float invalid_time;
    std::memcpy(&invalid_time,&bits,sizeof(bits));
    feedback.Capture(history, invalid_time, 5.2f, 7);
    Check(!feedback.Side_Known && feedback.Coverage == 0.f, "invalid timing rejected under release floating point settings");

    history.Reset();
    for (int tick = 0; tick < 600; ++tick) history.Record_Context(Pose(tick * .01f));
    feedback.Capture(history, 5.5f, 5.7f, 7);
    Check(feedback.Side_Known && feedback.Pitch_Known, "ring wrap keeps recent agreeing submissions");
    feedback.Capture(history, 1.f, 1.2f, 7);
    Check(!feedback.Side_Known, "overwritten history rejected");
    history.Record_Context(Pose(.1f));
    feedback.Capture(history, 5.5f, 5.7f, 7);
    Check(!feedback.Side_Known, "clock rewind invalidates old history");

    Classic_Defense_Statistics stats;
    stats.Observe(3, Classic_Defense_Cohort::Walking, true, true, 80, true, false);
    stats.Observe(3, Classic_Defense_Cohort::Standing, false, false, 0, false, true);
    stats.Death(3, Classic_Defense_Cohort::Walking);
    stats.Death(4, Classic_Defense_Cohort::Unknown); // late death without a pending hurt.
    const auto& walking = stats.Rows[0][static_cast<int>(Classic_Defense_Cohort::Walking)];
    Check(walking.Observations == 1 && walking.Hurts == 1 && walking.Heads == 1 && walking.Deaths == 1
        && walking.Damage == 80 && walking.Side_Learned == 1 && walking.Pitch_Learned == 0,
        "death does not add a shot or duplicate damage");
    Check(stats.Rows[0][0].Deaths == 1 && stats.Rows[0][0].Observations == 0,
        "late death remains separate and unassigned");
    stats.Reset_Enemy(3);
    Check(stats.Rows[3][2].Observations == 0 && walking.Observations == 1 && stats.Rows[4][0].Deaths == 1,
        "reused slots reset without erasing session totals or other opponents");
    stats.Observe(65, Classic_Defense_Cohort::Walking, true, true, 80, true, true);
    stats.Observe(3, static_cast<Classic_Defense_Cohort>(99), true, true, 80, true, true);
    Check(walking.Observations == 1, "invalid opponent/cohort cannot write outside the counters");
    stats.Reset();
    Check(walking.Observations == 0 && stats.Rows[4][0].Deaths == 0, "session/statistics reset clears reporting");

    Defense_Configuration configuration;
    float options[Defense_Configuration::Capacity]{};
    Check(!configuration.Update(options), "initial configuration seeds the epoch");
    options[10] = 1.f;
    Check(configuration.Update(options) && configuration.Epoch == 2, "classic-only settings advance the configuration epoch");
    Check(!configuration.Update(options), "unchanged classic settings keep the epoch");
    std::puts("Classic defense feedback passed: delayed states, ambiguity, firing, cohorts, epochs, ring/reset and death accounting");
}
