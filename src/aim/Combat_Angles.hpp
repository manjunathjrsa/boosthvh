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

// v7.6.19: an alternative pitch arm has to keep reaching him. Contacts alone
// cannot judge it: an arm that turns contacts into misses produces no contacts,
// so v7.6.18 kept -90 for up to 150 shots (contact rate 31-70% -> 9-16%).
// Every registered head-aimed shot counts here, misses included. A recent head
// contact keeps the arm. The latest 24 shots grade its contact rate so an old
// head cannot protect a failing arm indefinitely. Further arms wait 20, 40,
// then 80 registered shots after a failed trial.
struct Combat_Pitch_Trial
{
    float Base_Shots = 0.f, Base_Contacts = 0.f;
    int Shots = 0, Contacts = 0, Heads = 0;
    int Locked = 0, Failures = 0;
    unsigned int Contact_Bits = 0, Head_Bits = 0;

    constexpr void Observe_Base(bool contact)
    {
        Base_Shots += 1.f;
        Base_Contacts += contact ? 1.f : 0.f;
        if (Base_Shots > 24.f) { Base_Shots *= .5f; Base_Contacts *= .5f; }
    }
    constexpr void Begin()
    {
        Shots = Contacts = Heads = 0;
        Contact_Bits = Head_Bits = 0;
    }
    constexpr void Observe_Trial(bool contact, bool head)
    {
        if (Shots == 24)
        {
            Contacts -= (Contact_Bits >> 23) & 1u;
            Heads -= (Head_Bits >> 23) & 1u;
        }
        else ++Shots;
        Contact_Bits = ((Contact_Bits << 1) | (contact ? 1u : 0u)) & 0xffffffu;
        Head_Bits = ((Head_Bits << 1) | (head ? 1u : 0u)) & 0xffffffu;
        Contacts += contact ? 1 : 0;
        Heads += head ? 1 : 0;
    }
    constexpr float Base_Rate() const { return (Base_Contacts + .5f) / (Base_Shots + 1.f); }
    constexpr float Trial_Rate() const { return (Contacts + .5f) / (Shots + 1.f); }
    constexpr bool Revert() const
    {
        return Heads == 0 && Shots >= 6 && Trial_Rate() < .6f * Base_Rate();
    }
    constexpr void Fail()
    {
        Failures = Failures < 3 ? Failures + 1 : 3;
        Locked = 20 << (Failures - 1);
        Begin();
    }
    constexpr void Tick() { if (Locked > 0) --Locked; }
};

// Treat alternatives within 20 degrees of the baseline as that baseline.
// Otherwise 88.99 -> -90 -> +90 repeats the original pose as a new trial and
// bypasses the failed-trial lock and baseline contact accounting.
constexpr int Combat_Pitch_Next_Arm(float baseline, int current)
{
    const float tried = current == 1 ? -90.f : current == 2 ? 90.f : baseline;
    for (int step = 1; step <= 3; ++step)
    {
        const int arm = (current + step) % 3;
        const float pitch = arm == 1 ? -90.f : arm == 2 ? 90.f : baseline;
        const float base_delta = pitch - baseline;
        if (arm != 0 && base_delta > -20.f && base_delta < 20.f) continue;
        const float delta = pitch - tried;
        if (delta <= -20.f || delta >= 20.f) return arm;
    }
    return 0;
}

constexpr int Pitch_Slot_Count = 8;

// v7.6.24: a new pitch value replaces the least recently seen slot that holds nothing learned. Each shot of his
// sends a new real pitch, and taking the oldest slot outright could drop the slot of his held fake pitch with its
// tried arm and failed-trial lock (26 Nov 23:34:51 and 23:38:38: 88.99 switched to -90 twice, no revert between).
// With nothing learned anywhere this is the old rule (first slot with the lowest Seen); with everything learned
// the oldest slot still goes.
template <typename Seen, typename Learned>
constexpr int Combat_Pitch_Replace(int count, Seen seen, Learned learned)
{
    int oldest = 0, oldest_free = -1;
    for (int index = 0; index < count; ++index)
    {
        if (seen(index) < seen(oldest)) oldest = index;
        if (!learned(index) && (oldest_free < 0 || seen(index) < seen(oldest_free))) oldest_free = index;
    }
    return oldest_free >= 0 ? oldest_free : oldest;
}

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
