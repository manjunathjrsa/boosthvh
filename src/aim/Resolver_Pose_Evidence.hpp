#pragma once
#include "Boost_Combat_Policy.hpp"
#include <algorithm>
#include <cstring>

// Recent yaw rows use the applied animation pitch. Opposite pitch trials keep
// separate evidence, with the existing broader resolver data as their prior.
struct Resolver_Pose_Evidence
{
    struct Outcome { float Shots = 0.f, Heads = 0.f; };
    Outcome Results[3][Boost_Combat_Policy::Resolver_Contexts][8]{};
    static int Pitch_Band(float pitch) { return pitch < -20.f ? 0 : pitch > 20.f ? 2 : 1; }
    static bool Same_Pose(float first, float second)
    {
        return Combat_Angle_Finite(first) && Combat_Angle_Finite(second) && Pitch_Band(first) == Pitch_Band(second);
    }
    void Reset() { *this = {}; }
    void Observe(float pitch, int context, int angle, bool head)
    {
        if (!Combat_Angle_Finite(pitch) || context < 0 || context >= Boost_Combat_Policy::Resolver_Contexts || angle < 0 || angle >= 8) return;
        auto& row = Results[Pitch_Band(pitch)][context][angle];
        row.Shots += 1.f;
        row.Heads += head ? 1.f : 0.f;
        if (row.Shots > 12.f) { row.Shots *= .5f; row.Heads *= .5f; }
    }
    float Mean(float pitch, int context, int angle, float prior) const
    {
        if (!Combat_Angle_Finite(pitch) || context < 0 || context >= Boost_Combat_Policy::Resolver_Contexts || angle < 0 || angle >= 8) return prior;
        const auto& row = Results[Pitch_Band(pitch)][context][angle];
        return (row.Heads + 2.f * prior) / (row.Shots + 2.f);
    }
};

// Appending hypotheses keeps every old index valid. Existing persistent files
// already reserve 32 columns, so an exact prefix needs no file-layout change.
inline bool Resolver_Angles_Prefix_Compatible(const char* stored, const char* current)
{
    const size_t size = std::strlen(stored);
    return size > 0 && std::strncmp(stored, current, size) == 0
        && (current[size] == 0 || current[size] == ',');
}
