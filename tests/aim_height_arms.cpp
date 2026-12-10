#include "../src/aim/Aim_Height_Arms.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>

static void Check(bool Ok, const char* Reason)
{
    if (!Ok)
    {
        std::printf("FAIL: %s\n", Reason);
        std::exit(1);
    }
}

// Small deterministic generator so the simulations repeat
static std::uint32_t Seed = 12345u;
static float Uniform()
{
    Seed = Seed * 1664525u + 1013904223u;
    return static_cast<float>(Seed >> 8) / 16777216.f;
}

// Runs Shots results against an enemy whose head-hit chance per arm is Rates; returns the share of shots each arm got
static void Simulate(Aim_Height_Arms& Learner, int Player, int Class, const float* Rates, int Shots, int* Used)
{
    for (int Index = 0; Index < Shots; ++Index)
    {
        const int Arm = Learner.Arm(Player, Class);
        ++Used[Arm];
        Learner.Learn(Player, Class, Arm, Uniform() < Rates[Arm]);
    }
}

int main()
{
    // A small score advantage must not bypass the intended hysteresis margin.
    {
        Aim_Height_Arms Sim;
        Sim.Shots[3][1][0]=7.f; Sim.Heads[3][1][0]=2.f;
        const float current=Sim.Score(3,1,0,7.f), challenger=Sim.Score(3,1,1,7.f);
        Check(challenger>current && challenger-current<Aim_Height_Arms::Switch_Margin,"near-tie exercises margin");
        Check(Sim.Choose(3,1)==0,"near-tie keeps the current height");
        Sim.Shots[3][1][0]=9.f;
        Check(Sim.Choose(3,1)!=0,"a material advantage can still change height");
    }
    // Heights: the configured one first, then 0.15 and 0.35 lower, never below 0.15, bad values fall back to 0.9
    Check(std::fabs(Aim_Height_Arms::Height(0, 0.9f) - 0.90f) < 1e-5f, "arm 0 is the configured height");
    Check(std::fabs(Aim_Height_Arms::Height(1, 0.9f) - 0.75f) < 1e-5f, "arm 1");
    Check(std::fabs(Aim_Height_Arms::Height(2, 0.9f) - 0.55f) < 1e-5f, "arm 2");
    Check(Aim_Height_Arms::Height(2, 0.3f) >= 0.15f, "never below 0.15");
    Check(std::fabs(Aim_Height_Arms::Height(0, 7.f) - 0.9f) < 1e-5f, "out of range falls back");
    volatile std::uint32_t Bits = 0x7FC00000u; float Nan; std::uint32_t Copy = Bits; std::memcpy(&Nan, &Copy, 4);
    Check(std::fabs(Aim_Height_Arms::Height(0, Nan) - 0.9f) < 1e-5f, "NaN configured falls back");
    Check(std::fabs(Aim_Height_Arms::Height(99, 0.9f) - 0.55f) < 1e-5f && std::fabs(Aim_Height_Arms::Height(-4, 0.9f) - 0.90f) < 1e-5f, "arm index is clamped");

    // Pitch classes
    Check(Aim_Height_Arms::Class_Of(90.f) == 1 && Aim_Height_Arms::Class_Of(-90.f) == 1 && Aim_Height_Arms::Class_Of(60.f) == 1, "looking up or down is class 1");
    Check(Aim_Height_Arms::Class_Of(0.f) == 0 && Aim_Height_Arms::Class_Of(59.9f) == 0 && Aim_Height_Arms::Class_Of(Nan) == 0, "level and NaN are class 0");

    // A fresh enemy aims exactly as before
    Aim_Height_Arms Learner;
    for (int Player = 1; Player < 65; ++Player)
        for (int Class = 0; Class < 2; ++Class)
            Check(Learner.Arm(Player, Class) == 0, "every enemy starts on the configured height");

    // Bad indices are ignored
    Check(!Learner.Learn(0, 1, 0, true) && !Learner.Learn(65, 1, 0, true) && !Learner.Learn(3, 2, 0, true) && !Learner.Learn(3, 1, 3, true) && !Learner.Learn(3, -1, 0, true), "invalid learn arguments change nothing");
    Check(Learner.Arm(0, 0) == 0 && Learner.Arm(70, 0) == 0 && Learner.Arm(3, 5) == 0, "invalid lookups give arm 0");

    // An enemy for whom the lowest arm is clearly better ends up there
    {
        Aim_Height_Arms Sim; int Used[3] = {};
        const float Rates[3] = {0.12f, 0.25f, 0.55f};
        Simulate(Sim, 5, 1, Rates, 400, Used);
        Check(Sim.Arm(5, 1) == 2, "learns that the lowest height is best for this enemy");
        Check(Used[2] > Used[0] * 2 && Used[2] > Used[1], "most shots go to the best arm");
        Check(Sim.Arm(5, 0) == 0, "the other pitch class of the same enemy is untouched");
        Check(Sim.Arm(6, 1) == 0, "other enemies are untouched");
    }

    // An enemy for whom the configured height is best stays on it, and exploration stays modest
    {
        Aim_Height_Arms Sim; int Used[3] = {};
        const float Rates[3] = {0.40f, 0.20f, 0.12f};
        Simulate(Sim, 7, 1, Rates, 400, Used);
        Check(Used[0] > 250, "keeps the configured height when it is best");
        Check(Sim.Arm(7, 1) == 0, "ends on the configured height");
    }

    // No arm is better: the configured height keeps most shots and exploration stays bounded
    {
        Aim_Height_Arms Sim; int Used[3] = {};
        const float Rates[3] = {0.25f, 0.25f, 0.25f};
        Simulate(Sim, 9, 1, Rates, 400, Used);
        Check(Used[0] > 160, "equal arms: the configured height keeps the largest share");
        Check(Used[1] + Used[2] < 240, "equal arms: exploration is bounded");
    }

    // r12.9.5 regression (log 17:13: arm 0 -> 1 -> 2 after one miss each): a few misses never move off the configured height
    {
        Aim_Height_Arms Sim;
        for (int Index = 0; Index < 5; ++Index)
        {
            Check(!Sim.Learn(3, 1, Sim.Arm(3, 1), false), "no switch before six results on the configured height");
            Check(Sim.Arm(3, 1) == 0, "still on the configured height");
        }
    }

    // Latest log: arm 0 had 2/10, then arm 1 was abandoned after its first failure.
    // A newly selected arm receives the same evidence floor as the initial arm.
    {
        Aim_Height_Arms Sim;
        Sim.Shots[3][1][0]=10.f; Sim.Heads[3][1][0]=2.f; Sim.Current[3][1]=1;
        Check(!Sim.Learn(3,1,1,false) && Sim.Arm(3,1)==1,"logged one-result cascade is rejected");
        Sim.Reset(3);
        Sim.Shots[3][1][0]=10.f; Sim.Current[3][1]=1;
        for(int i=0;i<5;++i)
        {
            Check(!Sim.Learn(3,1,1,false),"new height retained through its first five qualified results");
            Check(Sim.Arm(3,1)==1,"one poor result cannot skip the new height");
        }
        Check(Sim.Learn(3,1,1,false) && Sim.Arm(3,1)==2,"six poor results allow the next height");
        Sim.Learn(3,1,1,false); // Delayed result for the old height.
        Check(Sim.Arm(3,1)==2,"late feedback cannot discard an untested current height");
        Check(Sim.Shots[3][1][2]==0.f,"delayed result is not charged to the new height");
        Sim.Reset(3);
        Check(Sim.Qualified[3][1][1]==0 && Sim.Qualified[3][1][2]==0,"reset clears qualified trial counts");
    }

    // A poor new height may return to an already verified better one. A
    // minimum trial must not force shots away from a height known to work.
    {
        Aim_Height_Arms Sim;
        Sim.Shots[3][1][0]=10.f; Sim.Heads[3][1][0]=8.f; Sim.Current[3][1]=1;
        Check(Sim.Learn(3,1,1,false) && Sim.Arm(3,1)==0,"tested better height is immediately available");
        Sim.Qualified[3][1][1]=6; Sim.Shots[3][1][1]=2.f; Sim.Current[3][1]=1;
        Check(Sim.Choose(3,1)==0,"aged evidence does not restart a completed trial");
    }

    // An arm in use is not snapped back to arm 0 when halving drops arm 0 under the evidence minimum
    {
        Aim_Height_Arms Sim;
        Sim.Shots[12][1][0] = 8.f; Sim.Heads[12][1][0] = 0.f;
        Sim.Shots[12][1][1] = 30.f; Sim.Heads[12][1][1] = 15.f;
        Sim.Current[12][1] = 1;
        Sim.Learn(12, 1, 1, true);          // 39 results: no halving yet
        Check(Sim.Arm(12, 1) == 1, "stays on the arm that works");
        for (int Index = 0; Index < 12; ++Index) Sim.Learn(12, 1, 1, Index % 2 == 0);
        Check(Sim.Shots[12][1][0] < 6.f, "the halving brought arm 0 under the minimum");
        Check(Sim.Arm(12, 1) == 1, "the working arm is kept after halving");
    }

    // Evidence ages: a long run on one arm cannot lock the learner out of changing its mind
    {
        Aim_Height_Arms Sim; int Used[3] = {};
        const float Before[3] = {0.45f, 0.10f, 0.10f};
        Simulate(Sim, 11, 1, Before, 300, Used);
        Check(Sim.Arm(11, 1) == 0, "settled on arm 0");
        int Later[3] = {};
        const float After[3] = {0.05f, 0.45f, 0.10f};
        Simulate(Sim, 11, 1, After, 400, Later);
        Check(Later[1] > Later[0], "follows the enemy when his best height changes");
        float Total = 0.f;
        for (int Arm = 0; Arm < 3; ++Arm) Total += Sim.Shots[11][1][Arm];
        Check(Total <= 49.f, "the evidence is halved instead of growing without bound");
    }

    // Learn reports a change of the arm in use and Reset clears it
    {
        Aim_Height_Arms Sim;
        bool Changed = false;
        for (int Index = 0; Index < 8 && !Changed; ++Index) Changed = Sim.Learn(4, 1, Sim.Arm(4, 1), false);
        Check(Changed && Sim.Arm(4, 1) != 0, "six failures in a row move off the first arm");
        Sim.Reset(4);
        Check(Sim.Arm(4, 1) == 0 && Sim.Shots[4][1][0] == 0.f && Sim.Heads[4][1][2] == 0.f, "reset clears the arm and the counters");
        Sim.Learn(8, 0, 0, true); Sim.Learn(9, 0, 0, true);
        Sim.Reset_All();
        Check(Sim.Shots[8][0][0] == 0.f && Sim.Shots[9][0][0] == 0.f, "reset all clears everyone");
        Sim.Reset(0); Sim.Reset(99);
    }

    // A head hit on the current arm keeps it
    {
        Aim_Height_Arms Sim;
        for (int Index = 0; Index < 8; ++Index) Sim.Learn(2, 1, 0, true);
        Check(Sim.Arm(2, 1) == 0, "head hits keep the configured height");
    }

    std::puts("aim_height_arms: all checks passed");
    return 0;
}
