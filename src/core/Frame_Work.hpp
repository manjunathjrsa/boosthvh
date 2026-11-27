#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

// Optional analysis shares 2 ms of this application's command-hook time across
// the catch-up commands of a rendered frame. Required command generation and
// final shot validation never use it.
// v7.6.32: only time spent inside the command hook is charged. Before, the
// deadline was wall-clock time from the frame's first command, so the native
// packet/prediction work between two catch-up commands (about 3 ms at 60-80 fps
// on a 100-tick server) spent the whole budget before the second command did
// anything: its aim scan saw one record without yaw probes or extra points, its
// records were trimmed and the defensive planner abstained.
struct Frame_Work_Budget {
    int Frame = -1;
    unsigned int Session = 0;
    double Start = 0., Used = 0.;
    bool Active = false;
    void Begin(int frame, unsigned int session, double now) {
        if (Frame != frame || Session != session || now < Start) {
            Frame = frame; Session = session; Used = 0.;
        } else if (Active) {
            Used += now - Start; // no End() for the previous command: charge it, as the old deadline did
        }
        Start = now; Active = true;
    }
    void End(double now) {
        if (Active && now >= Start) Used += now - Start;
        Active = false;
    }
    bool Exhausted(double now) const {
        if (now < Start) return true;
        return Used + (Active ? now - Start : 0.) >= 2.;
    }
};
inline Frame_Work_Budget Combat_Frame_Work;

inline int Combat_Bone_Order(unsigned mask, int count, int primary, int preferred, int* order) {
    int used = 0; unsigned inserted = 0;
    auto add = [&](int candidate) {
        if (candidate < 0 || candidate >= count || candidate >= 8) return;
        const unsigned bit = 1u << candidate;
        if ((mask & bit) && !(inserted & bit)) { order[used++] = candidate; inserted |= bit; }
    };
    add(primary); add(preferred);
    for (int c = 0; c < count && c < 8; ++c) add(c);
    return used;
}
inline bool Combat_Bone_Build_Allowed(int completed, bool strict, bool exhausted) {
    return completed == 0 || strict || !exhausted;
}

struct Visual_Player_Order {
    unsigned int Cursor = 0, Start = 0, Next = 0;
    void Begin(int count) {
        const unsigned int size = (std::max)(1, count);
        Start = Cursor % size; Next = (Start + 1) % size;
    }
    int At(int visit, int count) const { return 1 + (Start + visit) % count; }
    void Served(int number, int count) { Next = number % count; }
    void End() { Cursor = Next; }
};

// Strict same-command cache of native hitbox bones. Capture the actual pose
// inputs, never infer cache identity merely from simulation time.
struct Combat_Bone_Key {
    uintptr_t Entity = 0, State = 0;
    unsigned int Generation = 0, Session = 0, Epoch = 0, Revision = 0;
    float Simulation = 0.f, Time = 0.f, Frame_Time = 0.f, Feet = 0.f, State_Yaw = 0.f;
    float Origin[3]{}, Eye[2]{}, Poses[24]{}, Playback = 0.f;
    int Sequence = 0;
    bool Matches(const Combat_Bone_Key& other) const {
        return Entity == other.Entity && State == other.State && Generation == other.Generation
            && Session == other.Session && Epoch == other.Epoch && Revision == other.Revision
            && Simulation == other.Simulation && Time == other.Time && Frame_Time == other.Frame_Time
            && Feet == other.Feet && State_Yaw == other.State_Yaw && Playback == other.Playback && Sequence == other.Sequence
            && !std::memcmp(Origin, other.Origin, sizeof(Origin)) && !std::memcmp(Eye, other.Eye, sizeof(Eye))
            && !std::memcmp(Poses, other.Poses, sizeof(Poses));
    }
};

template <int Capacity = 3> struct Combat_Bone_Cache {
    struct Entry { Combat_Bone_Key Key; float Bones[128][3][4]{}; bool Valid = false; } Entries[Capacity];
    unsigned int Next = 0;
    bool Find(const Combat_Bone_Key& key, float (*bones)[3][4]) const {
        for (const auto& e : Entries) if (e.Valid && e.Key.Matches(key)) {
            std::memcpy(bones, e.Bones, sizeof(e.Bones)); return true;
        }
        return false;
    }
    void Store(const Combat_Bone_Key& key, const float (*bones)[3][4]) {
        auto& e = Entries[Next++ % Capacity];
        e.Key = key; std::memcpy(e.Bones, bones, sizeof(e.Bones)); e.Valid = true;
    }
};

// Cosmetic work may use a recent relative head offset, but must not rebuild
// every newly visible model in one render callback.
struct Visual_Work_Limiter {
    int Frame = -1, Used = 0, Traces = 0, Metadata = 0;
    unsigned int Session = 0;
    double Start = 0.;
    void Begin(int frame, unsigned int session, double now) {
        if (Frame != frame || Session != session || now < Start) {
            Frame = frame; Session = session; Start = now; Used = Traces = Metadata = 0;
        }
    }
    bool Take(double now) {
        if (Used >= 1 || now < Start || now - Start >= .3) return false;
        ++Used; return true;
    }
    bool Take_Trace(double now) {
        if (Traces >= 4 || now < Start || now - Start >= .3) return false;
        ++Traces; return true;
    }
    bool Take_Metadata(double now) {
        if(Metadata>=2||now<Start||now-Start>=.3)return false;
        ++Metadata;return true;
    }
};

inline bool Visual_On_Screen(float ax, float ay, float bx, float by, int width, int height) {
    constexpr float padding = 80.f;
    return (std::max)(ax, bx) >= -padding && (std::min)(ax, bx) <= width + padding
        && (std::max)(ay, by) >= -padding && (std::min)(ay, by) <= height + padding;
}
