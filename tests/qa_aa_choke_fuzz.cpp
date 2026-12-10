// QA property/fuzz tests for the engine-free choke logic behind Fakelag.hpp / Copy_Command.hpp:
//   Classic_Choke_Decide, Classic_Mid_Choke_Cap, Classic_Adaptive_Group_Cap, Classic_Latency_Choke_Cap,
//   Defense_Packet_Controller::Choose, Defense_Exposure_Limit, Boost_Combat_Policy::Choke_Target.
// Fixed seeds. Every std::clamp in the included headers goes through the crossed-bounds guard of qa_aa_common.hpp
// (a clamp with hi < lo is undefined; the release STL does not assert, so it would otherwise go unnoticed).
#include "qa_aa_common.hpp"
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include "../src/anti_aim/Latency_Budget.hpp"
#include "../src/anti_aim/Defense_Controller.hpp"
#include "../src/anti_aim/Defense_History.hpp"
#include "../src/aim/Boost_Combat_Policy.hpp"

static float Margin_Pick(qa::Rng& R)
{
    switch (R.Int(0, 5))
    {
    case 0: case 1: return -1.f;
    case 2: return 0.f;
    case 3: return .5f;
    case 4: return 5.5f;
    default: return R.Range(0.f, 20.f);
    }
}

static float Speed_Pick(qa::Rng& R)
{
    switch (R.Int(0, 6))
    {
    case 0: return 0.f;
    case 1: return R.Range(0.f, 100.f);
    case 2: return R.Range(100.f, 500.f);
    case 3: return R.Range(500.f, 1300.f);
    case 4: return R.Range(1300.f, 8000.f);
    case 5: return 100000.f;
    default: return R.Range(0.f, 1500.f);
    }
}

static bool Bits_Equal(const float* A, const float* B)
{
    return std::memcmp(A, B, 3 * sizeof(float)) == 0;
}

static int Predicted_Mismatch_No_Extra = 0, Predicted_Mismatch_Extra_Min_Branch = 0, Predicted_Mismatch_Extra_Main = 0, Predicted_Samples = 0;

// One packet group per iteration, every invariant of Classic_Choke_Decide checked on every command
static void Group_Fuzz(std::uint64_t Seed, int Iterations)
{
    qa::Rng R(Seed);
    for (int Iter = 0; Iter < Iterations; ++Iter)
    {
        const int Minimum = R.Int(0, 21);
        const int Maximum = R.Coin(.1f) ? R.Int(Minimum, 40) : R.Int(Minimum, 21);
        const float Margin = Margin_Pick(R);
        const bool Exact = Margin >= 0.f;
        const bool Use_Extra = R.Coin(.5f);
        int Extra = R.Int(0, 6);
        const float Limit = Exact ? (64.f + Margin) * (64.f + Margin) : 4096.f;

        static const float Intervals[4] = { .01f, .015f, .0066f, .005f };
        const float Dt = Intervals[R.Int(0, 3)];
        const float Speed = Speed_Pick(R);
        const bool Uniform = R.Coin(.6f);
        float Dir[3] = { R.Range(-1.f, 1.f), R.Range(-1.f, 1.f), R.Coin(.5f) ? 0.f : R.Range(-.5f, .5f) };
        const float Length = std::sqrt(Dir[0] * Dir[0] + Dir[1] * Dir[1] + Dir[2] * Dir[2]) + 1e-6f;
        for (float& D : Dir) D = D / Length * Speed * Dt;

        float Origin[3], Networked[3];
        const float Scale = R.Coin(.05f) ? 1e7f : 1e4f;
        for (int Axis = 0; Axis < 3; ++Axis) Origin[Axis] = R.Range(-Scale, Scale);
        switch (R.Int(0, 3))
        {
        case 0: for (int Axis = 0; Axis < 3; ++Axis) Networked[Axis] = Origin[Axis]; break;
        case 1: for (int Axis = 0; Axis < 3; ++Axis) Networked[Axis] = Origin[Axis] + R.Range(-60.f, 60.f); break;
        case 2: for (int Axis = 0; Axis < 3; ++Axis) Networked[Axis] = Origin[Axis] + R.Range(-300.f, 300.f); break;
        default: for (int Axis = 0; Axis < 3; ++Axis) Networked[Axis] = Origin[Axis] + R.Range(-1e8f, 1e8f); break;
        }

        bool Have_Prediction = false, Predicted = false, Prediction_Unreliable = false;
        int Predicted_Choked = 0;
        bool Extra_Was_Pending_At_Prediction = false;
        bool Sent = false;
        for (int Choked = 0; Choked <= Maximum + 2; ++Choked)
        {
            float Previous[3] = { Origin[0], Origin[1], Origin[2] };
            for (int Axis = 0; Axis < 3; ++Axis)
                Origin[Axis] += Uniform ? Dir[Axis] : Dir[Axis] * R.Range(0.f, 2.f);
            const float Before[3] = { Networked[0], Networked[1], Networked[2] };
            const int Extra_Before = Extra;

            const Classic_Choke_Result Result = Classic_Choke_Decide(Choked, Minimum, Maximum, Previous, Origin, Networked,
                Use_Extra ? &Extra : nullptr, Margin);

            // Independent oracle for the send decision
            const float* At = Exact ? Origin : Previous;
            const float X = Before[0] - At[0], Y = Before[1] - At[1], Z = Before[2] - At[2];
            const float D2 = X * X + Y * Y + Z * Z;
            const bool Near_Threshold = std::fabs(D2 - Limit) < Limit * 1e-3f;
            bool Expected = false;
            if (Choked >= Maximum) Expected = true;
            else if (Choked >= Minimum)
                Expected = D2 > Limit && !(Use_Extra && Extra_Before > 0 && Choked + 1 < Maximum);
            if (!Near_Threshold)
                QA_CHECK(Result.Send == Expected, "send decision differs from the oracle (Choked %d Min %d Max %d Margin %.2f Extra %d/%d D2 %.1f Limit %.1f)",
                    Choked, Minimum, Maximum, Margin, Extra_Before, Use_Extra, D2, Limit);

            if (Choked < Minimum)
            {
                QA_CHECK(!Result.Send, "sent below Minimum (Choked %d Min %d)", Choked, Minimum);
                QA_CHECK(Bits_Equal(Networked, Before), "Networked changed without a send below Minimum");
                QA_CHECK(Extra == Extra_Before, "Extra_Left consumed below Minimum");
            }
            if (Choked >= Maximum)
            {
                QA_CHECK(Result.Send, "did not send at/after Maximum (Choked %d Max %d)", Choked, Maximum);
            }
            if (Result.Send) QA_CHECK(Bits_Equal(Networked, Origin), "Networked not stored on a send");
            else QA_CHECK(Bits_Equal(Networked, Before), "Networked changed on a choke");
            QA_CHECK(Extra >= 0 && Extra <= Extra_Before && Extra_Before - Extra <= 1, "Extra_Left out of bounds %d -> %d", Extra_Before, Extra);
            if (!Use_Extra) QA_CHECK(Extra == Extra_Before, "Extra_Left changed with the pointer unused");
            if (Extra < Extra_Before)
                QA_CHECK(!Result.Send && Choked >= Minimum && Choked + 1 < Maximum, "Extra_Left consumed in a state where it must not be");

            // The previous command's Predicted_Send against what this command actually did (uniform motion only)
            if (Have_Prediction && Uniform && !Prediction_Unreliable && !Near_Threshold)
            {
                ++Predicted_Samples;
                if (Predicted != Result.Send)
                {
                    if (!Use_Extra) { ++Predicted_Mismatch_No_Extra; QA_CHECK(false, "Predicted_Send %d but next Send %d without Extra_Left (prev Choked %d Min %d Max %d Margin %.2f)", Predicted, Result.Send, Predicted_Choked, Minimum, Maximum, Margin); }
                    else if (Predicted_Choked + 1 == Minimum) ++Predicted_Mismatch_Extra_Min_Branch;
                    else ++Predicted_Mismatch_Extra_Main;
                }
            }
            (void)Extra_Was_Pending_At_Prediction;

            if (Result.Send)
            {
                QA_CHECK(Choked >= Minimum && Choked <= Maximum, "group length %d outside [%d, %d]", Choked, Minimum, Maximum);
                Sent = true;
                break;
            }
            Have_Prediction = true;
            Predicted = Result.Predicted_Send;
            Predicted_Choked = Choked;
            // Exact: a prediction that is "far" only just beyond the margin depends on float rounding of Next vs the real next origin
            Prediction_Unreliable = false;
        }
        QA_CHECK(Sent, "group never sent within Maximum+2 commands (Min %d Max %d)", Minimum, Maximum);
    }
}

// Non-finite / huge inputs: the invariants that do not depend on the distance test must still hold, and a poisoned
// Networked origin must heal within one group.
static void Hostile_Origins(std::uint64_t Seed, int Iterations)
{
    qa::Rng R(Seed);
    int Count = 0;
    const float* Nasty = qa::Nasty_Floats(Count);
    for (int Iter = 0; Iter < Iterations; ++Iter)
    {
        const int Minimum = R.Int(0, 21);
        const int Maximum = R.Int(Minimum, 21);
        const float Margin = Margin_Pick(R);
        int Extra = R.Int(0, 6);
        float Previous[3], Origin[3], Networked[3];
        for (int Axis = 0; Axis < 3; ++Axis)
        {
            Previous[Axis] = R.Coin(.4f) ? Nasty[R.Int(0, Count - 1)] : R.Range(-1e4f, 1e4f);
            Origin[Axis] = R.Coin(.4f) ? Nasty[R.Int(0, Count - 1)] : R.Range(-1e4f, 1e4f);
            Networked[Axis] = R.Coin(.4f) ? Nasty[R.Int(0, Count - 1)] : R.Range(-1e4f, 1e4f);
        }
        for (int Choked = 0; Choked <= Maximum + 1; ++Choked)
        {
            const float Before[3] = { Networked[0], Networked[1], Networked[2] };
            const int Extra_Before = Extra;
            const Classic_Choke_Result Result = Classic_Choke_Decide(Choked, Minimum, Maximum, Previous, Origin, Networked, &Extra, Margin);
            if (Choked < Minimum) QA_CHECK(!Result.Send && Bits_Equal(Networked, Before), "hostile: sent / modified below Minimum");
            if (Choked >= Maximum) QA_CHECK(Result.Send && Bits_Equal(Networked, Origin), "hostile: no send at Maximum");
            QA_CHECK(Extra >= 0 && Extra <= Extra_Before, "hostile: Extra_Left %d -> %d", Extra_Before, Extra);
            if (Result.Send) break;
        }
    }

    // Healing: Networked poisoned by a non-finite origin that was sent at the cap; the next group with sane origins
    // must send no later than Maximum and leave a finite Networked behind.
    for (int Iter = 0; Iter < Iterations / 4; ++Iter)
    {
        const int Minimum = R.Int(0, 10);
        const int Maximum = R.Int(Minimum, 21);
        float Networked[3];
        for (int Axis = 0; Axis < 3; ++Axis) Networked[Axis] = Nasty[R.Int(12, Count - 1)]; // NaN, +inf, -inf
        float Origin[3] = { R.Range(-1e3f, 1e3f), R.Range(-1e3f, 1e3f), 0.f };
        bool Sent = false;
        for (int Choked = 0; Choked <= Maximum; ++Choked)
        {
            float Previous[3] = { Origin[0], Origin[1], Origin[2] };
            Origin[0] += 3.f;
            const Classic_Choke_Result Result = Classic_Choke_Decide(Choked, Minimum, Maximum, Previous, Origin, Networked, nullptr, -1.f);
            if (Result.Send) { Sent = true; break; }
        }
        QA_CHECK(Sent, "poisoned Networked origin: no send within Maximum");
        QA_CHECK(qa::Is_Finite(Networked[0]) && qa::Is_Finite(Networked[1]) && qa::Is_Finite(Networked[2]), "Networked still non-finite after the group");
    }

    // Degenerate request: Minimum above Maximum (Fakelag clamps Minimum to the configured Maximum, so only a capped
    // Maximum can get here). The decision must stay deterministic: no send below Minimum, then sends.
    for (int Minimum = 1; Minimum <= 21; ++Minimum)
        for (int Maximum = 0; Maximum < Minimum; ++Maximum)
        {
            float Previous[3] = {}, Origin[3] = {}, Networked[3] = {};
            int Length = -1;
            for (int Choked = 0; Choked <= 30; ++Choked)
            {
                Origin[0] += 100.f;
                const Classic_Choke_Result Result = Classic_Choke_Decide(Choked, Minimum, Maximum, Previous, Origin, Networked, nullptr, -1.f);
                Previous[0] = Origin[0];
                if (Result.Send) { Length = Choked; break; }
            }
            QA_CHECK(Length == Minimum, "Minimum %d > Maximum %d: group length %d (expected exactly Minimum)", Minimum, Maximum, Length);
        }
}

static void Cap_Grids()
{
    static const float Intervals[] = { -1.f, 0.f, 1e-6f, .001f, .005f, .0066f, .01f, .015f, .0151f, .05f, .0999f, .1f, .1001f, .5f,
        qa::Quiet_Nan(), qa::Infinity(), -qa::Infinity() };
    static const float Speeds[] = { -100.f, 0.f, .5f, 1.f, 1.0001f, 5.f, 50.f, 100.f, 200.f, 299.f, 305.f, 306.f, 400.f, 479.f, 480.f, 481.f,
        520.f, 700.f, 928.f, 940.f, 1200.f, 2000.f, 1e6f, 1e30f, 3.4e38f, qa::Infinity(), qa::Quiet_Nan() };
    static const unsigned Randoms[] = { 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 100u, 0x7fffffffu, 0x80000000u, 0xfffffffeu, 0xffffffffu };

    for (int Minimum = -3; Minimum <= 25; ++Minimum)
        for (int Maximum = -3; Maximum <= 25; ++Maximum)
        {
            const int Max_Mid = std::clamp(Maximum, 0, 21);
            const int Min_Mid = std::clamp(Minimum, 0, Max_Mid);
            const int Cap = std::clamp(Maximum, 1, 21);
            const int Min_Adaptive = std::clamp(Minimum, 1, Cap);
            for (float Interval : Intervals)
                for (float Speed : Speeds)
                    for (unsigned Random : Randoms)
                    {
                        const int Mid = Classic_Mid_Choke_Cap(Speed, Interval, Minimum, Maximum, Random);
                        QA_CHECK(Mid >= Min_Mid && Mid <= Max_Mid, "Classic_Mid_Choke_Cap(speed %g, interval %g, min %d, max %d, rnd %u) = %d outside [%d, %d]",
                            Speed, Interval, Minimum, Maximum, Random, Mid, Min_Mid, Max_Mid);
                        for (int Break_Limit : { -5, 0, 1, 4, 7, 11, 14, 21, 40 })
                        {
                            const int Adaptive = Classic_Adaptive_Group_Cap(Speed, Interval, Minimum, Maximum, Break_Limit, Random);
                            QA_CHECK(Adaptive >= Min_Adaptive && Adaptive <= Cap, "Classic_Adaptive_Group_Cap(speed %g, interval %g, min %d, max %d, limit %d, rnd %u) = %d outside [%d, %d]",
                                Speed, Interval, Minimum, Maximum, Break_Limit, Random, Adaptive, Min_Adaptive, Cap);
                        }
                    }
        }

    // The short random window is really random: every value in [Low, High] is reachable and nothing else
    for (int Minimum = 0; Minimum <= 21; ++Minimum)
        for (int Maximum = Minimum; Maximum <= 21; ++Maximum)
        {
            bool Seen[22] = {};
            for (unsigned Random = 0; Random < 64; ++Random) Seen[Classic_Mid_Choke_Cap(100.f, .01f, Minimum, Maximum, Random)] = true;
            const int Max_Mid = Maximum;
            int Low = Max_Mid, High = Max_Mid;
            if (Max_Mid > 7)
            {
                High = (std::min)(Max_Mid, (std::max)(Minimum, 7));
                Low = (std::min)(High, (std::max)(Minimum, 4));
            }
            for (int Value = 0; Value <= 21; ++Value)
                QA_CHECK(Seen[Value] == (Value >= Low && Value <= High), "Mid cap window min %d max %d: value %d reachable=%d, expected [%d, %d]", Minimum, Maximum, Value, Seen[Value], Low, High);
        }

    // Fast movement keeps the full ceiling in the mid cap (reachable distance over 64 units)
    QA_CHECK(Classic_Mid_Choke_Cap(700.f, .01f, 2, 14, 3u) == 14, "fast movement should keep Maximum");
    QA_CHECK(Classic_Mid_Choke_Cap(0.f, .01f, 2, 14, 3u) >= 4 && Classic_Mid_Choke_Cap(0.f, .01f, 2, 14, 3u) <= 7, "standing should be short");

    // Latency cap
    qa::Rng R(0x1a7e);
    int Nasty_Count = 0;
    const float* Nasty = qa::Nasty_Floats(Nasty_Count);
    for (int Iter = 0; Iter < 400000; ++Iter)
    {
        const int Minimum = R.Int(-3, 25), Maximum = R.Int(-3, 25);
        const float Speed = R.Coin(.1f) ? Nasty[R.Int(0, Nasty_Count - 1)] : Speed_Pick(R);
        const float Interval = R.Coin(.8f) ? .01f : Intervals[R.Int(0, 16)];
        const float Outgoing = R.Coin(.15f) ? qa::Quiet_Nan() : R.Range(-.01f, .4f);
        const float Incoming = R.Coin(.15f) ? qa::Infinity() : R.Range(-.01f, .4f);
        const float Jitter = R.Coin(.1f) ? -1.f : R.Range(0.f, .2f);
        const int Max_Mid = std::clamp(Maximum, 0, 21);
        const int Min_Mid = std::clamp(Minimum, 0, Max_Mid);
        const int Result = Classic_Latency_Choke_Cap(Speed, Interval, Minimum, Maximum, Outgoing, Incoming, Jitter, R.U32());
        QA_CHECK(Result >= Min_Mid && Result <= Max_Mid, "Classic_Latency_Choke_Cap(speed %g int %g min %d max %d out %g in %g jit %g) = %d outside [%d, %d]",
            Speed, Interval, Minimum, Maximum, Outgoing, Incoming, Jitter, Result, Min_Mid, Max_Mid);
    }

    // Defense_Packet_Controller::Choose
    for (int Configured = -3; Configured <= 25; ++Configured)
        for (int Minimum = -3; Minimum <= 25; ++Minimum)
            for (float Interval : Intervals)
                for (float Speed : Speeds)
                    for (bool Pressure : { false, true })
                        for (unsigned Random : Randoms)
                        {
                            const int High = std::clamp(Configured, 1, 21);
                            const int Low = std::clamp(Minimum, 1, High);
                            const int Value = Defense_Packet_Controller::Choose(Configured, Minimum, Speed, Interval, Pressure, Random);
                            QA_CHECK(Value >= Low && Value <= High, "Defense_Packet_Controller::Choose(cfg %d min %d speed %g int %g press %d rnd %u) = %d outside [%d, %d]",
                                Configured, Minimum, Speed, Interval, Pressure, Random, Value, Low, High);
                        }

    // Boost_Combat_Policy::Choke_Target and the exposure limiter that post-processes it in Fakelag_Decide
    for (int Configured = -3; Configured <= 25; ++Configured)
        for (int Jitter = -2; Jitter <= 5; ++Jitter)
            for (int Break_Max : { -3, 1, 4, 7, 14, 21, 30 })
                for (float Interval : Intervals)
                    for (float Speed : Speeds)
                    {
                        const int Conf = std::clamp(Configured, 1, 21);
                        const int Target = Boost_Combat_Policy::Choke_Target(Speed, Interval, Configured, Jitter, Break_Max);
                        QA_CHECK(Target >= 1 && Target <= Conf, "Choke_Target(speed %g int %g cfg %d jit %d brk %d) = %d outside [1, %d]", Speed, Interval, Configured, Jitter, Break_Max, Target, Conf);
                        for (bool Pressure : { false, true })
                            for (bool Duck : { false, true })
                                for (float Latency : { 0.f, .05f, .2f })
                                    for (unsigned Draw : { 0u, 1u, 2u, 3u })
                                    {
                                        const int Limited = Defense_Exposure_Limit(Target, Configured, Speed, Latency, Pressure, Duck, true, Draw);
                                        QA_CHECK(Limited >= 1 && Limited <= Conf, "Defense_Exposure_Limit(%d, cfg %d, speed %g, press %d draw %u) = %d outside [1, %d]", Target, Configured, Speed, Pressure, Draw, Limited, Conf);
                                    }
                    }
}

// Whole-group property: the group length a Mid/Adaptive cap hands to Classic_Choke_Decide never exceeds that cap,
// never undercuts Minimum, over random speeds / mins / maxes (this is what Fakelag_Decide does with Classic_Group_Cap)
static void Capped_Groups(std::uint64_t Seed)
{
    qa::Rng R(Seed);
    for (int Iter = 0; Iter < 150000; ++Iter)
    {
        const int Config_Max = R.Int(1, 21);
        const int Minimum = R.Int(0, Config_Max);
        const float Speed = Speed_Pick(R);
        const float Interval = R.Coin(.8f) ? .01f : (R.Coin(.5f) ? .015f : .0066f);
        const int Cap = R.Coin(.5f)
            ? Classic_Mid_Choke_Cap(Speed, Interval, Minimum, Config_Max, R.U32())
            : Classic_Adaptive_Group_Cap(Speed, Interval, Minimum, Config_Max, R.Int(1, 21), R.U32());
        QA_CHECK(Cap <= Config_Max && Cap >= (std::min)(Minimum, Config_Max) , "cap %d outside [%d, %d]", Cap, Minimum, Config_Max);
        float Origin[3] = { 0.f, 0.f, 0.f }, Networked[3] = { 0.f, 0.f, 0.f };
        int Extra = R.Int(0, 3);
        for (int Choked = 0; Choked <= Cap + 1; ++Choked)
        {
            float Previous[3] = { Origin[0], Origin[1], Origin[2] };
            Origin[0] += Speed * Interval;
            const Classic_Choke_Result Result = Classic_Choke_Decide(Choked, Minimum, Cap, Previous, Origin, Networked, &Extra, Margin_Pick(R));
            if (Result.Send)
            {
                QA_CHECK(Choked >= Minimum && Choked <= Cap, "capped group %d outside [%d, %d]", Choked, Minimum, Cap);
                break;
            }
            QA_CHECK(Choked < Cap, "capped group still choking at the cap");
        }
    }
}

int main()
{
    qa::Guard_Self_Test();
    Group_Fuzz(0xC0FFEEull, 300000);
    Group_Fuzz(0xBADC0DEull, 300000);
    Hostile_Origins(0x5eedull, 200000);
    Cap_Grids();
    Capped_Groups(0xCA9ull);
    std::printf("  predicted-send samples %d | mismatch without Extra_Left %d | with Extra_Left: at Minimum branch %d, main branch %d\n",
        Predicted_Samples, Predicted_Mismatch_No_Extra, Predicted_Mismatch_Extra_Min_Branch, Predicted_Mismatch_Extra_Main);
    QA_EXPECT_NO_CROSSED_CLAMPS();
    QA_FINISH("qa_aa_choke_fuzz");
}
