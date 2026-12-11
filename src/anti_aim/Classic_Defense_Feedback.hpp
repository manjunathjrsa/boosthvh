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

// r12.9.27: the pitch learner (Classic_Pitch_Learner) only learns from shots at me while I was slow. Shots at me in the
// logs since r12.9.12 (3,728 classic shots, Release/Compitator_Ware_Log.20261207-145822 on), by the speed I had:
//   1000+ u/s  head 4.4% up pitch / 3.9% down (2,430 shots)    600-1000  6.4% / 8.8% (533)
//   under 150  head 14.0% up / 6.6% down (532)                  150-305   15.1% / 40% (111)
// The same two columns in the earlier r12.9.3-r12.9.11 sessions: 1000+ 9.1% / 8.0%, 600-1000 11.2% / 11.3%. Fast, the
// pitch makes no difference (the server does not rewind me to a pose he can aim at), yet each fast head hit counted as
// pitch evidence: of 61 switches since r12.9.12, 30 were triggered by two fast head hits and 21 by one fast and one slow
// hit, so the pitch used while slow (where it does matter) was reset by hits it had nothing to do with (darkniger: 4
// switches in 2.3 minutes, 13:36:47-13:39:04 on 7 December). A window that contains a packet at or above this speed is not pitch evidence.
constexpr float Classic_Pitch_Evidence_Speed = 305.f;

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
    using Global_Row = Defense_Global_Exposure;
    Global_Row Global_Rows[4]{};
    bool Weighted_Capture = false;
    bool Global_Only = true;
    int Pitch_Down = -1;
    // Pitch_Known: the whole window was one pitch AND slow (Classic_Pitch_Evidence_Speed); Pitch_Fast says why not
    bool Side_Known = false, Pitch_Known = false, Pitch_Fast = false;
    Classic_Defense_Cohort Cohort = Classic_Defense_Cohort::Unknown;

    void Capture(const Defense_History& history, float start, float end, unsigned int configuration, bool command_exposure = true)
    {
        *this = {};
        Configuration = configuration;
        Weighted_Capture = true;
        Start = start; End = end;
        if (!Prediction_Time_Finite(start) || !Prediction_Time_Finite(end) || end <= start) return;
        bool side_mixed = false, pitch_mixed = false, cohort_mixed = false, fast = false;
        auto cohort = Classic_Defense_Cohort::Unknown;
        history.Visit(start, end, [&](const Defense_Context& context, float weight)
        {
            if (context.Configuration != configuration || !context.Classic) return;
            Coverage += weight;
            // An unreadable speed is not slow either
            if (!Prediction_Time_Finite(context.Speed) || context.Speed >= Classic_Pitch_Evidence_Speed) fast = true;
            if (!context.Classic_Global_Profile) Global_Only = false;
            const auto state = Classic_Defense_Classify(context);
            if (cohort == Classic_Defense_Cohort::Unknown) cohort = state;
            else if (state != cohort) cohort_mixed = true;
            if (state == Classic_Defense_Cohort::Unknown) cohort_mixed = true;
            // Packet flags remain conservative. Only explicitly staged command
            // evidence may recover eligible AA inside a mixed firing packet.
            if (command_exposure && context.Packet_Command_Summary)
                for (int movement = 0; movement < 4; ++movement)
                {
                    const auto& packet = context.Packet_Global_Rows[movement];
                    auto& row = Global_Rows[movement];
                    row.Mass += weight * packet.Mass;
                    for (int arm = 0; arm < 2; ++arm)
                    {
                        row.Side[arm] += weight * packet.Side[arm];
                        row.Pitch[arm] += weight * packet.Pitch[arm];
                        for (int pitch = 0; pitch < 2; ++pitch)
                            row.Joint[arm][pitch] += weight * packet.Joint[arm][pitch];
                    }
                }
            if (context.Firing || state == Classic_Defense_Cohort::Unknown) return;
            if ((!command_exposure || !context.Packet_Command_Summary)
                && context.Classic_Global_Profile && context.Movement >= 0 && context.Movement < 4)
            {
                auto& row = Global_Rows[context.Movement];
                row.Mass += weight;
                if (context.Classic_Side == -1.f || context.Classic_Side == 1.f)
                    row.Side[context.Classic_Side > 0.f ? 1 : 0] += weight;
                if (context.Classic_Pitch_Down == 0 || context.Classic_Pitch_Down == 1)
                    row.Pitch[context.Classic_Pitch_Down] += weight;
                if ((context.Classic_Side == -1.f || context.Classic_Side == 1.f)
                    && (context.Classic_Pitch_Down == 0 || context.Classic_Pitch_Down == 1))
                    row.Joint[context.Classic_Side > 0.f ? 1 : 0][context.Classic_Pitch_Down] += weight;
            }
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
        Pitch_Fast = fast;
        Pitch_Known = Pitch_Coverage >= Complete && !pitch_mixed && !fast;
        if (Coverage >= Complete && !cohort_mixed) Cohort = cohort;
    }
};

// r12.9.29: the pitch a slow shot at me is evidence for. A per-group pitch draw (Classic_Pitch_Draw_Applies) makes the
// window around a shot span groups of both pitches, so Pitch_Known is false and the learner would never see the very
// shots it matters for. The packet my client sent the shot against is one group's pitch at one speed: when the window is
// not pitch evidence only because it mixed pitches (not because a packet in it was fast), that packet is. Returns -1
// (no evidence), 0 (up) or 1 (down).
inline int Classic_Pitch_Evidence(const Classic_Defense_Feedback& window, bool packet_known, const Defense_Context& packet,
    unsigned int configuration)
{
    if (window.Pitch_Known) return window.Pitch_Down;
    if (window.Pitch_Fast || !packet_known) return -1;
    if (packet.Configuration != configuration || !packet.Classic || packet.Firing) return -1;
    if (!Prediction_Time_Finite(packet.Speed) || packet.Speed >= Classic_Pitch_Evidence_Speed) return -1;
    return packet.Classic_Pitch_Down == 0 || packet.Classic_Pitch_Down == 1 ? packet.Classic_Pitch_Down : -1;
}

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
