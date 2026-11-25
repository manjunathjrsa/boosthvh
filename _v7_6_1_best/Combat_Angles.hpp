#pragma once

#include <cmath>
#include <cstring>
#include <cstdint>

struct Anti_Aim_Group_Base
{
    float Yaw;
    float Offset;
    unsigned int Last_Command;
    bool Active;

    void Apply(unsigned int command, int choked, bool sent, float& yaw, float& offset)
    {
        if (!Active || choked == 0 || command != Last_Command + 1u)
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
