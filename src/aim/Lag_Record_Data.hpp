#pragma once

constexpr __int32 Lag_Records_Maximum = 24;

constexpr __int32 Lag_Records_Maximum_Candidates = 8;

constexpr __int32 Lag_Records_Maximum_Hitboxes = 24;

struct Lag_Record_Structure
{
	unsigned int Angles_Revision;
    unsigned int Model_Header;
    int Model_Set;
	float Simulation_Time;

	float Network_Pitch;
	float Aim_Pitch;
	__int32 Pitch_Arm;
	__int8 Pitch_Resolved;
	__int32 Choked_Ticks;
	__int32 Movement_Context;
    int Yaw_State;
	float Update_Distance;
	float Velocity_Similarity;

	// When it was stored (my Real_Time)

	float Real_Time;

	float Origin[3];

	// He fired in this update (weapon_fire arrived with it): his eye angles are his aim, his pitch is real

	__int8 Shot;

	// This update moved him over 64 units from the one before: the server can't go back past it

	__int8 Break;

	__int32 Hitbox_Count;

	__int32 Group[Lag_Records_Maximum_Hitboxes];

	float Minimum[Lag_Records_Maximum_Hitboxes][3];

	float Maximum[Lag_Records_Maximum_Hitboxes][3];

	// 1 when the resolver is off for him: the pose the game shows, no angle

	__int32 Candidate_Count;

	float Candidate_Angle[Lag_Records_Maximum_Candidates];

	float Candidate_Prior[Lag_Records_Maximum_Candidates];

	float Matrix[Lag_Records_Maximum_Candidates][Lag_Records_Maximum_Hitboxes][3][4];
};

