// Lag records (Backtrack, Safe_Point, Resolver_No_Choke, Resolver_On_Shot)
//
// Every accepted update of an enemy (Post_Data_Update) is stored once, on the next command: his hitboxes in world
// space for every resolver angle (Bruteforce_Angles, at most Lag_Records_Maximum_Candidates). The resolver only
// changes the feet yaw (animation state +0x40) and the body yaw pose; Compute_Torso_Rotation.hpp does the same for
// the angle the game shows.
//
// Forcing the game to set the bones up again: SetupBones (client 0x240382E0) keeps them for the frame and only rebuilds
// when the readable-bones mask (renderable +0x4A8, i.e. player +0x4AC) misses the bones asked for, so that mask is
// cleared before each angle. Read from the disassembly of this client.dll (v34):
//   +0x494 bone counter of the frame (compared with the global at 0x243B0A50; a new frame clears the mask too)
//   +0x4A8 readable bones, +0x4AC writable bones
//   +0x66C cached bones (CUtlVector memory), +0x678 their count
//
// The aimbot then tests rays against these boxes itself (Lag_Records_Ray_Box), not with the game's trace: an older
// record is not where the client has him now, so the game's trace can't hit it. The walls on the way are checked by
// Autowall_Damage with a stop distance, which passes through players.
//
// The server's lag compensation (player_lagcompensation.cpp) walks back from his newest record and gives up at a step
// of more than 64 units, so a record is only usable while no newer update broke it (Break). Will_Break on the newest
// update (he will break again before my shot arrives) makes the target unusable already (Target.Valid in
// Copy_Command), as before.

#include "Lag_Record_Data.hpp"
#include "Hitbox_Ray.hpp"
#include "Head_Point.hpp"
#include "Backtrack_Window.hpp"

Lag_Record_Structure Lag_Records[65][Lag_Records_Maximum];

__int32 Lag_Records_Newest[65];

__int32 Lag_Records_Count[65];

float Lag_Records_Last_Simulation_Time[65];

// Real_Time of the last stored record, for Resolver_On_Shot

float Lag_Records_Last_Real_Time[65];
unsigned int Lag_Records_Probe_Cursor[65];

// One opponent's disagreement must not disable records for the whole server.
#include "Record_Validation.hpp"
Record_Validation Lag_Record_Validation[65];

void Lag_Records_Reset_Validation(int Number)
{
    if (Number > 0 && Number < 65) Lag_Record_Validation[Number].Reset();
}

int Lag_Records_Paused_Count()
{
    int Count = 0;
    for (int Number = 1; Number < 65; ++Number) Count += Lag_Record_Validation[Number].Recovering;
    return Count;
}

void Lag_Records_On_Check(int Number, bool Agree, float Now, float Simulation)
{
    auto& Validation = Lag_Record_Validation[Number];
    const auto Event = Validation.Observe(Agree, Now, Simulation);
    if (Event == Record_Validation::Paused)
        Statistics_Log("RECORD VALIDATION -> #%d paused | native head agreement %d/%d | newest-only probes after %.1f s; other opponents unaffected",
            Number, Validation.Agreements, Validation.Checks, Record_Validation::Pause);
    else if (Event == Record_Validation::Recovered)
        Statistics_Log("RECORD VALIDATION -> #%d recovered | three distinct newest updates passed the native head check", Number);
}

void Lag_Records_Clear()
{
	// A new map/server starts a fresh validation sample.
    for (auto& Validation : Lag_Record_Validation) Validation.Reset();

	__builtin_memset(Lag_Records_Count, 0, sizeof(Lag_Records_Count));

	__builtin_memset(Lag_Records_Newest, 0, sizeof(Lag_Records_Newest));

	__builtin_memset(Lag_Records_Last_Simulation_Time, 0, sizeof(Lag_Records_Last_Simulation_Time));

	__builtin_memset(Lag_Records_Last_Real_Time, 0, sizeof(Lag_Records_Last_Real_Time));
    __builtin_memset(Lag_Records_Probe_Cursor, 0, sizeof(Lag_Records_Probe_Cursor));
}

void Lag_Records_Reset_Player(int Number)
{
	if (Number <= 0 || Number >= 65) return;
	Lag_Records_Count[Number] = 0;
	Lag_Records_Newest[Number] = 0;
	Lag_Records_Last_Simulation_Time[Number] = 0.f;
	Lag_Records_Last_Real_Time[Number] = 0.f;
    Lag_Records_Probe_Cursor[Number] = 0;
	Resolver_Anim_Reset(Players_Data[Number].Anim_Tracker);
	__builtin_memset(Players_Data[Number].Anim_Prior, 0, sizeof(Players_Data[Number].Anim_Prior));
}

void* Lag_Records_Animation_State(void* Entity)
{
	unsigned __int32 State = *(unsigned __int32*)((unsigned __int32)Entity + 3968);

	if (State == 0)
	{
		return nullptr;
	}

	return (void*)(State - 148);
}

// Feet yaw = eye yaw - Angle, body yaw pose = Angle (the same two writes as Redirected_Compute_Torso_Rotation)

void Lag_Records_Apply_Angle(void* State, float Angle)
{
	*(float*)((unsigned __int32)State + 64) = *(float*)((unsigned __int32)State + 24) - Angle;

	using Set_Torso_Rotation_Type = float(__thiscall*)(void* Animation_State, float Rotation);

	Set_Torso_Rotation_Type(604022992)(State, __builtin_remainderf(*(float*)((unsigned __int32)State + 24) - *(float*)((unsigned __int32)State + 64), 360.f));
}

void Lag_Records_Force_Bones(void* Entity)
{
	*(__int32*)((unsigned __int32)Entity + 4 + 0x4A8) = 0;
	*(__int32*)((unsigned __int32)Entity + 4 + 0x4AC) = 0;
}

__int8 Lag_Records_Setup_Bones(void* Entity, float (*Bones)[3][4])
{
	Lag_Records_Force_Bones(Entity);

	using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);

	return Setup_Bones_Type(604209888)((void*)((unsigned __int32)Entity + 4), Bones, 128, 524032, (*(Global_Variables_Structure**)607726732)->Time);
}

// The resolver handles him: the same test as Redirected_Compute_Torso_Rotation

__int8 Lag_Records_Resolved(void* Entity, __int32 Number)
{
	return Interface_Bruteforce.Integer == 1 && Players_Data[Number].Priority != -2 && *(void**)Entity == (void*)607350148 && Lag_Records_Animation_State(Entity) != nullptr;
}

// Store his latest update if it is new. Called each command for every enemy that is sent to me.

void Lag_Records_Store(void* Entity, __int32 Number)
{
	if (Number <= 0 || Number >= 65)
	{
		return;
	}

	Player_Data_Structure* Player_Data = &Players_Data[Number];

	if (Player_Data->Updated == 0)
	{
		return;
	}

	// r12.3 (Sim_Stall): the server keeps only a stalled enemy's current position, so no record of his can be shot

	if (Player_Data->Sim_Stalled == 1 && Interface_Sim_Stall.Integer == 1)
	{
		return;
	}

	// A simulation clock rewind starts a new record history even when the slot stays active.
	if (Lag_Records_Count[Number] != 0 && Player_Data->Update_Simulation_Time < Lag_Records_Last_Simulation_Time[Number])
	{
		Lag_Records_Reset_Player(Number);
	}

    Studio_Model_View Model;
    if (!Model.Read(Entity)) return;
    Lag_Record_Validation[Number].Bind(Model.Header, static_cast<unsigned int>(Model.Set_Index), Bruteforce_Angles_Revision);
    // Keep paused targets' expensive bone builds at the recovery-probe rate.
    if (Lag_Record_Validation[Number].Recovering
        && (*(Global_Variables_Structure**)607726732)->Real_Time < Lag_Record_Validation[Number].Next_Probe) return;
    bool Refresh = Lag_Records_Count[Number] != 0 && Player_Data->Update_Simulation_Time == Lag_Records_Last_Simulation_Time[Number];
    if (Refresh)
    {
        auto& Latest = Lag_Records[Number][Lag_Records_Newest[Number]];
        const float Now_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;
        if (Player_Data->Fire_Real_Time > Lag_Records_Last_Real_Time[Number] && Now_Time - Player_Data->Fire_Real_Time < 0.1f)
            Latest.Shot = 1;
        const float Wanted = Pitch_Arm_Candidate(Player_Data->Network_Pitch, Pitch_Arm_Current(Player_Data));
        const int Expected_Count = Lag_Records_Resolved(Entity, Number) ? min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates) : 1;
        if (Latest.Model_Header == Model.Header && Latest.Model_Set == Model.Set_Index
            && Latest.Angles_Revision == Bruteforce_Angles_Revision && Latest.Candidate_Count == Expected_Count
            && __builtin_fabsf(Latest.Aim_Pitch - Wanted) < .01f) return;
        if (__builtin_fabsf(Latest.Aim_Pitch - Wanted) >= .01f
            && !Pitch_Feedback_Matches(*(float*)((unsigned int)Entity + 4124), Pitch_Arm_Pitch(Player_Data, 0))) return;
    }

	float Real_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

	// Nothing from him for a second (dormant, dead, a new map): the old records mean nothing

	if (Lag_Records_Count[Number] != 0)
	{
		float Age = Real_Time - Lag_Records[Number][Lag_Records_Newest[Number]].Real_Time;

		if (Age < 0.f || Age > 1.f)
		{
			Lag_Records_Count[Number] = 0;
            Refresh = false;
		}
	}

    const int Hitbox_Count = min(Model.Count, Lag_Records_Maximum_Hitboxes);
    const unsigned int Hitboxes = Model.Hitboxes;

	__int32 Index = Refresh ? Lag_Records_Newest[Number] : Lag_Records_Count[Number] == 0 ? 0 : (Lag_Records_Newest[Number] + 1) % Lag_Records_Maximum;

	// Built in a scratch copy and written to the slot only when complete: a SetupBones failure halfway used to leave
	// the slot (the oldest record once the buffer is full) with new hitboxes but its old simulation time, still valid

	static Lag_Record_Structure Scratch;

	Lag_Record_Structure* Record = &Scratch;

	__int32 Bone_Of[Lag_Records_Maximum_Hitboxes];

	for (__int32 Hitbox_Number = 0; Hitbox_Number != Hitbox_Count; Hitbox_Number += 1)
	{
		unsigned __int32 Hitbox = Hitboxes + Hitbox_Number * 68;

		Bone_Of[Hitbox_Number] = *(__int32*)Hitbox;

		Record->Group[Hitbox_Number] = *(__int32*)(Hitbox + 4);

		Byte_Manager::Copy_Bytes(1, Record->Minimum[Hitbox_Number], sizeof(Record->Minimum[0]), (void*)(Hitbox + 8));

		Byte_Manager::Copy_Bytes(1, Record->Maximum[Hitbox_Number], sizeof(Record->Maximum[0]), (void*)(Hitbox + 20));

		if (Bone_Of[Hitbox_Number] < 0 || Bone_Of[Hitbox_Number] >= 128)
		{
			Record->Group[Hitbox_Number] = -1;
		}
	}

	Record->Hitbox_Count = Hitbox_Count;

	__int8 Resolved = Lag_Records_Resolved(Entity, Number);

	void* State = Lag_Records_Animation_State(Entity);

	Record->Candidate_Count = Resolved == 1 ? min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates) : 1;

	if (!Refresh)
	{
		__builtin_memset(Player_Data->Anim_Prior, 0, sizeof(Player_Data->Anim_Prior));
		if (Resolved == 1 && State != nullptr && Record->Candidate_Count > 0)
		{
			const float Raw_Yaw = *(float*)((unsigned __int32)State + 24);
			const float Raw_Max = *(float*)((unsigned __int32)State + 8);
			const __int32 Raw_Leg = *(__int32*)((unsigned __int32)State + 12);
			const float Anim_Dt = (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick;
			if (Resolver_Anim_Finite(Raw_Yaw))
			{
				Resolver_Anim_Simulate_Packet(Player_Data->Anim_Tracker, Raw_Yaw, Player_Data->Network_Pitch,
					Player_Data->Update_Velocity[0], Player_Data->Update_Velocity[1],
					Player_Data->Choked_Ticks, Player_Data->Update_Simulation_Time, Anim_Dt,
					Raw_Max, Raw_Leg, 720.f, 3.f, Bruteforce_Angles, Record->Candidate_Count, Player_Data->Anim_Prior);
			}
		}
	}
	__builtin_memcpy(Record->Candidate_Prior, Player_Data->Anim_Prior, sizeof(Record->Candidate_Prior));

	static float Bones[128][3][4];

	__int8 Complete = 1;

	for (__int32 Candidate = 0; Candidate != Record->Candidate_Count; Candidate += 1)
	{
		Record->Candidate_Angle[Candidate] = 0.f;

		if (Resolved == 1)
		{
			Record->Candidate_Angle[Candidate] = Bruteforce_Angles[Candidate];

			Lag_Records_Apply_Angle(State, Bruteforce_Angles[Candidate]);
		}

		if (Lag_Records_Setup_Bones(Entity, Bones) == 0)
		{
			Complete = 0;

			break;
		}

		for (__int32 Hitbox_Number = 0; Hitbox_Number != Hitbox_Count; Hitbox_Number += 1)
		{
			if (Record->Group[Hitbox_Number] != -1)
			{
				Byte_Manager::Copy_Bytes(1, Record->Matrix[Candidate][Hitbox_Number], sizeof(Record->Matrix[0][0]), Bones[Bone_Of[Hitbox_Number]]);
			}
		}
	}

	// Back to the angle the resolver picked (the call doesn't come from the animation, so it only applies the angle),
	// and let the next SetupBones build the bones for it

	if (Resolved == 1)
	{
		Redirected_Compute_Torso_Rotation(State);
	}

	Lag_Records_Force_Bones(Entity);

	if (Complete == 0)
	{
		return;
	}

	Record->Model_Header = Model.Header;
    Record->Model_Set = Model.Set_Index;
	Record->Simulation_Time = Player_Data->Update_Simulation_Time;
	Record->Angles_Revision = Bruteforce_Angles_Revision;
    Record->Network_Pitch = Player_Data->Network_Pitch;
    Record->Pitch_Arm = Pitch_Arm_Current(Player_Data);
    Record->Aim_Pitch = Pitch_Arm_Candidate(Record->Network_Pitch, Record->Pitch_Arm);
    Record->Pitch_Resolved = Player_Data->Pitch_Resolved;
    Record->Choked_Ticks = Player_Data->Choked_Ticks;
    Record->Movement_Context = Player_Data->Movement_Context;
    Record->Yaw_State = Player_Data->Yaw_State;
    Record->Update_Distance = Player_Data->Update_Distance;
    Record->Velocity_Similarity = Player_Data->Velocity_Similarity;

	Record->Real_Time = Refresh ? Lag_Records[Number][Index].Real_Time : Real_Time;

	Byte_Manager::Copy_Bytes(1, Record->Origin, sizeof(Record->Origin), Player_Data->Update_Origin);

	Record->Break = Refresh ? Lag_Records[Number][Index].Break : Player_Data->Record_Break_Pending;

	if (!Refresh) Player_Data->Record_Break_Pending = 0;

	// His weapon_fire came after the record before this one, and only just now: it came with this update

	Record->Shot = Refresh ? Lag_Records[Number][Index].Shot : 0;

	if (!Refresh && Player_Data->Fire_Real_Time > Lag_Records_Last_Real_Time[Number])
	{
		if (Real_Time - Player_Data->Fire_Real_Time < 0.1f)
		{
			Record->Shot = 1;
		}
	}

	// Resolver_No_Choke: a moving player who sends every command has no choked commands to drag his feet away, so the
	// server's feet follow his eyes (Desync_Choked_Offset in Anti_Bruteforce.hpp describes that animation)

	if (!Refresh && Player_Data->Choked_Ticks == 0)
	{
		if (Player_Data->Update_Distance > 0.05f)
		{
			Player_Data->No_Choke_Streak += 1;
		}
	}
	else if (!Refresh)
	{
		Player_Data->No_Choke_Streak = 0;
	}

	Byte_Manager::Copy_Bytes(1, &Lag_Records[Number][Index], sizeof(Lag_Record_Structure), Record);

	Lag_Records_Newest[Number] = Index;

	if (!Refresh) Lag_Records_Count[Number] = min(Lag_Records_Count[Number] + 1, Lag_Records_Maximum);

	Lag_Records_Last_Simulation_Time[Number] = Record->Simulation_Time;

	if (!Refresh) Lag_Records_Last_Real_Time[Number] = Real_Time;
}

// World center of his head hitbox (group 1) from a bone array; 0 if the model has none

__int8 Lag_Records_Group_Center(void* Entity, float (*Bones)[3][4], float* Center, int Group)
{
    Studio_Model_View Model;
    if (!Model.Read(Entity)) return 0;
    const int Hitbox_Count = Model.Count;
    const unsigned int Hitboxes = Model.Hitboxes;

	for (__int32 Hitbox_Number = 0; Hitbox_Number < Hitbox_Count; Hitbox_Number += 1)
	{
		unsigned __int32 Hitbox = Hitboxes + Hitbox_Number * 68;

		__int32 Bone = *(__int32*)Hitbox;

		if (*(__int32*)(Hitbox + 4) == Group && Bone >= 0 && Bone < 128)
		{
			float* Minimum = (float*)(Hitbox + 8);

			float* Maximum = (float*)(Hitbox + 20);

			float Local[3] = { (Minimum[0] + Maximum[0]) / 2.f, (Minimum[1] + Maximum[1]) / 2.f, (Minimum[2] + Maximum[2]) / 2.f };

			for (__int32 Axis = 0; Axis != 3; Axis += 1)
			{
				Center[Axis] = Bones[Bone][Axis][0] * Local[0] + Bones[Bone][Axis][1] * Local[1] + Bones[Bone][Axis][2] * Local[2] + Bones[Bone][Axis][3];
			}

			return 1;
		}
	}

	return 0;
}

__int8 Lag_Records_Head_Center(void* Entity, float (*Bones)[3][4], float* Center)
{
	return Lag_Records_Group_Center(Entity, Bones, Center, 1);
}

__int8 Lag_Records_Head_Point(void* Entity, float (*Bones)[3][4], float* Point, float Aim_Height)
{
	Studio_Model_View Model;
	if (!Model.Read(Entity) || Model.Head < 0) return 0;
	const int Bone = Model.Head_Bone;
	if (Bone < 0 || Bone >= 128) return 0;
	const float* Minimum = Model.Minimum(Model.Head);
	const float* Maximum = Model.Maximum(Model.Head);
	return Head_Vertical_Point(Bones[Bone], Minimum, Maximum, Aim_Height, Point) ? 1 : 0;
}

// The candidate index the aimbot should aim for on this player (-1: no record scan possible), and whether it came from
// a hint instead of the bruteforce (Override)

__int32 Lag_Records_Resolver_Index(void* Entity, __int32 Number, __int8* Override)
{
	*Override = 0;

	if (Number <= 0 || Number >= 65 || Lag_Records_Count[Number] == 0)
	{
		return -1;
	}

	if (Lag_Records_Resolved(Entity, Number) == 0)
	{
		return 0;
	}

	Player_Data_Structure* Player_Data = &Players_Data[Number];

	__int32 Count = min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates);

	// Resolver_No_Choke: enough updates in a row with nothing choked while moving, aim as if there were no desync.
	// Twenty-third round: "enough" is what the server's feet need to come back from 90 degrees to within 15 of his eyes
	// (13 commands at 100 tick, Boost_Combat_Policy::No_Choke_Commands_Needed); the old 8 still left about 33 degrees.

	static __int32 No_Choke_Needed = 0;

	static float No_Choke_Interval = 0.f;

	float Interval = (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick;

	if (Interval != No_Choke_Interval)
	{
		No_Choke_Interval = Interval;

		No_Choke_Needed = Boost_Combat_Policy::No_Choke_Commands_Needed(Interval);
	}

	if (Interface_Resolver_No_Choke.Integer == 1 && Player_Data->No_Choke_Streak >= No_Choke_Needed)
	{
		for (__int32 Index = 0; Index != Count; Index += 1)
		{
			if (Bruteforce_Angles[Index] == 0.f)
			{
				*Override = 1;

				return Index;
			}
		}
	}

	if (Player_Data->Memory_Tolerance == 0)
	{
		return Count > 0 ? (Player_Data->Shots_Fired % Count) : -1;
	}

	for (__int32 Index = 0; Index != Count; Index += 1)
	{
		if (Bruteforce_Angles[Index] == Player_Data->Memorized_Y)
		{
			return Index;
		}
	}

	return -1;
}

inline __int32 Lag_Records_Zero_Index()
{
	const __int32 Count = min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates);
	for (__int32 Index = 0; Index < Count; ++Index)
	{
		if (Bruteforce_Angles[Index] == 0.f) return Index;
	}
	return -1;
}

template <typename Valid_Type> inline bool Lag_Records_Has_On_Shot(__int32 Number, Valid_Type Valid)
{
	if (Number <= 0 || Number >= 65) return false;
	const __int32 Count = min(Lag_Records_Count[Number], Lag_Records_Maximum);
	for (__int32 Age = 0; Age < Count; ++Age)
	{
		const auto& Record = Lag_Records[Number][(Lag_Records_Newest[Number] - Age + Lag_Records_Maximum) % Lag_Records_Maximum];
		if (Boost_Combat_Policy::On_Shot_Record_Eligible(true, Record.Shot, Record.Choked_Ticks)
			&& Valid(Record.Simulation_Time) == 1)
			return true;
		if (Record.Break != 0) break;
	}
	return false;
}

// r12.9 (Aim_Height_Adaptive): the height of the head point for this enemy and this pitch of his bones. Arm 0 is the
// configured Aim_Height, so nothing changes until his results have moved the learner (Aim_Height_Arms.hpp).
inline float Aim_Height_Value(__int32 Player, float Pitch)
{
	const float Configured = Interface_Aim_Height.Floating_Point;
	if (Unarmed_Target(Player)) return .5f;
	if (Interface_Aim_Height_Adaptive.Integer != 1) return Configured;
	return Aim_Height_Arms::Height(Aim_Height_Learner.Arm(Player, Aim_Height_Arms::Class_Of(Pitch)), Configured);
}

inline Head_Point_Policy Aim_Head_Policy(int player, float pitch, bool adaptive)
{
    Head_Point_Policy policy;
    policy.Search = Interface_Head_Point_Search.Integer != 0;
    policy.Pitch_Class = Aim_Height_Arms::Class_Of(pitch);
    policy.Height = adaptive ? Aim_Height_Value(player,pitch) : Aim_Height_Arms::Height(0,Interface_Aim_Height.Floating_Point);
    policy.Arm = adaptive && Interface_Aim_Height_Adaptive.Integer == 1
        ? Aim_Height_Learner.Arm(player,policy.Pitch_Class) : -1;
    // r12.9.15: unarmed (T-pose), the head's center and no height arm to credit (Unarmed_Target.hpp)
    if (Unarmed_Target(player)) { policy.Height = .5f; policy.Arm = -1; }
    return policy;
}

// The result of a record shot aimed with a height arm (Statistics_Finalize_Shot). Only the evidence the resolver angle
// learner already trusts reaches here: a head hit, or a body hit or relevant miss, never a timing or wall miss.
void Aim_Height_Feedback(__int32 Target, __int32 Class, __int32 Arm, bool Head_Hit)
{
	if (Interface_Aim_Height_Adaptive.Integer != 1) return;
	if (Aim_Height_Learner.Learn(Target, Class, Arm, Head_Hit))
	{
		const __int32 Now = Aim_Height_Learner.Arm(Target, Class);
		Statistics_Log("AIM HEIGHT -> #%d %s | now arm %d (%.2f) | arm 0 %.0f/%.0f, arm 1 %.0f/%.0f, arm 2 %.0f/%.0f head hits of results | adapts to this enemy, estimated from relevant shots",
			Target, Class == 1 ? "looking down" : "level", Now, Aim_Height_Arms::Height(Now, Interface_Aim_Height.Floating_Point),
			Aim_Height_Learner.Heads[Target][Class][0], Aim_Height_Learner.Shots[Target][Class][0], Aim_Height_Learner.Heads[Target][Class][1], Aim_Height_Learner.Shots[Target][Class][1],
			Aim_Height_Learner.Heads[Target][Class][2], Aim_Height_Learner.Shots[Target][Class][2]);
	}
}

struct Lag_Records_Aim_Structure
{
	Head_Point_Choice Head_Point;
	float Point[3];

	float Simulation_Time;

	// Updates between this record and his newest

	__int32 Age;

	__int8 Shot;

	float Damage;

	__int8 Penetrated;

	// Head hit for how many resolver angles (and of how many with any weight)

	__int32 Covered;

	__int32 Total;

	Lag_Record_Structure* Record;

	__int32 Candidate;

	// Which of the head points this is (0: the Aim_Height point), so the shot can credit the height that aimed it
	__int32 Point_Index;
};

struct Lag_Records_Scan_Diagnostics
{
    int Valid_Records = 0;
    int Incompatible_Records = 0;
    int Pose_Searches = 0;
    int Geometry_Options = 0;
    int Coverage_Rejections = 0;
    int World_Blocked = 0;
    int Low_Damage = 0;
    int Budget_Stops = 0;
    int Engine_Disagreements = 0;
    int Extra_Records = 0, Older_Record_Probes = 0;
};

// Head scan over his usable records. Points: the head box of the resolver's angle (high center as Aim_Height, center,
// the 6 faces and 8 corners at Hitscan_Point_Scale). A point counts only if the ray reaches the head first for that
// angle. Safe_Point 1 prefers the point that also hits the head for the most other angles, each weighted by how often
// it hit him (Bruteforce_Adaptive counts); 2 takes only a point that hits it for every angle; 0 takes points in the
// order above. Then he fired in it (Resolver_On_Shot), then newer records. Walls are checked from the best down.
// Valid(Simulation_Time): the server would still move him back to that record (Copy_Command's time window).

template <typename Valid_Type, typename Budget_Type, typename Ray_Type> __int8 Lag_Records_Scan_Head(void* Entity, __int32 Number, float* Eye_Position, void* Local_Player, void* Weapon, __int32 Resolver, Valid_Type Valid, Lag_Records_Aim_Structure* Result, Budget_Type Over_Budget, Ray_Type Make_Ray, Lag_Records_Scan_Diagnostics* Diagnostics = nullptr, int Point_Limit = 16, bool Newest_Only = false, bool On_Shot_Only = false)
{
	if (Diagnostics) ++Diagnostics->Pose_Searches;
    Studio_Model_View Current_Model;
    if (!Current_Model.Read(Entity)) return 0;
	__int32 Count = Lag_Records_Count[Number];

	if (Count == 0)
	{
		return 0;
	}

	struct Option_Structure
	{
		Head_Point_Choice Head_Point;
        float Direction[3];
		float Score;

		float Point[3];

		float Distance;

		__int32 Age;

		__int32 Covered;

		Lag_Record_Structure* Record;

		__int32 Point_Index;
	};

	constexpr __int32 Maximum_Records = Backtrack_Record_Window::Capacity;

	constexpr __int32 Points = 16;

	static Option_Structure Options[Maximum_Records * Points];

	// The pitch his bones are set up with (Update_Animation.hpp: the network value or the pitch arm in use)

	__int32 Option_Count = 0;



	// Safe point weighting (twenty-third round): how much each resolver angle is believed to be his real one, from
	// Bruteforce_Adaptive's counts on him in his current choke context (head-hit rate without the exploration bonus).
	// Before, every angle counted the same, so a point covering two angles that never hit him scored like one covering
	// his two best.

	// A point near the border of a head box is lost to a unit of error (animation, interpolation, his feet yaw a few
	// degrees off): each angle's share counts how many of 4 parallel rays 1.5 units around the ray still enter its head
	// box (plus the ray itself), so the middle of the overlap wins over a corner that just touches all boxes.

	constexpr float Margin_Offset = 1.5f;

    float record_times[Lag_Records_Maximum]{};
    bool compatible[Lag_Records_Maximum]{}, breaks[Lag_Records_Maximum]{};
    for (int age = 0; age < Count && age < Lag_Records_Maximum; ++age)
    {
        const auto& record = Lag_Records[Number][(Lag_Records_Newest[Number] - age + Lag_Records_Maximum) % Lag_Records_Maximum];
        record_times[age] = record.Simulation_Time; breaks[age] = record.Break != 0;
        compatible[age] = record.Model_Header == Current_Model.Header && record.Model_Set == Current_Model.Set_Index
            && Boost_Combat_Policy::Record_Layout_Compatible(record.Angles_Revision,
                Bruteforce_Angles_Revision, Resolver, record.Candidate_Count);
        if (!compatible[age] && Diagnostics) ++Diagnostics->Incompatible_Records;
        if (breaks[age]) break;
    }
    Backtrack_Record_Window window;
    window.Build(record_times, compatible, breaks, Count, Newest_Only || Interface_Backtrack.Integer == 0,
        Combat_Current_Timing.Ideal_Record_Time(), Valid);
    for (int slot = 0; slot < window.Count; ++slot)
    {
        if (slot >= 2 && Over_Budget()) { if (Diagnostics) ++Diagnostics->Budget_Stops; break; }
        const int Age = window.Ages[slot];
        auto* Record = &Lag_Records[Number][(Lag_Records_Newest[Number] - Age + Lag_Records_Maximum) % Lag_Records_Maximum];
        const int Record_Point_Limit = slot >= 2 ? (std::min)(Point_Limit, 2) : Point_Limit;
        if (slot >= 2 && Diagnostics) ++Diagnostics->Extra_Records;
        if (On_Shot_Only && !Boost_Combat_Policy::On_Shot_Record_Eligible(true, Record->Shot, Record->Choked_Ticks)) continue;

		if (Valid(Record->Simulation_Time) == 1)
		{
			if (Diagnostics) ++Diagnostics->Valid_Records;
			float Coverage_Weight = Boost_Combat_Policy::Coverage_Weight(Record->Aim_Pitch);
			float Weights[Lag_Records_Maximum_Candidates];

			{
				__int32 Context = Boost_Combat_Policy::Resolver_Context(Record->Choked_Ticks, Record->Network_Pitch, Record->Movement_Context);

				for (__int32 Candidate = 0; Candidate != Lag_Records_Maximum_Candidates; Candidate += 1)
				{
					Weights[Candidate] = 1.f;

					if (Candidate < Bruteforce_Angles_Count && Candidate < Bruteforce_Maximum_Angles)
					{
						const float Ctx_Shots = Bruteforce_Context_Shots[Number][Context][Candidate];
						Weights[Candidate] = (std::max)(0.01f,
							Bruteforce_Resolver_Mean(Number, Context, Record->Yaw_State, Candidate)
							+ Resolver_Anim_Context_Fade(Record->Candidate_Prior[Candidate], Ctx_Shots, Record->Choked_Ticks));
					}
				}
			}




			// The resolver's head box on this record

			__int32 Head = -1;

			for (__int32 Hitbox_Number = 0; Hitbox_Number != Record->Hitbox_Count; Hitbox_Number += 1)
			{
				if (Record->Group[Hitbox_Number] == 1)
				{
					Head = Hitbox_Number;

					break;
				}
			}

			if (Head != -1)
			{
				float (*Matrix)[4] = Record->Matrix[Resolver][Head];

				float* Minimum = Record->Minimum[Head];

				float* Maximum = Record->Maximum[Head];

				float Center[3] = { (Minimum[0] + Maximum[0]) / 2.f, (Minimum[1] + Maximum[1]) / 2.f, (Minimum[2] + Maximum[2]) / 2.f };

				float Scale = std::clamp(V7_Effective.Scale, 0.f, 1.f);

				if (Interface_Adaptive_Point_Scale.Integer == 1)
				{
					Scale = Boost_Combat_Policy::Adaptive_Point_Scale(Scale, Record->Update_Distance,
						Record->Choked_Ticks, Record->Velocity_Similarity, Age);
				}

				float Extents[3] = { (Maximum[0] - Minimum[0]) / 2.f * Scale, (Maximum[1] - Minimum[1]) / 2.f * Scale, (Maximum[2] - Minimum[2]) / 2.f * Scale };

				auto To_World = [&](float* Local, float* World) -> void
				{
					for (__int32 Axis = 0; Axis != 3; Axis += 1)
					{
						World[Axis] = Matrix[Axis][0] * Local[0] + Matrix[Axis][1] * Local[1] + Matrix[Axis][2] * Local[2] + Matrix[Axis][3];
					}
				};

				for (__int32 Point_Number = 0; Point_Number != Points; Point_Number += 1)
				{
                    if (Point_Number >= Record_Point_Limit) break;
                    if (Point_Number > (Interface_Head_Point_Search.Integer != 0 ? 1 : 0) && Over_Budget())
                    {
                        if (Diagnostics) ++Diagnostics->Budget_Stops;
                        break;
                    }
					float World[3];

					float Local[3] = { Center[0], Center[1], Center[2] };

					float Preference = 0.f;

					if (Point_Number == 0)
					{
                        if (!Head_Vertical_Point(Matrix, Minimum, Maximum,
                            Aim_Height_Value(Number, Record->Aim_Pitch), World)) continue;

						Preference = 3.f;
					}
					else
					{
						if (Point_Number == 1)
						{
							Preference = 2.f;
						}
						else if (Point_Number < 8)
						{
							__int32 Face = Point_Number - 2;

							Local[Face / 2] += (Face % 2 == 0 ? 1.f : -1.f) * Extents[Face / 2];

							Preference = 1.f;
						}
						else
						{
							__int32 Corner = Point_Number - 8;

							Local[0] += ((Corner & 1) == 0 ? 1.f : -1.f) * Extents[0];

							Local[1] += ((Corner & 2) == 0 ? 1.f : -1.f) * Extents[1];

							Local[2] += ((Corner & 4) == 0 ? 1.f : -1.f) * Extents[2];
						}

						To_World(Local, World);
					}

					float Direction[3] = { World[0] - Eye_Position[0], World[1] - Eye_Position[1], World[2] - Eye_Position[2] };

					float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

					if (Length < 1.f)
					{
						continue;
					}

					Direction[0] /= Length;

					Direction[1] /= Length;

					Direction[2] /= Length;
                    if (Interface_Head_Point_Search.Integer != 0 && !Make_Ray(World,Direction)) continue;

                    Head_Point_Choice Choice;
                    if (!Head_Point_Make(Matrix,Minimum,Maximum,World,Choice) && Interface_Head_Point_Search.Integer != 0) continue;
                    Choice.Point_Index = Point_Number; Choice.Yaw = Resolver; Choice.Path = Head_Point_Path::Record;
                    if (Point_Number == 0)
                    {
                        const auto policy = Aim_Head_Policy(Number,Record->Aim_Pitch,true);
                        Choice.Height = policy.Height; Choice.Height_Arm = policy.Arm; Choice.Pitch_Class = policy.Pitch_Class;
                    }
                    else if (Point_Number == 1) Choice.Height = .5f;

					float Distance;

					if (Lag_Records_First_Group(Record, Resolver, Eye_Position, Direction, &Distance) != 1)
					{
						continue;
					}

					__int32 Covered = 0;

					// Two directions across the ray, for the margin rays

					float Across[2][3];

					{
						float Side[3] = { Direction[1], -Direction[0], 0.f };

						float Side_Length = __builtin_sqrtf(Side[0] * Side[0] + Side[1] * Side[1]);

						if (Side_Length < 1e-4f)
						{
							Side[0] = 1.f;

							Side[1] = 0.f;

							Side_Length = 1.f;
						}

						for (__int32 Axis = 0; Axis != 3; Axis += 1)
						{
							Across[0][Axis] = Side[Axis] / Side_Length;
						}

						Across[1][0] = Direction[1] * Across[0][2] - Direction[2] * Across[0][1];

						Across[1][1] = Direction[2] * Across[0][0] - Direction[0] * Across[0][2];

						Across[1][2] = Direction[0] * Across[0][1] - Direction[1] * Across[0][0];
					}

					float Expected = 0.f;

					float Weight_Total = 0.f;

					for (__int32 Candidate = 0; Candidate != Record->Candidate_Count; Candidate += 1)
					{
						float Weight = Record->Candidate_Count == 1 ? 1.f : Weights[Candidate];

						Weight_Total += Weight;

						float Unused;

						if (Candidate == Resolver || Lag_Records_First_Group(Record, Candidate, Eye_Position, Direction, &Unused) == 1)
						{
							Covered += 1;

							__int32 Inside = 1;

							for (__int32 Ray = 0; Ray != 4; Ray += 1)
							{
								float Sign = (Ray & 1) == 0 ? Margin_Offset : -Margin_Offset;

								float Shifted[3] =
								{
									Eye_Position[0] + Across[Ray / 2][0] * Sign,

									Eye_Position[1] + Across[Ray / 2][1] * Sign,

									Eye_Position[2] + Across[Ray / 2][2] * Sign
								};

								Inside += Lag_Records_Ray_Box(Shifted, Direction, Record->Matrix[Candidate][Head], Minimum, Maximum) >= 0.f;
							}

							Expected += Weight * Inside / 5.f;
						}
					}

					if (Weight_Total > 0.f)
					{
						Expected /= Weight_Total;
					}

					if (V7_Effective.Coverage == 2 && Covered != Record->Candidate_Count)
					{
						if (Diagnostics) ++Diagnostics->Coverage_Rejections;
						continue;
					}

					Option_Structure* Option = &Options[Option_Count];

					Option_Count += 1;
                    if (Diagnostics) ++Diagnostics->Geometry_Options;

					// Safe_Point 0: the points in order, as before (no coverage term). Forty-fourth round: the coverage
					// counts by his pitch (Boost_Combat_Policy::Coverage_Weight: not at all looking down, fully level)

					Option->Score = Boost_Combat_Policy::Record_Score_Weighted(Preference, V7_Effective.Coverage == 0 ? 0.f : Expected * Coverage_Weight, Age,
						Interface_Resolver_On_Shot.Integer == 1 && Record->Shot == 1);
                    if (Interface_Head_Point_Search.Integer != 0)
                        Option->Score = Boost_Combat_Policy::Record_Score_Weighted(0.f,Expected,Age,
                            Interface_Resolver_On_Shot.Integer == 1 && Record->Shot == 1);
                    Choice.Score = Expected;
                    Option->Head_Point = Choice;
                    std::copy(Direction,Direction+3,Option->Direction);

					Byte_Manager::Copy_Bytes(1, Option->Point, sizeof(Option->Point), World);

					Option->Distance = Distance;

					Option->Age = Age;

					Option->Covered = Covered;

					Option->Record = Record;

					Option->Point_Index = Point_Number;
				}
			}
		}

	}

	if (Option_Count == 0)
	{
		return 0;
	}

	std::sort(Options, &Options[Option_Count], [](const Option_Structure& X, const Option_Structure& Y) -> bool
    {
        return Backtrack_Option_Before(X.Score, X.Head_Point.Clearance, X.Age, X.Point_Index,
            Y.Score, Y.Head_Point.Clearance, Y.Age, Y.Point_Index, Interface_Head_Point_Search.Integer != 0);
    });

	// Walls: from the best option down, at most 8 penetration checks

    int option_ages[Maximum_Records * Points];
    for (int i = 0; i < Option_Count; ++i) option_ages[i] = Options[i].Age;
    Backtrack_Probe_Order probe_order;
    probe_order.Build(option_ages, Option_Count, window);
	for (__int32 Option_Number = 0; Option_Number != probe_order.Count; Option_Number += 1)
	{
		if (Option_Number > (Interface_Head_Point_Search.Integer != 0 ? 1 : 0) && Over_Budget())
        {
            if (Diagnostics) ++Diagnostics->Budget_Stops;
            break;
        }
		Option_Structure* Option = &Options[probe_order.Indices[Option_Number]];
        if (Option->Age > 0 && Diagnostics) ++Diagnostics->Older_Record_Probes;

		float Direction[3] = { Option->Point[0] - Eye_Position[0], Option->Point[1] - Eye_Position[1], Option->Point[2] - Eye_Position[2] };

		float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

		Direction[0] /= Length;

		Direction[1] /= Length;

		Direction[2] /= Length;
        if (Interface_Head_Point_Search.Integer != 0) std::copy(Option->Direction,Option->Direction+3,Direction);

		__int32 Unused_Group;

		__int8 Penetrated;

		float Damage = Autowall_Damage(Eye_Position, Direction, Local_Player, Weapon, Entity, &Unused_Group, &Penetrated, max(Option->Distance, 1.f));

		if (Damage <= 0.f)
		{
            if (Diagnostics) ++Diagnostics->World_Blocked;
			continue;
		}

		if (Penetrated == 1 && Interface_Autowall.Integer == 0)
		{
            if (Diagnostics) ++Diagnostics->World_Blocked;
			continue;
		}

		Damage = Autowall_Apply_Armor(Damage * Autowall_Hitgroup_Multiplier(1), 1, Weapon, Entity);

		if (Penetrated == 1 && Damage < Autowall_Required_Damage(Entity))
		{
            if (Diagnostics) ++Diagnostics->Low_Damage;
			continue;
		}

		Byte_Manager::Copy_Bytes(1, Result->Point, sizeof(Result->Point), Option->Point);

		Result->Simulation_Time = Option->Record->Simulation_Time;

		Result->Age = Option->Age;

		Result->Shot = Option->Record->Shot;

		Result->Damage = Damage;

		Result->Penetrated = Penetrated;

		Result->Covered = Option->Covered;

		Result->Total = Option->Record->Candidate_Count;

		Result->Record = Option->Record;

		Result->Candidate = Resolver;

		Result->Point_Index = Option->Point_Index;
        Result->Head_Point = Option->Head_Point;

		return 1;
	}

	return 0;
}

// After the spread compensation: the real bullet direction must still reach the head first on that record

__int8 Lag_Records_Verify(Lag_Records_Aim_Structure* Aim, float* Eye_Position, float* Direction)
{
	float Distance;

	return Lag_Records_First_Group(Aim->Record, Aim->Candidate, Eye_Position, Direction, &Distance) == 1;
}

#include "../prediction/Prediction_Poses.hpp"
