#pragma once

#include "Defense_History.hpp"
#include "../prediction/Prediction_Timing.hpp"
#include <cstdint>
#include <initializer_list>

enum class Classic_Defense_Cohort { Unknown, Standing, Walking, Ducking, Air, Firing, Count };

inline const char* Classic_Defense_Cohort_Name(Classic_Defense_Cohort cohort)
{
    switch (cohort)
    {
    case Classic_Defense_Cohort::Standing: return "standing";
    case Classic_Defense_Cohort::Walking: return "walking";
    case Classic_Defense_Cohort::Ducking: return "ducking";
    case Classic_Defense_Cohort::Air: return "air";
    case Classic_Defense_Cohort::Firing: return "firing";
    default: return "unknown/mixed";
    }
}

inline Classic_Defense_Cohort Classic_Defense_Classify(const Defense_Context& context)
{
    if (!context.Classic || context.Movement < 0 || context.Movement > 3)
        return Classic_Defense_Cohort::Unknown;
    if (context.Firing) return Classic_Defense_Cohort::Firing;
    return static_cast<Classic_Defense_Cohort>(context.Movement + 1);
}

// Capture once at the first event, before a later command can change the pose.
// Whole-window agreement is required for each field independently. Duration
// weights describe timing coverage, not a probability of the enemy's rewind.
struct Classic_Defense_Feedback
{
    unsigned int Configuration = 0;
    float Coverage = 0.f, Side_Coverage = 0.f, Pitch_Coverage = 0.f;
    float Start = 0.f, End = 0.f;
    float Side = 0.f;
    float Pitch_Weight[2]{}; // Historical up/down duration; never normalized over missing time.
    int Pitch_Down = -1;
    bool Side_Known = false, Pitch_Known = false;
    Classic_Defense_Cohort Cohort = Classic_Defense_Cohort::Unknown;

    void Capture(const Defense_History& history, float start, float end, unsigned int configuration)
    {
        *this = {};
        Configuration = configuration;
        Start = start; End = end;
        if (!Prediction_Time_Finite(start) || !Prediction_Time_Finite(end) || end <= start) return;
        bool side_mixed = false, pitch_mixed = false, cohort_mixed = false;
        auto cohort = Classic_Defense_Cohort::Unknown;
        history.Visit(start, end, [&](const Defense_Context& context, float weight)
        {
            if (context.Configuration != configuration || !context.Classic) return;
            Coverage += weight;
            const auto state = Classic_Defense_Classify(context);
            if (cohort == Classic_Defense_Cohort::Unknown) cohort = state;
            else if (state != cohort) cohort_mixed = true;
            if (state == Classic_Defense_Cohort::Unknown) cohort_mixed = true;
            if (context.Firing || state == Classic_Defense_Cohort::Unknown) return;
            if (context.Classic_Side == -1.f || context.Classic_Side == 1.f)
            {
                Side_Coverage += weight;
                if (Side == 0.f) Side = context.Classic_Side;
                else if (Side != context.Classic_Side) side_mixed = true;
            }
            if (context.Classic_Pitch_Down == 0 || context.Classic_Pitch_Down == 1)
            {
                Pitch_Coverage += weight;
                Pitch_Weight[context.Classic_Pitch_Down] += weight;
                if (Pitch_Down == -1) Pitch_Down = context.Classic_Pitch_Down;
                else if (Pitch_Down != context.Classic_Pitch_Down) pitch_mixed = true;
            }
        });
        constexpr float Complete = .9999f; // float rounding only; no majority vote.
        Side_Known = Side_Coverage >= Complete && !side_mixed;
        Pitch_Known = Pitch_Coverage >= Complete && !pitch_mixed;
        if (Coverage >= Complete && !cohort_mixed) Cohort = cohort;
    }
};

struct Classic_Defense_Statistics
{
    struct Row
    {
        unsigned int Observations = 0, Hurts = 0, Heads = 0, Deaths = 0;
        unsigned int Side_Learned = 0, Pitch_Learned = 0;
        std::uint64_t Damage = 0;
    };
    static constexpr int Cohorts = static_cast<int>(Classic_Defense_Cohort::Count);
    Row Rows[65][Cohorts]{}; // row zero is the session pool; others are opponent slots.

    void Reset() { *this = {}; }
    void Reset_Enemy(int enemy)
    {
        if (enemy > 0 && enemy < 65) for (auto& row : Rows[enemy]) row = {};
    }
    void Observe(int enemy, Classic_Defense_Cohort cohort, bool hurt, bool head, int damage,
        bool side_learned, bool pitch_learned)
    {
        const int state = static_cast<int>(cohort);
        if (enemy <= 0 || enemy >= 65 || state < 0 || state >= Cohorts) return;
        for (int target : {0, enemy})
        {
            auto& row = Rows[target][state];
            ++row.Observations;
            row.Hurts += hurt;
            row.Heads += hurt && head;
            row.Damage += hurt && damage > 0 ? static_cast<unsigned int>(damage) : 0u;
            row.Side_Learned += side_learned;
            row.Pitch_Learned += pitch_learned;
        }
    }
    // Count player_death separately: a later death must not create a second
    // shot observation or duplicate the preceding player_hurt's damage.
    void Death(int enemy, Classic_Defense_Cohort cohort)
    {
        const int state = static_cast<int>(cohort);
        if (enemy <= 0 || enemy >= 65 || state < 0 || state >= Cohorts) return;
        ++Rows[0][state].Deaths;
        ++Rows[enemy][state].Deaths;
    }
};
