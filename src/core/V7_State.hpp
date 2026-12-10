#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include "../prediction/Prediction_Timing.hpp"
#include "V7_Bind.hpp"
#include "../diagnostics/Runtime_Diagnostics.hpp"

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
unsigned int V7_Combat_Generation[65]{};
unsigned int V7_Model_Headers[65]{}, V7_Model_Sets[65]{};

inline double V7_Now_Ms()
{
    static LARGE_INTEGER frequency = [] { LARGE_INTEGER v; QueryPerformanceFrequency(&v); return v; }();
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    return frequency.QuadPart ? now.QuadPart * 1000.0 / frequency.QuadPart : 0.;
}

unsigned int V7_Bind_Serial = 0;
bool V7_Bind_Active(V7_Bind& Bind, int Key, bool Toggle, bool Input_Allowed = true)
{
    DWORD Process = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &Process);
    const bool Valid = Key > 0 && Key < 256;
    const bool Enabled = Valid && Input_Allowed && Process == GetCurrentProcessId()
        && !V7_Menu_Open && !V7_Bind_Capture && !V7_Profile_Editing;
    const bool Down = Enabled && (GetAsyncKeyState(Key) & 0x8000) != 0;
    return Bind.Update(Key, Toggle, Enabled, Down, V7_Bind_Serial);
}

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
Runtime_Diagnostic_State Runtime_Diagnostics;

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

struct V7_Shift_Controller
{
    bool Local_Ready = false, Faulted = false, In_Burst = false, Trial = false, Waiting = false;
    bool Armed = false, Idle = false;
    bool Checking_Prediction = false;
    int Mode = 0, Maximum = 14, Stage = 0, Clean = 0, Clean_Extra = 0, Charge = 0, Verified = 0;
    int Id = 0, Ordinal = 0, Extra = 0, First = 0, Last = 0, Base_Tick = 0, Expected_Tick = 0;
    int Emitted = 0, Burst_Shots = 0, Event_Count = 0, Ack_Command = 0, Shot_Limit = 1;
    float Submitted = 0.f, Interval = .01f, Trial_After = 0.f;
    double Scan_Start = 0.;
    const char* Reason = "waiting for client validation";
    int Stages[4] = {2, 4, 8, 14};

    void Reset(bool connection = true)
    {
        const bool local = Local_Ready, fault = connection ? false : Faulted;
        const int id = Id, verified = connection ? 0 : Verified;
        const int stage = connection ? 0 : Stage, clean = connection ? 0 : Clean, clean_extra = connection ? 0 : Clean_Extra;
        *this = {}; Local_Ready = local; Faulted = fault; Id = id;
        Verified = verified; Stage = stage; Clean = clean; Clean_Extra = clean_extra;
        Mode = 0; Maximum = 14; Interval = .01f;
        Reason = fault ? "disabled for this connection" : "waiting for idle trial";
    }
    void Fail(const char* reason)
    {
        if (!Faulted) Statistics_Log("SHIFT ROLLBACK -> session %u shift %d | %s | ordinary commands restored", V7_Session, Id, reason);
        Reason = reason; Faulted = true; In_Burst = Waiting = Armed = false; Charge = 0;
    }
    const char* Status() const
    {
        if (!Local_Ready) return "unavailable";
        if (!Mode) return "inactive";
        if (Faulted) return "disabled";
        if (In_Burst) return Trial ? "trial" : "burst";
        if (Waiting) return "awaiting acknowledgement";
        if (Armed) return "ready";
        return Charge ? "charging" : "idle";
    }
    int Target() const { return (std::min)(Stages[std::clamp(Stage, 0, 3)], std::clamp(Maximum, 0, 14)); }
    void Begin(int extra, int base_tick, bool trial)
    {
        Extra = std::clamp(extra, 0, 14); Base_Tick = base_tick;
        if (trial && Clean_Extra != Extra) { Clean = 0; Clean_Extra = Extra; }
        In_Burst = Extra > 0; Trial = trial; Ordinal = Emitted = Burst_Shots = 0;
        First = Last = Expected_Tick = Event_Count = 0; Armed = false; ++Id;
        Scan_Start = V7_Now_Ms();
        Reason = trial ? "automatic idle trial" : "experimental combat burst";
        Statistics_Log("SHIFT ATTEMPT -> session %u shift %d | %s | extra %d | previously observed cap %d", V7_Session, Id, Reason, Extra, Verified);
    }
    bool Compute_Shot_Window(int choked, int second_ready_ticks, int& extra, int& shots) const
    {
        if (In_Burst || Waiting || Faulted || !Local_Ready || !Mode || !Armed || Maximum <= 0) return false;
        extra = (std::min)({Charge, Verified, Maximum, 14 - choked});
        if (extra <= 0) return false;
        shots = Mode != 2 && second_ready_ticks > 0 && second_ready_ticks <= extra ? 2 : 1;
        return true;
    }
    bool Ready_For_Shot(int choked, int second_ready_ticks) const
    {
        int extra = 0, shots = 0;
        if (!Compute_Shot_Window(choked, second_ready_ticks, extra, shots)) return false;
        return Mode != 1 || shots >= 2;
    }
    bool Request_Shot(int input, int tick, int choked, int second_ready_ticks)
    {
        int extra = 0, shots = 0;
        if (!Compute_Shot_Window(choked, second_ready_ticks, extra, shots)) return false;
        if (Mode == 1 && shots < 2) { Reason = "weapon cycle does not fit the observed window"; return false; }
        Begin(extra, tick - 1, false); First = input; Shot_Limit = shots; return true;
    }
    void Command(int input, int tick)
    {
        if (!In_Burst) return;
        if (!First) First = input;
        Last = input; Expected_Tick = tick; ++Emitted;
    }
    void Serialized(int first, int last, float now)
    {
        if (!In_Burst || Last < first || Last > last || Ordinal != Extra) return;
        Submitted = now; Waiting = true; Charge = 0;
        Statistics_Log("SHIFT SERIALIZED -> session %u shift %d | commands %d..%d | generated %d | shots created %d | server support unconfirmed",
            V7_Session, Id, First, Last, Emitted, Burst_Shots);
    }
    void Observe_Ack(int command) { if (command > Ack_Command) Ack_Command = command; }
    void Observe_Prediction(int tick, float now)
    {
        if (!Waiting || Ack_Command < Last || Ack_Command - Last > 90) return;
        const int expected = Expected_Tick + Ack_Command - Last;
        const int error = tick - expected;
        Statistics_Log("SHIFT ACK -> session %u shift %d | acknowledged command %d | tickbase error %d | round trip %.0f ms",
            V7_Session, Id, Ack_Command, error, (now - Submitted) * 1000.f);
        if (std::abs(error) > 2) { Fail("authoritative tickbase disagreed by more than two ticks"); return; }
        Waiting = false; Trial_After = now + .25f;
        if (Trial)
        {
            ++Clean;
            if (Clean >= 3)
            {
                Verified = (std::max)(Verified, Extra); Clean = 0;
                if (Extra >= Target())
                {
                    if (Stage < 3 && Target() < Maximum) ++Stage;
                    else Clean = 3;
                }
            }
        }
        Reason = "prediction-consistent observation; weapon outcome separate";
        Statistics_Log("SHIFT OBSERVED -> shift %d | stage %d | clean trials %d | observed cap %d | %s", Id, Target(), Clean, Verified, Reason);
    }
    void Tick(float now)
    {
        if (Waiting && now < Submitted) { Fail("clock rewound during acknowledgement"); return; }
        if (Waiting && now - Submitted > V7_Network.Ack_Timeout(Interval)) Fail("acknowledgement timeout");
    }
};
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
// Settings past the table's capacity are not known to the menu or to profiles; counted so the startup log can say so
int V7_Setting_Dropped = 0;
inline void V7_Register_Setting(Interface_Structure* value, const char* name, const char* initial, void (*handler)())
{
    if (initial && V7_Setting_Count >= 512) ++V7_Setting_Dropped;
    if (!initial || V7_Setting_Count >= 512) return;
    char* end = nullptr; std::strtof(initial, &end);
    auto& row = V7_Settings[V7_Setting_Count++]; row.Value = value; row.Handler = handler;
    strncpy_s(row.Name, name, _TRUNCATE); row.Numeric = end && *end == 0;
}
