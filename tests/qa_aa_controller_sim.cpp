// QA closed-loop simulation of Defense_Animation_Controller (Defense_Controller.hpp): the controller plans the choked eye
// yaws and the sent one, a plant (ConvergeAngles, mp_feetyawrate 720, 90 degree cap, one step per user command, the model
// of tests/anti_aim_desync.cpp) turns them into server feet yaw, and the feet relative to the sent eye after the send
// are compared with the wanted desync. Also hostile inputs (NaN / inf / huge angles, bad intervals): the controller must
// stay finite and must reset instead of planning from garbage.
//
// Packet shape as Copy_Command.hpp drives it: Prepare each command, Plan(base, desired, interval, remaining) while
// choking (remaining = planned choke - choked so far, 1 on the last choked command), Finish on the sent command,
// Advance(eye) after every command.
#include "qa_aa_common.hpp"
#include "../src/anti_aim/Defense_Controller.hpp"

static float Wrap(float A)
{
    A = std::fmod(A, 360.f);
    if (A > 180.f) A -= 360.f;
    if (A < -180.f) A += 360.f;
    return A;
}

static void Plant(float Goal, float Rate, float Time, float& Feet)
{
    const float Difference = Wrap(Goal - Feet);
    const float Absolute = std::fabs(Difference);
    float Move = Rate * Time * (Absolute <= 45.f ? std::clamp(Absolute / 45.f, 0.01f, 1.f) : 1.f);
    if (Absolute > 90.f) Move = Absolute - 90.f;
    if (Absolute < Move) Feet = Goal;
    else Feet += Difference > 0.f ? Move : -Move;
    Feet = Wrap(Feet);
}

struct Stats { float Worst = 0.f; double Sum = 0.0; int Groups = 0, Misses = 0; };

// One group; returns the landing error |feet - eye - desired| after the sent command
static float Last_Departure = 0.f;

static float One_Group(Defense_Animation_Controller& C, float& Feet, float& Plant_Rate_Scale, float Base, float Desired, int Choked, float Interval,
    unsigned& Command, float Eye_Drift, bool Seed_Error)
{
    float Eye = Base;
    for (int Index = 0; Index <= Choked; ++Index)
    {
        const bool Sent = Index == Choked;
        // The controller sees the (possibly slightly wrong) feet yaw of the first command of the group only
        C.Prepare(Command, 1u, 1u, Seed_Error ? Feet + 0.f : Feet, true, Interval);
        const float Now_Base = Base + Eye_Drift * Index;
        float Chosen;
        if (!Sent) Chosen = C.Plan(Now_Base, Desired, Interval, Choked - Index);
        else Chosen = C.Finish(Now_Base, Desired, Interval);
        QA_CHECK(qa::Is_Finite(Chosen) && std::fabs(Chosen) <= 540.f, "controller returned %g", Chosen);
        Plant(Wrap(Chosen), 720.f * Plant_Rate_Scale, Interval, Feet);
        C.Advance(Chosen, Interval);
        ++Command;
        Eye = Chosen; // the networked eye yaw is what the sent command carries (Finish may depart from the base)
        Last_Departure = std::fabs(Wrap(Chosen - Now_Base));
    }
    return std::fabs(Wrap(Feet - Eye - Desired));
}

int main()
{
    qa::Guard_Self_Test();
    qa::Rng R(0xc0117);
    static const float Intervals[] = { .01f, .0125f, .015f };

    // 1. Closed loop, controller model == plant: wanted +/-90 with 3-9 choked, random starting feet each group
    for (float Interval : Intervals)
        for (int Choked : { 3, 4, 5, 7, 9 })
        {
            Stats S;
            for (int Group = 0; Group < 4000; ++Group)
            {
                Defense_Animation_Controller C;
                float Feet = R.Range(-180.f, 180.f), Scale = 1.f;
                unsigned Command = 100;
                const float Desired = R.Coin() ? 90.f : -90.f;
                const float Error = One_Group(C, Feet, Scale, R.Range(-180.f, 180.f), Desired, Choked, Interval, Command, 0.f, false);
                S.Worst = (std::max)(S.Worst, Error); S.Sum += Error; ++S.Groups; S.Misses += Error > 12.f;
            }
            std::printf("  controller +/-90, interval %.4f, %d choked: mean error %.2f, worst %.2f, groups over 12 deg: %d/%d\n", Interval, Choked, S.Sum / S.Groups, S.Worst, S.Misses, S.Groups);
            QA_CHECK(S.Worst < 12.5f, "controller worst landing error %.2f (interval %g, %d choked)", S.Worst, Interval, Choked);
        }

    // 2. Partial requests 45..90 and eyes turning, plant rate 5% off (612 / 828 hypotheses are what the controller budgets)
    for (float Rate_Scale : { .85f, 1.f, 1.15f })
    {
        Stats S;
        for (int Group = 0; Group < 20000; ++Group)
        {
            Defense_Animation_Controller C;
            float Feet = R.Range(-180.f, 180.f), Scale = Rate_Scale;
            unsigned Command = 7;
            const float Desired = (R.Coin() ? 1.f : -1.f) * R.Range(45.f, 90.f);
            const int Choked = R.Int(3, 9);
            const float Error = One_Group(C, Feet, Scale, R.Range(-180.f, 180.f), Desired, Choked, .01f, Command, R.Range(-1.f, 1.f), false);
            S.Worst = (std::max)(S.Worst, Error); S.Sum += Error; ++S.Groups; S.Misses += Error > 12.f;
        }
        std::printf("  controller 45..90, plant rate x%.2f: mean error %.2f, worst %.2f, groups over 12 deg: %d/%d\n", Rate_Scale, S.Sum / S.Groups, S.Worst, S.Misses, S.Groups);
        QA_CHECK(S.Worst < 45.f, "controller partial-desync worst error %.2f at rate x%.2f", S.Worst, Rate_Scale);
    }

    // 3. Hostile inputs never leave a non-finite eye behind
    int Count = 0;
    const float* Nasty = qa::Nasty_Floats(Count);
    for (int Iter = 0; Iter < 200000; ++Iter)
    {
        Defense_Animation_Controller C;
        const float Native = R.Coin(.3f) ? Nasty[R.Int(0, Count - 1)] : R.Range(-200.f, 200.f);
        const float Interval = R.Coin(.3f) ? Nasty[R.Int(0, Count - 1)] : R.Range(.001f, .06f);
        C.Prepare(static_cast<unsigned>(R.Int(0, 3)), 1u, 1u, Native, R.Coin(.8f), Interval);
        if (!C.Valid) continue;
        const float Base = R.Coin(.2f) ? Wrap(Nasty[R.Int(0, Count - 1)]) : R.Range(-180.f, 180.f);
        const float Desired = R.Coin(.2f) ? Nasty[R.Int(0, Count - 1)] : R.Range(-120.f, 120.f);
        if (!qa::Is_Finite(Base) || !qa::Is_Finite(Desired) || !qa::Is_Finite(Interval)) continue; // callers validate (Combat_Angle_Finite) before planning
        if (std::fabs(Base) > 4096.f || std::fabs(Desired) > 4096.f) continue;
        const float Chosen = R.Coin() ? C.Plan(Base, Desired, Interval, R.Int(-3, 25)) : C.Finish(Base, Desired, Interval);
        QA_CHECK(qa::Is_Finite(Chosen) && std::fabs(Chosen) <= 180.01f, "controller eye %g for base %g desired %g interval %g", Chosen, Base, Desired, Interval);
        QA_CHECK(qa::Is_Finite(C.Last_Worst_Error) && C.Last_Worst_Error >= 0.f, "Last_Worst_Error %g", C.Last_Worst_Error);
        C.Advance(Chosen, Interval);
        QA_CHECK(!C.Valid || (qa::Is_Finite(C.Feet) && std::fabs(C.Feet) <= 180.01f && C.Radius >= 1.5f - 1e-4f && C.Radius <= 180.f), "controller state after Advance: feet %g radius %g", C.Feet, C.Radius);
    }

    // Prepare rejects what it must: stationary, non-finite, huge, bad intervals
    {
        Defense_Animation_Controller C;
        C.Prepare(1, 1, 1, 10.f, true, .01f); QA_CHECK(C.Valid, "valid prepare rejected");
        C.Prepare(2, 1, 1, 10.f, false, .01f); QA_CHECK(!C.Valid, "stationary player kept the controller");
        C.Prepare(1, 1, 1, qa::Quiet_Nan(), true, .01f); QA_CHECK(!C.Valid, "NaN feet accepted");
        C.Prepare(1, 1, 1, 10.f, true, qa::Infinity()); QA_CHECK(!C.Valid, "infinite interval accepted");
        C.Prepare(1, 1, 1, 10.f, true, 0.f); QA_CHECK(!C.Valid, "zero interval accepted");
        C.Prepare(1, 1, 1, 10.f, true, .06f); QA_CHECK(!C.Valid, "60 ms interval accepted");
        C.Prepare(1, 1, 1, 5000.f, true, .01f); QA_CHECK(!C.Valid, "huge feet yaw accepted");
        // Command number wrap: continuity is kept across 0xffffffff -> 0
        C.Prepare(0xffffffffu, 1, 1, 10.f, true, .01f);
        C.Advance(20.f, .01f);
        const float Feet_Before = C.Feet;
        C.Prepare(0u, 1, 1, 170.f, true, .01f);
        QA_CHECK(C.Feet == Feet_Before, "continuity lost across the command number wrap");
        C.Prepare(5u, 1, 1, 170.f, true, .01f);
        QA_CHECK(C.Feet != Feet_Before && std::fabs(C.Feet - 170.f) < 1e-3f, "a gap in command numbers must re-seed from the native feet");
    }

    QA_EXPECT_NO_CROSSED_CLAMPS();
    QA_FINISH("qa_aa_controller_sim");
}
