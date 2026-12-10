// QA property/fuzz test: src/aim/Boost_Combat_Policy.hpp (resolver contexts, packet-phase model, rhythm, motion simulation).
// Checks outputs are finite and inside their documented ranges, monotonicity where documented, determinism,
// ring-buffer wraparound invariance and that nothing writes outside the caller's buffers. Inputs are finite but adversarial
// (NaN/inf are covered by qa_nonfinite_probe.cpp because /fp:fast gives them no defined behavior).
#include "qa_common.hpp"
#include "../src/aim/Boost_Combat_Policy.hpp"
#include <algorithm>
#include <climits>

using namespace Boost_Combat_Policy;
using QA::Check;
using QA::Finite;

static void Contexts(QA::Rng& R)
{
    for (int i = 0; i < 20000; ++i)
    {
        const int Choked = R.Chance(20) ? (R.Chance(50) ? INT_MIN : INT_MAX) : R.Int(-50, 80);
        const int Move = R.Chance(20) ? (R.Chance(50) ? INT_MIN : INT_MAX) : R.Int(-5, 8);
        const float Pitch = R.Wild();
        const int C = Resolver_Context(Choked, Pitch, Move);
        Check(C >= 0 && C < Resolver_Contexts, "Resolver_Context index in [0,27)", C);
        Check(Resolver_Context(Choked) >= 0 && Resolver_Context(Choked) <= 2, "choke context 0..2");
    }
    for (int c = -3; c < 40; ++c) Check(Resolver_Context(c) <= Resolver_Context(c + 1), "choke context monotone", c);
    // Pitch wrap: 360 degrees apart is the same context (away from the 135/-45 boundaries, where float error matters)
    for (int i = 0; i < 5000; ++i)
    {
        const float P = R.Range(-700.f, 700.f);
        const float M = std::fabs(std::remainder(P, 360.f));
        if (std::fabs(M - 135.f) < .01f || std::fabs(std::remainder(P, 360.f) + 45.f) < .01f) continue;
        Check(Resolver_Context(5, P) == Resolver_Context(5, P + 360.f), "pitch +360 keeps context", i);
    }
    for (int i = 0; i < 5000; ++i)
    {
        const float A = R.Wild();
        const float P = Resolver_Angle_Prior(A);
        Check(P > 0.f && P < 1.f, "angle prior in (0,1)");
    }
}

static void Scalar_Policies(QA::Rng& R)
{
    for (int i = 0; i < 40000; ++i)
    {
        const float Dist = R.Wild(), Sim = R.Range(-2.f, 2.f);
        const float S = Adaptive_Point_Scale(R.Range(0.f, 1.f), Dist, R.Int(-5, 100), Sim, R.Int(-3, 50));
        Check(Finite(S) && S >= 0.f && S <= 1.f, "Adaptive_Point_Scale in [0,1]");

        const float Tv = Target_Value(std::fabs(R.Wild()), R.Wild(), std::fabs(R.Wild()), R.Wild(), R.Int(-10, 200), R.Wild(), R.Chance(50));
        Check(Finite(Tv), "Target_Value finite");

        const int Speed_Class = R.Int(0, 3);
        const float Speed = Speed_Class == 0 ? R.Range(0.f, 100.f) : Speed_Class == 1 ? R.Range(0.f, 3000.f) : R.Range(0.f, 100000.f);
        const float Interval = R.Chance(10) ? R.Range(0.f, .2f) : R.Range(0.005f, 0.02f);
        const int Configured = R.Int(-5, 40), Jitter = R.Int(-5, 8), Maximum = R.Int(-5, 40);
        const int T = Choke_Target(Speed, Interval, Configured, Jitter, Maximum);
        Check(T >= 1 && T <= 21, "Choke_Target in [1,21]", T);
        Check(T <= (std::clamp)(Configured, 1, 21), "Choke_Target never above configured", T);

        const float H = Defense_Hold(R.Wild(), R.Range(0.f, .1f), R.Int(-3, 30));
        Check(Finite(H) && H >= .45f && H <= 1.15f, "Defense_Hold range");

        float A[2] = {R.Wild(), R.Wild()}, B[2] = {R.Wild(), R.Wild()};
        const float V = Velocity_Similarity(A, B);
        Check(Finite(V) && V >= -1.f && V <= 1.f, "Velocity_Similarity in [-1,1]");
        Check(V == Velocity_Similarity(B, A), "Velocity_Similarity symmetric");

        const float L = Extrapolation_Lead(R.Wild(), R.Wild(), R.Wild(), R.Wild());
        Check(Finite(L) && L >= 0.f && L <= .35f, "Extrapolation_Lead in [0,.35]");

        const float Gs = std::fabs(R.Wild()), Gh = Gs * R.Unit();
        const float Cs = std::fabs(R.Wild()), Ch = Cs * R.Unit();
        const float Ct = Cs + std::fabs(R.Wild());
        const float Prior = R.Unit();
        const float Mean = Resolver_Mean(Gs, Gh, Cs, Ch, Prior);
        Check(Finite(Mean) && Mean >= -1e-4f && Mean <= 1.0001f, "Resolver_Mean in [0,1]");
        const float Score = Resolver_Score(Gs, Gh, Cs, Ch, Ct, Prior);
        Check(Finite(Score) && Score >= Mean - 1e-4f, "Resolver_Score >= Resolver_Mean");
        // More hits never lower the score (same shots)
        if (Cs >= 1.f)
            Check(Resolver_Score(Gs, Gh, Cs, Ch, Ct, Prior) <= Resolver_Score(Gs, Gh, Cs, Ch + 1.f, Ct, Prior) + 1e-4f,
                "Resolver_Score monotone in hits");

        const float Pitch = R.Wild();
        const float Cw = Coverage_Weight(Pitch);
        Check(Finite(Cw) && Cw >= 0.f && Cw <= 1.f, "Coverage_Weight in [0,1]");
        Check(Coverage_Weight(Pitch) >= Coverage_Weight(Pitch + std::fabs(R.Wild())) - 1e-6f, "Coverage_Weight nonincreasing in pitch");

        const float Rs = Record_Score(R.Wild(), R.Int(0, 10), R.Int(-1, 10), R.Int(-1, 30), (__int8)R.Int(0, 1));
        Check(Finite(Rs), "Record_Score finite");
        const float Pa = Packet_Sigma_Cycle(R.Wild(), R.Range(0.f, .1f)), Pb = Packet_Sigma_Net(R.Range(0.f, .1f));
        Check(Finite(Pa) && Finite(Pb), "packet sigma finite");
        Check(Normal_Cdf(R.Range(-8.f, 8.f)) >= 0.f, "cdf >= 0");
    }
    // Normal_Cdf: monotone, in [0,1]
    float Last = -1.f;
    for (float X = -8.f; X <= 8.f; X += .01f)
    {
        const float V = Normal_Cdf(X);
        Check(V >= 0.f && V <= 1.f && V >= Last - 1e-6f, "Normal_Cdf monotone and bounded");
        Last = V;
    }
    // Takeoff_Minimum_Ticks: -1 (unreachable), or >= 0, more target speed never needs fewer ticks
    for (int i = 0; i < 20000; ++i)
    {
        const float Speed = R.Range(0.f, 400.f), Target = R.Range(0.f, 500.f), Acc = R.Range(0.f, 30.f), Wish = R.Range(0.f, 300.f);
        const float Interval = R.Range(.005f, .02f);
        const int T = Takeoff_Minimum_Ticks(Speed, Target, Acc, Wish, Interval);
        Check(T >= -1, "Takeoff_Minimum_Ticks >= -1", T);
        if (Speed >= Target) Check(T == 0, "already fast enough -> 0 ticks");
        const int T2 = Takeoff_Minimum_Ticks(Speed, Target + 10.f, Acc, Wish, Interval);
        if (T >= 0 && T2 >= 0) Check(T2 >= T, "Takeoff_Minimum_Ticks monotone in target", T);
    }
    // Converge_Desync: bounded, nonincreasing under repetition; No_Choke_Commands_Needed terminates within 64
    for (int i = 0; i < 20000; ++i)
    {
        const float Interval = R.Chance(10) ? 0.f : R.Range(0.001f, .1f);
        float D = R.Range(0.f, 400.f);
        for (int step = 0; step < 100; ++step)
        {
            const float N = Converge_Desync(D, Interval);
            Check(Finite(N) && N >= 0.f && N <= 90.f + 1e-3f, "Converge_Desync in [0,90]");
            Check(N <= std::min(D, 90.f) + 1e-3f, "Converge_Desync never grows");
            D = N;
        }
        const int Cmds = No_Choke_Commands_Needed(Interval, R.Range(0.f, 60.f));
        Check(Cmds >= 0 && Cmds <= 64, "No_Choke_Commands_Needed in [0,64]", Cmds);
    }
    Check(No_Choke_Commands_Needed(0.01f) <= 20, "100 tick converges within 20 commands");
    for (int i = 0; i < 20000; ++i)
    {
        const float Elapsed = R.Wild(), Prev = R.Wild();
        const float B = Steady_Turn_Budget(Elapsed, Prev, R.Range(0.f, 3000.f));
        Check(Finite(B) && B >= 0.f && B <= Steady_Turn_Maximum_Wait, "Steady_Turn_Budget in [0,0.75]");
        Check(Steady_Turn_Budget(Elapsed, Prev, R.Range(0.f, 299.f)) == 0.f, "no steady-turn hold under 300 u/s");
        const int Group = R.Int(-3, 14);
        const float Ph = Rhythm_Phase(R.Range(-5.f, 1100.f), Group);
        Check(Ph == -1.f || (Ph >= 0.f && Ph <= 1.f), "Rhythm_Phase -1 or [0,1]");
        Check(!Rhythm_Phase_Bad(-1.f), "no rhythm is never bad");
        const float Bud = Rhythm_Phase_Budget(Group, R.Range(-.01f, .05f));
        Check(Finite(Bud) && Bud >= 0.f, "Rhythm_Phase_Budget >= 0");
        const int E = R.Int(-3, 3000), G = R.Int(-3, 40);
        const int Lead = Rhythm_Lead_Ticks(E, G);
        if (G <= 0 || E < 0) Check(Lead == -1, "invalid rhythm lead is -1");
        else Check(Lead >= 0 && Lead <= E && Lead % G == 0 && E - Lead < G, "Rhythm_Lead_Ticks floor to group", Lead);
        const float W = Sync_Wait_Limit(R.Wild(), R.Range(0.f, .05f));
        Check(Finite(W) && W >= 0.f && W <= .35f, "Sync_Wait_Limit in [0,.35]");
        const float Waited = R.Range(-1.f, 1.f), Limit = R.Range(0.f, .5f);
        if (Waited >= Limit || Waited < 0.f) Check(!Sync_Hold(1.f, 1.f, Waited, Limit), "Sync_Hold respects the limit");
    }
}

static void Turn_Model(QA::Rng& R)
{
    for (int i = 0; i < 40000; ++i)
    {
        const float Speed = R.Chance(10) ? R.Range(0.f, 40.f) : R.Range(0.f, 5000.f);
        const float Interval = R.Chance(10) ? R.Range(-.01f, 0.f) : R.Range(.001f, .05f);
        const float Acc = R.Range(-5.f, 100.f);
        const float L = Turn_Rate_Limit(Speed, Interval, Acc);
        Check(Finite(L) && L >= 0.f, "Turn_Rate_Limit finite >= 0");
        if (Speed > 30.f && Interval > 0.f)
        {
            // Never above the 90 degree per command bound used by the model
            Check(L <= 3.1415927f / Interval + 1e-2f, "Turn_Rate_Limit <= pi per command");
            // Faster mover turns no faster at the same acceleration
            Check(Turn_Rate_Limit(Speed + 50.f, Interval, Acc) <= L + 1e-3f, "Turn_Rate_Limit nonincreasing in speed", (long)Speed);
        }
        const float Turn = R.Range(-20.f, 20.f), Prev = R.Chance(30) ? Turn : R.Range(-20.f, 20.f);
        const float U = Usable_Turn_Rate(Turn, Prev, Speed, Interval, Acc);
        Check(Finite(U) && std::fabs(U) <= L + 1e-4f, "Usable_Turn_Rate bounded by limit");
        if (Turn == 0.f || Prev == 0.f) Check(U == 0.f, "no turn history -> 0");
        if (U != 0.f) Check((U > 0.f) == (Turn > 0.f), "Usable_Turn_Rate keeps sign");

        float P[2] = {R.Wild(), R.Wild()}, C[2] = {R.Wild(), R.Wild()};
        const float T = R.Range(0.f, .5f);
        const float Tr = Turn_Rate(P, C, T), Tr2 = Turn_Rate(C, P, T);
        Check(Finite(Tr), "Turn_Rate finite");
        Check(Tr == -Tr2 || std::fabs(Tr + Tr2) < 1e-4f * (1.f + std::fabs(Tr)) || std::fabs(std::fabs(Tr) * T - 3.14159265f) < 1e-3f,
            "Turn_Rate antisymmetric");

        const float Avg[3] = {R.Wild(), R.Wild(), R.Wild()};
        const float Cycle = R.Range(0.f, .5f), TurnV = R.Range(-15.f, 15.f);
        float V[3] = {};
        Velocity_At_Update(Avg, Cycle, TurnV, V);
        Check(Finite(V[0]) && Finite(V[1]) && Finite(V[2]), "Velocity_At_Update finite");
        Check(V[2] >= -3500.f && V[2] <= Motion_Jump_Speed + 1e-3f, "Velocity_At_Update vertical clamp");
        const double In = std::hypot((double)Avg[0], (double)Avg[1]), Out = std::hypot((double)V[0], (double)V[1]);
        Check(Out >= In * .9999 - 1e-3 && Out <= In * 1.2501 + 1e-3, "Velocity_At_Update chord scale in [1,1.25]");
        {
            const float Dist = std::fabs(R.Wild());
            const int Ticks = R.Int(-2, 30), Cap = R.Int(-2, 30);
            const bool W = Will_Break_Fast(Dist, Ticks, Cap);
            if (Ticks <= 0 || Cap <= 1) Check(!W, "Will_Break_Fast needs ticks and a real cycle");
            else Check(!W || Will_Break_Fast(Dist * 2.f, Ticks, Cap), "Will_Break_Fast monotone in distance");
        }
    }
}

static unsigned Trace_Calls;
struct Random_Trace
{
    QA::Rng* R;
    int Mode;
    void operator()(const float* Start, const float* End, Motion_Trace_Result* Out)
    {
        ++Trace_Calls;
        (void)Start; (void)End;
        Out->Fraction = 1.f; Out->Normal[0] = Out->Normal[1] = 0.f; Out->Normal[2] = 1.f; Out->Start_Solid = 0;
        if (Mode == 0) return;                       // free flight
        const int Roll = R->Int(0, 99);
        if (Roll < 25)
        {
            Out->Fraction = R->Range(-.2f, 1.f);      // includes slightly negative fractions
            const float Nz = R->Chance(50) ? R->Range(.7f, 1.f) : R->Range(-1.f, .69f);
            Out->Normal[0] = R->Range(-1.f, 1.f); Out->Normal[1] = R->Range(-1.f, 1.f); Out->Normal[2] = Nz;
        }
        else if (Roll < 28) Out->Start_Solid = 1;
        else if (Mode == 2 && Roll < 60) { Out->Fraction = 0.f; Out->Normal[2] = 1.f; }
    }
};

static void Motion_Sim(QA::Rng& R)
{
    for (int i = 0; i < 6000; ++i)
    {
        const int Capacity = R.Int(0, 120);
        // Canary guarded path array: 8 rows before and after.
        static float Storage[8 + 130 + 8][3];
        for (auto& Row : Storage) Row[0] = Row[1] = Row[2] = 777.f;
        float (*Path)[3] = Storage + 8;
        const float Start[3] = {R.Range(-4000.f, 4000.f), R.Range(-4000.f, 4000.f), R.Range(-500.f, 500.f)};
        const float Vel[3] = {R.Range(-1500.f, 1500.f), R.Range(-1500.f, 1500.f), R.Range(-800.f, 400.f)};
        const float Turn = R.Chance(40) ? 0.f : R.Range(-8.f, 8.f);
        const float Interval = R.Range(.005f, .02f);
        const float Time = R.Chance(10) ? R.Range(-.1f, .01f) : R.Range(0.f, 2.f);
        const unsigned Seed = R.Next();
        const int Mode = R.Int(0, 2);
        QA::Rng Rt1(Seed), Rt2(Seed);
        float End[3] = {}, End2[3] = {};
        int Obstruction = -2, Obstruction2 = -2;
        Trace_Calls = 0;
        const int Flags = Simulate_Motion(Start, Vel, Turn, Time, Interval, Random_Trace{&Rt1, Mode}, End, Path, Capacity, &Obstruction);
        const unsigned Calls = Trace_Calls;
        Check(Calls <= 32, "Simulate_Motion trace budget (<= 32 calls)", Calls);
        Check((Flags & ~7) == 0, "Simulate_Motion flags in 0..7", Flags);
        Check(Finite(End[0]) && Finite(End[1]) && Finite(End[2]), "Simulate_Motion End finite");
        Check(Obstruction >= -1, "First_Obstruction >= -1", Obstruction);
        for (int r = 0; r < 8; ++r)
            Check(Storage[r][0] == 777.f && Storage[r][1] == 777.f && Storage[r][2] == 777.f, "Path underflow canary intact");
        for (int r = 8 + Capacity; r < 8 + 130 + 8; ++r)
            Check(Storage[r][0] == 777.f && Storage[r][1] == 777.f && Storage[r][2] == 777.f, "Path overflow canary intact", r - 8);
        if (Capacity > 0)
        {
            Check(Path[0][0] == Start[0] && Path[0][1] == Start[1] && Path[0][2] == Start[2], "Path[0] is the start");
            for (int t = 0; t < Capacity; ++t)
                Check(Finite(Path[t][0]) && Finite(Path[t][1]) && Finite(Path[t][2]), "Path entries finite", t);
            // Every tick of the path is written (ticks past the end repeat the last position)
            for (int t = 0; t < Capacity; ++t)
                Check(Path[t][0] != 777.f || Path[t][1] != 777.f || Path[t][2] != 777.f, "Path tick written", t);
            if (Capacity >= 2 && !(Flags & Motion_Stuck))
                Check(Path[Capacity - 1][0] == End[0] || Time > Interval * (Capacity - 1), "short path ends on End", Capacity);
        }
        Simulate_Motion(Start, Vel, Turn, Time, Interval, Random_Trace{&Rt2, Mode}, End2, nullptr, 0, &Obstruction2);
        Check(End[0] == End2[0] && End[1] == End2[1] && End[2] == End2[2] && Obstruction == Obstruction2, "Simulate_Motion deterministic and path-independent");
    }
    // A free flight at zero turn on the plane: x advances linearly
    float End[3] = {};
    const float S[3] = {0.f, 0.f, 0.f}, V[3] = {300.f, 0.f, 0.f};
    Random_Trace Free{nullptr, 0};
    Simulate_Motion(S, V, 0.f, 1.f, .01f, Free, End);
    Check(std::fabs(End[0] - 300.f) < .5f, "free flight distance");
}

static void Distributions(QA::Rng& R)
{
    for (int i = 0; i < 6000; ++i)
    {
        unsigned char History[32];
        for (auto& H : History) H = static_cast<unsigned char>(R.Chance(10) ? (R.Chance(50) ? 0 : 255) : R.Int(1, 30));
        const int Count = R.Chance(10) ? (R.Chance(50) ? INT_MAX : 0) : R.Int(0, 400);
        float C[25] = {};
        float Guard[8];
        for (auto& G : Guard) G = 5.f;
        Cycle_Distribution(History, Count, C);
        float Sum = 0.f;
        Check(C[0] == 0.f, "Cycle_Distribution C[0] == 0");
        for (int L = 1; L <= 24; ++L)
        {
            Check(Finite(C[L]) && C[L] > 0.f, "every length possible", L);
            Sum += C[L];
        }
        Check(std::fabs(Sum - 1.f) < 1e-4f, "Cycle_Distribution sums to 1", (long)(Sum * 1e6));
        for (auto G : Guard) Check(G == 5.f, "guard");

        // Ring wraparound: the same logical last-32 sequence must give the same distribution whatever the write position
        if (Count >= 32 && Count < 200)
        {
            unsigned char Linear[32];
            for (int j = 0; j < 32; ++j) Linear[j] = History[(Count - 32 + j) % 32];
            float D[25] = {};
            Cycle_Distribution(Linear, 32, D);
            for (int L = 1; L <= 24; ++L)
                Check(std::fabs(D[L] - C[L]) < 2e-5f, "Cycle_Distribution ring wrap invariance", L);
        }

        // Rhythm
        const int RG = Rhythm_Group_Ticks(History, Count), RM = Rhythm_Movement_Group_Ticks(History, Count);
        Check(RG >= 0 && RG <= 24 && RM >= 0 && RM <= 24, "rhythm group in [0,24]");
        if (Count >= 5)
        {
            int Recent[5];
            for (int b = 0; b < 5; ++b) Recent[b] = History[(Count - 1 - b) % 32];
            std::sort(Recent, Recent + 5);
            const int Median = Recent[2];
            Check(RG == (Median >= 1 && Median <= 24 ? Median : 0), "Rhythm_Group_Ticks equals median of the last 5", RG);
        }
        else Check(RG == 0, "Rhythm_Group_Ticks needs 5 groups");
        Check(Rhythm_Group_Ticks(nullptr, 100) == 0 && Rhythm_Movement_Group_Ticks(nullptr, 100) == 0, "null history");

        // Group_Outlasts: [0,1], nonincreasing in Ticks
        float Prev = 2.f;
        for (float T = -1.f; T < 30.f; T += .37f)
        {
            const float O = Group_Outlasts(C, T);
            Check(Finite(O) && O >= 0.f && O <= 1.f, "Group_Outlasts in [0,1]");
            Check(O <= Prev + 1e-4f || T < 0.f, "Group_Outlasts nonincreasing", (long)(T * 100));
            Prev = O;
        }
        Check(Group_Outlasts(C, 24.5f) == 0.f && Group_Outlasts(C, 1e6f) == 0.f, "nothing outlasts the 24 tick cap");

        // Last_Arrival on the real distribution and on an arbitrary one
        float Raw[25] = {};
        for (int L = 1; L <= 24; ++L) Raw[L] = R.Chance(30) ? 0.f : R.Unit();
        const float* Dist = R.Chance(50) ? C : Raw;
        float Last[81 + 4], Packets[9 + 4];
        for (auto& V : Last) V = 5.f;
        for (auto& V : Packets) V = 5.f;
        const int Elapsed = R.Chance(10) ? R.Int(-5, 400) : R.Int(0, 80);
        const float Age = R.Chance(20) ? R.Wild() : R.Range(0.f, 30.f);
        const float SigmaNet = R.Chance(10) ? R.Wild() : R.Range(0.f, 5.f);
        const bool WithPackets = R.Chance(70);
        Last_Arrival(Dist, Age, SigmaNet, Elapsed, Last, WithPackets ? Packets : nullptr);
        const int E = (std::clamp)(Elapsed, 0, 80);
        float Total = 0.f;
        for (int t = 0; t <= E; ++t)
        {
            Check(Finite(Last[t]) && Last[t] >= 0.f && Last[t] <= 1.0001f, "Last_Arrival entries in [0,1]", t);
            Total += Last[t];
        }
        Check(Total <= 1.001f && (Total >= .999f || Total < 1e-3f || Dist == Raw), "Last_Arrival normalized", (long)(Total * 1e6));
        for (int t = E + 1; t < 85; ++t) Check(Last[t] == 5.f, "Last_Arrival wrote past Elapsed", t);
        if (WithPackets)
        {
            float PT = 0.f;
            for (int k = 0; k <= 8; ++k) { Check(Finite(Packets[k]) && Packets[k] >= 0.f, "Packets entries finite >= 0", k); PT += Packets[k]; }
            Check(PT <= 1.001f, "Packets sum <= 1", (long)(PT * 1e6));
            for (int k = 9; k < 13; ++k) Check(Packets[k] == 5.f, "Packets wrote past 9 entries");
            if (Total > .999f && Dist == C) Check(std::fabs(PT - Total) < 2e-3f, "Packets mass equals Last mass", (long)(PT * 1e6));
        }
    }
}

static void Phase(QA::Rng& R)
{
    for (int i = 0; i < 30000; ++i)
    {
        const float Cycle = R.Chance(10) ? R.Wild() : R.Range(.005f, .5f);
        const float Elapsed = R.Chance(10) ? R.Wild() : R.Range(0.f, 1.5f);
        const float Age = R.Chance(10) ? R.Wild() : R.Range(0.f, .5f);
        const float SC = R.Chance(10) ? R.Wild() : R.Range(0.f, .05f), SN = R.Chance(10) ? R.Wild() : R.Range(0.f, .05f);
        const Packet_Phase_Result P = Packet_Phase(Elapsed, Age, Cycle, SC, SN);
        Check(P.Cycles >= 0 && P.Cycles <= Packet_Phase_Maximum_Cycles, "Packet_Phase Cycles in [0,8]", P.Cycles);
        Check(P.Runner_Up_Cycles >= 0 && P.Runner_Up_Cycles <= Packet_Phase_Maximum_Cycles, "Runner_Up in [0,8]", P.Runner_Up_Cycles);
        Check(Finite(P.Confidence) && P.Confidence >= 0.f && P.Confidence <= 1.0001f, "Confidence in [0,1]");
        Check(Finite(P.Runner_Up_Confidence) && P.Runner_Up_Confidence >= 0.f, "Runner-up >= 0");
        Check(P.Confidence + P.Runner_Up_Confidence <= 1.001f, "two modes cannot exceed all the mass");
        Check(P.Runner_Up_Confidence <= P.Confidence + 1e-5f, "winner is the larger mode");
        if (P.Confidence > 0.f && P.Runner_Up_Confidence > 0.f) Check(P.Cycles != P.Runner_Up_Cycles, "runner-up differs from winner");
        const float TS = Temporal_Safe_Confidence(P, R.Wild(), R.Wild(), R.Range(0.f, 30.f));
        Check(Finite(TS) && TS >= 0.f && TS <= 1.001f, "Temporal_Safe_Confidence in [0,1]");
        Packet_Phase_Result Now;
        const bool Fire = Packet_Phase_Fire_Now(Elapsed, Age, Cycle, SC, SN, R.Range(0.f, .02f), R.Unit(), &Now);
        Check(!Fire || Now.Confidence > 0.f, "never fire on zero confidence");
        const Packet_Phase_Result Q = Packet_Phase(Elapsed, Age, Cycle, SC, SN);
        Check(Q.Cycles == P.Cycles && Q.Confidence == P.Confidence, "Packet_Phase deterministic");
    }
}

static void Mixtures(QA::Rng& R)
{
    for (int i = 0; i < 8000; ++i)
    {
        const int Count = R.Int(0, 81);
        float Head[81][3], Travel[81], Prob[81];
        for (int t = 0; t < 81; ++t)
        {
            Head[t][0] = R.Range(-3000.f, 3000.f); Head[t][1] = R.Range(-3000.f, 3000.f); Head[t][2] = R.Range(-200.f, 400.f);
            Travel[t] = R.Range(0.f, 3000.f);
            Prob[t] = R.Chance(30) ? 0.f : R.Unit();
        }
        const float Eye[3] = {R.Range(-3000.f, 3000.f), R.Range(-3000.f, 3000.f), R.Range(-200.f, 400.f)};
        float Motion[2] = {R.Range(-1.f, 1.f), R.Range(-1.f, 1.f)};
        const float Mag = std::hypot(Motion[0], Motion[1]);
        if (Mag > 1e-3f && R.Chance(80)) { Motion[0] /= Mag; Motion[1] /= Mag; }
        float Motion3[3] = {Motion[0], Motion[1], 0.f};
        const float Radius = R.Chance(10) ? 0.f : R.Range(0.f, 40.f);
        const float Aim[3] = {R.Range(-3000.f, 3000.f), R.Range(-3000.f, 3000.f), R.Range(-200.f, 400.f)};
        const float H = Mixture_Hit(Head, Travel, Prob, Count, Eye, Aim, Motion3, Radius);
        Check(Finite(H) && H >= 0.f && H <= 1.f, "Mixture_Hit in [0,1]", (long)(H * 1000));
        Check(Mixture_Hit(Head, Travel, Prob, Count, Eye, Eye, Motion3, Radius) == 0.f, "aiming at the eye scores 0");
        float Best[3] = {12345.f, 12345.f, 12345.f};
        const float B = Mixture_Best_Aim(Head, Travel, Prob, Count, Eye, Motion3, Radius, Best);
        Check(Finite(B) && B >= 0.f && B <= 1.f, "Mixture_Best_Aim in [0,1]");
        if (B > 0.f)
        {
            Check(Best[0] != 12345.f && Finite(Best[0]) && Finite(Best[1]) && Finite(Best[2]), "Mixture_Best_Aim wrote Best when it reports a hit");
            const float Again = Mixture_Hit(Head, Travel, Prob, Count, Eye, Best, Motion3, Radius);
            Check(std::fabs(Again - B) < 1e-5f, "Mixture_Best_Aim score matches Mixture_Hit at Best");
            // Best is not beaten by any hypothesis it considered
            for (int t = 0; t < Count; ++t)
                if (Prob[t] >= .01f)
                    Check(Mixture_Hit(Head, Travel, Prob, Count, Eye, Head[t], Motion3, Radius) <= B + 1e-5f, "Mixture_Best_Aim is the best candidate");
        }
    }
}

int main()
{
    QA::Rng R(0xC0FFEEu);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("contexts\n"); Contexts(R);
    std::printf("scalar\n"); Scalar_Policies(R);
    std::printf("turn\n"); Turn_Model(R);
    std::printf("motion\n"); Motion_Sim(R);
    std::printf("distributions\n"); Distributions(R);
    std::printf("phase\n"); Phase(R);
    std::printf("mixtures\n"); Mixtures(R);
    return QA::Finish("qa_policy_fuzz");
}
