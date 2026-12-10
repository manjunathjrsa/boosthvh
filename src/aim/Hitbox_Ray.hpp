#pragma once
#include <algorithm>
#include "Lag_Record_Data.hpp"

// Distance along the ray to where it enters the box (0 if it starts inside), or -1 if it misses.
// Bone matrix rows: world[i] = M[i][0..2] . local + M[i][3], so local[j] = sum over i of M[i][j] * (world[i] - M[i][3]).

inline float Lag_Records_Ray_Box(float* Start, float* Direction, float (*Matrix)[4], float* Minimum, float* Maximum)
{
	float Offset[3] = { Start[0] - Matrix[0][3], Start[1] - Matrix[1][3], Start[2] - Matrix[2][3] };

	float Enter = -1e30f;

	float Exit = 1e30f;

	for (__int32 Axis = 0; Axis != 3; Axis += 1)
	{
		float Origin = Matrix[0][Axis] * Offset[0] + Matrix[1][Axis] * Offset[1] + Matrix[2][Axis] * Offset[2];

		float Step = Matrix[0][Axis] * Direction[0] + Matrix[1][Axis] * Direction[1] + Matrix[2][Axis] * Direction[2];

		if (__builtin_fabsf(Step) < 1e-7f)
		{
			if (Origin < Minimum[Axis] || Origin > Maximum[Axis])
			{
				return -1.f;
			}

			continue;
		}

		float Near = (Minimum[Axis] - Origin) / Step;

		float Far = (Maximum[Axis] - Origin) / Step;

		if (Near > Far)
		{
			float Swap = Near;

			Near = Far;

			Far = Swap;
		}

		Enter = (std::max)(Enter, Near);

		Exit = (std::min)(Exit, Far);

		if (Enter > Exit)
		{
			return -1.f;
		}
	}

	if (Exit < 0.f)
	{
		return -1.f;
	}

	return (std::max)(Enter, 0.f);
}

// The hitgroup the ray reaches first on this record with this resolver angle (-1: none), and how far away it is

inline __int32 Lag_Records_First_Group(Lag_Record_Structure* Record, __int32 Candidate, float* Start, float* Direction, float* Distance)
{
	float Best = 1e30f;

	__int32 Group = -1;

	for (__int32 Hitbox_Number = 0; Hitbox_Number != Record->Hitbox_Count; Hitbox_Number += 1)
	{
		if (Record->Group[Hitbox_Number] == -1)
		{
			continue;
		}

		float Enter = Lag_Records_Ray_Box(Start, Direction, Record->Matrix[Candidate][Hitbox_Number], Record->Minimum[Hitbox_Number], Record->Maximum[Hitbox_Number]);

		if (Enter >= 0.f && Enter < Best)
		{
			Best = Enter;

			Group = Record->Group[Hitbox_Number];
		}
	}

	*Distance = Best;

	return Group;
}

