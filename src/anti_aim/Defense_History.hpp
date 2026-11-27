#pragma once
#include "../aim/Combat_Angles.hpp"
#include <algorithm>

struct Defense_Exposure_Pressure {
    unsigned int Session=0;int Enemy=0;float Time=-1.f;
    void Observe(unsigned int session,int enemy,float now) {
        if(enemy>0&&enemy<65&&Combat_Angle_Finite(now)){Session=session;Enemy=enemy;Time=now;}
    }
    bool Recent(unsigned int session,float now)const{
        return Enemy>0&&Enemy<65&&Session==session&&Combat_Angle_Finite(now)&&now>=Time&&now-Time<=.12f;
    }
};
inline int Defense_Pressure_Cap(int requested,float speed,float interval,bool pressure,unsigned int random,int minimum) {
    if(!pressure||minimum>4||requested<4||!Combat_Angle_Finite(speed)||speed<0.f||speed>=300.f
        ||!Combat_Angle_Finite(interval)||interval<=0.f||interval>.05f)return requested;
    return (std::min)(requested,4+(int)(random&1u));
}

// Outgoing head-only aiming is independent of incoming health loss. One body
// kill or a positive health-damage event is sufficient defensive evidence.
constexpr bool Defense_Body_Damage_Counts(bool head_only_aim, int body_kills, int health_damage = 0)
{
    return !head_only_aim || body_kills > 0 || health_damage > 0;
}

constexpr bool Defense_Failed(bool head, bool fatal, bool hurt, bool body_damage_counts)
{
    return head || fatal || (hurt && body_damage_counts);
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
    int On_Ground = -1; // 1 on ground, 0 in air, -1 not recorded (logged with the enemy shot, Statistics.hpp)
    int Desync_Commands = 0; // Prepared anti-aim commands since the last shot/use interrupt.
    int Exposure_Arm = -1; // Planned low-speed cap 4..7, valid only when actually completed.
    float Origin[3]{};
    int Pattern_Family = 10;
    bool Animation_Valid = false;
    float Modeled_Desync = 0.f;
    float Desired_Desync = 0.f;
    bool Animation_Guided = false;
    int Planned_Choke = 0;
    // Projection of client model geometry, NOT authoritative server hitboxes.
    bool Estimated_Head_Valid = false;
    float Estimated_Head[3]{}, Estimated_Head_Radius = 0.f;
    float Sent_Yaw = 0.f, Sent_Pitch = 0.f;
};

// A send decision is not yet a submitted packet: native rate limits may defer
// it. Publish only the final command actually included in a serialized packet.
struct Defense_Submission_History
{
    struct Entry { unsigned int Command = 0; Defense_Context Context{}; bool Valid = false; };
    Entry Entries[90]{};
    float Last_Stage_Time = -1.f;
    constexpr void Reset() { for (auto& entry : Entries) entry.Valid = false; Last_Stage_Time = -1.f; }
    constexpr void Stage(unsigned int command, const Defense_Context& context)
    {
        Entries[command % 90] = {command, context, true};
        Last_Stage_Time = context.Time;
    }
    // Commands are being staged (alive and playing), so an unmatched submission is worth counting.
    constexpr bool Staging(float now) const
    {
        return Last_Stage_Time >= 0.f && now >= Last_Stage_Time && now - Last_Stage_Time < .5f;
    }
    constexpr bool Submit(unsigned int first, unsigned int end, float now, Defense_Context& out)
    {
        const unsigned int count = end - first;
        if (count == 0 || count > 90) return false;
        const unsigned int last = end - 1u;
        auto& entry = Entries[last % 90];
        if (!entry.Valid || entry.Command != last || now < entry.Context.Time || now - entry.Context.Time > 1.f) return false;
        out = entry.Context;
        out.Time = now;
        entry.Valid = false;
        return true;
    }
};

constexpr bool Defense_Exposure_Eligible(const Defense_Context& context)
{
    return context.Anti_Aim && !context.Firing && context.Desync_Commands >= 3
        && context.Speed >= 0.f && context.Speed < 300.f && context.Send_Distance <= 64.f
        && context.Condition >= 0 && context.Condition < 4
        && context.Exposure_Arm >= 0 && context.Exposure_Arm < 4
        && context.Choked == context.Exposure_Arm + 4;
}

struct Defense_History
{
    Defense_Context Entries[256] = {};
    unsigned int Next = 0;
    unsigned int Count = 0;
    constexpr void Reset() { Next = Count = 0; }
    void Record(float time, float speed, int slow_arm, int fast_arm, int pattern_arm = -1, int condition = -1)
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
