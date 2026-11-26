#pragma once
#include "Offline_Resolver_Model.hpp"
#include <cstring>

template <unsigned int Count>
inline float Offline_Resolver_Mean(const Offline_Resolver_Row (&rows)[Count],
    const char* name, float angle, float prior, float strength)
{
    for (const auto& row : rows)
    {
        if (row.Angle == angle && std::strcmp(row.Name, name) == 0)
            return (row.Hits + prior * strength) / (row.Shots + strength);
    }
    return prior;
}

// Modes match resolver_offline_replay.py. Unsupported configured angles retain the runtime policy.
inline int Offline_Resolver_Select(const char* name, const float* angles, int count, int mode)
{
    if (name == nullptr || angles == nullptr || count <= 0 || mode < 1 || mode > 3)
        return -1;

    int best = -1;
    float best_score = -1.f;
    for (int index = 0; index < count; ++index)
    {
        bool supported = false;
        for (const auto& row : Offline_Resolver_Pooled)
            supported |= row.Angle == angles[index];
        if (!supported) continue;

        float score = Offline_Resolver_Mean(Offline_Resolver_Pooled, "", angles[index], 0.5f, 2.f);
        if (mode == 2)
            score = Offline_Resolver_Mean(Offline_Resolver_Personal, name, angles[index], score, 4.f);
        if (mode == 3)
            score = Offline_Resolver_Mean(Offline_Resolver_Recent, name, angles[index], score, 4.f);
        if (best < 0 || score > best_score || (score == best_score && angles[index] < angles[best]))
        {
            best = index;
            best_score = score;
        }
    }
    return best;
}
