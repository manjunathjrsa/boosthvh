#include "../diagnostics/Head_Trace_Capture.hpp"
#include "../prediction/Prediction_Path.hpp"
#include "Shot_Range.hpp"

// Aimbot: the target scan and the shot (forty-fifth round). This was the body of the "weapon can fire" block in
// Redirected_Copy_Command (Copy_Command.hpp) and is moved here unchanged, twelve indents less. Every label it jumps
// to is inside it. What it needs from Copy_Command (the command, my player, the timing values, the lambdas there)
// comes in as parameters; Send_Packet, Force_Send_Packet and In_Attack by reference, because the shot sets them.

// The enemies Copy_Command sorted for this command (was a struct and a static vector inside Copy_Command)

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
};

std::vector<Target_Structure> Sorted_Target_List;

void Aimbot_Scan_And_Fire(Command_Structure* Command, void* Local_Player, void* Weapon, Global_Variables_Structure* Global_Variables, float* Local_Origin, float Latency, float Interpolation_Time, float Lead_Air_Accelerate, __int8 Records_Enabled, __int8 Hide_Shot_Active, float* Previous_Networked_Origin, __int8& Send_Packet, __int8& Force_Send_Packet, __int8& In_Attack, auto& Angle_Vectors, auto& Vector_Normalize, auto& Compress_Angle, auto& Record_Valid, auto& Record_Tick)
{
	size_t Target_Number = 0;
	unsigned int Rejected = 0;
    Lag_Records_Scan_Diagnostics Record_Diagnostics;
    int Live_Point_Rejections = 0;
    int Forecast_Points_Checked = 0, Forecast_Alternates_Accepted = 0;
    static unsigned int Forecast_Head_Rejections = 0;
    static float Next_Forecast_Head_Log = 0.f;
    auto Note_Forecast_Head_Rejection = [&]()
    {
        ++Forecast_Head_Rejections;
        const float Now = Global_Variables->Real_Time;
        if (Now >= Next_Forecast_Head_Log || Now < Next_Forecast_Head_Log - 5.f)
        {
            Statistics_Log("FORECAST HEAD -> rejected %u non-head-first compensated rays | mandatory with spread minimum zero | client geometry only; no added firing wait",
                Forecast_Head_Rejections);
            Next_Forecast_Head_Log = Now + 5.f;
        }
    };

	using Get_Eye_Position_Type = void(__thiscall*)(void* Entity, float* Eye_Position);

	float Eye_Position[3];

	Get_Eye_Position_Type(604058320)(Local_Player, Eye_Position);
    float V7_Spread_Amount = 0.f;
    float V7_Forward[3]{}, V7_Right[3]{}, V7_Up[3]{};
    Weapon_Spread_Sample Spread_Sample;

	auto Compensate_Angles = [&](float* Angles, float* Direction) -> void
	{
        Weapon_Spread = Spread_Sample.Get(Interface_Head_Point_Search.Integer != 0,[&]()
        {
            Weapon_Spread = -1.f;
            using Primary_Attack_Type = void(__thiscall**)(void* Weapon);
            (*Primary_Attack_Type(*(unsigned __int32*)Weapon + 856))(Weapon);
            const float sampled = Combat_Sanitize_Weapon_Spread(Weapon_Spread);
            Weapon_Spread = 0.f;
            return sampled;
        });
        const float Safe_Spread = Combat_Sanitize_Weapon_Spread(Weapon_Spread);
        Weapon_Spread = 0.f;
        V7_Spread_Amount = Safe_Spread;

		float Spread[3] =
		{
			-0.041726127f * Safe_Spread,

			-0.015735209f * Safe_Spread,

			1.f
		};

		Vector_Normalize(Spread);

		float Forward[3];

		Angle_Vectors(Angles, Forward, nullptr, nullptr);

		float Rotation[2];
		Combat_Compute_Spread_Rotation(Spread[0], Forward[2], Rotation);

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

		Weapon_Spread = 0.f;
	};

	using Get_Weapon_Data_Type = void*(__thiscall*)(void* Weapon);

	Current_Weapon_Aim_Key = (std::uintptr_t)Get_Weapon_Data_Type(604037872)(Weapon);
	float Weapon_Range = *(float*)(Current_Weapon_Aim_Key + 2020);
    auto Make_Head_Ray = [&](const float* point, float* direction) -> bool
    {
        if (!Shot_Point_In_Range(Eye_Position,point,Weapon_Range,0.f)) return false;
        for (int axis=0;axis<3;++axis) direction[axis]=point[axis]-Eye_Position[axis];
        float angles[3] = {std::atan2(-direction[2],std::hypot(direction[0],direction[1]))*57.2957795f,
            std::atan2(direction[1],direction[0])*57.2957795f,0.f};
        Compensate_Angles(angles,direction); Vector_Normalize(direction);
        return Combat_Angle_Finite(direction[0]) && Combat_Angle_Finite(direction[1]) && Combat_Angle_Finite(direction[2]);
    };
	Recent_Player_Data_Number = 0;

	// Hitscan_Time_Limit (ms): once the scan has taken this long, the remaining targets only get
	// their main point tested (one trace), not Body_Aim_Lethal and the hitscan points (up to 20)

	double Scan_Start = Statistics_Perf_Now();
    Combat_Block_Reason = Sorted_Target_List.empty() ? "no target" : "geometry";
    Combat_Selected_Record_Age = -1;
    Combat_Selected_Context = -1;

	auto Scan_Over_Limit = [&]() -> __int8
	{
		if (Interface_Hitscan_Time_Limit.Floating_Point <= 0.f)
		{
			return 0;
		}

		return Statistics_Perf_Now() - Scan_Start > Interface_Hitscan_Time_Limit.Floating_Point
            || (V7_Shift.In_Burst && V7_Now_Ms() - V7_Shift.Scan_Start > 4.);
	};

	Traverse_Sorted_Target_List_Label:
	{
		if (Target_Number != Sorted_Target_List.size())
		{
			Target_Structure* Target = &Sorted_Target_List.at(Target_Number);
			if (Target->Valid == 0) Rejected |= 1;

			if (Target->Valid == 1)
			{
				Redirected_Compute_Torso_Rotation((void*)(*(unsigned __int32*)((unsigned __int32)Target->Self + 3968) - 148));

				using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);

				float Bones[128][3][4];

				// Rebuilt, not the frame's cached bones: the torso rotation set just above (the resolver's angle)
				// is only in a fresh setup, as in Lag_Records_Setup_Bones

				Lag_Records_Force_Bones(Target->Self);

				const bool Bones_Ready = Setup_Bones_Type(604209888)((void*)((unsigned __int32)Target->Self + 4), Bones, sizeof(Bones) / sizeof(Bones[0]), 524032, Global_Variables->Time) == 1;
				if (!Bones_Ready) Rejected |= 512;
				if (Bones_Ready)
				{
                    Player_Data_Structure* Aim_Player_Data = &Players_Data[*(__int32*)((unsigned __int32)Target->Self + 80)];
                    constexpr __int8 Aim_Body = 0; // Head only at every health level.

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
							}

							// Head only: the bullet's first hitbox on him must be the head (Aim_Intersection is ignored).
							// A valid head shot must meet the head first.

							if (Autowall_Group != 1)
							{
								return 0;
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
							return Trace.Group == 1;
						}

						return 0;
					};

                    Studio_Model_View Model;
                    if (!Model.Read(Target->Self) || Model.Head < 0)
                    {
                        Rejected |= 512;
                        ++Target_Number;
                        goto Traverse_Sorted_Target_List_Label;
                    }
                    const int Head_Bone = Model.Head_Bone;
                    float* Hitbox_Minimum = Model.Minimum(Model.Head);
                    float* Hitbox_Maximum = Model.Maximum(Model.Head);

					float Hitbox_Center[3]
					{
						(Hitbox_Minimum[0] + Hitbox_Maximum[0]) / 2.f,

						(Hitbox_Minimum[1] + Hitbox_Maximum[1]) / 2.f,

						(Hitbox_Minimum[2] + Hitbox_Maximum[2]) / 2.f
					};

                    float Target_Origin[3];
                    if (!Head_Vertical_Point(Bones[Head_Bone], Hitbox_Minimum, Hitbox_Maximum,
                        Unarmed_Head_Height(*(__int32*)((unsigned __int32)Target->Self + 80), Interface_Aim_Height.Floating_Point), Target_Origin))
                    {
                        Rejected |= 512;
                        ++Target_Number;
                        goto Traverse_Sorted_Target_List_Label;
                    }

                    __int8 Lethal = 0;
                    float Lethal_Damage = 0.f;
                    __int32 Target_Health = Aim_Player_Data->Health <= 0 ? 100 : Aim_Player_Data->Health;

					__int8 Record_Found = 0;

					__int8 Record_Override = 0;

					__int8 Head_Disallowed = 0;

					Lag_Records_Aim_Structure Record_Aim;

					__int32 Record_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

                    if (Records_Enabled == 1 && Aim_Body == 0 && Scan_Over_Limit() == 0
                        && Lag_Record_Validation[Record_Number].Permit(Global_Variables->Real_Time))
                    {
                        const bool Recovery_Probe = Lag_Record_Validation[Record_Number].Recovering;
                        const int Record_Resolver = Lag_Records_Resolver_Index(Target->Self, Record_Number, &Record_Override);
                        if (Record_Resolver >= 0)
                        {
                            auto Try_Record_Pose = [&](int Candidate_Index, int Point_Limit, bool On_Shot_Only = false) -> bool
                            {
                                if (Recovery_Probe && (Candidate_Index != Record_Resolver || Record_Override != 0 || On_Shot_Only)) return false;
                                if (!Lag_Records_Scan_Head(Target->Self, Record_Number,
                                    Eye_Position, Local_Player, Weapon, Candidate_Index, Record_Valid,
                                    &Record_Aim, Scan_Over_Limit, Make_Head_Ray, &Record_Diagnostics, Point_Limit, Recovery_Probe, On_Shot_Only)) return false;

                                if (Record_Aim.Age == 0 && (Record_Override == 0 || On_Shot_Only))
                                {
                                    const bool Alternative = Candidate_Index != Record_Resolver;
                                    void* State = Lag_Records_Animation_State(Target->Self);
                                    bool Pose_Ready = !Alternative || State != nullptr;
                                    if (Alternative && State)
                                    {
                                        Lag_Records_Apply_Angle(State, Record_Aim.Record->Candidate_Angle[Candidate_Index]);
                                        static float Alternative_Bones[128][3][4];
                                        Pose_Ready = Lag_Records_Setup_Bones(Target->Self, Alternative_Bones) != 0;
                                    }
                                    float Check_Direction[3] = {Record_Aim.Point[0] - Eye_Position[0],
                                        Record_Aim.Point[1] - Eye_Position[1], Record_Aim.Point[2] - Eye_Position[2]};
                                    Vector_Normalize(Check_Direction);
                                    if (Interface_Head_Point_Search.Integer != 0) Make_Head_Ray(Record_Aim.Point,Check_Direction);
                                    int Check_Group = 0;
                                    __int8 Check_Penetrated = 0;
                                    const float Check_Damage = Pose_Ready ? Autowall_Damage(Eye_Position,
                                        Check_Direction, Local_Player, Weapon, Target->Self, &Check_Group,
                                        &Check_Penetrated) : 0.f;
                                    // Return the rendered pose to the resolver's current choice
                                    // on every exit, including failed bone/trace checks.
                                    if (Alternative && State)
                                    {
                                        Redirected_Compute_Torso_Rotation(State);
                                        Lag_Records_Force_Bones(Target->Self);
                                    }
                                    if (!Alternative && Check_Damage > 0.f)
                                    {
                                        const bool Skeleton_Valid = Check_Group >= 1 && Check_Group <= 7;
                                        ++Statistics_Hitbox_Checks;
                                        Statistics_Hitbox_Agree += Skeleton_Valid;
                                        Lag_Records_On_Check(Record_Number, Skeleton_Valid,
                                            Global_Variables->Real_Time, Record_Aim.Simulation_Time);
                                    }
                                    if (Check_Damage <= 0.f || Check_Group != 1)
                                    {
                                        ++Record_Diagnostics.Engine_Disagreements;
                                        return false;
                                    }
                                }
                                if (Lag_Record_Validation[Record_Number].Recovering) return false;
                                return true;
                            };
                            auto* Newest_Rec = Lag_Records_Count[Record_Number] > 0
                                ? &Lag_Records[Record_Number][Lag_Records_Newest[Record_Number]] : nullptr;
                            int Head_Box = -1;
                            if (Newest_Rec)
                            {
                                for (int B = 0; B < Newest_Rec->Hitbox_Count; ++B)
                                    if (Newest_Rec->Group[B] == 1) { Head_Box = B; break; }
                                const float Now_Wall = Global_Variables->Real_Time;
                                if (Head_Box >= 0 && (Now_Wall - Aim_Player_Data->Cold_Wall_Time >= 0.15f || Now_Wall < Aim_Player_Data->Cold_Wall_Time))
                                {
                                    const float* E_Org = Newest_Rec->Origin;
                                    const float Dx = E_Org[0] - Eye_Position[0], Dy = E_Org[1] - Eye_Position[1];
                                    const float Len = __builtin_hypotf(Dx, Dy);
                                    if (Len > 16.f)
                                    {
                                        Aim_Player_Data->Cold_Wall_Left[0] = -Dy / Len;
                                        Aim_Player_Data->Cold_Wall_Left[1] = Dx / Len;
                                        const float Z_Head = E_Org[2] + (Aim_Player_Data->Prediction_Ducked ? 46.f : 64.f);
                                        float Left_Pt[3] = { E_Org[0] + Aim_Player_Data->Cold_Wall_Left[0] * 18.f, E_Org[1] + Aim_Player_Data->Cold_Wall_Left[1] * 18.f, Z_Head };
                                        float Right_Pt[3] = { E_Org[0] - Aim_Player_Data->Cold_Wall_Left[0] * 18.f, E_Org[1] - Aim_Player_Data->Cold_Wall_Left[1] * 18.f, Z_Head };
                                        Autowall_Trace_Structure Trace_L, Trace_R;
                                        Autowall_Trace_Line_World(Eye_Position, Left_Pt, &Trace_L);
                                        Autowall_Trace_Line_World(Eye_Position, Right_Pt, &Trace_R);
                                        Aim_Player_Data->Cold_Wall_Side = (__int8)Resolver_Wall_Edge_Side(Trace_L.Fraction, Trace_R.Fraction);
                                        Aim_Player_Data->Cold_Wall_Time = Now_Wall;
                                    }
                                }
                            }
                            const int Context = Boost_Combat_Policy::Resolver_Context(Aim_Player_Data->Choked_Ticks,
                                Aim_Player_Data->Network_Pitch, Aim_Player_Data->Movement_Context);
                            const int Count = min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates);
                            float Pending[8]{}, Context_Pending[8]{};
                            if (!Recovery_Probe && !Record_Override && Lag_Records_Resolved(Target->Self, Record_Number))
                                Bruteforce_Pending_Counts(Record_Number, Context, Pending, Context_Pending, Count);
                            auto Score_Resolver_Candidate = [&](int Candidate) -> float
                            {
                                const float Ctx_Shots = Bruteforce_Context_Shots[Record_Number][Context][Candidate] + Context_Pending[Candidate];
                                float Score = Bruteforce_Resolver_Mean(Record_Number, Context, Aim_Player_Data->Yaw_State, Candidate)
                                    / (1.f + .5f * Pending[Candidate] + .5f * Context_Pending[Candidate]);
                                Score += Resolver_Jitter_Prior(Bruteforce_Angles[Candidate], Aim_Player_Data->Yaw_State,
                                    Aim_Player_Data->Yaw_Flip_Streak, Aim_Player_Data->Yaw_Flip_Average, Ctx_Shots);
                                if (Newest_Rec && Candidate < Newest_Rec->Candidate_Count)
                                {
                                    Score += Resolver_Anim_Context_Fade(Newest_Rec->Candidate_Prior[Candidate],
                                        Ctx_Shots, Aim_Player_Data->Choked_Ticks);
                                    if (Head_Box >= 0)
                                    {
                                        const float Cand_Head[3] = {
                                            Newest_Rec->Matrix[Candidate][Head_Box][0][3],
                                            Newest_Rec->Matrix[Candidate][Head_Box][1][3],
                                            Newest_Rec->Matrix[Candidate][Head_Box][2][3]
                                        };
                                        Score += Resolver_Freestand_Cold_Prior(Cand_Head, Newest_Rec->Origin,
                                            Aim_Player_Data->Cold_Wall_Left, Aim_Player_Data->Cold_Wall_Side, Ctx_Shots);
                                    }
                                }
                                return Score;
                            };
                            if (Interface_Resolver_On_Shot.Integer == 1 && !Recovery_Probe && !Record_Override
                                && Lag_Records_Resolved(Target->Self, Record_Number))
                            {
                                const int Zero_Index = Lag_Records_Zero_Index();
                                if (Zero_Index >= 0 && Zero_Index != Record_Resolver
                                    && Lag_Records_Has_On_Shot(Record_Number, Record_Valid)
                                    && Try_Record_Pose(Zero_Index, 8, true))
                                {
                                    Record_Found = 1;
                                    Record_Override = 1;
                                }
                            }
                            int Primary_Target = Record_Resolver;
                            if (!Record_Found)
                            {
                                if (!Recovery_Probe && !Record_Override && Interface_Bruteforce_Adaptive.Integer == 1
                                    && Aim_Player_Data->Memory_Tolerance == 0 && Lag_Records_Resolved(Target->Self, Record_Number))
                                {
                                    float Ctx_Shots_Total = 0.f, Ctx_Hits_Total = 0.f;
                                    for (int C = 0; C < Count; ++C)
                                    {
                                        Ctx_Shots_Total += Bruteforce_Context_Shots[Record_Number][Context][C];
                                        Ctx_Hits_Total += Bruteforce_Context_Head_Hits[Record_Number][Context][C];
                                    }
                                    if (Ctx_Shots_Total < 1.f && Ctx_Hits_Total < 0.5f)
                                    {
                                        int Cold_Best = -1;
                                        float Cold_Score = -1e30f;
                                        for (int C = 0; C < Count; ++C)
                                        {
                                            const float S = Score_Resolver_Candidate(C);
                                            if (S > Cold_Score) { Cold_Score = S; Cold_Best = C; }
                                        }
                                        if (Cold_Best >= 0) Primary_Target = Cold_Best;
                                    }
                                }
                                Record_Found = Try_Record_Pose(Primary_Target, 16);
                            }
                            // One evidence-ranked alternative, then one rotating probe.
                            // Reserve in-flight attempts so latency cannot spend both
                            // probes repeatedly on the same unconfirmed hypothesis.
                            if (!Record_Found && !Recovery_Probe && !Lag_Record_Validation[Record_Number].Recovering
                                && !Record_Override && Lag_Records_Resolved(Target->Self, Record_Number))
                            {
                                int Best = -1;
                                float Best_Score = -1e30f;
                                for (int Offset = 0; Offset < Count; ++Offset)
                                {
                                    const int Candidate = (Lag_Records_Probe_Cursor[Record_Number] + Offset) % Count;
                                    if (Candidate == Primary_Target) continue;
                                    const float Score = Score_Resolver_Candidate(Candidate);
                                    if (Score > Best_Score) { Best_Score = Score; Best = Candidate; }
                                }
                                int Probes = 0;
                                if (Best >= 0 && !Scan_Over_Limit())
                                { ++Probes; Record_Found = Try_Record_Pose(Best, 2); }
                                for (int Attempt = 0; !Record_Found && Attempt < Count && Probes < 3 && !Scan_Over_Limit(); ++Attempt)
                                {
                                    const int Alternative = Lag_Records_Probe_Cursor[Record_Number]++ % Count;
                                    if (Alternative == Primary_Target || Alternative == Best) continue;
                                    ++Probes;
                                    Record_Found = Try_Record_Pose(Alternative, 2);
                                    if (Record_Found) break;
                                }
                            }
                            if (Record_Found)
                                Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Record_Aim.Point);
                            else
                                Head_Disallowed = V7_Effective.Coverage == 2;
                        }
                    }

					// Hitscan (needs Autowall): if the chosen point can't be hit, even through walls, scan stomach, chest
					// and legs and take the one that does the most damage. Without it a blocked head means no shot at all.

					__int8 Skip_Target = 0;

					if (Interface_Autowall.Integer == 1 && Record_Found == 0)
					{
						auto Trace_Point = [&](float* Point, __int32* Group, __int8* Penetrated) -> float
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

							*Penetrated = Scan_Penetrated;

							Scan_Damage = Autowall_Apply_Armor(Scan_Damage, *Group, Weapon, Target->Self);

							if (Scan_Penetrated == 1)
							{
								if (Scan_Damage < Autowall_Required_Damage(Target->Self))
								{
									return 0.f;
								}
							}

							return Scan_Damage;
						};

                        struct Scan_Cache_Entry { float Point[3]; int Group; float Damage; __int8 Penetrated; };
                        Scan_Cache_Entry Scan_Cache[24];
                        int Scan_Cache_Count = 0;
                        auto Scan_Point = [&](float* Point, int* Group, __int8* Penetrated = nullptr) -> float
                        {
                            for (int Index = 0; Index < Scan_Cache_Count; ++Index)
                            {
                                auto& Cached = Scan_Cache[Index];
                                if (Cached.Point[0] == Point[0] && Cached.Point[1] == Point[1] && Cached.Point[2] == Point[2])
                                {
                                    *Group = Cached.Group;
                                    if (Penetrated) *Penetrated = Cached.Penetrated;
                                    return Cached.Damage;
                                }
                            }
                            *Group = 0;
                            __int8 Through_Wall = 0;
                            float Damage = Trace_Point(Point, Group, &Through_Wall);
                            if (Penetrated) *Penetrated = Through_Wall;
                            if (Scan_Cache_Count < 24)
                            {
                                auto& Cached = Scan_Cache[Scan_Cache_Count++];
                                for (int Axis = 0; Axis < 3; ++Axis) Cached.Point[Axis] = Point[Axis];
                                Cached.Group = *Group;
                                Cached.Damage = Damage;
                                Cached.Penetrated = Through_Wall;
                            }
                            return Damage;
                        };
						__int32 Chosen_Group;

						float Chosen_Damage = Scan_Point(Target_Origin, &Chosen_Group);

						__int8 Chosen_Ok = 0;

						if (Chosen_Damage > 0.f)
						{
							Chosen_Ok = Chosen_Group == 1;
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

											__int8 Point_Penetrated = 0;

											float Point_Damage = Scan_Point(World_Point, &Point_Group, &Point_Penetrated);

											if (Point_Group == 1)
											{
												if (Point_Damage > Best_Head_Damage)
												{
													Best_Head_Damage = Point_Damage;

													Byte_Manager::Copy_Bytes(1, Best_Head_Point, sizeof(Best_Head_Point), World_Point);
												}

												// r12.1: an open head point can't be beaten (faces come before corners, so it is also the
												// most central one found); stop tracing the rest

												if (Point_Damage > 0.f && Point_Penetrated == 0)
												{
													Point_Number = 14;

													goto Head_Points_Label;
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

                                // A head that cannot be hit never falls back to the body.
							}
						}
					}

					Hitscan_Done_Label:

					// Safe_Point 2: no shot without a safe head point.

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
						Compensate_Angles(Angles, Direction);
					}

					// A record shot is checked with my hitbox math (the game's trace only knows where he is now),
					// along the real bullet direction that Compensate_Angles returned

					__int8 Can_Shoot = 0;

					if (Skip_Target == 0)
					{
						if (Record_Found == 1)
						{
							Vector_Normalize(Direction);

							Can_Shoot = Record_Valid(Record_Aim.Simulation_Time) && Lag_Records_Verify(&Record_Aim, Eye_Position, Direction);

							Autowall_Last_Damage = Record_Aim.Damage;

							Autowall_Last_Penetrated = Record_Aim.Penetrated;
						}
						else
						{
							Can_Shoot = Perform_Trace(Direction);
						}
					}

					if (Can_Shoot == 1 && Lethal == 1 && Autowall_Last_Damage < Target_Health)
						Can_Shoot = 0;
                    if (Can_Shoot && V7_Effective.Spread > 0.f)
                    {
                        auto Intersects = [&](float* Ray)
                        {
                            int Group = 0;
                            if (Record_Found)
                            { float Distance; Group = Lag_Records_First_Group(Record_Aim.Record, Record_Aim.Candidate, Eye_Position, Ray, &Distance); }
                            else Group = V7_Model_First_Group(Model, Bones, Eye_Position, Ray);
                            return Group == 1;
                        };
                        Can_Shoot = V7_Spread.Allow(V7_Effective.Spread, V7_Spread_Amount,
                            V7_Forward, V7_Right, V7_Up, Intersects, Scan_Over_Limit);
                    }
					if (Skip_Target == 0 && Can_Shoot == 0) Rejected |= 4;
					if (Can_Shoot == 1)
					{
                        if (Record_Found == 1 && Record_Override == 0 && Lag_Records_Resolved(Target->Self, Record_Number))
                        {
                            const float Selected_Angle = Record_Aim.Record->Candidate_Angle[Record_Aim.Candidate];
                            const float Previous_Angle = Aim_Player_Data->Memory_Tolerance != 0
                                ? Aim_Player_Data->Memorized_Y : Bruteforce_Angles[Aim_Player_Data->Shots_Fired % Bruteforce_Angles_Count];
                            if (Selected_Angle != Previous_Angle)
                                Statistics_Log("RESOLVER PROBE -> #%d | selected %.1f instead of %.1f | record age %d | verified head ray",
                                    Record_Number, Selected_Angle, Previous_Angle, Record_Aim.Age);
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
											Statistics_Angle = Bruteforce_Angles[Statistics_Player_Data->Shots_Fired % Bruteforce_Angles_Count];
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
							Recorded_Shot->Aim_Height = Interface_Aim_Height.Floating_Point;
                            Head_Point_Choice live_point;
                            if (Head_Point_Make(Bones[Head_Bone],Hitbox_Minimum,Hitbox_Maximum,Target_Origin,live_point))
                            { live_point.Path=Head_Point_Path::Live; Statistics_Set_Head_Point(Recorded_Shot,live_point); }


							Statistics_Set_Shot_Ray(Recorded_Shot, Eye_Position, Direction);

							if (Statistics_Has_Angle == 1 && Statistics_Memorized == 0)
							{
								Recorded_Shot->Angle_Index = Record_Found == 1 ? Record_Aim.Candidate : Statistics_Player_Data->Shots_Fired % Bruteforce_Angles_Count;
							}

							if (Record_Found == 1)
							{
								Recorded_Shot->Record_Path = 1;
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

                                Statistics_Set_Head_Point(Recorded_Shot,Record_Aim.Head_Point);
                                Recorded_Shot->Head_Ray=Head_Ray_Trace(Eye_Position,Direction,Weapon_Range,
                                    Record_Aim.Record->Hitbox_Count,Record_Aim.Record->Group,
                                    Record_Aim.Record->Minimum,Record_Aim.Record->Maximum,
                                    Record_Aim.Record->Matrix[Record_Aim.Candidate]);
                                Head_Trace_Capture(Recorded_Shot,Record_Aim.Record,Record_Aim.Candidate,Eye_Position,Direction,Weapon_Range);
							}
						}

						// The resolver only learns from head shots: a body miss says nothing about his real angle.
						// A shot on the no-choke hint leaves the bruteforce where it is (it didn't try its angle).

						if (Interface_Bruteforce.Integer * (Aim_Body == 0) == 1 && Record_Override == 0)
						{
							__int32 Player_Data_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

							Player_Data_Structure* Player_Data = &Players_Data[Player_Data_Number];

							// r12.9.15: no step while he is unarmed: his T-pose head does not depend on the angle (Unarmed_Target.hpp)

							if (Player_Data->Priority != -2 && !Unarmed_Target(Player_Data_Number))
							{
								Recent_Player_Data_Number = Player_Data_Number;

								Byte_Manager::Copy_Bytes(1, &Previous_Recent_Player_Data, sizeof(Previous_Recent_Player_Data), Player_Data);

								Bruteforce_Shot_Index[Player_Data_Number] = Player_Data->Shots_Fired % Bruteforce_Angles_Count;

								if (Player_Data->Memory_Tolerance == 0)
								{
									if (Player_Data->Tolerance == 0)
									{
										// This shot is already pending and counts as a miss of its angle (Bruteforce_Next_Angle),
										// so the angle only stays when it is clearly his best

										Player_Data->Shots_Fired = Bruteforce_Next_Angle(Player_Data_Number, Player_Data->Shots_Fired % Bruteforce_Angles_Count, 1);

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

						goto Found_Target_Label;
					}
				}
			}

			Target_Number += 1;

			goto Traverse_Sorted_Target_List_Label;

			Found_Target_Label:
			{

			}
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

	if (In_Attack == 0 && Interface_Extrapolate.Integer == 1)
	{
		for (Target_Structure& Candidate : Sorted_Target_List)
		{
			__int32 Candidate_Number = *(__int32*)((unsigned __int32)Candidate.Self + 80);

			if (Candidate_Number <= 0 || Candidate_Number >= 65)
			{
				Rejected |= 128;
				continue;
			}

			Player_Data_Structure* Candidate_Data = &Players_Data[Candidate_Number];
			const float Wait_Budget = std::clamp(Interface_Extrapolate_Wait_Ticks.Integer, 0, 6) * Global_Variables->Interval_Per_Tick;

			if (Candidate_Data->Updated == 0 || Candidate_Data->Will_Break == 0)
			{
				Rejected |= 8;
				continue;
			}

			// Twenty-third round: when the server will next move him. It runs his choked commands only when the
			// packet carrying them arrives; until then he stands where his last packet left him. My shot meets him
			// after the update's age here plus my round trip: before his next packet (he is exactly at his update),
			// or a whole number of his cycles later. Log 23:01-23:51: the continuous lead hit the head 4 of 175
			// times; at 1.5 of his cycles (between two of his positions) 0 of 37.
			// His cycle: the mean of his choked updates (Post_Data_Update), or his last break's before there is one.

			float Interval = Global_Variables->Interval_Per_Tick;



			float Cycle_Ticks = Candidate_Data->Cycle_Samples != 0 ? Candidate_Data->Cycle_Mean_Ticks : (float)max(1, Candidate_Data->Break_Ticks);

			float Cycle_Deviation = Candidate_Data->Cycle_Samples != 0 ? Candidate_Data->Cycle_Deviation_Ticks : 1.f;

			// Sending (almost) every command: there is no rhythm to time

			if (Cycle_Ticks < 2.f)
			{
				Rejected |= 2048;
				continue;
			}

			float Cycle = Cycle_Ticks * Interval;

			float Age = Global_Variables->Real_Time - Candidate_Data->Update_Real_Time;

			if (Age < 0.f)
			{
				Rejected |= 128;
				continue;
			}

			if (Boost_Combat_Policy::Extrapolation_Reliable(Candidate_Data->Velocity_Similarity, Candidate_Data->Velocity_Samples) == 0)
			{
				Rejected |= 256;
				continue;
			}

			// Thirty-ninth round: the time from his update to my shot on the server is measured on the server's
			// clock: my command's tickbase (Statistics_Server_Time, when the server runs this shot) minus his
			// simulation time (when the server ran his last packet). That is what PREDICT CHECK grades against.
			// Age + latency missed the snapshot interval, my frame and the jitter of GetLatency: paired with
			// their checks, the real time was +9 ms (median) later on 16 Nov and +100 ms on 18-19 Nov, so the
			// packet count came out one short (real - predicted: +1 in 24 of 62, right in 13). The old estimate
			// stays as the fallback when the tickbase isn't usable, and both go in the PREDICT line.

			float Elapsed_Latency = Age + Combat_Current_Timing.Effective_RTT() + Hide_Shot_Active * Interval;

			float Elapsed_Server = Combat_Current_Timing.Execution_Time - Candidate_Data->Update_Simulation_Time;

			// He can't have been processed later than I saw him: under Age (or over a second) the clocks disagree

			// r12.3: a stalled enemy's update time is only a server time when the snapshot clock checked out

			const bool Update_Server_Timed = Candidate_Data->Sim_Stalled == 0 || Interface_Sim_Stall.Integer == 0 || Snapshot_Clock_Valid == 1;

			auto Timing = Prediction_Timing(Age, Elapsed_Server, Elapsed_Latency, Combat_Current_Timing.Server_Clock && Update_Server_Timed,
                std::hypot(Boost_Combat_Policy::Packet_Sigma_Net(Interval), Combat_Current_Timing.Jitter));
			if (!Timing.Valid) { Rejected |= 128; continue; }
			__int8 Server_Clock = Timing.Server_Clock;

			float Elapsed = Timing.Elapsed;

			float Sigma_Cycle = Boost_Combat_Policy::Packet_Sigma_Cycle(Cycle_Deviation, Interval);

	float Speed = __builtin_hypotf(Candidate_Data->Update_Velocity[0], Candidate_Data->Update_Velocity[1]);

	float Temporal_Speed = __builtin_sqrtf(Speed * Speed + Candidate_Data->Update_Velocity[2] * Candidate_Data->Update_Velocity[2]);

	// r12.9.34: the shared lead bias until his own calibration is ready (Prediction_Calibration.hpp)
	float Lead_Calibration_Ticks = Prediction_Lead_Ticks(Candidate_Data->Prediction_Lead_Calibration);

	constexpr __int8 Lead_Head = 1;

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
						continue;
					}

					Hold_Expired = 1;
				}

				Temporal_Confidence = Boost_Combat_Policy::Temporal_Safe_Confidence(Phase, Temporal_Speed, Cycle, Lead_Head == 1 ? 5.f : 12.f);

				if (Temporal_Confidence < Minimum_Confidence || (Hold_Expired == 1 && Phase.Confidence < Minimum_Confidence))
				{
					Rejected |= 16;
					continue;
				}

				// How long he will have moved on the server: whole cycles of his commands

				Lead = max(0.f, Phase.Cycles * Cycle + Lead_Calibration_Ticks * Interval);

				if (Lead > 0.5f)
				{
					Rejected |= 128;
					continue;
				}
			}

			using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);

			float Bones[128][3][4];

			// r7 (Resolver_Extrapolated): the resolver's current angle for him, set on the torso right before the bones
			// are built, as the record path does, so the angle the shot is registered with is the one its head point
			// was built with (Compute_Torso_Rotation otherwise applies it only on the frame's animation update)

			Player_Data_Structure* Extrapolated_Resolver_Data = Candidate_Data;
            const auto Forecast_Head_Policy = Aim_Head_Policy(Candidate_Number,
                Pitch_Arm_Candidate(Candidate_Data->Network_Pitch,Pitch_Arm_Current(Candidate_Data)),
                Interface_Head_Point_Search.Integer != 0);


			const bool Extrapolated_Resolver = Interface_Resolver_Extrapolated.Integer >= 1 && Lead_Head == 1
				&& Interface_Bruteforce.Integer == 1 && Extrapolated_Resolver_Data->Priority != -2 && Bruteforce_Angles_Count > 0;

			const __int8 Extrapolated_Memorized = Extrapolated_Resolver && Interface_Resolver_Extrapolated.Integer == 1
				&& Extrapolated_Resolver_Data->Memory_Tolerance != 0;

			const __int32 Extrapolated_Index = !Extrapolated_Resolver ? 0
				: (Interface_Resolver_Extrapolated.Integer >= 2 ? Bruteforce_Active_Extrapolated_Index(Candidate_Number)
				: Extrapolated_Resolver_Data->Shots_Fired % Bruteforce_Angles_Count);

            auto Note_Resolver_Trial = [&](int index)
            {
                if (Extrapolated_Resolver && !Extrapolated_Memorized && Interface_Resolver_Extrapolated.Integer >= 2
                    && !Unarmed_Target(Candidate_Number))
                    Extrapolated_Resolver_Trial(Bruteforce_Extrap_Attempts[Candidate_Number],Bruteforce_Angles_Count,index,
                        static_cast<unsigned>(V7_Command.Input),Bruteforce_Extrap_Last_Trial[Candidate_Number],Bruteforce_Extrap_Trial_Seen[Candidate_Number]);
            };

			if (Extrapolated_Resolver)
			{
				Compute_Torso_Angle_Index_Override = Interface_Resolver_Extrapolated.Integer >= 2 ? Extrapolated_Index : -1;
				Redirected_Compute_Torso_Rotation((void*)(*(unsigned __int32*)((unsigned __int32)Candidate.Self + 3968) - 148));
				Compute_Torso_Angle_Index_Override = -1;
			}

			// Rebuilt at his current origin: a cached setup from before his last packet would put the head
			// where he was then, and the offset below would carry that error to the predicted feet

			Lag_Records_Force_Bones(Candidate.Self);

			if (Setup_Bones_Type(604209888)((void*)((unsigned __int32)Candidate.Self + 4), Bones, sizeof(Bones) / sizeof(Bones[0]), 524032, Global_Variables->Time) == 0)
			{
				Rejected |= 512;
				continue;
			}

			// The point aimed at: the pelvis, or the head's center on headshot-only servers, as an offset from the
			// origin the bones were built at; it is carried to where his feet will be

			float Aim_Point[3] = {};

			if (Lead_Head == 1)
			{
				if (Lag_Records_Head_Point(Candidate.Self, Bones, Aim_Point, Forecast_Head_Policy.Height) == 0)
				{
					Rejected |= 512;
					continue;
				}
			}

			else if (Lag_Records_Group_Center(Candidate.Self, Bones, Aim_Point, 3) == 0
				&& Lag_Records_Group_Center(Candidate.Self, Bones, Aim_Point, 2) == 0)
			{
				Rejected |= 512;
				continue;
			}

			float* Render_Origin = (float*)((unsigned __int32)Candidate.Self + 668);

			// His velocity when the update was made (heading half a cycle on, half a cycle of gravity), turning
			// along his arc when his last two turns agree, within what air acceleration allows

            Forecast_Parameters Forecast_Models[Forecast_Selector::Models];
            bool Arc_Used = false, Recent_Used = false;
            const auto& Arc=Candidate_Data->Prediction_Motion_Arc;
            const auto& Recent=Candidate_Data->Prediction_Recent_Curve;
            Forecast_Build_Parameters(*Candidate_Data,Interval,Lead_Air_Accelerate,Forecast_Models,Arc_Used,Recent_Used);
            if(!Forecast_Models[0].Valid){Rejected|=256;continue;}
            const int Forecast_Horizon = static_cast<int>(Elapsed/Interval+.5f);
            const int Forecast_Proposed = Candidate_Data->Forecast_Selection.Choose(Forecast_Horizon,
                Candidate_Data->Movement_Context != 2,Forecast_Models,Global_Variables->Real_Time);
            const int Forecast_Applied = Interface_Prediction_Model_Mode.Integer==2 ? Forecast_Proposed:0;
            float Turn = Forecast_Models[Forecast_Applied].Turn;
            float Start_Velocity[3];
            std::copy(Forecast_Models[Forecast_Applied].Velocity,Forecast_Models[Forecast_Applied].Velocity+3,Start_Velocity);
            static float Next_Forecast_Model_Log = 0.f;
            if (Global_Variables->Real_Time>=Next_Forecast_Model_Log)
            {
                Statistics_Log("FORECAST MODEL -> target #%d | mode %d proposed %d applied %d | horizon %d ticks | completed %u dropped %u | prospective horizontal model selection, not hit probability",
                    Candidate_Number,Interface_Prediction_Model_Mode.Integer,Forecast_Proposed,Forecast_Applied,Forecast_Horizon,
                    Candidate_Data->Forecast_Selection.Completed,Candidate_Data->Forecast_Selection.Dropped);
                Next_Forecast_Model_Log=Global_Variables->Real_Time+5.f;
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

			float Sync_Held_Ms = -1.f;

			// r12.9.19 rhythm lead (Boost_Combat_Policy::Rhythm_Lead_Ticks): the tick aimed at, -1 = not used
			__int32 Rhythm_Tick = -1;
			float Rhythm_Applied_Shift = 0.f; // r12.9.34: the calibration ticks the rhythm forecast applied
			float Rhythm_Phase_Logged = -1.f;
			float Steady_Change_Logged = -1.f;

			__int32 Rhythm_Group = 0;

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

				__int32 Elapsed_Ticks = (__int32)(Elapsed / Interval + 0.5f);

				if (Elapsed_Ticks < 1 || Elapsed_Ticks + Mixture_Wait_Ticks > Boost_Combat_Policy::Arrival_Maximum_Ticks)
				{
					Rejected |= 128;
					continue;
				}

				float Cycle_Chance[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1];

				Boost_Combat_Policy::Cycle_Distribution(Candidate_Data->Cycle_History, Candidate_Data->Cycle_History_Count, Cycle_Chance);

				static float Path[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

				static float Head[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

				static float Travel[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

                const int Correction_Ticks = static_cast<int>(std::ceil((std::max)(0.f, Lead_Calibration_Ticks)));
				__int32 Path_Ticks = (std::min)(Boost_Combat_Policy::Arrival_Maximum_Ticks, Elapsed_Ticks + Mixture_Wait_Ticks + Correction_Ticks);
                static float Calibrated_Path[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

				int First_Obstruction = -1;
				Motion_Flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin, Start_Velocity, Turn, Path_Ticks * Interval, Interval, Motion_Trace, Feet, Path, Path_Ticks + 1, &First_Obstruction);

				if ((Motion_Flags & Boost_Combat_Policy::Motion_Wall) != 0
					&& (First_Obstruction < 0 || First_Obstruction <= Elapsed_Ticks + Correction_Ticks)
					&& Turn != 0.f && Forecast_Models[1].Valid)
				{
					// Curved arc touched a wall edge; test straight-line slide before skipping extrapolated target.
					Turn = Forecast_Models[1].Turn;
					std::copy(Forecast_Models[1].Velocity, Forecast_Models[1].Velocity + 3, Start_Velocity);
					First_Obstruction = -1;
					Motion_Flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin, Start_Velocity, Turn, Path_Ticks * Interval, Interval, Motion_Trace, Feet, Path, Path_Ticks + 1, &First_Obstruction);
				}

				if ((Motion_Flags & (Boost_Combat_Policy::Motion_Stuck | Boost_Combat_Policy::Motion_Wall)) != 0
					&& (First_Obstruction < 0 || First_Obstruction <= Elapsed_Ticks + Correction_Ticks))
				{
					Rejected |= 256;
					continue;
				}

                for (int Tick = 0; Tick <= Path_Ticks; ++Tick)
                {
                    // Calibrated_Path is static: on a rejected (non-finite) correction keep this target's own path
                    // point instead of the previous target's value
                    if (!Prediction_Path_Point(Path,Path_Ticks,static_cast<float>(Tick),Lead_Calibration_Ticks,Calibrated_Path[Tick]))
                        std::copy(Path[Tick],Path[Tick]+3,Calibrated_Path[Tick]);
                    for (int Axis = 0; Axis < 3; ++Axis)
                        Head[Tick][Axis] = Calibrated_Path[Tick][Axis] + Aim_Point[Axis] - Render_Origin[Axis];
                    Travel[Tick] = Tick == 0 ? 0.f : Travel[Tick-1] + std::hypot(
                        Calibrated_Path[Tick][0]-Calibrated_Path[Tick-1][0], Calibrated_Path[Tick][1]-Calibrated_Path[Tick-1][1]);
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

                auto Pose_Ray = [&](const float* point,float* ray)
                {
                    if (!Make_Head_Ray(point,ray)
                        || !Shot_Point_In_Range(Eye_Position,point,Weapon_Range,Interface_Extrapolate_Maximum_Distance.Floating_Point)) return false;
                    Autowall_Trace_Structure sight;
                    Autowall_Trace_Line(Eye_Position,const_cast<float*>(point),Local_Player,&sight);
                    return sight.Fraction>=.97f || sight.Entity==Candidate.Self;
                };
                const bool Pose_Allowed = Lead_Head == 1 && Records_Enabled == 1 && Interface_Prediction_Poses.Integer != 0;
                const int Pose_Preferred = Extrapolated_Resolver && Interface_Resolver_Extrapolated.Integer >= 2 && Interface_Bruteforce_Adaptive.Integer == 1
                    ? Extrapolated_Index : -1;
                if (Pose_Allowed)
                {
                    float Correction[3] = {};
                    Pose_Model_Active = Pose_Model.Build(Candidate_Number, Calibrated_Path, Last, Elapsed_Ticks,
                        Correction, Travel, Motion, Lag_Records_Resolved(Candidate.Self, Candidate_Number) != 0,
                        Pose_Preferred, Forecast_Head_Policy);
                    if (Pose_Model_Active)
                    {
                        Mixture_Chance = Interface_Head_Point_Search.Integer != 0
                            ? Pose_Model.Aim(Eye_Position,Mixture_Aim,Scan_Over_Limit,Pose_Ray)
                            : Pose_Model.Aim(Eye_Position,Mixture_Aim,Scan_Over_Limit);
                        Pose_Model_Active = Mixture_Chance >= 0.f;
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
						continue;
					}

					Mixture_Waited = 1;
				}
				// Extrapolate_Sync (Boost_Combat_Policy::Sync_Hold): if a shot fired the moment his next update
				// reaches me would most likely still find him on that spot (his groups outlast my round trip),
				// hold this guess for it. When the update comes, Last[0] is that same chance and the shot goes.

				Sync_Still = Boost_Combat_Policy::Group_Outlasts(Cycle_Chance, (Elapsed - Age) / Interval);

				if (Interface_Extrapolate_Sync.Integer == 1)
				{
					float Sync_Waited = Combat_Waits[Candidate_Number].Elapsed(Now);

					if (Boost_Combat_Policy::Sync_Hold(Last[0], Sync_Still, Sync_Waited, Boost_Combat_Policy::Sync_Wait_Limit(Mixture_Mean_Group, Interval))
						&& Combat_Waits[Candidate_Number].Hold(Now, Wait_Budget))
					{
						Rejected |= 32;
						continue;
					}
				}

				const float Pose_Hit_Scale = Pose_Model_Active && Pose_Model.Resolved
					? (std::max)(0.15f, Pose_Model.Yaw_Weight[Pose_Model.Selected_Yaw]) : 1.f;
				if (Mixture_Chance < std::clamp(Interface_Extrapolate_Minimum_Hit.Floating_Point, 0.f, 1.f) * Pose_Hit_Scale)
				{
					Rejected |= 16;
					continue;
				}

				// r12.9.21 phase hold (Boost_Combat_Policy::Rhythm_Phase): a shot at the very start or end of his packet
				// group lands half as often as one in the middle of it, so wait (a few ticks at most, then fire anyway)
				// for the middle. Same budget object as the other holds; the distribution's own aim is unchanged.

				{
					const __int32 Phase_Group = Boost_Combat_Policy::Rhythm_Movement_Group_Ticks(Candidate_Data->Cycle_History, Candidate_Data->Cycle_History_Count);

					Rhythm_Phase_Logged = Boost_Combat_Policy::Rhythm_Phase(Elapsed / Interval, Phase_Group);

					if (Mixture_Wait_Ticks > 0 && Boost_Combat_Policy::Rhythm_Phase_Bad(Rhythm_Phase_Logged)
						&& Combat_Waits[Candidate_Number].Hold(Now, Boost_Combat_Policy::Rhythm_Phase_Budget(Phase_Group, Interval)))
					{
						Rejected |= 32;
						continue;
					}
				}

				// r12.9.26 steady-turn hold: obey Extrapolate_Wait_Ticks == 0 and bound max wait at high ping.

				Steady_Change_Logged = Candidate_Data->Velocity_Samples >= 3
					? Boost_Combat_Policy::Turn_Change(Candidate_Data->Turn_Rate, Candidate_Data->Previous_Turn_Rate) * 57.29578f : -1.f;

				if (Mixture_Wait_Ticks > 0 && Candidate_Data->Velocity_Samples >= 3)
				{
					const float Max_High_Ping_Wait = Combat_Current_Timing.Effective_RTT() >= 0.14f ? 0.12f : 0.75f;
					const float Steady_Budget = (std::min)(Max_High_Ping_Wait,
						Boost_Combat_Policy::Steady_Turn_Budget(Candidate_Data->Turn_Rate, Candidate_Data->Previous_Turn_Rate,
							__builtin_hypotf(Candidate_Data->Update_Velocity[0], Candidate_Data->Update_Velocity[1])));

					if (Steady_Budget > 0.f && Combat_Waits[Candidate_Number].Hold(Now, Steady_Budget))
					{
						Rejected |= 32;
						continue;
					}
				}

				Mixture_Waited = Combat_Waits[Candidate_Number].Had_Hold;
				Sync_Held_Ms = Mixture_Waited ? Combat_Waits[Candidate_Number].Elapsed(Now) * 1000.f : -1.f;

				// Phase 1 rhythm lead: filter out 1-2 tick shot bursts from the group estimate and use the gated,
				// airaccel-clamped, chord-scaled forecast velocity/turn instead of raw ungated turn.

				Rhythm_Group = Boost_Combat_Policy::Rhythm_Movement_Group_Ticks(Candidate_Data->Cycle_History, Candidate_Data->Cycle_History_Count);

				// r12.9.34: the rhythm forecast takes the lead calibration too (whole ticks); it never did, and 12-11 it ran
				// 19 ticks where his last packet before my shot had left him after 16 (Prediction_Rhythm_Shifted)
				const __int32 Rhythm_Unshifted = Boost_Combat_Policy::Rhythm_Lead_Ticks(Elapsed_Ticks, Rhythm_Group);
				const __int32 Rhythm_Proposed = Pose_Model_Active ? Rhythm_Unshifted
					: (std::min)(Elapsed_Ticks, Prediction_Rhythm_Shifted(Rhythm_Unshifted, Lead_Calibration_Ticks));
				Rhythm_Applied_Shift = static_cast<float>(Rhythm_Proposed - Rhythm_Unshifted);

				__int32 Peak_Tick = 0;
				for (int Tick = 1; Tick <= Elapsed_Ticks; ++Tick)
					if (Last[Tick] > Last[Peak_Tick]) Peak_Tick = Tick;
				if (Peak_Tick == 0 && Last[0] < 0.35f && Elapsed_Ticks >= 1)
				{
					Peak_Tick = 1;
					for (int Tick = 2; Tick <= Elapsed_Ticks; ++Tick)
						if (Last[Tick] > Last[Peak_Tick]) Peak_Tick = Tick;
				}
				const __int32 Lead_Sim_Tick = Pose_Model_Active
					? (Peak_Tick > 0 || Last[0] >= 0.35f ? Peak_Tick : Rhythm_Proposed)
					: Rhythm_Proposed;

				const float Rhythm_Turn = Turn;

				if ((Lead_Sim_Tick > 0 || Last[0] >= 0.35f) && Lead_Sim_Tick >= 0 && Lead_Sim_Tick <= Boost_Combat_Policy::Arrival_Maximum_Ticks && Combat_Angle_Finite(Rhythm_Turn))
				{
					float Rhythm_Velocity[3] = { Start_Velocity[0], Start_Velocity[1], Start_Velocity[2] };

					static float Rhythm_Path[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

					float Rhythm_End[3];

					int Rhythm_Obstruction = -1;

					const __int32 Rhythm_Flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin, Rhythm_Velocity, Rhythm_Turn,
						Lead_Sim_Tick * Interval, Interval, Motion_Trace, Rhythm_End, Rhythm_Path, Lead_Sim_Tick + 1, &Rhythm_Obstruction);

					const bool Rhythm_Blocked = (Rhythm_Flags & (Boost_Combat_Policy::Motion_Stuck | Boost_Combat_Policy::Motion_Wall)) != 0
						&& (Rhythm_Obstruction < 0 || Rhythm_Obstruction <= Lead_Sim_Tick);

					bool Rhythm_Finite = true;

					for (int Axis = 0; Axis < 3; ++Axis) Rhythm_Finite &= Combat_Angle_Finite(Rhythm_Path[Lead_Sim_Tick][Axis]);

					if (!Rhythm_Blocked && Rhythm_Finite)
					{
						float Rhythm_Aim[3];

						bool Rhythm_Aimed = false;

						if (Pose_Model_Active)
						{
							static float Map_Last[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];
							const float Peak_Weight = Last[Peak_Tick];
							const int Cluster_Low = (std::max)(Last[0] < 0.35f ? 1 : 0, Peak_Tick - 2);
							const int Cluster_High = (std::min)(Elapsed_Ticks, Peak_Tick + 2);
							bool Any_Cluster = false;
							for (int Tick = 0; Tick <= Elapsed_Ticks; ++Tick)
							{
								const bool In_Cluster = Peak_Weight > 0.f && Tick >= Cluster_Low && Tick <= Cluster_High
									&& Last[Tick] >= Peak_Weight * 0.45f;
								Map_Last[Tick] = In_Cluster ? Last[Tick] : 0.f;
								Any_Cluster |= In_Cluster;
							}
							if (!Any_Cluster && Rhythm_Proposed >= 0 && Rhythm_Proposed <= Elapsed_Ticks)
								Map_Last[Rhythm_Proposed] = 1.f;

							static Prediction_Poses Rhythm_Pose;

							float Correction[3] = {};

							// Evaluate a tight MAP arrival cluster around Last_Arrival peak along Calibrated_Path
							// so 1-2 tick shot bursts and age phase shifts are covered without late-tail overshoot.
							if (Rhythm_Pose.Build(Candidate_Number, Calibrated_Path, Map_Last, Elapsed_Ticks, Correction, Travel, Motion,
								Lag_Records_Resolved(Candidate.Self, Candidate_Number) != 0, Pose_Preferred, Forecast_Head_Policy))
							{
								const float Rhythm_Chance = Interface_Head_Point_Search.Integer != 0
									? Rhythm_Pose.Aim(Eye_Position, Rhythm_Aim, Scan_Over_Limit, Pose_Ray)
									: Rhythm_Pose.Aim(Eye_Position, Rhythm_Aim, Scan_Over_Limit);

								if (Rhythm_Chance >= 0.f)
								{
									Pose_Model = Rhythm_Pose;
									Mixture_Chance = Rhythm_Chance;
									Rhythm_Aimed = true;
								}
							}
						}
						else
						{
							for (int Axis = 0; Axis < 3; ++Axis) Rhythm_Aim[Axis] = Rhythm_Path[Lead_Sim_Tick][Axis] + Aim_Point[Axis] - Render_Origin[Axis];

							Rhythm_Aimed = true;
						}

						if (Rhythm_Aimed)
						{
							Byte_Manager::Copy_Bytes(1, Mixture_Aim, sizeof(Mixture_Aim), Rhythm_Aim);

							Rhythm_Tick = Pose_Model_Active ? Pose_Model.Ticks[Pose_Model.Selected] : Lead_Sim_Tick;

							Turn = Rhythm_Turn;

							std::copy(Rhythm_Velocity, Rhythm_Velocity + 3, Start_Velocity);

							Motion_Flags = Rhythm_Flags;
						}
					}
				}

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
					continue;
				}

				// A path that slides along a wall: PREDICT CHECK 2026-11-16 21:58, his feet within 12 units
				// 0 of 74 times (no wall, no landing: 34 of 257). Wait for a better moment.

				if ((Motion_Flags & Boost_Combat_Policy::Motion_Wall) != 0)
				{
					Rejected |= 256;
					continue;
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

                // Keep calibrated lead timing when Prediction_Poses selected a calibrated tick;
                // preserve MAP packet count from Last_Arrival when Pose_Model is active.
                if (Rhythm_Tick >= 0)
                {
                    if (!Pose_Model_Active)
                    {
                        Lead = Rhythm_Tick * Interval;
                        if (Rhythm_Group > 0)
                            Phase.Cycles = Rhythm_Tick / Rhythm_Group;
                    }
                }

			}

			// r12.9.29: a two-cycle forecast waits (up to one cycle) for his next packet to bring it back to one
			if (Combat_Long_Lead_Hold(Combat_Long_Lead_Waits[Candidate_Number], Lead, Cycle, Global_Variables->Real_Time))
			{
				Rejected |= 32;
				continue;
			}

			// Line of fire: nothing in the way, or only his own model where I still see it

            float Direction[3]{}, Angles[3]{};
            float Compensated_Pose_Score = 0.f;
            Studio_Model_View Forecast_Model;
            const bool Forecast_Model_Available = ((!Pose_Model_Active && Lead_Head) || V7_Effective.Spread > 0.f)
                && Forecast_Model.Read(Candidate.Self);
            if (Lead_Head && !Pose_Model_Active && !Forecast_Model_Available) { Rejected |= 512; continue; }
            float Translated_Eye[3];
            for (int Axis = 0; Axis < 3; ++Axis)
                Translated_Eye[Axis] = Eye_Position[Axis] + Render_Origin[Axis] - Feet[Axis];
            Head_Point_Choice Head_Choices[5]{}, Selected_Head;
            int Head_Count = 1;
            if (Pose_Model_Active) Head_Choices[0] = Pose_Model.Selected_Point;
            else if (Forecast_Model_Available && Forecast_Model.Head >= 0
                && Forecast_Model.Head_Bone >= 0 && Forecast_Model.Head_Bone < 128)
                Head_Count = Head_Vertical_Choices(Bones[Forecast_Model.Head_Bone],Forecast_Model.Minimum(Forecast_Model.Head),
                    Forecast_Model.Maximum(Forecast_Model.Head),Forecast_Head_Policy,Head_Choices);
            bool Accepted_Head = false, Rejected_Head_Ray = false;
            const float Original_Aim[3] = {Aim_Point[0],Aim_Point[1],Aim_Point[2]};
            const float Original_Predicted[3] = {Predicted[0],Predicted[1],Predicted[2]};
            float Selected_Aim[3]{};
            float Selected_Angles[3]{}, Selected_Direction[3]{}, Selected_Basis[3][3]{}, Selected_Spread=0.f;
            for (int Point = 0; Point < Head_Count; ++Point)
            {
                // Center remains available after a blocked preferred point.
                if (Point > 1 && Scan_Over_Limit()) break;
                if (Point && Accepted_Head && Scan_Over_Limit()) break;
                ++Forecast_Points_Checked;
                float Delta[3]{};
                if (Point > 0 && !Pose_Model_Active)
                    for (int Axis=0;Axis<3;++Axis) Delta[Axis]=Head_Choices[Point].Point[Axis]-Original_Aim[Axis];
                for (int Axis=0;Axis<3;++Axis) Predicted[Axis]=Original_Predicted[Axis]+Delta[Axis];
                if (!Shot_Point_In_Range(Eye_Position,Predicted,Weapon_Range,Interface_Extrapolate_Maximum_Distance.Floating_Point))
                { Rejected |= 1024; continue; }
                for (int Axis=0;Axis<3;++Axis) Direction[Axis]=Predicted[Axis]-Eye_Position[Axis];
                Angles[0]=std::atan2(-Direction[2],std::hypot(Direction[0],Direction[1]))*57.2957795f;
                Angles[1]=std::atan2(Direction[1],Direction[0])*57.2957795f; Angles[2]=0.f;
                Compensate_Angles(Angles,Direction); Vector_Normalize(Direction);
                if (!Pose_Model_Active && V7_Model_First_Group(Forecast_Model,Bones,Translated_Eye,Direction)!=1)
                { Rejected_Head_Ray=true; Rejected |= 4; continue; }
                const float Pose_Score = Pose_Model_Active ? Pose_Model.Score(Eye_Position,Direction) : 1.f;
                if (Pose_Model_Active && (!(Pose_Score>0.f)
                    || (Forecast_Head_Policy.Search && !Pose_Model.First_Head(Pose_Model.Selected,Pose_Model.Selected_Yaw,Eye_Position,Direction))))
                { Rejected_Head_Ray=true; Rejected |= 4; continue; }
                Autowall_Trace_Structure Sight_Trace;
                Autowall_Trace_Line(Eye_Position,Predicted,Local_Player,&Sight_Trace);
                if (Sight_Trace.Fraction<.97f && Sight_Trace.Entity!=Candidate.Self)
                { Rejected |= 64; continue; }
                if (Forecast_Head_Policy.Search && V7_Effective.Spread>0.f)
                {
                    auto Intersects = [&](float* ray)
                    {
                        return Pose_Model_Active ? Pose_Model.First_Head(Pose_Model.Selected,Pose_Model.Selected_Yaw,Eye_Position,ray)
                            : V7_Model_First_Group(Forecast_Model,Bones,Translated_Eye,ray)==1;
                    };
                    if (!V7_Spread.Allow(V7_Effective.Spread,V7_Spread_Amount,V7_Forward,V7_Right,V7_Up,Intersects,Scan_Over_Limit))
                    { Rejected |= 4; continue; }
                }
                auto choice = Head_Choices[Point];
                choice.Valid = true; choice.Score = Pose_Score;
                choice.Path = Pose_Model_Active ? Head_Point_Path::Mixture : Head_Point_Path::Forecast;
                choice.Yaw = Pose_Model_Active ? Pose_Model.Selected_Yaw : Extrapolated_Index;
                std::copy(Predicted,Predicted+3,choice.Point);
                if (!Accepted_Head || Head_Point_Better(choice,Selected_Head))
                {
                    Selected_Head=choice; Compensated_Pose_Score=Pose_Model_Active ? Pose_Score : 0.f;
                    for (int Axis=0;Axis<3;++Axis) Selected_Aim[Axis]=Original_Aim[Axis]+Delta[Axis];
                    std::copy(Angles,Angles+3,Selected_Angles); std::copy(Direction,Direction+3,Selected_Direction);
                    std::copy(V7_Forward,V7_Forward+3,Selected_Basis[0]); std::copy(V7_Right,V7_Right+3,Selected_Basis[1]);
                    std::copy(V7_Up,V7_Up+3,Selected_Basis[2]); Selected_Spread=V7_Spread_Amount;
                }
                Accepted_Head=true;
                if (!Forecast_Head_Policy.Search) break;
            }
            if (Accepted_Head)
            {
                std::copy(Selected_Head.Point,Selected_Head.Point+3,Predicted);
                std::copy(Selected_Aim,Selected_Aim+3,Aim_Point);
                std::copy(Selected_Angles,Selected_Angles+3,Angles); std::copy(Selected_Direction,Selected_Direction+3,Direction);
                std::copy(Selected_Basis[0],Selected_Basis[0]+3,V7_Forward); std::copy(Selected_Basis[1],Selected_Basis[1]+3,V7_Right);
                std::copy(Selected_Basis[2],Selected_Basis[2]+3,V7_Up); V7_Spread_Amount=Selected_Spread;
                if (Selected_Head.Point_Index>0) ++Forecast_Alternates_Accepted;
            }
            if (!Accepted_Head)
            {
                if (Rejected_Head_Ray)
                {
                    if (!Pose_Model_Active) Note_Resolver_Trial(Extrapolated_Index);
                    Note_Forecast_Head_Rejection();
                }
                continue;
            }
            if (!Forecast_Head_Policy.Search && V7_Effective.Spread > 0.f)
            {
                if (Forecast_Model_Available)
                {
                    auto Intersects = [&](float* Ray)
                    {
                        const int Group = V7_Model_First_Group(Forecast_Model, Bones, Translated_Eye, Ray);
                        return Group == 1;
                    };
                    if (!V7_Spread.Allow(V7_Effective.Spread, V7_Spread_Amount,
                        V7_Forward, V7_Right, V7_Up, Intersects, Scan_Over_Limit)) { Rejected |= 4; continue; }
                }
            }
            if (Pose_Model_Active && Compensated_Pose_Score
                < std::clamp(Interface_Extrapolate_Minimum_Hit.Floating_Point, 0.f, 1.f)
                    * (Pose_Model.Resolved ? (std::max)(0.15f, Pose_Model.Yaw_Weight[Pose_Model.Selected_Yaw]) : 1.f))
            {
                Rejected |= 4;
                continue;
            }

			Command->Tick_Number = Candidate.Tick_Number;

			Byte_Manager::Copy_Bytes(1, Command->Angles, sizeof(Command->Angles), Angles);

			In_Attack = Command->Buttons |= 1;

			// r7/r12: the resolver angle these bones were built with (above). The angle isn't advanced at shot time as on the
			// record path; Statistics_Finalize_Shot moves it on a body hit and keeps it on a head hit.

            const int Forecast_Index = Pose_Model_Active ? Pose_Model.Selected_Yaw : Extrapolated_Index;
            const bool Forecast_Resolver = Extrapolated_Resolver && (!Pose_Model_Active || Pose_Model.Resolved);
            const bool Forecast_Memorized = Extrapolated_Memorized && !Pose_Model_Active;
            const float Extrapolated_Angle = !Forecast_Resolver ? 0.f : Pose_Model_Active
                ? Pose_Model.Record->Candidate_Angle[Forecast_Index] : Forecast_Memorized
                ? Extrapolated_Resolver_Data->Memorized_Y : Bruteforce_Angles[Extrapolated_Index];

            Statistics_Shot_Structure* Recorded_Shot = Statistics_Record_Shot(Candidate_Number, 0, 0, 0.f,
                Forecast_Resolver ? 1 : 0, Extrapolated_Angle, Forecast_Memorized,
                Global_Variables->Time, Latency, Interpolation_Time, Global_Variables->Tick_Number - Candidate.Tick_Number,
                __builtin_sqrtf(Candidate.Distance), 0, 0.f, Candidate_Data->Health <= 0 ? 100 : Candidate_Data->Health);
            Recorded_Shot->Extrapolated = 1;
            Statistics_Set_Head_Point(Recorded_Shot,Selected_Head);
            if (Forecast_Resolver && !Forecast_Memorized)
            {
                Recorded_Shot->Angle_Index = Forecast_Index;
                Note_Resolver_Trial(Forecast_Index);
            }
            if (Pose_Model_Active) Statistics_Log("POSE PREDICT -> #%d serial %d | %d timing hypotheses | %d yaw candidates | selected tick %d | yaw state %d | modeled head score %.1f%% | selected yaw %d",
                Candidate_Number, Recorded_Shot->Serial, Pose_Model.Count, Pose_Model.Record->Candidate_Count,
                Pose_Model.Ticks[Pose_Model.Selected], Pose_Model.Record->Yaw_State, Compensated_Pose_Score * 100.f, Forecast_Index);

			Statistics_Set_Shot_Ray(Recorded_Shot, Eye_Position, Direction);

			Recorded_Shot->Lead = Lead;

			Combat_Long_Lead_Waits[Candidate_Number].Reset();

	Recorded_Shot->Extrapolation_Similarity = Candidate_Data->Velocity_Similarity;

			// Path_Log.hpp: his raw history, this shot, then his next second of updates (offline replay)

			Path_Log_Shot(Candidate_Number, Recorded_Shot->Serial, Statistics_Server_Time, Global_Variables->Real_Time, Interval, Latency, Eye_Position, Direction, Predicted, Feet, Lead, Distribution == 1 ? 2 : 1, Temporal_Confidence, Rhythm_Tick, Rhythm_Group, Rhythm_Phase_Logged, Sync_Held_Ms, Steady_Change_Logged);

			// Where he really was when this shot ran (PREDICT CHECK in the log, Post_Data_Update.hpp)

            const float Check_Phase = Turn * Lead;
            float Check_Velocity[3] = {Start_Velocity[0]*std::cos(Check_Phase)-Start_Velocity[1]*std::sin(Check_Phase),
                Start_Velocity[0]*std::sin(Check_Phase)+Start_Velocity[1]*std::cos(Check_Phase), Start_Velocity[2]};
			Prediction_Check_Add(Candidate_Number, Candidate_Data->Update_Simulation_Time, Candidate_Data->Update_Origin, Feet, Check_Velocity, Phase.Cycles, Cycle, Combat_Current_Timing.Execution_Time, Global_Variables->Real_Time, Eye_Position, Direction, Aim_Point[2] - Render_Origin[2], (Rhythm_Tick >= 0 && !Pose_Model_Active) ? Rhythm_Applied_Shift : (Distribution == 1 || Phase.Cycles != 0) ? Lead_Calibration_Ticks : 0.f, Recorded_Shot->Serial, Rhythm_Tick >= 0);

			// What the prediction assumed, next to the MY SHOT line, so the next log can tell timing
			// errors from path errors
			Statistics_Log("PREDICT MOTION -> #%d | path %s | raw speed %.0f, start speed %.0f | turn %.0f deg/s | fit samples %d, ready %d, radius %.1f, radial error %.2f, phase error %.1f deg | fit window %d | recent validation %d old/new %.2f/%.2f wins %d max old/new %.2f/%.2f | start xy %.2f %.2f",
				Candidate_Number, Recent_Used ? "validated short arc" : Arc_Used ? "recent arc" : "velocity", Speed,
				__builtin_hypotf(Start_Velocity[0], Start_Velocity[1]), Turn * 57.29578f,
				Arc.Count, Arc.Ready, Arc.Ready ? Arc.Radius : 0.f,
				Arc.Ready ? Arc.Radial_Error : 0.f, Arc.Ready ? Arc.Phase_Error * 57.29578f : 0.f, Arc.Fit_Count, Recent.Checks, Recent.Legacy_Error, Recent.Recent_Error, Recent.Wins, Recent.Legacy_Max, Recent.Recent_Max, Start_Velocity[0], Start_Velocity[1]);

			if (Distribution == 1)
			{
				// Extrapolate_Sync: the chance at his next update, and the hold if this shot waited for it

				char Sync_Text[96];

				snprintf(Sync_Text, sizeof(Sync_Text), Sync_Held_Ms >= 0.f ? " | sync: %.0f%% still at his next update, %.0f ms since shared optional wait began" : " | sync: %.0f%% still at his next update", Sync_Still * 100.f, Sync_Held_Ms);

				Statistics_Log("PREDICT    -> #%d | distribution | his groups: %d seen, mean %.1f ticks, %.0f%% of 1-2 ticks | my shot %.0f ms after his update (%s; server clock %.0f, latency estimate %.0f) | no new packet %.0f%%, most likely %d packets (%.0f%%), last one most likely %d ticks after his update (%.0f%%) | aim chance %.1f%%%s%s | speed %.0f, turn %.0f deg/s%s", Candidate_Number, Mixture_Groups, Mixture_Mean_Group, Mixture_Short_Share * 100.f, Elapsed * 1000.f, Server_Clock == 1 ? "server clock" : "latency estimate", Elapsed_Server * 1000.f, Elapsed_Latency * 1000.f, Mixture_None * 100.f, Phase.Cycles, Phase.Confidence * 100.f, Mixture_Tick, Mixture_Tick_Share * 100.f, Mixture_Chance * 100.f, Mixture_Waited == 1 ? " (after waiting for a better moment)" : "", Sync_Text, Speed, Turn * 57.29578f, (Motion_Flags & Boost_Combat_Policy::Motion_Landed) != 0 ? " | lands" : "");
			}
			else
			{
				Statistics_Log("PREDICT    -> #%d | his cycle %.0f ms (+-%.0f) | my shot %.0f ms after his update (%s; server clock %.0f, latency estimate %.0f) | %d cycles (%.0f%% exact, %.0f%% temporal-safe; runner %d at %.0f%%) | speed %.0f, turn %.0f deg/s%s%s", Candidate_Number, Cycle * 1000.f, Sigma_Cycle * 1000.f, Elapsed * 1000.f, Server_Clock == 1 ? "server clock" : "latency estimate", Elapsed_Server * 1000.f, Elapsed_Latency * 1000.f, Phase.Cycles, Phase.Confidence * 100.f, Temporal_Confidence * 100.f, Phase.Runner_Up_Cycles, Phase.Runner_Up_Confidence * 100.f, Speed, Turn * 57.29578f, (Motion_Flags & Boost_Combat_Policy::Motion_Landed) != 0 ? " | lands" : "", (Motion_Flags & Boost_Combat_Policy::Motion_Wall) != 0 ? " | slides on a wall" : "");
			}

			break;
		}
	}

	Statistics_Perf_Add(Statistics_Perf_Scan, Scan_Start);

	// This point is reached only with a ready weapon and ammunition.
	static float Next_Wait_Log;
	// Every 5 s; the mask combines the reasons of every rejected scan since the last line (all candidates), so
	// nothing seen between lines is lost.

	static unsigned int Aim_Wait_Mask;

	static unsigned int Aim_Wait_Scans;
    static unsigned int Aim_Wait_Reasons[12]{};

	if (In_Attack == 0 && Sorted_Target_List.empty() == 0)
	{
        Combat_Block_Reason = (Rejected & 1) ? "record validity" : (Rejected & 16) ? "prediction confidence"
            : (Rejected & 1024) ? "prediction distance" : (Rejected & 128) ? "prediction timing"
            : (Rejected & 2048) ? "packet rhythm" : (Rejected & 32) ? "optional wait" : "geometry";
		Aim_Wait_Mask |= Rejected;

		Aim_Wait_Scans += 1;
        for (int bit=0;bit<12;++bit) Aim_Wait_Reasons[bit] += (Rejected & (1u<<bit)) != 0;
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
Statistics_Log("AIM WAIT -> weapon ready | candidates %d | valid records %d | predicted breaks %d | extrapolate %d | record targets paused %d | rejection mask %u over %u scans (1 record, 2 point, 4 ray, 8 no extrapolation, 16 confidence, 32 optional wait, 64 obstruction, 128 timing, 256 motion, 512 bones, 1024 range, 2048 rhythm) | no accepted aim point", (int)Sorted_Target_List.size(), Valid, Breaking, Interface_Extrapolate.Integer, Lag_Records_Paused_Count(), Rejected_Since, Scans_Since);
        Statistics_Log("AIM DETAIL -> last scan | poses searched %d | valid record visits %d | incompatible visits %d | geometric points %d | blocked world checks %d | low wall damage %d | full-coverage rejects %d | budget stops %d | engine check rejects %d | live point rejects %d | extra history records %d older record probes %d | forecast points %d alternative head accepted %d resolver mode %d",
            Record_Diagnostics.Pose_Searches, Record_Diagnostics.Valid_Records, Record_Diagnostics.Incompatible_Records,
            Record_Diagnostics.Geometry_Options, Record_Diagnostics.World_Blocked, Record_Diagnostics.Low_Damage,
            Record_Diagnostics.Coverage_Rejections, Record_Diagnostics.Budget_Stops, Record_Diagnostics.Engine_Disagreements,
            Live_Point_Rejections, Record_Diagnostics.Extra_Records, Record_Diagnostics.Older_Record_Probes,
            Forecast_Points_Checked,Forecast_Alternates_Accepted,Interface_Resolver_Extrapolated.Integer);
        Statistics_Log("AIM BLOCK COUNTS -> %u ready scans | record %u points %u ray %u no extrap %u confidence %u optional wait %u obstruction %u timing %u motion %u bones %u range %u rhythm %u | overlapping scan counts",
            Scans_Since,Aim_Wait_Reasons[0],Aim_Wait_Reasons[1],Aim_Wait_Reasons[2],Aim_Wait_Reasons[3],Aim_Wait_Reasons[4],Aim_Wait_Reasons[5],
            Aim_Wait_Reasons[6],Aim_Wait_Reasons[7],Aim_Wait_Reasons[8],Aim_Wait_Reasons[9],Aim_Wait_Reasons[10],Aim_Wait_Reasons[11]);
        for (auto& count : Aim_Wait_Reasons) count=0;
		Next_Wait_Log = Global_Variables->Real_Time + 5.f;
	}

	if ((Command->Buttons & 1) == 1)
    {
        Combat_Block_Reason = "attack created";
		if (In_Attack != 0 && Statistics_Pending_Count() > 0)
		{
			auto* Shot = Statistics_Pending_At(Statistics_Pending_Count() - 1);
			Shot->Input_Command = V7_Command.Input;
            Statistics_Log("SHOT TIMING -> serial %d | outgoing %.0f ms | incoming %.0f ms | execution %.3f | interval %.4f | clock %s | record sim %.3f",
                Shot->Serial, Shot->Timing.Outgoing * 1000.f, Shot->Timing.Incoming * 1000.f,
                Shot->Timing.Execution_Time, Shot->Timing.Interval, Shot->Timing.Server_Clock ? "tickbase" : "fallback", Shot->Record_Simulation_Time);
			if (Shot->Target > 0 && Shot->Target < 65) Combat_Waits[Shot->Target].Reset();
			// r12.9.14: his active weapon, "none" while he has none (the "!ak!m3" plugin bug leaves a player without one)
			const char* Target_Weapon = "unknown";
			if (Shot->Target > 0 && Shot->Target < 65)
			{
				void* Target_Entity = *(void**)((unsigned __int32)607973860 + ((Shot->Target - 4097) << 4));
				if (Target_Entity != nullptr)
				{
					using Get_Target_Weapon_Type = void*(__thiscall*)(void* Entity);
					void* Target_Active = Get_Target_Weapon_Type(604036352)(Target_Entity);
					const int Target_Weapon_Index = Target_Active ? V7_Weapon_Index(Target_Active) : 0;
					Target_Weapon = Target_Active == nullptr ? "none" : Target_Weapon_Index > 0 ? V7_Weapons[Target_Weapon_Index].Class : "unknown";
				}
			}
			Statistics_Log("SHOT COMMAND -> serial %d | input %d | tick %d | target %d | hide shot %d | weapon data %08X | aim %s | his weapon %s", Shot->Serial, Shot->Input_Command, Command->Tick_Number, Shot->Target, Hide_Shot_Active, (unsigned int)Shot->Weapon_Aim_Key, Shot->Body ? "body" : "head", Target_Weapon);
		}
		Command->Random_Seed = 32;

		Command->Command_Number = -2076434770;

		if (In_Attack == 0)
		{
			Compensate_Angles(Command->Angles, nullptr);

			Statistics_On_Manual_Shot(Global_Variables->Time);
		}

		In_Attack = 1;

		Send_Packet = Interface_Alternative.Integer * 2;

		if (Send_Packet != 0) Fakelag_Send_Reason = 2;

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
	}
}
