#pragma once

// Path_Log (24 Nov): the raw movement of enemies I extrapolate, for offline replay of the whole prediction (packet
// timing, velocity, turn, lead) against what really happened. PREDICT CHECK lines only grade the final guess, so offline
// tests could shift the result but not re-run the predictor with other settings.
//
// Every accepted enemy update (Post_Data_Update.hpp) goes into a ring of his last 32. Nothing is written until I fire an
// extrapolated shot at him (Aimbot.hpp): then his updates not yet written go out (the history the predictor used), the
// shot itself, and for Path_Log_Follow seconds after it every new update of his as it arrives (where he really went).
// Updates already written are never written twice. Outside fights with extrapolated shots nothing is logged.
//
// Lines (times in seconds; sim = his simulation time on the server's clock, real = my Real_Time when it arrived):
//   PATH UPDATE -> #N | seq S | sim T | real R | ticks K | pos X Y Z | ground G | break B | yaw Y | to me D
//     K: commands the server ran for him in this update (his packet group), G: on the ground, B: Will_Break,
//     Y: his networked eye yaw (v2, r10), D: that yaw against the direction from him to me (0 facing me, +-180 his
//     back to me, + to his left)
//   PATH SHOT   -> #N | serial S | server T | real R | interval I | latency L | eye X Y Z | dir X Y Z | aim X Y Z |
//                  feet X Y Z | lead L | mode M | chance C | rhythm K / group G
//     server: my shot's tickbase time (when the server runs it), aim: the point aimed at, feet: the feet under it as
//     predicted, lead: seconds of his movement the lead assumed, mode: Extrapolate_Mode used (1 or 2), chance: the
//     predictor's own confidence (0-1), rhythm (r12.9.19): the tick the rhythm lead aimed at (-1 = distribution aim)
//     and his median group length in ticks

constexpr __int32 Path_Log_Ring_Size = 32;

constexpr float Path_Log_Follow = 1.f;

struct Path_Log_Update_Structure
{
	__int32 Sequence;

	float Simulation_Time;

	float Real_Time;

	__int32 Ticks;

	float Origin[3];

	__int8 Ground;

	__int8 Break;

	// r10: networked eye yaw, and against the direction to me

	float Yaw;

	float Yaw_To_Me;
};

Path_Log_Update_Structure Path_Log_Ring[65][Path_Log_Ring_Size];

// Updates stored per player (the ring holds the last Path_Log_Ring_Size), and the last one written to the log

__int32 Path_Log_Stored[65];

__int32 Path_Log_Written[65];

// Until when (my Real_Time) this player's new updates are written as they arrive

float Path_Log_Follow_Until[65];

__int8 Path_Log_Format_Written;

void Path_Log_Reset(__int32 Number)
{
	if (Number > 0 && Number < 65)
	{
		if (Path_Log_Stored[Number] > 0) Statistics_Log("PATH RESET -> #%d", Number);
		Path_Log_Stored[Number] = 0;

		Path_Log_Written[Number] = 0;

		Path_Log_Follow_Until[Number] = 0.f;
	}
}

void Path_Log_Reset_All()
{
	for (__int32 Number = 1; Number < 65; Number += 1)
	{
		Path_Log_Reset(Number);
	}
}

void Path_Log_Write_Update(__int32 Number, const Path_Log_Update_Structure* Update)
{
	Statistics_Log("PATH UPDATE -> #%d | seq %d | sim %.4f | real %.4f | ticks %d | pos %.2f %.2f %.2f | ground %d | break %d | yaw %.1f | to me %+.0f", Number, Update->Sequence, Update->Simulation_Time, Update->Real_Time, Update->Ticks, Update->Origin[0], Update->Origin[1], Update->Origin[2], Update->Ground, Update->Break, Update->Yaw, Update->Yaw_To_Me);

	Path_Log_Written[Number] = Update->Sequence;
}

// Writes his stored updates the log doesn't have yet (at most the ring's worth, oldest first)

void Path_Log_Write_Pending(__int32 Number)
{
	__int32 First = max(Path_Log_Written[Number] + 1, Path_Log_Stored[Number] - Path_Log_Ring_Size + 1);

	for (__int32 Sequence = max(First, 1); Sequence <= Path_Log_Stored[Number]; Sequence += 1)
	{
		Path_Log_Write_Update(Number, &Path_Log_Ring[Number][Sequence % Path_Log_Ring_Size]);
	}
}

void Path_Log_Update(__int32 Number, float Simulation_Time, float Real_Time, __int32 Ticks, const float* Origin, __int8 Ground, __int8 Break, float Yaw, float Yaw_To_Me)
{
	if (Interface_Path_Log.Integer == 0 || Number <= 0 || Number >= 65)
	{
		return;
	}

	Path_Log_Stored[Number] += 1;

	Path_Log_Update_Structure* Update = &Path_Log_Ring[Number][Path_Log_Stored[Number] % Path_Log_Ring_Size];

	Update->Sequence = Path_Log_Stored[Number];

	Update->Simulation_Time = Simulation_Time;

	Update->Real_Time = Real_Time;

	Update->Ticks = Ticks;

	Update->Origin[0] = Origin[0];

	Update->Origin[1] = Origin[1];

	Update->Origin[2] = Origin[2];

	Update->Ground = Ground;

	Update->Break = Break;

	Update->Yaw = Yaw;

	Update->Yaw_To_Me = Yaw_To_Me;

	// Following a shot: written as it arrives (the clock check also ends a follow after a clock rewind)

	if (Real_Time <= Path_Log_Follow_Until[Number] && Real_Time + Path_Log_Follow * 2.f > Path_Log_Follow_Until[Number])
	{
		Path_Log_Write_Pending(Number);
	}
}

void Path_Log_Shot(__int32 Number, __int32 Serial, float Server_Time, float Real_Time, float Interval, float Latency, const float* Eye, const float* Direction, const float* Aim, const float* Feet, float Lead, __int32 Mode, float Chance, __int32 Rhythm_Tick = -1, __int32 Rhythm_Group = 0, float Rhythm_Phase = -1.f, float Held_Ms = -1.f, float Turn_Change_Degrees = -1.f)
{
	if (Interface_Path_Log.Integer == 0 || Number <= 0 || Number >= 65)
	{
		return;
	}

	if (Path_Log_Format_Written == 0)
	{
		Path_Log_Format_Written = 1;

		Statistics_Log("PATH FORMAT -> v2 | PATH UPDATE: #N seq sim real ticks pos(x y z) ground break yaw to-me | MY PATH: seq time real ticks pos(x y z) ground speed | PATH SHOT: #N serial server real interval latency eye dir aim feet lead mode chance rhythm(tick, -1 off)/group (see Path_Log.hpp)");
	}

	Path_Log_Write_Pending(Number);

	float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

	if (Length < 0.0001f)
	{
		Length = 1.f;
	}

	Statistics_Log("PATH SHOT   -> #%d | serial %d | server %.4f | real %.4f | interval %.4f | latency %.4f | eye %.2f %.2f %.2f | dir %.5f %.5f %.5f | aim %.2f %.2f %.2f | feet %.2f %.2f %.2f | lead %.4f | mode %d | chance %.4f | rhythm %d / group %d | phase %.3f | held %.0f ms | turn change %.1f deg/s", Number, Serial, Server_Time, Real_Time, Interval, Latency, Eye[0], Eye[1], Eye[2], Direction[0] / Length, Direction[1] / Length, Direction[2] / Length, Aim[0], Aim[1], Aim[2], Feet[0], Feet[1], Feet[2], Lead, Mode, Chance, Rhythm_Tick, Rhythm_Group, Rhythm_Phase, Held_Ms, Turn_Change_Degrees);

	Path_Log_Follow_Until[Number] = Real_Time + Path_Log_Follow;
}

// ---------------------------------------------------------------------------------------------------------------
// r10 ENEMY YAW: the visible half of an enemy's anti-aim. Every accepted update of an enemy (Post_Data_Update.hpp) is
// counted by where his networked eye yaw points against the direction from him to me, and by how far it moved since
// his previous update; one line per enemy every 10 s while updates come. (Where his body really points is never
// networked; this is only what every client sees.)
// ---------------------------------------------------------------------------------------------------------------

struct Enemy_Yaw_Structure
{
	__int32 Updates;

	// Against the direction to me: facing (within 45), his left (45-135), his right (-45 to -135), back (over 135)

	__int32 Facing;

	__int32 Left;

	__int32 Right;

	__int32 Back;

	// Change since his previous update: under 10, 10-60, 60-150 (jitter), over 150 (flip)

	__int32 Steady;

	__int32 Small;

	__int32 Jitter;

	__int32 Flip;

	float Change_Sum;

	float Previous_Yaw;

	__int8 Has_Previous;

	float Next_Log;
};

Enemy_Yaw_Structure Enemy_Yaws[65];

void Enemy_Yaw_Reset(__int32 Number)
{
	if (Number > 0 && Number < 65)
	{
		Enemy_Yaws[Number] = {};
	}
}

void Enemy_Yaw_Observe(__int32 Number, float Yaw, float Yaw_To_Me, float Real_Time)
{
	if (Interface_Path_Log.Integer == 0 || Number <= 0 || Number >= 65 || !Combat_Angle_Finite(Yaw) || !Combat_Angle_Finite(Yaw_To_Me))
	{
		return;
	}

	Enemy_Yaw_Structure* Trace = &Enemy_Yaws[Number];

	if (Trace->Updates == 0)
	{
		Trace->Next_Log = Real_Time + 10.f;
	}

	Trace->Updates += 1;

	const float Away = __builtin_fabsf(Yaw_To_Me);

	if (Away <= 45.f) Trace->Facing += 1;
	else if (Away > 135.f) Trace->Back += 1;
	else if (Yaw_To_Me > 0.f) Trace->Left += 1;
	else Trace->Right += 1;

	if (Trace->Has_Previous == 1)
	{
		const float Change = __builtin_fabsf(__builtin_remainderf(Yaw - Trace->Previous_Yaw, 360.f));

		Trace->Change_Sum += Change;

		if (Change < 10.f) Trace->Steady += 1;
		else if (Change < 60.f) Trace->Small += 1;
		else if (Change <= 150.f) Trace->Jitter += 1;
		else Trace->Flip += 1;
	}

	Trace->Previous_Yaw = Yaw;

	Trace->Has_Previous = 1;

	// A clock rewind (new map) also ends the period

	if (Real_Time >= Trace->Next_Log || Trace->Next_Log - Real_Time > 20.f)
	{
		const float Total = (float)Trace->Updates;

		const float Changes = (float)(Trace->Steady + Trace->Small + Trace->Jitter + Trace->Flip);

		const float Per_Change = Changes > 0.f ? 100.f / Changes : 0.f;

		char Name[132];

		Statistics_Get_Name(Number, Name);

		Statistics_Log("ENEMY YAW -> %s (#%d) | %d updates | eye yaw against the direction to me: facing %.0f%%, his left %.0f%%, his right %.0f%%, back %.0f%% | change per update: under 10 %.0f%%, 10-60 %.0f%%, 60-150 %.0f%%, over 150 %.0f%%, average %.0f deg",
			Name, Number, Trace->Updates, 100.f * Trace->Facing / Total, 100.f * Trace->Left / Total, 100.f * Trace->Right / Total, 100.f * Trace->Back / Total,
			Trace->Steady * Per_Change, Trace->Small * Per_Change, Trace->Jitter * Per_Change, Trace->Flip * Per_Change, Changes > 0.f ? Trace->Change_Sum / Changes : 0.f);

		const float Previous = Trace->Previous_Yaw;

		*Trace = {};

		Trace->Previous_Yaw = Previous;

		Trace->Has_Previous = 1;
	}
}
