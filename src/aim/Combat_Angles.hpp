#pragma once

#include <cmath>
#include <cstring>
#include <cstdint>

// A few old head hits must not keep a pitch hypothesis alive indefinitely after
// the opponent changes settings. Keep only the six latest meaningful contacts.
struct Combat_Pitch_Evidence
{
    unsigned int Head_Bits = 0;
    int Samples = 0;
    constexpr void Observe(bool head)
    {
        Head_Bits = ((Head_Bits << 1) | (head ? 1u : 0u)) & 63u;
        if (Samples < 6) ++Samples;
    }
    constexpr int Heads() const
    {
        int heads = 0;
        for (int bit = 0; bit < Samples; ++bit) heads += (Head_Bits >> bit) & 1u;
        return heads;
    }
    constexpr int Bodies() const { return Samples - Heads(); }
    constexpr bool Change_Pitch() const { return Bodies() >= 3 && Heads() * 3 < Bodies(); }
};

// Exact head-only equivalent of a nearest-hitbox sweep. Head misses need no
// body intersections; hits retain the original hitbox-order rule for ties.
template <typename Group, typename Intersect>
constexpr bool Combat_Head_First(int count, Group group, Intersect intersect, float& distance)
{
    int head = -1;
    float nearest = 1e30f;
    for (int index = 0; index < count; ++index)
    {
        if (group(index) != 1) continue;
        const float hit = intersect(index);
        if (hit >= 0.f && hit < nearest) { nearest = hit; head = index; }
    }
    if (head < 0) return false;
    for (int index = 0; index < count; ++index)
    {
        const int kind = group(index);
        if (kind == -1 || kind == 1) continue;
        const float hit = intersect(index);
        if (hit >= 0.f && (hit < nearest || (hit == nearest && index < head))) return false;
    }
    distance = nearest;
    return true;
}

struct Anti_Aim_Group_Base
{
    float Yaw;
    float Offset;
    unsigned int Last_Command;
    bool Active;

    constexpr bool Begins(unsigned int command, int choked) const
    {
        return !Active || choked == 0 || command != Last_Command + 1u;
    }
    constexpr bool Read(unsigned int command, int choked, float& yaw, float& offset) const
    {
        if (Begins(command, choked)) return false;
        yaw = Yaw; offset = Offset;
        return true;
    }
    constexpr void Apply(unsigned int command, int choked, bool sent, float& yaw, float& offset)
    {
        if (Begins(command, choked))
        {
            Yaw = yaw;
            Offset = offset;
        }
        yaw = Yaw;
        offset = Offset;
        Last_Command = command;
        Active = !sent;
    }
};

inline bool Combat_Angle_Finite(float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    volatile std::uint32_t observed = bits;
    return (observed & 0x7f800000u) != 0x7f800000u;
}

inline bool Pitch_Feedback_Matches(float used, float current)
{
    return Combat_Angle_Finite(used) && Combat_Angle_Finite(current) && std::fabs(used - current) < 0.5f;
}

// Network eye pitch is quantized. A stable fake value can move by one or two
// encoded steps and must keep the same learned arm; exact float equality loses
// that feedback. Keep the anchor fixed so a genuinely changing real pitch
// cannot walk indefinitely through the same slot.
inline bool Pitch_Key_Matches(float stored, float current)
{
    if (!Combat_Angle_Finite(stored) || !Combat_Angle_Finite(current)) return false;
    return std::fabs(std::remainder(current - stored, 360.f)) <= 0.36f;
}

// Inspect bits because the release build assumes finite floating-point inputs.
inline float Anti_Aim_Roll_Value(float requested)
{
    std::uint32_t bits;
    std::memcpy(&bits, &requested, sizeof(bits));
    if ((bits & 0x7f800000u) == 0x7f800000u) return 0.f;
    // Stay away from a 90-degree roll, where horizontal right can collapse.
    return requested < -45.f ? -45.f : (requested > 45.f ? 45.f : requested);
}
