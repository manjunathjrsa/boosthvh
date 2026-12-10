// Shared fixture for the QA tests that run the REAL anti-aim headers that cannot be built alone because they read game memory / interface
// variables: Anti_Bruteforce.hpp (Desync_Choked_Offset, state-history ring, learner books, Classic_Group_Begin) and
// Fakelag.hpp (Fakelag_Decide, classic and BOOST paths). The whole header chain is compiled the way tests/menu_preview.cpp
// does it (no game needed); the Global_Variables_Structure pointer lives at the fixed address 607726732, which is mapped
// here with VirtualAlloc, as tests/opponent_capture_runtime.cpp does.
//
// Every std::clamp of the chain goes through the crossed-bounds guard (qa_aa_common.hpp).
#pragma once
#pragma clang optimize off
#pragma clang diagnostic ignored "-Wmicrosoft-goto"
#pragma clang diagnostic ignored "-Wchar-subscripts"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "advapi32.lib")
#include "qa_aa_common.hpp"
#include <Windows.h>
#include <TlHelp32.h>
#include "../third_party/Byte_Manager/Byte_Manager.hpp"
#include "../third_party/Redirection_Manager/Redirection_Manager.hpp"
#include "../src/core/Build_Check.hpp"
#include "../src/core/Extended_Interface.hpp"
#include "../src/prediction/Post_Network_Data_Received.hpp"
#include "../src/core/Sounds.hpp"
#include "../src/render/Hit_Marker.hpp"
#include "../src/network/Event_Processor.hpp"
#include "../src/network/Write_Events.hpp"
#include "../src/render/Precache.hpp"
#include "../src/core/Shutdown.hpp"
#include "../src/prediction/Post_Data_Update.hpp"
#include "../src/prediction/Interpolate.hpp"
#include "../src/prediction/Update_Animation.hpp"
#include "../src/prediction/Compute_Torso_Rotation.hpp"
#include "../src/movement/Setup_Move.hpp"
#include "../src/movement/Fall_Damage.hpp"
#include "../src/movement/Finish_Move.hpp"
#include "../src/movement/Item_Post_Frame.hpp"
#include "../src/aim/Weapon_Spread.hpp"
#include "../src/network/Read_Packets.hpp"
#include "../src/network/Move.hpp"
#include "../src/network/Send_Move.hpp"
#include "../src/network/Send_Datagram.hpp"
#include "../src/network/Packet_Start.hpp"
#include "../src/aim/Autowall.hpp"
#include "../src/movement/Strafe.hpp"
#include "../src/render/Studio_Model.hpp"
#include "../src/aim/Lag_Records.hpp"
#include "../src/anti_aim/Anti_Aim.hpp"
#include "../src/network/Copy_Command.hpp"
#include "../src/render/Visuals.hpp"
#include "../src/render/Menu.hpp"

static Global_Variables_Structure* Globals = nullptr;
static unsigned char Local_Player_Memory[4096];

static void Map_Game_Memory()
{
    void* Page = VirtualAlloc(reinterpret_cast<void*>(0x24390000), 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (Page != reinterpret_cast<void*>(0x24390000)) { std::puts("FAIL: fixture address 0x24390000 unavailable"); std::exit(1); }
    static Global_Variables_Structure Fixture{};
    Fixture.Real_Time = 1000.f;
    Fixture.Interval_Per_Tick = .01f;
    Fixture.Maximum_Clients = 0;
    Globals = &Fixture;
    *reinterpret_cast<void**>(607726732) = Globals;
}


// ---------------------------------------------------------------------------------------------------------------
// Fakelag_Decide driver

struct Fakelag_Config
{
    int Classic = 1, Minimum = 2, Maximum = 14, Mid_Choke = 0, Alternative = 1, Hide_Shot = 0, Jitter = 3, Break_Max = 0, Peek = 0;
    int Lag_Exploit = 0, Lag_Exploit_Minimum = 14, Break_Jitter = 0, Controller = 0, Reactive_Move_Type = 0;
    bool Network_Valid = false;
};

static void Apply(const Fakelag_Config& C)
{
    Interface_Anti_Aim_Classic.Integer = C.Classic;
    Interface_Minimum_Choked_Commands.Integer = C.Minimum;
    Interface_Maximum_Choked_Commands.Integer = C.Maximum;
    Interface_Classic_Mid_Choke.Integer = C.Mid_Choke;
    Interface_Alternative.Integer = C.Alternative;
    Interface_Hide_Shot.Integer = C.Hide_Shot;
    Interface_Anti_Aim_Classic_Jitter.Integer = C.Jitter;
    Interface_Break_Lag_Maximum.Integer = C.Break_Max;
    Interface_Classic_Peek_Send.Integer = C.Peek;
    Interface_Lag_Exploit.Integer = C.Lag_Exploit;
    Interface_Lag_Exploit_Minimum.Integer = C.Lag_Exploit_Minimum;
    Interface_Break_Lag_Jitter.Integer = C.Break_Jitter;
    Interface_Defense_Controller.Integer = C.Controller;
    Interface_Cover_Lag.Integer = 0;
    V7_Network.Valid = C.Network_Valid;
    Local_Player_Memory[308] = static_cast<unsigned char>(C.Reactive_Move_Type);
}

struct Fakelag_Run
{
    int Groups = 0;
    int Min_Length = 1000, Max_Length = -1;
    int Planned_Violations = 0;
};

// Drives Fakelag_Decide like Redirected_Copy_Command does: Choked_Commands is the engine's count of commands choked so
// far, reset by a send. Returns the per-group lengths through Run.
static Fakelag_Run Simulate(const Fakelag_Config& C, float Speed, int Commands, qa::Rng& R, bool Vary_Speed, const char* Tag)
{
    Apply(C);
    Fakelag_Run Run;
    float Origin[3] = { 100.f, 200.f, 50.f }, Previous[3], Velocity[3];
    float Direction[2] = { 1.f, 0.f };
    Local_Networked_Origin[0] = Origin[0]; Local_Networked_Origin[1] = Origin[1]; Local_Networked_Origin[2] = Origin[2];
    int Choked = 0;
    float* Player_Velocity = reinterpret_cast<float*>(Local_Player_Memory + 224);
    const int Config_Max = std::clamp(C.Maximum, 0, 21);
    const int Config_Min = std::clamp(C.Minimum, 0, Config_Max);
    for (int Command = 0; Command < Commands; ++Command)
    {
        if (Vary_Speed && Command % 40 == 0) Speed = R.Coin(.2f) ? 0.f : R.Range(0.f, 1300.f);
        if (Command % 25 == 0) { const float A = R.Range(0.f, 6.2831853f); Direction[0] = std::cos(A); Direction[1] = std::sin(A); }
        Velocity[0] = Direction[0] * Speed; Velocity[1] = Direction[1] * Speed; Velocity[2] = 0.f;
        Player_Velocity[0] = Velocity[0]; Player_Velocity[1] = Velocity[1]; Player_Velocity[2] = 0.f;
        Previous[0] = Origin[0]; Previous[1] = Origin[1]; Previous[2] = Origin[2];
        Origin[0] += Velocity[0] * Globals->Interval_Per_Tick;
        Origin[1] += Velocity[1] * Globals->Interval_Per_Tick;
        Globals->Real_Time += Globals->Interval_Per_Tick;
        Globals->Tick_Number += 1;

        __int8 Send = 0, Force = 0;
        Fakelag_Structure Fakelag{};
        Fakelag_Decide(Local_Player_Memory, Origin, Previous, Velocity, Choked, Send, Force, &Fakelag);

        QA_CHECK(Send == 0 || Send == 1, "[%s] Send_Packet %d", Tag, Send);
        QA_CHECK(Fakelag.Planned_Choke >= 0 && Fakelag.Planned_Choke <= 21, "[%s] Planned_Choke %d (min %d max %d speed %.0f)", Tag, Fakelag.Planned_Choke, C.Minimum, C.Maximum, Speed);
        QA_CHECK(Fakelag.Hide_Shot_Active == 0 || Fakelag.Hide_Shot_Active == 1, "[%s] Hide_Shot_Active %d", Tag, Fakelag.Hide_Shot_Active);
        QA_CHECK(Fakelag.Predicted_Send_Packet == 0 || Fakelag.Predicted_Send_Packet == 1, "[%s] Predicted_Send_Packet %d", Tag, Fakelag.Predicted_Send_Packet);
        if (Send == 1)
        {
            ++Run.Groups;
            Run.Min_Length = (std::min)(Run.Min_Length, Choked);
            Run.Max_Length = (std::max)(Run.Max_Length, Choked);
            if (C.Classic == 1)
            {
                QA_CHECK(Choked >= Config_Min && Choked <= Config_Max, "[%s] classic group of %d choked outside [%d, %d] (speed %.0f, mid %d, hide %d)", Tag, Choked, Config_Min, Config_Max, Speed, C.Mid_Choke, C.Hide_Shot);
                if (C.Alternative == 1 && C.Hide_Shot == 1 && Config_Max - 1 >= Config_Min && Config_Max >= 4)
                    QA_CHECK(Choked <= Config_Max - 1, "[%s] Hide_Shot headroom: group of %d choked, Maximum %d", Tag, Choked, Config_Max);
            }
            Choked = 0;
        }
        else
        {
            ++Choked;
            QA_CHECK(Choked <= 21, "[%s] %d commands choked without a send (min %d max %d speed %.0f)", Tag, Choked, C.Minimum, C.Maximum, Speed);
        }
    }
    return Run;
}

