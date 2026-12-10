#pragma once

// Learned vertical aim point on the head box, per enemy and per pitch class.
//
// Aim_Height (0.90) puts the head point near the top of the box for every enemy. In the 6 Dec log 52% of the head-aimed
// record hits landed on the chest (87 chest-or-body against 51 head), and for the enemies that look down (pitch arm +-90)
// the point chosen is exactly this height point, because the safe-point coverage does not count there
// (Boost_Combat_Policy::Coverage_Weight). Whether a lower point turns those into head hits or into misses over his head
// depends on the enemy, so it is learned like the pitch arms: three heights, the configured one first, scored on the
// same evidence the resolver angle learner uses (a relevant head-aimed shot: head hit = success, body hit or relevant
// miss = failure). Nothing changes until an enemy has results; the first arm is today's behavior.
//
// Engine-free: Lag_Records.hpp reads the height, Statistics.hpp feeds the results, tests/aim_height_arms.cpp checks it.

#include <algorithm>
#include <cmath>
#include "Combat_Angles.hpp"

struct Aim_Height_Arms
{
    static constexpr int Players = 65;
    static constexpr int Classes = 2;      // 0 level head, 1 looking down (|pitch| >= 60)
    static constexpr int Arms = 3;

    // How far below the configured height each arm aims (0.90 -> 0.90, 0.75, 0.55)
    static constexpr float Offsets[Arms] = {0.f, 0.15f, 0.35f};

    float Shots[Players][Classes][Arms] = {};
    float Heads[Players][Classes][Arms] = {};
    unsigned char Qualified[Players][Classes][Arms] = {};
    signed char Current[Players][Classes] = {};

    static int Class_Of(float Pitch)
    {
        // Bit test, not a comparison: under /fp:fast the compiler may fold NaN comparisons, so a non-finite pitch
        // is decided here and falls to class 0
        return (Combat_Angle_Finite(Pitch) && (Pitch >= 60.f || Pitch <= -60.f)) ? 1 : 0;
    }

    static float Height(int Arm, float Configured)
    {
        const int Index = std::clamp(Arm, 0, Arms - 1);
        // NaN and infinity are rejected by bit test (a comparison guard is folded by /fp:fast and lets NaN through);
        // out-of-range values also end at the default
        const float Base = (Combat_Angle_Finite(Configured) && Configured >= 0.f && Configured <= 1.f) ? Configured : 0.9f;
        return (std::max)(Base - Offsets[Index], 0.15f);
    }

    static bool Valid(int Player, int Class, int Arm)
    {
        return Player > 0 && Player < Players && Class >= 0 && Class < Classes && Arm >= 0 && Arm < Arms;
    }

    int Arm(int Player, int Class) const
    {
        return Valid(Player, Class, 0) ? Current[Player][Class] : 0;
    }

    // Prior head-hit rates, the configured height slightly ahead as the incumbent
    static float Prior(int Arm) { return Arm == 0 ? 0.28f : 0.24f; }

    // r12.9.5: the first version switched after a single result (log 17:13-17:52: "arm 0 0/1 -> now arm 1", then arm 2
    // one result later), so with a 25% base rate most of the shots went to heights nobody had evidence for. Now the
    // configured height keeps every shot until it has Minimum_Evidence results for this enemy and pitch class, the
    // exploration term is smaller, and another arm has to beat the arm in use by Switch_Margin.
    static constexpr float Minimum_Evidence = 6.f;
    static constexpr float Explore_Weight = 0.06f;
    static constexpr float Switch_Margin = 0.04f;
    static constexpr float Prior_Weight = 4.f;

    float Score(int Player, int Class, int Arm, float Total) const
    {
        const float N = Shots[Player][Class][Arm];
        const float Mean = (Heads[Player][Class][Arm] + Prior_Weight * Prior(Arm)) / (N + Prior_Weight);
        return Mean + Explore_Weight * std::sqrt(std::log(Total + 2.f) / (N + 1.f));
    }

    int Choose(int Player, int Class) const
    {
        if (!Valid(Player, Class, 0)) return 0;
        const int In_Use = std::clamp(static_cast<int>(Current[Player][Class]), 0, Arms - 1);
        // Do not cascade through untested heights after one result. Returning
        // to a tested, better height remains allowed. Count trials separately
        // from aged weights so aging cannot restart an exploration trial.
        const bool Tested = Shots[Player][Class][In_Use] >= Minimum_Evidence
            || Qualified[Player][Class][In_Use] >= Minimum_Evidence;
        if (In_Use == 0 && !Tested) return In_Use;
        float Total = 0.f;
        for (int Arm = 0; Arm < Arms; ++Arm) Total += Shots[Player][Class][Arm];
        int Best = In_Use;
        float Best_Score = Score(Player, Class, In_Use, Total) + Switch_Margin;
        for (int Arm = 0; Arm < Arms; ++Arm)
        {
            if (Arm == In_Use) continue;
            if (!Tested && Shots[Player][Class][Arm] < Minimum_Evidence
                && Qualified[Player][Class][Arm] < Minimum_Evidence) continue;
            const float Candidate = Score(Player, Class, Arm, Total);
            if (Candidate > Best_Score + 1e-4f)
            {
                Best_Score = Candidate;
                Best = Arm;
            }
        }
        return Best;
    }

    // One relevant result for the arm that aimed the shot. Returns true when the arm in use changed.
    bool Learn(int Player, int Class, int Arm, bool Head_Hit)
    {
        if (!Valid(Player, Class, Arm)) return false;
        Shots[Player][Class][Arm] += 1.f;
        if (Qualified[Player][Class][Arm] < Minimum_Evidence) ++Qualified[Player][Class][Arm];
        if (Head_Hit) Heads[Player][Class][Arm] += 1.f;

        // He changes his settings: halve the evidence whenever 48 results are on record
        float Total = 0.f;
        for (int Index = 0; Index < Arms; ++Index) Total += Shots[Player][Class][Index];
        if (Total > 48.f)
        {
            for (int Index = 0; Index < Arms; ++Index)
            {
                Shots[Player][Class][Index] *= .5f;
                Heads[Player][Class][Index] *= .5f;
            }
        }

        const int Before = Current[Player][Class];
        Current[Player][Class] = static_cast<signed char>(Choose(Player, Class));
        return Current[Player][Class] != Before;
    }

    void Reset(int Player)
    {
        if (Player <= 0 || Player >= Players) return;
        for (int Class = 0; Class < Classes; ++Class)
        {
            Current[Player][Class] = 0;
            for (int Arm = 0; Arm < Arms; ++Arm)
            {
                Shots[Player][Class][Arm] = 0.f;
                Heads[Player][Class][Arm] = 0.f;
                Qualified[Player][Class][Arm] = 0;
            }
        }
    }

    void Reset_All()
    {
        for (int Player = 1; Player < Players; ++Player) Reset(Player);
    }
};

inline Aim_Height_Arms Aim_Height_Learner;
