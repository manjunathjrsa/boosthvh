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

constexpr __int32 Lag_Records_Maximum = 12;

#include "../core/Frame_Work.hpp"
unsigned int Combat_Bone_Generation = 0, Combat_Bone_Reused = 0, Combat_Bone_Misses = 0;
unsigned int Combat_Optional_Skips = 0, Combat_Bone_Trims = 0;
Combat_Bone_Cache<> Combat_Bone_Caches[65];
void Combat_Bones_Begin_Command() { ++Combat_Bone_Generation; }

constexpr __int32 Lag_Records_Maximum_Candidates = 8;

constexpr __int32 Lag_Records_Maximum_Hitboxes = 24;

unsigned int Lag_Records_Build_Serial = 0;
unsigned int Lag_Records_Builds, Lag_Records_Bone_Calls, Lag_Records_Bone_Failures;

struct Lag_Record_Structure
{
	unsigned int Build_Serial;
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
    unsigned int Candidate_Mask;
    float Shot_Confidence;
    float Behavior_Confidence;

	float Candidate_Angle[Lag_Records_Maximum_Candidates];

	float Matrix[Lag_Records_Maximum_Candidates][Lag_Records_Maximum_Hitboxes][3][4];
};

Lag_Record_Structure Lag_Records[65][Lag_Records_Maximum];

__int32 Lag_Records_Newest[65];

__int32 Lag_Records_Count[65];

float Lag_Records_Last_Simulation_Time[65];

// Real_Time of the last stored record, for Resolver_On_Shot

float Lag_Records_Last_Real_Time[65];
unsigned int Lag_Records_Probe_Cursor[65];
Combat_Probe_History Lag_Records_Probe_History[65];

// Self-check, so nothing has to be set by hand: each record shot at his newest update is also traced with the game's
// own trace, which uses the bones the game has for him now (the resolver's angle). Both must name the head. After 30
// such checks, under 80% agreement means the record math doesn't fit this game: the record path switches itself off
// for the rest of the session and the aimbot uses the old path only. Logged once.

__int32 Lag_Records_Check_Total;

__int32 Lag_Records_Check_Agree;

__int8 Lag_Records_Auto_Off;

void Lag_Records_On_Check(__int8 Agree)
{
	if (Lag_Records_Auto_Off == 1)
	{
		return;
	}

	Lag_Records_Check_Total += 1;

	Lag_Records_Check_Agree += Agree;

	if (Lag_Records_Check_Total >= 30 && Lag_Records_Check_Agree < Lag_Records_Check_Total * 0.8f)
	{
		Lag_Records_Auto_Off = 1;

		wprintf(L"[ - ] Lag records -> off (hitbox check agreed %d of %d)\n", Lag_Records_Check_Agree, Lag_Records_Check_Total);

		Statistics_Log("LAG RECORDS -> off by itself: my hitbox check agreed with the game's trace %d of %d times; Backtrack and Safe_Point stay off this session, the old aim path is used", Lag_Records_Check_Agree, Lag_Records_Check_Total);
	}
}

void Lag_Records_Clear()
{
    Lag_Records_Builds = Lag_Records_Bone_Calls = Lag_Records_Bone_Failures = 0;
	// A new map/server starts a fresh validation sample.
	Lag_Records_Check_Total = 0;
	Lag_Records_Check_Agree = 0;
	Lag_Records_Auto_Off = 0;

	__builtin_memset(Lag_Records_Count, 0, sizeof(Lag_Records_Count));

	__builtin_memset(Lag_Records_Newest, 0, sizeof(Lag_Records_Newest));

	__builtin_memset(Lag_Records_Last_Simulation_Time, 0, sizeof(Lag_Records_Last_Simulation_Time));

	__builtin_memset(Lag_Records_Last_Real_Time, 0, sizeof(Lag_Records_Last_Real_Time));
    __builtin_memset(Lag_Records_Probe_Cursor, 0, sizeof(Lag_Records_Probe_Cursor));
    for (auto& history : Lag_Records_Probe_History) history = {};
}

void Lag_Records_Reset_Player(int Number)
{
	if (Number <= 0 || Number >= 65) return;
	Lag_Records_Count[Number] = 0;
	Lag_Records_Newest[Number] = 0;
	Lag_Records_Last_Simulation_Time[Number] = 0.f;
	Lag_Records_Last_Real_Time[Number] = 0.f;
    Lag_Records_Probe_Cursor[Number] = 0;
    Lag_Records_Probe_History[Number] = {};
}

int Lag_Records_Current_Age(int number, const Lag_Record_Structure* record) {
    if (number <= 0 || number >= 65 || !record) return -1;
    auto at = [&](int age) -> const Lag_Record_Structure& {
        return Lag_Records[number][(Lag_Records_Newest[number] - age + Lag_Records_Maximum) % Lag_Records_Maximum];
    };
    return Combat_Inference::History_Age(Lag_Records_Count[number],
        [&](int age) { return &at(age) == record; }, [&](int age) { return at(age).Break != 0; });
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
}

#include "../prediction/Animation_Snapshot.hpp"
struct Lag_Records_Pose_Guard : Animation_Pose_Snapshot {
    explicit Lag_Records_Pose_Guard(void* entity) : Animation_Pose_Snapshot(entity, Lag_Records_Animation_State(entity)) {}
};

Combat_Bone_Key Combat_Bones_Key(void* entity, int number) {
    Combat_Bone_Key key;
    const auto address = (unsigned int)entity;
    const auto state = (unsigned int)Lag_Records_Animation_State(entity);
    const auto* globals = *(Global_Variables_Structure**)607726732;
    key.Entity = address; key.State = state; key.Generation = Combat_Bone_Generation;
    key.Session = V7_Session; key.Epoch = V7_Model_Epoch[number]; key.Revision = Bruteforce_Angles_Revision;
    key.Simulation = Players_Data[number].Update_Simulation_Time;
    key.Time = globals->Time; key.Frame_Time = globals->Frame_Time;
    key.Sequence = *(int*)(address + 0x634); key.Playback = *(float*)(address + 0x48c);
    if (state) { key.Feet = *(float*)(state + 64); key.State_Yaw = *(float*)(state + 24); }
    __builtin_memcpy(key.Poses, (void*)(address + 0x518), sizeof(key.Poses));
    __builtin_memcpy(key.Eye, (void*)(address + 4124), sizeof(key.Eye));
    __builtin_memcpy(key.Origin, (void*)(address + 668), sizeof(key.Origin));
    return key;
}

__int8 Lag_Records_Setup_Bones(void* Entity, float (*Bones)[3][4])
{
	const int number = *(int*)((unsigned int)Entity + 80);
    const bool can_cache = number > 0 && number < 65;
    const auto key = can_cache ? Combat_Bones_Key(Entity, number) : Combat_Bone_Key{};
    if (can_cache && Combat_Bone_Caches[number].Find(key, Bones)) {
        // This cache owns matrices for our geometry only. Native ray traces
        // must rebuild their own cache if another candidate last populated it.
        Lag_Records_Force_Bones(Entity);
        ++Combat_Bone_Reused; return 1;
    }
    ++Combat_Bone_Misses;
	Lag_Records_Force_Bones(Entity);

	using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);

    ++Lag_Records_Bone_Calls;
    const auto Ready = Setup_Bones_Type(604209888)((void*)((unsigned __int32)Entity + 4), Bones, 128, Studio_Bones_Hitbox, (*(Global_Variables_Structure**)607726732)->Time);
    if (!Ready) ++Lag_Records_Bone_Failures;
    else if (can_cache && key.Matches(Combat_Bones_Key(Entity, number))) Combat_Bone_Caches[number].Store(key, Bones);
    return Ready;
}

// The resolver handles him: the same test as Redirected_Compute_Torso_Rotation

__int8 Lag_Records_Resolved(void* Entity, __int32 Number)
{
	return Interface_Bruteforce.Integer == 1 && Players_Data[Number].Priority != -2 && *(void**)Entity == (void*)607350148 && Lag_Records_Animation_State(Entity) != nullptr;
}

int Lag_Records_Build_Primary(int number, int count) {
    const auto& player = Players_Data[number];
    if (Interface_Resolver_No_Choke.Integer && player.No_Choke_Streak >=
        Boost_Combat_Policy::No_Choke_Commands_Needed((*(Global_Variables_Structure**)607726732)->Interval_Per_Tick))
        for (int c = 0; c < count; ++c) if (Bruteforce_Angles[c] == 0.f) return c;
    if (player.Memory_Tolerance)
        for (int c = 0; c < count; ++c) if (Bruteforce_Angles[c] == player.Memorized_Y) return c;
    return std::clamp(player.Shots_Fired, 0, count - 1);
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

	// A simulation clock rewind starts a new record history even when the slot stays active.
	if (Lag_Records_Count[Number] != 0 && Player_Data->Update_Simulation_Time < Lag_Records_Last_Simulation_Time[Number])
	{
		Lag_Records_Reset_Player(Number);
	}

    Studio_Model_View Model;
    if (!Model.Read(Entity)) return;
    bool Refresh = Lag_Records_Count[Number] != 0 && Player_Data->Update_Simulation_Time == Lag_Records_Last_Simulation_Time[Number];
    if (Refresh)
    {
        const auto& Latest = Lag_Records[Number][Lag_Records_Newest[Number]];
        const float Wanted = Pitch_Arm_Candidate(Player_Data->Network_Pitch, Pitch_Arm_Current(Player_Data));
        const int Expected_Count = Lag_Records_Resolved(Entity, Number) ? min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates) : 1;
        if (Latest.Model_Header == Model.Header && Latest.Model_Set == Model.Set_Index
            && Latest.Angles_Revision == Bruteforce_Angles_Revision && Latest.Candidate_Count == Expected_Count
            && __builtin_fabsf(Latest.Aim_Pitch - Wanted) < .01f
            && (Latest.Candidate_Mask & (1u << Lag_Records_Build_Primary(Number, Expected_Count)))
            && (V7_Effective.Coverage == 2 ? Latest.Candidate_Mask == ((1u << Expected_Count) - 1u)
                : __builtin_popcount(Latest.Candidate_Mask) >= (std::min)(3, Expected_Count)
                    || Combat_Frame_Work.Exhausted(Statistics_Perf_Now()))) return;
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

	int Primary = Resolved ? Lag_Records_Build_Primary(Number, Record->Candidate_Count) : 0;
    const int Context = Boost_Combat_Policy::Resolver_Context(Player_Data->Choked_Ticks,
        Player_Data->Network_Pitch, Player_Data->Movement_Context);
    int Best = -1; float Best_Mean = -1.f;
    for (int c = 0; c < Record->Candidate_Count; ++c) if (c != Primary) {
        const float mean = Bruteforce_Resolver_Mean(Number, Context, Player_Data->Yaw_State, c);
        if (mean > Best_Mean) { Best_Mean = mean; Best = c; }
    }
    Record->Candidate_Mask = Combat_Inference::Candidate_Mask(Record->Candidate_Count, Primary, Best,
        (Lag_Records_Newest[Number] + Number) % Record->Candidate_Count, V7_Effective.Coverage == 2);
    int Build_Order[8];
    const int Build_Count = Combat_Bone_Order(Record->Candidate_Mask, Record->Candidate_Count, Primary, Best, Build_Order);
    Record->Candidate_Mask = 0;
    for (int c = 0; c < Record->Candidate_Count; ++c) Record->Candidate_Angle[c] = Resolved ? Bruteforce_Angles[c] : 0.f;
    Lag_Records_Pose_Guard Pose_Guard(Entity);
    static float Bones[128][3][4];

	__int8 Complete = 1;

	for (int built = 0; built < Build_Count; ++built)
	{
        if (!Combat_Bone_Build_Allowed(built, V7_Effective.Coverage == 2,
            Combat_Frame_Work.Exhausted(Statistics_Perf_Now()))) { ++Combat_Bone_Trims; break; }
        const int Candidate = Build_Order[built];
        Pose_Guard.Restore();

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

        Record->Candidate_Mask |= 1u << Candidate;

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

	Pose_Guard.Restore();

	Lag_Records_Force_Bones(Entity);

	if (Complete == 0)
	{
		return;
	}

	Record->Build_Serial = ++Lag_Records_Build_Serial;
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
    if (!Refresh) Bruteforce_Yaw_Track[Number].Observe(Player_Data->Observed_Yaw, Player_Data->Update_Simulation_Time);
    Record->Behavior_Confidence = Bruteforce_Yaw_Track[Number].Confidence();
    Record->Update_Distance = Player_Data->Update_Distance;
    Record->Velocity_Similarity = Player_Data->Velocity_Similarity;

	Record->Real_Time = Refresh ? Lag_Records[Number][Index].Real_Time : Real_Time;

	Byte_Manager::Copy_Bytes(1, Record->Origin, sizeof(Record->Origin), Player_Data->Update_Origin);

	Record->Break = Refresh ? Lag_Records[Number][Index].Break : Player_Data->Record_Break_Pending;

	if (!Refresh) Player_Data->Record_Break_Pending = 0;

	// His weapon_fire came after the record before this one, and only just now: it came with this update

	Record->Shot = Refresh ? Lag_Records[Number][Index].Shot : 0;
    Record->Shot_Confidence = Refresh ? Lag_Records[Number][Index].Shot_Confidence : 0.f;

	if (!Refresh && Player_Data->Fire_Real_Time > Lag_Records_Last_Real_Time[Number])
	{
		if (Real_Time >= Player_Data->Fire_Real_Time && Real_Time - Player_Data->Fire_Real_Time < 0.1f)
		{
			Record->Shot = 1;
            // Arrival identifies an interval, not an exact simulated firing pose.
            const float interval = (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick;
            Record->Shot_Confidence = Player_Data->Choked_Ticks == 0
                && Real_Time - Lag_Records_Last_Real_Time[Number] <= interval * 2.f
                && Real_Time - Player_Data->Fire_Real_Time <= interval ? .8f : .35f;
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
    ++Lag_Records_Builds;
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

// Distance along the ray to where it enters the box (0 if it starts inside), or -1 if it misses.
// Bone matrix rows: world[i] = M[i][0..2] . local + M[i][3], so local[j] = sum over i of M[i][j] * (world[i] - M[i][3]).

float Lag_Records_Ray_Box(float* Start, float* Direction, float (*Matrix)[4], float* Minimum, float* Maximum)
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

		Enter = max(Enter, Near);

		Exit = min(Exit, Far);

		if (Enter > Exit)
		{
			return -1.f;
		}
	}

	if (Exit < 0.f)
	{
		return -1.f;
	}

	return max(Enter, 0.f);
}

// The hitgroup the ray reaches first on this record with this resolver angle (-1: none), and how far away it is

__int32 Lag_Records_First_Group(Lag_Record_Structure* Record, __int32 Candidate, float* Start, float* Direction, float* Distance)
{
	if (Candidate < 0 || Candidate >= Record->Candidate_Count || !(Record->Candidate_Mask & (1u << Candidate))) return -1;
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

// An update newer than his newest stored record is waiting to be built (record maintenance accounting, v7.6.24)

bool Lag_Records_Pending(__int32 Number)
{
    if (Number <= 0 || Number >= 65 || Players_Data[Number].Updated == 0) return false;
    return Lag_Records_Count[Number] == 0 || Players_Data[Number].Update_Simulation_Time != Lag_Records_Last_Simulation_Time[Number];
}

bool Lag_Records_Head_First(Lag_Record_Structure* record, int candidate, float* start, float* direction, float* distance)
{
    if (candidate < 0 || candidate >= record->Candidate_Count || !(record->Candidate_Mask & (1u << candidate))) return false;
    return Combat_Head_First(record->Hitbox_Count,
        [&](int index) { return record->Group[index]; },
        [&](int index) { return Lag_Records_Ray_Box(start, direction, record->Matrix[candidate][index],
            record->Minimum[index], record->Maximum[index]); }, *distance);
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
		return Player_Data->Shots_Fired < Count ? Player_Data->Shots_Fired : -1;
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

// v7.6.6: the head point a record shot aims at first (Lag_Records_Scan_Head point 0: the resolver's head box, its high
// center at Aim_Height) on his newest record, as an offset from that record's origin. Led shots carry it to his
// predicted feet instead of the live model's head center. All logs to 25 Nov: led head shots whose prediction put his
// feet within 10 units of the real ones hit the head 0 of 174 times (75 body hits), while record shots on the same
// lag-breaking players hit it about 10% (NIGHT1717 25 Nov: 4 of 38). Returns 0 when the newest record isn't his last
// update or doesn't fit this model.

__int8 Lag_Records_Newest_Head_Offset(void* Entity, __int32 Number, float* Offset, __int32* Candidate_Used)
{
	if (Number <= 0 || Number >= 65 || Lag_Records_Count[Number] == 0 || Lag_Records_Auto_Off == 1)
	{
		return 0;
	}

	Lag_Record_Structure* Record = &Lag_Records[Number][Lag_Records_Newest[Number]];

	if (Record->Simulation_Time != Players_Data[Number].Update_Simulation_Time || Record->Hitbox_Count <= 0)
	{
		return 0;
	}

	__int8 Override;

	__int32 Resolver = Lag_Records_Resolver_Index(Entity, Number, &Override);

	if (Resolver < 0)
	{
		Resolver = 0;
	}

	if (Resolver >= Record->Candidate_Count || !(Record->Candidate_Mask & (1u << Resolver)) || !Boost_Combat_Policy::Record_Layout_Compatible(Record->Angles_Revision, Bruteforce_Angles_Revision, Resolver, Record->Candidate_Count))
	{
		return 0;
	}

	Studio_Model_View Model;

	if (!Model.Read(Entity) || Record->Model_Header != Model.Header || Record->Model_Set != Model.Set_Index)
	{
		return 0;
	}

	__int32 Head = -1;

	for (__int32 Hitbox_Number = 0; Hitbox_Number != Record->Hitbox_Count; Hitbox_Number += 1)
	{
		if (Record->Group[Hitbox_Number] == 1)
		{
			Head = Hitbox_Number;

			break;
		}
	}

	if (Head == -1)
	{
		return 0;
	}

	float (*Matrix)[4] = Record->Matrix[Resolver][Head];

	float* Minimum = Record->Minimum[Head];

	float* Maximum = Record->Maximum[Head];

	auto To_World = [&](const float* Local, float* World) -> void
	{
		for (__int32 Axis = 0; Axis != 3; Axis += 1)
		{
			World[Axis] = Matrix[Axis][0] * Local[0] + Matrix[Axis][1] * Local[1] + Matrix[Axis][2] * Local[2] + Matrix[Axis][3];
		}
	};

	float Z_Minimum = 1e30f;

	float Z_Maximum = -1e30f;

	for (__int32 Corner = 0; Corner != 8; Corner += 1)
	{
		float Local[3] = { (Corner & 1) == 0 ? Minimum[0] : Maximum[0], (Corner & 2) == 0 ? Minimum[1] : Maximum[1], (Corner & 4) == 0 ? Minimum[2] : Maximum[2] };

		float World[3];

		To_World(Local, World);

		Z_Minimum = min(Z_Minimum, World[2]);

		Z_Maximum = max(Z_Maximum, World[2]);
	}

	float Center[3] = { (Minimum[0] + Maximum[0]) / 2.f, (Minimum[1] + Maximum[1]) / 2.f, (Minimum[2] + Maximum[2]) / 2.f };

	float World[3];

	To_World(Center, World);

	World[2] = Z_Minimum + (Z_Maximum - Z_Minimum) * std::clamp(Interface_Aim_Height.Floating_Point, 0.f, 1.f);

	// v7.6.12: inside the box even when his head is tilted (Boost_Combat_Policy::Head_Point_Height_Inside)

	World[2] = Boost_Combat_Policy::Head_Point_Height_Inside(Matrix, Minimum, Maximum, World[2]);

	for (__int32 Axis = 0; Axis != 3; Axis += 1)
	{
		Offset[Axis] = World[Axis] - Record->Origin[Axis];
	}

	*Candidate_Used = Resolver;

	return 1;
}

struct Lag_Records_Aim_Structure
{
    float Utility;
    float Pose_Quality;
    float Yield_Quality;
    float Expected_Coverage, Margin;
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
    int Yield_Rejections = 0;
};

// Shared by point ranking and the final compensated ray. Cached point damage
// cannot establish that the serialized bullet still clears a nearby wall edge.
bool Lag_Records_Head_Path(float* eye, float* direction, void* local, void* weapon, void* entity,
    float distance, float& damage, __int8& penetrated, Lag_Records_Scan_Diagnostics* diagnostics, float pitch, int yaw)
{
    if (!Combat_Angle_Finite(distance) || distance < 0.f) return false;
    __int32 unused_group = 0;
    damage = Autowall_Damage(eye, direction, local, weapon, entity, &unused_group, &penetrated, max(distance, 1.f));
    if (!Combat_Angle_Finite(damage) || damage <= 0.f || (penetrated == 1 && Interface_Autowall.Integer == 0))
    {
        if (diagnostics) ++diagnostics->World_Blocked;
        return false;
    }
    damage = Autowall_Apply_Armor(damage * Autowall_Hitgroup_Multiplier(1), 1, weapon, entity);
    if (!Combat_Angle_Finite(damage) || damage <= 0.f) return false;
    float effective_damage = damage;
    const int number = *(int*)((unsigned int)entity + 80);
    if (Interface_Bruteforce_Adaptive.Integer != 0)
        if (auto* learned = Weapon_Aim_Results.Find(Current_Weapon_Aim_Key,number))
            effective_damage = learned->Shot_Yield.Effective_Damage(pitch,penetrated != 0,damage,yaw);
    if (penetrated == 1 && (effective_damage < Autowall_Required_Damage(entity)
        || Autowall_Wall_Shot_Trusted(damage, distance) == 0))
    {
        if (diagnostics && damage >= Autowall_Required_Damage(entity) && effective_damage < Autowall_Required_Damage(entity))
            ++diagnostics->Yield_Rejections;
        if (diagnostics) ++diagnostics->Low_Damage;
        return false;
    }
    return true;
}

// Head scan over his usable records. Points: the head box of the resolver's angle (high center as Aim_Height, center,
// the 6 faces and 8 corners at Hitscan_Point_Scale). A point counts only if the ray reaches the head first for that
// angle. Safe_Point 1 prefers the point that also hits the head for the most other angles, each weighted by how often
// it hit him (Bruteforce_Adaptive counts); 2 takes only a point that hits it for every angle; 0 takes points in the
// order above. Then he fired in it (Resolver_On_Shot), then newer records. Walls are checked from the best down.
// Valid(Simulation_Time): the server would still move him back to that record (Copy_Command's time window).

template <typename Valid_Type, typename Budget_Type> __int8 Lag_Records_Scan_Head(void* Entity, __int32 Number, float* Eye_Position, void* Local_Player, void* Weapon, __int32 Resolver, Valid_Type Valid, Lag_Records_Aim_Structure* Result, Budget_Type Over_Budget, Lag_Records_Scan_Diagnostics* Diagnostics = nullptr, int Point_Limit = 16)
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
		float Score;
        float Coverage, Margin;

		float Point[3];

		float Distance;

		__int32 Age;

		__int32 Covered;

        float Pose_Quality;

		Lag_Record_Structure* Record;
	};

	// Search three informative records from the valid history, never across a break.
	constexpr __int32 Maximum_Records = 3;

	constexpr __int32 Points = 16;

	static Option_Structure Options[Maximum_Records * Points];

	// The pitch his bones are set up with (Update_Animation.hpp: the network value or the pitch arm in use)

	__int32 Option_Count = 0;


	__int32 Records_Used = 0;

	// Safe point weighting (twenty-third round): how much each resolver angle is believed to be his real one, from
	// Bruteforce_Adaptive's counts on him in his current choke context (head-hit rate without the exploration bonus).
	// Before, every angle counted the same, so a point covering two angles that never hit him scored like one covering
	// his two best.

	// A point near the border of a head box is lost to a unit of error (animation, interpolation, his feet yaw a few
	// degrees off): each angle's share counts how many of 4 parallel rays 1.5 units around the ray still enter its head
	// box (plus the ray itself), so the middle of the overlap wins over a corner that just touches all boxes.

	constexpr float Margin_Offset = 1.5f;

	// Cheap pass across every valid record; keep newest plus informative history.
    struct Ranked { int Age; float Score; } Ranked_Records[Lag_Records_Maximum];
    int Ranked_Count = 0;
    for (int age = 0; age < Count; ++age) {
        auto& r = Lag_Records[Number][(Lag_Records_Newest[Number] - age + Lag_Records_Maximum) % Lag_Records_Maximum];
        if (age && !Interface_Backtrack.Integer) break;
        if (r.Model_Header == Current_Model.Header && r.Model_Set == Current_Model.Set_Index
            && Boost_Combat_Policy::Record_Layout_Compatible(r.Angles_Revision, Bruteforce_Angles_Revision, Resolver, r.Candidate_Count)
            && (r.Candidate_Mask & (1u << Resolver)) && Valid(r.Simulation_Time))
            Ranked_Records[Ranked_Count++] = {age, Combat_Inference::Record_Rank(age,
                Interface_Resolver_On_Shot.Integer && r.Shot, r.Shot_Confidence, r.Velocity_Similarity,
                r.Choked_Ticks, r.Behavior_Confidence)};
        if (r.Break) break;
    }
    std::sort(Ranked_Records, Ranked_Records + Ranked_Count, [](const Ranked& a, const Ranked& b) { return a.Score > b.Score; });
    for (int ranked = 0; ranked < Ranked_Count && Records_Used < Maximum_Records; ++ranked)

	{
        if (ranked > 0 && Over_Budget()) { if (Diagnostics) ++Diagnostics->Budget_Stops; break; }
		const int Age = Ranked_Records[ranked].Age;
        Lag_Record_Structure* Record = &Lag_Records[Number][(Lag_Records_Newest[Number] - Age + Lag_Records_Maximum) % Lag_Records_Maximum];

		// Backtrack 0: his newest update only

		if (Age > 0 && Interface_Backtrack.Integer == 0)
		{
			break;
		}

		if (Record->Model_Header != Current_Model.Header || Record->Model_Set != Current_Model.Set_Index
            || !Boost_Combat_Policy::Record_Layout_Compatible(Record->Angles_Revision,
			Bruteforce_Angles_Revision, Resolver, Record->Candidate_Count))
		{
			if (Diagnostics) ++Diagnostics->Incompatible_Records;
			if (Record->Break == 1) break;
			continue;
		}

		if (Valid(Record->Simulation_Time) == 1)
		{
			if (Diagnostics) ++Diagnostics->Valid_Records;
			float Coverage_Weight = Boost_Combat_Policy::Coverage_Weight(Record->Aim_Pitch);
			float Weights[Lag_Records_Maximum_Candidates];
            float Pending[Lag_Records_Maximum_Candidates]{}, Context_Pending[Lag_Records_Maximum_Candidates]{};

			{
				__int32 Context = Boost_Combat_Policy::Resolver_Context(Record->Choked_Ticks, Record->Network_Pitch, Record->Movement_Context);
                Bruteforce_Pending_Counts(Number, Context, Pending, Context_Pending, Record->Candidate_Count, Record->Aim_Pitch);

				for (__int32 Candidate = 0; Candidate != Lag_Records_Maximum_Candidates; Candidate += 1)
				{
					Weights[Candidate] = 1.f;

					if (Candidate < Bruteforce_Angles_Count && Candidate < Bruteforce_Maximum_Angles)
					{
						Weights[Candidate] = Bruteforce_Resolver_Mean(Number, Context, Record->Yaw_State, Candidate, Record->Aim_Pitch);
					}
				}
			}


			Records_Used += 1;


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

				// World height of the box, for the Aim_Height point (the aimbot's main head point)

				float Z_Minimum = 1e30f;

				float Z_Maximum = -1e30f;

				for (__int32 Corner = 0; Corner != 8; Corner += 1)
				{
					float Local[3] = { (Corner & 1) == 0 ? Minimum[0] : Maximum[0], (Corner & 2) == 0 ? Minimum[1] : Maximum[1], (Corner & 4) == 0 ? Minimum[2] : Maximum[2] };

					float World[3];

					To_World(Local, World);

					Z_Minimum = min(Z_Minimum, World[2]);

					Z_Maximum = max(Z_Maximum, World[2]);
				}

				for (__int32 Point_Number = 0; Point_Number != Points; Point_Number += 1)
				{
                    if (Point_Number >= Point_Limit) break;
                    if (Point_Number > 0 && Over_Budget())
                    {
                        if (Diagnostics) ++Diagnostics->Budget_Stops;
                        break;
                    }
					float World[3];

					float Local[3] = { Center[0], Center[1], Center[2] };

					float Preference = 0.f;

					if (Point_Number == 0)
					{
						To_World(Local, World);

						World[2] = Z_Minimum + (Z_Maximum - Z_Minimum) * std::clamp(Interface_Aim_Height.Floating_Point, 0.f, 1.f);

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

					float Distance;

					if (!Lag_Records_Head_First(Record, Resolver, Eye_Position, Direction, &Distance))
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
                    float Primary_Margin = 0.f;

					float Weight_Total = 0.f;

					for (__int32 Candidate = 0; Candidate != Record->Candidate_Count; Candidate += 1)
					{
						float Weight = Record->Candidate_Count == 1 ? 1.f : Weights[Candidate];

						Weight_Total += Weight;

						float Unused;

						if ((Record->Candidate_Mask & (1u << Candidate))
                            && (Candidate == Resolver || Lag_Records_Head_First(Record, Candidate, Eye_Position, Direction, &Unused)))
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

								Inside += Lag_Records_Head_First(Record, Candidate, Shifted, Direction, &Unused);
							}

							Expected += Weight * Inside / 5.f;
                            if (Candidate == Resolver) Primary_Margin = Inside / 5.f;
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

					Option->Coverage = Expected; Option->Margin = Primary_Margin;
                    Option->Pose_Quality = Record->Candidate_Count == 1 || Interface_Bruteforce_Adaptive.Integer == 0 ? 1.f
                        : Combat_Inference::Resolver_Quality(Weights[Resolver], Bruteforce_Pooled_Prior(Number), Pending[Resolver]);
                    Option->Score = Boost_Combat_Policy::Record_Score_Weighted(Preference, V7_Effective.Coverage == 0 ? 0.f : Expected * Coverage_Weight, Age,
						Interface_Resolver_On_Shot.Integer == 1 && Record->Shot == 1 && Record->Shot_Confidence >= .75f, Primary_Margin);

					Byte_Manager::Copy_Bytes(1, Option->Point, sizeof(Option->Point), World);

					Option->Distance = Distance;

					Option->Age = Age;

					Option->Covered = Covered;

					Option->Record = Record;
				}
			}
		}

		// Discontinuities were applied before ranking, in chronological order.
	}

	if (Option_Count == 0)
	{
		return 0;
	}

	std::sort(Options, &Options[Option_Count], [](Option_Structure& X, Option_Structure& Y) -> bool { return X.Score > Y.Score; });

	bool Found = false;
    Result->Utility = -1e30f;
    // Walls: from the best option down, at most 8 penetration checks

	for (__int32 Option_Number = 0; Option_Number != min(Option_Count, 8); Option_Number += 1)
	{
		if (Option_Number > 0 && Over_Budget())
        {
            if (Diagnostics) ++Diagnostics->Budget_Stops;
            break;
        }
		Option_Structure* Option = &Options[Option_Number];

		float Direction[3] = { Option->Point[0] - Eye_Position[0], Option->Point[1] - Eye_Position[1], Option->Point[2] - Eye_Position[2] };

		float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

		Direction[0] /= Length;

		Direction[1] /= Length;

		Direction[2] /= Length;

		__int8 Penetrated;
		float Damage;
        if (!Lag_Records_Head_Path(Eye_Position, Direction, Local_Player, Weapon, Entity,
            Option->Distance, Damage, Penetrated, Diagnostics,Option->Record->Aim_Pitch,Resolver)) continue;
        float Yield_Quality = 1.f, Effective_Damage = Damage;
        if (auto* learned = Interface_Bruteforce_Adaptive.Integer != 0 ? Weapon_Aim_Results.Find(Current_Weapon_Aim_Key,Number) : nullptr) {
            Yield_Quality = learned->Shot_Yield.Pose_Factor(Option->Record->Aim_Pitch,Resolver,Penetrated != 0);
            Effective_Damage = learned->Shot_Yield.Effective_Damage(Option->Record->Aim_Pitch,Penetrated != 0,Damage,Resolver);
        }
        const float Utility = Combat_Inference::Shot_Utility(Effective_Damage, Players_Data[Number].Health > 0 ? (float)Players_Data[Number].Health : 100.f,
            V7_Effective.Coverage ? Option->Coverage : 1.f, Option->Margin, 0, false) * Option->Pose_Quality
            * Yield_Quality
            - Option->Age * 1.5f - (Penetrated ? 4.f : 0.f);
        if (Found && Utility <= Result->Utility) continue;
        Found = true; Result->Utility = Utility; Result->Pose_Quality = Option->Pose_Quality;
        Result->Yield_Quality = Yield_Quality;
        Result->Expected_Coverage = Option->Coverage; Result->Margin = Option->Margin;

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
	}

	return Found;
}

// After the spread compensation: the real bullet direction must still reach the head first on that record

__int8 Lag_Records_Verify(Lag_Records_Aim_Structure* Aim, float* Eye_Position, float* Direction,
    void* Local_Player, void* Weapon, void* Entity, Lag_Records_Scan_Diagnostics* Diagnostics = nullptr)
{
	float Distance;
    if (!Lag_Records_Head_First(Aim->Record, Aim->Candidate, Eye_Position, Direction, &Distance)) return 0;
    Aim->Covered = 0;
    for (int Candidate = 0; Candidate < Aim->Record->Candidate_Count; ++Candidate)
    {
        float Unused;
        Aim->Covered += Candidate == Aim->Candidate ||
            Lag_Records_Head_First(Aim->Record, Candidate, Eye_Position, Direction, &Unused);
    }
    if (V7_Effective.Coverage == 2 && Aim->Covered != Aim->Record->Candidate_Count)
    {
        if (Diagnostics) ++Diagnostics->Coverage_Rejections;
        return 0;
    }
    return Lag_Records_Head_Path(Eye_Position, Direction, Local_Player, Weapon, Entity,
        Distance, Aim->Damage, Aim->Penetrated, Diagnostics,Aim->Record->Aim_Pitch,Aim->Candidate);
}

#include "../prediction/Prediction_Poses.hpp"
