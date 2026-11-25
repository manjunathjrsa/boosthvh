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
//   PATH UPDATE -> #N | seq S | sim T | real R | ticks K | pos X Y Z | ground G | break B
//     K: commands the server ran for him in this update (his packet group), G: on the ground, B: Will_Break
//   PATH SHOT   -> #N | serial S | server T | real R | interval I | latency L | eye X Y Z | dir X Y Z | aim X Y Z |
//                  feet X Y Z | lead L | mode M | chance C
//     server: my shot's tickbase time (when the server runs it), aim: the point aimed at, feet: the feet under it as
//     predicted, lead: seconds of his movement the lead assumed, mode: Extrapolate_Mode used (1 or 2), chance: the
//     predictor's own confidence (0-1)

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
	Statistics_Log("PATH UPDATE -> #%d | seq %d | sim %.4f | real %.4f | ticks %d | pos %.2f %.2f %.2f | ground %d | break %d", Number, Update->Sequence, Update->Simulation_Time, Update->Real_Time, Update->Ticks, Update->Origin[0], Update->Origin[1], Update->Origin[2], Update->Ground, Update->Break);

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

void Path_Log_Update(__int32 Number, float Simulation_Time, float Real_Time, __int32 Ticks, const float* Origin, __int8 Ground, __int8 Break)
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

	// Following a shot: written as it arrives (the clock check also ends a follow after a clock rewind)

	if (Real_Time <= Path_Log_Follow_Until[Number] && Real_Time + Path_Log_Follow * 2.f > Path_Log_Follow_Until[Number])
	{
		Path_Log_Write_Pending(Number);
	}
}

void Path_Log_Shot(__int32 Number, __int32 Serial, float Server_Time, float Real_Time, float Interval, float Latency, const float* Eye, const float* Direction, const float* Aim, const float* Feet, float Lead, __int32 Mode, float Chance)
{
	if (Interface_Path_Log.Integer == 0 || Number <= 0 || Number >= 65)
	{
		return;
	}

	if (Path_Log_Format_Written == 0)
	{
		Path_Log_Format_Written = 1;

		Statistics_Log("PATH FORMAT -> v1 | PATH UPDATE: #N seq sim real ticks pos(x y z) ground break | PATH SHOT: #N serial server real interval latency eye dir aim feet lead mode chance (see Path_Log.hpp)");
	}

	Path_Log_Write_Pending(Number);

	float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

	if (Length < 0.0001f)
	{
		Length = 1.f;
	}

	Statistics_Log("PATH SHOT   -> #%d | serial %d | server %.4f | real %.4f | interval %.4f | latency %.4f | eye %.2f %.2f %.2f | dir %.5f %.5f %.5f | aim %.2f %.2f %.2f | feet %.2f %.2f %.2f | lead %.4f | mode %d | chance %.4f", Number, Serial, Server_Time, Real_Time, Interval, Latency, Eye[0], Eye[1], Eye[2], Direction[0] / Length, Direction[1] / Length, Direction[2] / Length, Aim[0], Aim[1], Aim[2], Feet[0], Feet[1], Feet[2], Lead, Mode, Chance);

	Path_Log_Follow_Until[Number] = Real_Time + Path_Log_Follow;
}
