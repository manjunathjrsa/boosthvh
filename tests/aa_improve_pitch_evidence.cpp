// r12.9.27: the classic pitch learner only learns from shots at me while I was slow.
// Capture: a window with a packet at or above Classic_Pitch_Evidence_Speed (or an unreadable speed) is not pitch
// evidence, and still keeps its side evidence. Simulation: a shooter whose head rate depends on the pitch only while I
// am slow (as in the logs: fast, up and down were 4.4% / 3.9% at 1000+ u/s; slow 14.0% / 6.6%) is found faster, and left
// alone once found, when fast head hits no longer count.
#include "../src/anti_aim/Classic_Defense_Feedback.hpp"
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

static Defense_Context Pose(float time, float speed, int pitch = 0, float side = -1.f, int movement = 0)
{
    Defense_Context context;
    context.Time = time; context.Configuration = 7; context.Classic = true; context.Speed = speed;
    context.Classic_Side = side; context.Classic_Pitch_Down = pitch; context.Movement = movement;
    return context;
}

static void Capture_Rules()
{
    Defense_History history;
    Classic_Defense_Feedback feedback;

    history.Record_Context(Pose(1.f, 0.f));
    history.Record_Context(Pose(1.1f, 120.f, 0, -1.f, 1));
    history.Record_Context(Pose(1.2f, 200.f, 0, -1.f, 1));
    feedback.Capture(history, 1.02f, 1.3f, 7);
    Check(feedback.Pitch_Known && !feedback.Pitch_Fast && feedback.Pitch_Down == 0 && feedback.Side_Known,
        "a window below the speed limit is pitch evidence");

    history.Reset();
    history.Record_Context(Pose(2.f, 1280.f, 0, -1.f, 3));
    history.Record_Context(Pose(2.1f, 1270.f, 0, -1.f, 3));
    feedback.Capture(history, 2.02f, 2.2f, 7);
    Check(!feedback.Pitch_Known && feedback.Pitch_Fast && feedback.Pitch_Down == 0 && feedback.Pitch_Coverage > .99f,
        "a fast window has a known pitch but is not evidence");
    Check(feedback.Side_Known && feedback.Side == -1.f, "a fast window still counts for the side learner");

    history.Reset();
    history.Record_Context(Pose(3.f, 20.f));
    history.Record_Context(Pose(3.1f, 900.f, 0, -1.f, 3));
    feedback.Capture(history, 3.02f, 3.2f, 7);
    Check(!feedback.Pitch_Known, "one fast packet in the window makes the window not evidence");

    history.Reset();
    history.Record_Context(Pose(4.f, Classic_Pitch_Evidence_Speed - .5f));
    feedback.Capture(history, 4.02f, 4.2f, 7);
    Check(feedback.Pitch_Known, "just under the limit is slow");
    history.Reset();
    history.Record_Context(Pose(4.f, Classic_Pitch_Evidence_Speed));
    feedback.Capture(history, 4.02f, 4.2f, 7);
    Check(!feedback.Pitch_Known, "the limit itself is fast");

    // An unreadable speed must not be taken as slow
    const std::uint32_t Bad[3] = { 0x7fc00000u, 0xffc00000u, 0x7f800000u };
    for (std::uint32_t bits : Bad)
    {
        float speed;
        std::memcpy(&speed, &bits, sizeof(speed));
        history.Reset();
        history.Record_Context(Pose(5.f, speed));
        feedback.Capture(history, 5.02f, 5.2f, 7);
        Check(!feedback.Pitch_Known && feedback.Pitch_Fast, "a non-finite speed is not pitch evidence");
    }

    // The existing rules still hold: a pitch change inside a slow window is mixed, not known
    history.Reset();
    history.Record_Context(Pose(6.f, 0.f, 0));
    history.Record_Context(Pose(6.1f, 0.f, 1));
    feedback.Capture(history, 6.02f, 6.2f, 7);
    Check(!feedback.Pitch_Known && !feedback.Pitch_Fast, "a slow window with two pitches is still mixed");
}

// A tiny fixed-seed generator (the test must not depend on the C library's rand)
struct Lcg
{
    std::uint64_t State;
    unsigned int Next()
    {
        State = State * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<unsigned int>(State >> 33);
    }
    float Unit() { return static_cast<float>(Next() & 0xffffff) / 16777216.f; }
};

struct Shooter_Model
{
    float Fast_Head;       // head rate per fast shot, either pitch
    float Slow_Head[2];    // head rate per slow shot on up (0) / down (1)
    float Slow_Share;      // share of his shots at me that happen while I am slow
};

// Slow-state head hits over Shots shots at me, with the learner either counting all shots (the old rule) or only the
// slow ones (r12.9.27)
static int Slow_Heads(const Shooter_Model& model, bool Slow_Only, std::uint64_t Seed, int Shots)
{
    Lcg random{ Seed };
    Classic_Pitch_Learner learner;
    int Heads = 0;
    for (int Shot = 0; Shot != Shots; ++Shot)
    {
        const bool Slow = random.Unit() < model.Slow_Share;
        const bool Down = learner.Use_Down(7);
        const float Rate = Slow ? model.Slow_Head[Down ? 1 : 0] : model.Fast_Head;
        const bool Head = random.Unit() < Rate;
        if (Slow && Head) ++Heads;
        if (Slow || !Slow_Only) learner.Observe(7, Down, Head);
    }
    return Heads;
}

static void Simulation()
{
    // The logs: slow up 14.0%, down 6.6%; fast 4.4% up and 3.9% down; 18% of his shots land while I am slow
    const Shooter_Model Down_Better{ .042f, { .14f, .066f }, .18f };
    // The same shooter once he has learned the other pitch
    const Shooter_Model Up_Better{ .042f, { .066f, .14f }, .18f };
    // No pitch effect at all: nothing to find, and the change must not make it worse
    const Shooter_Model Neutral{ .042f, { .10f, .10f }, .18f };

    const struct { const char* Name; const Shooter_Model* Model; } Cases[] =
    {
        { "down better", &Down_Better }, { "up better", &Up_Better }, { "neutral", &Neutral },
    };

    int Totals[3][2] = {};
    constexpr int Seeds = 400, Shots = 500;
    for (int Case = 0; Case != 3; ++Case)
        for (int Seed = 0; Seed != Seeds; ++Seed)
            for (int Mode = 0; Mode != 2; ++Mode)
                Totals[Case][Mode] += Slow_Heads(*Cases[Case].Model, Mode == 1, 0x9e3779b97f4a7c15ull * (Seed + 1), Shots);

    for (int Case = 0; Case != 3; ++Case)
        std::printf("  %-12s slow head hits over %d x %d shots: all evidence %d, slow evidence only %d (%.1f%%)\n",
            Cases[Case].Name, Seeds, Shots, Totals[Case][0], Totals[Case][1],
            100.f * (Totals[Case][1] - Totals[Case][0]) / Totals[Case][0]);

    Check(Totals[0][1] * 100 <= Totals[0][0] * 97, "finding the pitch that works while slow: at least 3% fewer slow head hits");
    // The shooter who is better on up never needs the learner to leave up: noise switches only cost
    Check(Totals[1][1] * 100 <= Totals[1][0] * 98, "staying on the pitch that works while slow: fewer slow head hits");
    // With no effect to find, the two are the same up to noise (a 4% band is ~5 sigma over this many shots)
    Check(Totals[2][1] * 100 <= Totals[2][0] * 104 && Totals[2][1] * 100 >= Totals[2][0] * 96,
        "no pitch effect: the same slow head hits either way");
}

int main()
{
    Capture_Rules();
    Simulation();
    std::printf("PASS: aa_improve_pitch_evidence\n");
    return 0;
}
