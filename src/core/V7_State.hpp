#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include "../prediction/Prediction_Timing.hpp"

void Statistics_Log(const char* format, ...);
bool V7_Can_Charge();

bool V7_Menu_Open = false;
bool V7_Profile_Editing = false;
int V7_Mouse_Wheel = 0;
Interface_Structure* V7_Bind_Capture = nullptr;
char V7_Profile_Name[33] = "default";
char V7_Profile_Status[128] = "No profile loaded";
unsigned int V7_Session = 1;
float V7_Last_Incoming = -100.f;
float V7_Last_Shot = -100.f;
int V7_Current_Weapon = 0;
int V7_Last_Target = 0;
double V7_Command_Start = 0.;
unsigned int V7_Model_Epoch[65]{};
unsigned int V7_Model_Headers[65]{}, V7_Model_Sets[65]{};

inline double V7_Now_Ms()
{
    static LARGE_INTEGER frequency = [] { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return v; }();
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    return frequency.QuadPart ? now.QuadPart * 1000.0 / frequency.QuadPart : 0.;
}

unsigned int V7_Bind_Serial = 0;
struct V7_Bind
{
    int Key = 0;
    unsigned int Stamp = 0;
    bool Was_Down = false, Latched = false, Toggle = false;
    bool Active(int key, bool toggle)
    {
        if (key != Key || toggle != Toggle) { Key = key; Toggle = toggle; Stamp = 0; Was_Down = Latched = false; }
        DWORD process = 0; GetWindowThreadProcessId(GetForegroundWindow(), &process);
        const bool enabled = key > 0 && key < 256 && process == GetCurrentProcessId()
            && !V7_Menu_Open && !V7_Bind_Capture && !V7_Profile_Editing;
        const bool down = enabled && (GetAsyncKeyState(key) & 0x8000) != 0;
        if (down && !Was_Down) { Stamp = ++V7_Bind_Serial; if (toggle) Latched = !Latched; }
        Was_Down = down;
        return enabled && (toggle ? Latched : down);
    }
};
V7_Bind V7_Damage_Bind, V7_Body_Bind, V7_Peek_Bind, V7_Left_Bind, V7_Right_Bind, V7_Back_Bind, V7_Invert_Bind;
int V7_Manual_Direction = 0;
bool V7_Invert = false, V7_Damage_Active = false, V7_Body_Active = false;
bool V7_Group_Manual = false, V7_Group_Invert = false;

struct V7_Network_Monitor
{
    float Values[32]{};
    unsigned int Next = 0, Count = 0;
    float Sampled = -100.f, Median = 0.f, Jitter = 0.f, P95 = 0.f;
    float Raw_Outgoing = 0.f, Raw_Incoming = 0.f, Event_RTT = 0.f;
    bool Valid = false;
    void Reset() { *this = {}; Sampled = -100.f; }
    void Sample(float now, float outgoing, float incoming)
    {
        Valid = Prediction_Time_Finite(outgoing) && outgoing >= 0.f && outgoing < 2.f
            && Prediction_Time_Finite(incoming) && incoming >= 0.f && incoming < 2.f;
        if (!Valid) return;
        if (now < Sampled) Reset();
        Valid = true; Raw_Outgoing = outgoing; Raw_Incoming = incoming;
        if (now - Sampled < .1f) return;
        Sampled = now;
        Values[Next++ % 32] = outgoing;
        Count = (std::min)(Count + 1, 32u);
        float sorted[32];
        for (unsigned int i = 0; i < Count; ++i) sorted[i] = Values[i];
        std::sort(sorted, sorted + Count);
        Median = sorted[Count / 2]; P95 = sorted[(Count - 1) * 95 / 100];
        for (unsigned int i = 0; i < Count; ++i) sorted[i] = std::fabs(Values[i] - Median);
        std::sort(sorted, sorted + Count);
        Jitter = sorted[Count / 2] * 1.4826f;
    }
    float Ack_Timeout(float interval) const
    {
        return std::clamp((std::max)({2.f * (std::max)(Raw_Outgoing, Median), Raw_Outgoing + Raw_Incoming, Event_RTT})
            + 4.f * Jitter + 3.f * interval, .25f, 2.f);
    }
};
V7_Network_Monitor V7_Network;

struct V7_Command_Context
{
    int Input = 0, Shift = 0, Ordinal = 0, Execution_Tick = 0;
    bool Generated = false;
};
V7_Command_Context V7_Command;

struct V7_Sequence_Map
{
    struct Entry { int Wire = 0, Command = 0; bool Valid = false; } Entries[256]{};
    void Reset() { for (auto& e : Entries) e = {}; }
    void Record(int wire, int command) { Entries[static_cast<unsigned int>(wire) % 256] = {wire, command, true}; }
    bool Find(int wire, int& command) const
    {
        const auto& e = Entries[static_cast<unsigned int>(wire) % 256];
        if (!e.Valid || e.Wire != wire) return false;
        command = e.Command; return true;
    }
};
V7_Sequence_Map V7_Sequences;

#include "../network/Shift_Controller.hpp"

V7_Shift_Controller V7_Shift;

struct V7_Peek_State
{
    bool Anchored = false, Returning = false;
    float Origin[3]{};
    void Reset() { Anchored = Returning = false; }
};
V7_Peek_State V7_Peek;

struct V7_Weapon_Profile
{
    char Class[48]{};
    std::uintptr_t Data = 0;
    float Observed_Cycle = 0.f; // Runtime prediction evidence; never persisted across servers.
    Interface_Structure Enabled{}, Damage{}, Scale{}, Coverage{}, Spread{}, Stop{}, Scope{};
};
V7_Weapon_Profile V7_Weapons[32];
int V7_Weapon_Count = 1;
struct V7_Effective_Weapon
{
    float Damage = 0.f, Scale = .7f, Spread = 0.f;
    int Coverage = 1;
    bool Stop = false, Scope = false;
};
V7_Effective_Weapon V7_Effective;

struct V7_Setting_Entry
{
    Interface_Structure* Value = nullptr;
    char Name[96]{};
    float Minimum = -1000000.f, Maximum = 1000000.f;
    void (*Handler)() = nullptr;
    bool Numeric = true;
    bool Included = false;
};
V7_Setting_Entry V7_Settings[512];
int V7_Setting_Count = 0;
inline void V7_Register_Setting(Interface_Structure* value, const char* name, const char* initial, void (*handler)())
{
    if (!initial || V7_Setting_Count >= 512) return;
    char* end = nullptr; std::strtof(initial, &end);
    auto& row = V7_Settings[V7_Setting_Count++]; row.Value = value; row.Handler = handler;
    strncpy_s(row.Name, name, _TRUNCATE); row.Numeric = end && *end == 0;
}
