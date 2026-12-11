#pragma once

#include <cstddef>
#include <bit>
#include <type_traits>
#include "../aim/Combat_Angles.hpp"

constexpr bool Defense_History_Time_Valid(float time)
{
    if (std::is_constant_evaluated())
        return (std::bit_cast<std::uint32_t>(time) & 0x7f800000u) != 0x7f800000u && time >= 0.f;
    return Combat_Angle_Finite(time) && time >= 0.f;
}

struct Defense_Configuration
{
    static constexpr std::size_t Capacity = 33;
    float Values[Capacity]{};
    bool Initialized = false;
    unsigned int Epoch = 1;
    template <std::size_t Count> constexpr bool Update(const float (&values)[Count])
    {
        static_assert(Count <= Capacity);
        bool changed = false;
        for (std::size_t i = 0; i < Capacity; ++i)
        {
            const float value = i < Count ? values[i] : 0.f;
            changed |= Initialized && Values[i] != value;
            Values[i] = value;
        }
        Initialized = true;
        if (changed) ++Epoch;
        return changed;
    }
};

constexpr int Defense_Exposure_Limit(int current, int configured, float speed, float latency,
    bool pressure, bool fake_duck, bool automatic_fast, unsigned int draw)
{
    if (!pressure || fake_duck || latency < .12f) return current;
    const int short_cap = 4 + static_cast<int>(draw & 1u);
    if (speed < 300.f) return current < short_cap ? current : short_cap;
    if (speed >= 940.f && automatic_fast && current == 4)
        return configured < short_cap ? configured : short_cap;
    return current;
}

// Player slots are reused after reconnects. Keep pooled evidence (row zero)
// and other players intact when clearing one slot's defensive observations.
template <std::size_t Rows, std::size_t Columns>
constexpr bool Defense_Reset_Enemy_Row(float (&rows)[Rows][Columns], int enemy)
{
    if (enemy <= 0 || static_cast<std::size_t>(enemy) >= Rows) return false;
    for (float& value : rows[enemy]) value = 0.f;
    return true;
}

// Match delayed defensive feedback to the context that produced it. The
// timestamp remains an estimate; reject missing history instead of guessing.
struct Defense_Global_Exposure
{
    float Mass = 0.f, Side[2]{}, Pitch[2]{}, Joint[2][2]{};
};

struct Defense_Context
{
    float Time = 0.f;
    float Speed = 0.f;
    int Slow_Arm = 0;
    int Fast_Arm = 0;
    int Pattern_Arm = -1;
    int Condition = -1;
    int Desync_Side = -1; // Intended final side, only after a complete choked sequence.
    int Choked = 0;
    float Send_Distance = 0.f;
    bool Anti_Aim = false;
    bool Firing = false;
    bool Command_State_Known = false, Command_Firing = false, Command_Global_Profile = false;
    bool Packet_Command_Summary = false;
    unsigned int Packet_Commands = 0, Packet_Known_Commands = 0;
    float Packet_Firing_Mass = 0.f;
    Defense_Global_Exposure Packet_Global_Rows[4]{};
    int Pose_Arm = -1;
    unsigned int Configuration = 0;
    bool Packet_Controlled = false;
    bool Animation_Valid = false;
    float Desired_Desync = 0.f;
    float Modeled_Desync = 0.f;
    int Planned_Choke = 0;
    float Classic_Side = 0.f;
    int Classic_Pitch_Down = -1;
    bool Classic = false;
    bool Classic_Global_Profile = false;
    int Movement = -1; // 0 standing, 1 walking/moving, 2 ducking, 3 air; -1 unknown/non-walk move type.
    float Eye_Angles[2]{};
    bool Eye_Angles_Known = false;
    bool AA_Model_Valid = false;
    float AA_Model_Time = 0.f;
    float AA_Model_Velocity[2]{};
    float AA_Model_Server_Feet = 0.f, AA_Model_Observer_Feet = 0.f;
    float AA_Model_Target = 0.f, AA_Model_Gap = 0.f;
    bool AA_Model_Guided = false;
    int AA_Model_Fallback = 1;
    int AA_Model_Mode = 0;
    int AA_Model_Configured = 0;
    bool AA_Model_Mode_Mixed = false, AA_Model_Proposed = false;
    bool Clone_Pitch_Down = false;
    bool Clone_Duck = false;
    float Clone_Side = 0.f;
    unsigned int Input_Command = 0; // Diagnostic identity of the staged final input.
};

inline bool Defense_Commit_Animation(bool submitted_known, const Defense_Context& context, float* angles)
{
    if (!submitted_known || !context.Eye_Angles_Known
        || !Combat_Angle_Finite(context.Eye_Angles[0]) || !Combat_Angle_Finite(context.Eye_Angles[1])) return false;
    angles[0] = context.Eye_Angles[0]; angles[1] = context.Eye_Angles[1];
    return true;
}

struct Defense_History
{
    Defense_Context Entries[256] = {};
    unsigned int Next = 0;
    unsigned int Count = 0;
    constexpr void Reset() { Next = Count = 0; }
    constexpr void Record(float time, float speed, int slow_arm, int fast_arm, int pattern_arm = -1, int condition = -1)
    {
        Record_Context({time, speed, slow_arm, fast_arm, pattern_arm, condition});
    }
    constexpr void Record_Context(const Defense_Context& context)
    {
        const float time = context.Time;
        // An unreadable submission time ends the usable history interval.
        if (!Defense_History_Time_Valid(time)) { Reset(); return; }
        if (Count && time < Entries[(Next - 1) % 256].Time) Reset();
        Entries[Next++ % 256] = context;
        if (Count < 256) ++Count;
    }
    constexpr bool Find(float time, Defense_Context& out, float maximum_age = .1f) const
    {
        if (!Defense_History_Time_Valid(time) || !Defense_History_Time_Valid(maximum_age)) return false;
        for (unsigned int back = 1; back <= Count; ++back)
        {
            const auto& entry = Entries[(Next - back) % 256];
            if (entry.Time <= time)
            {
                if (time - entry.Time > maximum_age) return false;
                out = entry;
                return true;
            }
        }
        return false;
    }
    // Packet entries describe the interval until the next submitted packet.
    // Unknown history and gaps over 250 ms keep their mass unassigned.
    template <typename Visitor> constexpr void Visit(float start, float end, Visitor visitor) const
    {
        if (!Defense_History_Time_Valid(start) || !Defense_History_Time_Valid(end) || end <= start) return;
        float next = end;
        for (unsigned int back = 1; back <= Count; ++back)
        {
            const auto& entry = Entries[(Next - back) % 256];
            const float stop = next < entry.Time + .25f ? next : entry.Time + .25f;
            const float overlap_start = start > entry.Time ? start : entry.Time;
            const float overlap_end = end < stop ? end : stop;
            if (overlap_end > overlap_start) visitor(entry, (overlap_end - overlap_start) / (end - start));
            next = entry.Time;
            if (next <= start) break;
        }
    }
};

// Generating a command is not evidence that the engine submitted it. Stage
// the final context of each input, then commit only the last command in the
// successfully serialized packet. Keep this independent of the send decision.
struct Defense_Submission_History
{
    struct Entry
    {
        unsigned int Command = 0;
        bool Valid = false;
        Defense_Context Context{};
        float Origin[3]{};
    };
    Entry Entries[256]{};

    constexpr void Reset()
    {
        for (auto& entry : Entries) entry.Valid = false;
    }
    constexpr void Stage(unsigned int command, const Defense_Context& context, const float* origin)
    {
        auto& entry = Entries[command % 256];
        entry.Command = command;
        entry.Valid = true;
        entry.Context = context;
        entry.Context.Input_Command = command;
        for (int axis = 0; axis < 3; ++axis) entry.Origin[axis] = origin[axis];
    }
    constexpr bool Submit(unsigned int first, unsigned int end, float time,
        Defense_Context& context, float* origin)
    {
        context = {};
        context.Time = time;
        for (int axis = 0; axis < 3; ++axis) origin[axis] = 0.f;
        const unsigned int count = end - first;
        // This build serializes at most 15 new and 7 backup commands.
        if (count == 0 || count > 22) return false;
        const unsigned int final = end - 1;
        const auto& entry = Entries[final % 256];
        const bool known = entry.Valid && entry.Command == final;
        if (known)
        {
            context = entry.Context;
            context.Time = time;
            for (int axis = 0; axis < 3; ++axis) origin[axis] = entry.Origin[axis];
            context.Packet_Command_Summary = true;
            context.Packet_Commands = count;
            context.Packet_Known_Commands = 0;
            context.Packet_Firing_Mass = 0.f;
            for (auto& row : context.Packet_Global_Rows) row = {};
            const float weight = 1.f / static_cast<float>(count);
            for (unsigned int offset = 0; offset < count; ++offset)
            {
                const unsigned int input = first + offset;
                const auto& staged = Entries[input % 256];
                if (!staged.Valid || staged.Command != input || !staged.Context.Command_State_Known
                    || staged.Context.Configuration != context.Configuration) continue;
                const auto& command = staged.Context;
                ++context.Packet_Known_Commands;
                if (command.Command_Firing) context.Packet_Firing_Mass += weight;
                if (!command.Classic || command.Command_Firing || !command.Command_Global_Profile
                    || command.Movement < 0 || command.Movement >= 4) continue;
                auto& mass = context.Packet_Global_Rows[command.Movement];
                mass.Mass += weight;
                const bool side = command.Classic_Side == -1.f || command.Classic_Side == 1.f;
                const bool pitch = command.Classic_Pitch_Down == 0 || command.Classic_Pitch_Down == 1;
                if (side) mass.Side[command.Classic_Side > 0.f ? 1 : 0] += weight;
                if (pitch) mass.Pitch[command.Classic_Pitch_Down] += weight;
                if (side && pitch) mass.Joint[command.Classic_Side > 0.f ? 1 : 0][command.Classic_Pitch_Down] += weight;
            }
        }
        // Consume the whole range. A backup or missing final command must not
        // substitute an earlier generated state for the submitted final state.
        for (unsigned int offset = 0; offset < count; ++offset)
        {
            const unsigned int command = first + offset;
            auto& submitted = Entries[command % 256];
            if (submitted.Command == command) submitted.Valid = false;
        }
        return known;
    }
};
