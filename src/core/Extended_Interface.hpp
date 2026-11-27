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
Interface_Structure Interface_One_Tap, Interface_One_Tap_Recovery_Ticks, Interface_One_Tap_Forecast_Minimum;
Interface_Structure Interface_AA_Safe_Diversity;
Interface_Structure Interface_Utility_Third_Person, Interface_Utility_Command_Rate;
Interface_Structure Interface_Utility_Network_Fast;
void V7_Utility_Camera_Command();
void V7_Utility_Rate_Command();
void V7_Utility_Network_Fast_Command();

Interface_Structure Interface_Commentator;

// Twenty-second round: anti-aim when no enemy is sent to me, several enemies, freestanding; lag records, safe point,
// resolver hints (declared first so every header below can read them)

Interface_Structure Interface_Anti_Aim_Always;

Interface_Structure Interface_Anti_Aim_Multi;

Interface_Structure Interface_Freestanding;

Interface_Structure Interface_Anti_Aim_Learn;
Interface_Structure Interface_Anti_Aim_Side_Learn;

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

Interface_Structure Interface_Headshot_Only;

// Headshot_Only: 0 off, 1 forced, 2 automatic after one player survives more
// body damage in a life than a normal player can survive.
__int8 Headshot_Only_Detected;

constexpr __int32 Headshot_Only_Body_Damage = 250;

// Gun kills without a headshot seen on this server (Event_Processor.hpp, player_death; reset on connect in
// Write_Events.hpp). Two of them prove body damage kills here and switch the automatic mode (Headshot_Only 2, and
// its 250-damage detection) back to body aim. Headshot_Only 1 is forced and stays head-only regardless (user
// decision, kept again for v7.6.33): the logs to 27 Nov show such kills on the head-only server only with the scout,
// USP and G3SG1 (7 of them), never with rifles or pistols the aimbot used, so BODY KILL lines record the weapon of
// each one without changing the policy.

__int32 Headshot_Only_Body_Kills;

constexpr __int32 Headshot_Only_Body_Kills_Needed = 2;

__int8 Headshot_Only_Active()
{
	if (Interface_Headshot_Only.Integer == 1)
	{
		return 1;
	}
	if (Headshot_Only_Body_Kills >= Headshot_Only_Body_Kills_Needed)
	{
		return 0;
	}

	return Interface_Headshot_Only.Integer == 2 && Headshot_Only_Detected == 1;
}

Interface_Structure Interface_Wait_For_Impact;

// Path_Log (Path_Log.hpp): 1 writes PATH UPDATE / PATH SHOT lines around extrapolated shots, for offline replay

Interface_Structure Interface_Path_Log;

Interface_Structure Interface_Get_Statistics;

Interface_Structure Interface_Reset_Statistics;

#include "../diagnostics/Statistics.hpp"

// Circle_Strafe (Strafe.hpp): 0 off, 1 while Circle_Strafe_Key is held (virtual-key code, default 67 = C)

Interface_Structure Interface_Circle_Strafe;

Interface_Structure Interface_Circle_Strafe_Key;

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

Interface_Structure Interface_Body_Aim;

Interface_Structure Interface_Body_Aim_Misses;

Interface_Structure Interface_Body_Aim_Lethal;

Interface_Structure Interface_Hitscan_Point_Scale;

Interface_Structure Interface_Adaptive_Point_Scale;

Interface_Structure Interface_Resolve_Pitch;

Interface_Structure Interface_Autowall;

Interface_Structure Interface_Autowall_Minimum_Damage;
Interface_Structure Interface_Autowall_Strict;

Interface_Structure Interface_Hitscan;

Interface_Structure Interface_Hitscan_Time_Limit;

Interface_Structure Interface_Extrapolate;

Interface_Structure Interface_Extrapolate_Minimum_Confidence;

// Forty-third round: 1 the single guess (Packet_Phase), 2 the distribution (Boost_Combat_Policy::Mixture_Best_Aim)

Interface_Structure Interface_Extrapolate_Mode;
Interface_Structure Interface_Prediction_Poses;
Interface_Structure Interface_Extrapolate_Record_Head;
Interface_Structure Interface_Extrapolate_Clock_Gap;
Interface_Structure Interface_Shoot_Frozen;

Interface_Structure Interface_Extrapolate_Minimum_Hit;

Interface_Structure Interface_Extrapolate_Sync;

Interface_Structure Interface_Extrapolate_Wait_Ticks;

Interface_Structure Interface_Extrapolate_Maximum_Distance;

Interface_Structure Interface_Cover_Lag;

Interface_Structure Interface_Send_After_Shot;

Interface_Structure Interface_Aim_Intersection;

Interface_Structure Interface_Aim_Height;

Interface_Structure Interface_Angle_X;

Interface_Structure Interface_Anti_Aim_Roll;
Interface_Structure Interface_Animation_Desync;
Interface_Structure Interface_Record_Budget_Ms;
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
Interface_Structure Interface_ESP_Weapon;
Interface_Structure Interface_ESP_Offscreen;
Interface_Structure Interface_ESP_Last_Seen;
Interface_Structure Interface_AA_Exposure_Guard;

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
    Create_Interface(Pointer_Name(Interface_V7_Auto_Stop), (char*)"0", nullptr);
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
    Create_Interface(Pointer_Name(Interface_V7_Shift_Mode), (char*)"3", nullptr);
    Create_Interface(Pointer_Name(Interface_One_Tap), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_One_Tap_Recovery_Ticks), (char*)"6", nullptr);
    Create_Interface(Pointer_Name(Interface_One_Tap_Forecast_Minimum), (char*)"0.25", nullptr);
    Create_Interface(Pointer_Name(Interface_AA_Safe_Diversity), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Shift_Maximum), (char*)"21", nullptr);
    Create_Interface(Pointer_Name(Interface_V7_Network_Auto), (char*)"1", nullptr);
    Create_Interface(&Interface_Utility_Third_Person, (char*)"cw_thirdperson_toggle", nullptr, (void*)V7_Utility_Camera_Command);
    Create_Interface(&Interface_Utility_Command_Rate, (char*)"cw_cmdrate_one", nullptr, (void*)V7_Utility_Rate_Command);
    Create_Interface(&Interface_Utility_Network_Fast, (char*)"cw_network_fast", nullptr, (void*)V7_Utility_Network_Fast_Command);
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

	Create_Interface(Pointer_Name(Interface_Bruteforce_Angles), (char*)"0, 90, 45, -90, 135, -45, -135, 180", (void*)Bruteforce_Set_Angles);

	Bruteforce_Set_Angles(&Interface_Bruteforce_Angles);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce), (char*)"3", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce_Angles), (char*)"90, -90", (void*)Anti_Bruteforce_Set_Angles);

	Anti_Bruteforce_Set_Angles(&Interface_Anti_Bruteforce_Angles);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce_Distance), (char*)"40", nullptr);

	Create_Interface(Pointer_Name(Interface_Desync), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Micro_Move), (char*)"40", nullptr);

	Create_Interface(Pointer_Name(Interface_Hide_Shot), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_At_Threat), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Fake_Pitch), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Bruteforce_Interval), (char*)"0.5", nullptr);

	// Desync side (and, with Fake_Pitch, the real pitch) per packet group against lag compensation's missing pose
	// parameters (Pose_Break.hpp): 1 independent hidden-side random (maximum entropy), 2 alternating, 3 learns.

	Create_Interface(Pointer_Name(Interface_Pose_Break), (char*)"1", nullptr);

	// Duck state changed between his record and his shot (Fake_Duck.hpp): 1 while the key is held (17, Ctrl), 2 also
	// always in the air

	Create_Interface(Pointer_Name(Interface_Fake_Duck), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Fake_Duck_Key), (char*)"17", nullptr);

	Create_Interface(Pointer_Name(Interface_Statistics_Log), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Path_Log), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Get_Statistics), nullptr, (void*)Get_Statistics);

	Create_Interface(Pointer_Name(Interface_Reset_Statistics), nullptr, (void*)Reset_Statistics);

	// Circle strafe while C is held (fortieth round, replaces Auto_Bhop): jump and strafe one way at the optimal angle

	Create_Interface(Pointer_Name(Interface_Circle_Strafe), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Circle_Strafe_Key), (char*)"67", nullptr);

	Create_Interface(Pointer_Name(Interface_Target_On_Simulation), (char*)"3", nullptr);

	Create_Interface(Pointer_Name(Interface_Wait_For_Impact), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Always), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Multi), (char*)"1", nullptr);

	// Twenty-third round: off by default. While it held a side, enemies hit my head 13 times in 119 shots (10.9%)
	// against 29 in 326 (8.9%) without, in the same sessions; it changes the eye yaw they can see, not the hidden side

	Create_Interface(Pointer_Name(Interface_Freestanding), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Learn), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Anti_Aim_Side_Learn), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Backtrack), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Safe_Point), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Resolver_No_Choke), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Resolver_On_Shot), (char*)"0", nullptr);

	// 1: the regular server is headshot-only. With 2, detection needed 250 body damage in one life every session:
	// 2026-11-16 20:17 fired 108 body-aimed shots in the first 2 minutes before it switched (20:36: 18, 20:42: 10).
	// Set 2 on a server where body damage counts.
	Create_Interface(Pointer_Name(Interface_Headshot_Only), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Alternative), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Minimum_Choked_Commands), (char*)"1", nullptr);

	// Forty-fifth round: 21 -> 14, against rubber-banding. 14 choked plus the sent command is 15, all "new" commands
	// of one packet. Past that Send_Move.hpp puts the rest in the 7 backup slots and fakes dropped packets so the
	// server runs them, and past 21 they are lost: the README already noted that 21-command groups rubber-banded.
	// Boost_Combat_Policy::Choke_Target adds its 0-3 jitter on top of a 12-14 command break, so groups of 15-17
	// still happened at 470-550 u/s with the cap at 21. Set it back to 21 to allow the longer groups again.

	Create_Interface(Pointer_Name(Interface_Maximum_Choked_Commands), (char*)"14", nullptr);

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

	Create_Interface(Pointer_Name(Interface_Break_Lag_Jitter), (char*)"2", nullptr);

	// Lag exploit: 0 off (the speed-derived choke above), 1 every packet group Lag_Exploit_Minimum-21 commands long
	// (random per group), no early send at 64 units. Off by default: not tried in the game yet. At equal speed, breaks
	// with 14+ commands were hit less than intact lag compensation (Break_Lag_Maximum above, 23 shots), and long
	// groups standing still were never measured: compare LAG EXPLOIT on / off in the log.

	Create_Interface(Pointer_Name(Interface_Lag_Exploit), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Lag_Exploit_Minimum), (char*)"14", nullptr);

	Create_Interface(Pointer_Name(Interface_Body_Aim), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Body_Aim_Misses), (char*)"2", nullptr);

	Create_Interface(Pointer_Name(Interface_Body_Aim_Lethal), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Hitscan_Point_Scale), (char*)"0.7", nullptr);

	Create_Interface(Pointer_Name(Interface_Adaptive_Point_Scale), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Resolve_Pitch), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Autowall), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Autowall_Minimum_Damage), (char*)"30", nullptr);

	// v7.6.7: 1 skips the wall shots that almost never work (Autowall_Wall_Shot_Trusted); 0 = v7.6.6
	Create_Interface(Pointer_Name(Interface_Autowall_Strict), (char*)"1", nullptr);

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
    Create_Interface(Pointer_Name(Interface_Prediction_Poses), (char*)"0", nullptr);
	// v7.6.6: led head shots aim at the record-shot head point (Lag_Records_Newest_Head_Offset: the resolver's head box
	// at Aim_Height on his newest record) carried to the predicted feet; 0 = the live model's head center (v7.6.1).
	// Close-position led shots hit the head 0 of 174 times with the live point; record shots on the same players ~10%.
	Create_Interface(Pointer_Name(Interface_Extrapolate_Record_Head), (char*)"1", nullptr);
	// v7.6.8: no led shot while the server clock is this many ms ahead of the latency estimate (0 = off, v7.6.7).
	// Led head shots at +40 ms or more: 2 of 467 in all logs, under that 46 of 1,809.
	Create_Interface(Pointer_Name(Interface_Extrapolate_Clock_Gap), (char*)"40", nullptr);
	// v7.6.9: seconds a living enemy's simulation time must stand still before he is shot where I see him (AirStuck:
	// the server doesn't run his commands). 0 = off (v7.6.8: such a player was never a valid target).
	Create_Interface(Pointer_Name(Interface_Shoot_Frozen), (char*)"0.4", nullptr);

	Create_Interface(Pointer_Name(Interface_Extrapolate_Minimum_Hit), (char*)"0.04", nullptr);

	// Forty-fourth round, Extrapolate_Mode 2: 1 = hold a shot at a lag-comp breaker for his next update when his groups
	// are long enough that a shot fired the moment it arrives still finds him on that spot (Boost_Combat_Policy::
	// Sync_Hold: half or more likely, twice the chance of now, at most his mean group + 5 ticks and 0.35 s). 0 = off.

	Create_Interface(Pointer_Name(Interface_Extrapolate_Sync), (char*)"1", nullptr);
	// Shared optional-wait budget across single-phase, mixture and synchronization holds.
	Create_Interface(Pointer_Name(Interface_Extrapolate_Wait_Ticks), (char*)"0", nullptr);

	// Headshot-only: no led head shot past this many units (0 = no limit). Whole log to 2026-11-16 21:19: led head
	// shots hit the head 19 of 1279 under 1000 units and 1 of 368 beyond (record shots beyond 1000: 45 of 269), so
	// the far ones only emptied the magazine before a closer fight.
	Create_Interface(Pointer_Name(Interface_Extrapolate_Maximum_Distance), (char*)"1000", nullptr);

	Create_Interface(Pointer_Name(Interface_Cover_Lag), (char*)"1", nullptr);

	// v7.6.19: 1 sends the command after a shot on its own, as every build up to v7.6.18 did (the aimbot leaves
	// Send_Packet at 2 and Fakelag_Decide sent the next command too). That puts the anti-aim angles on the server at
	// once, but the 1-command packet leaves lag compensation intact: on 26 Nov 213 of 220 zero-choke packets enemies
	// shot at were these, and intact packets took 8% head hits against 1.3% broken. 0 starts a normal packet group.
	Create_Interface(Pointer_Name(Interface_Send_After_Shot), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Aim_Intersection), (char*)"0", nullptr);

	Create_Interface(Pointer_Name(Interface_Aim_Height), (char*)"0.9", nullptr);

	Create_Interface(Pointer_Name(Interface_Angle_X), (char*)"180", nullptr);

	Create_Interface(Pointer_Name(Interface_Anti_Aim_Roll), (char*)"0", nullptr);
    Create_Interface(Pointer_Name(Interface_Animation_Desync), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_Record_Budget_Ms), (char*)"1.5", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Pattern), (char*)"11", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Standing), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Moving), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Ducking), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Air), (char*)"-1", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Range), (char*)"25", nullptr);
	Create_Interface(Pointer_Name(Interface_Yaw_Spin_Step), (char*)"35", nullptr);
	Create_Interface(Pointer_Name(Interface_Desync_Pattern), (char*)"3", nullptr);
	Create_Interface(Pointer_Name(Interface_Desync_Minimum), (char*)"45", nullptr);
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


	Create_Interface(Pointer_Name(Interface_First_Choked_Angle_Y), (char*)"180", nullptr);

	Create_Interface(Pointer_Name(Interface_Second_Choked_Angle_Y), (char*)"180", nullptr);

	Create_Interface(Pointer_Name(Interface_Angle_Y), (char*)"180", nullptr);

	Create_Interface(Pointer_Name(Interface_ESP), (char*)"1", nullptr);
    Create_Interface(Pointer_Name(Interface_ESP_Weapon),(char*)"1",nullptr);
    Create_Interface(Pointer_Name(Interface_ESP_Offscreen),(char*)"1",nullptr);
    Create_Interface(Pointer_Name(Interface_ESP_Last_Seen),(char*)"8",nullptr);
    Create_Interface(Pointer_Name(Interface_AA_Exposure_Guard),(char*)"1",nullptr);

	Create_Interface(Pointer_Name(Interface_Hud), (char*)"1", nullptr);

	Create_Interface(Pointer_Name(Interface_Player_Chams), (char*)"1", (void*)Precache_Apply_All);

	// Opaque by default: under 1 every world surface goes through the engine's translucent pass (sorted, no depth
	// write, the whole map overdrawn), a frame-rate cost the cheat's own timers never see. Visual only: ESP and
	// Player_Chams still show enemies through walls. Set it below 1 for see-through walls.

	Create_Interface(Pointer_Name(Interface_Wall_Alpha), (char*)"1", (void*)Precache_Apply_All);

	Create_Interface(Pointer_Name(Interface_Wall_Tint), (char*)"0.75 0.75 0.75", (void*)Precache_Apply_All);

	Create_Interface(Pointer_Name(Interface_Hit_Marker), (char*)"2", nullptr);

	Create_Interface(Pointer_Name(Interface_Hit_Marker_Time), (char*)"1.5", nullptr);

	Statistics_Log("COMPITATOR v7.6.35 -> precision single-shot firing | guarded arrival boundary hypotheses | safe AA diversity | full-window Auto correction guard | mandatory forecast head-first geometry | pressure-aware low-speed packet groups | weapon/distant/offscreen/last-seen ESP | auto combat clock rejection guard | learned packet-arrival shift | combat shift ladder and movement strikes | phase-split aimbot scan | uncached world traces | command-hook frame budget | preparation through the fire margin | observed shot conversion | pitch/yaw-scoped wall yield | body-health AA cost | moving-view preparation | slow-cycle forecast gate | learned AA profile retained on flat risk | ballistic-only AA feedback | client-only HvH | joint profile/side selection | overlapping-ray and historical-head estimates | planned-command forecasts | empirical defensive risk | observed-hit diagnostics | evidence-weighted resolver | shared frame budget and native bone reuse | compact status cards | animation guide %d | record budget %.2f ms | send after shot %d | break-lag jitter %d | compiled %s %s", Interface_Animation_Desync.Integer, Interface_Record_Budget_Ms.Floating_Point, Interface_Send_After_Shot.Integer, Interface_Break_Lag_Jitter.Integer, __DATE__, __TIME__);
    Statistics_Log("V7 DEFAULTS -> shift mode %d maximum %d (local validation plus idle trials required; server effects unconfirmed) | spread minimum %.2f (private RNG verification required) | grounded stop %d scope %d peek key %d | jitter adaptation %d | session %u",
        Interface_V7_Shift_Mode.Integer, Interface_V7_Shift_Maximum.Integer, Interface_V7_Spread_Minimum.Floating_Point,
        Interface_V7_Auto_Stop.Integer, Interface_V7_Auto_Scope.Integer, Interface_V7_Auto_Peek_Key.Integer,
        Interface_V7_Network_Auto.Integer, V7_Session);
    Statistics_Log("AIM POLICY -> head-only %d | lethal body fallback active %d | optional wait %d ticks | hide shot %d | offline resolver %d",
        Headshot_Only_Active(), Interface_Body_Aim_Lethal.Integer && !Headshot_Only_Active(), Interface_Extrapolate_Wait_Ticks.Integer,
        Interface_Hide_Shot.Integer, Interface_Resolver_Offline_Mode.Integer);
    Statistics_Log("ADAPTIVE POLICY -> pose prediction %d (6 timing hypotheses, 3 proposed yaw centers) | yaw pattern %d (9 shuffled, 10 yaw families, 11 joint defense) | yaw states 0 steady 1 alternating 2 sweeping 3 irregular | modeled scores require live validation",
        Interface_Prediction_Poses.Integer, Interface_Yaw_Pattern.Integer);
    Statistics_Log("SIDE POLICY -> learn %d in random pose mode | minimum 3 weighted outcomes per side | positive-side prior bounded 25-75%%; joint defense may override | partial/firing packets excluded from side evidence | timestamps estimated",
        Interface_Anti_Aim_Side_Learn.Integer);

    Statistics_Log("UTILITY KEYS -> V/P handlers registered; bindings deferred to the game thread; individual actions report native state");

}
