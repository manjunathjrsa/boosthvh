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

// r10 (Classic_Fake_Up): the user command's 16-bit quantization without the wrap into 0-360, so a negative pitch
// stays negative. Compress_Angle (Copy_Command.hpp) turned -180.0055 into 179.9945, which the server clamps down (+90);
// sent as -180.0055 it clamps up (-90), while every other client still receives it mod 360 (about 179.91).
inline float Compress_Angle_Signed(float value)
{
    const float wrapped = ((int)(value / 360.f * 65536) & 65535) * (360.f / 65536);
    return value < 0.f && wrapped > 0.f ? wrapped - 360.f : wrapped;
}

// r9 (Pitch_Arm_Keep): the pitch slot a new network value takes. Keep false is the old rule: the least recently seen.
// Learned arms were lost at round starts (of 13 switches to -90 at 179.91 in the 27-29 Nov logs, 6 went back to the
// network value, each right after "local spawn"): in freeze time his real pitch arrives as a new value nearly every update,
// and four of them pushed out his fake pitch's slot with its arm and hit counts. Keep true: replace a slot with no hits
// first, then one with hits still on its first arm, and one that moved to another arm only when all of them have.
inline int Pitch_Slot_Replace(const int* seen, const int* arm, const float* heads, const float* bodies, int count, bool keep)
{
    int best = 0;
    int best_rank = 3;
    for (int index = 0; index < count; ++index)
    {
        const int rank = !keep ? 0 : arm[index] != 0 ? 2 : (heads[index] + bodies[index] > 0.f ? 1 : 0);
        if (rank < best_rank || (rank == best_rank && seen[index] < seen[best]))
        {
            best = index;
            best_rank = rank;
        }
    }
    return best;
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
