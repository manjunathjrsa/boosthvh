#pragma once
#include "Classic_Defense_Feedback.hpp"
#include <algorithm>

// A head hit arms concealed pitch variation for this opponent and movement
// state. History weights represent timing uncertainty, not known server poses.
struct Classic_Pitch_Defense_Learner
{
    struct Row
    {
        float Shots[2]{}, Heads[2]{};
        float Recent_Shots[2]{}, Recent_Heads[2]{};
        bool Armed = false;
    };
    Row Rows[65][4]{}; // standing, moving, ducking, air

    void Reset() { *this = {}; }
    void Reset_Enemy(int enemy)
    {
        if (enemy > 0 && enemy < 65) for (auto& row : Rows[enemy]) row = {};
    }
    bool Active(int enemy, int movement) const
    {
        return enemy > 0 && enemy < 65 && movement >= 0 && movement < 4 && Rows[enemy][movement].Armed;
    }
    bool Observe(int enemy, const Classic_Defense_Feedback& feedback, bool head)
    {
        const int movement = static_cast<int>(feedback.Cohort) - 1;
        if (enemy <= 0 || enemy >= 65 || movement < 0 || movement >= 4) return false;
        const float up = feedback.Pitch_Weight[0], down = feedback.Pitch_Weight[1];
        if (!Prediction_Time_Finite(up) || !Prediction_Time_Finite(down)
            || up < 0.f || down < 0.f || up + down < .9999f || up + down > 1.0001f) return false;
        auto& row = Rows[enemy][movement];
        // Old outcomes fade within their own condition; one event's evidence
        // totals at most one observation even when it spans both pitch arms.
        for (int arm = 0; arm < 2; ++arm)
        {
            row.Shots[arm] = row.Shots[arm] * .97f + feedback.Pitch_Weight[arm];
            row.Heads[arm] = row.Heads[arm] * .97f + (head ? feedback.Pitch_Weight[arm] : 0.f);
            row.Recent_Shots[arm] = row.Recent_Shots[arm] * .85f + feedback.Pitch_Weight[arm];
            row.Recent_Heads[arm] = row.Recent_Heads[arm] * .85f + (head ? feedback.Pitch_Weight[arm] : 0.f);
        }
        row.Armed |= head;
        return true;
    }
    float Down_Probability(int enemy, int movement) const
    {
        if (!Active(enemy, movement)) return .5f;
        const auto& row = Rows[enemy][movement];
        const float up = (row.Heads[0] + .25f) / (row.Shots[0] + 5.f);
        const float down = (row.Heads[1] + .25f) / (row.Shots[1] + 5.f);
        const float recent_up = (row.Recent_Heads[0] + .25f) / (row.Recent_Shots[0] + 5.f);
        const float recent_down = (row.Recent_Heads[1] + .25f) / (row.Recent_Shots[1] + 5.f);
        return std::clamp(.5f + (up - down) * 1.25f + (recent_up - recent_down) * 2.5f, .30f, .70f);
    }
    bool Choose(int enemy, int movement, bool fallback, unsigned int random) const
    {
        if (!Active(enemy, movement)) return fallback;
        const float draw = static_cast<float>((random >> 8) * (1.0 / 16777216.0));
        return draw < Down_Probability(enemy, movement);
    }
};

// Share one movement classification between group selection and its history.
inline int Classic_Defense_Movement(bool walking_move_type, bool grounded, bool ducking, float speed)
{
    if (!walking_move_type || !Prediction_Time_Finite(speed) || speed < 0.f) return -1;
    if (!grounded) return 3;
    if (ducking) return 2;
    return speed <= 5.f ? 0 : 1;
}
