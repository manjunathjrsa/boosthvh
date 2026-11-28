// Aimbot: the target scan and the shot. This was the body of the "weapon can fire" block in Redirected_Copy_Command
// (Copy_Command.hpp). v7.6.33 splits the former 1,940-line Aimbot_Scan_And_Fire into the phases of Aimbot_Scan below
// (record/live targets, lag-compensation-breaker forecasts, the wait log, the attack); the moved code is unchanged
// except for its loop exits. What it needs from Copy_Command comes in as members; Send_Packet, Force_Send_Packet and
// In_Attack by reference, because the shot sets them.

// The enemies Copy_Command sorted for this command (was a struct and a static vector inside Copy_Command)

#include "Precision_Tap.hpp"
Precision_Tap Precision_Taps[32];
unsigned int Precision_Tap_Duplicates = 0, Precision_Tap_Attacks = 0;

struct Target_Structure
{
	__int32 Priority;

	void* Self;

	__int32 Tick_Number;

	__int8 Valid;

	float Distance;

	float Value;

	// Target_On_Simulation 3: no fresh update this tick, shooting at his last record (see below)

	__int8 Stale;

	// v7.6.9 (Shoot_Frozen): his simulation time hasn't moved for Shoot_Frozen seconds, so the server isn't running his
	// commands (AirStuck) and keeps him where I see him (Copy_Command.hpp)

	__int8 Frozen;
    bool Threat;
};

std::vector<Target_Structure> Sorted_Target_List;

struct Aimbot_Prepared_Shot {
    void* Entity = nullptr; void* Weapon = nullptr;
    unsigned int Session = 0, Epoch = 0, Build = 0;
    float Eye[3]{}, Time = 0.f;
    int Resolver = -1;
    Lag_Records_Aim_Structure Aim{};
    bool Matches(void* entity, void* weapon, const float* eye, int number, int resolver, float now) const {
        return Entity == entity && Weapon == weapon && Session == V7_Session && Epoch == V7_Model_Epoch[number]
            && Resolver == resolver && Aim.Record && Build == Aim.Record->Build_Serial
            && Aim.Record->Angles_Revision == Bruteforce_Angles_Revision
            && (Aim.Record->Candidate_Mask & (1u << Aim.Candidate))
            && Lag_Records_Current_Age(number, Aim.Record) >= 0
            && Combat_Inference::Prepared_View_Valid(Eye, eye, Time, now);
    }
};
Aimbot_Prepared_Shot Aimbot_Prepared[65];
unsigned int Aimbot_Prepared_Uses = 0, Aimbot_Prepared_Builds = 0;
// v7.6.32: fire-time scans that found a point prepared for that target within 100 ms, and why it was not reused.
// Builds count every cooldown rebuild, so builds against uses never measured reuse.
unsigned int Aimbot_Prepared_Offered = 0, Aimbot_Prepared_Stale = 0, Aimbot_Prepared_Failed_Check = 0;
unsigned int Aimbot_Forecast_Declines = 0;
unsigned int Aimbot_Forecast_Geometry_Rejects=0;
unsigned int Aimbot_Forecast_Range_Rejects=0, Aimbot_Forecast_Clock_Rejects=0;
unsigned int Aimbot_Forecast_Weapon_Range_Rejects=0;
float Aimbot_Last_Forecast_Chance = 0.f, Aimbot_Last_Forecast_Minimum = 0.f;

// Work is bounded independently of record maintenance. Prepares on cooldown;
// firing always revalidates time, model, compensated ray, and current world.
template <typename Valid>
void Aimbot_Prepare(void* local, void* weapon, float now, Valid valid) {
    if (!weapon || V7_Shift.In_Burst || Sorted_Target_List.empty()) return;
    if (Combat_Frame_Work.Exhausted(Statistics_Perf_Now())) { ++Combat_Optional_Skips; return; }
    using Prepare_Data_Type = void*(__thiscall*)(void*);
    Current_Weapon_Aim_Key = (std::uintptr_t)Prepare_Data_Type(604037872)(weapon);
    const double begin = Statistics_Perf_Now();
    auto budget = [&]() { const double time = Statistics_Perf_Now(); return time - begin >= .35 || Combat_Frame_Work.Exhausted(time); };
    float eye[3];
    using Eye_Type = void(__thiscall*)(void*, float*);
    Eye_Type(604058320)(local, eye);
    int visits = 0;
    for (const auto& target : Sorted_Target_List) {
        if (!target.Valid) continue;
        if (visits++ >= 3 || budget()) break;
        const int number = *(int*)((unsigned int)target.Self + 80);
        __int8 override_pose = 0;
        const int resolver = Lag_Records_Resolver_Index(target.Self, number, &override_pose);
        if (resolver < 0 || override_pose) continue;
        auto& prepared = Aimbot_Prepared[number];
        if (prepared.Matches(target.Self, weapon, eye, number, resolver, now) && valid(prepared.Aim.Simulation_Time)) continue;
        Lag_Records_Aim_Structure best{}; bool found = false;
        // Primary first, then one evidence-supported cached alternative.
        for (int pass = 0; pass < 2 && !budget(); ++pass) {
            int candidate = resolver;
            if (pass) {
                const auto& r = Lag_Records[number][Lag_Records_Newest[number]];
                float highest = -1.f; candidate = -1;
                const int context = Boost_Combat_Policy::Resolver_Context(r.Choked_Ticks, r.Network_Pitch, r.Movement_Context);
                for (int c = 0; c < r.Candidate_Count; ++c) if (c != resolver && (r.Candidate_Mask & (1u << c))) {
                    const float mean = Bruteforce_Resolver_Mean(number, context, r.Yaw_State, c, r.Aim_Pitch);
                    if (mean > highest) { highest = mean; candidate = c; }
                }
            }
            if (candidate < 0) continue;
            Lag_Records_Aim_Structure aim{};
            if (Lag_Records_Scan_Head(target.Self, number, eye, local, weapon, candidate, valid, &aim, budget, nullptr, 2)
                && (!found || aim.Utility > best.Utility)) { best = aim; found = true; }
        }
        prepared = {};
        if (found) {
            prepared.Entity = target.Self; prepared.Weapon = weapon; prepared.Session = V7_Session;
            prepared.Epoch = V7_Model_Epoch[number]; prepared.Build = best.Record->Build_Serial;
            prepared.Time = now; prepared.Resolver = resolver; prepared.Aim = best;
            __builtin_memcpy(prepared.Eye, eye, sizeof(eye)); ++Aimbot_Prepared_Builds;
        }
    }
}

// One scan of the sorted targets for one command. Shared state (my eye, the spread sample, the rejection mask and
// the record diagnostics) lives in the members; each phase is one member function.

template <typename Angle_Vectors_Type, typename Vector_Normalize_Type, typename Compress_Angle_Type, typename Record_Valid_Type, typename Record_Tick_Type>
struct Aimbot_Scan
{
	Command_Structure* Command; void* Local_Player; void* Weapon; Global_Variables_Structure* Global_Variables;
	float* Local_Origin; float Latency, Interpolation_Time, Lead_Air_Accelerate; __int8 Records_Enabled, Hide_Shot_Active;
	float* Previous_Networked_Origin; __int8& Send_Packet; __int8& Force_Send_Packet; __int8& In_Attack;
	Angle_Vectors_Type& Angle_Vectors; Vector_Normalize_Type& Vector_Normalize; Compress_Angle_Type& Compress_Angle;
	Record_Valid_Type& Record_Valid; Record_Tick_Type& Record_Tick;

	double Scan_Start = 0.;
	unsigned int Rejected = 0;
	Lag_Records_Scan_Diagnostics Record_Diagnostics;
	int Live_Point_Rejections = 0;
	float Eye_Position[3]{};
	float V7_Spread_Amount = 0.f;
	float V7_Forward[3]{}, V7_Right[3]{}, V7_Up[3]{};
	Combat_Command_Spread_Sample Spread_Sample;
	float Cached_Spread_Vector[3]{};
	float Cached_Spread_Length = 0.f;
	bool Spread_Vector_Ready = false;
	bool Tap_Checked = false, Tap_Allowed = true;
	float Weapon_Range = 0.f;

    Precision_Tap& Tap_State() {
        auto& state = Precision_Taps[std::clamp(V7_Current_Weapon, 0, 31)];
        const int number = *(int*)((unsigned int)Local_Player + 80);
        state.Bind(Current_Weapon_Aim_Key, V7_Session, number > 0 && number < 65 ? V7_Model_Epoch[number] : 0);
        return state;
    }
    bool Tap_Ready() {
        if (!Interface_One_Tap.Integer) return true;
        if (!Tap_Checked) {
            Tap_Checked = true;
            const auto decision = Tap_State().Check((unsigned int)V7_Command.Input, Statistics_Server_Time);
            Tap_Allowed = decision == Precision_Tap::Decision::Fire;
            Precision_Tap_Duplicates += decision == Precision_Tap::Decision::Duplicate;
        }
        if (!Tap_Allowed) { Rejected |= 4096; Combat_Block_Reason = "duplicate or invalid shot input"; }
        return Tap_Allowed;
    }

	// The command angles that put the real bullet (spread and recoil) on Angles; Direction gets that bullet's path
	bool Compensate_Angles(float* Angles, float* Direction)
	{
        V7_Spread_Amount = Spread_Sample.Get([&]()
        {
            Weapon_Spread = -1.f;
            using Primary_Attack_Type = void(__thiscall**)(void* Weapon);
            (*Primary_Attack_Type(*(unsigned __int32*)Weapon + 856))(Weapon);
            const float Sample = Weapon_Spread;
            Weapon_Spread = 0.f;
            return Sample;
        });
        if (!Combat_Angle_Finite(V7_Spread_Amount) || V7_Spread_Amount < 0.f)
        {
            Combat_Block_Reason = "spread sample unavailable";
            return false;
        }
        if (Direction && !Tap_Ready()) return false;

        if (!Spread_Vector_Ready)
        {
            Cached_Spread_Vector[0] = -0.041726127f * V7_Spread_Amount;
            Cached_Spread_Vector[1] = -0.015735209f * V7_Spread_Amount;
            Cached_Spread_Vector[2] = 1.f;
            Vector_Normalize(Cached_Spread_Vector);
            Cached_Spread_Length = 1.f - Cached_Spread_Vector[0] * Cached_Spread_Vector[0];
            Spread_Vector_Ready = true;
        }
        const float* Spread = Cached_Spread_Vector;
        const float Length = Cached_Spread_Length;

		float Forward[3];

		Angle_Vectors(Angles, Forward, nullptr, nullptr);

		float Rotation[2] =
		{
			max(1e-45f, __builtin_sqrtf(Length - __builtin_powf(Forward[2], 2.f))),

			Forward[2] - (Forward[2] - __builtin_copysignf(__builtin_sqrtf(Length), Forward[2])) * (Rotation[0] == 1e-45f)
		};

		float* Recoil = (float*)((unsigned __int32)Local_Player + 2992);

		Angles[0] = Compress_Angle(180.f - __builtin_atan2f(Spread[1] * Rotation[0] - Spread[2] * Rotation[1], Spread[1] * Rotation[1] + Spread[2] * Rotation[0]) * 180.f / 3.1415927f - Recoil[0] * 2.f, 65536);

		Angles[1] = Compress_Angle(180.f + __builtin_atan2f(Spread[0] * Forward[0] + Forward[1] * Rotation[0], Forward[0] * Rotation[0] - Spread[0] * Forward[1]) * 180.f / 3.1415927f - Recoil[1] * 2.f, 65536);

		Angles[2] = Compress_Angle(180.f - Recoil[2] * 2.f, 256);

		if (Direction != nullptr)
		{
			float Bullet_Angles[3] =
			{
				Angles[0] + Recoil[0] * 2.f,

				Angles[1] + Recoil[1] * 2.f,

				Angles[2] + Recoil[2] * 2.f,
			};

			float Right[3];

			float Up[3];

			Angle_Vectors(Bullet_Angles, Forward, Right, Up);
            for (int Axis = 0; Axis < 3; ++Axis)
            { V7_Forward[Axis] = Forward[Axis]; V7_Right[Axis] = Right[Axis]; V7_Up[Axis] = Up[Axis]; }

			Direction[0] = Forward[0] + Spread[0] * Right[0] + Spread[1] * Up[0];

			Direction[1] = Forward[1] + Spread[0] * Right[1] + Spread[1] * Up[1];

			Direction[2] = Forward[2] + Spread[0] * Right[2] + Spread[1] * Up[2];
		}

		return true;
	}

	bool Prefer_Body(int Number)
	{
		return Headshot_Only_Active() == 0 && (Interface_Body_Aim.Integer == 1 || V7_Body_Active);
	}

	// Hitscan_Time_Limit (ms): once the scan has taken this long, the remaining targets only get
	// their main point tested (one trace), not Body_Aim_Lethal and the hitscan points (up to 20)
	__int8 Over_Limit()
	{
        if (Combat_Frame_Work.Exhausted(Statistics_Perf_Now())) return 1;
        return Combat_Scan_Over_Budget(Statistics_Perf_Now() - Scan_Start,
            Interface_Hitscan_Time_Limit.Floating_Point, V7_Shift.In_Burst,
            V7_Shift.In_Burst ? V7_Now_Ms() - V7_Shift.Scan_Start : 0.);
	}

	void Begin()
	{
		Scan_Start = Statistics_Perf_Now();

		using Get_Eye_Position_Type = void(__thiscall*)(void* Entity, float* Eye_Position);

		Get_Eye_Position_Type(604058320)(Local_Player, Eye_Position);

		using Get_Weapon_Data_Type = void*(__thiscall*)(void* Weapon);

		Current_Weapon_Aim_Key = (std::uintptr_t)Get_Weapon_Data_Type(604037872)(Weapon);
		Weapon_Range = *(float*)(Current_Weapon_Aim_Key + 2020);

		Recent_Player_Data_Number = 0;

	    Combat_Block_Reason = Sorted_Target_List.empty() ? "no target" : "geometry";
	    Combat_Selected_Record_Age = -1;
	    Combat_Selected_Context = -1;

	    // Compare prepared useful damage across targets in the same user priority.
	    // Health risk breaks close choices; never erase explicit target priority.
	    if (Records_Enabled && Headshot_Only_Active()) {
	        auto utility = [&](const Target_Structure& t) {
	            const int n = *(int*)((unsigned int)t.Self + 80); __int8 over = 0;
	            const int resolver = Lag_Records_Resolver_Index(t.Self, n, &over);
	            auto& p = Aimbot_Prepared[n];
	            if (!t.Valid || over || resolver < 0 || !p.Matches(t.Self, Weapon, Eye_Position, n, resolver, Global_Variables->Real_Time)
	                || !Record_Valid(p.Aim.Simulation_Time)) return -1e20f;
	            const int age = Lag_Records_Current_Age(n, p.Aim.Record);
	            if (age > 0 && !Interface_Backtrack.Integer) return -1e20f;
	            return p.Aim.Utility - (age - p.Aim.Age) * 1.5f + (t.Threat ? 4.f : 0.f);
	        };
	        std::stable_sort(Sorted_Target_List.begin(), Sorted_Target_List.end(), [&](const auto& a, const auto& b) {
	            if (a.Priority != b.Priority) return a.Priority > b.Priority;
	            return utility(a) > utility(b);
	        });
	    }
	}

	// Records and live models: true when this target was shot (the scan stops there)
	bool Try_Target(Target_Structure* Target)
	{
		auto Scan_Over_Limit = [this]() -> __int8 { return Over_Limit(); };

		if (Target->Valid == 0) Rejected |= 1;

		if (Target->Valid == 1)
		{
            if (void* state = Lag_Records_Animation_State(Target->Self)) Redirected_Compute_Torso_Rotation(state);

			float Bones[128][3][4];

			// Rebuilt, not the frame's cached bones: the torso rotation set just above (the resolver's angle)
			// is only in a fresh setup, as in Lag_Records_Setup_Bones

			const bool Bones_Ready = Lag_Records_Setup_Bones(Target->Self, Bones) == 1;
			if (!Bones_Ready) Rejected |= 512;
			if (Bones_Ready)
			{
				// Body aim: 1 = always, 2 = after Body_Aim_Misses head misses on this target (reset when I kill him).
				// The body sits on the player's origin, so desync / resolver errors barely move it.

				Player_Data_Structure* Aim_Player_Data = &Players_Data[*(__int32*)((unsigned __int32)Target->Self + 80)];

				__int8 Aim_Body = Prefer_Body(*(__int32*)((unsigned __int32)Target->Self + 80));

				auto Perform_Trace = [&](float* Direction) -> __int8
				{
					struct alignas(4) Ray_Structure
					{
						__int8 Additional_Bytes[50];
					};

					struct Filter_Structure
					{
						void* Table;

						void* Skip;

						__int8 Additional_Bytes[4];
					};

					struct Trace_Structure
					{
						__int8 Additional_Bytes_1[68];

						__int32 Group;

						__int8 Additional_Bytes_2[4];

						void* Entity;

						__int8 Additional_Bytes_3[4];
					};

					using Perform_Trace_Type = void(__thiscall*)(void* Tracer, Ray_Structure* Ray, __int32 Mask, Filter_Structure* Filter, Trace_Structure* Trace);

					using Initialize_Ray_Type = void(__thiscall*)(Ray_Structure* Ray, float* Start, float* End);

					Ray_Structure Ray;

					Vector_Normalize(Direction);

					if (Interface_Autowall.Integer == 1)
					{
						// Run the game's own penetration logic along the real bullet path (spread included)

						__int32 Autowall_Group;

						__int8 Autowall_Penetrated;

						float Autowall_Damage_Value = Autowall_Damage(Eye_Position, Direction, Local_Player, Weapon, Target->Self, &Autowall_Group, &Autowall_Penetrated);

						if (Autowall_Damage_Value <= 0.f)
						{
							return 0;
						}

						Autowall_Damage_Value = Autowall_Apply_Armor(Autowall_Damage_Value, Autowall_Group, Weapon, Target->Self);

						if (Autowall_Penetrated == 1)
						{
							if (Autowall_Damage_Value < Autowall_Required_Damage(Target->Self))
							{
								return 0;
							}

							if (Autowall_Wall_Shot_Trusted(Autowall_Damage_Value, __builtin_sqrtf(Target->Distance)) == 0)
							{
								return 0;
							}
						}

						if (Interface_Aim_Intersection.Integer == 0)
						{
							if (Aim_Body == 1)
							{
								// Body / hitscan: chest, stomach, arms, legs

								if (Autowall_Group < 2 || Autowall_Group > 7)
								{
									return 0;
								}
							}
							else
							{
								if (Autowall_Group != 1)
								{
									return 0;
								}
							}
						}

						Autowall_Last_Damage = Autowall_Damage_Value;

						Autowall_Last_Penetrated = Autowall_Penetrated;

						return 1;
					}

					Autowall_Last_Damage = 0.f;

					Autowall_Last_Penetrated = 0;

					float End[3]
					{
						Eye_Position[0] + Direction[0] * Weapon_Range,

						Eye_Position[1] + Direction[1] * Weapon_Range,

						Eye_Position[2] + Direction[2] * Weapon_Range
					};

					Initialize_Ray_Type(537380224)(&Ray, Eye_Position, End);

					Filter_Structure Filter = { (void*)607282692, Local_Player };

					Trace_Structure Trace;

					Perform_Trace_Type(537565888)((void*)540446304, &Ray, 1174421515, &Filter, &Trace);

					using Clip_Trace = void(__cdecl*)(float* Start, float* End, __int32 Mask, Filter_Structure* Filter, Trace_Structure* Trace);

					End[0] += Direction[0] * 40.f;

					End[1] += Direction[1] * 40.f;

					End[2] += Direction[2] * 40.f;

					Clip_Trace(605426672)(Eye_Position, End, 1174421515, &Filter, &Trace);

					if (Trace.Entity == Target->Self)
					{
						if (Interface_Aim_Intersection.Integer == 0)
						{
							if (Aim_Body == 1)
							{
								// Same groups as the autowall path: chest, stomach, arms, legs

								return Trace.Group >= 2 && Trace.Group <= 7;
							}

							return Trace.Group == 1;
						}

						return 1;
					}

					return 0;
				};

                Studio_Model_View Model;
                if (!Model.Read(Target->Self) || Model.Head < 0)
                {
                    Rejected |= 512;
                    return false;
                }
                void* Hitbox_Set = reinterpret_cast<void*>(Model.Set);
                const int Head_Bone = Model.Head_Bone;
                float* Hitbox_Minimum = Model.Minimum(Model.Head);
                float* Hitbox_Maximum = Model.Maximum(Model.Head);

				float Hitbox_Center[3]
				{
					(Hitbox_Minimum[0] + Hitbox_Maximum[0]) / 2.f,

					(Hitbox_Minimum[1] + Hitbox_Maximum[1]) / 2.f,

					(Hitbox_Minimum[2] + Hitbox_Maximum[2]) / 2.f
				};

				float Hitbox_Z_Vertices[8]
				{
					Bones[Head_Bone][2][0] * Hitbox_Minimum[0] + Bones[Head_Bone][2][1] * Hitbox_Minimum[1] + Bones[Head_Bone][2][2] * Hitbox_Minimum[2],

					Bones[Head_Bone][2][0] * Hitbox_Maximum[0] + Bones[Head_Bone][2][1] * Hitbox_Minimum[1] + Bones[Head_Bone][2][2] * Hitbox_Minimum[2],

					Bones[Head_Bone][2][0] * Hitbox_Minimum[0] + Bones[Head_Bone][2][1] * Hitbox_Maximum[1] + Bones[Head_Bone][2][2] * Hitbox_Minimum[2],

					Bones[Head_Bone][2][0] * Hitbox_Minimum[0] + Bones[Head_Bone][2][1] * Hitbox_Minimum[1] + Bones[Head_Bone][2][2] * Hitbox_Maximum[2],

					Bones[Head_Bone][2][0] * Hitbox_Maximum[0] + Bones[Head_Bone][2][1] * Hitbox_Maximum[1] + Bones[Head_Bone][2][2] * Hitbox_Minimum[2],

					Bones[Head_Bone][2][0] * Hitbox_Maximum[0] + Bones[Head_Bone][2][1] * Hitbox_Minimum[1] + Bones[Head_Bone][2][2] * Hitbox_Maximum[2],

					Bones[Head_Bone][2][0] * Hitbox_Minimum[0] + Bones[Head_Bone][2][1] * Hitbox_Maximum[1] + Bones[Head_Bone][2][2] * Hitbox_Maximum[2],

					Bones[Head_Bone][2][0] * Hitbox_Maximum[0] + Bones[Head_Bone][2][1] * Hitbox_Maximum[1] + Bones[Head_Bone][2][2] * Hitbox_Maximum[2]
				};

				float* Hitbox_Z_Extremes[2];

				std::tie(Hitbox_Z_Extremes[0], Hitbox_Z_Extremes[1]) = std::minmax_element(Hitbox_Z_Vertices, &Hitbox_Z_Vertices[sizeof(Hitbox_Z_Vertices) / sizeof(Hitbox_Z_Vertices[0])]);

				float Target_Origin[3] =
				{
					Bones[Head_Bone][0][0] * Hitbox_Center[0] + Bones[Head_Bone][0][1] * Hitbox_Center[1] + Bones[Head_Bone][0][2] * Hitbox_Center[2] + Bones[Head_Bone][0][3],

					Bones[Head_Bone][1][0] * Hitbox_Center[0] + Bones[Head_Bone][1][1] * Hitbox_Center[1] + Bones[Head_Bone][1][2] * Hitbox_Center[2] + Bones[Head_Bone][1][3],

					*Hitbox_Z_Extremes[0] + (*Hitbox_Z_Extremes[1] - *Hitbox_Z_Extremes[0]) * Interface_Aim_Height.Floating_Point + Bones[Head_Bone][2][3]
				};

				// World-space center of the hitbox of this group closest to the root bone; 0 if the model has none.
				// Hitbox set: +4 count, +8 offset of the hitboxes; each hitbox is 68 bytes: bone, group, min[3], max[3], ...

				auto Find_Group_Point = [&](__int32 Group, float* World_Point) -> __int8
				{
					__int32 Hitbox_Count = *(__int32*)((unsigned __int32)Hitbox_Set + 4);

					unsigned __int32 Hitboxes = (unsigned __int32)Hitbox_Set + *(__int32*)((unsigned __int32)Hitbox_Set + 8);

					unsigned __int32 Group_Hitbox = 0;

					__int32 Group_Bone = sizeof(Bones) / sizeof(Bones[0]);

					__int32 Hitbox_Number = 0;

					Traverse_Hitboxes_Label:
					{
						if (Hitbox_Number < Hitbox_Count)
						{
							if (Hitbox_Number < 64)
							{
								unsigned __int32 Hitbox = Hitboxes + Hitbox_Number * 68;

								__int32 Bone = *(__int32*)Hitbox;

								if (*(__int32*)(Hitbox + 4) == Group)
								{
									if (Bone >= 0)
									{
										if (Bone < Group_Bone)
										{
											Group_Bone = Bone;

											Group_Hitbox = Hitbox;
										}
									}
								}

								Hitbox_Number += 1;

								goto Traverse_Hitboxes_Label;
							}
						}
					}

					if (Group_Hitbox == 0)
					{
						return 0;
					}

					float* Group_Minimum = (float*)(Group_Hitbox + 8);

					float* Group_Maximum = (float*)(Group_Hitbox + 20);

					float Group_Center[3] =
					{
						(Group_Minimum[0] + Group_Maximum[0]) / 2.f,

						(Group_Minimum[1] + Group_Maximum[1]) / 2.f,

						(Group_Minimum[2] + Group_Maximum[2]) / 2.f
					};

					World_Point[0] = Bones[Group_Bone][0][0] * Group_Center[0] + Bones[Group_Bone][0][1] * Group_Center[1] + Bones[Group_Bone][0][2] * Group_Center[2] + Bones[Group_Bone][0][3];

					World_Point[1] = Bones[Group_Bone][1][0] * Group_Center[0] + Bones[Group_Bone][1][1] * Group_Center[1] + Bones[Group_Bone][1][2] * Group_Center[2] + Bones[Group_Bone][1][3];

					World_Point[2] = Bones[Group_Bone][2][0] * Group_Center[0] + Bones[Group_Bone][2][1] * Group_Center[1] + Bones[Group_Bone][2][2] * Group_Center[2] + Bones[Group_Bone][2][3];

					return 1;
				};

                __int8 Lethal = 0;
                float Lethal_Damage = 0.f;
                __int32 Target_Health = Aim_Player_Data->Health <= 0 ? 100 : Aim_Player_Data->Health;

				// Lag records (Backtrack, Safe_Point): head points on his usable records, tested against
				// the boxes of every resolver angle. Found: that point and that record's tick. Not found:
				// the code below tries his newest update as before, except that Safe_Point 2 lets it
				// shoot the body only (hitscan fallback).

				__int8 Record_Found = 0;
                bool Recovery_Probe = false;

				__int8 Record_Override = 0;

				__int8 Head_Disallowed = 0;

				Lag_Records_Aim_Structure Record_Aim{};

				__int32 Record_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

                if (Records_Enabled == 1 && Aim_Body == 0)
                {
                    const int Record_Resolver = Lag_Records_Resolver_Index(Target->Self, Record_Number, &Record_Override);
                    if (Record_Resolver >= 0)
                    {
                        auto Try_Record_Pose = [&](int Candidate_Index, int Point_Limit) -> bool
                        {
                            if (Lag_Records_Auto_Off) return false;
                            auto& Prepared = Aimbot_Prepared[Record_Number];
                            const int Prepared_Age = Lag_Records_Current_Age(Record_Number, Prepared.Aim.Record);
                            const bool Use_Prepared = Record_Override == 0
                                && (Prepared.Aim.Candidate == Candidate_Index || Candidate_Index == Record_Resolver)
                                && Prepared.Matches(Target->Self, Weapon, Eye_Position, Record_Number, Record_Resolver, Global_Variables->Real_Time)
                                && (Prepared_Age == 0 || Interface_Backtrack.Integer != 0)
                                && Record_Valid(Prepared.Aim.Simulation_Time);
                            bool Prepared_Clear = false;
                            if (Use_Prepared) {
                                Record_Aim = Prepared.Aim;
                                Record_Aim.Age = Prepared_Age;
                                const auto* record = Record_Aim.Record;
                                const int context = Boost_Combat_Policy::Resolver_Context(record->Choked_Ticks, record->Network_Pitch, record->Movement_Context);
                                float pending[8]{}, context_pending[8]{};
                                Bruteforce_Pending_Counts(Record_Number, context, pending, context_pending, record->Candidate_Count, record->Aim_Pitch);
                                Record_Aim.Pose_Quality = record->Candidate_Count == 1 || Interface_Bruteforce_Adaptive.Integer == 0 ? 1.f
                                    : Combat_Inference::Resolver_Quality(Bruteforce_Resolver_Mean(Record_Number, context, record->Yaw_State,
                                        Record_Aim.Candidate, record->Aim_Pitch), Bruteforce_Pooled_Prior(Record_Number), pending[Record_Aim.Candidate]);
                                float ray[3] = {Record_Aim.Point[0] - Eye_Position[0], Record_Aim.Point[1] - Eye_Position[1], Record_Aim.Point[2] - Eye_Position[2]};
                                Vector_Normalize(ray);
                                Prepared_Clear = Lag_Records_Verify(&Record_Aim, Eye_Position, ray, Local_Player, Weapon, Target->Self, &Record_Diagnostics) != 0;
                                if (Prepared_Clear) {
                                    // Verification refreshes actual wall damage and coverage. Preserve
                                    // conservative geometric hints, then rank using current health/age.
                                    float Effective_Damage = Record_Aim.Damage; Record_Aim.Yield_Quality = 1.f;
                                    if (auto* learned = Interface_Bruteforce_Adaptive.Integer != 0 ? Weapon_Aim_Results.Find(Current_Weapon_Aim_Key,Record_Number) : nullptr) {
                                        Record_Aim.Yield_Quality = learned->Shot_Yield.Pose_Factor(record->Aim_Pitch,Record_Aim.Candidate,Record_Aim.Penetrated != 0);
                                        Effective_Damage = learned->Shot_Yield.Effective_Damage(record->Aim_Pitch,Record_Aim.Penetrated != 0,Record_Aim.Damage,Record_Aim.Candidate);
                                    }
                                    Record_Aim.Utility = Combat_Inference::Prepared_Utility(Effective_Damage,
                                        Aim_Player_Data->Health > 0 ? (float)Aim_Player_Data->Health : 100.f,
                                        V7_Effective.Coverage ? Record_Aim.Expected_Coverage : 1.f, Record_Aim.Margin,
                                        Record_Aim.Pose_Quality*Record_Aim.Yield_Quality,V7_Effective.Coverage ? Prepared.Aim.Covered : 1,
                                        V7_Effective.Coverage ? Record_Aim.Covered : 1,Prepared_Age,Record_Aim.Penetrated != 0);
                                    ++Aimbot_Prepared_Uses;
                                }
                            }
                            if (Candidate_Index == Record_Resolver && Prepared.Entity == Target->Self
                                && Prepared.Session == V7_Session && Prepared.Aim.Record != nullptr
                                && Global_Variables->Real_Time >= Prepared.Time && Global_Variables->Real_Time - Prepared.Time <= .1f)
                            {
                                ++Aimbot_Prepared_Offered;
                                if (!Use_Prepared) ++Aimbot_Prepared_Stale;
                                else if (!Prepared_Clear) ++Aimbot_Prepared_Failed_Check;
                            }
                            if (!Prepared_Clear && !Lag_Records_Scan_Head(Target->Self, Record_Number,
                                Eye_Position, Local_Player, Weapon, Candidate_Index, Record_Valid,
                                &Record_Aim, Scan_Over_Limit, &Record_Diagnostics, Point_Limit)) return false;

                            if (Record_Aim.Age == 0 && Record_Override == 0)
                            {
                                const bool Alternative = Record_Aim.Candidate != Record_Resolver;
                                Lag_Records_Pose_Guard Pose_Guard(Target->Self);
                                void* State = Lag_Records_Animation_State(Target->Self);
                                bool Pose_Ready = !Alternative || State != nullptr;
                                if (Alternative && State)
                                {
                                    Lag_Records_Apply_Angle(State, Record_Aim.Record->Candidate_Angle[Record_Aim.Candidate]);
                                    static float Alternative_Bones[128][3][4];
                                    Pose_Ready = Lag_Records_Setup_Bones(Target->Self, Alternative_Bones) != 0;
                                }
                                float Check_Direction[3] = {Record_Aim.Point[0] - Eye_Position[0],
                                    Record_Aim.Point[1] - Eye_Position[1], Record_Aim.Point[2] - Eye_Position[2]};
                                Vector_Normalize(Check_Direction);
                                int Check_Group = 0;
                                __int8 Check_Penetrated = 0;
                                const float Check_Damage = Pose_Ready ? Autowall_Damage(Eye_Position,
                                    Check_Direction, Local_Player, Weapon, Target->Self, &Check_Group,
                                    &Check_Penetrated) : 0.f;
                                // Return the rendered pose to the resolver's current choice
                                // on every exit, including failed bone/trace checks.
                                if (Alternative && State)
                                {
                                    Pose_Guard.Restore();
                                }
                                if (Check_Damage > 0.f)
                                {
                                    ++Statistics_Hitbox_Checks;
                                    Statistics_Hitbox_Agree += Check_Group == 1;
                                    Lag_Records_On_Check(Check_Group == 1);
                                }
                                if (Check_Damage <= 0.f || Check_Group != 1)
                                {
                                    ++Record_Diagnostics.Engine_Disagreements;
                                    return false;
                                }
                            }
                            return true;
                        };
                        Record_Found = Try_Record_Pose(Record_Resolver, 6);
                        Lag_Records_Aim_Structure Best_Aim = Record_Aim;
                        auto Compare_Pose = [&](int candidate) {
                            if (Try_Record_Pose(candidate, 2)) {
                                if (!Record_Found || Record_Aim.Utility > Best_Aim.Utility) Best_Aim = Record_Aim;
                                Record_Found = 1;
                            }
                        };
                        // One evidence-ranked alternative, then one rotating probe.
                        // Reserve in-flight attempts so latency cannot spend both
                        // probes repeatedly on the same unconfirmed hypothesis.
                        if (!Record_Override && Lag_Records_Resolved(Target->Self, Record_Number))
                        {
                            const int Count = min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates);
                            const int Context = Boost_Combat_Policy::Resolver_Context(Aim_Player_Data->Choked_Ticks,
                                Aim_Player_Data->Network_Pitch, Aim_Player_Data->Movement_Context);
                            float Pending[8]{}, Context_Pending[8]{};
                            Bruteforce_Pending_Counts(Record_Number, Context, Pending, Context_Pending, Count);
                            int Best = -1;
                            float Best_Score = -1e30f;
                            for (int Offset = 0; Offset < Count; ++Offset)
                            {
                                const int Candidate = (Lag_Records_Probe_Cursor[Record_Number] + Offset) % Count;
                                if (Candidate == Record_Resolver || !(Lag_Records[Record_Number][Lag_Records_Newest[Record_Number]].Candidate_Mask & (1u << Candidate))) continue;
                                const float Score = Lag_Records_Probe_History[Record_Number].Score(
                                    Bruteforce_Resolver_Mean(Record_Number, Context, Aim_Player_Data->Yaw_State, Candidate),
                                    Pending[Candidate], Context_Pending[Candidate], Candidate);
                                if (Score > Best_Score) { Best_Score = Score; Best = Candidate; }
                            }
                            int Probes = 0;
                            if (Best >= 0 && !Scan_Over_Limit())
                            { ++Probes; Compare_Pose(Best); }
                            for (int Attempt = 0; Attempt < Count && Probes < 2 && !Scan_Over_Limit(); ++Attempt)
                            {
                                const int Alternative = Lag_Records_Probe_Cursor[Record_Number]++ % Count;
                                if (Alternative == Record_Resolver || Alternative == Best
                                    || !(Lag_Records[Record_Number][Lag_Records_Newest[Record_Number]].Candidate_Mask & (1u << Alternative))) continue;
                                ++Probes;
                                Compare_Pose(Alternative);
                            }
                        }
                        if (Record_Found)
                        {
                            Record_Aim = Best_Aim;
                            Recovery_Probe = Record_Aim.Candidate != Record_Resolver;
                            Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Record_Aim.Point);
                        }
                        else
                            Head_Disallowed = V7_Effective.Coverage == 2;
                    }
                }

				if (Aim_Body == 1)
				{
					if (Lethal == 0)
					{
						// Stomach (closest to the root bone, so desync barely moves it), chest if there is none

						if (Find_Group_Point(3, Target_Origin) == 0)
						{
							if (Find_Group_Point(2, Target_Origin) == 0)
							{
								Aim_Body = 0;
							}
						}
					}
				}

				// Hitscan (needs Autowall): if the chosen point can't be hit, even through walls, scan stomach, chest
				// and legs and take the one that does the most damage. Without it a blocked head means no shot at all.

				__int8 Skip_Target = 0;

				if (Interface_Autowall.Integer == 1 && Record_Found == 0)
				{
					auto Trace_Point = [&](float* Point, __int32* Group) -> float
					{
						float Scan_Direction[3] =
						{
							Point[0] - Eye_Position[0],

							Point[1] - Eye_Position[1],

							Point[2] - Eye_Position[2]
						};

						Vector_Normalize(Scan_Direction);

						__int8 Scan_Penetrated;

						float Scan_Damage = Autowall_Damage(Eye_Position, Scan_Direction, Local_Player, Weapon, Target->Self, Group, &Scan_Penetrated);

						Scan_Damage = Autowall_Apply_Armor(Scan_Damage, *Group, Weapon, Target->Self);

						if (Scan_Penetrated == 1)
						{
							if (Scan_Damage < Autowall_Required_Damage(Target->Self))
							{
								return 0.f;
							}

							if (Autowall_Wall_Shot_Trusted(Scan_Damage, __builtin_sqrtf(Target->Distance)) == 0)
							{
								return 0.f;
							}
						}

						return Scan_Damage;
					};

                    struct Scan_Cache_Entry { float Point[3]; int Group; float Damage; };
                    Scan_Cache_Entry Scan_Cache[24];
                    int Scan_Cache_Count = 0;
                    auto Scan_Point = [&](float* Point, int* Group) -> float
                    {
                        for (int Index = 0; Index < Scan_Cache_Count; ++Index)
                        {
                            auto& Cached = Scan_Cache[Index];
                            if (Cached.Point[0] == Point[0] && Cached.Point[1] == Point[1] && Cached.Point[2] == Point[2])
                            {
                                *Group = Cached.Group;
                                return Cached.Damage;
                            }
                        }
                        *Group = 0;
                        float Damage = Trace_Point(Point, Group);
                        if (Scan_Cache_Count < 24)
                        {
                            auto& Cached = Scan_Cache[Scan_Cache_Count++];
                            for (int Axis = 0; Axis < 3; ++Axis) Cached.Point[Axis] = Point[Axis];
                            Cached.Group = *Group;
                            Cached.Damage = Damage;
                        }
                        return Damage;
                    };
					__int32 Chosen_Group;

					float Chosen_Damage = Scan_Point(Target_Origin, &Chosen_Group);

					__int8 Chosen_Ok = 0;

					if (Chosen_Damage > 0.f)
					{
						if (Aim_Body == 0)
						{
							Chosen_Ok = Chosen_Group == 1;
						}
						else
						{
							Chosen_Ok = Chosen_Group >= 2 && Chosen_Group <= 7;
						}
					}

					if (Chosen_Ok == 0)
					{
						Skip_Target = 1;

						if (Interface_Hitscan.Integer == 1 && Scan_Over_Limit() == 0)
						{
							if (Aim_Body == 0)
							{
								// Head edge points: Hitscan_Point_Scale of the way from the center to each of the 6 faces
								// and the 8 corners of the head box (corners reach around wall edges the faces miss)

								float Point_Scale = std::clamp(V7_Effective.Scale, 0.f, 1.f);

								float Head_Extents[3] =
								{
									(Hitbox_Maximum[0] - Hitbox_Minimum[0]) / 2.f * Point_Scale,

									(Hitbox_Maximum[1] - Hitbox_Minimum[1]) / 2.f * Point_Scale,

									(Hitbox_Maximum[2] - Hitbox_Minimum[2]) / 2.f * Point_Scale
								};

								float Best_Head_Damage = 0.f;

								float Best_Head_Point[3];

								__int32 Point_Number = 0;

								Head_Points_Label:
								{
									if (Point_Number != 14 && Scan_Over_Limit() == 0)
									{
										float Local_Point[3] = { Hitbox_Center[0], Hitbox_Center[1], Hitbox_Center[2] };

										if (Point_Number < 6)
										{
											Local_Point[Point_Number / 2] += (Point_Number % 2 == 0 ? 1.f : -1.f) * Head_Extents[Point_Number / 2];
										}
										else
										{
											__int32 Corner = Point_Number - 6;

											Local_Point[0] += ((Corner & 1) == 0 ? 1.f : -1.f) * Head_Extents[0];

											Local_Point[1] += ((Corner & 2) == 0 ? 1.f : -1.f) * Head_Extents[1];

											Local_Point[2] += ((Corner & 4) == 0 ? 1.f : -1.f) * Head_Extents[2];
										}

										float World_Point[3] =
										{
											Bones[Head_Bone][0][0] * Local_Point[0] + Bones[Head_Bone][0][1] * Local_Point[1] + Bones[Head_Bone][0][2] * Local_Point[2] + Bones[Head_Bone][0][3],

											Bones[Head_Bone][1][0] * Local_Point[0] + Bones[Head_Bone][1][1] * Local_Point[1] + Bones[Head_Bone][1][2] * Local_Point[2] + Bones[Head_Bone][1][3],

											Bones[Head_Bone][2][0] * Local_Point[0] + Bones[Head_Bone][2][1] * Local_Point[1] + Bones[Head_Bone][2][2] * Local_Point[2] + Bones[Head_Bone][2][3]
										};

										__int32 Point_Group;

										float Point_Damage = Scan_Point(World_Point, &Point_Group);

										if (Point_Group == 1)
										{
											if (Point_Damage > Best_Head_Damage)
											{
												Best_Head_Damage = Point_Damage;

												Byte_Manager::Copy_Bytes(1, Best_Head_Point, sizeof(Best_Head_Point), World_Point);
											}
										}

										Point_Number += 1;

										goto Head_Points_Label;
									}
								}

								if (Best_Head_Damage > 0.f)
								{
									Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Best_Head_Point);

									Skip_Target = 0;

									goto Hitscan_Done_Label;
								}
							}

							// Headshot_Only: no body fallback, the target is skipped (Skip_Target is still 1)

							if (Headshot_Only_Active() == 1)
							{
								goto Hitscan_Done_Label;
							}

							static __int32 Scan_Groups[4] = { 3, 2, 6, 7 };

							float Best_Damage = 0.f;

							float Best_Point[3];

							__int32 Group_Number = 0;

							Scan_Groups_Label:
							{
								if (Group_Number != sizeof(Scan_Groups) / sizeof(Scan_Groups[0]) && Scan_Over_Limit() == 0)
								{
									float Scan_World[3];

									if (Find_Group_Point(Scan_Groups[Group_Number], Scan_World) == 1)
									{
										__int32 Scan_Group;

										float Scan_Damage = Scan_Point(Scan_World, &Scan_Group);

										if (Scan_Group >= 2)
										{
											if (Scan_Group <= 7)
											{
												if (Scan_Damage > Best_Damage)
												{
													Best_Damage = Scan_Damage;

													Byte_Manager::Copy_Bytes(1, Best_Point, sizeof(Best_Point), Scan_World);
												}
											}
										}
									}

									Group_Number += 1;

									goto Scan_Groups_Label;
								}
							}

							if (Best_Damage > 0.f && (Aim_Body == 1 ||
                                (Interface_Body_Aim_Lethal.Integer == 1 && Aim_Player_Data->Health > 0 && Best_Damage >= Aim_Player_Data->Health)))
							{
								Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Best_Point);

								Aim_Body = 1;
                                Lethal = Best_Damage >= Target_Health;
                                Lethal_Damage = Best_Damage;

								Skip_Target = 0;
							}
						}
					}
				}

				Hitscan_Done_Label:

				// Safe_Point 2: no head shot without a safe point (a body point from the hitscan is fine)

				if (Head_Disallowed == 1 && Aim_Body == 0)
				{
					Skip_Target = 1;
				}
				if (Skip_Target != 0)
                {
                    Rejected |= 2;
                    ++Live_Point_Rejections;
                }

				float Direction[3] =
				{
					Target_Origin[0] - Eye_Position[0],

					Target_Origin[1] - Eye_Position[1],

					Target_Origin[2] - Eye_Position[2]
				};

				float Angles[3] =
				{
					__builtin_atan2f(-Direction[2], __builtin_hypotf(Direction[0], Direction[1])) * 180.f / 3.1415927f,

					__builtin_atan2f(Direction[1], Direction[0]) * 180.f / 3.1415927f
				};

				if (Skip_Target == 0)
				{
					if (!Compensate_Angles(Angles, Direction)) Skip_Target = 1;
				}

				// A record shot is checked with my hitbox math (the game's trace only knows where he is now),
				// along the real bullet direction that Compensate_Angles returned

				__int8 Can_Shoot = 0;

				if (Skip_Target == 0)
				{
					if (Record_Found == 1)
					{
						Vector_Normalize(Direction);

						Can_Shoot = Record_Valid(Record_Aim.Simulation_Time) && Lag_Records_Verify(&Record_Aim, Eye_Position, Direction,
                            Local_Player, Weapon, Target->Self, &Record_Diagnostics);

						Autowall_Last_Damage = Record_Aim.Damage;

						Autowall_Last_Penetrated = Record_Aim.Penetrated;
					}
					else
					{
						Can_Shoot = Perform_Trace(Direction);
					}
				}

                float Effective_Shot_Damage = Autowall_Last_Damage;
                if (Can_Shoot && Record_Found && Interface_Bruteforce_Adaptive.Integer != 0 && !Aim_Body && Autowall_Last_Penetrated) {
                    const float pitch = Record_Aim.Record->Aim_Pitch;
                    if (auto* learned = Weapon_Aim_Results.Find(Current_Weapon_Aim_Key,Record_Number)) {
                        Effective_Shot_Damage = learned->Shot_Yield.Effective_Damage(pitch,true,Autowall_Last_Damage,Record_Aim.Candidate);
                        if (Effective_Shot_Damage < Autowall_Required_Damage(Target->Self)) {
                            ++Record_Diagnostics.Yield_Rejections; Can_Shoot = 0;
                        }
                    }
                }
				if (Can_Shoot == 1 && Lethal == 1 && Effective_Shot_Damage < Target_Health)
					Can_Shoot = 0;
                if (Can_Shoot && V7_Effective.Spread > 0.f)
                {
                    auto Intersects = [&](float* Ray)
                    {
                        if (!Aim_Body)
                        {
                            if (Record_Found)
                            { float Distance; return Lag_Records_Head_First(Record_Aim.Record, Record_Aim.Candidate, Eye_Position, Ray, &Distance); }
                            return V7_Model_Head_First(Model, Bones, Eye_Position, Ray);
                        }
                        int Group = 0;
                        if (Record_Found)
                        { float Distance; Group = Lag_Records_First_Group(Record_Aim.Record, Record_Aim.Candidate, Eye_Position, Ray, &Distance); }
                        else Group = V7_Model_First_Group(Model, Bones, Eye_Position, Ray);
                        return Aim_Body ? Group >= 2 && Group <= 7 : Group == 1;
                    };
                    Can_Shoot = V7_Spread.Allow(V7_Effective.Spread, V7_Spread_Amount,
                        V7_Forward, V7_Right, V7_Up, Intersects, Scan_Over_Limit);
                }
				if (Skip_Target == 0 && Can_Shoot == 0) Rejected |= 4;
				if (Can_Shoot == 1)
				{
					Fire_At_Target(Target, Aim_Body, Record_Found, Record_Aim, Record_Override, Recovery_Probe, Angles, Direction,
						Lethal, Lethal_Damage, Target_Health, Aim_Player_Data, Record_Number);

					return true;
				}
			}
		}

		return false;
	}

	// The accepted record or live-model shot: resolver bookkeeping and logs, the command angles and tick, the
	// statistics record of the shot, and the resolver step for the next one
	void Fire_At_Target(Target_Structure* Target, __int8 Aim_Body, __int8 Record_Found, Lag_Records_Aim_Structure& Record_Aim,
		__int8 Record_Override, bool Recovery_Probe, float* Angles, float* Direction, __int8 Lethal, float Lethal_Damage,
		__int32 Target_Health, Player_Data_Structure* Aim_Player_Data, __int32 Record_Number)
	{
        Statistics_Log("TARGET POLICY -> #%d | recent damage threat %d | weapon-specific rank %.2f | manual priority %d",
            Record_Number, Target->Threat, Target->Value, Target->Priority);
        if (Record_Found)
            Statistics_Log("RESOLVER CHOICE -> #%d | angle %.1f pitch %.1f | relative quality %.2f utility %.2f | record %d back | coverage %d/%d | conversion %.2f | learned outcomes and pending reservations affect final selection",
                Record_Number, Record_Aim.Record->Candidate_Angle[Record_Aim.Candidate], Record_Aim.Record->Aim_Pitch,
                Record_Aim.Pose_Quality, Record_Aim.Utility, Record_Aim.Age, Record_Aim.Covered, Record_Aim.Total,Record_Aim.Yield_Quality);
        if (Recovery_Probe)
        {
            auto& History = Lag_Records_Probe_History[Record_Number];
            Statistics_Log("RESOLVER RECOVERY -> #%d | candidate %d used %d of last %u probes | scheduling penalty only, no yaw evidence added",
                Record_Number, Record_Aim.Candidate, History.Uses(Record_Aim.Candidate), History.Count);
            History.Record(Record_Aim.Candidate);
        }
        if (Record_Found == 1 && Record_Override == 0 && Lag_Records_Resolved(Target->Self, Record_Number))
        {
            const float Selected_Angle = Record_Aim.Record->Candidate_Angle[Record_Aim.Candidate];
            const float Previous_Angle = Aim_Player_Data->Memory_Tolerance != 0
                ? Aim_Player_Data->Memorized_Y : Bruteforce_Angles[Aim_Player_Data->Shots_Fired];
            if (Selected_Angle != Previous_Angle)
                Statistics_Log("RESOLVER PROBE -> #%d | selected %.1f instead of %.1f | record age %d | verified head ray",
                    Record_Number, Selected_Angle, Previous_Angle, Record_Aim.Age);
            if (Aim_Player_Data->Memory_Tolerance != 0 && Aim_Player_Data->Memorized_Y != Selected_Angle)
                Aim_Player_Data->Memory_Tolerance = 0;
            Aim_Player_Data->Shots_Fired = Record_Aim.Candidate;
        }
		__int32 Shot_Tick = Record_Found == 1 ? Record_Tick(Record_Aim.Simulation_Time) : Target->Tick_Number;

		Command->Tick_Number = Shot_Tick;

		Byte_Manager::Copy_Bytes(1, Command->Angles, sizeof(Command->Angles), Angles);

		In_Attack = Command->Buttons |= 1;

		{
			__int32 Statistics_Target_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

			Player_Data_Structure* Statistics_Player_Data = &Players_Data[Statistics_Target_Number];

			__int8 Statistics_Has_Angle = 0;

			float Statistics_Angle = 0.f;

			__int8 Statistics_Memorized = 0;

			if (Aim_Body == 0)
			{
				if (Interface_Bruteforce.Integer == 1)
				{
					if (Statistics_Player_Data->Priority != -2)
					{
						Statistics_Has_Angle = 1;

						if (Statistics_Player_Data->Memory_Tolerance == 0)
						{
							Statistics_Angle = Bruteforce_Angles[Statistics_Player_Data->Shots_Fired];
						}
						else
						{
							Statistics_Angle = Statistics_Player_Data->Memorized_Y;

							Statistics_Memorized = 1;
						}
					}
				}
			}

			// A cached record owns its candidate angle, including alternate-pose recovery.

			if (Record_Found == 1 && Statistics_Has_Angle == 1)
			{
				Statistics_Angle = Record_Aim.Record->Candidate_Angle[Record_Aim.Candidate];

                if (Record_Override == 1) Statistics_Memorized = 0;
			}

							Statistics_Shot_Structure* Recorded_Shot = Statistics_Record_Shot(Statistics_Target_Number, Aim_Body, Autowall_Last_Penetrated, Autowall_Last_Damage, Statistics_Has_Angle, Statistics_Angle, Statistics_Memorized, Global_Variables->Time, Latency, Interpolation_Time, Global_Variables->Tick_Number - Shot_Tick, __builtin_sqrtf(Target->Distance), Lethal, Lethal_Damage, Target_Health);

			Recorded_Shot->Stale = Target->Stale;

			Recorded_Shot->Frozen = Target->Frozen;

			if (Target->Frozen == 1)
			{
				Statistics_Log("FROZEN SHOT -> #%d serial %d | %s at his frozen position | distance %.0f", Statistics_Target_Number, Recorded_Shot->Serial, Record_Found == 1 ? "record point" : "live model point", __builtin_sqrtf(Target->Distance));
			}

			Statistics_Set_Shot_Ray(Recorded_Shot, Eye_Position, Direction);

			if (Statistics_Has_Angle == 1 && Statistics_Memorized == 0)
			{
				Recorded_Shot->Angle_Index = Record_Found == 1 ? Record_Aim.Candidate : Statistics_Player_Data->Shots_Fired;
			}

			if (Record_Found == 1)
			{
				Recorded_Shot->Record_Path = 1;
                Recorded_Shot->Pose_Group_Count = Record_Aim.Record->Candidate_Count;
                for (int c = 0; c < Recorded_Shot->Pose_Group_Count; ++c) {
                    float ignored = 0.f;
                    Recorded_Shot->Pose_Groups[c] = (signed char)Lag_Records_First_Group(
                        Record_Aim.Record, c, Eye_Position, Direction, &ignored);
                    // A tested ray missing this pose is known empty geometry (0).
                    if ((Record_Aim.Record->Candidate_Mask & (1u << c)) && Recorded_Shot->Pose_Groups[c] < 0)
                        Recorded_Shot->Pose_Groups[c] = 0;
                }
				Recorded_Shot->Record_Simulation_Time = Record_Aim.Simulation_Time;
                Combat_Selected_Record_Age = Record_Aim.Age;
                Combat_Selected_Context = Boost_Combat_Policy::Resolver_Context(
                    Record_Aim.Record->Choked_Ticks, Record_Aim.Record->Network_Pitch, Record_Aim.Record->Movement_Context);
                Recorded_Shot->Target_Pitch = Record_Aim.Record->Network_Pitch;
                Recorded_Shot->Target_Pitch_Arm = Record_Aim.Record->Pitch_Arm;
                Recorded_Shot->Target_Pitch_Used = Record_Aim.Record->Aim_Pitch;
                Recorded_Shot->Target_Pitch_Resolved = Record_Aim.Record->Pitch_Resolved;
                Recorded_Shot->Target_Choked_Ticks = Record_Aim.Record->Choked_Ticks;
                Recorded_Shot->Target_Movement_Context = Record_Aim.Record->Movement_Context;
                Recorded_Shot->Target_Yaw_State = Record_Aim.Record->Yaw_State;
                Recorded_Shot->Target_Update_Distance = Record_Aim.Record->Update_Distance;


				Recorded_Shot->Record_Age = Record_Aim.Age;

				Recorded_Shot->Shot_Record = Record_Aim.Shot;

				Recorded_Shot->Safe_Covered = (__int8)Record_Aim.Covered;

				Recorded_Shot->Safe_Total = (__int8)Record_Aim.Total;

				Recorded_Shot->Override = Record_Override;
			}
		}

		// The resolver only learns from head shots: a body miss says nothing about his real angle.
		// A shot on the no-choke hint leaves the bruteforce where it is (it didn't try its angle).

		if (Interface_Bruteforce.Integer * (Aim_Body == 0) == 1 && Record_Override == 0)
		{
			__int32 Player_Data_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

			Player_Data_Structure* Player_Data = &Players_Data[Player_Data_Number];

			if (Player_Data->Priority != -2)
			{
				Recent_Player_Data_Number = Player_Data_Number;

				Byte_Manager::Copy_Bytes(1, &Previous_Recent_Player_Data, sizeof(Previous_Recent_Player_Data), Player_Data);

				Bruteforce_Shot_Index[Player_Data_Number] = Player_Data->Shots_Fired;

				// v7.6.12: a frozen shot (Shoot_Frozen) neither steps the angle nor uses up tolerance. v7.6.10 kept
				// its miss out of the resolver's evidence, but this step on firing still rotated the angle his
				// normal shots use (a registered miss never gives it back). A frozen head hit still teaches it
				// (Event_Processor.hpp, credited angle).

				if (Target->Frozen == 1)
				{
				}
				else if (Player_Data->Memory_Tolerance == 0)
				{
					if (Player_Data->Tolerance == 0)
					{
						// This shot is already pending and counts as a miss of its angle (Bruteforce_Next_Angle),
						// so the angle only stays when it is clearly his best

						Player_Data->Shots_Fired = Bruteforce_Next_Angle(Player_Data_Number, Player_Data->Shots_Fired, 1);

						Player_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
					}
					else
					{
						Player_Data->Tolerance -= 1;
					}
				}
				else
				{
					Player_Data->Memory_Tolerance -= 1;
				}
			}
		}

	}

	void Scan_Targets()
	{
		for (size_t Target_Number = 0; Target_Number != Sorted_Target_List.size(); ++Target_Number)
		{
			if (Try_Target(&Sorted_Target_List.at(Target_Number))) break;
		}
	}

	// Extrapolate: nobody could be shot at a record. A target whose last update moved him over 64
	// units broke lag compensation: the server won't move him back to the record, it keeps him where
	// his latest packet put him. His packets arrive one choke cycle apart, so when my shot arrives
	// (his update's age + my latency later) he is a whole number of cycles further along his path.
	// Aim at his pelvis moved along his path by that many cycles: gravity, his strafe arc, a bhop
	// where he lands, a slide along a wall (Boost_Combat_Policy::Simulate_Motion); see below for
	// how the number of cycles is chosen and when the shot waits for a clearer moment.

	// Headshot_Only: the head is led instead of the pelvis (a body hit does nothing there).
	// Log 22:14 (reed bhopping at 600-1300 u/s, breaking lag compensation on almost every
	// update): with this off nothing else could shoot him, 2 shots in 30 s. It grades itself
	// No per-opponent cooldown since the thirty-ninth round (see Statistics_Extrapolate_Result).

	// One candidate: true when the forecast shot was taken (the scan stops there)
	bool Try_Forecast(Target_Structure& Candidate)
	{
		auto Scan_Over_Limit = [this]() -> __int8 { return Over_Limit(); };

		__int32 Candidate_Number = *(__int32*)((unsigned __int32)Candidate.Self + 80);

		if (Candidate_Number <= 0 || Candidate_Number >= 65)
		{
			Rejected |= 128;
			return false;
		}

		Player_Data_Structure* Candidate_Data = &Players_Data[Candidate_Number];
		const float Wait_Budget = std::clamp(Interface_Extrapolate_Wait_Ticks.Integer, 0, 6) * Global_Variables->Interval_Per_Tick;

		if (Candidate_Data->Updated == 0 || Candidate_Data->Will_Break == 0)
		{
			Rejected |= 8;
			return false;
		}

		// Headshot-only: no led head shots from far away (Extrapolate_Maximum_Distance)
		if (Headshot_Only_Active() == 1 && Interface_Extrapolate_Maximum_Distance.Floating_Point > 0.f)
		{
			float Far = Interface_Extrapolate_Maximum_Distance.Floating_Point;
			if (__builtin_powf(Candidate_Data->Update_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Candidate_Data->Update_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Candidate_Data->Update_Origin[2] - Local_Origin[2], 2.f) > Far * Far)
			{
				Rejected |= 1024;
                ++Aimbot_Forecast_Range_Rejects;
				return false;
			}
		}

		// Twenty-third round: when the server will next move him. It runs his choked commands only when the
		// packet carrying them arrives; until then he stands where his last packet left him. My shot meets him
		// after the update's age here plus my round trip: before his next packet (he is exactly at his update),
		// or a whole number of his cycles later. Log 23:01-23:51: the continuous lead hit the head 4 of 175
		// times; at 1.5 of his cycles (between two of his positions) 0 of 37.
		// His cycle: the mean of his choked updates (Post_Data_Update), or his last break's before there is one.

		float Interval = Global_Variables->Interval_Per_Tick;

		float Update_Cycle = Candidate_Data->Update_Cycle_Time > 0.f ? Candidate_Data->Update_Cycle_Time : (Candidate_Data->Choked_Ticks + 1) * Interval;

		float Cycle_Ticks = Candidate_Data->Cycle_Samples != 0 ? Candidate_Data->Cycle_Mean_Ticks : (float)max(1, Candidate_Data->Break_Ticks);

		float Cycle_Deviation = Candidate_Data->Cycle_Samples != 0 ? Candidate_Data->Cycle_Deviation_Ticks : 1.f;

		// Sending (almost) every command: there is no rhythm to time

		if (Cycle_Ticks < 2.f)
		{
			Rejected |= 2048;
			return false;
		}

		float Cycle = Cycle_Ticks * Interval;

		float Age = Global_Variables->Real_Time - Candidate_Data->Update_Real_Time;

		if (Age < 0.f)
		{
			Rejected |= 128;
			return false;
		}

		if (Boost_Combat_Policy::Extrapolation_Reliable(Candidate_Data->Velocity_Similarity, Candidate_Data->Velocity_Samples) == 0)
		{
			Rejected |= 256;
			return false;
		}

		// Thirty-ninth round: the time from his update to my shot on the server is measured on the server's
		// clock: my command's tickbase (Statistics_Server_Time, when the server runs this shot) minus his
		// simulation time (when the server ran his last packet). That is what PREDICT CHECK grades against.
		// Age + latency missed the snapshot interval, my frame and the jitter of GetLatency: paired with
		// their checks, the real time was +9 ms (median) later on 16 Nov and +100 ms on 18-19 Nov, so the
		// packet count came out one short (real - predicted: +1 in 24 of 62, right in 13). The old estimate
		// stays as the fallback when the tickbase isn't usable, and both go in the PREDICT line.

		float Elapsed_Latency = Age + Combat_Current_Timing.Outgoing + Hide_Shot_Active * Interval;

		float Elapsed_Server = Combat_Current_Timing.Execution_Time - Candidate_Data->Update_Simulation_Time;

		// He can't have been processed later than I saw him: under Age (or over a second) the clocks disagree

		auto Timing = Prediction_Timing(Age, Elapsed_Server, Elapsed_Latency, Combat_Current_Timing.Server_Clock,
            std::hypot(Boost_Combat_Policy::Packet_Sigma_Net(Interval), Combat_Current_Timing.Jitter));
		if (!Timing.Valid) { ++Aimbot_Forecast_Clock_Rejects; Rejected |= 128; return false; }
		__int8 Server_Clock = Timing.Server_Clock;

		float Elapsed = Timing.Elapsed;

		// v7.6.8 (Extrapolate_Clock_Gap, ms): no led shot while the server clock runs this far ahead of the latency
		// estimate. All logs to 25 Nov 23:17, led head shots by (server clock - latency estimate): +40 ms or more 2 of
		// 467 (0.4%, body 8.8%), under +40 ms 46 of 1,809 (2.5%), the server clock behind by 40+ ms 3 of 89. With
		// the gap the positions came out a median 63 units off against 41.

		if (Server_Clock == 1 && Interface_Extrapolate_Clock_Gap.Floating_Point > 0.f
			&& (Elapsed_Server - Elapsed_Latency) * 1000.f >= Interface_Extrapolate_Clock_Gap.Floating_Point)
		{
            ++Aimbot_Forecast_Clock_Rejects;
			Rejected |= 128;
			return false;
		}

		float Sigma_Cycle = Boost_Combat_Policy::Packet_Sigma_Cycle(Cycle_Deviation, Interval);

float Speed = __builtin_hypotf(Candidate_Data->Update_Velocity[0], Candidate_Data->Update_Velocity[1]);

float Temporal_Speed = __builtin_sqrtf(Speed * Speed + Candidate_Data->Update_Velocity[2] * Candidate_Data->Update_Velocity[2]);

float Lead_Calibration_Ticks = Candidate_Data->Prediction_Lead_Calibration.Applied_Ticks();

__int8 Lead_Head = Prefer_Body(Candidate_Number) ? 0 : 1;
		const float Forecast_Minimum = Combat_Inference::Configured_Forecast_Minimum(Interface_Extrapolate_Minimum_Hit.Floating_Point);
        auto Forecast_Declined = [&](float chance) {
            ++Aimbot_Forecast_Declines; Aimbot_Last_Forecast_Chance = chance; Aimbot_Last_Forecast_Minimum = Forecast_Minimum;
        };

		// Extrapolate_Mode 2 (forty-third round): the distribution, once 8 of his packet groups are known.
		// Mode 1, and mode 2 before that: the single guess below.

		__int8 Distribution = Interface_Extrapolate_Mode.Integer == 2 && Candidate_Data->Cycle_History_Count >= 8;

		Boost_Combat_Policy::Packet_Phase_Result Phase = { 0, 0.f, 0, 0.f };

		float Temporal_Confidence = 0.f;

		float Lead = 0.f;

		if (Distribution == 0)
		{
			// Fire only where the number of his packets before my shot is fairly certain, and not when a clearer
			// moment comes within the next ticks (overdue updates give no confidence: he left his rhythm)

			float Minimum_Confidence = std::clamp(Interface_Extrapolate_Minimum_Confidence.Floating_Point, 0.f, 1.f);

			// A clearer moment is coming but the wait budget is spent: firing now is allowed only on the
			// exact packet-count confidence (not the looser temporal-safe one), so a forced shot is never
			// a weaker shot than the old unlimited wait would have taken.

			__int8 Hold_Expired = 0;

			if (Boost_Combat_Policy::Packet_Phase_Fire_Now(Elapsed, Age, Cycle, Sigma_Cycle, Timing.Sigma, Interval, 0.f, &Phase) == 0)
			{
				if (Phase.Confidence <= 0.f || Combat_Waits[Candidate_Number].Hold(Global_Variables->Real_Time, Wait_Budget))
				{
					Rejected |= Phase.Confidence <= 0.f ? 16 : 32;
					return false;
				}

				Hold_Expired = 1;
			}

			Temporal_Confidence = Boost_Combat_Policy::Temporal_Safe_Confidence(Phase, Temporal_Speed, Cycle, Lead_Head == 1 ? 5.f : 12.f);

			if (Temporal_Confidence < Minimum_Confidence || (Hold_Expired == 1 && Phase.Confidence < Minimum_Confidence))
			{
				Rejected |= 16;
				return false;
			}

			// How long he will have moved on the server: whole cycles of his commands

			Lead = max(0.f, Phase.Cycles * Cycle + Lead_Calibration_Ticks * Interval);

			if (Lead > 0.5f)
			{
				Rejected |= 128;
				return false;
			}
		}

		using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);

		float Bones[128][3][4];

		// Rebuilt at his current origin: a cached setup from before his last packet would put the head
		// where he was then, and the offset below would carry that error to the predicted feet

		Lag_Records_Force_Bones(Candidate.Self);

		if (Setup_Bones_Type(604209888)((void*)((unsigned __int32)Candidate.Self + 4), Bones, sizeof(Bones) / sizeof(Bones[0]), Studio_Bones_Hitbox, Global_Variables->Time) == 0)
		{
			Rejected |= 512;
			return false;
		}

		// The point aimed at: the pelvis, or the head's center on headshot-only servers, as an offset from the
		// origin the bones were built at; it is carried to where his feet will be

		float Aim_Point[3] = {};

		if (Lead_Head == 1)
		{
			if (Lag_Records_Head_Center(Candidate.Self, Bones, Aim_Point) == 0)
			{
				Rejected |= 512;
				return false;
			}
		}

		else if (Lag_Records_Group_Center(Candidate.Self, Bones, Aim_Point, 3) == 0
			&& Lag_Records_Group_Center(Candidate.Self, Bones, Aim_Point, 2) == 0)
		{
			Rejected |= 512;
			return false;
		}

		float* Render_Origin = (float*)((unsigned __int32)Candidate.Self + 668);

		// v7.6.6 (Extrapolate_Record_Head): the head point record shots use, not the live model's head center

		float Live_Head_Offset[3] = { Aim_Point[0] - Render_Origin[0], Aim_Point[1] - Render_Origin[1], Aim_Point[2] - Render_Origin[2] };

		__int8 Head_From_Record = 0;

		__int32 Head_Record_Candidate = -1;

		if (Lead_Head == 1 && Records_Enabled == 1 && Interface_Extrapolate_Record_Head.Integer == 1)
		{
			float Record_Head_Offset[3];

			if (Lag_Records_Newest_Head_Offset(Candidate.Self, Candidate_Number, Record_Head_Offset, &Head_Record_Candidate) == 1)
			{
				for (__int32 Axis = 0; Axis != 3; Axis += 1)
				{
					Aim_Point[Axis] = Render_Origin[Axis] + Record_Head_Offset[Axis];
				}

				Head_From_Record = 1;
			}
		}

		// His velocity when the update was made (heading half a cycle on, half a cycle of gravity), turning
		// along his arc when his last two turns agree, within what air acceleration allows

		float Turn = Boost_Combat_Policy::Usable_Turn_Rate(Candidate_Data->Prediction_Turn_Rate, Candidate_Data->Previous_Turn_Rate, Speed, Interval, Lead_Air_Accelerate);

		float Start_Velocity[3];

		Boost_Combat_Policy::Velocity_At_Update(Candidate_Data->Update_Velocity, Update_Cycle, Turn, Start_Velocity);
		// Stable straight movement uses the measured displacement window.
		// Curved movement retains the cycle-centered arc reconstruction above.
		if (__builtin_fabsf(Turn) < 0.001f)
		{
		    float Window_Velocity[2];
		    if (Candidate_Data->Prediction_Motion_Window.Estimate(Window_Velocity))
		    {
		        Start_Velocity[0] = Window_Velocity[0];
		        Start_Velocity[1] = Window_Velocity[1];
		    }
		}

		auto& Arc = Candidate_Data->Prediction_Motion_Arc;
		Arc.Prepare();
		bool Arc_Used = false;
		if (Arc.Ready && Arc.Turn * Candidate_Data->Turn_Rate > 0.f
			&& Arc.Turn * Candidate_Data->Previous_Turn_Rate > 0.f)
		{
			float Arc_Speed = __builtin_hypotf(Arc.Velocity[0], Arc.Velocity[1]);
			float Limit = Boost_Combat_Policy::Turn_Rate_Limit(Arc_Speed, Interval, Lead_Air_Accelerate);
			// Require a coherent recent curve, plausible speed and a turn
			// within the same physical bound as the ordinary motion model.
			// Reject a fit outside the bound instead of changing its radius.
			if (Arc_Speed >= Speed * 0.4f && Arc_Speed <= Speed * 2.5f
				&& __builtin_fabsf(Arc.Turn) <= Limit)
			{
				Start_Velocity[0] = Arc.Velocity[0];
				Start_Velocity[1] = Arc.Velocity[1];
				Turn = Arc.Turn;
				Arc_Used = true;
			}
		}

		// His feet on the server: exactly his update's origin, then his path through the world (a bhopper
		// jumps again where he lands, a wall makes him slide)

		float Feet[3] = { Candidate_Data->Update_Origin[0], Candidate_Data->Update_Origin[1], Candidate_Data->Update_Origin[2] };

		__int32 Motion_Flags = 0;

		auto Motion_Trace = [&](float* Start, float* End, Boost_Combat_Policy::Motion_Trace_Result* Result) -> void
		{
			Autowall_Trace_Structure Path_Trace;

			// Simulate_Motion supplies points two units above the feet for its
			// line-trace caller. A swept hull must start at the actual feet.
			float Hull_Start[3] = { Start[0], Start[1], Start[2] - 2.f };
			float Hull_End[3] = { End[0], End[1], End[2] - 2.f };
			Strafe_Trace_Hull(Hull_Start, Hull_End, Candidate.Self,
				Candidate_Data->Prediction_Ducked ? 54.f : 72.f, &Path_Trace);

			Result->Fraction = Path_Trace.Fraction;

			Byte_Manager::Copy_Bytes(1, Result->Normal, sizeof(Result->Normal), Path_Trace.Normal);

			Result->Start_Solid = Path_Trace.Start_Solid;
		};

		Prediction_Poses Pose_Model;
        bool Pose_Model_Active = false;
        float Mixture_Aim[3] = { 0.f, 0.f, 0.f };

		float Mixture_Chance = 0.f;

		float Mixture_None = 0.f;

		float Mixture_Tick_Share = 0.f;

		__int32 Mixture_Tick = 0;

		__int8 Mixture_Waited = 0;

		// Extrapolate_Sync (forty-fourth round): the chance a shot fired when his next update arrives
		// finds him still on it, and how long this shot was held for that (ms, -1 = not held)

		float Sync_Still = 0.f;

		// v7.6.33 (Arrival_Calibration.hpp): the learned elapsed shift, and the model's inputs for this shot's PREDICT CHECK

		const __int32 Arrival_Shift = Candidate_Data->Prediction_Arrival_Calibration.Shift();

		__int8 Arrival_Ready = 0;

		__int32 Arrival_Model_Elapsed = 0;

		float Arrival_Age_Ticks = 0.f, Arrival_Sigma_Ticks = 0.f;

		float Arrival_Cycle[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1] = {};

		float Sync_Held_Ms = -1.f;

		__int32 Mixture_Groups = min(Candidate_Data->Cycle_History_Count, 32);

		float Mixture_Mean_Group = 0.f;

		float Mixture_Short_Share = 0.f;

		if (Distribution == 1)
		{
			// Forty-third round (Boost_Combat_Policy: Cycle_Distribution, Last_Arrival, Mixture_Best_Aim): every tick his
			// last packet before my shot can come on, each a head point on his simulated path with its measured spread

			for (__int32 Group = 0; Group != Mixture_Groups; Group += 1)
			{
				Mixture_Mean_Group += Candidate_Data->Cycle_History[Group];

				Mixture_Short_Share += Candidate_Data->Cycle_History[Group] <= 2;
			}

			Mixture_Mean_Group /= max(Mixture_Groups, 1);

			Mixture_Short_Share /= max(Mixture_Groups, 1);

			const __int32 Mixture_Wait_Ticks = std::clamp(Interface_Extrapolate_Wait_Ticks.Integer, 0, 6);

			Arrival_Model_Elapsed = (__int32)(Elapsed / Interval + 0.5f);

			// The arrival model under-counts his packets before my shot; Prediction_Arrival_Calibration learns by how
			// many ticks of elapsed time from his graded checks (0 until three checks, ties keep 0)

			__int32 Elapsed_Ticks = Arrival_Model_Elapsed + Arrival_Shift;

			if (Elapsed_Ticks < 1 || Elapsed_Ticks + Mixture_Wait_Ticks > Boost_Combat_Policy::Arrival_Maximum_Ticks)
			{
				Rejected |= 128;
				return false;
			}

			float Cycle_Chance[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1];

			Boost_Combat_Policy::Cycle_Distribution(Candidate_Data->Cycle_History, Candidate_Data->Cycle_History_Count, Cycle_Chance);

			static float Path[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

			static float Head[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

			static float Travel[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

			__int32 Path_Ticks = Elapsed_Ticks + Mixture_Wait_Ticks;

			int First_Obstruction = -1;
			Motion_Flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin, Start_Velocity, Turn, Path_Ticks * Interval, Interval, Motion_Trace, Feet, Path, Path_Ticks + 1, &First_Obstruction, true, Candidate_Data->Movement_Context != 2);

			if ((Motion_Flags & (Boost_Combat_Policy::Motion_Stuck | Boost_Combat_Policy::Motion_Wall)) != 0
				&& (First_Obstruction < 0 || First_Obstruction <= Elapsed_Ticks))
			{
				Rejected |= 256;
				return false;
			}

			for (__int32 Tick = 0; Tick <= Path_Ticks; Tick += 1)
			{
				for (__int32 Axis = 0; Axis != 3; Axis += 1)
				{
					Head[Tick][Axis] = Path[Tick][Axis] + Aim_Point[Axis] - Render_Origin[Axis];
					// Score the calibrated hypotheses, not an uncalibrated ray
					// that is moved only after the confidence gate accepts it.
					if (Axis < 2) Head[Tick][Axis] += Start_Velocity[Axis] * Lead_Calibration_Ticks * Interval;
				}

				Travel[Tick] = Tick == 0 ? 0.f : Travel[Tick - 1] + __builtin_hypotf(Path[Tick][0] - Path[Tick - 1][0], Path[Tick][1] - Path[Tick - 1][1]);
			}

			float Motion[3] = { 1.f, 0.f, 0.f };

			float Horizontal = __builtin_hypotf(Start_Velocity[0], Start_Velocity[1]);

			if (Horizontal > 1.f)
			{
				Motion[0] = Start_Velocity[0] / Horizontal;

				Motion[1] = Start_Velocity[1] / Horizontal;
			}

			float Radius = Lead_Head == 1 ? 4.5f : 9.f;

			float Sigma_Net_Ticks = Timing.Sigma / Interval;

			float Last[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

			float Packets[9];

			Boost_Combat_Policy::Last_Arrival(Cycle_Chance, Age / Interval, Sigma_Net_Ticks, Elapsed_Ticks, Last, Packets);

			Byte_Manager::Copy_Bytes(1, Arrival_Cycle, sizeof(Arrival_Cycle), Cycle_Chance);

			Arrival_Age_Ticks = Age / Interval;

			Arrival_Sigma_Ticks = Sigma_Net_Ticks;

			Arrival_Ready = 1;

            static float Alternative_Path[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];
            static float Alternative_Travel[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];
            bool Alternative_Ready = false;

            if (Lead_Head == 1 && Records_Enabled == 1 && Interface_Prediction_Poses.Integer != 0)
            {
                float Correction[3] = {Start_Velocity[0] * Lead_Calibration_Ticks * Interval,
                    Start_Velocity[1] * Lead_Calibration_Ticks * Interval, 0.f};
                const bool Resolved = Lag_Records_Resolved(Candidate.Self, Candidate_Number) != 0;
                Pose_Model_Active = Pose_Model.Build(Candidate_Number, Path, Last, Elapsed_Ticks,
                    Correction, Travel, Motion, Resolved, Global_Variables->Real_Time, V7_Model_Epoch[Candidate_Number]);

                // One additional hull-tested path (v7.6.37). v7.6.38: only once the pose model can use it, and only
                // when it can put him somewhere else (Boost_Combat_Policy::Alternative_Path_Distinct): a no-jump
                // landing when the main path jumped again, or half the turn when that moves him far enough. It covers
                // the ticks the pose model reads, not the wait extension. A copy cost half the main path's timing
                // slots and traces from the frame budget the anti-aim planner shares.
                const bool Jumped = (Motion_Flags & Boost_Combat_Policy::Motion_Jumped) != 0;
                if (Pose_Model_Active && Elapsed_Ticks > 0 && !Scan_Over_Limit()
                    && (Jumped || Boost_Combat_Policy::Half_Turn_Can_Separate(Horizontal, Turn, Elapsed_Ticks * Interval)))
                {
                    int obstruction = -1; float end[3];
                    bool alternative_exhausted = false;
                    auto alternative_trace = [&](float* start, float* finish, Boost_Combat_Policy::Motion_Trace_Result* result) {
                        if (Scan_Over_Limit()) { alternative_exhausted = true; *result = {}; result->Start_Solid = 1; return; }
                        Motion_Trace(start, finish, result);
                    };
                    const int flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin,
                        Start_Velocity, Jumped ? Turn : Turn * .5f, Elapsed_Ticks * Interval, Interval,
                        alternative_trace, end, Alternative_Path, Elapsed_Ticks + 1, &obstruction,
                        !Jumped, Candidate_Data->Movement_Context != 2);
                    Alternative_Ready = !alternative_exhausted
                        && !(flags & (Boost_Combat_Policy::Motion_Stuck | Boost_Combat_Policy::Motion_Wall))
                        && Boost_Combat_Policy::Alternative_Path_Distinct(Path, Alternative_Path, Last, Elapsed_Ticks);
                    for (int tick = 0; Alternative_Ready && tick <= Elapsed_Ticks; ++tick)
                        Alternative_Travel[tick] = tick == 0 ? 0.f : Alternative_Travel[tick-1]
                            + __builtin_hypotf(Alternative_Path[tick][0]-Alternative_Path[tick-1][0],
                                Alternative_Path[tick][1]-Alternative_Path[tick-1][1]);
                    // Same record and inputs as the build above, so this cannot fail on its own; if it ever does,
                    // the single-path model is restored instead of losing the pose model for this shot
                    if (Alternative_Ready && !Pose_Model.Build(Candidate_Number, Path, Last, Elapsed_Ticks,
                        Correction, Travel, Motion, Resolved, Global_Variables->Real_Time, V7_Model_Epoch[Candidate_Number],
                        Alternative_Path, Alternative_Travel))
                    {
                        Alternative_Ready = false;
                        Pose_Model_Active = Pose_Model.Build(Candidate_Number, Path, Last, Elapsed_Ticks,
                            Correction, Travel, Motion, Resolved, Global_Variables->Real_Time, V7_Model_Epoch[Candidate_Number]);
                    }
                }
                if (Pose_Model_Active)
                {
                    const float pose_score = Pose_Model.Aim(Eye_Position, Mixture_Aim, Scan_Over_Limit);
                    Pose_Model_Active = pose_score > 0.f;
                    // Joint pose score ranks rays; the explicit threshold retains
                    // its existing positional-model units, avoiding yaw starvation.
                    if (Pose_Model_Active) {
                        const int yaw = Pose_Model.Selected_Yaw;
                        const bool alternative = Pose_Model.Path_Kind[Pose_Model.Selected] != 0;
                        for (int tick = 0; tick <= Elapsed_Ticks; ++tick)
                            for (int axis = 0; axis < 3; ++axis)
                                Head[tick][axis] = (alternative ? Alternative_Path[tick][axis] : Path[tick][axis])
                                    + Pose_Model.Head_Center[yaw][axis] - Pose_Model.Record->Origin[axis] + Correction[axis];
                        Mixture_Chance = Boost_Combat_Policy::Mixture_Hit(Head,
                            alternative ? Alternative_Travel : Travel, Last,
                            Elapsed_Ticks + 1, Eye_Position, Mixture_Aim, Motion, Radius);
                    }
                }
            }
            if (!Pose_Model_Active)
                Mixture_Chance = Boost_Combat_Policy::Mixture_Best_Aim(Head, Travel, Last,
                    Elapsed_Ticks + 1, Eye_Position, Motion, Radius, Mixture_Aim);


			// A clearly better moment within the next ticks (if his packet still hasn't come by then): wait for it, but
			// the lookahead horizon is separate from the shared optional wait budget.

			float Best_Later = 0.f;

			for (__int32 Wait = 1; !Pose_Model_Active && Wait <= Mixture_Wait_Ticks; Wait += 1)
			{
				float Later[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

				Boost_Combat_Policy::Last_Arrival(Cycle_Chance, Age / Interval + Wait, Sigma_Net_Ticks, Elapsed_Ticks + Wait, Later);

				float Later_Aim[3];

				Best_Later = max(Best_Later, Boost_Combat_Policy::Mixture_Best_Aim(Head, Travel, Later, Elapsed_Ticks + Wait + 1, Eye_Position, Motion, Radius, Later_Aim));
			}

			float Now = Global_Variables->Real_Time;

			if (Best_Later >= Mixture_Chance + 0.03f && Best_Later >= Mixture_Chance * 1.3f)
			{
				if (Combat_Waits[Candidate_Number].Hold(Now, Wait_Budget))
				{
					Rejected |= 32;
					return false;
				}

				Mixture_Waited = 1;
			}
			// Extrapolate_Sync (Boost_Combat_Policy::Sync_Hold): if a shot fired the moment his next update
			// reaches me would most likely still find him on that spot (his groups outlast my round trip),
			// hold this guess for it. When the update comes, Last[0] is that same chance and the shot goes.

			Sync_Still = Boost_Combat_Policy::Group_Outlasts(Cycle_Chance, (Elapsed - Age) / Interval + Arrival_Shift);

			if (Interface_Extrapolate_Sync.Integer == 1)
			{
				float Sync_Waited = Combat_Waits[Candidate_Number].Elapsed(Now);

				if (Boost_Combat_Policy::Sync_Hold(Last[0], Sync_Still, Sync_Waited, Boost_Combat_Policy::Sync_Wait_Limit(Mixture_Mean_Group, Interval))
					&& Combat_Waits[Candidate_Number].Hold(Now, Wait_Budget))
				{
					Rejected |= 32;
					return false;
				}
			}

			if (Mixture_Chance < Forecast_Minimum)
			{
                Forecast_Declined(Mixture_Chance);
				Rejected |= 16;
				return false;
			}

			Mixture_Waited = Combat_Waits[Candidate_Number].Had_Hold;
			Sync_Held_Ms = Mixture_Waited ? Combat_Waits[Candidate_Number].Elapsed(Now) * 1000.f : -1.f;

			// For the log and PREDICT CHECK: the likeliest packet count and the likeliest last tick

			Mixture_None = Last[0];

			for (__int32 Count = 0; Count != 9; Count += 1)
			{
				if (Packets[Count] > Packets[Phase.Cycles])
				{
					Phase.Cycles = Count;
				}
			}

			Phase.Confidence = Packets[Phase.Cycles];

			for (__int32 Tick = 0; Tick <= Elapsed_Ticks; Tick += 1)
			{
				if (Last[Tick] > Last[Mixture_Tick])
				{
					Mixture_Tick = Tick;
				}
			}

			Mixture_Tick_Share = Last[Mixture_Tick];

			Lead = max(0.f, Mixture_Tick + Lead_Calibration_Ticks) * Interval;

			Temporal_Confidence = Mixture_Chance;
		}
		else if (Phase.Cycles != 0)
		{
			Motion_Flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin, Start_Velocity, Turn, Lead, Interval, Motion_Trace, Feet);

			if ((Motion_Flags & Boost_Combat_Policy::Motion_Stuck) != 0)
			{
				Rejected |= 256;
				return false;
			}

			// A path that slides along a wall: PREDICT CHECK 2026-11-16 21:58, his feet within 12 units
			// 0 of 74 times (no wall, no landing: 34 of 257). Wait for a better moment.

			if ((Motion_Flags & Boost_Combat_Policy::Motion_Wall) != 0)
			{
				Rejected |= 256;
				return false;
			}
		}

		float Predicted[3] =
		{
			Feet[0] + Aim_Point[0] - Render_Origin[0],

			Feet[1] + Aim_Point[1] - Render_Origin[1],

			Feet[2] + Aim_Point[2] - Render_Origin[2]
		};

		if (Distribution == 1)
		{
			Byte_Manager::Copy_Bytes(1, Predicted, sizeof(Predicted), Mixture_Aim);

			// For PREDICT CHECK: the feet under the point aimed at

			Feet[0] = Mixture_Aim[0] - (Aim_Point[0] - Render_Origin[0]);

			Feet[1] = Mixture_Aim[1] - (Aim_Point[1] - Render_Origin[1]);

			Feet[2] = Mixture_Aim[2] - (Aim_Point[2] - Render_Origin[2]);
            if (Pose_Model_Active)
            {
                for (int Axis = 0; Axis < 3; ++Axis)
                {
                    Feet[Axis] = Pose_Model.Feet[Pose_Model.Selected][Axis];
                    Aim_Point[Axis] = Mixture_Aim[Axis] - Feet[Axis] + Render_Origin[Axis];
                }
                Lead = max(0.f, Pose_Model.Ticks[Pose_Model.Selected] + Lead_Calibration_Ticks) * Interval;
            }

		}

		// Line of fire: nothing in the way, or only his own model where I still see it
        if (!Combat_Inference::Forecast_Within_Weapon_Range(Eye_Position, Predicted, Weapon_Range)) {
            ++Aimbot_Forecast_Weapon_Range_Rejects; Rejected |= 1024; return false;
        }

		Autowall_Trace_Structure Sight_Trace;

		Autowall_Trace_Line(Eye_Position, Predicted, Local_Player, &Sight_Trace);

		if (Sight_Trace.Fraction < 0.97f && Sight_Trace.Entity != Candidate.Self)
		{
			Rejected |= 64;
			return false;
		}

		float Direction[3] =
		{
			Predicted[0] - Eye_Position[0],

			Predicted[1] - Eye_Position[1],

			Predicted[2] - Eye_Position[2]
		};

		float Angles[3] =
		{
			__builtin_atan2f(-Direction[2], __builtin_hypotf(Direction[0], Direction[1])) * 180.f / 3.1415927f,

			__builtin_atan2f(Direction[1], Direction[0]) * 180.f / 3.1415927f
		};

		if (!Compensate_Angles(Angles, Direction)) { Rejected |= 4; return false; }
        Vector_Normalize(Direction);
        const float Compensated_Pose_Score = Pose_Model_Active ? Pose_Model.Score(Eye_Position, Direction) : 0.f;
        auto* Forecast_Record=Head_From_Record&&Lag_Records_Count[Candidate_Number]>0
            ?&Lag_Records[Candidate_Number][Lag_Records_Newest[Candidate_Number]]:nullptr;
        Studio_Model_View Forecast_Model;
        const bool Forecast_Live_Valid=(!Lead_Head||!Forecast_Record)&&Forecast_Model.Read(Candidate.Self);
        float Forecast_Eye[3]{};
        const float* Source_Origin=Forecast_Record?Forecast_Record->Origin:Render_Origin;
        const bool Forecast_Translated=Combat_Inference::Forecast_Eye(Eye_Position,Source_Origin,Feet,Forecast_Eye);
        auto Forecast_Intersects=[&](float* ray){
            if(Lead_Head&&Pose_Model_Active)return Pose_Model.Score(Eye_Position,ray)>0.f;
            if(!Forecast_Translated)return false;
            if(Lead_Head&&Forecast_Record){float distance=0.f;
                return Lag_Records_Head_First(Forecast_Record,Head_Record_Candidate,Forecast_Eye,ray,&distance)!=0;}
            if(!Forecast_Live_Valid)return false;
            if(Lead_Head)return V7_Model_Head_First(Forecast_Model,Bones,Forecast_Eye,ray);
            const int group=V7_Model_First_Group(Forecast_Model,Bones,Forecast_Eye,ray);
            return group>=2&&group<=7;
        };
        // Head-only remains head-first even with spread sampling disabled.
        // Use the same record/translation that supplied the forecasted point.
        if(Lead_Head&&(Pose_Model_Active?Compensated_Pose_Score<=0.f:!Forecast_Intersects(Direction))){
            ++Aimbot_Forecast_Geometry_Rejects;Rejected|=4;return false;
        }
        if (V7_Effective.Spread > 0.f)
        {
            if (!V7_Spread.Allow(V7_Effective.Spread, V7_Spread_Amount,
                V7_Forward, V7_Right, V7_Up, Forecast_Intersects, Scan_Over_Limit)) { Rejected |= 4; return false; }
        }
        if (Pose_Model_Active && Compensated_Pose_Score <= 0.f)
        {
            Forecast_Declined(Compensated_Pose_Score);
            Rejected |= 4;
            return false;
        }

		Command->Tick_Number = Candidate.Tick_Number;

		Byte_Manager::Copy_Bytes(1, Command->Angles, sizeof(Command->Angles), Angles);

		In_Attack = Command->Buttons |= 1;

Statistics_Shot_Structure* Recorded_Shot = Statistics_Record_Shot(Candidate_Number, Lead_Head ^ 1, 0, 0.f, 0, 0.f, 0, Global_Variables->Time, Latency, Interpolation_Time, Global_Variables->Tick_Number - Candidate.Tick_Number, __builtin_sqrtf(Candidate.Distance), 0, 0.f, Candidate_Data->Health <= 0 ? 100 : Candidate_Data->Health);

		Recorded_Shot->Extrapolated = 1;
        if (Pose_Model_Active) {
            // v7.6.38: only the record's identity is kept here. Its hit groups are taken once PREDICT CHECK knows where
            // he really was when the shot ran (Forecast_Truth_Groups, Prediction_Poses.hpp), so no ray work at the shot
            const int context = Boost_Combat_Policy::Resolver_Context(Pose_Model.Record->Choked_Ticks,
                Pose_Model.Record->Network_Pitch, Pose_Model.Record->Movement_Context);
            Forecast_Learners[Candidate_Number].Reserve((unsigned)Recorded_Shot->Serial,
                Pose_Model.Record->Aim_Pitch, context, Pose_Model.Record_Index, Pose_Model.Record->Simulation_Time,
                Global_Variables->Real_Time);
            Statistics_Log("FORECAST SELECT -> #%d serial %d | yaw %d path %d tick %d | sparse mask %u | joint rank %.4f positional chance %.4f | graded at his true position",
                Candidate_Number, Recorded_Shot->Serial, Pose_Model.Selected_Yaw,
                Pose_Model.Path_Kind[Pose_Model.Selected], Pose_Model.Ticks[Pose_Model.Selected],
                Pose_Model.Record->Candidate_Mask, Compensated_Pose_Score, Mixture_Chance);
        }

        if (Pose_Model_Active) Statistics_Log("POSE PREDICT -> #%d serial %d | %d timing hypotheses | %d yaw candidates | selected tick %d | yaw state %d | modeled head score %.1f%%",
            Candidate_Number, Recorded_Shot->Serial, Pose_Model.Count, Pose_Model.Record->Candidate_Count,
            Pose_Model.Ticks[Pose_Model.Selected], Pose_Model.Record->Yaw_State, Compensated_Pose_Score * 100.f);

		Statistics_Set_Shot_Ray(Recorded_Shot, Eye_Position, Direction);

		Recorded_Shot->Lead = Lead;

Recorded_Shot->Extrapolation_Similarity = Candidate_Data->Velocity_Similarity;

		// Path_Log.hpp: his raw history, this shot, then his next second of updates (offline replay)

		Path_Log_Shot(Candidate_Number, Recorded_Shot->Serial, Statistics_Server_Time, Global_Variables->Real_Time, Interval, Latency, Eye_Position, Direction, Predicted, Feet, Lead, Distribution == 1 ? 2 : 1, Temporal_Confidence);

		// Where he really was when this shot ran (PREDICT CHECK in the log, Post_Data_Update.hpp)

		const __int8 Check_Started = Prediction_Check_Add(Candidate_Number, Candidate_Data->Update_Simulation_Time, Candidate_Data->Update_Origin, Feet, Start_Velocity, Phase.Cycles, Cycle, Statistics_Server_Time, Global_Variables->Real_Time, Eye_Position, Direction, Aim_Point[2] - Render_Origin[2], (Distribution == 1 || Phase.Cycles != 0) ? Lead_Calibration_Ticks : 0.f, Recorded_Shot->Serial);

		// v7.6.33: every forecast shot grades the arrival shift once his next update past this shot arrives
		if (Arrival_Ready == 1)
		{
			Arrival_Graders[Candidate_Number].Add(Arrival_Cycle, Arrival_Age_Ticks, Arrival_Sigma_Ticks, Arrival_Model_Elapsed,
				Candidate_Data->Update_Simulation_Time, Statistics_Server_Time, Global_Variables->Real_Time);

			if (Check_Started == 1) Prediction_Checks[Candidate_Number].Arrival_Shift = Arrival_Shift;
		}

		// What the prediction assumed, next to the MY SHOT line, so the next log can tell timing
		// errors from path errors
		Statistics_Log("PREDICT MOTION -> #%d | path %s | raw speed %.0f, start speed %.0f | turn %.0f deg/s | fit samples %d, ready %d, radius %.1f, radial error %.2f, phase error %.1f deg | head point %s (resolver candidate %d) height %.1f, live center %.1f, moved %.1f across",
			Candidate_Number, Arc_Used ? "recent arc" : "velocity", Speed,
			__builtin_hypotf(Start_Velocity[0], Start_Velocity[1]), Turn * 57.29578f,
			Arc.Count, Arc.Ready, Arc.Ready ? Arc.Radius : 0.f,
			Arc.Ready ? Arc.Radial_Error : 0.f, Arc.Ready ? Arc.Phase_Error * 57.29578f : 0.f,
			Head_From_Record == 1 ? "record" : "live", Head_Record_Candidate,
			Aim_Point[2] - Render_Origin[2], Live_Head_Offset[2],
			__builtin_hypotf(Aim_Point[0] - Render_Origin[0] - Live_Head_Offset[0], Aim_Point[1] - Render_Origin[1] - Live_Head_Offset[1]));

		if (Distribution == 1)
		{
			// Extrapolate_Sync: the chance at his next update, and the hold if this shot waited for it

			char Sync_Text[96];

			snprintf(Sync_Text, sizeof(Sync_Text), Sync_Held_Ms >= 0.f ? " | sync: %.0f%% still at his next update, %.0f ms since shared optional wait began" : " | sync: %.0f%% still at his next update", Sync_Still * 100.f, Sync_Held_Ms);

			Statistics_Log("PREDICT    -> #%d | distribution | his groups: %d seen, mean %.1f ticks, %.0f%% of 1-2 ticks | my shot %.0f ms after his update (%s; server clock %.0f, latency estimate %.0f) | no new packet %.0f%%, most likely %d packets (%.0f%%), last one most likely %d ticks after his update (%.0f%%) | aim chance %.1f%%%s%s | speed %.0f, turn %.0f deg/s%s | arrival shift %+d ticks (%d graded shots)", Candidate_Number, Mixture_Groups, Mixture_Mean_Group, Mixture_Short_Share * 100.f, Elapsed * 1000.f, Server_Clock == 1 ? "server clock" : "latency estimate", Elapsed_Server * 1000.f, Elapsed_Latency * 1000.f, Mixture_None * 100.f, Phase.Cycles, Phase.Confidence * 100.f, Mixture_Tick, Mixture_Tick_Share * 100.f, Mixture_Chance * 100.f, Mixture_Waited == 1 ? " (after waiting for a better moment)" : "", Sync_Text, Speed, Turn * 57.29578f, (Motion_Flags & Boost_Combat_Policy::Motion_Landed) != 0 ? " | lands" : "", Arrival_Shift, Candidate_Data->Prediction_Arrival_Calibration.Checks);
		}
		else
		{
			Statistics_Log("PREDICT    -> #%d | his cycle %.0f ms (+-%.0f) | my shot %.0f ms after his update (%s; server clock %.0f, latency estimate %.0f) | %d cycles (%.0f%% exact, %.0f%% temporal-safe; runner %d at %.0f%%) | speed %.0f, turn %.0f deg/s%s%s", Candidate_Number, Cycle * 1000.f, Sigma_Cycle * 1000.f, Elapsed * 1000.f, Server_Clock == 1 ? "server clock" : "latency estimate", Elapsed_Server * 1000.f, Elapsed_Latency * 1000.f, Phase.Cycles, Phase.Confidence * 100.f, Temporal_Confidence * 100.f, Phase.Runner_Up_Cycles, Phase.Runner_Up_Confidence * 100.f, Speed, Turn * 57.29578f, (Motion_Flags & Boost_Combat_Policy::Motion_Landed) != 0 ? " | lands" : "", (Motion_Flags & Boost_Combat_Policy::Motion_Wall) != 0 ? " | slides on a wall" : "");
		}

		return true;
	}

	void Scan_Forecasts()
	{
		if (In_Attack == 0 && Interface_Extrapolate.Integer == 1)
		{
			for (Target_Structure& Candidate : Sorted_Target_List)
			{
				if (Try_Forecast(Candidate)) break;
			}
		}
	}

	// AIM WAIT / AIM DETAIL every 5 s while the weapon is ready and nothing was accepted
	void Log_Wait()
	{
		// This point is reached only with a ready weapon and ammunition.
		static float Next_Wait_Log;
		// Every 5 s; the mask combines the reasons of every rejected scan since the last line (all candidates), so
		// nothing seen between lines is lost.

		static unsigned int Aim_Wait_Mask;

		static unsigned int Aim_Wait_Scans;

		if (In_Attack == 0 && Sorted_Target_List.empty() == 0)
		{
	        Combat_Block_Reason = (Rejected & 4096) ? "duplicate or invalid shot input" : (Rejected & 16) ? "prediction confidence"
	            : (Rejected & 1024) ? "forecast range limit" : (Rejected & 128) ? "prediction timing"
	            : (Rejected & 2048) ? "packet rhythm" : (Rejected & 256) ? "prediction motion"
                : (Rejected & 32) ? "optional wait" : (Rejected & 64) ? "forecast obstruction"
                : (Rejected & 1) ? "record validity" : "geometry";
			Aim_Wait_Mask |= Rejected;

			Aim_Wait_Scans += 1;
		}

		if (In_Attack == 0 && Sorted_Target_List.empty() == 0 && (Global_Variables->Real_Time >= Next_Wait_Log || Next_Wait_Log - Global_Variables->Real_Time > 11.f))
		{
			unsigned int Rejected_Since = Aim_Wait_Mask;

			unsigned int Scans_Since = Aim_Wait_Scans;

			Aim_Wait_Mask = 0;

			Aim_Wait_Scans = 0;
	int Valid = 0, Breaking = 0;
			for (const Target_Structure& Candidate : Sorted_Target_List)
			{
				int Number = *(__int32*)((unsigned __int32)Candidate.Self + 80);
				if (Number <= 0 || Number >= 65) continue;
				Valid += Candidate.Valid != 0;
		Breaking += Players_Data[Number].Will_Break != 0;
			}
	Statistics_Log("AIM WAIT -> weapon ready | candidates %d | valid records %d | predicted breaks %d | extrapolate %d | record checks disabled %d | rejection mask %u over %u scans (1 record, 2 point, 4 ray, 8 no extrapolation, 16 confidence, 32 optional wait, 64 obstruction, 128 timing, 256 motion, 512 bones, 1024 range, 2048 rhythm, 4096 duplicate/invalid input) | no accepted aim point", (int)Sorted_Target_List.size(), Valid, Breaking, Interface_Extrapolate.Integer, Lag_Records_Auto_Off, Rejected_Since, Scans_Since);
	        Statistics_Log("AIM DETAIL -> last scan | poses searched %d | valid record visits %d | incompatible visits %d | geometric points %d | blocked world checks %d | low wall damage %d | full-coverage rejects %d | budget stops %d | engine check rejects %d | live point rejects %d | spread sampled %d valid %d | yield rejects %d",
	            Record_Diagnostics.Pose_Searches, Record_Diagnostics.Valid_Records, Record_Diagnostics.Incompatible_Records,
	            Record_Diagnostics.Geometry_Options, Record_Diagnostics.World_Blocked, Record_Diagnostics.Low_Damage,
	            Record_Diagnostics.Coverage_Rejections, Record_Diagnostics.Budget_Stops, Record_Diagnostics.Engine_Disagreements,
	            Live_Point_Rejections, Spread_Sample.Sampled,
	            Spread_Sample.Sampled && Combat_Angle_Finite(Spread_Sample.Value) && Spread_Sample.Value >= 0.f,Record_Diagnostics.Yield_Rejections);
			Next_Wait_Log = Global_Variables->Real_Time + 5.f;
		}
	}

	// The attack this command carries (aimbot or manual): fire-time logging, spread on manual shots, packet choice
	void Finish_Attack()
	{
		if ((Command->Buttons & 1) == 1)
	    {
            if (In_Attack == 0) {
                float saved[3]; __builtin_memcpy(saved, Command->Angles, sizeof(saved));
                if (!Compensate_Angles(Command->Angles, nullptr) || !Tap_Ready()) {
                    __builtin_memcpy(Command->Angles, saved, sizeof(saved));
                    Command->Buttons &= ~1; return;
                }
                Statistics_On_Manual_Shot(Global_Variables->Time);
            }
	        Combat_Block_Reason = "attack created";
			if (In_Attack != 0 && Statistics_Pending_Count() > 0)
			{
				auto* Shot = Statistics_Pending_At(Statistics_Pending_Count() - 1);
				Shot->Input_Command = V7_Command.Input;
	            Statistics_Log("SHOT TIMING -> serial %d | outgoing %.0f ms | incoming %.0f ms | execution %.3f | interval %.4f | clock %s | record sim %.3f",
	                Shot->Serial, Shot->Timing.Outgoing * 1000.f, Shot->Timing.Incoming * 1000.f,
	                Shot->Timing.Execution_Time, Shot->Timing.Interval, Shot->Timing.Server_Clock ? "tickbase" : "fallback", Shot->Record_Simulation_Time);
				if (Shot->Target > 0 && Shot->Target < 65) Combat_Waits[Shot->Target].Reset();
				Statistics_Log("SHOT COMMAND -> serial %d | input %d | tick %d | target %d | hide shot %d | weapon data %08X | aim %s", Shot->Serial, Shot->Input_Command, Command->Tick_Number, Shot->Target, Hide_Shot_Active, (unsigned int)Shot->Weapon_Aim_Key, Shot->Body ? "body" : "head");
			}
			Command->Random_Seed = 32;

			Command->Command_Number = -2076434770;

			In_Attack = 1;
            if (Interface_One_Tap.Integer) {
                Tap_State().Commit((unsigned int)V7_Command.Input, Statistics_Server_Time);
                ++Precision_Tap_Attacks;
            }

			Send_Packet = Interface_Alternative.Integer * 2;

			if (Hide_Shot_Active == 1)
			{
				// Hide_Shot: choke the shot and send it with the next (anti-aim) command in one packet.
				// The networked eye angles never show the aim angles, and the server runs both commands
				// in the same tick, so the pose it ends that tick with is the anti-aim one.

				Send_Packet = 0;

				Force_Send_Packet = 1;

				// Nothing was sent from here: the fake-lag distance check keeps measuring
				// from the last origin that really went out

				Byte_Manager::Copy_Bytes(1, Local_Networked_Origin, sizeof(Local_Networked_Origin), Previous_Networked_Origin);
			}

			Shot_Time = Global_Variables->Time;

			Statistics_Last_Shot_Server_Time = Statistics_Server_Time;
			Statistics_Last_Shot_Weapon = Weapon;

			Crosshair_Shot_Time = Global_Variables->Real_Time;
	        Statistics_Log("FIRE CADENCE -> input %d | weapon %s | observed cycle %.0f ms | native-ready slack %d ticks | model clock %s | shift %d ordinal %d",
	            V7_Command.Input, V7_Weapons[V7_Current_Weapon].Class,
	            V7_Weapons[V7_Current_Weapon].Observed_Cycle * 1000.f, Statistics_Fire_Slack_Ticks,
	            Statistics_Server_Time_Fallback ? "fallback" : "tickbase", V7_Command.Shift, V7_Command.Ordinal);
		}
	}

	void Run()
	{
		Begin();
		Scan_Targets();
		Scan_Forecasts();
		Statistics_Perf_Add(Statistics_Perf_Scan, Scan_Start);
		Log_Wait();
		Finish_Attack();
	}
};

void Aimbot_Scan_And_Fire(Command_Structure* Command, void* Local_Player, void* Weapon, Global_Variables_Structure* Global_Variables, float* Local_Origin, float Latency, float Interpolation_Time, float Lead_Air_Accelerate, __int8 Records_Enabled, __int8 Hide_Shot_Active, float* Previous_Networked_Origin, __int8& Send_Packet, __int8& Force_Send_Packet, __int8& In_Attack, auto& Angle_Vectors, auto& Vector_Normalize, auto& Compress_Angle, auto& Record_Valid, auto& Record_Tick)
{
	Aimbot_Scan<std::remove_reference_t<decltype(Angle_Vectors)>, std::remove_reference_t<decltype(Vector_Normalize)>,
		std::remove_reference_t<decltype(Compress_Angle)>, std::remove_reference_t<decltype(Record_Valid)>,
		std::remove_reference_t<decltype(Record_Tick)>> Scan{ Command, Local_Player, Weapon, Global_Variables, Local_Origin,
		Latency, Interpolation_Time, Lead_Air_Accelerate, Records_Enabled, Hide_Shot_Active, Previous_Networked_Origin,
		Send_Packet, Force_Send_Packet, In_Attack, Angle_Vectors, Vector_Normalize, Compress_Angle, Record_Valid, Record_Tick };

	Scan.Run();
}
