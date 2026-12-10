#pragma once
#include <cstring>
#include <cstdint>

// Diagnostics only. Never used by the aiming or global AA policy.
inline char Opponent_ASCII_Lower(char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }
inline bool Opponent_Name_Contains(const char* name, const char* focus)
{
    if (!name || !focus || !*focus) return false;
    for (unsigned start = 0; start < 32 && name[start]; ++start)
    {
        unsigned i = 0;
        while (i < 63 && focus[i] && start + i < 32 && name[start + i]
            && Opponent_ASCII_Lower(name[start + i]) == Opponent_ASCII_Lower(focus[i])) ++i;
        if (i && !focus[i]) return true;
    }
    return false;
}
inline bool Opponent_Name_Matches(const char* name, const char* focus)
{
    if (!name || !focus) return false;
    unsigned start = 0;
    while (start < 63 && focus[start])
    {
        unsigned end = start;
        while (end < 63 && focus[end] && focus[end] != ',') ++end;
        unsigned first = start, last = end;
        while (first < last && focus[first] == ' ') ++first;
        while (last > first && focus[last - 1] == ' ') --last;
        char term[64]{};
        for (unsigned i = first; i < last; ++i) term[i - first] = focus[i];
        if (first < last && Opponent_Name_Contains(name, term)) return true;
        start = end + (end < 63 && focus[end] == ',' ? 1u : 0u);
    }
    return false;
}
inline void Opponent_JSON_Name(const char* input, char (&out)[65])
{
    unsigned written = 0;
    for (unsigned i = 0; i < 32 && input[i]; ++i)
    {
        const unsigned char c = static_cast<unsigned char>(input[i]);
        if (c == '\\' || c == '"') out[written++] = '\\';
        out[written++] = c >= 32 && c < 127 ? static_cast<char>(c) : '?';
    }
    out[written] = 0;
}
struct Opponent_Capture_Sample
{
    float Simulation = 0.f, Pitch = 0.f, Yaw = 0.f, Origin[3]{};
    unsigned Flags = 0;
    bool Same(const Opponent_Capture_Sample& b) const
    {
        return Simulation == b.Simulation && Pitch == b.Pitch && Yaw == b.Yaw && Flags == b.Flags
            && Origin[0] == b.Origin[0] && Origin[1] == b.Origin[1] && Origin[2] == b.Origin[2];
    }
};
struct Opponent_Capture_Slot
{
    unsigned Generation = 1, Samples = 0, Fires = 0;
    bool Bound = false, Has_Sample = false;
    float Name_Time = -100.f, Fire_Time = -100.f;
    char Name[65]{};
    Opponent_Capture_Sample Last{};
    void Reset()
    {
        const unsigned next = Generation + 1u;
        *this = {}; Generation = next;
    }
    bool Observe(const Opponent_Capture_Sample& sample)
    {
        if (Has_Sample && sample.Same(Last)) return false;
        Last = sample; Has_Sample = true; ++Samples; return true;
    }
    bool Match(const char* name, const char* focus)
    {
        Bound |= Opponent_Name_Matches(name, focus);
        if (Bound) Opponent_JSON_Name(name, Name);
        return Bound; // Follow renames only for this connection generation.
    }
};
struct Opponent_Capture_State
{
    Opponent_Capture_Slot Slots[65]{};
    unsigned Session = ~0u, Events = 0, Written = 0, Dropped = 0;
    float Window = -100.f;
    char Focus[64]{};
    void Configure(unsigned session, const char* focus)
    {
        char bounded[64]{};
        if (focus) for (unsigned i = 0; i < 63 && focus[i]; ++i) bounded[i] = focus[i];
        if (Session == session && !std::strcmp(Focus, bounded)) return;
        for (auto& slot : Slots) slot.Reset();
        std::memcpy(Focus, bounded, sizeof(Focus)); Session = session;
        Events = Written = Dropped = 0; Window = -100.f;
    }
    bool Allow(float now, bool event = false)
    {
        if (now < Window || now >= Window + 1.f) { Window = now; Written = 0; }
        if (Written >= (event ? 256u : 192u)) { ++Dropped; return false; }
        ++Written; return true;
    }
};
