#include "Forecast_Runtime.hpp"
#include "Sim_Stall.hpp"
float Strafe_Get_Air_Accelerate();
extern __int8 Strafe_Air_Accelerate_Read;
inline Forecast_Identity Forecast_Current_Identity(int target)
{
    const float interval=(*(Global_Variables_Structure**)607726732)->Interval_Per_Tick;
    return {V7_Session,V7_Model_Epoch[target],Bruteforce_Angles_Revision,
        Combat_Current_Timing.Server_Clock ? 1u:0u,
        Prediction_Time_Finite(interval) && interval>0.f && interval<=.1f ? static_cast<unsigned>(interval*1000000.f+.5f):0u,
        static_cast<unsigned>(std::clamp(Interface_Prediction_Model_Mode.Integer,0,2))
            | (Interface_Extrapolate_Recent_Curve.Integer==1 ? 4u:0u)};
}

// Prediction check: where a target really was when my predicted shot ran on the server. At the shot (Copy_Command.hpp)
// the predicted feet, the number of his packets the prediction counted and the server time of my command (my tickbase)
// are kept; his packets are then followed until one is newer than that time. The last one before it is where the server
// had him, so the log tells a wrong packet count (timing) from a wrong spot with the right count (path).

struct Prediction_Check_Structure
{
    Forecast_Identity Identity;
    float Interval;
    unsigned Input;
	__int8 Active;

	float Fire_Real_Time;

	float Shot_Server_Time;

	float Base_Simulation_Time;

	float Last_Simulation_Time;

	float Last_Origin[3];

	float Predicted[3];

	float Direction[2];

	float Speed;
	float Applied_Correction;

	float Cycle;

	__int32 Predicted_Packets;

	__int32 Packets;

	// My bullet (eye and unit direction) and the head height above his feet it was aimed at

	float Eye[3];

	float Ray[3];

	float Aimed_Height;

	// r7: FL_DUCKING on the update the head point was built from, and on the last update before the shot ran. A ducked
	// player's head is about 18 units lower; the r6 log couldn't tell whether chest hits on bhoppers came from that.

	bool Aim_Ducked;

	bool Last_Ducked;

	// r10: the serial of the shot this check follows (Statistics.hpp), for Pitch_Close_Pass

	__int32 Serial;

	// r12.9.19: aimed by the rhythm lead (Boost_Combat_Policy::Rhythm_Lead_Ticks), graded on its own

	bool Rhythm;

	// r12.9.22: graded on my clock (Sim_Stall_Check_Uses_Real_Time): the packets that reached me by Shot_Real_Time count,
	// Last_Real_Update is the real time of the last of them

	bool Real_Domain;

	float Shot_Real_Time;

	float Last_Real_Update;
};

constexpr __int32 Prediction_Check_Slots = 8;

Prediction_Check_Structure Prediction_Checks[65][Prediction_Check_Slots];

// r10 (Pitch_Close_Pass): what a finished check said about its shot, and a hit result that came before it. The
// result of a shot (Statistics_Finalize_Shot) and the end of its check (the target's next packet) can come in
// either order; whichever comes second feeds the pitch arm, once.

struct Close_Pass_Structure
{
    Forecast_Identity Identity;
	__int32 Serial;

	// -1 not finished, 0 the bullet missed his real spot or passed at another height, 1 a close pass

	__int8 Verdict;

	__int8 Pending;

	__int32 Hitgroup;

	float Network_Pitch;

	float Used_Pitch;

	float Bullet_Miss;

	float Bullet_Height;

	float Aimed_Height;
};

Close_Pass_Structure Close_Passes[65][Prediction_Check_Slots];

void Pitch_Arm_Learn(__int32 Target, float Network_Pitch, float Used_Pitch, __int32 Hitgroup);

// Defined with the snapshot clock below
extern __int8 Snapshot_Clock_Valid;

void Close_Pass_Apply(__int32 Target, Close_Pass_Structure* Pass)
{
    if (!Pass->Identity.Matches(Forecast_Current_Identity(Target)))
    { Pass->Pending=0; Pass->Serial=0; return; }
	const char* Group = Pass->Hitgroup == 2 ? "chest" : "stomach";

	Statistics_Log("PITCH EVIDENCE -> #%d | close pass (bullet %.0f units from his real spot, %.0f up, aimed at %.0f) | %s hit | counted for pitch %.0f (network %.2f)",
		Target, Pass->Bullet_Miss, Pass->Bullet_Height, Pass->Aimed_Height, Group, Pass->Used_Pitch, Pass->Network_Pitch);

	Pitch_Arm_Learn(Target, Pass->Network_Pitch, Pass->Used_Pitch, Pass->Hitgroup);

	Pass->Pending = 0;
}

// A head-aimed extrapolated chest/stomach hit on Target (Statistics.hpp), not through a wall

void Close_Pass_On_Result(__int32 Target, __int32 Serial, float Network_Pitch, float Used_Pitch, __int32 Hitgroup)
{
	if (Interface_Pitch_Close_Pass.Integer != 1 || Target <= 0 || Target >= 65 || (Hitgroup != 2 && Hitgroup != 3) || Serial == 0)
	{
		return;
	}

	for (__int32 Slot = 0; Slot != Prediction_Check_Slots; ++Slot)
	{
		Close_Pass_Structure* Pass = &Close_Passes[Target][Slot];

		if (Pass->Serial != Serial || !Pass->Identity.Matches(Forecast_Current_Identity(Target)))
		{
			continue;
		}

		Pass->Hitgroup = Hitgroup;

		Pass->Network_Pitch = Network_Pitch;

		Pass->Used_Pitch = Used_Pitch;

		if (Pass->Verdict == 1)
		{
			Close_Pass_Apply(Target, Pass);

			Pass->Serial = 0;
		}
		else if (Pass->Verdict == -1)
		{
			Pass->Pending = 1;
		}
		return;
	}
}

void Prediction_Check_Reset(int Number)
{
	if (Number > 0 && Number < 65)
	{
		for (__int32 Slot = 0; Slot != Prediction_Check_Slots; ++Slot)
		{
			Prediction_Checks[Number][Slot].Active = 0;

			Close_Passes[Number][Slot] = {};
		}
	}
}

__int32 Prediction_Check_Count;

__int32 Prediction_Check_Packets_Right;

__int32 Prediction_Check_Rhythm_Count;

__int32 Prediction_Check_Rhythm_Right;

double Prediction_Check_Error_Sum;

void Prediction_Check_Add(__int32 Target, float Base_Simulation_Time, const float* Base_Origin, const float* Predicted, const float* Velocity, __int32 Predicted_Packets, float Cycle, float Shot_Server_Time, float Real_Time, const float* Eye, const float* Direction, float Aimed_Height, float Applied_Correction, __int32 Serial, bool Rhythm = false)
{
	if (Target <= 0 || Target >= 65)
	{
		return;
	}

	__int32 Chosen = -1;
	float Oldest_Time = 1e30f;
	for (__int32 Slot = 0; Slot != Prediction_Check_Slots; ++Slot)
	{
		if (Prediction_Checks[Target][Slot].Active == 0 || Real_Time - Prediction_Checks[Target][Slot].Fire_Real_Time >= 1.5f || Real_Time < Prediction_Checks[Target][Slot].Fire_Real_Time)
		{
			Chosen = Slot;
			break;
		}
		if (Prediction_Checks[Target][Slot].Fire_Real_Time < Oldest_Time)
		{
			Oldest_Time = Prediction_Checks[Target][Slot].Fire_Real_Time;
			Chosen = Slot;
		}
	}

	Prediction_Check_Structure* Check = &Prediction_Checks[Target][Chosen];
    Check->Identity=Forecast_Current_Identity(Target);
    Check->Interval=Combat_Current_Timing.Interval;
    Check->Input=static_cast<unsigned>(V7_Command.Input);

	float Speed = __builtin_hypotf(Velocity[0], Velocity[1]);

	Check->Active = 1;

	Check->Serial = Serial;

	Close_Passes[Target][Chosen] = {};
    Close_Passes[Target][Chosen].Identity=Check->Identity;

	Close_Passes[Target][Chosen].Serial = Serial;

	Close_Passes[Target][Chosen].Verdict = -1;

	Check->Fire_Real_Time = Real_Time;

	Check->Shot_Server_Time = Shot_Server_Time;

	Check->Base_Simulation_Time = Base_Simulation_Time;

	Check->Last_Simulation_Time = Base_Simulation_Time;

	Byte_Manager::Copy_Bytes(1, Check->Last_Origin, sizeof(Check->Last_Origin), (void*)Base_Origin);

	Byte_Manager::Copy_Bytes(1, Check->Predicted, sizeof(Check->Predicted), (void*)Predicted);

	Check->Direction[0] = Speed > 1.f ? Velocity[0] / Speed : 1.f;

	Check->Direction[1] = Speed > 1.f ? Velocity[1] / Speed : 0.f;

	Check->Speed = Speed;
	Check->Applied_Correction = Applied_Correction;

	Check->Cycle = Cycle;

	Check->Predicted_Packets = Predicted_Packets;

	Check->Rhythm = Rhythm;

	Check->Packets = 0;

	// r12.9.22: a stalled enemy timed with my own clock has no server time to grade against. His update times are
	// my clock's ticks since his last update, so they drift from my tickbase (6-9 Dec: 1,576 checks, "my shot ran" a
	// mean 1,468 ms before his last packet, 74% of them negative, count right 1%, along his motion -141 units). Grade
	// by arrival instead: the packets that reached me by the time my shot's answer would (my round trip, as the
	// aimbot's latency estimate for him). Such a check feeds neither the lead calibration nor the pitch arm.

	Check->Real_Domain = Sim_Stall_Check_Uses_Real_Time(Players_Data[Target].Sim_Stalled == 1, Interface_Sim_Stall.Integer == 1, Snapshot_Clock_Valid == 1);

	Check->Shot_Real_Time = Real_Time + Combat_Current_Timing.Effective_RTT() + static_cast<float>(Combat_Current_Timing.Planned_Delay_Ticks) * Check->Interval;

	Check->Last_Real_Update = Players_Data[Target].Update_Real_Time;

	float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

	for (__int32 Axis = 0; Axis != 3; Axis += 1)
	{
		Check->Eye[Axis] = Eye[Axis];

		Check->Ray[Axis] = Length > 0.f ? Direction[Axis] / Length : 0.f;
	}

	Check->Aimed_Height = Aimed_Height;

	Check->Aim_Ducked = Players_Data[Target].Prediction_Ducked;

	Check->Last_Ducked = Check->Aim_Ducked;
}

// Each accepted update of a player (below): a packet newer than the shot's server time ends the check

void Prediction_Check_On_Update(__int32 Number, float Simulation_Time, const float* Origin, __int8 Moved, float Real_Time)
{
	if (Number <= 0 || Number >= 65)
	{
		return;
	}

	for (__int32 Slot = 0; Slot != Prediction_Check_Slots; ++Slot)
	{
		Prediction_Check_Structure* Check = &Prediction_Checks[Number][Slot];

		if (Check->Active == 0)
		{
			continue;
		}

        if (!Check->Identity.Matches(Forecast_Current_Identity(Number))
            || !Prediction_Time_Finite(Check->Interval) || Check->Interval<=0.f)
        { Check->Active=0; Close_Passes[Number][Slot]={}; continue; }

		if (Real_Time - Check->Fire_Real_Time > 1.5f || Real_Time < Check->Fire_Real_Time)
		{
			Check->Active = 0;

			continue;
		}

		if (Check->Real_Domain)
		{
			if (Sim_Stall_Check_Counts_By_Arrival(Real_Time, Check->Shot_Real_Time))
			{
				Check->Packets += 1;

				Byte_Manager::Copy_Bytes(1, Check->Last_Origin, sizeof(Check->Last_Origin), (void*)Origin);

				Check->Last_Real_Update = Real_Time;

				Check->Last_Ducked = Players_Data[Number].Prediction_Ducked;

				continue;
			}
		}
		else if (Simulation_Time <= Check->Last_Simulation_Time)
		{
			continue;
		}
		else if (Simulation_Time <= Check->Shot_Server_Time + 0.0005f)
		{
			// The renewal model counts accepted updates, including a packet which
			// leaves him stationary. Grade the same quantity that it predicts.
			Check->Packets += 1;

			Check->Last_Simulation_Time = Simulation_Time;

			Byte_Manager::Copy_Bytes(1, Check->Last_Origin, sizeof(Check->Last_Origin), (void*)Origin);

			Check->Last_Ducked = Players_Data[Number].Prediction_Ducked;

			continue;
		}

		Check->Active = 0;

		float Error[3] = { Check->Last_Origin[0] - Check->Predicted[0], Check->Last_Origin[1] - Check->Predicted[1], Check->Last_Origin[2] - Check->Predicted[2] };

		float Along = Error[0] * Check->Direction[0] + Error[1] * Check->Direction[1];

		float Side = Error[1] * Check->Direction[0] - Error[0] * Check->Direction[1];

		float Size = __builtin_sqrtf(Error[0] * Error[0] + Error[1] * Error[1] + Error[2] * Error[2]);

		Prediction_Check_Count += 1;

		Prediction_Check_Packets_Right += Check->Packets == Check->Predicted_Packets;

		Prediction_Check_Rhythm_Count += Check->Rhythm;

		Prediction_Check_Rhythm_Right += Check->Rhythm && Check->Packets == Check->Predicted_Packets;

		Prediction_Check_Error_Sum += Size;



		// Learn timing bias along the motion path whenever packet count matched (both distribution and rhythm).
		if (Check->Real_Domain == 0 && Check->Packets == Check->Predicted_Packets && Check->Predicted_Packets > 0 && Check->Predicted_Packets <= 12)
		{
			Players_Data[Number].Prediction_Lead_Calibration.Observe(Along, Side, Check->Speed,
                Check->Interval, Check->Applied_Correction);
			Prediction_Global_Lead_Calibration().Observe(Along, Side, Check->Speed, Check->Interval, Check->Applied_Correction);
		}

		// Where my bullet passed his real spot: the point of the ray closest (across) to the vertical line through his real
		// feet, how far from that line and how high above his feet, next to the head height it was aimed at.

		float Horizontal = Check->Ray[0] * Check->Ray[0] + Check->Ray[1] * Check->Ray[1];

		float Along_Ray = Horizontal > 0.0001f ? ((Check->Last_Origin[0] - Check->Eye[0]) * Check->Ray[0] + (Check->Last_Origin[1] - Check->Eye[1]) * Check->Ray[1]) / Horizontal : 0.f;

		float Passed[3] = { Check->Eye[0] + Check->Ray[0] * Along_Ray, Check->Eye[1] + Check->Ray[1] * Along_Ray, Check->Eye[2] + Check->Ray[2] * Along_Ray };

		float Bullet_Miss = __builtin_hypotf(Passed[0] - Check->Last_Origin[0], Passed[1] - Check->Last_Origin[1]);

		float Bullet_Height = Passed[2] - Check->Last_Origin[2];

		// r10: the verdict on this shot for Pitch_Close_Pass; a hit that came first is counted now

		Close_Pass_Structure* Pass = &Close_Passes[Number][Slot];

		if (Pass->Serial == Check->Serial && Pass->Serial != 0 && Pass->Verdict == -1)
		{
			Pass->Bullet_Miss = Bullet_Miss;

			Pass->Bullet_Height = Bullet_Height;

			Pass->Aimed_Height = Check->Aimed_Height;

			// A check graded by arrival (Real_Domain) knows his spot only to within a packet or two: no close pass

			Pass->Verdict = Check->Real_Domain == 0 && Boost_Combat_Policy::Close_Pass_Geometry(Bullet_Miss, Bullet_Height, Check->Aimed_Height) ? 1 : 0;

			if (Pass->Pending == 1 && Pass->Verdict == 1 && Interface_Pitch_Close_Pass.Integer == 1)
			{
				Close_Pass_Apply(Number, Pass);

				Pass->Serial = 0;
			}
		}

		Statistics_Log("PREDICT CHECK -> #%d | his packets before my shot ran: predicted %d, real %d | his feet were %.0f units off (along his motion %+.0f, sideways %+.0f, up %+.0f) | my shot ran %.0f ms after his last packet before it, %.0f ms before the next | bullet passed %.0f units from his real spot, %.0f above his feet (aimed at %.0f) | ducked at aim %d, when it ran %d | lead calibration %+.2f ticks (%d samples, error %.2f) | so far %d checks, packet count right %d, mean error %.0f | aim %s, rhythm packet count right %d of %d%s",
			Number, Check->Predicted_Packets, Check->Packets, Size, Along, Side, Error[2], Check->Real_Domain ? (Check->Shot_Real_Time - Check->Last_Real_Update) * 1000.f : (Check->Shot_Server_Time - Check->Last_Simulation_Time) * 1000.f, Check->Real_Domain ? (Real_Time - Check->Shot_Real_Time) * 1000.f : (Simulation_Time - Check->Shot_Server_Time) * 1000.f, Bullet_Miss, Bullet_Height, Check->Aimed_Height, Check->Aim_Ducked ? 1 : 0, Check->Last_Ducked ? 1 : 0, Players_Data[Number].Prediction_Lead_Calibration.Applied_Ticks(), Players_Data[Number].Prediction_Lead_Calibration.Samples, Players_Data[Number].Prediction_Lead_Calibration.Error_Ticks, Prediction_Check_Count, Prediction_Check_Packets_Right, (float)(Prediction_Check_Error_Sum / Prediction_Check_Count), Check->Rhythm ? "rhythm" : "distribution", Prediction_Check_Rhythm_Right, Prediction_Check_Rhythm_Count, Check->Real_Domain ? " | graded by arrival on my clock (stalled, no snapshot clock): packets that reached me within my round trip, no calibration or pitch evidence" : "");
	}
}

#include "Sim_Stall.hpp"

void* Original_Post_Data_Update_Caller;

void Lag_Records_Reset_Player(int Number);

// r12.3 (Sim_Stall): while the client reads a snapshot, the engine sets curtime to that snapshot's server tick (the same
// clock the 8-bit simulation-time decode uses). That is the time a stalled enemy's networked origin belongs to. It is
// checked, not assumed: for enemies whose simulation time advanced by exactly one tick (no choke), curtime and their
// simulation time should agree. Until 20 such updates agree on average within 2.5 ticks, stalled updates are timed with
// my own clock and the aimbot uses its latency estimate for them (Sim_Stall.hpp).

Snapshot_Clock_Check Snapshot_Clock;

__int8 Snapshot_Clock_Valid;

// r12.9.22: the accepted updates of each stalled enemy timed with my own clock, merged into longer chords for his
// velocity and turn (Sim_Stall.hpp, Stall_Chords)

Stall_Chords Stall_Chord_History[65];

void Snapshot_Clock_Reset()
{
	Snapshot_Clock.Reset();
	Snapshot_Clock_Valid = 0;
}

void Snapshot_Clock_Observe(float Offset, float Interval)
{
	if (Snapshot_Clock.Observe(Offset, Interval))
	{
		Snapshot_Clock_Valid = Snapshot_Clock.Valid ? 1 : 0;

		Statistics_Log("SNAPSHOT CLOCK -> curtime while reading snapshots %s unchoked enemies' simulation time (mean %+.1f ms over %d updates) | stalled enemies are timed with %s",
			Snapshot_Clock.Valid ? "matches" : "does not match", Snapshot_Clock.Offset * 1000.f, Snapshot_Clock.Samples, Snapshot_Clock.Valid ? "the snapshot's server tick" : "my clock and the latency estimate");
	}
}

void __thiscall Redirected_Post_Data_Update(void* Entity, void* Unknown_Parameter)
{
	// This hook gets the networkable (player + 8): index +72 and origin +660 are player +80 and +668. The simulation
	// time is player +104 (what Copy_Command reads), so here it is +96, and the old simulation time +100. The original
	// +104 / +108 read player +112 / +116; since the sixteenth round that value was the tick asked from the server
	// (log 18:25: "first record tick delta 200821", 0 valid records). Found in the "Seg legend GPT" copy.

	// Players_Data has 65 entries (0 unused, 1-64 players): any other index would write past it into other globals
	// and corrupt them silently, so such an update is passed on to the game untouched

	double Hook_Start = Packet_Read_Hook_Start();

	__int32 Entity_Number = *(__int32*)((unsigned __int32)Entity + 72);

	// r7.1 (TARGET STUCK): an update whose simulation time didn't change is skipped below. Normal players only send
	// those without moving; count them, and the ones that moved him anyway, for the stuck-target log line.

	const __int8 Enemy_Update = Entity_Number > 0 && Entity_Number < 65
		&& (unsigned int)Entity != (unsigned int)*(void**)607867332 + 8;
    // Capture networkable values before native animation/resolver processing.
    if (Enemy_Update) Opponent_Capture_Snapshot(Entity_Number, reinterpret_cast<void*>(reinterpret_cast<unsigned>(Entity) - 8u));
    if (Enemy_Update && Interface_Runtime_Diagnostics.Integer != 0)
    {
        Runtime_Diagnostics.Observe_Player(Entity_Number, reinterpret_cast<std::uintptr_t>(Entity), V7_Now_Ms(),
            *reinterpret_cast<float*>(reinterpret_cast<unsigned>(Entity) + 96),
            reinterpret_cast<float*>(reinterpret_cast<unsigned>(Entity) + 660),
            reinterpret_cast<float*>(reinterpret_cast<unsigned>(Entity) + 216),
            *reinterpret_cast<void**>(reinterpret_cast<unsigned>(Entity) + 448) != INVALID_HANDLE_VALUE,
            Players_Data[Entity_Number].Updated == 0);
    }

	const __int8 Simulation_Changed = *(float*)((unsigned __int32)Entity + 96) != *(float*)((unsigned __int32)Entity + 100);

	// r12.3 (Sim_Stall): which updates of a stalled enemy are processed below. A stalled enemy's simulation time only
	// changes when the network base does (once a second), so it says nothing: an update counts when it moved him since
	// the previous snapshot, or when he hasn't moved for 0.3 s (he stands; his last position must stay fresh).

	__int8 Stall_Update = 0;

	if (Enemy_Update == 1 && Interface_Sim_Stall.Integer == 1)
	{
		Player_Data_Structure* Stall_Data = &Players_Data[Entity_Number];

		Global_Variables_Structure* Stall_Globals = *(Global_Variables_Structure**)607726732;

		const float* Stall_Origin = (float*)((unsigned __int32)Entity + 660);

		const float Stall_Delta[3] = { Stall_Origin[0] - Stall_Data->Stall_Last_Origin[0], Stall_Origin[1] - Stall_Data->Stall_Last_Origin[1], Stall_Origin[2] - Stall_Data->Stall_Last_Origin[2] };

		const __int8 Snapshot_Moved = Stall_Delta[0] * Stall_Delta[0] + Stall_Delta[1] * Stall_Delta[1] + Stall_Delta[2] * Stall_Delta[2] > 0.01f;

		const float Stall_Now = Stall_Globals->Real_Time;

		Sim_Stall_Tracker Tracker = { Stall_Data->Stall_Score, Stall_Data->Stall_Last_Move_Real, Stall_Data->Sim_Stalled == 1, Stall_Data->Stall_Own_Simulation_Time };

		const auto Event = Tracker.Observe(*(float*)((unsigned __int32)Entity + 96), Simulation_Changed == 1, Snapshot_Moved == 1, Stall_Now, Stall_Globals->Interval_Per_Tick);

		Stall_Data->Stall_Score = Tracker.Score;

		Stall_Data->Stall_Last_Move_Real = Tracker.Last_Move_Real;

		Stall_Data->Sim_Stalled = Tracker.Stalled ? 1 : 0;

		Stall_Data->Stall_Own_Simulation_Time = Tracker.Own_Simulation_Time;

		if (Event == Sim_Stall_Tracker::Started)
		{
			// His records were built on the frozen time: none of them is where the server will put him

			Lag_Records_Reset_Player(Entity_Number);

			Statistics_Log("SIM STALL -> #%d | his simulation time is frozen at %.3f while he moves (%d snapshots in 1 s; server %.3f) | lag compensation keeps only his current position: no record shots, Extrapolate leads his latest snapshot",
				Entity_Number, *(float*)((unsigned __int32)Entity + 96), Tracker.Score, Stall_Globals->Time);
		}
		else if (Event == Sim_Stall_Tracker::Ended)
		{
			// Start his history again from this update, on his own simulation time

			Stall_Data->Updated = 0;

			Statistics_Log("SIM STALL END -> #%d | his simulation time moves again (%.3f)", Entity_Number, *(float*)((unsigned __int32)Entity + 96));
		}

		if (Stall_Data->Sim_Stalled == 1)
		{
			Stall_Update = Sim_Stall_Take_Update(Snapshot_Moved == 1, Stall_Now, Stall_Data->Move_Real_Time) ? 1 : 0;
			if (!Stall_Update && Snapshot_Moved == 0
				&& (Stall_Now - Stall_Data->Move_Real_Time >= 0.12f || Stall_Now < Stall_Data->Move_Real_Time)
				&& __builtin_hypotf(Stall_Data->Update_Velocity[0], Stall_Data->Update_Velocity[1]) > 20.f)
			{
				Stall_Update = 1;
			}
		}

		Stall_Data->Stall_Last_Origin[0] = Stall_Origin[0];

		Stall_Data->Stall_Last_Origin[1] = Stall_Origin[1];

		Stall_Data->Stall_Last_Origin[2] = Stall_Origin[2];
	}

	if (Enemy_Update == 1 && Simulation_Changed == 0)
	{
		Player_Data_Structure* Same_Data = &Players_Data[Entity_Number];

		const float* Same_Origin = (float*)((unsigned __int32)Entity + 660);

		const float Same_Delta[3] = { Same_Origin[0] - Same_Data->Update_Origin[0], Same_Origin[1] - Same_Data->Update_Origin[1], Same_Origin[2] - Same_Data->Update_Origin[2] };

		Same_Data->Same_Time_Updates += 1;

		Same_Data->Same_Time_Moves += Same_Delta[0] * Same_Delta[0] + Same_Delta[1] * Same_Delta[1] + Same_Delta[2] * Same_Delta[2] > 0.01f;
	}

	// Resolver motion/history is never used for our own player. Local updates
	// are frequent and already have their separate native prediction path.
	if (Enemy_Update == 1 && (Players_Data[Entity_Number].Sim_Stalled == 1 && Interface_Sim_Stall.Integer == 1 ? Stall_Update == 1 : Simulation_Changed == 1))
	{
		Player_Data_Structure* Player_Data = &Players_Data[Entity_Number];

		Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

		float* Origin = (float*)((unsigned __int32)Entity + 660);

		float Simulation_Time = *(float*)((unsigned __int32)Entity + 96);

		// r12.3 (Sim_Stall): a stalled enemy's update is timed with the snapshot's server tick when that clock checked out
		// (Snapshot_Clock_Observe), otherwise with my clock's ticks since his last accepted update.

		const __int8 Stalled_Now = Player_Data->Sim_Stalled == 1 && Interface_Sim_Stall.Integer == 1;

		if (Stalled_Now == 1)
		{
			Simulation_Time = Sim_Stall_Update_Time(Snapshot_Clock_Valid == 1, Global_Variables->Time, Snapshot_Clock.Offset,
				Player_Data->Updated == 1, Player_Data->Update_Simulation_Time, Global_Variables->Real_Time - Player_Data->Update_Real_Time,
				Global_Variables->Interval_Per_Tick, Statistics_Server_Time);
		}

		// Everything is measured against the last update accepted here (Update_Origin, Update_Real_Time), not against the
		// entity's own "previous" fields. Log, fifteenth round: his simulation time also changes on updates that carry no
		// new position while he is choking. Those came out as "moved 0 units, choke 0, fresh record", so a moving, choking
		// enemy looked like a standing one, and 95 shots at such "records" (tick delta 0 and up) hit once.

		__int8 First = Player_Data->Updated == 0;

		float Real_Ticks_Exact = (Global_Variables->Real_Time - Player_Data->Update_Real_Time) / Global_Variables->Interval_Per_Tick;

		if (Real_Ticks_Exact < 0.f || Real_Ticks_Exact > 32.f)
		{
			// Not sent to me for a while (or a new map): nothing to measure against

			First = 1;
		}

		float Delta[3] = { 0.f, 0.f, 0.f };

		if (First == 0)
		{
			Delta[0] = Origin[0] - Player_Data->Update_Origin[0];

			Delta[1] = Origin[1] - Player_Data->Update_Origin[1];

			Delta[2] = Origin[2] - Player_Data->Update_Origin[2];
		}

		float Update_Distance_Squared = Delta[0] * Delta[0] + Delta[1] * Delta[1] + Delta[2] * Delta[2];

		__int8 Moved = Update_Distance_Squared > 0.01f;

		// Ticks since the last accepted update, from his simulation time: the server advances it by exactly the commands
		// it ran for him (choked + 1), whatever my frame rate or the network jitter. Rounds 14 and 16 moved to my own
		// clock because the simulation time "always showed choke 0" and "changed without a new position", but both
		// were read from the wrong field (+104 / +108, fixed in round 18). My clock moves once per frame: several
		// snapshots in one frame (the 11-13 fps sessions) gave Ticks 1 with several ticks of movement, so too high a
		// velocity. The clock is now only the fallback when the simulation time gives nothing sane.

		__int32 Simulation_Ticks = 0;

		if (First == 0)
		{
			Simulation_Ticks = (__int32)((Simulation_Time - Player_Data->Update_Simulation_Time) / Global_Variables->Interval_Per_Tick + 0.5f);

			if (Simulation_Ticks < 1 || Simulation_Ticks > 32)
			{
				Simulation_Ticks = 0;
			}
		}

		if (Stalled_Now == 0 && Simulation_Ticks == 1)
		{
			Snapshot_Clock_Observe(Global_Variables->Time - Simulation_Time, Global_Variables->Interval_Per_Tick);
		}

		// Same position as the last accepted update. With a sane simulation-time step the server really ran his
		// commands and he really stood: accept it. Only on the clock fallback keep the old guard (he moved less than
		// 0.3 s ago: his next position just hasn't arrived).

		__int8 Accept = 1;

		if (First == 0)
		{
			if (Moved == 0)
			{
				if (Simulation_Ticks == 0)
				{
					if (Player_Data->Update_Distance > 0.f)
					{
						if (Global_Variables->Real_Time - Player_Data->Move_Real_Time < 0.3f)
						{
							Accept = 0;
						}
					}
				}
			}
		}

		if (Accept == 1)
		{
			Player_Data->Simulated = 1;

			// Ticks since the last accepted update: the simulation time (above), my clock if it gave nothing sane

			__int32 Clock_Ticks = max(1, (__int32)(Real_Ticks_Exact + 0.5f));

			__int32 Ticks = Simulation_Ticks != 0 ? Simulation_Ticks : Clock_Ticks;

			if (First == 1)
			{
				Ticks = 1;
			}

			Ticks = max(1, Ticks);

			// For the log: how often the clock would have agreed (within a tick) and how often the fallback ran

			if (First == 0)
			{
				static __int32 Choke_Source_Updates;

				static __int32 Choke_Source_Agree;

				static __int32 Choke_Source_Fallback;

				Choke_Source_Updates += 1;

				Choke_Source_Fallback += Simulation_Ticks == 0;

				Choke_Source_Agree += Simulation_Ticks != 0 && __builtin_abs(Simulation_Ticks - Clock_Ticks) <= 1;

				if (Choke_Source_Updates == 2000)
				{
					Statistics_Log("CHOKE SOURCE -> 2000 enemy updates: simulation time used %d, clock fallback %d; the clock agreed within a tick on %d of the simulation-time ones", Choke_Source_Updates - Choke_Source_Fallback, Choke_Source_Fallback, Choke_Source_Agree);

					Choke_Source_Updates = 0;

					Choke_Source_Agree = 0;

					Choke_Source_Fallback = 0;
				}
			}

			Player_Data->Choked_Ticks = Ticks - 1;

			Player_Data->Update_Distance = __builtin_sqrtf(Update_Distance_Squared);

			float Update_Time = Ticks * Global_Variables->Interval_Per_Tick;

			float New_Velocity[3] = { Delta[0] / Update_Time, Delta[1] / Update_Time, Delta[2] / Update_Time };

			// r12.9.22: a stalled enemy timed with my clock gets his velocity and turn from chords of at least 50 ms
			// (Stall_Chords). Single snapshots 26 ms apart carry tick rounding of about 20% of their length.

			Stall_Chords::Result Chord = {};

			bool Chord_Merged = false;

			if (Stalled_Now == 1 && Snapshot_Clock_Valid != 1)
			{
				if (First == 1)
				{
					Stall_Chord_History[Entity_Number].Reset();
				}

				Stall_Chord_History[Entity_Number].Add(Simulation_Time, Origin);

				Chord_Merged = Stall_Chord_History[Entity_Number].Estimate(Chord);

				if (Chord_Merged)
				{
					Update_Time = Chord.Span;

					Byte_Manager::Copy_Bytes(1, New_Velocity, sizeof(New_Velocity), Chord.Velocity);
				}
			}
			else
			{
				Stall_Chord_History[Entity_Number].Reset();
			}

			float Horizontal_Speed = __builtin_hypotf(New_Velocity[0], New_Velocity[1]);

			__int32 Flags = *(__int32*)((unsigned __int32)Entity + 684);
			bool Was_Airborne = Player_Data->Movement_Context == 2;

			Player_Data->Movement_Context = (Flags & 1) == 0 ? 2 : (Horizontal_Speed >= 20.f ? 1 : 0);
			Player_Data->Prediction_Ducked = (Flags & 2) != 0;
            // Entity is the networkable (player + 8), hence eye yaw is +4120 here.
			const float Network_Yaw_Pre = *(float*)((unsigned int)Entity + 4120);
			void* My_Player_Pre = *(void**)607867332;
			float Yaw_To_Me_Pre = Network_Yaw_Pre;
			if (My_Player_Pre != nullptr)
			{
				const float* My_Origin_Pre = (float*)((unsigned __int32)My_Player_Pre + 668);
				Yaw_To_Me_Pre = __builtin_remainderf(Network_Yaw_Pre - __builtin_atan2f(My_Origin_Pre[1] - Origin[1], My_Origin_Pre[0] - Origin[0]) * 57.29578f, 360.f);
			}
            Resolver_Observe_Yaw(Yaw_To_Me_Pre, First != 0,
                Player_Data->Observed_Yaw, Player_Data->Previous_Yaw_Delta,
                Player_Data->Yaw_State, Player_Data->Yaw_Observations);
            if (First == 0 && Player_Data->Yaw_Observations >= 2)
                Resolver_Update_Jitter(Player_Data->Yaw_State, Player_Data->Previous_Yaw_Delta,
                    Player_Data->Yaw_Flip_Streak, Player_Data->Yaw_Flip_Average);
            else if (First != 0)
            { Player_Data->Yaw_Flip_Streak = 0; Player_Data->Yaw_Flip_Average = 0.f; }

			if (First == 1 || Player_Data->Velocity_Samples == 0)
			{
				Byte_Manager::Copy_Bytes(1, Player_Data->Previous_Update_Velocity, sizeof(Player_Data->Previous_Update_Velocity), New_Velocity);
				Player_Data->Velocity_Similarity = 1.f;
				Player_Data->Velocity_Samples = 1;

				Player_Data->Turn_Rate = 0.f;

				Player_Data->Previous_Turn_Rate = 0.f;
			}
			else
			{
				Byte_Manager::Copy_Bytes(1, Player_Data->Previous_Update_Velocity, sizeof(Player_Data->Previous_Update_Velocity), Chord_Merged ? Chord.Previous_Velocity : Player_Data->Update_Velocity);
				Player_Data->Velocity_Similarity = Boost_Combat_Policy::Velocity_Similarity(Player_Data->Previous_Update_Velocity, New_Velocity);
				Player_Data->Velocity_Samples = min(Player_Data->Velocity_Samples + 1, 1000000);

				// Turn of his velocity: the two average velocities belong to the middles of their updates, half of
				// each update apart (twenty-third round, for leading a strafer along his arc)

				Player_Data->Previous_Turn_Rate = Player_Data->Turn_Rate;

				Player_Data->Turn_Rate = Boost_Combat_Policy::Turn_Rate(Player_Data->Previous_Update_Velocity, New_Velocity, ((Chord_Merged ? Chord.Previous_Span : Player_Data->Update_Cycle_Time) + Update_Time) * 0.5f);
			}

			// Reset the displacement window when motion changes sharply. Never blend
			// a stopped or reversed update with the old movement direction.
			float Previous_Speed = __builtin_hypotf(Player_Data->Update_Velocity[0], Player_Data->Update_Velocity[1]);
			if (First == 1 || Simulation_Ticks == 0 || Horizontal_Speed < 100.f ||
				Player_Data->Velocity_Similarity < 0.70f || Was_Airborne != ((Flags & 1) == 0))
				Player_Data->Prediction_Motion_Arc.Reset();
			if (Simulation_Ticks != 0 && Horizontal_Speed >= 100.f)
				Player_Data->Prediction_Motion_Arc.Add(Origin, Simulation_Time);
            if (First || Simulation_Ticks == 0 || Horizontal_Speed < 100.f)
                Player_Data->Prediction_Recent_Curve.Reset();
            if (Simulation_Ticks != 0 && Horizontal_Speed >= 100.f)
                Player_Data->Prediction_Recent_Curve.Add(Origin, Simulation_Time, (Flags & 1) != 0);
			if (First == 1 || Player_Data->Velocity_Samples <= 1 || Simulation_Ticks == 0 ||
				Horizontal_Speed < 20.f || Previous_Speed < 20.f ||
				Player_Data->Velocity_Similarity < 0.95f ||
				Horizontal_Speed < Previous_Speed * 0.5f || Horizontal_Speed > Previous_Speed * 2.f)
			{
				Player_Data->Prediction_Motion_Window.Reset();
			}
			if (Simulation_Ticks != 0)
				Player_Data->Prediction_Motion_Window.Add(Origin, Simulation_Time);

			Player_Data->Prediction_Turn_Rate = Player_Data->Turn_Rate;

			// Velocity headings describe the middle of their accepted simulation interval.
			// Use simulation time so packet arrival jitter does not distort angular speed.
			if (First == 1 || Player_Data->Velocity_Samples <= 1 || Simulation_Ticks == 0 ||
				Horizontal_Speed < 100.f || Previous_Speed < 100.f ||
				Player_Data->Velocity_Similarity < 0.70f)
			{
				Player_Data->Movement_Heading.Reset();
			}
			if (First == 0 && Simulation_Ticks != 0 && Horizontal_Speed >= 100.f)
			{
				float Heading = __builtin_atan2f(New_Velocity[1], New_Velocity[0]) * 57.29578f;
				Player_Data->Movement_Heading.Update(Heading, Simulation_Time - Update_Time * 0.5f);
				float Filtered_Turn = Player_Data->Movement_Heading.Speed / 57.29578f;
				// Require agreement with the two raw turns before extending an arc.
				if (Player_Data->Movement_Heading.Samples >= 3 &&
					Filtered_Turn * Player_Data->Turn_Rate > 0.f &&
					Player_Data->Turn_Rate * Player_Data->Previous_Turn_Rate > 0.f)
				{
					Player_Data->Prediction_Turn_Rate = Filtered_Turn;
				}
			}

			Player_Data->Update_Cycle_Time = Update_Time;

			// Extrapolate_Mode 2: every group length the server's simulation time shows (not the clock fallback)

			if (First == 0 && Simulation_Ticks != 0 && Ticks <= 24)
			{
				// Longer gaps may include loss or clock discontinuities. Do not
				// turn a 25-32 tick observation into a fictitious 24-tick group.
				Player_Data->Cycle_History[Player_Data->Cycle_History_Count % 32] = (unsigned __int8)Ticks;

				// Wrap by a multiple of the ring size (32) instead of capping: a cap divisible by 32 froze
				// Count % 32 and with it the ring. Readers only use min(Count, 32), Count >= 8 and Count % 32.
				Player_Data->Cycle_History_Count += 1;

				if (Player_Data->Cycle_History_Count > 1000000)
				{
					Player_Data->Cycle_History_Count -= 960000;
				}
			}

			// His packet cycle (twenty-third round). Updates that choked 2 or more are his rhythm; the 1-2 command
			// packets he sends when he shoots are left out. Mean and mean absolute deviation, a quarter per update.

			if (Moved == 1 && Simulation_Ticks != 0 && Ticks >= 3 && Ticks <= 24)
			{
				if (Player_Data->Cycle_Samples == 0)
				{
					Player_Data->Cycle_Mean_Ticks = (float)Ticks;

					Player_Data->Cycle_Deviation_Ticks = 1.f;
				}
				else
				{
					float Deviation = __builtin_fabsf(Ticks - Player_Data->Cycle_Mean_Ticks);

					Player_Data->Cycle_Mean_Ticks += 0.25f * (Ticks - Player_Data->Cycle_Mean_Ticks);

					Player_Data->Cycle_Deviation_Ticks += 0.25f * (Deviation - Player_Data->Cycle_Deviation_Ticks);
				}

				Player_Data->Cycle_Samples = min(Player_Data->Cycle_Samples + 1, 1000000);
			}

			// His longest cycle within the last 2 s (at most 24 ticks: a longer gap is loss, not choke)

			if (Moved == 1)
			{
				if (Ticks >= Player_Data->Cycle_Maximum_Ticks || Global_Variables->Real_Time - Player_Data->Cycle_Maximum_Real_Time > 2.f || Global_Variables->Real_Time < Player_Data->Cycle_Maximum_Real_Time)
				{
					Player_Data->Cycle_Maximum_Ticks = min(Ticks, 24);

					Player_Data->Cycle_Maximum_Real_Time = Global_Variables->Real_Time;
				}
			}

			Byte_Manager::Copy_Bytes(1, Player_Data->Update_Velocity, sizeof(Player_Data->Update_Velocity), New_Velocity);

			Player_Data->Update_Real_Time = Global_Variables->Real_Time;

			if (Moved == 1)
			{
				Player_Data->Move_Real_Time = Global_Variables->Real_Time;
			}

			Player_Data->Update_Origin[0] = Origin[0];

			Player_Data->Update_Origin[1] = Origin[1];

			Player_Data->Update_Origin[2] = Origin[2];

			Player_Data->Update_Simulation_Time = Simulation_Time;

			Player_Data->Updated = 1;

            const auto Forecast_Key=Forecast_Current_Identity(Entity_Number);
            if (First || Player_Data->Velocity_Similarity<.70f)
                Player_Data->Forecast_Selection.Reset();
            Player_Data->Forecast_Selection.Observe(Simulation_Time,Global_Variables->Real_Time,Origin,(Flags&1)!=0,Forecast_Key);
            if (Interface_Prediction_Model_Mode.Integer!=0 && Combat_Current_Timing.Valid && Simulation_Ticks!=0)
            {
                const float dt=Global_Variables->Interval_Per_Tick;
                const auto timing=Prediction_Timing(0.f,Combat_Current_Timing.Execution_Time-Simulation_Time,
                    Combat_Current_Timing.Effective_RTT(),Combat_Current_Timing.Server_Clock,(std::max)(dt,Combat_Current_Timing.Jitter));
                if (timing.Valid)
                {
                    Forecast_Parameters alternatives[Forecast_Selector::Models]; bool arc=false,recent=false;
                    const float acceleration=Strafe_Get_Air_Accelerate();
                    Forecast_Build_Parameters(*Player_Data,dt,Strafe_Air_Accelerate_Read==1 ? acceleration:1000.f,alternatives,arc,recent);
                    Player_Data->Forecast_Selection.Stage(Simulation_Time,Global_Variables->Real_Time,dt,
                        static_cast<int>(timing.Elapsed/dt+.5f),Origin,(Flags&1)!=0,Forecast_Key,alternatives);
                }
            }
			Prediction_Check_On_Update(Entity_Number, Simulation_Time, Origin, Moved, Global_Variables->Real_Time);

			// Will_Break: this update can't be shot at as a record.
			// - It moved him over 64 units: the server won't move him back across it.
			// - Or it is a short one (up to 3 ticks) from a player who broke lag compensation within the last second and
			//   is still fast enough to do it again within one of his cycles. He sends two commands in a row when he
			//   shoots, then chokes again until he is 64 units away, and the server refuses to go back past that jump,
			//   which comes long before my shot does. Log 20:17 (reed, sexregation): record shots after such updates
			//   (4+ units per tick, choke 0-2) hit 2 of 51; standing, slow and long-cycle updates hit 27 of 76.
			// Such a target is left to Extrapolate.

			Player_Data->Will_Break = 0;

			if (Update_Distance_Squared > 4096.f)
			{
				Player_Data->Will_Break = 1;

				Player_Data->Record_Break_Pending = 1;

				Player_Data->Break_Real_Time = Global_Variables->Real_Time;

				Player_Data->Break_Ticks = Ticks;
			}
			else
			{
				// Twenty-third round: any update (not only 1-3 ticks), against his longest cycle of the last 2 s as
				// well as the last break's. Log 23:01-23:51: records of enemies moving 4+ units per tick hit the head
				// 1 of 44 times (choke 0-2: 1 of 37, choke 3+: 0 of 7); whole log 6 of 465. Slower ones: 28 of 124.

				__int32 Recent_Rhythm = Boost_Combat_Policy::Rhythm_Movement_Group_Ticks(
					Player_Data->Cycle_History, Player_Data->Cycle_History_Count);
				__int32 Capacity = Recent_Rhythm > 0 ? Recent_Rhythm : Player_Data->Cycle_Maximum_Ticks;

				if (Player_Data->Break_Ticks != 0)
				{
					float Break_Age = Global_Variables->Real_Time - Player_Data->Break_Real_Time;

					if (Break_Age >= 0.f && Break_Age < 0.6f)
					{
						Capacity = max(Capacity, Player_Data->Break_Ticks);
					}
				}

				Player_Data->Will_Break = Boost_Combat_Policy::Will_Break_Fast(Player_Data->Update_Distance, Ticks, Capacity);
			}

			// r12.3: the server keeps only a stalled enemy's current position; no record of his can be shot

			if (Player_Data->Sim_Stalled == 1 && Interface_Sim_Stall.Integer == 1)
			{
				Player_Data->Will_Break = 1;
			}

			if (Interface_Target_On_Simulation.Integer >= 2)
			{
				if (Player_Data->Will_Break == 1)
				{
					Player_Data->Simulated = 0;
				}
			}

			// Path_Log.hpp: his raw update, kept in memory, written only around my extrapolated shots at him

			// r10: his networked eye yaw (+4120 on the networkable, as Resolver_Observe_Yaw above), and against the direction
			// from him to me (ENEMY YAW, Path_Log.hpp)

			const float Network_Yaw = *(float*)((unsigned int)Entity + 4120);

			// r10.1: while joining, enemies' updates arrive before my own player exists (the pointer is null): reading
			// my origin there crashed the game on connect. Without me, no direction to me and nothing counted.

			void* My_Player = *(void**)607867332;

			float Yaw_To_Me = 0.f;

			if (My_Player != nullptr)
			{
				const float* My_Origin = (float*)((unsigned __int32)My_Player + 668);

				Yaw_To_Me = __builtin_remainderf(Network_Yaw - __builtin_atan2f(My_Origin[1] - Origin[1], My_Origin[0] - Origin[0]) * 57.29578f, 360.f);

				if (Players_Data[Entity_Number].Priority != -1)
				{
					Enemy_Yaw_Observe(Entity_Number, Network_Yaw, Yaw_To_Me, Global_Variables->Real_Time);
				}
			}

			Path_Log_Update(Entity_Number, Simulation_Time, Global_Variables->Real_Time, Ticks, Origin, (__int8)((Flags & 1) != 0), Player_Data->Will_Break, Network_Yaw, Yaw_To_Me);
		}
	}

	// One entity update read (Statistics.hpp, packet reading split); the original below is the game's part

	Packet_Read_Hook_End(Hook_Start, &Packet_Read_Entity_Updates);

	(decltype(&Redirected_Post_Data_Update)(Original_Post_Data_Update_Caller))(Entity, Unknown_Parameter);
}
