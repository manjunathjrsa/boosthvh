#pragma once
#include "../aim/Combat_Angles.hpp"
#include <algorithm>
#include <cmath>

struct Anti_Aim_Pattern_Config
{
    int Yaw_Mode = 0; // 0 inherited, 1 centered, 2 three-way, 3 random, 4 spin, 5 quarters, 6 random quarters, 7 eight-way, 8 mirrored random, 9 shuffled eight-way
    float Yaw_Range = 25.f;
    float Spin_Step = 35.f;
    int Desync_Mode = 0; // 0 inherited, 1 alternate, 2 three-way, 3 random, 4 four-way, 5 pulse
    float Minimum_Desync = 45.f;
    float Maximum_Desync = 90.f;
};

// Joint yaw/magnitude profiles use the configured limits. Each arm is graded
// together through submitted packet history, separately from yaw-only mode 10.
inline void Anti_Aim_Defense_Profile(Anti_Aim_Pattern_Config& config, int arm, float interval = .01f)
{
    const int modes[4] = {9, 8, 6, 3};
    const float yaw_scale[4] = {1.f, .6f, .8f, 1.f};
    arm = std::clamp(arm, 0, 3);
    const float low = Combat_Angle_Finite(config.Minimum_Desync) ? std::clamp(config.Minimum_Desync, 0.f, 90.f) : 45.f;
    const float high = Combat_Angle_Finite(config.Maximum_Desync) ? std::clamp(config.Maximum_Desync, 0.f, 90.f) : 90.f;
    const float minimum = (std::min)(low, high), maximum = (std::max)(low, high);
    // At 100 tick the 82.8..90 band collapses toward a 90-degree output on
    // send. Three arms explore a continuous interior band, with a separate
    // maximum-angle arm so feedback can still choose the endpoint.
    const float tick = Combat_Angle_Finite(interval) && interval > 0.f && interval <= .05f ? interval : .01f;
    const float continuous_limit = (std::min)(80.f, 90.f - 720.f * tick - 2.f);
    const float interior = (std::max)(minimum, (std::min)(maximum, continuous_limit));
    const float middle = (minimum + interior) * .5f;
    config.Yaw_Mode = modes[arm];
    config.Yaw_Range *= yaw_scale[arm];
    config.Desync_Mode = 3;
    config.Minimum_Desync = arm == 1 ? maximum : arm == 3 ? middle : minimum;
    config.Maximum_Desync = arm == 1 ? maximum : arm == 2 ? middle : interior;
}

inline float Anti_Aim_Sampled_Magnitude(const Anti_Aim_Pattern_Config& config, unsigned int random) {
    const float low = std::clamp(config.Minimum_Desync, 0.f, 90.f), high = std::clamp(config.Maximum_Desync, low, 90.f);
    return std::clamp(low + (high - low) * (random / 4294967295.0f), low, high);
}

inline float Anti_Aim_Bounded(float value, float fallback, float low, float high)
{
    return Combat_Angle_Finite(value) ? std::clamp(value, low, high) : fallback;
}

inline int Anti_Aim_Condition(bool grounded, bool ducking, float speed)
{
    return !grounded ? 3 : ducking ? 2 : speed >= 5.f ? 1 : 0;
}

// A packet group's pattern is immutable through its send command. A shot/use
// interrupt ends the group while retaining the pattern's shuffle bag and phase.
struct Anti_Aim_Patterns
{
    bool Active = false;
    unsigned int Last_Command = 0;
    unsigned int Groups = 0;
    float Yaw_Shift = 0.f;
    float Desync_Magnitude = -1.f;
    int Condition = 0;
    int Adaptive_Arm = -1;
    int Adaptive_Family = 0;
    int Applied_Yaw_Mode = 0;
    float Held_Desync = 0.f;
    float Held_Pitch = 0.f;
    int Desync_Commands = 0;
    bool Last_Choke_Guided = false;
    unsigned int Remaining_Yaws = 0;
    int Previous_Yaw = -1;

    void Reset() { Active = false; Groups = 0; Remaining_Yaws = 0; Previous_Yaw = -1; Adaptive_Arm = -1; Adaptive_Family = 0; Applied_Yaw_Mode = 0; Held_Desync = 0.f; Held_Pitch = 0.f; Desync_Commands = 0; Last_Choke_Guided = false; }
    void Interrupt() { Active = false; }
    bool Begins(unsigned int command, int choked) const
    {
        return !Active || choked == 0 || command != Last_Command + 1u;
    }
    void Update(unsigned int command, int choked, bool sent, int condition,
                const Anti_Aim_Pattern_Config& config, unsigned int random_yaw,
                unsigned int random_desync)
    {
        if (Begins(command, choked))
        {
            Condition = condition;
            Applied_Yaw_Mode = config.Yaw_Mode;
            Held_Desync = 0.f;
            Desync_Commands = 0;
            Last_Choke_Guided = false;
            const float range = Anti_Aim_Bounded(config.Yaw_Range, 25.f, 0.f, 180.f);
            const float step = Anti_Aim_Bounded(config.Spin_Step, 35.f, -180.f, 180.f);
            const unsigned int phase = Groups++;
            switch (config.Yaw_Mode)
            {
                case 1: Yaw_Shift = (phase & 1u) ? range : -range; break;
                case 2: Yaw_Shift = (static_cast<int>(phase % 3u) - 1) * range; break;
                case 3: Yaw_Shift = (random_yaw / 4294967295.0f * 2.f - 1.f) * range; break;
                case 4: Yaw_Shift = std::remainder((phase % 360u) * step, 360.f); break;
                case 5: Yaw_Shift = (static_cast<int>(phase % 4u) * 2 - 3) * range / 3.f; break;
                case 6: Yaw_Shift = (static_cast<int>(random_yaw % 4u) * 2 - 3) * range / 3.f; break;
                case 7: Yaw_Shift = (static_cast<int>(phase % 8u) * 2 - 7) * range / 7.f; break;
                case 8: Yaw_Shift = ((phase & 1u) ? 1.f : -1.f) * range *
                    (0.25f + 0.75f * (random_yaw / 4294967295.0f)); break;
                case 9:
                {
                    if (Remaining_Yaws == 0) Remaining_Yaws = 255u;
                    unsigned int choices = Remaining_Yaws;
                    if (Previous_Yaw >= 0 && (choices & ~(1u << Previous_Yaw))) choices &= ~(1u << Previous_Yaw);
                    int count = 0;
                    for (int index = 0; index < 8; ++index) count += (choices >> index) & 1u;
                    unsigned int selected = random_yaw % count;
                    for (int index = 0; index < 8; ++index)
                    {
                        if (!(choices & (1u << index))) continue;
                        if (selected-- == 0u) { Previous_Yaw = index; break; }
                    }
                    Remaining_Yaws &= ~(1u << Previous_Yaw);
                    Yaw_Shift = (Previous_Yaw * 2 - 7) * range / 7.f;
                    break;
                }
                default: Yaw_Shift = 0.f; break;
            }
            // Fast-math division can overshoot a configured endpoint by one
            // float step (25 became 25.0000019 in the Win32 quarter pattern).
            const float yaw_limit = config.Yaw_Mode == 4 ? 180.f : range;
            Yaw_Shift = std::clamp(Yaw_Shift, -yaw_limit, yaw_limit);
            float low = Anti_Aim_Bounded(config.Minimum_Desync, 45.f, 0.f, 90.f);
            float high = Anti_Aim_Bounded(config.Maximum_Desync, 90.f, 0.f, 90.f);
            if (low > high) std::swap(low, high);
            switch (config.Desync_Mode)
            {
                case 1: Desync_Magnitude = (phase & 1u) ? high : low; break;
                case 2: Desync_Magnitude = low + (high - low) * (phase % 3u) * .5f; break;
                case 3: { auto bounded = config; bounded.Minimum_Desync = low; bounded.Maximum_Desync = high;
                    Desync_Magnitude = Anti_Aim_Sampled_Magnitude(bounded, random_desync); break; }
                case 4: Desync_Magnitude = low + (high - low) * (phase % 4u) / 3.f; break;
                case 5: Desync_Magnitude = phase % 3u == 0 ? high : low; break;
                default: Desync_Magnitude = -1.f; break;
            }
            Desync_Magnitude = std::clamp(Desync_Magnitude, -1.f, high);
        }
        Last_Command = command;
        Active = !sent;
    }
    float Desync(float inherited) const
    {
        return Desync_Magnitude < 0.f ? inherited : std::copysign(Desync_Magnitude, inherited);
    }
};
