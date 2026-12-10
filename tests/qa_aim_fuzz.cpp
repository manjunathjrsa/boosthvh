// QA property/fuzz test: aim-side headers other than Boost_Combat_Policy (command timing and record windows,
// record validation, learned arms, head points, pitch evidence, shot range, extrapolated resolver bookkeeping,
// weapon aim cache, ray/box math). Finite adversarial inputs; invalid indices (-1, 0, 64, 65, INT_MIN/MAX);
// canary-guarded buffers; differential checks against straightforward reference implementations.
#include "qa_common.hpp"
#include "../src/aim/Combat_Angles.hpp"
#include "../src/aim/Combat_Delivery.hpp"
#include "../src/aim/Backtrack_Window.hpp"
#include "../src/aim/Record_Validation.hpp"
#include "../src/aim/Shot_Range.hpp"
#include "../src/aim/Extrapolated_Resolver.hpp"
#include "../src/aim/Aim_Height_Arms.hpp"
#include "../src/aim/Head_Point.hpp"
#include "../src/aim/Head_Trace.hpp"
#include "../src/aim/Hitbox_Ray.hpp"
#include "../src/aim/Weapon_Aim_Policy.hpp"
#include "../src/aim/Weapon_Spread.hpp"
#include "../src/aim/Offline_Resolver_Policy.hpp"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <vector>

using QA::Check;
using QA::Finite;

// ---------------------------------------------------------------------------------------------------------------
static void Command_Timing(QA::Rng& R)
{
    for (int i = 0; i < 60000; ++i)
    {
        Combat_Command_Timing T;
        const bool Realistic = R.Chance(60);
        T.Valid = R.Chance(85);
        T.Interval = Realistic ? R.Range(.005f, .05f) : R.Wild();
        T.Outgoing = Realistic ? R.Range(0.f, .3f) : R.Wild();
        T.Incoming = Realistic ? R.Range(0.f, .3f) : R.Wild();
        T.Interpolation = Realistic ? R.Range(0.f, .1f) : R.Wild();
        T.Execution_Time = Realistic ? R.Range(0.f, 5000.f) : R.Wild();
        T.Observed_RTT = R.Chance(50) ? R.Range(0.f, .5f) : R.Wild();
        T.Jitter = R.Chance(50) ? R.Range(0.f, .05f) : R.Wild();
        T.Max_Unlag = R.Chance(50) ? R.Range(.05f, 1.f) : R.Wild();

        const float Rtt = T.Effective_RTT();
        Check(Finite(Rtt) && Rtt >= 0.f && Rtt <= 1.f, "Effective_RTT in [0,1]");
        const float Corr = T.Correction();
        Check(Finite(Corr) && (Corr == -1.f || (Corr >= 0.f && Corr <= 1.f)), "Correction -1 or [0,1]");
        const float Timeout = T.Confirmation_Timeout();
        Check(Finite(Timeout) && Timeout >= .05f - 1e-6f && Timeout <= .75f, "Confirmation_Timeout in [.05,.75]");
        if (!T.Valid) Check(Timeout == .5f, "invalid timing -> .5 s timeout");

        int Tick = -7;
        const float Probe = R.Chance(50) ? R.Range(0.f, 5000.f) : R.Wild();
        const bool Ok = T.Time_Tick(Probe, Tick);
        if (Ok) Check(Tick >= 0 && Probe >= 0.f && T.Interval > 0.f && T.Interval <= .1f, "Time_Tick true implies sane inputs");
        else Check(Tick == -7, "Time_Tick leaves tick untouched on failure");
        if (Probe < 0.f || !(T.Interval > 0.f) || T.Interval > .1f) Check(!Ok, "Time_Tick rejects bad inputs");
        if (Ok) Check(std::fabs(Tick - Probe / T.Interval) <= .5f + 1e-3f + std::fabs(Probe / T.Interval) * 1e-6f, "Time_Tick rounds to nearest", Tick);

        const int Rec = T.Record_Tick(Probe);
        Check(Rec == INT_MIN || Rec >= 0, "Record_Tick INT_MIN or >= 0", Rec);

        const float Ideal = T.Ideal_Record_Time();
        Check(Finite(Ideal), "Ideal_Record_Time finite");
        if (T.Valid && Corr >= 0.f && Finite(T.Execution_Time)) Check(Ideal == T.Execution_Time - Corr, "Ideal = execution - correction");
        else Check(Ideal == -1.f, "no ideal without valid timing");

        // The record the ideal time points at must be acceptable (realistic timing, ideal on the timeline)
        if (Realistic && T.Valid && Ideal >= 0.f && T.Max_Unlag >= .05f && T.Max_Unlag <= 1.f)
            Check(T.Record_Valid(Ideal), "Record_Valid accepts the ideal record time", (long)(Ideal * 1000));
        // A record from the future beyond one tick is never valid; one older than the unlag cap is never valid
        if (T.Valid && Realistic && Corr >= 0.f)
        {
            Check(!T.Record_Valid(T.Execution_Time + 2.f * T.Interval + .01f), "future record rejected");
            Check(!T.Record_Valid(T.Execution_Time - 1.f - 2.f * T.Interval - .01f) || T.Execution_Time - 1.f - 2.f * T.Interval - .01f < 0.f,
                "record older than unlag cap rejected");
        }
        const bool V = T.Record_Valid(Probe);
        if (V) Check(T.Valid && Finite(Probe) && Corr >= 0.f, "Record_Valid true implies valid inputs");
    }
    // Timeouts
    for (int i = 0; i < 20000; ++i)
    {
        const float L = R.Wild(), I = R.Wild();
        const float T = Combat_Prediction_Timeout(L, I);
        Check(Finite(T) && T >= .05f - 1e-6f && T <= .5f, "Combat_Prediction_Timeout in [.05,.5]");
        Check(Combat_Prediction_Timeout(L, I) == T, "timeout deterministic");
    }
}

static void Wait_Budget(QA::Rng& R)
{
    for (int i = 0; i < 3000; ++i)
    {
        Combat_Wait_Budget B;
        float Now = R.Range(0.f, 100.f);
        const float Budget = R.Chance(10) ? 0.f : R.Range(0.f, .5f);
        float Episode_Start = -1.f;
        bool Released = false;
        for (int step = 0; step < 80; ++step)
        {
            const bool Gap = R.Chance(8);
            Now += Gap ? R.Range(.16f, 1.f) : R.Range(.001f, .09f);
            const bool H = B.Hold(Now, Budget);
            if (Gap || Episode_Start < 0.f) { Episode_Start = Now; Released = false; }
            if (H) Check(!Released, "Hold never resumes inside an episode after it released");
            else Released = true;
            if (H) Check(Budget > 0.f && Now - Episode_Start < Budget + 1e-3f, "Hold only inside its budget");
            Check(B.Elapsed(Now) >= 0.f && B.Elapsed(Now) <= Now - Episode_Start + 1e-4f, "Elapsed bounded by the episode");
        }
        // Time going backwards starts a fresh episode
        const bool Before = B.Hold(Now - 5.f, 1.f);
        Check(Before, "clock going backwards opens a new hold episode");
    }
    // Queue discard
    struct Shot { int Target; int Id; };
    for (int i = 0; i < 5000; ++i)
    {
        Shot Queue[16];
        const int Count0 = R.Int(0, 16);
        for (int k = 0; k < 16; ++k) Queue[k] = {R.Int(0, 3), k};
        std::vector<int> Expected;
        const int Target = R.Int(-1, 4);
        for (int k = 0; k < Count0; ++k) if (Queue[k].Target != Target) Expected.push_back(Queue[k].Id);
        int Count = Count0;
        const int Removed = Combat_Discard_Target(Queue, Count, Target);
        Check(Removed == Count0 - Count && Count == (int)Expected.size(), "Combat_Discard_Target counts");
        for (int k = 0; k < Count; ++k) Check(Queue[k].Id == Expected[k] && Queue[k].Target != Target, "order preserved, target removed");
    }
    // Command-in-packet: unsigned window with wraparound against a 64-bit reference
    for (int i = 0; i < 200000; ++i)
    {
        const int First = R.Chance(40) ? (int)(0x7fffffff - R.Int(0, 50)) : R.Chance(30) ? -R.Int(0, 50) : R.Int(-100, 100000);
        const int Span = R.Chance(10) ? 0 : R.Int(0, 400);
        const int End = (int)((unsigned)First + (unsigned)Span);
        const int Command = (int)((unsigned)First + (unsigned)R.Int(-30, 450));
        const std::uint32_t Offset = (std::uint32_t)Command - (std::uint32_t)First;
        const bool Reference = Offset < (std::uint32_t)Span;
        Check(Combat_Command_In_Packet(Command, First, End) == Reference, "Combat_Command_In_Packet wraparound", Command);
    }
    Check(!Combat_Command_In_Packet(5, 5, 5), "empty packet contains nothing");
}

// ---------------------------------------------------------------------------------------------------------------
static void Backtrack(QA::Rng& R)
{
    for (int i = 0; i < 40000; ++i)
    {
        float Times[24]; bool Compatible[24], Breaks[24];
        float Base = R.Range(0.f, 500.f);
        for (int a = 0; a < 24; ++a)
        {
            Times[a] = R.Chance(5) ? R.Wild() : (Base -= R.Range(.001f, .06f));
            Compatible[a] = R.Chance(80);
            Breaks[a] = R.Chance(12);
        }
        const int Count = R.Chance(10) ? R.Int(-5, 60) : R.Int(0, 24);
        const bool Newest = R.Chance(20);
        const float Ideal = R.Chance(15) ? R.Wild() : Base + R.Range(0.f, 1.f);
        const float Cut = R.Range(0.f, 500.f);
        auto Valid = [&](float t) { return t >= 0.f && t <= Cut + 400.f && ((int)(t * 1000.f) % 7 != 0); };
        Backtrack_Record_Window W;
        W.Build(Times, Compatible, Breaks, Count, Newest, Ideal, Valid);
        // Reference implementation of the documented rules
        const int N = std::clamp(Count, 0, 24);
        const int Limit = Newest ? std::min(N, 1) : N;
        std::vector<int> Avail;
        for (int a = 0; a < Limit; ++a)
        {
            if (Compatible[a] && Finite(Times[a]) && Valid(Times[a])) Avail.push_back(a);
            if (Breaks[a]) break;
        }
        std::vector<int> Chosen;
        for (int k = 0; k < 2 && k < (int)Avail.size(); ++k) Chosen.push_back(Avail[k]);
        if (Finite(Ideal) && Ideal >= 0.f)
            while (Chosen.size() < 4 && Chosen.size() < Avail.size())
            {
                int Best = -1;
                for (int a : Avail)
                {
                    if (std::find(Chosen.begin(), Chosen.end(), a) != Chosen.end()) continue;
                    if (Best < 0 || std::fabs(Times[a] - Ideal) < std::fabs(Times[Best] - Ideal)) Best = a;
                }
                if (Best < 0) break;
                Chosen.push_back(Best);
            }
        Check(W.Count >= 0 && W.Count <= Backtrack_Record_Window::Capacity, "window count in [0,4]", W.Count);
        Check(W.Count == (int)Chosen.size(), "window matches the reference", W.Count);
        for (int k = 0; k < W.Count && k < (int)Chosen.size(); ++k)
        {
            Check(W.Ages[k] == Chosen[k], "window age order matches the reference", k);
            Check(W.Ages[k] >= 0 && W.Ages[k] < Limit, "window age inside considered records");
            for (int j = 0; j < k; ++j) Check(W.Ages[j] != W.Ages[k], "window ages unique");
        }
        // Nothing older than a break is ever selected
        for (int k = 0; k < W.Count; ++k)
            for (int a = 0; a < W.Ages[k]; ++a) Check(!Breaks[a], "selected record is not behind a lag-compensation break");
        if (Newest) Check(W.Count <= 1 && (W.Count == 0 || W.Ages[0] == 0), "newest-only window");

        // Probe order
        const int Options = R.Int(-2, 40);
        int Sorted[40];
        for (auto& S : Sorted) S = R.Int(0, 6);
        Backtrack_Probe_Order P;
        P.Build(Sorted, Options, W);
        if (Options <= 0) { Check(P.Count == 0, "no options -> empty probe order"); continue; }
        Check(P.Count == std::min(Options, 8), "probe order fills min(options, 8)", P.Count);
        Check(P.Indices[0] == 0, "best-scored option is probed first");
        for (int k = 0; k < P.Count; ++k)
        {
            Check(P.Indices[k] >= 0 && P.Indices[k] < Options, "probe index in range", P.Indices[k]);
            for (int j = 0; j < k; ++j) Check(P.Indices[j] != P.Indices[k], "probe indices unique");
        }
        // Every selected record with an option gets a probe if there is budget for it (record slots first)
        int Needed = 1;
        std::vector<int> Covered{0};
        for (int r = 0; r < W.Count; ++r)
            for (int o = 0; o < Options; ++o)
                if (Sorted[o] == W.Ages[r]) { if (std::find(Covered.begin(), Covered.end(), o) == Covered.end()) { Covered.push_back(o); ++Needed; } break; }
        if (Needed <= 8)
            for (int o : Covered) Check(std::find(P.Indices, P.Indices + P.Count, o) != P.Indices + P.Count, "each record gets a probe", o);
    }

    // Backtrack_Option_Before: strict weak ordering on a tiny domain with many ties
    struct Opt { float Score, Clear; int Age, Point; };
    for (int round = 0; round < 40; ++round)
    {
        const bool Search = round & 1;
        std::vector<Opt> O;
        for (int k = 0; k < 40; ++k) O.push_back({(float)R.Int(0, 2), (float)R.Int(0, 2), R.Int(0, 2), R.Int(0, 2)});
        auto Before = [&](const Opt& a, const Opt& b)
        { return Backtrack_Option_Before(a.Score, a.Clear, a.Age, a.Point, b.Score, b.Clear, b.Age, b.Point, Search); };
        for (auto& a : O)
        {
            Check(!Before(a, a), "irreflexive");
            for (auto& b : O)
            {
                if (Before(a, b)) Check(!Before(b, a), "asymmetric");
                for (auto& c : O)
                {
                    if (Before(a, b) && Before(b, c)) Check(Before(a, c), "transitive");
                    const bool ab = !Before(a, b) && !Before(b, a), bc = !Before(b, c) && !Before(c, b);
                    if (ab && bc) Check(!Before(a, c) && !Before(c, a), "incomparability transitive");
                }
            }
        }
        std::sort(O.begin(), O.end(), Before);
        for (size_t k = 1; k < O.size(); ++k) Check(!Before(O[k], O[k - 1]), "sorted output ordered");
    }
}

// ---------------------------------------------------------------------------------------------------------------
static void Validation(QA::Rng& R)
{
    for (int round = 0; round < 3000; ++round)
    {
        Record_Validation V;
        V.Bind(R.Next(), R.Next(), R.Next());
        float Now = R.Range(0.f, 1000.f), Sim = R.Range(0.f, 1000.f);
        bool Was_Recovering = false;
            for (int step = 0; step < 400; ++step)
        {
            Now += R.Range(0.f, .4f);
            const bool Permit = V.Permit(Now);
            if (!V.Recovering) Check(Permit, "permit when not recovering");
            Was_Recovering = V.Recovering;
            if (R.Chance(60) || V.Recovering)
            {
                if (R.Chance(50)) Sim += R.Range(0.f, .05f);
                const bool Agree = R.Chance(R.Chance(50) ? 95 : 60);
                const Record_Validation::Event E = V.Observe(Agree, Now, Sim);
                if (E == Record_Validation::Recovered) Check(Was_Recovering && !V.Recovering, "Recovered only from the paused state");
                if (E == Record_Validation::Paused) { Check(V.Recovering, "Paused leaves the layout in recovery"); }
                if (E == Record_Validation::Paused && !Was_Recovering) Check(V.Checks >= 30, "a first pause needs 30 checks", V.Checks);
            }
            Check(V.Checks >= 0 && V.Checks <= 129 && V.Agreements >= 0 && V.Agreements <= V.Checks, "check counters bounded", V.Checks);
            Check(V.Recovery_Wins >= 0 && V.Recovery_Wins <= 3, "recovery wins bounded", V.Recovery_Wins);
        }
        // Non-finite or negative clocks are refused without changing state
        const Record_Validation Copy = V;
        Check(!V.Permit(-1.f) && !V.Permit(QA::From_Bits(0x7fc00000u)) && !V.Permit(QA::From_Bits(0x7f800000u)), "bad clock refused");
        Check(V.Observe(true, QA::From_Bits(0x7fc00000u), 1.f) == Record_Validation::None, "NaN time ignored");
        Check(V.Observe(false, 1.f, QA::From_Bits(0xff800000u)) == Record_Validation::None, "inf simulation ignored");
        Check(std::memcmp(&Copy, &V, sizeof(V)) == 0, "bad inputs do not change state");
    }
    // Deterministic recovery walk
    Record_Validation V; V.Bind(1, 2, 3);
    float Now = 1.f;
    Record_Validation::Event E = Record_Validation::None;
    for (int k = 0; k < 40 && E != Record_Validation::Paused; ++k) { V.Permit(Now); E = V.Observe(false, Now, Now); Now += .01f; }
    Check(E == Record_Validation::Paused, "30 disagreements pause the layout");
    Now += 4.f;
    Check(V.Permit(Now), "probe permitted after the pause");
    Check(V.Observe(true, Now, 10.f) == Record_Validation::None, "first recovery win");
    Check(V.Observe(true, Now, 10.f) == Record_Validation::None && V.Recovery_Wins == 1, "same simulation time is not a new win");
    Check(V.Observe(true, Now, 9.f) == Record_Validation::None && V.Recovery_Wins == 1, "older simulation time is not a new win");
    Check(V.Observe(true, Now, 11.f) == Record_Validation::None && V.Observe(true, Now, 12.f) == Record_Validation::Recovered, "three distinct newest updates recover");
    V.Bind(1, 2, 3); Check(!V.Recovering, "rebinding the same layout keeps state");
    V.Observe(true, Now, 13.f); const int Checks = V.Checks;
    V.Bind(1, 2, 4); Check(V.Checks == 0 && Checks > 0, "a new layout resets");

    // Shot_Point_In_Range against a double reference
    for (int i = 0; i < 200000; ++i)
    {
        float Eye[3], Point[3];
        for (int a = 0; a < 3; ++a) { Eye[a] = R.Chance(80) ? R.Range(-4000.f, 4000.f) : R.Wild(); Point[a] = R.Chance(80) ? Eye[a] + R.Range(-2000.f, 2000.f) : R.Wild(); }
        const float Weapon = R.Chance(80) ? R.Range(-10.f, 6000.f) : R.Wild();
        const float Optional = R.Chance(50) ? 0.f : R.Chance(80) ? R.Range(-10.f, 6000.f) : R.Wild();
        bool Reference = Weapon > 0.f && Optional >= 0.f;
        if (Reference)
        {
            const double Limit = Optional > 0.f ? std::min(Weapon, Optional) : Weapon;
            double D = 0.;
            for (int a = 0; a < 3; ++a) { const double d = (double)Point[a] - Eye[a]; D += d * d; }
            Reference = D <= Limit * Limit;
        }
        Check(Shot_Point_In_Range(Eye, Point, Weapon, Optional) == Reference, "Shot_Point_In_Range matches reference");
    }
}

// ---------------------------------------------------------------------------------------------------------------
static void Extrapolated(QA::Rng& R)
{
    for (int i = 0; i < 60000; ++i)
    {
        const float Shots = std::fabs(R.Wild()), Hits = Shots * R.Unit();
        const float RS = std::fabs(R.Wild()), RH = RS * R.Unit(), Prior = R.Unit();
        const float M = Extrapolated_Resolver_Mean(Shots, Hits, RS, RH, Prior);
        Check(Finite(M) && M >= -1e-5f && M <= 1.00001f, "Extrapolated_Resolver_Mean in [0,1]");
        const float A = std::fabs(R.Wild()), T = A + std::fabs(R.Wild());
        const float S = Extrapolated_Resolver_Score(Shots, Hits, RS, RH, Prior, A, T);
        Check(Finite(S) && S >= M - 1e-4f, "Score >= Mean");
        // Transferred record preference moves the prior by at most 0.12
        const float Base = Extrapolated_Resolver_Mean(Shots, Hits, 0.f, 0.f, Prior);
        const float Max_Move = 2.f * .12f / (Shots + 2.f);
        Check(std::fabs(M - Base) <= Max_Move + 1e-4f + std::fabs(Base) * 1e-5f, "bounded transfer");
        // More attempts never raise the exploration bonus
        Check(Extrapolated_Resolver_Score(Shots, Hits, RS, RH, Prior, A + 5.f, T) <= S + 1e-5f, "exploration decreases with attempts");
    }
    for (int i = 0; i < 4000; ++i)
    {
        float Storage[6 + 16];
        for (auto& v : Storage) v = 4242.f;
        float (&Attempts)[6] = *reinterpret_cast<float (*)[6]>(Storage);
        for (int k = 0; k < 6; ++k) Attempts[k] = R.Chance(50) ? 0.f : R.Range(0.f, 40.f);
        float Total = 0.f; for (float a : Attempts) Total += a;
        if (Total > 128.f) for (auto& a : Attempts) a *= 128.f / Total;
        unsigned Last_Input = 0; bool Seen = false;
        for (int step = 0; step < 100; ++step)
        {
            const int Count = R.Int(-3, 10), Index = R.Int(-3, 10);
            const unsigned Input = R.Int(0, 3);
            float Before[6]; std::memcpy(Before, Attempts, sizeof(Before));
            if (R.Chance(50)) Extrapolated_Resolver_Attempt(Attempts, Count, Index);
            else Extrapolated_Resolver_Trial(Attempts, Count, Index, Input, Last_Input, Seen);
            const int Eff = std::clamp(Count, 0, 6);
            float Sum = 0.f, Sum_Before = 0.f;
            for (int k = 0; k < 6; ++k) { Check(Finite(Attempts[k]) && Attempts[k] >= 0.f, "attempts finite and >= 0"); if (k < Eff) { Sum += Attempts[k]; Sum_Before += Before[k]; } }
            // The 128 budget covers the first Count arms only (arms past Count are not halved)
            if (Sum_Before <= 128.f) Check(Sum <= 128.001f, "attempt total stays within 128", (long)Sum);
            if (Index < 0 || Index >= Eff) { Check(std::memcmp(Before, Attempts, sizeof(Before)) == 0 || Seen, "out-of-range index changes nothing"); }
            for (int k = 22 - 22; k < 16; ++k) Check(Storage[6 + k] == 4242.f, "attempts wrote past the array", k);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
static void Height_Arms(QA::Rng& R)
{
    static Aim_Height_Arms Arms;
    const int Players[] = {INT_MIN, -1, 0, 1, 2, 63, 64, 65, 66, 1000, INT_MAX};
    const int Classes[] = {INT_MIN, -1, 0, 1, 2, 3, INT_MAX};
    const int ArmIdx[] = {INT_MIN, -1, 0, 1, 2, 3, INT_MAX};
    for (int p : Players) for (int c : Classes) for (int a : ArmIdx)
    {
        const bool Valid = p > 0 && p < 65 && c >= 0 && c < 2 && a >= 0 && a < 3;
        Check(Aim_Height_Arms::Valid(p, c, a) == Valid, "Valid agrees with the documented ranges");
        static Aim_Height_Arms Snapshot;
        std::memcpy(&Snapshot, &Arms, sizeof(Arms));
        const bool Changed = Arms.Learn(p, c, a, R.Chance(50));
        if (!Valid) Check(!Changed && std::memcmp(&Snapshot, &Arms, sizeof(Arms)) == 0, "invalid index: Learn is a no-op");
        const int Chosen = Arms.Choose(p, c);
        Check(Chosen >= 0 && Chosen < 3, "Choose in [0,3)");
        const int Arm = Arms.Arm(p, c);
        Check(Arm >= 0 && Arm < 3, "Arm in [0,3)");
        if (!(p > 0 && p < 65 && c >= 0 && c < 2)) Check(Arm == 0 && Chosen == 0, "invalid player/class -> arm 0");
    }
    // Reset on invalid players must not touch anything
    static Aim_Height_Arms Snapshot2;
    std::memcpy(&Snapshot2, &Arms, sizeof(Arms));
    for (int p : {INT_MIN, -1, 0, 65, 66, INT_MAX}) Arms.Reset(p);
    Check(std::memcmp(&Snapshot2, &Arms, sizeof(Arms)) == 0, "Reset(invalid) is a no-op");
    Arms.Reset_All();

    // Height: bounded, monotone in arm
    for (int i = 0; i < 20000; ++i)
    {
        const float Cfg = R.Chance(50) ? R.Range(-.5f, 1.5f) : R.Wild();
        float Prev = 2.f;
        for (int arm = -2; arm <= 5; ++arm)
        {
            const float H = Aim_Height_Arms::Height(arm, Cfg);
            Check(Finite(H) && H >= .15f && H <= 1.f, "Height in [.15,1]");
            if (arm >= 0) Check(H <= Prev + 1e-6f, "deeper arm never aims higher");
            if (arm >= 0) Prev = H;
        }
        Check(Aim_Height_Arms::Height(0, Cfg) == Aim_Height_Arms::Height(-5, Cfg), "negative arm clamps to arm 0");
        Check(Aim_Height_Arms::Height(2, Cfg) == Aim_Height_Arms::Height(99, Cfg), "large arm clamps to the last arm");
    }
    Check(Aim_Height_Arms::Class_Of(60.f) == 1 && Aim_Height_Arms::Class_Of(-60.f) == 1 && Aim_Height_Arms::Class_Of(59.99f) == 0
        && Aim_Height_Arms::Class_Of(-59.99f) == 0 && Aim_Height_Arms::Class_Of(0.f) == 0 && Aim_Height_Arms::Class_Of(89.f) == 1, "Class_Of boundaries");

    // Random learning sessions: invariants after every result
    for (int session = 0; session < 400; ++session)
    {
        Arms.Reset_All();
        const int P = R.Int(1, 64), C = R.Int(0, 1);
        const int Other = P == 64 ? 63 : P + 1;
        for (int step = 0; step < 300; ++step)
        {
            const int Arm = R.Chance(70) ? Arms.Arm(P, C) : R.Int(0, 2);
            Arms.Learn(P, C, Arm, R.Chance(R.Chance(50) ? 15 : 60));
            float Total = 0.f;
            for (int a = 0; a < 3; ++a)
            {
                Check(Arms.Shots[P][C][a] >= 0.f && Arms.Heads[P][C][a] >= 0.f && Arms.Heads[P][C][a] <= Arms.Shots[P][C][a] + 1e-4f, "heads <= shots");
                Check(Arms.Qualified[P][C][a] <= 6, "qualified capped at the evidence minimum");
                Total += Arms.Shots[P][C][a];
            }
            Check(Total <= 48.001f, "evidence halves at 48", (long)Total);
            const int Cur = Arms.Arm(P, C);
            Check(Cur >= 0 && Cur < 3, "current arm in range");
            // Choose is hysteretic (it depends on the arm in use), so Current need not be a fixed point after one Learn,
            // but repeated selection must settle (no A->B->C->A cycle) within the three arms.
            {
                const signed char Saved = Arms.Current[P][C];
                int Walk = Cur, Steps = 0;
                for (; Steps < 4; ++Steps)
                {
                    Arms.Current[P][C] = static_cast<signed char>(Walk);
                    const int Next = Arms.Choose(P, C);
                    if (Next == Walk) break;
                    Walk = Next;
                }
                Arms.Current[P][C] = Saved;
                Check(Steps < 4, "arm selection settles (no cycle)", Steps);
            }
            Check(Arms.Shots[Other][C][0] == 0.f && Arms.Arm(Other, C) == 0, "other players untouched");
        }
    }
    // The configured height keeps every shot until it has six results
    Arms.Reset_All();
    for (int k = 0; k < 5; ++k) { Arms.Learn(3, 1, 0, false); Check(Arms.Arm(3, 1) == 0, "arm 0 kept for the first five results", k); }
    // Determinism
    static Aim_Height_Arms A1, A2;
    A1.Reset_All(); A2.Reset_All();
    QA::Rng Ra(77), Rb(77);
    for (int k = 0; k < 2000; ++k)
    {
        A1.Learn(Ra.Int(1, 4), Ra.Int(0, 1), Ra.Int(0, 2), Ra.Chance(30));
        A2.Learn(Rb.Int(1, 4), Rb.Int(0, 1), Rb.Int(0, 2), Rb.Chance(30));
    }
    Check(std::memcmp(&A1, &A2, sizeof(A1)) == 0, "learning is deterministic");
}

// ---------------------------------------------------------------------------------------------------------------
static void Random_Box(QA::Rng& R, float (*M)[4], float* Min, float* Max, float Coordinate, float Half_Low)
{
    // Random rotation from three Euler angles, rows of M are world axes
    const float y = R.Range(-3.1416f, 3.1416f), p = R.Range(-1.5f, 1.5f), r = R.Range(-3.1416f, 3.1416f);
    const float cy = std::cos(y), sy = std::sin(y), cp = std::cos(p), sp = std::sin(p), cr = std::cos(r), sr = std::sin(r);
    const float Rot[3][3] = {
        {cp * cy, sr * sp * cy - cr * sy, cr * sp * cy + sr * sy},
        {cp * sy, sr * sp * sy + cr * cy, cr * sp * sy - sr * cy},
        {-sp, sr * cp, cr * cp}};
    for (int a = 0; a < 3; ++a)
    {
        for (int b = 0; b < 3; ++b) M[a][b] = Rot[a][b];
        M[a][3] = R.Range(-Coordinate, Coordinate);
        const float C = R.Range(-3.f, 3.f), H = R.Range(Half_Low, 5.f);
        Min[a] = C - H; Max[a] = C + H;
    }
}

static void Head_Points(QA::Rng& R)
{
    for (int i = 0; i < 40000; ++i)
    {
        float M[3][4], Min[3], Max[3];
        Random_Box(R, M, Min, Max, 2000.f, 1.5f);
        float Prev_Z = -1e30f;
        bool All_Ok = true;
        float Z_Low = 0.f, Z_High = 0.f;
        for (int k = 0; k <= 10; ++k)
        {
            float P[3] = {};
            const bool Ok = Head_Vertical_Point(M, Min, Max, k / 10.f, P);
            if (!Ok) { All_Ok = false; continue; }
            Check(Finite(P[0]) && Finite(P[1]) && Finite(P[2]), "head point finite");
            Check(P[2] >= Prev_Z - 1e-3f, "head point rises with height", k);
            Prev_Z = P[2];
            if (k == 0) Z_Low = P[2];
            if (k == 10) Z_High = P[2];
            Head_Point_Choice Choice;
            const bool Inside = Head_Point_Make(M, Min, Max, P, Choice);
            Check(Inside, "vertical head point lies inside its box", k);
            if (Inside) Check(Choice.Valid && Choice.Clearance >= 0.f && Finite(Choice.Clearance), "clearance finite >= 0");
        }
        if (All_Ok) Check(Z_High >= Z_Low, "top of the chord above the bottom");
        float Out_Low[3], Out_High[3], Out_Mid[3], Out_Neg[3], Out_Big[3];
        if (Head_Vertical_Point(M, Min, Max, 0.f, Out_Low) && Head_Vertical_Point(M, Min, Max, -5.f, Out_Neg)
            && Head_Vertical_Point(M, Min, Max, 1.f, Out_High) && Head_Vertical_Point(M, Min, Max, 9.f, Out_Big))
            for (int a = 0; a < 3; ++a) Check(Out_Low[a] == Out_Neg[a] && Out_High[a] == Out_Big[a], "height clamps to [0,1]");
        // Mid height is the box center
        if (Head_Vertical_Point(M, Min, Max, .5f, Out_Mid))
            for (int a = 0; a < 3; ++a)
            {
                float Center = M[a][3];
                for (int l = 0; l < 3; ++l) Center += M[a][l] * (Min[l] + Max[l]) * .5f;
                Check(std::fabs(Out_Mid[a] - Center) < 1e-2f, "mid height is the box center", a);
            }

        // Choices / Candidates
        Head_Point_Policy Policy; Policy.Height = R.Chance(80) ? R.Unit() : R.Wild(); Policy.Arm = R.Int(-1, 2); Policy.Pitch_Class = R.Int(-1, 1);
        Head_Point_Choice Choices[5];
        const int Count = Head_Vertical_Choices(M, Min, Max, Policy, Choices);
        float Points[5][3];
        const int Candidates = Head_Vertical_Candidates(M, Min, Max, Policy.Height, Points);
        Check(Count >= 0 && Count <= 5 && Candidates >= 0 && Candidates <= 5, "choice counts in [0,5]");
        Check(Count == Candidates, "Choices and Candidates agree on the point set", Count * 10 + Candidates);
        for (int k = 0; k < Count; ++k)
        {
            Check(Choices[k].Valid && Choices[k].Point_Index >= 0 && Choices[k].Point_Index < 5, "choice index in range");
            Check(Choices[k].Height >= 0.f && Choices[k].Height <= 1.f, "choice height in [0,1]");
            Check((Choices[k].Point_Index == 0) == (Choices[k].Height_Arm == Policy.Arm && Choices[k].Point_Index == 0), "arm tag only on the configured point");
            for (int j = 0; j < k; ++j)
            {
                const float D = std::fabs(Choices[k].Point[0] - Choices[j].Point[0]) + std::fabs(Choices[k].Point[1] - Choices[j].Point[1]) + std::fabs(Choices[k].Point[2] - Choices[j].Point[2]);
                Check(D >= .001f, "choices are distinct", k);
                Check(Choices[k].Point_Index != Choices[j].Point_Index, "choice indices distinct");
            }
        }
    }
    // Degenerate and hostile boxes must be rejected, never produce a point
    for (int i = 0; i < 20000; ++i)
    {
        float M[3][4], Min[3], Max[3];
        Random_Box(R, M, Min, Max, 2000.f, 1.5f);
        const int Kind = R.Int(0, 5);
        if (Kind == 0) Max[R.Int(0, 2)] = Min[R.Int(0, 2)] - 1.f;                   // inverted / zero
        if (Kind == 1) for (int c = 0; c < 3; ++c) M[2][c] = 0.f;                     // no vertical extent
        if (Kind == 2) for (auto& Row : M) for (float& v : Row) v = 3.0e38f;         // overflow
        if (Kind == 3) { Min[0] = -3.0e38f; Max[0] = 3.0e38f; }                        // center fine, half overflows
        if (Kind == 4) M[R.Int(0, 2)][R.Int(0, 3)] = QA::From_Bits(0x7fc00000u);       // NaN matrix entry
        if (Kind == 5) Min[R.Int(0, 2)] = QA::From_Bits(0xff800000u);                  // -inf bound
        float P[3] = {1.f, 2.f, 3.f};
        const bool Ok = Head_Vertical_Point(M, Min, Max, R.Unit(), P);
        if (Ok) Check(Finite(P[0]) && Finite(P[1]) && Finite(P[2]), "accepted head point is finite", Kind);
        if (Kind == 1 || Kind == 4 || Kind == 5) Check(!Ok, "degenerate box rejected", Kind);
        Head_Point_Choice Choices[5];
        const int Count = Head_Vertical_Choices(M, Min, Max, Head_Point_Policy{}, Choices);
        Check(Count >= 0 && Count <= 5, "choices bounded on hostile input");
        for (int k = 0; k < Count; ++k) Check(Finite(Choices[k].Point[0]) && Finite(Choices[k].Point[1]) && Finite(Choices[k].Point[2]), "hostile choices are finite", Kind);
    }
    // Head_Point_Better: a strict order (never both ways), invalid never wins
    for (int i = 0; i < 20000; ++i)
    {
        Head_Point_Choice A, B;
        A.Valid = R.Chance(80); B.Valid = R.Chance(80);
        A.Score = (float)R.Int(-1, 3); B.Score = (float)R.Int(-1, 3);
        A.Clearance = (float)R.Int(-1, 3); B.Clearance = (float)R.Int(-1, 3);
        const bool AB = Head_Point_Better(A, B), BA = Head_Point_Better(B, A);
        Check(!(AB && BA), "Head_Point_Better asymmetric");
        if (!A.Valid) Check(!AB, "an invalid candidate never wins");
        Check(!Head_Point_Better(A, A) || !A.Valid, "no choice beats itself");
    }
}

// ---------------------------------------------------------------------------------------------------------------
static float Wrap360(float v) { return std::remainder(v, 360.f); }

static void Angles(QA::Rng& R)
{
    for (int i = 0; i < 100000; ++i)
    {
        float H = R.Chance(50) ? R.Range(0.f, 20.f) : R.Wild(), B = R.Chance(50) ? R.Range(0.f, 20.f) : R.Wild();
        const float H0 = H, B0 = B;
        const bool Changed = Pitch_Evidence_Bound(H, B);
        Check(Finite(H) && Finite(B) && H >= 0.f && B >= 0.f, "evidence non-negative and finite");
        Check((double)H + B <= 8.0 + 1e-4, "evidence total within the eight-result budget", (long)(H + B));
        if (!Changed) Check(H == H0 && B == B0, "unchanged flag is honest");
        if (Changed && H0 >= 0.f && B0 >= 0.f && H0 + B0 > 8.0 && H0 > 0.f && B0 > 0.f)
            Check(std::fabs(H / B - H0 / B0) <= 1e-3f * (H0 / B0) + 1e-6f, "scaling preserves the head/body ratio");

        float Hh = R.Range(0.f, 12.f), Bb = R.Range(0.f, 12.f);
        const int Group = R.Int(-2, 8);
        const float Hs = Hh, Bs = Bb;
        const bool Switch = Pitch_Evidence_Observe(Hh, Bb, Group, R.Chance(50));
        if (Group < 1 || Group > 3) Check(!Switch && Hh == Hs && Bb == Bs, "unsupported hitgroup is ignored");
        else Check(Finite(Hh) && Finite(Bb) && Hh + Bb <= 8.0001f && Hh >= 0.f && Bb >= 0.f, "observe keeps evidence bounded");

        // Raw pitch helpers
        const float A = R.Chance(30) ? R.Wild() : R.Range(-400.f, 400.f), C = A + R.Range(-.8f, .8f);
        Check(Pitch_Key_Matches(A, A), "pitch key reflexive");
        Check(Pitch_Key_Matches(A, C) == Pitch_Key_Matches(C, A) || std::fabs(std::fabs(Wrap360(C - A)) - .36f) < 1e-3f, "pitch key symmetric");
        if (std::fabs(A) < 1000.f) Check(Pitch_Key_Matches(A, A + 360.f), "360 periodic");
        Check(!Pitch_Key_Matches(A, QA::From_Bits(0x7fc00000u)) && !Pitch_Key_Matches(QA::From_Bits(0x7f800000u), A), "non-finite pitch never matches");
        const int F = Pitch_Fake_Family(A);
        Check(F >= 0 && F <= 3, "fake family in [0,3]");
        if (std::fabs(A) < 1e5f) Check(Pitch_Fake_Family(A) == Pitch_Fake_Family(A + 360.f) || std::fabs(std::fabs(Wrap360(A)) - 90.5f) < 1e-2f
            || std::fabs(std::fabs(Wrap360(A)) - 179.5f) < 1e-2f || std::fabs(std::fabs(Wrap360(A)) - 180.f) < 1e-2f, "family is 360 periodic");
        Check(Pitch_Family_Matches(A, A), "family match reflexive");
        // Real pitches (-90..90) never fall in a fake family
        const float Real = R.Range(-90.f, 90.f);
        Check(Pitch_Fake_Family(Real) == 0, "real pitch is family 0", (long)Real);
        Check(Pitch_Fake_Family(QA::From_Bits(0x7fc00000u)) == 0 && Pitch_Fake_Family(QA::From_Bits(0xff800000u)) == 0, "non-finite pitch family 0");
        Check(Pitch_Feedback_Matches(A, A + R.Range(-.49f, .49f)) , "feedback within half a degree");
        Check(!Pitch_Feedback_Matches(A, QA::From_Bits(0x7f800001u)), "NaN feedback rejected");

        // Roll
        const float Roll = R.Chance(80) ? R.Wild() : R.Non_Finite();
        const float RV = Anti_Aim_Roll_Value(Roll);
        Check(Finite(RV) && RV >= -45.f && RV <= 45.f, "roll in [-45,45]");
        if (!Finite(Roll)) Check(RV == 0.f, "non-finite roll is 0");
        const float Sp = R.Chance(70) ? R.Wild() : R.Non_Finite();
        const float SS = Combat_Sanitize_Weapon_Spread(Sp);
        Check(Finite(SS) && SS >= 0.f, "spread sanitized");
        if (Finite(Sp) && Sp >= 0.f) Check(SS == Sp, "valid spread kept");

        // Spread rotation
        const float Sx = R.Chance(70) ? R.Range(-1.5f, 1.5f) : R.Chance(50) ? R.Wild() : R.Non_Finite();
        const float Fz = R.Chance(70) ? R.Range(-1.5f, 1.5f) : R.Chance(50) ? R.Wild() : R.Non_Finite();
        float Rot[2] = {0.f, 0.f};
        Combat_Compute_Spread_Rotation(Sx, Fz, Rot);
        Check(Finite(Rot[0]) && Finite(Rot[1]) && Rot[0] > 0.f, "spread rotation finite and positive");
        Check(std::fabs(Rot[1]) <= 1.0001f, "spread rotation z bounded", (long)(Rot[1] * 1000));
    }
    // Compress_Angle_Signed: stays within one quantum of the input modulo 360
    for (int i = 0; i < 200000; ++i)
    {
        const float V = R.Chance(70) ? R.Range(-1000.f, 1000.f) : R.Range(-1e6f, 1e6f);
        const float S = Compress_Angle_Signed(V);
        Check(Finite(S) && S > -360.f && S < 360.f, "signed compress within (-360,360)");
        const float Quantum = 360.f / 65536.f;
        Check(std::fabs(Wrap360(S - V)) <= Quantum + std::fabs(V) * 2e-7f + 1e-3f, "signed compress within a quantum mod 360", (long)(V * 10));
        if (V < 0.f && V < -Quantum) Check(S <= 0.f, "negative stays negative");
        if (V >= 0.f) Check(S >= 0.f, "non-negative stays non-negative");
    }
    // Pitch_Slot_Replace against a reference
    for (int i = 0; i < 50000; ++i)
    {
        const int Count = R.Int(1, 8);
        int Seen[8], Arm[8]; float Heads[8], Bodies[8];
        for (int k = 0; k < 8; ++k) { Seen[k] = R.Int(0, 20); Arm[k] = R.Int(-1, 2); Heads[k] = R.Chance(50) ? 0.f : R.Range(0.f, 3.f); Bodies[k] = R.Chance(50) ? 0.f : R.Range(0.f, 3.f); }
        for (int keep = 0; keep < 2; ++keep)
        {
            const int Got = Pitch_Slot_Replace(Seen, Arm, Heads, Bodies, Count, keep != 0);
            Check(Got >= 0 && Got < Count, "slot index in range", Got);
            auto Rank = [&](int k) { return !keep ? 0 : Arm[k] != 0 ? 2 : (Heads[k] + Bodies[k] > 0.f ? 1 : 0); };
            for (int k = 0; k < Count; ++k) Check(Rank(Got) < Rank(k) || (Rank(Got) == Rank(k) && Seen[Got] <= Seen[k]), "slot is the best victim", k);
        }
    }
    Check(Pitch_Slot_Replace(nullptr, nullptr, nullptr, nullptr, 0, true) == 0, "no slots -> 0");
    // Jitter model
    for (int i = 0; i < 20000; ++i)
    {
        int Streak = R.Int(0, 16); float Avg = R.Range(0.f, 180.f);
        for (int k = 0; k < 40; ++k)
        {
            Resolver_Update_Jitter(R.Int(0, 2), R.Range(-360.f, 360.f), Streak, Avg);
            Check(Streak >= 0 && Streak <= 16 && Finite(Avg), "jitter streak bounded");
        }
        const float Pr = Resolver_Jitter_Prior(R.Wild(), R.Int(0, 2), R.Int(-1, 20), 0.f, R.Range(-2.f, 6.f));
        Check(Finite(Pr) && Pr >= 0.f && Pr <= .07f + 1e-6f, "jitter prior in [0,.07]");
        const float Lf = R.Range(0.f, 1.2f), Rf = R.Range(0.f, 1.2f);
        const int Side = Resolver_Wall_Edge_Side(Lf, Rf);
        Check(Side >= -1 && Side <= 1 && Side == -Resolver_Wall_Edge_Side(Rf, Lf), "wall edge side antisymmetric");
        const float Head[3] = {R.Wild(), R.Wild(), 0.f}, Center[3] = {R.Wild(), R.Wild(), 0.f}, Dir[2] = {R.Range(-1.f, 1.f), R.Range(-1.f, 1.f)};
        const float Fp = Resolver_Freestand_Cold_Prior(Head, Center, Dir, R.Int(-1, 1), R.Range(-2.f, 6.f));
        Check(Finite(Fp) && Fp >= 0.f && Fp <= .055f + 1e-6f, "freestand prior in [0,.055]");
        Check(Resolver_Freestand_Cold_Prior(nullptr, Center, Dir, 1, 0.f) == 0.f && Resolver_Freestand_Cold_Prior(Head, nullptr, Dir, 1, 0.f) == 0.f
            && Resolver_Freestand_Cold_Prior(Head, Center, nullptr, 1, 0.f) == 0.f, "null vectors -> 0");
    }
    // Weapon_Spread_Sample caching
    for (int i = 0; i < 5000; ++i)
    {
        Weapon_Spread_Sample S; int Reads = 0;
        const float V = R.Chance(30) ? R.Non_Finite() : R.Chance(20) ? -R.Unit() : R.Unit();
        auto Read = [&]() { ++Reads; return V; };
        const bool Good = Finite(V) && V >= 0.f;
        S.Get(true, Read); S.Get(true, Read); S.Get(false, Read);
        Check(Reads == (Good ? 2 : 3), "cached spread read count", Reads);
        Check(S.Known == Good, "Known only for a sane spread");
    }
}

// ---------------------------------------------------------------------------------------------------------------
static void Weapon_Aim(QA::Rng& R)
{
    for (int i = 0; i < 2000; ++i)
    {
        Weapon_Aim_Result W;
        for (int k = 0; k < 400; ++k)
        {
            W.Observe(R.Chance(40), std::fabs(R.Chance(80) ? R.Range(0.f, 150.f) : R.Wild()), R.Chance(25), R.Chance(5), R.Chance(20));
            Check(Finite(W.Head_Shots) && Finite(W.Body_Shots) && W.Head_Shots >= 0.f && W.Body_Shots >= 0.f, "shot counters sane");
            Check(W.Head_Shots + W.Body_Shots <= 30.001f, "weapon evidence halves above 30");
            Check(W.Head_Misses >= 0 && W.Head_Misses <= 1000, "miss streak bounded", W.Head_Misses);
        }
        // Body-mode decision is consistent with its inputs
        Check(!Weapon_Aim_Body(true, R.Int(-1, 4), R.Int(0, 9), R.Int(0, 9), W), "head-only never aims the body");
        Check(Weapon_Aim_Body(false, 1, 0, 0, W), "mode 1 always body");
        Check(!Weapon_Aim_Body(false, 0, 99, 0, W) && !Weapon_Aim_Body(false, 9, 99, 0, W), "unknown mode is head");
    }
    Check(Weapon_Aim_Credit(50.f, false, true) == 0.f && Weapon_Aim_Credit(50.f, true, true) == 50.f && Weapon_Aim_Credit(50.f, false, false) == 50.f, "credit rule");
    Check(Weapon_Aim_Resolver_Success(false, true, false) && !Weapon_Aim_Resolver_Success(true, true, false) && Weapon_Aim_Resolver_Success(true, false, true), "success rule");

    static Weapon_Aim_Cache Cache;
    for (int round = 0; round < 50; ++round)
    {
        Cache.Reset();
        std::vector<std::uintptr_t> Keys;
        for (int k = 0; k < 200; ++k)
        {
            const std::uintptr_t Key = R.Chance(5) ? 0 : (std::uintptr_t)R.Int(1, 60);
            const int Player = R.Chance(15) ? R.Int(-3, 70) : R.Int(1, 64);
            Weapon_Aim_Result* Found = Cache.Find(Key, Player);
            const bool Valid = Key != 0 && Player > 0 && Player < 65;
            if (!Valid) { Check(Found == nullptr, "invalid key/player -> null"); continue; }
            if (Found)
            {
                Check(Found == Cache.Find(Key, Player), "same key/player -> same slot");
                Check(Found >= &Cache.Entries[0].Players[0] && Found <= &Cache.Entries[31].Players[64], "slot inside the cache");
                if (std::find(Keys.begin(), Keys.end(), Key) == Keys.end()) Keys.push_back(Key);
            }
            else Check(Keys.size() == 32 && std::find(Keys.begin(), Keys.end(), Key) == Keys.end(), "null only when full of other keys", (long)Keys.size());
        }
        Check(Keys.size() <= 32, "at most 32 buckets");
        Cache.Reset_Player(R.Int(-5, 70));
    }
}

// ---------------------------------------------------------------------------------------------------------------
static void Rays(QA::Rng& R)
{
    for (int i = 0; i < 60000; ++i)
    {
        float M[3][4], Min[3], Max[3];
        Random_Box(R, M, Min, Max, 500.f, .2f);
        float Eye[3] = {R.Range(-600.f, 600.f), R.Range(-600.f, 600.f), R.Range(-600.f, 600.f)};
        float Dir[3] = {R.Range(-1.f, 1.f), R.Range(-1.f, 1.f), R.Range(-1.f, 1.f)};
        float N = std::sqrt(Dir[0] * Dir[0] + Dir[1] * Dir[1] + Dir[2] * Dir[2]);
        if (N < .01f) continue;
        for (float& d : Dir) d /= N;
        // Aim at the box sometimes
        if (R.Chance(60))
        {
            float Target[3];
            for (int a = 0; a < 3; ++a)
            {
                Target[a] = M[a][3];
                for (int l = 0; l < 3; ++l) Target[a] += M[a][l] * R.Range(Min[l], Max[l]);
                Dir[a] = Target[a] - Eye[a];
            }
            N = std::sqrt(Dir[0] * Dir[0] + Dir[1] * Dir[1] + Dir[2] * Dir[2]);
            if (N < .01f) continue;
            for (float& d : Dir) d /= N;
        }
        const float D = Lag_Records_Ray_Box(Eye, Dir, M, Min, Max);
        Check(Finite(D) && (D == -1.f || D >= 0.f), "ray/box distance -1 or >= 0");
        const float Range = R.Chance(50) ? R.Range(1.f, 1500.f) : 1e5f;
        const int Group = R.Int(0, 7);
        const int Groups[1] = {Group};
        float Mins[1][3] = {{Min[0], Min[1], Min[2]}}, Maxs[1][3] = {{Max[0], Max[1], Max[2]}};
        float Mat[1][3][4];
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 4; ++b) Mat[0][a][b] = M[a][b];
        const Head_Ray_Result H = Head_Ray_Trace(Eye, Dir, Range, 1, Groups, Mins, Maxs, Mat);
        Check(H.Valid, "Head_Ray_Trace valid for a unit ray");
        const bool Hit = D >= 0.f && D <= Range;
        if (std::fabs(D - Range) > 1e-2f)
        {
            Check((H.First_Distance >= 0.f) == Hit, "Head_Ray_Trace agrees with Lag_Records_Ray_Box about hit/miss", (long)(D * 100));
            if (Hit && H.First_Distance >= 0.f) Check(std::fabs(H.First_Distance - D) < 1e-2f + D * 1e-4f, "distances agree", (long)(D * 100));
        }
        if (H.First_Distance >= 0.f) Check(H.First_Group == Group && (Group != 1 || H.Head_Distance == H.First_Distance), "group bookkeeping");
        // A point inside the box is hit at distance 0 whatever the direction
        float Inside[3];
        for (int a = 0; a < 3; ++a)
        {
            Inside[a] = M[a][3];
            for (int l = 0; l < 3; ++l) Inside[a] += M[a][l] * (Min[l] + Max[l]) * .5f;
        }
        Check(Lag_Records_Ray_Box(Inside, Dir, M, Min, Max) == 0.f, "ray from the box center starts inside");
    }
    // Invalid shapes
    float Eye[3] = {0, 0, 0}, Ray[3] = {1, 0, 0};
    int Groups[64] = {};
    float Mins[64][3] = {}, Maxs[64][3] = {};
    float Mat[64][3][4] = {};
    for (int c = -2; c < 70; ++c)
    {
        for (auto& b : Maxs) b[0] = b[1] = b[2] = 1.f;
        for (auto& b : Mins) b[0] = b[1] = b[2] = -1.f;
        for (auto& m : Mat) { m[0][0] = m[1][1] = m[2][2] = 1.f; }
        const Head_Ray_Result Rr = Head_Ray_Trace(Eye, Ray, 100.f, c, Groups, Mins, Maxs, Mat);
        Check(Rr.Valid == (c >= 1 && c <= 64), "box count 1..64 only", c);
    }
    float Bad[3] = {2.f, 0.f, 0.f};
    Check(!Head_Ray_Trace(Eye, Bad, 100.f, 1, Groups, Mins, Maxs, Mat).Valid, "non-unit ray rejected");
    Check(!Head_Ray_Trace(Eye, Ray, 0.f, 1, Groups, Mins, Maxs, Mat).Valid && !Head_Ray_Trace(Eye, Ray, -3.f, 1, Groups, Mins, Maxs, Mat).Valid, "non-positive range rejected");
}

static void Offline(QA::Rng& R)
{
    const char* Names[] = {"", "BY Insomnia", "lewai", "nobody at all", "NIGHT1717"};
    const float Angles[] = {-135.f, -90.f, -45.f, 0.f, 45.f, 90.f, 135.f, 180.f, 12.5f};
    for (int i = 0; i < 20000; ++i)
    {
        float List[9]; const int Count = R.Int(-1, 9);
        for (int k = 0; k < 9; ++k) List[k] = Angles[R.Int(0, 8)];
        const int Mode = R.Int(-1, 4);
        const char* Name = R.Chance(5) ? nullptr : Names[R.Int(0, 4)];
        const int Pick = Offline_Resolver_Select(Name, List, Count, Mode);
        Check(Pick >= -1 && Pick < std::max(Count, 0), "offline pick -1 or in range", Pick);
        if (Name == nullptr || Count <= 0 || Mode < 1 || Mode > 3) Check(Pick == -1, "invalid arguments -> -1");
        if (Pick >= 0) Check(Offline_Resolver_Select(Name, List, Count, Mode) == Pick, "offline pick deterministic");
    }
    Check(Offline_Resolver_Select("x", nullptr, 3, 1) == -1, "null angle list");
    for (const char* N : Names) for (float A : Angles)
    {
        const float Mean = Offline_Resolver_Mean(Offline_Resolver_Personal, N, A, .5f, 4.f);
        Check(Finite(Mean) && Mean >= 0.f && Mean <= 1.f, "offline mean in [0,1]");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QA::Rng R(0xBADC0DEu);
    Command_Timing(R);
    Wait_Budget(R);
    Backtrack(R);
    Validation(R);
    Extrapolated(R);
    Height_Arms(R);
    Head_Points(R);
    Angles(R);
    Weapon_Aim(R);
    Rays(R);
    Offline(R);
    return QA::Finish("qa_aim_fuzz");
}
