#pragma once
#include "Defense_History.hpp"
#include <algorithm>
#include <cmath>

struct Defense_Side_Feedback
{
    float Weight[4][2]{};
    float Known = 0.f;
    unsigned int Configuration = 0;

    constexpr void Capture(const Defense_History& history, float time, unsigned int configuration = 0)
    {
        *this = {};
        Configuration = configuration;
        // The event timestamp is an estimate. Preserve ambiguity across the
        // same historical window used by the existing defensive state learner.
        history.Visit(time - .15f, time + .03f, [&](const Defense_Context& context, float weight)
        {
            if (context.Configuration != configuration || !context.Anti_Aim || context.Firing || context.Condition < 0 || context.Condition >= 4
                || context.Desync_Side < 0 || context.Desync_Side >= 2) return;
            Weight[context.Condition][context.Desync_Side] += weight;
            Known += weight;
        });
        Known = std::clamp(Known, 0.f, 1.f);
    }
};

// Learn the final signed desync target, after Pose_Break and magnitude selection.
// A base angle before random mirroring does not identify the side actually used.
struct Defense_Side_Learner
{
    struct Outcome { float Shots = 0.f; float Risk = 0.f; float Heads = 0.f; };
    Outcome Results[65][4][2]{};

    void Reset() { for (auto& enemy : Results) for (auto& state : enemy) for (auto& side : state) side = {}; }
    void Reset_Enemy(int enemy)
    {
        if (enemy <= 0 || enemy >= 65) return;
        for (auto& state : Results[enemy]) for (auto& side : state) side = {};
    }
    constexpr void Observe(int enemy, const Defense_Side_Feedback& feedback, bool head, bool fatal, int damage)
    {
        if (enemy <= 0 || enemy >= 65) return;
        const float risk = head || fatal ? 1.f : .35f * std::clamp(damage / 100.f, 0.f, 1.f);
        for (int target : {0, enemy})
            for (int condition = 0; condition < 4; ++condition)
            {
                for (int side = 0; side < 2; ++side)
                {
                    auto& row = Results[target][condition][side];
                    const float weight = feedback.Weight[condition][side];
                    row.Shots += weight;
                    row.Risk += weight * risk;
                    row.Heads += weight * (head ? 1.f : 0.f);
                }
                auto* rows = Results[target][condition];
                if (rows[0].Shots + rows[1].Shots > (target ? 64.f : 128.f))
                    for (int side = 0; side < 2; ++side)
                    {
                        rows[side].Shots *= .5f;
                        rows[side].Risk *= .5f;
                        rows[side].Heads *= .5f;
                    }
            }
    }
    constexpr float Positive_Probability(int enemy, int condition, bool* ready = nullptr) const
    {
        if (ready) *ready = false;
        if (enemy < 0 || enemy >= 65 || condition < 0 || condition >= 4) return .5f;
        const auto* personal = Results[enemy][condition];
        const auto* pool = Results[0][condition];
        const bool personal_ready = enemy && personal[0].Shots >= 3.f && personal[1].Shots >= 3.f;
        const bool pool_ready = pool[0].Shots >= 3.f && pool[1].Shots >= 3.f;
        if (!personal_ready && !pool_ready)
        {
            // Short duels may never supply three weighted outcomes per side.
            // Symmetric Beta(1,4) shrinkage allows a small early response.
            // Unknown and firing history contributes no weight through Capture.
            const float total = personal[0].Shots + personal[1].Shots;
            if (total <= 0.f) return .5f;
            if (ready) *ready = true;
            const float negative = (personal[0].Risk + 1.f) / (personal[0].Shots + 5.f);
            const float positive = (personal[1].Risk + 1.f) / (personal[1].Shots + 5.f);
            const float confidence = std::clamp(total * .5f, 0.f, 1.f);
            return .5f + .10f * confidence * std::clamp((negative - positive) * 4.f, -1.f, 1.f);
        }
        if (ready) *ready = true;
        float mean[2], variance[2];
        for (int side = 0; side < 2; ++side)
        {
            const float prior = (pool[side].Risk + 1.f) / (pool[side].Shots + 5.f);
            const float total = personal_ready ? personal[side].Shots + 6.f : pool[side].Shots + 5.f;
            mean[side] = personal_ready ? (personal[side].Risk + 6.f * prior) / total : prior;
            variance[side] = mean[side] * (1.f - mean[side]) / (total + 1.f);
        }
        const float uncertainty = std::sqrt(variance[0] + variance[1] + 1e-6f);
        // Each side retains at least a one-in-four chance. No deterministic
        // flip after damage, alternating cycle, or untried-state lock-in.
        return .5f + .25f * std::clamp((mean[0] - mean[1]) / uncertainty, -1.f, 1.f);
    }
    float Choose(int enemy, int condition, float inherited, unsigned int random) const
    {
        bool ready = false;
        const float probability = Positive_Probability(enemy, condition, &ready);
        if (!ready || std::fabs(inherited) < 45.f) return inherited;
        const float draw = static_cast<float>((random >> 8) * (1.0 / 16777216.0));
        return std::copysign(std::fabs(inherited), draw < probability ? 1.f : -1.f);
    }
};
