struct Interface_Structure
{
	__int8 Additional_Bytes_1[32];

	char* String;

	__int8 Additional_Bytes_2[4];

	float Floating_Point;

	__int32 Integer;

	__int8 Additional_Bytes_3[24];
};

#include "../aim/Boost_Combat_Policy.hpp"
#include "../aim/Combat_Angles.hpp"
#include "V7_State.hpp"

Interface_Structure Interface_V7_Auto_Stop, Interface_V7_Auto_Scope, Interface_V7_Auto_Peek_Key;
Interface_Structure Interface_V7_Damage_Key, Interface_V7_Body_Key, Interface_V7_Override_Damage;
Interface_Structure Interface_V7_Left_Key, Interface_V7_Right_Key, Interface_V7_Back_Key, Interface_V7_Invert_Key;
Interface_Structure Interface_V7_Bind_Toggle, Interface_V7_Weapon_Edit, Interface_V7_Spread_Minimum;
Interface_Structure Interface_V7_Shift_Mode, Interface_V7_Shift_Maximum, Interface_V7_Network_Auto;
Interface_Structure Interface_Prediction_Model_Mode, Interface_AA_Model_Prefix_Mode, Interface_AA_Adaptation_Mode;
Interface_Structure Interface_Classic_Adaptive_Yaw, Interface_Defensive_Strafe, Interface_Air_Crouch_Desync, Interface_Smooth_Visuals;
Interface_Structure Interface_Utility_Third_Person, Interface_Utility_Command_Rate;
void V7_Utility_Camera_Command();
void V7_Utility_Rate_Command();

Interface_Structure Interface_Commentator;

// r12.8 visuals. Declared this early because Statistics.hpp and the event handlers feed the on-screen log; they are
// registered with the other visual settings further down (Implement_Extended_Interface).
#include "../render/Visuals_Overlay.hpp"
#include "../render/Hit_Sound_Wave.hpp"
// r12.9: the learned vertical aim point (Lag_Records.hpp reads it, Statistics.hpp feeds it); needed before Statistics.hpp
#include "../aim/Aim_Height_Arms.hpp"
#include "../anti_aim/Fake_Clone.hpp"
Interface_Structure Interface_Fake_Clone, Interface_Fake_Clone_Yaw, Interface_Fake_Clone_Visual;
Interface_Structure Interface_ESP_Box, Interface_ESP_Name, Interface_ESP_Health, Interface_ESP_Weapon, Interface_ESP_Info;
Interface_Structure Interface_ESP_Skeleton, Interface_ESP_Head_Dot, Interface_ESP_Flags, Interface_ESP_Offscreen, Interface_ESP_Snaplines;
Interface_Structure Interface_Bullet_Tracers, Interface_Event_Log, Interface_Event_Log_Time, Interface_Indicators, Interface_Hit_Sound;
Visuals_Event_Log Visuals_Log;
void Visuals_Log_Hit(__int8 Taken, __int32 Player, __int32 Damage, __int32 Hitgroup, __int32 Health);
void Visuals_Log_Kill(__int32 Player);
void Visuals_Log_Death(__int32 Player, __int8 Headshot);
void Visuals_Log_Shot_Result(__int32 Target, const char* Result);

// Twenty-second round: anti-aim when no enemy is sent to me, several enemies, freestanding; lag records, safe point,
// resolver hints (declared first so every header below can read them)

Interface_Structure Interface_Anti_Aim_Always;

Interface_Structure Interface_Anti_Aim_Multi;

Interface_Structure Interface_Freestanding;

Interface_Structure Interface_Anti_Aim_Learn;
Interface_Structure Interface_Anti_Aim_Side_Learn;
Interface_Structure Interface_Defense_Controller;
Interface_Structure Interface_AA_Model_Mode;
Interface_Structure Interface_AA_Model_Air_Mode;
Interface_Structure Interface_AA_Model_Probe;
Interface_Structure Interface_Opponent_Capture;
Interface_Structure Interface_Opponent_Capture_Name;
Interface_Structure Interface_Extrapolate_Recent_Curve;

// Anti_Aim_Classic (r5, Anti_Aim_Classic.hpp): 1 the old Segregation anti-aim and fakelag, 0 the r4 desync pipeline
Interface_Structure Interface_Anti_Aim_Classic;

// Anti_Aim_Classic_Flip: 0 the old source's fixed offsets, 1 (r6) mirror them after each head hit on me, 2 (r7) choose
// the side per shooter from his head hits per shot on each (Event_Processor.hpp, Anti_Aim_Classic.hpp)
Interface_Structure Interface_Anti_Aim_Classic_Flip;

// Resolver_Extrapolated (r7): my extrapolated head shots tell the resolver what they found (Aimbot.hpp, Statistics.hpp)
Interface_Structure Interface_Resolver_Extrapolated;

// Anti_Aim_Classic_Jitter (r8): classic fakelag chokes 0..N more commands after passing 64 units (Fakelag.hpp)
Interface_Structure Interface_Anti_Aim_Classic_Jitter;

// Pitch_Arm_Keep (r9): a pitch slot with hits or a learned arm survives the freeze-time stream of real pitches (Update_Animation.hpp)
Interface_Structure Interface_Pitch_Arm_Keep;

// Pitch_Close_Pass (r10): extrapolated chest hits count for the pitch arm when PREDICT CHECK saw the bullet pass his real
// spot at the aimed height (Post_Data_Update.hpp, Statistics.hpp)
Interface_Structure Interface_Pitch_Close_Pass;

// Pitch_Memory (r10): an enemy's learned fake-pitch arm is kept by name, also on disk (Bruteforce.hpp)
Interface_Structure Interface_Pitch_Memory;

// Pitch_Wall_Feedback (r10.3): record shots through a wall count for the pitch arm (Boost_Combat_Policy.hpp)
Interface_Structure Interface_Pitch_Wall_Feedback;

// Classic_Fake_Up (r10): the classic anti-aim sends pitch -180.0055 instead of Angle_X, without the 0-360 wrap
// (Copy_Command.hpp, Combat_Angles.hpp Compress_Angle_Signed)
Interface_Structure Interface_Classic_Fake_Up;

// Classic_Pitch_Learner (r11): with Classic_Fake_Up, up (-180.0055) or down (+179.9945) per shooter, both 179.91 on the
// network (Anti_Aim_Classic.hpp Classic_Pitch_Learner, Anti_Bruteforce.hpp, Event_Processor.hpp)
Interface_Structure Interface_Classic_Pitch_Learner;

// r12 (Classic_Mid_Choke): short 4-7 tick jittered fakelag when 64 units is unreachable (ground / slow air)
Interface_Structure Interface_Classic_Mid_Choke;

// r12.9.33: classic packet groups held near Maximum_Choked_Commands at every speed (Anti_Aim_Classic.hpp Classic_Full_Choke_Target)
// r12.9.34: 2 (default) holds them only when the 64-unit break is out of reach; fast groups end at the break
// (Anti_Aim_Classic.hpp Classic_Adaptive_Fast_Group)
Interface_Structure Interface_Classic_Full_Choke;

// r12 (Classic_Ground_Jitter): sent yaw jitter + Desync_Choked_Offset convergence + Micro_Move in classic mode
Interface_Structure Interface_Classic_Ground_Jitter;

// r12 (Classic_Pitch_Mix): fast decayed pitch switch and per-group up/down mixing behind 179.91 after a head hit
Interface_Structure Interface_Classic_Pitch_Mix;
// Separate per-opponent/per-movement concealed pitch defense after the first head hit.
Interface_Structure Interface_Classic_Pitch_Defense;
Interface_Structure Interface_Classic_Global_Defense;
Interface_Structure Interface_Classic_Global_Joint;
Interface_Structure Interface_Classic_Global_Command_Exposure;
Interface_Structure Interface_Classic_Global_Pitch_Recovery;
Interface_Structure Interface_Head_Point_Search;
Interface_Structure Interface_Classic_Latency_Budget;

// r12 (Pitch_Arm_Decay): exponential decay on pitch-arm hit counters + save 88.99/all switched slots in Pitch_Memory
Interface_Structure Interface_Pitch_Arm_Decay;

// r12.1 (Classic_Peek_Send): send early in cover when 3 ticks ahead puts my head in the nearest enemy's view
// (Fakelag.hpp Fakelag_Peek_Trigger). Was always on in r12 with Cover_Lag 1.
Interface_Structure Interface_Classic_Peek_Send;

// r12.3 (Sim_Stall): an enemy whose simulation time is frozen while he moves (Post_Data_Update.hpp) is shot by leading
// his latest snapshot instead of not at all. 0: r12.2 (his updates are skipped, TARGET STUCK).
Interface_Structure Interface_Sim_Stall;

// r12.4 (Shot_Break_Hold): hold the trigger up to this many commands so the packet carrying my shot also breaks lag
// compensation (Copy_Command.hpp, src/anti_aim/Shot_Break_Hold.hpp). 0: r12.3 (fire at once).
Interface_Structure Interface_Shot_Break_Hold;

// r12.5 (Resolver_Angle_Prior): resolver angles start from their logged head-hit rates instead of a flat 50%
// (Boost_Combat_Policy::Resolver_Angle_Prior). 0: r12.4.
Interface_Structure Interface_Resolver_Angle_Prior;

// Retired compatibility setting. All firing paths target the head at every health level.
Interface_Structure Interface_Lethal_Chest;

// Takeoff_Guard (r10): 0 off, 1 no jump from under 100 u/s while an enemy sees me, 2 the same under 290 u/s
// (Copy_Command.hpp, Boost_Combat_Policy.hpp)
Interface_Structure Interface_Takeoff_Guard;

extern Interface_Structure Interface_Angle_X;
extern Interface_Structure Interface_Angle_Y;

constexpr float Classic_Fake_Up_Pitch = -180.0055f;

// r11: the same network value (179.91) with the head down: under 180 after the 16-bit quantization, so the server
// clamps it to +90 (Combat_Angles test)
constexpr float Classic_Fake_Down_Pitch = 179.9945f;

// Classic_Pitch_Learner's choice for the enemy the classic anti-aim faces (Anti_Bruteforce.hpp)

bool Classic_Pitch_Down_Now();
float Classic_Pitch_Value_Now();

// The classic anti-aim's pitch setting, without the per-shooter choice (the defense configuration key)

inline float Classic_Base_Pitch()
{
	if (Interface_Classic_Fake_Up.Integer == 2) return Classic_Fake_Down_Pitch;
	return Interface_Classic_Fake_Up.Integer == 1 ? Classic_Fake_Up_Pitch : Interface_Angle_X.Floating_Point;
}

// The pitch the classic anti-aim puts in its commands

inline float Classic_Sent_Pitch()
{
	if (Interface_Classic_Fake_Up.Integer == 2)
	{
		return Classic_Fake_Down_Pitch;
	}

	if (Interface_Classic_Fake_Up.Integer != 1)
	{
		return Interface_Angle_X.Floating_Point;
	}

	return Classic_Pitch_Value_Now();
}

Interface_Structure Interface_Backtrack;

Interface_Structure Interface_Safe_Point;

Interface_Structure Interface_Resolver_No_Choke;

Interface_Structure Interface_Resolver_On_Shot;

Interface_Structure Interface_Get_Priorities;

#include "Priority.hpp"

Interface_Structure Interface_Set_Priority;

Interface_Structure Interface_Bruteforce_Memory_Tolerance;

Interface_Structure Interface_Bruteforce_Tolerance;

Interface_Structure Interface_Bruteforce_Adaptive;

Interface_Structure Interface_Resolver_Offline_Mode;

#include "../aim/Bruteforce.hpp"

Interface_Structure Interface_Bruteforce;

Interface_Structure Interface_Bruteforce_Angles;

Interface_Structure Interface_Anti_Bruteforce;

Interface_Structure Interface_Anti_Bruteforce_Angles;

Interface_Structure Interface_Anti_Bruteforce_Distance;

Interface_Structure Interface_Desync;

Interface_Structure Interface_Micro_Move;

Interface_Structure Interface_Hide_Shot;

Interface_Structure Interface_Anti_Aim_At_Threat;

Interface_Structure Interface_Fake_Pitch;

Interface_Structure Interface_Anti_Bruteforce_Interval;

Interface_Structure Interface_Pose_Break;

Interface_Structure Interface_Fake_Duck;

Interface_Structure Interface_Fake_Duck_Key;

#include "../anti_aim/Anti_Bruteforce.hpp"

Interface_Structure Interface_Statistics_Log;
Interface_Structure Interface_Runtime_Diagnostics;

Interface_Structure Interface_Headshot_Only;

// Headshot_Only: 0 off, 1 forced, 2 automatic after one player survives more
// body damage in a life than a normal player can survive.
__int8 Headshot_Only_Detected;

constexpr __int32 Headshot_Only_Body_Damage = 250;

// Gun kills without a headshot seen on this server (Event_Processor.hpp, player_death; reset on connect in
// Write_Events.hpp). Two of them prove body damage kills here, and that overrides Headshot_Only 1 and the 250-damage
// detection. Two, not one: the whole log has single body kills in sessions that were otherwise head-only (a reconnect
// to another server, or health restored late by a plugin); the head-only friends' server has none.

__int32 Headshot_Only_Body_Kills;

constexpr __int32 Headshot_Only_Body_Kills_Needed = 2;

// r12.1: head only, always. The aimbot never aims at the body: Headshot_Only, Body_Aim, V7_Body_Key and
// Body_Aim_Lethal no longer change that (the detection above still logs what the server does). Over all logs every
// chest hit of mine came from a head-aimed shot; none was a body aim.

__int8 Headshot_Only_Active()
{
	return 1;
}

Interface_Structure Interface_Wait_For_Impact;

// Path_Log (Path_Log.hpp): 1 writes PATH UPDATE / PATH SHOT lines around extrapolated shots, for offline replay

Interface_Structure Interface_Path_Log;

Interface_Structure Interface_Get_Statistics;

Interface_Structure Interface_Reset_Statistics;

#include "../aim/Unarmed_Target.hpp"

#include "../diagnostics/Statistics.hpp"

// Circle_Strafe (Strafe.hpp): 0 off, 1 while Circle_Strafe_Key is held (virtual-key code, default 67 = C)

Interface_Structure Interface_Circle_Strafe;

Interface_Structure Interface_Circle_Strafe_Key;

Interface_Structure Interface_Circle_Strafe_Variation;

// r12.9.34: at each new packet group, fast in the air, the circle strafe's preferred turn side is redrawn (Strafe.hpp),
// so the path an enemy sees one packet at a time is no steady circle he can extrapolate
Interface_Structure Interface_Circle_Strafe_Group_Flip;

Interface_Structure Interface_Target_On_Simulation;

Interface_Structure Interface_Alternative;

Interface_Structure Interface_Minimum_Choked_Commands;

Interface_Structure Interface_Maximum_Choked_Commands;

Interface_Structure Interface_Break_Lag_Maximum;

// Break_Lag_Jitter (Fakelag.hpp): after a group passes 64 units, keep choking 0..N more commands (drawn per group)

Interface_Structure Interface_Break_Lag_Jitter;

// Lag_Exploit (Copy_Command.hpp): every packet group as long as the engine can deliver, with a random length

Interface_Structure Interface_Lag_Exploit;

Interface_Structure Interface_Lag_Exploit_Minimum;

// Lag_Exploit_Desync (Packet_Start.hpp, NIGHT1717 technique): jump the sequence number the server sees on the wire
// forward by N * 150 (MULTIPLAYER_BACKUP), so the server's command timeline for me is offset from the real one

Interface_Structure Interface_Lag_Exploit_Desync;

Interface_Structure Interface_Body_Aim;

Interface_Structure Interface_Body_Aim_Misses;

Interface_Structure Interface_Body_Aim_Lethal;

Interface_Structure Interface_Hitscan_Point_Scale;

Interface_Structure Interface_Adaptive_Point_Scale;

Interface_Structure Interface_Resolve_Pitch;

Interface_Structure Interface_Autowall;

Interface_Structure Interface_Autowall_Minimum_Damage;

Interface_Structure Interface_Hitscan;

Interface_Structure Interface_Hitscan_Time_Limit;

Interface_Structure Interface_Extrapolate;

Interface_Structure Interface_Extrapolate_Minimum_Confidence;

// Forty-third round: 1 the single guess (Packet_Phase), 2 the distribution (Boost_Combat_Policy::Mixture_Best_Aim)

Interface_Structure Interface_Extrapolate_Mode;
Interface_Structure Interface_Prediction_Poses;

Interface_Structure Interface_Extrapolate_Minimum_Hit;

Interface_Structure Interface_Extrapolate_Sync;

Interface_Structure Interface_Extrapolate_Wait_Ticks;

Interface_Structure Interface_Extrapolate_Maximum_Distance;

Interface_Structure Interface_Cover_Lag;

Interface_Structure Interface_Aim_Intersection;

Interface_Structure Interface_Aim_Height;

// r12.9: learn the head height per enemy from the shots that hit or missed it (Aim_Height_Arms.hpp)
Interface_Structure Interface_Aim_Height_Adaptive;

Interface_Structure Interface_Angle_X;

Interface_Structure Interface_Anti_Aim_Roll;
Interface_Structure Interface_Yaw_Pattern;
Interface_Structure Interface_Yaw_Standing;
Interface_Structure Interface_Yaw_Moving;
Interface_Structure Interface_Yaw_Ducking;
Interface_Structure Interface_Yaw_Air;
Interface_Structure Interface_Yaw_Range;
Interface_Structure Interface_Anti_Aim_Edit_Condition;
Interface_Structure Interface_Condition_Yaw_Range[4];
Interface_Structure Interface_Condition_Desync_Minimum[4];
Interface_Structure Interface_Condition_Desync_Maximum[4];

Interface_Structure Interface_Yaw_Spin_Step;
Interface_Structure Interface_Desync_Pattern;
Interface_Structure Interface_Desync_Minimum;
Interface_Structure Interface_Desync_Maximum;

Interface_Structure Interface_First_Choked_Angle_Y;

Interface_Structure Interface_Second_Choked_Angle_Y;

Interface_Structure Interface_Angle_Y;

Interface_Structure Interface_ESP;

Interface_Structure Interface_Hud;

Interface_Structure Interface_Player_Chams;

Interface_Structure Interface_Wall_Alpha;

Interface_Structure Interface_Wall_Tint;

Interface_Structure Interface_Hit_Marker;

Interface_Structure Interface_Hit_Marker_Time;

void Precache_Apply_All();


// IVEngineClient::ClientCmd: index 7 of the engine client object (index 9 is GetPlayerForUserID, which the events use).
// Taken from the "Seg legend GPT" copy, where the menu's mouse ran on it.

void Client_Command(const char* Command)
{
	void* Engine = (void*)540435380;

	using Client_Command_Type = void(__thiscall**)(void* Engine, const char* Command);

	(*Client_Command_Type(*(unsigned __int32*)Engine + 7 * 4))(Engine, Command);
}

void Implement_Extended_Interface()
{
	auto Create_Interface = [](Interface_Structure* Interface, char* Name, char* Value, void* Handler)
	{
		if (Value == nullptr)
		{
			using Create_Command_Type = void(__thiscall*)(Interface_Structure* Interface, char* Name, void* Handler, void* Unknown_Parameter_1, void* Unknown_Parameter_2, void* Unknown_Parameter_3);

			Create_Command_Type(606174864)(Interface, Name, Handler, nullptr, nullptr, nullptr);
		}
		else
		{
			using Create_Variable_Type = void(__thiscall*)(Interface_Structure* Interface, char* Name, char* Value, void* Unknown_Parameter_1, void* Unknown_Parameter_2, void* Handler);

			Create_Variable_Type(539131040)(Interface, Name, Value, nullptr, nullptr, Handler);
            V7_Register_Setting(Interface, Name, Value, reinterpret_cast<void(*)()>(Handler));
		}

		wprintf(L"[ + ] %hs -> %p\n", Name, Interface);
	};

	#define Pointer_Name(Interface) &Interface, (char*)#Interface + 10

	Create_Interface(Pointer_Name(Interface_Commentator), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Auto_Stop), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Auto_Scope), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Auto_Peek_Key), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Damage_Key), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Body_Key), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Override_Damage), (char*)"50", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Left_Key), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Right_Key), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Back_Key), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Invert_Key), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Bind_Toggle), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Weapon_Edit), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Spread_Minimum), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Shift_Mode), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Shift_Maximum), (char*)"14", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Network_Auto), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Prediction_Model_Mode), (char*)"2", nullptr);
    Create_Interface(Pointer_Name(Interface_AA_Model_Prefix_Mode), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_AA_Adaptation_Mode), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Classic_Adaptive_Yaw), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Defensive_Strafe), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Air_Crouch_Desync), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Smooth_Visuals), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Fake_Clone), (char*)"2", nullptr);
    Create_Interface(Pointer_Name(Interface_Fake_Clone_Yaw), (char*)"135", nullptr);
    Create_Interface(Pointer_Name(Interface_Fake_Clone_Visual), (char*)"0", nullptr);
    Create_Interface(&Interface_Utility_Third_Person, (char*)"cw_thirdperson_toggle", nullptr, (void*)V7_Utility_Camera_Command);
    Create_Interface(&Interface_Utility_Command_Rate, (char*)"cw_cmdrate_one", nullptr, (void*)V7_Utility_Rate_Command);
    static char Weapon_Names[32][7][64];
    const char* Fields[7] = {"Enabled", "Damage", "Scale", "Coverage", "Spread", "Stop", "Scope"};
    for (int Weapon = 0; Weapon < 32; ++Weapon)
    {
        auto& Row = V7_Weapons[Weapon];
        Interface_Structure* Values[7] = {&Row.Enabled, &Row.Damage, &Row.Scale, &Row.Coverage, &Row.Spread, &Row.Stop, &Row.Scope};
        for (int Field = 0; Field < 7; ++Field)
        {
            snprintf(Weapon_Names[Weapon][Field], sizeof(Weapon_Names[0][0]), "V7_Weapon_%02d_%s", Weapon, Fields[Field]);
            Create_Interface(Values[Field], Weapon_Names[Weapon][Field], (char*)(Field == 0 ? "0" : "-1"), nullptr);
            auto& Setting = V7_Settings[V7_Setting_Count - 1];
            Setting.Included = true; Setting.Minimum = Field == 0 ? 0.f : -1.f;
            Setting.Maximum = Field == 1 ? 200.f : Field == 3 ? 2.f : 1.f;
        }
    }

	Create_Interface(Pointer_Name(Interface_Get_Priorities), nullptr, (void*)Get_Priorities);

	Create_Interface(Pointer_Name(Interface_Set_Priority), (char*)"1 0", (void*)Set_Priority);

	Create_Interface(Pointer_Name(Interface_Bruteforce_Memory_Tolerance), (char*)"1", (void*)Bruteforce_Reset_Memory_Tolerance);

	Create_Interface(Pointer_Name(Interface_Bruteforce_Tolerance), (char*)"0", (void*)Bruteforce_Reset_Tolerance);

	Create_Interface(Pointer_Name(Interface_Bruteforce), (char*)"1", (void*)Bruteforce_Reset);

	Create_Interface(Pointer_Name(Interface_Bruteforce_Adaptive), (char*)"1", nullptr);
	Create_Interface(Pointer_Name(Interface_Resolver_Offline_Mode), (char*)"0", (void*)Bruteforce_Offline_Mode_Changed);

	// Thirty-ninth round: best first. Record head shots per angle since 15 Nov 23:05: 0 hit 36 of 162 (22.2%), 90 30 of
	// 149 (20.1%), 45 19 of 122 (15.6%), -90 17 of 120 (14.2%), 135 10 of 105 (9.5%). Bruteforce_Adaptive learns each
	// enemy, but it starts every enemy (and every map) from nothing, where ties go in list order.

	Create_Interface(Pointer_Name(Interface_Bruteforce_Angles), (char*)"0, 90, -90, 45, -45, 135, -135, 180", (void*)Bruteforce_Set_Angles);

	Bruteforce_Set_Angles(&Interface_Bruteforce_Angles);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce), (char*)"3", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce_Angles), (char*)"90, -90", (void*)Anti_Bruteforce_Set_Angles);

	Anti_Bruteforce_Set_Angles(&Interface_Anti_Bruteforce_Angles);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce_Distance), (char*)"40", nullptr);

	Create_Interface(Pointer_Name(Interface_Desync), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Micro_Move), (char*)"40", nullptr);

	// r5: on again. The old Segregation source fired only on the last choked command of a group, so the networked
	// angles were always anti-aim. With Alternative 1 and Hide_Shot 0 every shot went out on its own with the aim
	// angles and was followed by a forced extra send: two choke-0 packets, where the third round's log had enemies
	// hitting 43%. 1 chokes the shot and sends it with the next anti-aim command: same fire rate, one tick later
	// (the shot timing and extrapolation already add that tick). It went to 0 on 24 Nov with the high-ping delivery
	// changes, not for an anti-aim reason.

	Create_Interface(Pointer_Name(Interface_Hide_Shot), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_At_Threat), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Fake_Pitch), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce_Interval), (char*)"0.5", nullptr);

	// Desync side (and, with Fake_Pitch, the real pitch) per packet group against lag compensation's missing pose
	// parameters (Pose_Break.hpp): 1 independent hidden-side random (maximum entropy), 2 alternating, 3 learns.

	Create_Interface(Pointer_Name(Interface_Pose_Break), (char*)"1", nullptr);

	// Fake duck is decoupled from Left Ctrl by default so normal crouch-bhop stays smooth.
	Create_Interface(Pointer_Name(Interface_Fake_Duck), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Fake_Duck_Key), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Statistics_Log), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Runtime_Diagnostics), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Path_Log), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Get_Statistics), nullptr, (void*)Get_Statistics);

	Create_Interface(Pointer_Name(Interface_Reset_Statistics), nullptr, (void*)Reset_Statistics);

	// Circle strafe while C is held (fortieth round, replaces Auto_Bhop): jump and strafe one way at the optimal angle

	Create_Interface(Pointer_Name(Interface_Circle_Strafe), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Circle_Strafe_Key), (char*)"67", nullptr);

	Create_Interface(Pointer_Name(Interface_Circle_Strafe_Variation), (char*)"1", nullptr);
	Create_Interface(Pointer_Name(Interface_Circle_Strafe_Group_Flip), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Target_On_Simulation), (char*)"3", nullptr);

	Create_Interface(Pointer_Name(Interface_Wait_For_Impact), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Always), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Multi), (char*)"1", nullptr);

	// Twenty-third round: off by default. While it held a side, enemies hit my head 13 times in 119 shots (10.9%)
	// against 29 in 326 (8.9%) without, in the same sessions; it changes the eye yaw they can see, not the hidden side

	Create_Interface(Pointer_Name(Interface_Freestanding), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Learn), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Anti_Aim_Side_Learn), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Defense_Controller), (char*)"1", nullptr);
    // 0 by default so normal Classic Segregation AA (2.8% baseline) + smooth bhop runs without observer solver overhead.
    Create_Interface(Pointer_Name(Interface_AA_Model_Mode), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_AA_Model_Air_Mode), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_AA_Model_Probe), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Opponent_Capture), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Opponent_Capture_Name), (char*)"Maxpro,Night1717,darkniger,Kaise", nullptr);
    Create_Interface(Pointer_Name(Interface_Extrapolate_Recent_Curve), (char*)"1", nullptr);

	// 1: Proven Segregation classic base + Fake Clone dual-pitch/side anti-lock and Classic_Mid_Choke (smooth bhop).
	Create_Interface(Pointer_Name(Interface_Anti_Aim_Classic), (char*)"1", nullptr);

	// r6: against [T-B] Gamer CSS v34 the r5 classic anti-aim took 14 hits in 25 shots, 10 in the head, and after his
	// resolver found the fixed offsets he hit 6 of his last 7 shots, all headshot kills. 1 mirrors the offsets
	// (Anti_Aim_Classic_Side) after every head hit or fatal hit, so the side he found is gone; misses and body hits
	// keep the side that worked. 0 keeps the old source's fixed offsets.
	// r7: 2 (default). In r6, flipping after every head hit kept handing Kaise/maxpro back the side he hit: 10.6% of his
	// shots in my head on +1, 3.2% on -1 (19 of 180 against 18 of 569), while everyone else hit both sides 3.6%. Now
	// each shooter's head hits per shot are kept per side and a head hit flips only if his rate on the other side is
	// no higher. The start side is -1 (Anti_Bruteforce.hpp).

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Classic_Flip), (char*)"2", nullptr);

	// r7: extrapolated shots (the target broke lag compensation) were registered without a resolver angle, so the
	// resolver never learned from them, though their bones carry its angle (Compute_Torso_Rotation). In r5-r6, head-aimed
	// extrapolated shots hit the head 13 times and the body 128 times; with his feet predicted within 8 units it was 0
	// head and 7 body in 21, so his position was right and his head wasn't where the angle put it. Kaise broke lag
	// compensation on 138 of my 163 shots at him, so his angle never moved. 1: these shots carry the angle; a head hit
	// counts for it, a body hit from a head aim counts against it and picks the next angle. Plain misses still don't
	// count (they can be path errors). 0 is the r6 behaviour.

	Create_Interface(Pointer_Name(Interface_Resolver_Extrapolated), (char*)"2", nullptr);

	// r8: the classic fakelag sent on the first command past 64 units, so every broken group had the same length at a
	// given speed. Over all logs, tiktok against the classic anti-aim while I was fast: 17 hits in 19 shots, 10 in the
	// head (52.6% of shots); against the pipeline, which jitters that send (Break_Lag_Jitter 2, made for him on 25 Nov):
	// 42 hits in 89, 20 in the head (22.5%). Classic was still better against everyone else (darkniger 4.2% against
	// 13.0%, BY Insomnia 0.4% against 4.1%). 2: each group chokes 0-2 more commands past the break, never past the cap.
	// 0 is the old source.
	// r12.9.16: now the cap of a level learned per shooter (Anti_Bruteforce.hpp, Anti_Aim_Classic_Jitter_For). Every
	// extra command is more time an enemy can shoot the spot the server keeps me on: of 7,373 enemy shots at me in the
	// air with lag compensation broken, groups sent on the first command past 64 units were hit on 15.3% and in the
	// head on 3.1%, groups with extra commands 17.9-19.2% and 4.0%. So a shooter gets 0 extra until he head-hits me
	// between packets (a rhythm learner like tiktok), then 0-1, then 0-2.

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Classic_Jitter), (char*)"3", nullptr);

	// r9: the pitch learned for an enemy's fake pitch was thrown away at round starts. 179.91 is the usual fake pitch
	// here. wd40 (29 Nov 14:57-15:07, he killed me 17 times, I killed him 3) had 0 head / 8 body hits on head-aimed record
	// shots at 90; the switch to -90 at 14:57:52 lasted 3 shots and was gone after my next spawn. Of 13 switches to -90 at
	// 179.91 in the 27-29 Nov logs, 6 were lost, each after my next spawn (4 slots, least recently seen replaced; his real
	// pitch in freeze time fills them). 203 of my 206 shots at wd40 went out at 90: 3 head hits. My extrapolated bullets
	// that passed within 8 units of his real feet, 52-66 units up: 0 head, 9 chest/arm. Head-aimed record shots at 179.91
	// over all logs: at 90, 90 head / 114 body hits; at -90, 10 / 3.
	// 1: slots with hits or a learned arm are replaced last (Pitch_Slot_Replace). 0 is r8.

	Create_Interface(Pointer_Name(Interface_Pitch_Arm_Keep), (char*)"1", nullptr);

	// r10, against wd40 and Kaise (the two best players in the logs; both send 179.91). Kaise (28 Nov 22:37-22:49, r6):
	// he killed me 20 times; my 147 shots at him, 126 extrapolated, hit 46 body / 3 head, all aimed at a head looking
	// down. My extrapolated bullets that passed within 8 units of his real feet at the aimed height: 0 head, 10
	// chest/arm, 6 misses (wd40: 0 head, 8 chest/arm, 9 misses). The pitch learner ignored all of them (extrapolated
	// body hits are not evidence), and Kaise never got a PITCH ARM line. 1: such passes count (Close_Pass_Pitch_Evidence).
	// 0 is r9.

	Create_Interface(Pointer_Name(Interface_Pitch_Close_Pass), (char*)"1", nullptr);

	// r10: what the pitch learner found for a player's fake pitch is kept under his name and in
	// Compitator_Ware_Pitch.bin, so the next game against wd40 or Kaise starts at it. 0: nothing kept or restored.

	Create_Interface(Pointer_Name(Interface_Pitch_Memory), (char*)"1", nullptr);

	// r10.3: Kaise (28 Nov 22:41, r6) took 12 head-aimed hits through a wall on records at his 179.91 pitch, standing
	// (moved 9 units), every one in the chest. The pitch learner skipped all of them (wall shots were never evidence,
	// with no reason recorded), so it never moved him to -90. The bullet does not bend through a wall. 1: a head-aimed
	// chest/stomach hit through a wall on a record counts like one in the open (arms and extrapolated shots still don't).
	// 0 is r10.

	Create_Interface(Pointer_Name(Interface_Pitch_Wall_Feedback), (char*)"1", nullptr);

	// r10: darkniger sends 179.91 too and takes head hits at 90 (40 head / 35 body on records), wd40 and Kaise don't
	// (0 head on 34 close passes). One network value, two server pitches: they send a negative pitch (about -180.1) that
	// the server clamps to -90 (up) while every client receives it mod 360 and models +90 (down). This cheat wrapped
	// its own pitch into 0-360 before sending (Compress_Angle), so it never sent one. 1: the classic anti-aim sends
	// -180.0055. If the server wraps it after all, it gets 179.99 (down), as with Angle_X 91. 0: Angle_X.

	Create_Interface(Pointer_Name(Interface_Classic_Fake_Up), (char*)"0", nullptr); // r12.9.34: Angle_X (91) by default

	// r11: fake-up worked against darkniger (r10.3, 30 Nov: 0 head hits in his 35 shots, hits per shot 6% against
	// 21-33% before), but a resolver that learns pitch (ours learned wd40's and Kaise's) would find it. +179.9945 arrives
	// as the same 179.91 with the head down. 1: start up for everyone; 2 head hits in a shooter's last 10 shots on the
	// pitch used against him switch it while facing him (PITCH SIDE in the log). 0: always up (r10).

	Create_Interface(Pointer_Name(Interface_Classic_Pitch_Learner), (char*)"1", nullptr);

	// r12.1: r12 turned these four on together (plus Classic_Peek_Send), and in its 4 sessions enemies hit my head on 27
	// of 149 shots (18.1%; r7.1-r11 6.8%). Each is now tested alone, one per session: Classic_Mid_Choke first.

	// r12.9.12: retired with the shared global defense, the ping budget and the pitch defense below. They load from old
	// profiles and change nothing; the classic anti-aim is r11's (Anti_Bruteforce.hpp, docs/AA_R12_9_12.md).

	Create_Interface(Pointer_Name(Interface_Classic_Mid_Choke), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Classic_Full_Choke), (char*)"2", nullptr);

	Create_Interface(Pointer_Name(Interface_Classic_Ground_Jitter), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Classic_Pitch_Mix), (char*)"0", nullptr);
	Create_Interface(Pointer_Name(Interface_Classic_Pitch_Defense), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Classic_Global_Defense), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Classic_Global_Joint), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Classic_Global_Command_Exposure), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Classic_Global_Pitch_Recovery), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Head_Point_Search), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Classic_Latency_Budget), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Pitch_Arm_Decay), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Classic_Peek_Send), (char*)"0", nullptr);

	// r12.3: Гитлер Капут! (3 Dec 16:47) fired 37 shots at me, I fired 2: his simulation time sat on a whole second
	// (14387.000 with the server at 14387.41) while 812 of his updates moved him, so every scan found no record and no
	// extrapolation. The same in r7.1-r10 logs (#6: 12467 of 14539 updates).

	Create_Interface(Pointer_Name(Interface_Sim_Stall), (char*)"1", nullptr);

	// r12.4: with Hide_Shot the command after a shot is sent at once. Fast (290 u/s or more), that packet left me under
	// 64 units from my last one: a record enemies can shoot. Over all r logs, shots at me while fast hit my head 40 of 459
	// times with my lag compensation intact (8.7%) and 224 of 5719 with it broken (3.9%). 5: hold up to 5 commands
	// (50 ms) when the shot's packet would break lag compensation by then, never past the fakelag's cap. 0: off.

	Create_Interface(Pointer_Name(Interface_Shot_Break_Hold), (char*)"6", nullptr);

	// r12.5: the resolver started every untried angle at a 50% head-hit chance, so after one miss it tried each angle in
	// list order before trusting the evidence. 1: start each at its logged rate (0 and 45: ~21%, 90: ~14.5%, 135: ~11.6%).

	Create_Interface(Pointer_Name(Interface_Resolver_Angle_Prior), (char*)"1", nullptr);

	// r12.5: the user's call: head only, except a chest shot that kills. My head-aimed record shots hit something 45% of
	// the time and the head 17.6% (deagle, whole log), so against a known low-health enemy a lethal chest point is the
	// surer kill. 2: chest first when it kills; 1: only when the head can't be hit; 0: head only (r12.4).

	Create_Interface(Pointer_Name(Interface_Lethal_Chest), (char*)"0", nullptr);

	// r10: in the air under 290 u/s, enemies hit my head on 43.9% of shots (61 of 139 in r5-r8; standing 2.6%, fast in
	// the air 3.8%), and no anti-aim hides it there (the r4 pipeline: 37.0%). Under 100 u/s it was 29 of 43. 1: no jump
	// from under 100 u/s while an enemy sees me (a running takeoff and any bhop chain go as before). 2: under 290 u/s
	// (costs the start of a bhop in sight). 0: off.
	// r12.3 set 2 from "slow air" head rates (34.9% r5-r11, 75% on 3 Dec). r12.5: back to 1. Those rates were mostly fatal
	// hits logged after my death (move type 0: the corpse's state, see Statistics_Format_My_State). Alive, under 290 u/s
	// in the air: 1 head hit in 33 shots (r5-r11), 2 in 10 (r12+). Mode 2 only held bhop starts in sight. Even mode 1's r10
	// evidence counted those lines; 0 is worth a test of its own.

	Create_Interface(Pointer_Name(Interface_Takeoff_Guard), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Backtrack), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Safe_Point), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Resolver_No_Choke), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Resolver_On_Shot), (char*)"1", nullptr);

	// 1: the regular server is headshot-only. With 2, detection needed 250 body damage in one life every session:
	// 2026-11-16 20:17 fired 108 body-aimed shots in the first 2 minutes before it switched (20:36: 18, 20:42: 10).
	// Set 2 on a server where body damage counts.
	Create_Interface(Pointer_Name(Interface_Headshot_Only), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Alternative), (char*)"1", nullptr);

	// r5: the old Segregation source's 2 (was 1)

	Create_Interface(Pointer_Name(Interface_Minimum_Choked_Commands), (char*)"2", nullptr);

	// Forty-fifth round: 21 -> 14, against rubber-banding. 14 choked plus the sent command is 15, all "new" commands
	// of one packet. Past that Send_Move.hpp puts the rest in the 7 backup slots and fakes dropped packets so the
	// server runs them, and past 21 they are lost: the README already noted that 21-command groups rubber-banded.
	// Boost_Combat_Policy::Choke_Target adds its 0-3 jitter on top of a 12-14 command break, so groups of 15-17
	// still happened at 470-550 u/s with the cap at 21. Set it back to 21 to allow the longer groups again.
	// r5: back to the old Segregation source's 21 for its anti-aim (22 commands = 15 new + 7 backup, the most one
	// packet carries). If COMMANDS LOST or rubber-banding shows up in the log, lower it from the menu.

	Create_Interface(Pointer_Name(Interface_Maximum_Choked_Commands), (char*)"21", nullptr);

	// The longest packet group still used to break lag compensation (commands). A break that needs more is not
	// tried: short groups instead. 21 = always break when the speed allows it, as before the twenty-seventh round.
	// Thirty-ninth round: 7 -> 14 (breaks from about 470 u/s at 100 tick instead of 940). The twenty-seventh round's
	// "8+ commands get hit more" compared different speeds. At the same speed (whole log, head hits per enemy shot):
	// 300-600 u/s intact 30 of 149 (20.1%), broken with 8-13 commands 7 of 38 (18.4%), with 14+ 2 of 23 (8.7%);
	// 600-940 u/s intact 36 of 243 (14.8%), broken with 8-13 13 of 97 (13.4%). Never worse, better at 14+.
	// Forty-first round: back to 7. Against BY Insomnia (#2), whose cheat predicts my packets, the whole log: broken
	// groups of 4-7 commands 31 head hits in 600 of his shots (5.2%), 8+ 17 in 82 (20.7%), intact 55 in 409 (13.4%);
	// at 500-900 u/s broken 7+ 15 of 73 (20.5%) against intact 13 of 98 (13.3%). The server holds me on one spot for
	// the whole group, and a predictor knows when it ends.

	// Forty-second round: 0 = learn between 7 and 14 per session (Pose_Break.hpp, Break_Lag_Current). Against noctorix
	// (#1) intact lag compensation at 450-940 u/s took 12 hits in 47 shots (25.5%): the right value depends on the
	// opponent. 1-21 still fixes it.

	// Forty-fourth round: the default is 0 (learn), as the comment above and the README already said; the code still
	// created it as 7, so without a config line the learner never ran (and against ᴮ³™⁰ on 15-16 Nov it was 7).

	Create_Interface(Pointer_Name(Interface_Break_Lag_Maximum), (char*)"0", nullptr);

	// Break-lag jitter: sending on the first command past 64 units makes every broken group the same length at a
	// given speed (7 at 1000 u/s, 100 tick), a steady rhythm an enemy's packet-count predictor gets right every time.
	// tiktok, 25 Nov: 9 head hits in 43 shots at me with lagcomp broken. 0..2 extra commands drop an ideal predictor's
	// count accuracy from 100% to ~86% (renewal simulation) for +1 tick of mean exposure. 0 restores v7.6.

	Create_Interface(Pointer_Name(Interface_Break_Lag_Jitter), (char*)"1", nullptr);

	// Lag exploit: 0 off (the speed-derived choke above), 1 every packet group Lag_Exploit_Minimum-21 commands long
	// (random per group), no early send at 64 units. Off by default: not tried in the game yet. At equal speed, breaks
	// with 14+ commands were hit less than intact lag compensation (Break_Lag_Maximum above, 23 shots), and long
	// groups standing still were never measured: compare LAG EXPLOIT on / off in the log.

	Create_Interface(Pointer_Name(Interface_Lag_Exploit), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Lag_Exploit_Minimum), (char*)"7", nullptr);

	// Lag exploit desync (NIGHT1717 technique): 0 off, N jumps the on-wire outgoing sequence forward by N * 150
	// command slots. Kept 0 by default because server timeline offset triggers prediction errors / sluggish bhop.

	Create_Interface(Pointer_Name(Interface_Lag_Exploit_Desync), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Body_Aim), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Body_Aim_Misses), (char*)"2", nullptr);

	Create_Interface(Pointer_Name(Interface_Body_Aim_Lethal), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Hitscan_Point_Scale), (char*)"0.7", nullptr);

	Create_Interface(Pointer_Name(Interface_Adaptive_Point_Scale), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Resolve_Pitch), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Autowall), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Autowall_Minimum_Damage), (char*)"30", nullptr);

	Create_Interface(Pointer_Name(Interface_Hitscan), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Hitscan_Time_Limit), (char*)"2", nullptr);

	Create_Interface(Pointer_Name(Interface_Extrapolate), (char*)"1", nullptr);

	// Latest fast-target session: prediction confidence below 70% hit 0/5, 70-84% hit 2/9, 85%+ hit 6/12.
	// Keep this configurable because packet rhythm and local latency vary between servers.
	Create_Interface(Pointer_Name(Interface_Extrapolate_Minimum_Confidence), (char*)"0.75", nullptr);

	// Extrapolate_Mode 2 (default): aim at the point with the best chance over every tick his last packet can come
	// on and his measured path spread; fire when that chance is Extrapolate_Minimum_Hit or more (it is the expected
	// head hit rate: tests/distribution_prediction.cpp, 5.7% hit against 6.1% expected). Mode 1: the old single
	// guess with Extrapolate_Minimum_Confidence. Mode 2 needs 8 of his packet groups seen, the old one runs before that.

	Create_Interface(Pointer_Name(Interface_Extrapolate_Mode), (char*)"2", nullptr);
    Create_Interface(Pointer_Name(Interface_Prediction_Poses), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Extrapolate_Minimum_Hit), (char*)"0.005", nullptr);

	// Forty-fourth round, Extrapolate_Mode 2: 1 = hold a shot at a lag-comp breaker for his next update when his groups
	// are long enough that a shot fired the moment it arrives still finds him on that spot (Boost_Combat_Policy::
	// Sync_Hold: half or more likely, twice the chance of now, at most his mean group + 5 ticks and 0.35 s). 0 = off.

	Create_Interface(Pointer_Name(Interface_Extrapolate_Sync), (char*)"1", nullptr);
	// Shared optional-wait budget across single-phase, mixture and synchronization holds.
	Create_Interface(Pointer_Name(Interface_Extrapolate_Wait_Ticks), (char*)"0", nullptr);

	// Headshot-only: no led head shot past this many units (0 = no limit). Whole log to 2026-11-16 21:19: led head
	// shots hit the head 19 of 1279 under 1000 units and 1 of 368 beyond (record shots beyond 1000: 45 of 269), so
	// the far ones only emptied the magazine before a closer fight.
	Create_Interface(Pointer_Name(Interface_Extrapolate_Maximum_Distance), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Cover_Lag), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Aim_Intersection), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Aim_Height), (char*)"0.7", nullptr);

	Create_Interface(Pointer_Name(Interface_Aim_Height_Adaptive), (char*)"1", nullptr);

	// r5: the old Segregation source's pitch (was 180, which Fake_Pitch and Resolve_Pitch are built around)

	Create_Interface(Pointer_Name(Interface_Angle_X), (char*)"91", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Roll), (char*)"0", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Pattern), (char*)"10", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Standing), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Moving), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Ducking), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Air), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Range), (char*)"25", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Spin_Step), (char*)"35", nullptr);
	Create_Interface(Pointer_Name(Interface_Desync_Pattern), (char*)"3", nullptr);
	Create_Interface(Pointer_Name(Interface_Desync_Minimum), (char*)"65", nullptr);
	Create_Interface(Pointer_Name(Interface_Desync_Maximum), (char*)"90", nullptr);
    Create_Interface(Pointer_Name(Interface_Anti_Aim_Edit_Condition), (char*)"0", nullptr);
    const char* Conditions[] = {"Standing", "Moving", "Ducking", "Air"};
    static char Condition_Names[4][3][64];
    for (int Condition = 0; Condition < 4; ++Condition)
    {
        snprintf(Condition_Names[Condition][0], 64, "Yaw_%s_Range", Conditions[Condition]);
        Create_Interface(&Interface_Condition_Yaw_Range[Condition], Condition_Names[Condition][0], (char*)"-1", nullptr);
        snprintf(Condition_Names[Condition][1], 64, "Desync_%s_Minimum", Conditions[Condition]);
        Create_Interface(&Interface_Condition_Desync_Minimum[Condition], Condition_Names[Condition][1], (char*)"-1", nullptr);
        snprintf(Condition_Names[Condition][2], 64, "Desync_%s_Maximum", Conditions[Condition]);
        Create_Interface(&Interface_Condition_Desync_Maximum[Condition], Condition_Names[Condition][2], (char*)"-1", nullptr);
    }


	// r5: the old Segregation source's yaws (were 180, 180, 180): choked commands alternate +46 / +136 from the
	// direction to the target, the sent one is -135
	//
	// r12.9.17 tested a backwards sent yaw (180): fareeder hit my head on 7 of 70 shots (10%) and killed me 5 times
	// in two minutes, all headshots, through every side flip, pitch switch and extra-choke level the learners tried
	// (with 180 the sent yaw is the same on both sides, so a flip barely moves the head). Classic with -135: 3.4-5.7%
	// per shot on r12.9.12-r12.9.16. r12.9.18 is back to -135.

	Create_Interface(Pointer_Name(Interface_First_Choked_Angle_Y), (char*)"46", nullptr);

	Create_Interface(Pointer_Name(Interface_Second_Choked_Angle_Y), (char*)"136", nullptr);

	Create_Interface(Pointer_Name(Interface_Angle_Y), (char*)"-135", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Hud), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Player_Chams), (char*)"1", (void*)Precache_Apply_All);

	// Opaque by default: under 1 every world surface goes through the engine's translucent pass (sorted, no depth
	// write, the whole map overdrawn), a frame-rate cost the cheat's own timers never see. Visual only: ESP and
	// Player_Chams still show enemies through walls. Set it below 1 for see-through walls.

	Create_Interface(Pointer_Name(Interface_Wall_Alpha), (char*)"1", (void*)Precache_Apply_All);

	Create_Interface(Pointer_Name(Interface_Wall_Tint), (char*)"0.75 0.75 0.75", (void*)Precache_Apply_All);

	Create_Interface(Pointer_Name(Interface_Hit_Marker), (char*)"2", nullptr);

	Create_Interface(Pointer_Name(Interface_Hit_Marker_Time), (char*)"1.5", nullptr);

	// r12.8: one switch per ESP element, the on-screen event log and the local indicators. Defaults keep the look of
	// r12.7.9 (corner boxes, bar, name, weapon, flags, skeleton, head dot, arrows, tracers); snaplines are new and off.

	Create_Interface(Pointer_Name(Interface_ESP_Box), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Name), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Health), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Weapon), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Info), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Skeleton), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Head_Dot), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Flags), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Offscreen), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP_Snaplines), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Bullet_Tracers), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Event_Log), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Event_Log_Time), (char*)"6", nullptr);

	Create_Interface(Pointer_Name(Interface_Indicators), (char*)"1", nullptr);

	// Off by default: a sound the player did not ask for is the one change here that is heard rather than seen
	Create_Interface(Pointer_Name(Interface_Hit_Sound), (char*)"0", nullptr);

	Statistics_Log("AA MODE -> %s | pitch %.1f | choked yaw %+.0f (even) / %+.0f (odd), sent %+.0f | choke %d-%d, send past 64 units plus 0-%d learned per shooter (starts 0) | side after head hit %d (0 fixed, 1 flip, 2 learned per shooter), start %+.0f | no enemy sent: %s | resolver learns from extrapolated shots %d | aimbot send rules unchanged: alternative %d hide shot %d",
		Interface_Anti_Aim_Classic.Integer == 1 ? "classic Segregation" : "r4 desync pipeline", Interface_Anti_Aim_Classic.Integer == 1 ? Classic_Sent_Pitch() : Interface_Angle_X.Floating_Point,
		Interface_First_Choked_Angle_Y.Floating_Point, Interface_Second_Choked_Angle_Y.Floating_Point, Interface_Angle_Y.Floating_Point,
		Interface_Minimum_Choked_Commands.Integer, Interface_Maximum_Choked_Commands.Integer, Interface_Anti_Aim_Classic_Jitter.Integer,
		Interface_Anti_Aim_Classic_Flip.Integer, Anti_Aim_Classic_Effective_Side(), Interface_Anti_Aim_Always.Integer == 1 ? "last enemy faced 10 s, then view" : "no anti-aim",
		Interface_Resolver_Extrapolated.Integer, Interface_Alternative.Integer, Interface_Hide_Shot.Integer);
    Statistics_Log("AA LEARNING CONFIG -> command exposure %d pitch recovery %d | packet firing tags retained; firing angles and send rules unchanged",
        Interface_Classic_Global_Command_Exposure.Integer,Interface_Classic_Global_Pitch_Recovery.Integer);
	Statistics_Log("COMPITATOR v7.6.1-r12.9.26 -> steady-turn hold: an extrapolated shot waits while his turn rate changes by 8 deg/s + 40 deg/s per second waited or more (at most 0.75 s; replayed AK fights vs amd: within 4 units per shot 7.8%% -> 14.0%%, hits per second 1.05x) | r12.9.21: phase hold: an extrapolated shot waits (at most 0.6 of his packet group, then fires anyway) until it falls 0.30-0.75 into his group (replay of 579 shots: 33.5%% within 16 units there against 18.4%% outside, both file halves) | r12.9.20: jump fix: the choke breaks on the grounded takeoff and landing ticks so jumps and bhops are not eaten under long packet groups | P requests cl_cmdrate 100 | lag exploit desync setting (NIGHT1717: on-wire sequence jumped forward N*150), default off, experimental | r12.9.19: extrapolated aim at his packet rhythm (median of his last 5 groups, last whole group before my shot) on his raw 3-packet turn (replay: 26.6%% within 16 units vs 19.6%%) | circle strafe runs on the ground before its jump (ground pre-speed) | r12.9.18: sent yaw back to -135 (backwards 180 tested: 10%% head per shot) | adaptive fakelag margin from measured origin corrections (1.5x recent largest, halving per second, 0.5-16 units) | r12.9.17: adaptive fakelag: send on the command that itself breaks 64 units | adaptive circle strafe: gentlest verified curve in quarter steps (strength 2 adds no speed), eased a quarter step per clear command, full-gain reversal first | r12.9.16: classic side per shooter (a head hit moves only his side); classic extra choke learned per shooter (0 until he head-hits me between packets, max 0-2) | r12.9.15: unarmed (T-pose) targets: head center, resolver not stepped or trained | r12.9.14: T-pose hold removed (it stripped my primary; no sign the bug protects anyone); enemy weapon in SHOT COMMAND | r11 classic anti-aim restored (per-shooter side and pitch, full choke groups; global defense, short ground groups, ping budget and pitch defense retired) | chord-turn forecast (circle fits shadow only) and Midnight glass menu with embedded Montserrat | identity-safe feedback and bounded head-ray capture | offline-selected baseline policies | bounded pitch priors and qualified height trials | mixed-packet AA evidence and non-weakening side/pitch recovery | verified head-point selection and global joint side/pitch learning | passive runtime diagnostics, unique-frame accounting and checked log IO | head-only result credit, stable height learning and air AA shadow default | bounded extrapolated resolver prior, pose exploration and validated recent curves | six-byte AA hook profile corrected with native status diagnostics | focused opponent telemetry (Maxpro/Kaise) | native v34 standing/moving AA model with submitted observer tracking | head aim height learned per enemy (Aim_Height_Adaptive), log of my speed before a hit, shot stance and height in MY SHOT | visuals pack (per-element ESP, event log, indicators) on top of r12.7.9 combat | fire-priority global AA, alternate head points and resolver mode 2 | private choked-side selection with independent sent yaw and adaptive group ceiling | weighted global defense, resolver exploration and curved-path calibration | low-speed recovery and stable tight turns | tighter adaptive circle strafe with swept lookahead | latency-aware backtrack probes, interpolation ticks and submitted animation | high-ping queue budget %d | global AA %d (four shared movement rows, private packet phase and first-packet pitch mixing) | corrected pose attribution and recent curve recovery | legacy adaptive pitch defense %d (used with global defense off) | strict head only at every health level (legacy chest setting ignored) | resolver angle prior (Resolver_Angle_Prior %d) | hits read after my death use my last alive state | legacy shot-break hold %d commands (bypassed in global AA) | frozen sim time enemies shot at their latest snapshot (Sim_Stall %d) | takeoff guard %d (2: no slow jump in sight) (Headshot_Only, Body_Aim, body key, lethal fallback and Aim_Intersection ignored) | r12 features one at a time, r11 defaults otherwise | classic ground mid-choke 4-7 (Classic_Mid_Choke %d) | classic peek send (Classic_Peek_Send %d) | classic ground yaw jitter + desync convergence + micro-move (Classic_Ground_Jitter %d) | classic per-group pitch mixing behind 179.91 (Classic_Pitch_Mix %d) | pitch-arm decay & 88.99 memory (Pitch_Arm_Decay %d) | symmetric 7-angle resolver + separate extrap table (Resolver_Extrapolated %d) | pose-aware prediction (%d) | classic pitch learned per shooter (Classic_Pitch_Learner %d) | pitch evidence from close extrapolated passes (Pitch_Close_Pass %d) | pitch arms remembered by name (Pitch_Memory %d) | wall hits on records count for pitch (Pitch_Wall_Feedback %d) | classic fake-up pitch (Classic_Fake_Up %d) | takeoff guard (Takeoff_Guard %d) | learned pitch arms kept through round starts (Pitch_Arm_Keep %d) | classic fakelag jitter past 64 units (0-%d) | compiled %s %s",
		Interface_Classic_Latency_Budget.Integer, Interface_Classic_Global_Defense.Integer, Interface_Classic_Pitch_Defense.Integer, Interface_Resolver_Angle_Prior.Integer, Interface_Shot_Break_Hold.Integer, Interface_Sim_Stall.Integer, Interface_Takeoff_Guard.Integer,
		Interface_Classic_Mid_Choke.Integer, Interface_Classic_Peek_Send.Integer, Interface_Classic_Ground_Jitter.Integer, Interface_Classic_Pitch_Mix.Integer,
		Interface_Pitch_Arm_Decay.Integer, Interface_Resolver_Extrapolated.Integer, Interface_Prediction_Poses.Integer,
		Interface_Classic_Pitch_Learner.Integer, Interface_Pitch_Close_Pass.Integer, Interface_Pitch_Memory.Integer,
		Interface_Pitch_Wall_Feedback.Integer, Interface_Classic_Fake_Up.Integer, Interface_Takeoff_Guard.Integer,
		Interface_Pitch_Arm_Keep.Integer, Interface_Anti_Aim_Classic_Jitter.Integer, __DATE__, __TIME__);
    Statistics_Log("V7 DEFAULTS -> shift mode %d maximum %d (local validation plus idle trials required; server effects unconfirmed) | spread minimum %.2f (private RNG verification required) | grounded stop %d scope %d peek key %d | jitter adaptation %d | session %u",
        Interface_V7_Shift_Mode.Integer, Interface_V7_Shift_Maximum.Integer, Interface_V7_Spread_Minimum.Floating_Point,
        Interface_V7_Auto_Stop.Integer, Interface_V7_Auto_Scope.Integer, Interface_V7_Auto_Peek_Key.Integer,
        Interface_V7_Network_Auto.Integer, V7_Session);
    Statistics_Log("REPLAY POLICY -> prediction %d prefix %d adaptation %d (0 baseline, 1 shadow, 2 control) | defaults selected by offline gates | focused diagnostics include Maxpro, Night1717 and Kaise",
        Interface_Prediction_Model_Mode.Integer,Interface_AA_Model_Prefix_Mode.Integer,Interface_AA_Adaptation_Mode.Integer);
    Statistics_Log("AIM POLICY -> strict head only at every health level | optional wait %d ticks | hide shot %d | offline resolver %d | extrapolated resolver mode %d | global AA bypasses defensive shot hold",
        Interface_Extrapolate_Wait_Ticks.Integer,
        Interface_Hide_Shot.Integer, Interface_Resolver_Offline_Mode.Integer, Interface_Resolver_Extrapolated.Integer);
    Statistics_Log("ADAPTIVE POLICY -> pose prediction %d (6 timing hypotheses, 3 proposed yaw centers) | yaw pattern %d (9 shuffled, 10 adaptive) | yaw states 0 steady 1 alternating 2 sweeping 3 irregular | modeled scores require live validation",
        Interface_Prediction_Poses.Integer, Interface_Yaw_Pattern.Integer);
    Statistics_Log("SIDE POLICY -> learn %d in random pose mode | cold-start personal feedback bounded 40-60%% | mature evidence bounded 25-75%% after 3 outcomes per side | unknown/firing packets excluded | timestamps estimated",
        Interface_Anti_Aim_Side_Learn.Integer);

	Statistics_Log("SETTINGS -> %d registered of 512 for the menu and profiles, %d dropped%s", V7_Setting_Count, V7_Setting_Dropped,
		V7_Setting_Dropped ? " (their menu rows and profile entries do nothing: raise V7_Settings in V7_State.hpp)" : "");
	Statistics_Log("FAKE CLONE -> mode %d decoy yaw %.0f visual %d | lag exploit %d (%d-%d) sequence desync %d (%+d slots) | aa model %d/%d | air crouch %d | mid choke %d",
		Interface_Fake_Clone.Integer, Interface_Fake_Clone_Yaw.Floating_Point, Interface_Fake_Clone_Visual.Integer,
		Interface_Lag_Exploit.Integer, Interface_Lag_Exploit_Minimum.Integer, Interface_Maximum_Choked_Commands.Integer,
		Interface_Lag_Exploit_Desync.Integer, Interface_Lag_Exploit_Desync.Integer * 150,
		Interface_AA_Model_Mode.Integer, Interface_AA_Model_Air_Mode.Integer,
		Interface_Air_Crouch_Desync.Integer, Interface_Classic_Mid_Choke.Integer);

    Statistics_Log("UTILITY KEYS -> V/P handlers registered; window hook and frame polling, saved bindings untouched; individual actions report native state");

}
