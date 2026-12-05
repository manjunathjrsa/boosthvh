#pragma once

#include <cstddef>

struct Defense_Configuration
{
    static constexpr std::size_t Capacity = 24;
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
    int Movement = -1; // 0 standing, 1 walking/moving, 2 ducking, 3 air; -1 unknown/non-walk move type.
};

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
        if (Count && time < Entries[(Next - 1) % 256].Time) Reset();
        Entries[Next++ % 256] = context;
        if (Count < 256) ++Count;
    }
    constexpr bool Find(float time, Defense_Context& out, float maximum_age = .1f) const
    {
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
        if (end <= start) return;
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
