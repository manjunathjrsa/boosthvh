#pragma once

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
    int On_Ground = -1; // 1 on ground, 0 in air, -1 not recorded (logged with the enemy shot, Statistics.hpp)
};

struct Defense_History
{
    Defense_Context Entries[256] = {};
    unsigned int Next = 0;
    unsigned int Count = 0;
    void Reset() { Next = Count = 0; }
    void Record(float time, float speed, int slow_arm, int fast_arm, int pattern_arm = -1, int condition = -1)
    {
        Record_Context({time, speed, slow_arm, fast_arm, pattern_arm, condition});
    }
    void Record_Context(const Defense_Context& context)
    {
        const float time = context.Time;
        if (Count && time < Entries[(Next - 1) % 256].Time) Reset();
        Entries[Next++ % 256] = context;
        if (Count < 256) ++Count;
    }
    bool Find(float time, Defense_Context& out, float maximum_age = .1f) const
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
    template <typename Visitor> void Visit(float start, float end, Visitor visitor) const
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
