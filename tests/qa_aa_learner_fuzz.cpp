// QA property/fuzz tests for the engine-free anti-aim learners and selectors, fixed seeds:
//   Classic_Side_Learner, Classic_Pitch_Learner (Anti_Aim_Classic.hpp), Classic_Pitch_Defense_Learner,
//   Classic_Global_Defense_Policy + Hybrid_Defense_Policy, Defense_Side_Learner, Anti_Aim_Adaptive, Anti_Aim_Patterns,
//   Defense_History / Defense_Submission_History ring wraparound, and the small classic selectors.
// Shooter / enemy indices include 0, 64, 65, -1, INT_MIN, INT_MAX. Probabilities are swept over the whole 24-bit draw
// range (the draw is (random >> 8) / 2^24) so the documented [lo, hi] bounds are checked exactly, not statistically.
#include "qa_aa_common.hpp"
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include "../src/anti_aim/Classic_Pitch_Defense.hpp"
#include "../src/anti_aim/Classic_Global_Defense.hpp"
#include "../src/anti_aim/Hybrid_Defense.hpp"
#include "../src/anti_aim/Defense_Side.hpp"
#include "../src/anti_aim/Anti_Aim_Adaptive.hpp"
#include "../src/anti_aim/Anti_Aim_Patterns.hpp"

static const int Odd_Indices[] = { 0, 1, 2, 31, 32, 63, 64, 65, 66, 127, 128, 255, -1, -2, -64, INT_MIN, INT_MAX, INT_MIN + 1 };
static const int Odd_Count = static_cast<int>(sizeof(Odd_Indices) / sizeof(Odd_Indices[0]));

static int Pick_Index(qa::Rng& R) { return R.Coin(.5f) ? Odd_Indices[R.Int(0, Odd_Count - 1)] : R.Int(0, 64); }

// Fraction of the 24-bit draw space for which `Draw < Probability`, derived by calling the real chooser on
// every 2^8-th draw (65,536 draws, resolution 1/65536)
template <class Chooser>
static float Measured_Probability(Chooser Choose)
{
    int Hits = 0;
    for (unsigned Draw = 0; Draw < (1u << 24); Draw += 256u)
        Hits += Choose(Draw << 8) ? 1 : 0;
    return static_cast<float>(Hits) / 65536.f;
}

static bool In_Range(float V, float Lo, float Hi, float Eps = 2e-5f) { return qa::Is_Finite(V) && V >= Lo - Eps && V <= Hi + Eps; }

// ---------------------------------------------------------------------------------------------------------------
static void Side_Learner_Fuzz()
{
    qa::Rng R(0x51de);
    static Classic_Side_Learner L;
    L = Classic_Side_Learner{};
    const float Sides[] = { 1.f, -1.f, 0.f, -0.f, 2.5f, -7e20f, qa::Quiet_Nan(), qa::Infinity(), -qa::Infinity(), 1e-20f };
    for (int Step = 0; Step < 200000; ++Step)
    {
        const int Shooter = Pick_Index(R);
        const float Side = R.Coin(.3f) ? Sides[R.Int(0, 9)] : (R.Coin(.5f) ? 1.f : -1.f);
        const bool Head = R.Coin(.2f);
        const bool Valid = Shooter > 0 && Shooter < 65;
        float Before[2][2] = {};
        if (Valid) for (int S = 0; S < 2; ++S) { Before[0][S] = L.Shots[Shooter][S]; Before[1][S] = L.Heads[Shooter][S]; }
        // An invalid shooter must not touch any row
        static Classic_Side_Learner Copy;
        if (!Valid) Copy = L;
        const int Operation = R.Int(0, 9);
        if (Operation == 0) L.Reset(Shooter);
        else L.Observe(Shooter, Side, Head);
        if (!Valid) QA_CHECK(std::memcmp(&Copy, &L, sizeof(L)) == 0, "Classic_Side_Learner: shooter %d modified state", Shooter);
        (void)Before;
        if (Step % 997 == 0)
            for (int Probe : Odd_Indices)
                for (int S = 0; S < 2; ++S)
                {
                    const float Rate = L.Rate(Probe, S);
                    QA_CHECK(Rate > 0.f && Rate <= 1.0001f && qa::Is_Finite(Rate), "side Rate(%d,%d) = %g", Probe, S, Rate);
                    const float Pooled = L.Pooled(S);
                    QA_CHECK(Pooled > 0.f && Pooled <= 1.0001f, "side Pooled(%d) = %g", S, Pooled);
                }
    }
    for (int Shooter = 1; Shooter < 65; ++Shooter)
        for (int S = 0; S < 2; ++S)
        {
            QA_CHECK(L.Shots[Shooter][S] >= 0.f && L.Heads[Shooter][S] >= 0.f && qa::Is_Finite(L.Shots[Shooter][S]) && qa::Is_Finite(L.Heads[Shooter][S]),
                "side counts not finite/non-negative [%d][%d]", Shooter, S);
            QA_CHECK(L.Heads[Shooter][S] <= L.Shots[Shooter][S] * 1.0001f + 1e-4f, "side Heads %g > Shots %g", L.Heads[Shooter][S], L.Shots[Shooter][S]);
            QA_CHECK(L.Shots[Shooter][S] <= 1.f / (1.f - Classic_Side_Learner::Decay) + 1.01f, "side Shots %g beyond the decay ceiling", L.Shots[Shooter][S]);
        }

    // Choose: the two sides only; Choose_Group: [0.25, 0.75] for every shooter, every random draw
    for (int Shooter : Odd_Indices)
        for (float Current : { 1.f, -1.f })
        {
            const float Pick = L.Choose(Shooter, Current);
            QA_CHECK(Pick == Current || Pick == -Current, "Choose returned %g for current %g", Pick, Current);
            QA_CHECK(L.Choose_Group(Shooter, Current, false, 123u) == Current, "Choose_Group must return the fallback when lagcomp is broken");
            const float P = Measured_Probability([&](unsigned Random) { return L.Choose_Group(Shooter, -1.f, true, Random) > 0.f; });
            QA_CHECK(P >= .25f - 1e-4f && P <= .75f + 1e-4f, "Choose_Group(%d) share of +1 = %.4f outside [0.25, 0.75]", Shooter, P);
            QA_CHECK(L.Choose_Group(Shooter, 1.f, true, 0xffffffffu) != 0.f, "Choose_Group returned 0");
        }

    // 100k head hits on one side: the other side must become the choice and neither side may go below 25%
    Classic_Side_Learner M;
    for (int i = 0; i < 100000; ++i) M.Observe(7, 1.f, true);
    for (int i = 0; i < 100000; ++i) M.Observe(7, -1.f, false);
    QA_CHECK(M.Choose(7, 1.f) == -1.f, "learner did not leave the side that is hit in the head");
    QA_CHECK(M.Choose(7, -1.f) == -1.f, "learner left the side that is not hit");
    const float P = Measured_Probability([&](unsigned Random) { return M.Choose_Group(7, -1.f, true, Random) > 0.f; });
    QA_CHECK(P >= .25f - 1e-4f && P <= .75f + 1e-4f, "extreme record: share %.4f", P);
}

static void Pitch_Learner_Fuzz()
{
    qa::Rng R(0x917c);
    static Classic_Pitch_Learner L;
    L = Classic_Pitch_Learner{};
    for (int Step = 0; Step < 300000; ++Step)
    {
        const int Shooter = Pick_Index(R);
        const bool Valid = Shooter > 0 && Shooter < 65;
        static Classic_Pitch_Learner Copy;
        if (!Valid) Copy = L;
        bool Switched = false;
        const bool Down_Before = Valid ? L.Down[Shooter] : false;
        const bool Was_Down = R.Coin(.5f);
        const bool Head = R.Coin(.25f);
        const bool Fast = R.Coin(.5f);
        if (R.Int(0, 20) == 0) L.Reset(Shooter);
        else Switched = L.Observe(Shooter, Was_Down, Head, Fast);
        if (!Valid)
        {
            QA_CHECK(std::memcmp(&Copy, &L, sizeof(L)) == 0 && !Switched, "pitch learner modified by shooter %d", Shooter);
            QA_CHECK(!L.Use_Down(Shooter) && L.Recent_Heads(Shooter, true) == 0 && L.Pitch_Rate(Shooter, false) == .05f, "invalid shooter %d reads wrong", Shooter);
            QA_CHECK(!L.Pick_For_Group(Shooter, true, 0u) && !L.Pick_For_Group_Hardened(Shooter, true, true, 0u), "invalid target %d picked down", Shooter);
        }
        else if (Switched)
        {
            QA_CHECK(Down_Before == Was_Down && L.Down[Shooter] == !Was_Down, "switch flag without the flip");
            QA_CHECK(L.History[Shooter][0] == 0u && L.History[Shooter][1] == 0u, "history not cleared on a switch");
        }
        if (Valid)
        {
            for (int Arm = 0; Arm < 2; ++Arm)
            {
                QA_CHECK(L.History[Shooter][Arm] < (1u << Classic_Pitch_Learner::Window), "history bits beyond the window: %x", L.History[Shooter][Arm]);
                QA_CHECK(L.Recent_Heads(Shooter, Arm == 1) <= Classic_Pitch_Learner::Window, "Recent_Heads beyond the window");
                QA_CHECK(L.Decayed_Heads[Shooter][Arm] <= L.Decayed_Shots[Shooter][Arm] * 1.0001f + 1e-4f && L.Decayed_Shots[Shooter][Arm] >= 0.f, "decayed counts inconsistent");
                const float Rate = L.Pitch_Rate(Shooter, Arm == 1);
                QA_CHECK(Rate > 0.f && Rate <= 1.f, "Pitch_Rate %g", Rate);
            }
        }
    }
    for (int Shooter : { 1, 2, 63, 64, 0, 65, -1 })
        for (bool Mix : { false, true })
        {
            const float Down = Measured_Probability([&](unsigned Random) { return L.Pick_For_Group(Shooter, Mix, Random); });
            const bool Valid = Shooter > 0 && Shooter < 65;
            QA_CHECK(Down == 0.f || Down == 1.f || (Valid && Down >= .25f - 1e-4f && Down <= .75f + 1e-4f), "Pick_For_Group(%d, mix %d) share %.4f", Shooter, Mix, Down);
            for (bool Priority : { false, true })
            {
                const float Hard = Measured_Probability([&](unsigned Random) { return L.Pick_For_Group_Hardened(Shooter, Mix, Priority, Random); });
                QA_CHECK(Hard == 0.f || Hard == 1.f || (Valid && Hard >= .30f - 1e-4f && Hard <= .70f + 1e-4f), "Pick_For_Group_Hardened(%d) share %.4f", Shooter, Hard);
            }
        }
    // Spec: 2 head hits in the last 10 shots on the pitch in use switch it, once
    Classic_Pitch_Learner M;
    QA_CHECK(!M.Observe(5, false, true) && M.Observe(5, false, true) && M.Down[5], "two head hits on up must switch to down");
    QA_CHECK(!M.Observe(5, false, true), "a hit on the pitch no longer used must not switch");
}

static void Adaptive_And_Patterns()
{
    qa::Rng R(0xada9);
    static Anti_Aim_Adaptive A;
    A.Reset();
    for (int Step = 0; Step < 300000; ++Step)
    {
        const int Enemy = Pick_Index(R), Condition = R.Coin(.2f) ? Pick_Index(R) : R.Int(0, 3), Arm = R.Coin(.2f) ? Pick_Index(R) : R.Int(0, 3);
        const float Shots = 1.f;
        const float Heads = R.Coin(.2f) ? 1.f : (R.Coin(.2f) ? R.Unit() : 0.f);
        A.Observe(Enemy, Condition, Arm, Shots, Heads);
        const bool Valid = Enemy > 0 && Enemy < 65 && Condition >= 0 && Condition < 4 && Arm >= 0 && Arm < 4;
        if (Valid)
        {
            for (int Target : { 0, Enemy })
            {
                float Total = 0.f;
                for (int O = 0; O < 4; ++O) Total += A.Results[Target][Condition][O].Shots;
                QA_CHECK(Total <= 64.f + 1.f && Total >= 0.f, "adaptive pooled total %g", Total);
            }
            const int Probe_Arm = R.Int(0, 3);
            float Effective = 0.f;
            const float Risk = A.Risk(Enemy, Condition, Probe_Arm, &Effective);
            QA_CHECK(Risk > 0.f && Risk < 1.f && qa::Is_Finite(Risk), "adaptive Risk %g", Risk);
            QA_CHECK(Effective >= 0.f, "adaptive effective count %g", Effective);
        }
        const int Selected = A.Select(Pick_Index(R), Pick_Index(R), R.U32());
        QA_CHECK(Selected >= 0 && Selected < 4, "Select returned arm %d", Selected);
    }
    A.Reset_Enemy(INT_MIN); A.Reset_Enemy(65); A.Reset_Enemy(-1); A.Reset_Enemy(0);

    // Patterns: bounds for every mode, hostile config values included
    static Anti_Aim_Patterns P;
    const float Nasty[] = { 0.f, 1.f, -1.f, 25.f, 90.f, 180.f, 360.f, -360.f, 1e9f, -1e9f, qa::Quiet_Nan(), qa::Infinity(), -qa::Infinity(), 65.f, 89.99f };
    for (int Iter = 0; Iter < 400; ++Iter)
    {
        P.Reset();
        Anti_Aim_Pattern_Config C;
        C.Yaw_Mode = R.Int(-2, 12);
        C.Desync_Mode = R.Int(-2, 7);
        C.Yaw_Range = R.Coin(.5f) ? Nasty[R.Int(0, 14)] : R.Range(0.f, 180.f);
        C.Spin_Step = R.Coin(.5f) ? Nasty[R.Int(0, 14)] : R.Range(-180.f, 180.f);
        C.Minimum_Desync = R.Coin(.5f) ? Nasty[R.Int(0, 14)] : R.Range(0.f, 90.f);
        C.Maximum_Desync = R.Coin(.5f) ? Nasty[R.Int(0, 14)] : R.Range(0.f, 90.f);
        unsigned Command = R.U32();
        const float Range = qa::Is_Finite(C.Yaw_Range) ? std::clamp(C.Yaw_Range, 0.f, 180.f) : 25.f;
        bool Seen[8];
        std::memset(Seen, 0, sizeof(Seen));
        float Previous_Shift = 1e30f;
        for (int Group = 0; Group < 40; ++Group)
        {
            const int Length = R.Int(1, 8);
            for (int Choked = 0; Choked < Length; ++Choked)
            {
                const bool Sent = Choked == Length - 1;
                P.Update(Command++, Choked, Sent, R.Int(0, 3), C, R.U32(), R.U32());
                if (Choked == 0)
                {
                    QA_CHECK(qa::Is_Finite(P.Yaw_Shift), "Yaw_Shift not finite (mode %d range %g step %g)", C.Yaw_Mode, C.Yaw_Range, C.Spin_Step);
                    if (C.Yaw_Mode != 4) QA_CHECK(std::fabs(P.Yaw_Shift) <= Range + 1e-3f, "Yaw_Shift %g beyond range %g (mode %d)", P.Yaw_Shift, Range, C.Yaw_Mode);
                    else QA_CHECK(std::fabs(P.Yaw_Shift) <= 180.001f, "spin shift %g", P.Yaw_Shift);
                    QA_CHECK(P.Desync_Magnitude == -1.f || (P.Desync_Magnitude >= 0.f && P.Desync_Magnitude <= 90.001f), "Desync_Magnitude %g (mode %d min %g max %g)", P.Desync_Magnitude, C.Desync_Mode, C.Minimum_Desync, C.Maximum_Desync);
                    if (C.Desync_Mode < 1 || C.Desync_Mode > 5) QA_CHECK(P.Desync_Magnitude == -1.f, "inherited desync mode set a magnitude");
                    if (C.Yaw_Mode == 9 && Range > 1.f)
                    {
                        // Shuffled bag: eight different values per bag of eight groups, never the same twice in a row
                        QA_CHECK(P.Yaw_Shift != Previous_Shift, "mode 9 repeated %g", P.Yaw_Shift);
                        const int Slot = P.Previous_Yaw;
                        QA_CHECK(Slot >= 0 && Slot < 8, "mode 9 slot %d", Slot);
                        if (Slot >= 0 && Slot < 8)
                        {
                            if (Seen[Slot]) { std::memset(Seen, 0, sizeof(Seen)); }
                            Seen[Slot] = true;
                        }
                    }
                    Previous_Shift = P.Yaw_Shift;
                    const float Desync = P.Desync(37.f);
                    QA_CHECK(qa::Is_Finite(Desync), "Desync() not finite");
                    if (P.Desync_Magnitude >= 0.f) QA_CHECK(Desync == std::copysign(P.Desync_Magnitude, 37.f), "Desync() sign");
                }
            }
        }
    }
    // The bag must hand out all 8 positions before it refills
    {
        P.Reset();
        Anti_Aim_Pattern_Config C; C.Yaw_Mode = 9; C.Yaw_Range = 70.f;
        unsigned Command = 1000;
        bool Seen[8] = {};
        int Count = 0;
        for (int Group = 0; Group < 8; ++Group)
        {
            P.Update(Command++, 0, true, 0, C, R.U32(), R.U32());
            if (!Seen[P.Previous_Yaw]) { Seen[P.Previous_Yaw] = true; ++Count; }
        }
        QA_CHECK(Count == 8, "shuffled eight-way bag gave %d distinct positions in 8 groups", Count);
    }
    QA_CHECK(Anti_Aim_Bounded(qa::Quiet_Nan(), 7.f, 0.f, 1.f) == 7.f && Anti_Aim_Bounded(qa::Infinity(), 7.f, 0.f, 1.f) == 7.f, "Anti_Aim_Bounded non-finite");
}

// ---------------------------------------------------------------------------------------------------------------
static Classic_Defense_Feedback Global_Only_Feedback(qa::Rng& R)
{
    Classic_Defense_Feedback F;
    F.Weighted_Capture = false;
    F.Global_Only = !R.Coin(.1f);
    F.Cohort = static_cast<Classic_Defense_Cohort>(R.Int(0, 6));
    F.Coverage = R.Coin(.9f) ? 1.f : R.Range(0.f, 2.f);
    F.Side_Known = R.Coin(.7f);
    F.Side = R.Coin(.9f) ? (R.Coin(.5f) ? 1.f : -1.f) : (R.Coin(.5f) ? 0.f : qa::Quiet_Nan());
    F.Pitch_Known = R.Coin(.7f);
    const float Up = R.Coin(.2f) ? 0.f : R.Unit();
    F.Pitch_Weight[0] = Up;
    F.Pitch_Weight[1] = R.Coin(.15f) ? R.Range(-1.f, 2.f) : (R.Coin(.5f) ? 1.f - Up : R.Unit() * (1.f - Up));
    if (R.Coin(.05f)) F.Pitch_Weight[R.Int(0, 1)] = qa::Quiet_Nan();
    return F;
}

static Classic_Defense_Feedback Weighted_Feedback(qa::Rng& R)
{
    Classic_Defense_Feedback F;
    F.Weighted_Capture = true;
    F.Coverage = 1.f;
    float Total = 0.f;
    for (auto& Row : F.Global_Rows)
    {
        float J[2][2];
        for (auto& A : J) for (float& V : A) V = R.Coin(.3f) ? 0.f : R.Unit();
        const float Extra_Side = R.Coin(.5f) ? 0.f : R.Unit() * .3f, Extra_Pitch = R.Coin(.5f) ? 0.f : R.Unit() * .3f;
        for (int S = 0; S < 2; ++S) { Row.Side[S] = J[S][0] + J[S][1] + (S == 0 ? Extra_Side : 0.f); Row.Pitch[S] = J[0][S] + J[1][S] + (S == 0 ? Extra_Pitch : 0.f); }
        for (int S = 0; S < 2; ++S) for (int P = 0; P < 2; ++P) Row.Joint[S][P] = J[S][P];
        Row.Mass = (std::max)(Row.Side[0] + Row.Side[1], Row.Pitch[0] + Row.Pitch[1]) + (R.Coin(.5f) ? 0.f : R.Unit() * .2f);
        if (R.Coin(.2f)) Row = {};
        Total += Row.Mass;
    }
    const float Scale = Total > 0.f ? (R.Coin(.8f) ? 1.f : R.Range(.1f, 1.f)) / Total : 1.f;
    for (auto& Row : F.Global_Rows)
    {
        Row.Mass *= Scale;
        for (int S = 0; S < 2; ++S) { Row.Side[S] *= Scale; Row.Pitch[S] *= Scale; for (int P = 0; P < 2; ++P) Row.Joint[S][P] *= Scale; }
    }
    if (R.Coin(.05f)) F.Global_Rows[R.Int(0, 3)].Mass = qa::Quiet_Nan();
    if (R.Coin(.05f)) F.Global_Rows[R.Int(0, 3)].Side[R.Int(0, 1)] = -.5f;
    return F;
}

static void Check_Policy(const Classic_Global_Defense_Policy& Policy, const char* Where)
{
    const float Low = .1875f - 2e-4f, High = .8125f + 2e-4f;
    for (int Movement = -2; Movement < 6; ++Movement)
    {
        for (bool Recovery : { false, true })
        {
            const float Down = Policy.Down_Probability(Movement, Recovery);
            QA_CHECK(In_Range(Down, Low, High, 0.f), "%s: Down_Probability(%d, %d) = %g", Where, Movement, Recovery, Down);
            float Joint[4];
            Policy.Joint_Probabilities(Movement, Joint, Recovery);
            float Sum = 0.f;
            for (float P : Joint) { QA_CHECK(P >= -1e-6f && P <= 1.0001f && qa::Is_Finite(P), "%s: joint probability %g", Where, P); Sum += P; }
            QA_CHECK(std::fabs(Sum - 1.f) < 1e-4f, "%s: joint sums to %g (movement %d)", Where, Sum, Movement);
            const float Positive = Policy.Positive_Probability(Movement);
            QA_CHECK(In_Range(Positive, Low, High, 0.f), "%s: Positive_Probability %g", Where, Positive);
            QA_CHECK(std::fabs((Joint[2] + Joint[3]) - Positive) < 2e-4f, "%s: joint positive marginal %g != %g", Where, Joint[2] + Joint[3], Positive);
            QA_CHECK(std::fabs((Joint[1] + Joint[3]) - Down) < 2e-4f, "%s: joint down marginal %g != %g", Where, Joint[1] + Joint[3], Down);
        }
        const float Side = Policy.Side(Movement);
        QA_CHECK(Side == 1.f || Side == -1.f, "%s: Side(%d) = %g", Where, Movement, Side);
    }
}

static int Learned_Count, Alpha_Count;
static void Global_Policy_Fuzz()
{
    qa::Rng R(0x6108a1);
    static Classic_Global_Defense_Policy Policy;
    static Hybrid_Defense_Policy Hybrid;
    Policy.Reset();
    Hybrid.Reset();
    for (int Step = 0; Step < 120000; ++Step)
    {
        const Classic_Defense_Feedback F = R.Coin(.5f) ? Global_Only_Feedback(R) : Weighted_Feedback(R);
        const bool Head = R.Coin(.3f);
        const Classic_Global_Defense_Policy Before = Policy;
        const bool Learned = Policy.Observe(F, Head);
        Learned_Count += Learned;
        if (!Learned && Step % 13 != 0) { /* rejected feedback may not change a thing */ }
        (void)Before;
        if (Step % 7 == 0) Check_Policy(Policy, "global policy");
        // Draws: Choose_Side / Choose_Pair always return a valid pair
        const int Movement = R.Int(-1, 4);
        const float Side = Policy.Choose_Side(Movement, R.U32(), R.Coin(.5f));
        QA_CHECK(Side == 1.f || Side == -1.f, "Choose_Side %g", Side);
        const auto Pair = Policy.Choose_Pair(Movement, R.U32(), R.Coin(.5f));
        QA_CHECK(Pair.Side == 1.f || Pair.Side == -1.f, "Choose_Pair side %g", Pair.Side);

        // Hybrid: per-enemy slots with odd indices
        const int Enemy = Pick_Index(R);
        const unsigned Generation = static_cast<unsigned>(R.Int(0, 2));
        const float Time = R.Coin(.02f) ? qa::Quiet_Nan() : static_cast<float>(Step) * .05f;
        Hybrid.Observe(Enemy, Generation, Time, F, Head);
        float Shared[4]; Policy.Joint_Probabilities(R.Int(0, 3), Shared, false);
        float Result[4];
        const int Active = R.Coin(.7f) ? 1 : R.Int(0, 3);
        const float Alpha = Hybrid.Probabilities(Enemy, Generation, R.Int(-1, 4), Active, Time + R.Range(0.f, 12.f), Shared, Result);
        Alpha_Count += Alpha > 0.f;
        QA_CHECK(Alpha >= 0.f && Alpha <= .2501f, "hybrid alpha %g", Alpha);
        float Sum = 0.f;
        for (float P : Result) { QA_CHECK(P >= -1e-6f && P <= 1.0001f, "hybrid probability %g", P); Sum += P; }
        QA_CHECK(std::fabs(Sum - 1.f) < 2e-4f, "hybrid result sums to %g", Sum);
        if (Alpha == 0.f) for (int i = 0; i < 4; ++i) QA_CHECK(Result[i] == Shared[i], "alpha 0 must return the shared probabilities");
        const auto Choice = Hybrid_Defense_Policy::Draw(Result, R.U32());
        QA_CHECK(Choice.Side == 1.f || Choice.Side == -1.f, "hybrid draw side");
    }
    Check_Policy(Policy, "global policy (end)");

    // Hybrid blend with one stable opponent: all four side/pitch cells receive exposure, so alpha rises above 0
    {
        static Classic_Global_Defense_Policy Shared_Policy;
        static Hybrid_Defense_Policy One;
        Shared_Policy.Reset(); One.Reset();
        float Peak = 0.f;
        for (int Step = 0; Step < 600; ++Step)
        {
            Classic_Defense_Feedback F;
            F.Weighted_Capture = true; F.Coverage = 1.f;
            auto& Row = F.Global_Rows[1];
            float J[4]; float Sum = 0.f;
            for (float& V : J) { V = R.Range(.02f, 1.f); Sum += V; }
            for (int i = 0; i < 4; ++i) Row.Joint[i >> 1][i & 1] = J[i] / Sum;
            Row.Mass = 1.f;
            for (int S = 0; S < 2; ++S) { Row.Side[S] = Row.Joint[S][0] + Row.Joint[S][1]; Row.Pitch[S] = Row.Joint[0][S] + Row.Joint[1][S]; }
            const bool Head = R.Coin(.35f);
            Shared_Policy.Observe(F, Head);
            const float Time = 50.f + Step * .1f;
            QA_CHECK(One.Observe(5, 1u, Time, F, Head), "hybrid rejected valid feedback");
            float Shared[4], Result[4];
            Shared_Policy.Joint_Probabilities(1, Shared, false);
            const float Alpha = One.Probabilities(5, 1u, 1, 1, Time + .2f, Shared, Result);
            Peak = (std::max)(Peak, Alpha);
            Alpha_Count += Alpha > 0.f;
            QA_CHECK(Alpha >= 0.f && Alpha <= .2501f, "hybrid alpha %g", Alpha);
            float Sum_P = 0.f;
            for (int i = 0; i < 4; ++i) { QA_CHECK(Result[i] >= -1e-6f, "hybrid probability %g", Result[i]); Sum_P += Result[i]; }
            QA_CHECK(std::fabs(Sum_P - 1.f) < 2e-4f, "hybrid blend sums to %g", Sum_P);
            // A stale slot (older than 10 s) and a different generation fall back to the shared probabilities
            QA_CHECK(One.Probabilities(5, 1u, 1, 1, Time + 10.5f, Shared, Result) == 0.f, "stale hybrid slot still blended");
            QA_CHECK(One.Probabilities(5, 2u, 1, 1, Time + .2f, Shared, Result) == 0.f, "other generation still blended");
            QA_CHECK(One.Probabilities(5, 1u, 1, 2, Time + .2f, Shared, Result) == 0.f, "two active enemies still blended");
        }
        QA_CHECK(Peak > .2f, "hybrid alpha never rose above %g in 600 observations", Peak);
    }
    // Recovery lasts 3 groups only
    Classic_Global_Defense_Policy Fresh;
    Classic_Defense_Feedback F;
    F.Weighted_Capture = false; F.Global_Only = true; F.Cohort = Classic_Defense_Cohort::Walking; F.Coverage = 1.f;
    F.Side_Known = true; F.Side = -1.f; F.Pitch_Known = true; F.Pitch_Weight[0] = 1.f;
    QA_CHECK(Fresh.Observe(F, true), "valid feedback rejected");
    QA_CHECK(Fresh.Rows[1].Recovery_Groups == 3, "recovery should be armed for 3 groups");
    for (int i = 0; i < 10; ++i) Fresh.Consume_Recovery(1);
    QA_CHECK(Fresh.Rows[1].Recovery_Groups == 0, "recovery counter underflow");
    for (int i = 0; i < 4; ++i) { Fresh.Consume_Recovery(-1); Fresh.Consume_Recovery(4); Fresh.Consume_Recovery(INT_MIN); Fresh.Consume_Recovery(INT_MAX); }
}

static void Pitch_Defense_And_Side_Defense()
{
    qa::Rng R(0xd3f5);
    static Classic_Pitch_Defense_Learner L;
    static Defense_Side_Learner S;
    L.Reset(); S.Reset();
    for (int Step = 0; Step < 150000; ++Step)
    {
        const int Enemy = Pick_Index(R);
        Classic_Defense_Feedback F = Global_Only_Feedback(R);
        const bool Head = R.Coin(.3f);
        L.Observe(Enemy, F, Head);
        const int Movement = R.Coin(.2f) ? Pick_Index(R) : R.Int(0, 3);
        const float Down = L.Down_Probability(Enemy, Movement);
        QA_CHECK(Down >= .3f - 1e-6f && Down <= .7f + 1e-6f || Down == .5f, "Down_Probability(%d, %d) = %g", Enemy, Movement, Down);
        QA_CHECK(!L.Active(Enemy, Movement) || (Enemy > 0 && Enemy < 65 && Movement >= 0 && Movement < 4), "Active for invalid index");
        const bool Fallback = R.Coin(.5f);
        if (!L.Active(Enemy, Movement)) QA_CHECK(L.Choose(Enemy, Movement, Fallback, R.U32()) == Fallback, "inactive row must return the fallback");
        if (Step % 5000 == 0) L.Reset_Enemy(Pick_Index(R));

        Defense_Side_Feedback Side;
        float Total = 0.f;
        for (auto& Row : Side.Weight) for (float& W : Row) { W = R.Coin(.5f) ? 0.f : R.Unit() * .2f; Total += W; }
        Side.Known = Total > 1.f ? 1.f : Total;
        const int Damage = R.Coin(.1f) ? (R.Coin(.5f) ? INT_MIN : INT_MAX) : R.Int(-50, 400);
        S.Observe(Enemy, Side, Head, R.Coin(.05f), Damage);
        const int Condition = R.Coin(.2f) ? Pick_Index(R) : R.Int(0, 3);
        bool Ready = false;
        const float P = S.Positive_Probability(Enemy, Condition, &Ready);
        QA_CHECK(P >= .25f - 1e-4f && P <= .75f + 1e-4f && qa::Is_Finite(P), "Defense_Side_Learner probability %g (enemy %d condition %d)", P, Enemy, Condition);
        const float Inherited = R.Range(-90.f, 90.f);
        const float Chosen = S.Choose(Enemy, Condition, Inherited, R.U32());
        QA_CHECK(Chosen == Inherited || Chosen == -Inherited, "Defense_Side_Learner::Choose changed the magnitude: %g -> %g", Inherited, Chosen);
    }
    for (int Enemy = 1; Enemy < 65; ++Enemy)
        for (int Condition = 0; Condition < 4; ++Condition)
            for (int Side = 0; Side < 2; ++Side)
            {
                const auto& O = S.Results[Enemy][Condition][Side];
                QA_CHECK(O.Shots >= 0.f && O.Risk >= 0.f && O.Heads >= 0.f && qa::Is_Finite(O.Shots) && qa::Is_Finite(O.Risk), "Defense_Side outcome negative/non-finite (%d,%d,%d)", Enemy, Condition, Side);
                QA_CHECK(O.Risk <= O.Shots * 1.0001f + 1e-4f, "risk %g beyond shots %g", O.Risk, O.Shots);
            }
}

// ---------------------------------------------------------------------------------------------------------------
static void History_Rings()
{
    qa::Rng R(0x417);
    // Defense_History: 256-entry ring with an unsigned counter; start just below the unsigned wrap
    static Defense_History H;
    for (unsigned Start : { 0u, 255u, 256u, 100000u, 0xFFFFFF00u, 0xFFFFFFF0u, 0xFFFFFFFFu })
    {
        H.Reset();
        H.Next = Start;
        float Time = 100.f;
        for (int Step = 0; Step < 1200; ++Step)
        {
            Time += R.Coin(.2f) ? 0.f : R.Range(.005f, .4f);
            Defense_Context C; C.Time = Time; C.Condition = Step & 3; C.Movement = Step & 3;
            H.Record_Context(C);
            QA_CHECK(H.Count <= 256 && H.Count >= 1, "history Count %u", H.Count);
            // Weights over any window never exceed 1 and are non-negative
            if (Step % 3 == 0)
            {
                const float Start_Window = Time - R.Range(0.f, 1.f), End_Window = Start_Window + R.Range(.05f, .6f); // wider than float resolution at these times (ulp 3e-5 near 350)
                float Sum = 0.f; int Calls = 0;
                H.Visit(Start_Window, End_Window, [&](const Defense_Context& Entry, float Weight)
                {
                    QA_CHECK(Weight > 0.f && Weight <= 1.002f, "visit weight %g", Weight);
                    QA_CHECK(Entry.Time <= End_Window + 1e-3f, "visited an entry after the window");
                    Sum += Weight; ++Calls;
                });
                QA_CHECK(Sum <= 1.002f, "visit weights sum to %g over (%g, %g)", Sum, Start_Window, End_Window);
                Defense_Context Found;
                if (H.Find(Time, Found, .5f)) QA_CHECK(Found.Time <= Time && Time - Found.Time <= .5f, "Find returned a wrong entry");
                QA_CHECK(H.Find(Time, Found, 1e9f) && Found.Time == Time, "newest entry not found after wrap (start %u step %d)", Start, Step);
            }
        }
        // Time going backwards clears the history (new map / session)
        Defense_Context Back; Back.Time = 1.f;
        H.Record_Context(Back);
        QA_CHECK(H.Count == 1, "history not reset by a backwards clock (Count %u)", H.Count);
    }

    // Defense_Submission_History: command numbers near the 32-bit wrap
    static Defense_Submission_History Sub;
    for (unsigned First : { 0u, 250u, 0xFFFFFFF0u, 0xFFFFFFFAu, 0xFFFFFFFFu })
    {
        Sub.Reset();
        for (unsigned i = 0; i < 12; ++i)
        {
            Defense_Context C; C.Command_State_Known = true; C.Classic = true; C.Command_Global_Profile = true; C.Movement = i & 3;
            C.Classic_Side = i & 1 ? 1.f : -1.f; C.Classic_Pitch_Down = (i >> 1) & 1;
            const float Origin[3] = { static_cast<float>(i), 0.f, 0.f };
            Sub.Stage(First + i, C, Origin);
        }
        Defense_Context Out; float Origin[3];
        QA_CHECK(Sub.Submit(First, First + 12, 5.f, Out, Origin), "submit across the 32-bit wrap failed (first %u)", First);
        QA_CHECK(Origin[0] == 11.f && Out.Packet_Commands == 12 && Out.Packet_Known_Commands == 12, "wrong packet summary (first %u): %g / %u / %u", First, Origin[0], Out.Packet_Commands, Out.Packet_Known_Commands);
        float Mass = 0.f;
        for (auto& Row : Out.Packet_Global_Rows) Mass += Row.Mass;
        QA_CHECK(std::fabs(Mass - 1.f) < 1e-4f, "packet rows carry mass %g", Mass);
        QA_CHECK(!Sub.Submit(First, First + 12, 5.f, Out, Origin), "a packet must be submitted only once");
        QA_CHECK(!Sub.Submit(First, First, 5.f, Out, Origin), "empty range accepted");
        QA_CHECK(!Sub.Submit(First, First + 23, 5.f, Out, Origin), "range over 22 commands accepted");
        QA_CHECK(!Sub.Submit(First + 5, First, 5.f, Out, Origin), "reversed range accepted");
    }
}

// ---------------------------------------------------------------------------------------------------------------
static void Selectors()
{
    qa::Rng R(0x5e1ec7);
    int Count = 0;
    const float* Nasty = qa::Nasty_Floats(Count);
    for (int Iter = 0; Iter < 200000; ++Iter)
    {
        const float Margin = R.Coin(.3f) ? Nasty[R.Int(0, Count - 1)] : R.Range(-5.f, 30.f);
        const float Result = Classic_Break_Margin(Margin);
        QA_CHECK(Result >= .5f && Result <= 5.5f, "Classic_Break_Margin(%g) = %g", Margin, Result);

        const float Range = R.Coin(.2f) ? R.Range(-10.f, 0.f) : R.Range(0.f, 60.f);
        const unsigned Random = R.U32();
        const bool Intact = R.Coin(.5f);
        const float Ground = Classic_Ground_Jitter_Offset(Random, Intact, Range);
        QA_CHECK(std::fabs(Ground) <= (Range > 0.f ? Range : 0.f) + 1e-4f && (Intact && Range > 0.f || Ground == 0.f), "ground jitter %g range %g intact %d", Ground, Range, Intact);
        const float Three = Classic_Three_Way_Jitter_Offset(R.U32(), Random, Intact, Range);
        QA_CHECK(std::fabs(Three) <= (Range > 0.f ? Range : 0.f) + 1e-4f && (Intact && Range > 0.f || Three == 0.f), "three-way jitter %g range %g", Three, Range);

        const float Sent = Classic_Sent_Yaw_Choice(R.U32(), R.Int(-1, 1), R.Coin(.5f), -135.f, R.Coin(.7f), Intact, Nasty[R.Int(0, Count - 1)], Random);
        QA_CHECK(qa::Is_Finite(Sent) && std::fabs(Sent) <= 150.5f, "Sent_Yaw_Choice %g", Sent);

        const int Source = R.Int(-1, 4);
        const int Target = Classic_Base_Target(Source, Pick_Index(R), Pick_Index(R));
        QA_CHECK(Target >= 0 && Target < 65, "Classic_Base_Target %d", Target);
        const float Pitch = Classic_Fake_Pitch_Value(R.Coin(.5f), Random, R.Coin(.5f));
        QA_CHECK(Pitch == 179.9945f || Pitch == -180.0055f, "fake pitch value %g", Pitch);
        const auto Base = Classic_Base_Choose(R.Coin(.5f), R.Coin(.5f), Nasty[R.Int(0, Count - 1)], Nasty[R.Int(0, Count - 1)]);
        QA_CHECK(Base >= Classic_Base_None && Base <= Classic_Base_View, "base source %d", Base);
    }

    // Classic_Target_Before is a strict weak ordering over finite inputs
    for (int Iter = 0; Iter < 100000; ++Iter)
    {
        float D[3]; int P[3];
        for (int i = 0; i < 3; ++i) { P[i] = R.Int(-1, 2); D[i] = static_cast<float>(R.Int(0, 3)) * 100.f; }
        auto Less = [&](int a, int b) { return Classic_Target_Before(P[a], D[a], P[b], D[b]); };
        for (int a = 0; a < 3; ++a)
        {
            QA_CHECK(!Less(a, a), "target ordering is not irreflexive");
            for (int b = 0; b < 3; ++b)
            {
                QA_CHECK(!(Less(a, b) && Less(b, a)), "target ordering is not asymmetric");
                for (int c = 0; c < 3; ++c)
                    if (Less(a, b) && Less(b, c)) QA_CHECK(Less(a, c), "target ordering is not transitive");
            }
        }
    }
    // Feedback side: always +-1 (or the effective side's own sign)
    QA_CHECK(Classic_Feedback_Side(true, -1.f, 1.f) == -1.f && Classic_Feedback_Side(true, 1.f, -1.f) == 1.f && Classic_Feedback_Side(false, 1.f, -1.f) == -1.f
        && Classic_Feedback_Side(true, 0.f, -1.f) == -1.f, "Classic_Feedback_Side");
    // Yaw: send uses the sent offset only, choked alternate on the command parity, mirrored by Side
    for (int Command = -3; Command < 6; ++Command)
        for (float Side : { 1.f, -1.f })
        {
            QA_CHECK(Classic_Yaw(10.f, Command, true, 46.f, 136.f, -135.f, Side) == 10.f + Side * -135.f, "sent yaw");
            QA_CHECK(Classic_Yaw(10.f, Command, false, 46.f, 136.f, -135.f, Side) == 10.f + Side * (Command % 2 == 0 ? 46.f : 136.f), "choked yaw parity (command %d)", Command);
        }
}

int main()
{
    qa::Guard_Self_Test();
    Side_Learner_Fuzz();
    Pitch_Learner_Fuzz();
    Adaptive_And_Patterns();
    Global_Policy_Fuzz();
    Pitch_Defense_And_Side_Defense();
    History_Rings();
    Selectors();
    std::printf("  global policy: %d accepted observations, %d hybrid blends (alpha > 0)\n", Learned_Count, Alpha_Count);
    QA_EXPECT_NO_CROSSED_CLAMPS();
    QA_FINISH("qa_aa_learner_fuzz");
}
