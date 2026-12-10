#include "../prediction/Motion_Window.hpp"
#include "../prediction/Recent_Curve.hpp"
#include "../prediction/Heading_Filter.hpp"
#include "../aim/Combat_Angles.hpp"
#include "../aim/Resolver_Animstate.hpp"
#include <algorithm>
#include <cmath>
#include "../prediction/Prediction_Calibration.hpp"
#include "../prediction/Forecast_Selection.hpp"

inline void Resolver_Observe_Yaw(float yaw, bool first, float& previous, float& delta, int& state, int& observations)
{
    if (!Combat_Angle_Finite(yaw)) return;
    float next = observations && !first ? std::remainder(yaw - previous, 360.f) : 0.f;
    state = 0;
    if (!first && observations >= 2 && std::fabs(next) >= 15.f)
    {
        bool opposite = next * delta < 0.f;
        bool similar = std::fabs(std::fabs(next) - std::fabs(delta)) <= 20.f;
        state = opposite && similar ? 1 : next * delta > 0.f && similar ? 2 : 3;
    }
    previous = yaw;
    delta = next;
    observations = first ? 1 : (std::min)(observations + 1, 1000);
}

struct Global_Variables_Structure
{
	float Real_Time;

	__int32 Frame_Count;

	float Absolute_Frame_Time;

	float Time;

	float Frame_Time;

	__int32 Maximum_Clients;

	__int32 Tick_Number;

	float Interval_Per_Tick;
};

struct Player_Data_Structure
{
	__int32 Priority;

	__int8 Simulated;

	__int32 Memory_Tolerance;
    __int32 Memorized_Context;
    int Memorized_Yaw_State;

	__int32 Tolerance;

	__int32 Shots_Fired;

	float Memorized_Y;

	__int32 Head_Misses;

	// Spawn assumes 100 for display/scoring; lethal chest requires player_hurt-confirmed health.

	__int32 Health;
	__int8 Health_Known;

	// Armor left, from player_hurt; unknown after spawn (then 100 is assumed)

	__int32 Armor;

	__int8 Armor_Known;

	// Helmet: learned from a head hit (armor went down = helmet); unknown after spawn (then a helmet is assumed)

	__int8 Helmet;

	__int8 Helmet_Known;

	// Eye pitch as received from the server (before Resolve_Pitch), and whether Resolve_Pitch replaced it

	float Network_Pitch;

	__int8 Pitch_Resolved;

	// Pitch arms (Update_Animation.hpp, forty-second round): per network pitch value he uses (4 kept, the least
	// recently seen is replaced), which server pitch is tried (0 as received or Resolve_Pitch's 90, 1 up -90,
	// 2 down +90) and the head and chest/stomach hits on it; what was written into his eye pitch last (Pitch_Written 1)

	float Pitch_Slot_Key[4];

	__int32 Pitch_Slot_Arm[4];

	float Pitch_Slot_Heads[4];

	float Pitch_Slot_Bodies[4];

	__int32 Pitch_Slot_Seen[4];

	__int32 Pitch_Slot_Clock;

	float Pitch_Applied;

	__int8 Pitch_Written;

	// His last simulation update (Post_Data_Update): commands he choked before it, and how far he moved since the
	// previous one (over 64 units the server can't lag-compensate him: teleport condition)

	__int32 Choked_Ticks;

	float Update_Distance;

	// Resolver context captured from the accepted update: 0 standing, 1 moving on ground, 2 airborne.

	__int32 Movement_Context;
    float Observed_Yaw;
    float Previous_Yaw_Delta;
    int Yaw_State;
    int Yaw_Observations;
	bool Prediction_Ducked;
    float Yaw_Flip_Average;
    __int32 Yaw_Flip_Streak;
    __int8 Cold_Wall_Side;
    float Cold_Wall_Time;
    float Cold_Wall_Left[2];
    Resolver_Anim_Tracker Anim_Tracker;
    float Anim_Prior[8];

	// The two fields above hold a real update (0 until the first one after connecting)

	__int8 Updated;

	// Extrapolate: his average velocity over that update, and when it arrived (Real_Time)

	float Update_Velocity[3];

	Motion_Window Prediction_Motion_Window;
	Motion_Arc Prediction_Motion_Arc;
    Recent_Curve Prediction_Recent_Curve;

	Heading_Filter Movement_Heading;

	float Prediction_Turn_Rate;

	// Completed prediction checks learn a small, per-opponent correction to the
	// distance led along movement. It stays inactive until feedback is stable.

	Prediction_Calibration Prediction_Lead_Calibration;
    Forecast_Selector Forecast_Selection;

	// Two consecutive accepted update velocities.  Extrapolation is permitted
	// only while their horizontal directions agree; a hard bhop turn is not a
	// straight-line prediction problem.
	float Previous_Update_Velocity[3];

	float Velocity_Similarity;

	__int32 Velocity_Samples;

	float Update_Real_Time;

	// The last update accepted by Post_Data_Update: his position and simulation time then (the record the aimbot asks
	// the server for), and when his position last changed (Real_Time)

	float Update_Origin[3];

	float Update_Simulation_Time;

	float Move_Real_Time;

	// Lag compensation breaks (Post_Data_Update): when an update last moved him over 64 units (Real_Time) and how many
	// ticks that cycle took; and whether his last update is unusable as a record: it broke lag compensation itself, or
	// he is expected to break it before my shot arrives (see there)

	float Break_Real_Time;

	__int32 Break_Ticks;

	__int8 Will_Break;

	// Body_Aim 3: my registered shots at his records (not extrapolated), head-aim and body-aim apart, and the health they
	// took (capped at what he had left, so a 140 damage headshot on 40 hp counts 40). Halved now and then, see
	// Statistics_Finalize_Shot.

	float Aim_Head_Shots;

	float Aim_Head_Damage;

	float Aim_Body_Shots;

	float Aim_Body_Damage;

	// Headshot_Only 2: body damage (dmg_health of non-head hits) he took since he spawned. Past what anyone can survive,
	// the server doesn't let body damage kill (see Event_Processor.hpp).

	__int32 Body_Damage_Life;

	// Lag records (Lag_Records.hpp): an update accepted since the last stored record moved him over 64 units (the
	// server can't go back past it); when his last weapon_fire arrived (Real_Time); and how many records in a row he
	// came with no choked commands while moving (his feet then follow his eyes: Resolver_No_Choke)

	__int8 Record_Break_Pending;

	float Fire_Real_Time;

	__int32 No_Choke_Streak;

	// Twenty-third round, prediction (Post_Data_Update, Extrapolate in Copy_Command):
	// - his packet cycle: mean and mean absolute deviation (ticks) of his updates that choked 2 or more, for when the
	//   server will next move him (Boost_Combat_Policy::Packet_Phase)
	// - his longest cycle within the last 2 s and when it was seen: how far one of his packets can carry him (Will_Break)
	// - the time the last update covered (seconds), and the turn of his velocity between his last updates (rad/s, the
	//   newest and the one before), for leading a strafer along his arc

	float Cycle_Mean_Ticks;

	float Cycle_Deviation_Ticks;

	__int32 Cycle_Samples;

	// His last 32 packet group lengths in ticks, every length (forty-third round, Extrapolate_Mode 2: the 1-2 tick
	// packets between his long groups are part of his rhythm), and how many were written (ring buffer)

	unsigned __int8 Cycle_History[32];

	__int32 Cycle_History_Count;

	__int32 Cycle_Maximum_Ticks;

	float Cycle_Maximum_Real_Time;

	float Update_Cycle_Time;

	float Turn_Rate;

	float Previous_Turn_Rate;

	// r7.1 TARGET STUCK (Copy_Command.hpp): updates Post_Data_Update skipped because his simulation time hadn't changed,
	// and how many of those still moved him; since when he could be shot neither at a record nor by extrapolation
	// (0 = he can), and when that may be logged next. In the r7 log MR.P.U.T.I.N (#1) was in that state for 1.5 min
	// (rejection mask 9 on every scan) while he shot at me 183 times.

	__int32 Same_Time_Updates;

	__int32 Same_Time_Moves;

	// r12.3 (Sim_Stall, Post_Data_Update.hpp): his simulation time is frozen while he moves. The client decodes a
	// simulation time that is more than ~1 s behind the server as the bare 100-tick network base (a whole second: the
	// TARGET STUCK lines' 477.000, 14387.000), so it never changes between bases. That old a time is past sv_maxunlag, so
	// the server keeps only his current position for lag compensation: his records can't be shot, and Extrapolate leads
	// his latest snapshot. Stall_Last_Origin is his origin in the previous snapshot; Stall_Score counts snapshots that
	// moved him without a new simulation time (reset after 1 s without one).

	float Stall_Last_Origin[3];

	__int32 Stall_Score;

	float Stall_Last_Move_Real;

	__int8 Sim_Stalled;

	// His own (networked) simulation time in the previous snapshot: a sane step from it ends the stall

	float Stall_Own_Simulation_Time;

	float Stuck_Since;

	float Stuck_Log_Time;

	// Visuals state (Visuals.hpp, Event_Processor.hpp): updated on spawn/death so dormant ESP hides players killed
	// out of PVS and clears stale round positions immediately on respawn.

	__int8 Dead;

	unsigned __int32 Visuals_Epoch;
};

Player_Data_Structure Players_Data[65];

void Get_Priorities()
{
	__int32 Player_Number = 1;

	Traverse_Entity_List_Label:
	{
		using Get_Name_Type = void(__thiscall*)(void* Engine, __int32 Number, char* Name);

		char Name[132];

		Get_Name_Type(537018208)((void*)540435380, Player_Number, Name);

		if (Name[0] != 0)
		{
			wprintf(L"[ ? ] \"%hs\" %i %i\n", Name, Player_Number, Players_Data[Player_Number].Priority);
		}

		if (Player_Number < (*(Global_Variables_Structure**)607726732)->Maximum_Clients)
		{
			Player_Number += 1;

			goto Traverse_Entity_List_Label;
		}
	}
}

void Set_Priority(Interface_Structure* Interface)
{
	__int32 Player_Number = atoi(Interface->String);

	// "Set_Priority <index 1-64> <priority -127..127>": anything else used to write outside Players_Data or crash on atoi(nullptr)

	char* Priority = __builtin_strchr(Interface->String, ' ');

	if (Priority != nullptr)
	{
		if (Player_Number > 0)
		{
			if (Player_Number < 65)
			{
				Players_Data[Player_Number].Priority = std::clamp(atoi(Priority), -127, 127);

				return;
			}
		}
	}

	_putws(L"[ - ] Set_Priority <index 1-64> <priority -127..127>");
}
