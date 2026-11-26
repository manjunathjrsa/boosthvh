#pragma once
#include "Defense_History.hpp"
#include <algorithm>
#include <cmath>

constexpr bool Anti_Aim_Pattern_Feedback_Eligible(const Defense_Context& context)
{
    return context.Anti_Aim && !context.Firing && context.Choked >= 3 && context.Desync_Commands >= 3
        && context.Condition >= 0 && context.Condition < 4 && context.Pattern_Arm >= 0 && context.Pattern_Arm < 4;
}

struct Anti_Aim_Pattern_Feedback
{
    float Weight[4][4]{};
    float Known = 0.f;
    constexpr void Capture(const Defense_History& history, float time, int family = 10)
    {
        *this = {};
        history.Visit(time - .15f, time + .03f, [&](const Defense_Context& context, float weight)
        {
            if (!Anti_Aim_Pattern_Feedback_Eligible(context) || context.Pattern_Family != family) return;
            Weight[context.Condition][context.Pattern_Arm] += weight;
            Known += weight;
        });
        Known = std::clamp(Known, 0.f, 1.f);
    }
    constexpr void Capture_Exposure(const Defense_History& history, float time)
    {
        *this = {};
        history.Visit(time - .15f, time + .03f, [&](const Defense_Context& context, float weight)
        {
            if (!Defense_Exposure_Eligible(context)) return;
            Weight[context.Condition][context.Exposure_Arm] += weight;
            Known += weight;
        });
        Known = std::clamp(Known, 0.f, 1.f);
    }
};

// Incoming-shot evidence is attributed through the historical packet-group choice.
struct Anti_Aim_Adaptive
{
    struct Outcome { float Shots = 0.f; float Heads = 0.f; };
    Outcome Results[65][4][4]{};

    void Reset() { for (auto& enemy : Results) for (auto& state : enemy) for (auto& arm : state) arm = {}; }
    void Reset_Enemy(int enemy)
    {
        if (enemy <= 0 || enemy >= 65) return;
        for (auto& state : Results[enemy]) for (auto& arm : state) arm = {};
    }
    void Observe(int enemy, int condition, int arm, float shots, float heads)
    {
        if (enemy <= 0 || enemy >= 65 || condition < 0 || condition >= 4 || arm < 0 || arm >= 4) return;
        for (int target : {0, enemy})
        {
            auto& evidence = Results[target][condition][arm];
            evidence.Shots += shots;
            evidence.Heads += heads;
            float total = 0.f;
            for (const auto& option : Results[target][condition]) total += option.Shots;
            if (total > 64.f)
                for (auto& option : Results[target][condition]) { option.Shots *= .5f; option.Heads *= .5f; }
        }
    }
    constexpr void Observe(int enemy, const Anti_Aim_Pattern_Feedback& feedback, bool head)
    {
        if (enemy <= 0 || enemy >= 65) return;
        for (int target : {0, enemy})
            for (int condition = 0; condition < 4; ++condition)
            {
                float total = 0.f;
                for (int arm = 0; arm < 4; ++arm)
                {
                    auto& row = Results[target][condition][arm];
                    const float weight = feedback.Weight[condition][arm];
                    row.Shots += weight;
                    row.Heads += head ? weight : 0.f;
                    total += row.Shots;
                }
                if (total > 64.f)
                    for (auto& row : Results[target][condition]) { row.Shots *= .5f; row.Heads *= .5f; }
            }
    }
    int Select(int enemy, int condition, unsigned int random) const
    {
        enemy = std::clamp(enemy, 0, 64);
        condition = std::clamp(condition, 0, 3);
        float total = 0.f;
        for (const auto& option : Results[enemy][condition]) total += option.Shots;
        if (total < 8.f) enemy = 0;
        total = 0.f;
        for (const auto& option : Results[enemy][condition]) total += option.Shots;
        // One in four choices samples independently to keep observing alternatives.
        if ((random & 3u) == 0u) return (random >> 2) % 4u;
        const int first = (random >> 2) % 4u;
        int best = first;
        float lowest = 1e9f;
        for (int step = 0; step < 4; ++step)
        {
            int arm = (first + step) % 4;
            const auto& option = Results[enemy][condition][arm];
            float mean = ((std::min)(option.Heads, option.Shots) + 1.f) / (option.Shots + 4.f);
            float score = mean - .12f * std::sqrt(std::log(total + 2.f) / (option.Shots + 1.f));
            if (score < lowest) { lowest = score; best = arm; }
        }
        return best;
    }
};
