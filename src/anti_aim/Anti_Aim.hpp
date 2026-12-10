// Which way the anti-aim faces (the yaw that Angle_Y and the desync are added to)
//
// Before: the direction to the nearest enemy (or the last one who shot at me), and no anti-aim at all while no enemy is
// sent to me. An enemy who comes into my PVS is sent to me at once, but my anti-aim reaches the server one ping and one
// choke cycle later; until then he saw my real angles (log, thirteenth round: 42 of 73 head hits on me were his
// first shot at me).
//
// Anti_Aim_Always 1: with no enemy sent to me, face away from where the last one was (for 10 s), else from my view.
// Anti_Aim_Multi 1: face away from all of them at once: the average of the directions to each, an enemy who can see my
// head counting 4 times one who can't, and the threat (Anti_Aim_At_Threat) 3 times. When they stand on opposite
// sides the average says nothing (under 0.3 of the total), then the strongest one alone decides.
// Freestanding 1: from the strongest enemy's eyes, trace to two points 20 units left and right of my head. If exactly
// one of them is behind a wall, turn so the head goes there: with the pitch down the head leans forward, so the eyes
// face that side; with Fake_Pitch up it leans back, so they face away from it. The choice holds 0.3 s before going
// back to "no side", so it doesn't flicker at wall edges.
// Off by default since the twenty-third round: in the sessions that had it, enemies hit my head 13 times in 119 shots
// while it held a side (10.9%) against 29 in 326 without (8.9%). It turns the eye yaw, which every enemy receives, so
// his resolver sees it, and the hidden part (the desync side) still decides where the head is. Its self-grading
// (Statistics_Freestand_Evaluate) swapped the sides at 23:45:56 on about 5 head hits against 1 out of 40 shots each,
// which is within chance. Left in the menu as it was.

#include "Anti_Aim_Patterns.hpp"
#include "Anti_Aim_Classic.hpp"

Anti_Aim_Patterns Anti_Aim_Pattern_State;

// Classic anti-aim (Anti_Aim_Classic.hpp): the direction to the enemy the old source faced, the first of its sorted
// target list. The same enemies as that list: not white-listed (priority -1), alive, the other team, not dormant.
// When none is sent to me the old source had no anti-aim; r6 follows Anti_Aim_Always (Classic_Base_Choose): the spot
// of the last enemy faced for 10 s, then the view. Returns 0 only for Classic_Base_None. Number gets his index (0 if
// none is sent now) and Source where the direction came from, both for the log.

float Anti_Aim_Classic_Last_Origin[3];

float Anti_Aim_Classic_Last_Time;
int Anti_Aim_Classic_Last_Number;

void Anti_Aim_Classic_Reset_Last_Target()
{
    Anti_Aim_Classic_Last_Number = 0;
    Anti_Aim_Classic_Last_Time = 0.f;
}

// The side (Anti_Aim_Classic_Side, flipped after a head hit) is in Anti_Bruteforce.hpp, next to Anti_Aim_Threat

__int8 Anti_Aim_Classic_Base(void* Local_Player, const float* Local_Origin, float View_Yaw, float* Yaw, __int32* Number, __int32* Source)
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	void* Best = nullptr;

	__int32 Best_Priority = 0;

	float Best_Distance = 0.f;

	*Number = 0;
    Classic_Active_Enemies=0;

	for (__int32 Index = 1; Index <= Global_Variables->Maximum_Clients && Index < 65; Index += 1)
	{
		if (Players_Data[Index].Priority == -1)
		{
			continue;
		}

		void* Enemy = *(void**)((unsigned __int32)607973860 + ((Index - 4097) << 4));

		if (Enemy == nullptr || Enemy == Local_Player)
		{
			continue;
		}

		if (*(__int8*)((unsigned __int32)Enemy + 135) != 0 || *(__int32*)((unsigned __int32)Enemy + 144) == *(__int32*)((unsigned __int32)Local_Player + 144) || *(__int8*)((unsigned __int32)Enemy + 320) != 0)
		{
			continue;
		}

        ++Classic_Active_Enemies;

		float* Enemy_Origin = (float*)((unsigned __int32)Enemy + 668);

		float Distance = __builtin_sqrtf(__builtin_powf(Local_Origin[0] - Enemy_Origin[0], 2.f) + __builtin_powf(Local_Origin[1] - Enemy_Origin[1], 2.f) + __builtin_powf(Local_Origin[2] - Enemy_Origin[2], 2.f));

		// -2 (clean list) is read as 0, as in the aimbot's target list
		__int32 Priority = Players_Data[Index].Priority == -2 ? 0 : Players_Data[Index].Priority;

		if (Best == nullptr || Classic_Target_Before(Priority, Distance, Best_Priority, Best_Distance))
		{
			Best = Enemy;

			Best_Priority = Priority;

			Best_Distance = Distance;

			*Number = Index;
		}
	}

	*Source = Classic_Base_Choose(Best != nullptr, Interface_Anti_Aim_Always.Integer == 1, Anti_Aim_Classic_Last_Time, Global_Variables->Real_Time);

	if (*Source == Classic_Base_None)
	{
		return 0;
	}

	if (*Source == Classic_Base_View)
	{
		*Yaw = View_Yaw;

		return 1;
	}

	if (*Source == Classic_Base_Enemy)
	{
		Anti_Aim_Classic_Last_Number = *Number;
		Byte_Manager::Copy_Bytes(1, Anti_Aim_Classic_Last_Origin, sizeof(Anti_Aim_Classic_Last_Origin), (float*)((unsigned __int32)Best + 668));

		Anti_Aim_Classic_Last_Time = Global_Variables->Real_Time;
	}
	*Number = Classic_Base_Target(*Source, *Number, Anti_Aim_Classic_Last_Number);

	*Yaw = __builtin_atan2f(Anti_Aim_Classic_Last_Origin[1] - Local_Origin[1], Anti_Aim_Classic_Last_Origin[0] - Local_Origin[0]) * 180.f / 3.1415927f;

	return 1;
}


float Anti_Aim_Last_Enemy_Origin[3];

float Anti_Aim_Last_Enemy_Time;

Anti_Aim_Group_Base Anti_Aim_Packet_Base = {};

struct Anti_Aim_Cover_Sample
{
    bool Valid = false;
    float Time = 0.f, Local[3]{}, Enemy[3]{}, Bearing = 0.f, Weight = 1.f;
    int Threat = 0, Side = 0;
    void* Entity = nullptr;
    void* Weapon = nullptr;
    bool Matches(float now, const float* local, const float* enemy, void* entity, void* weapon, float bearing) const
    {
        if (!Valid || Entity != entity || Weapon != weapon || Threat != Anti_Aim_Threat
            || now < Time || now - Time > .05f || std::fabs(std::remainder(bearing - Bearing, 360.f)) > 3.f) return false;
        float local_delta = 0.f, enemy_delta = 0.f;
        for (int axis = 0; axis < 3; ++axis)
        { local_delta += (local[axis]-Local[axis])*(local[axis]-Local[axis]); enemy_delta += (enemy[axis]-Enemy[axis])*(enemy[axis]-Enemy[axis]); }
        return local_delta <= 16.f && enemy_delta <= 16.f;
    }
    void Store(float now, const float* local, const float* enemy, void* entity, void* weapon, float bearing)
    {
        Valid = true; Time = now; Entity = entity; Weapon = weapon; Bearing = bearing; Threat = Anti_Aim_Threat;
        for (int axis = 0; axis < 3; ++axis) { Local[axis] = local[axis]; Enemy[axis] = enemy[axis]; }
    }
};
Anti_Aim_Cover_Sample Anti_Aim_Visibility[65], Anti_Aim_Cover, Anti_Aim_Hidden_Cover;

void Anti_Aim_Reset_Patterns()
{
    Classic_Group_Pitch_Defended = false;
	Anti_Aim_Pattern_State.Reset();
	Anti_Aim_Packet_Base.Active = false;
    for (auto& sample : Anti_Aim_Visibility) sample.Valid = false;
    Anti_Aim_Cover.Valid = false;
    Anti_Aim_Hidden_Cover.Valid = false;
}

Heading_Filter Anti_Aim_Bearing = {};

__int32 Anti_Aim_Bearing_Target;

__int32 Anti_Aim_Bearing_Mode;

void Anti_Aim_Reset_Player(int Number)
{
    if (Number <= 0 || Number >= 65) return;
    if (Anti_Aim_Classic_Last_Number == Number) Anti_Aim_Classic_Reset_Last_Target();
    Anti_Aim_Visibility[Number] = {};
    if (Anti_Aim_Primary == Number || Anti_Aim_Bearing_Target == Number)
    {
        Anti_Aim_Primary = 0;
        Anti_Aim_Bearing_Target = 0;
        Anti_Aim_Bearing.Reset();
        Anti_Aim_Packet_Base.Active = false;
        Anti_Aim_Cover.Valid = false;
        Anti_Aim_Hidden_Cover.Valid = false;
        Anti_Aim_Last_Enemy_Time = 0.f;
        Anti_Aim_Freestand_Side = 0;
    }
}

// Anti_Aim_Freestand_Side / _Time: Anti_Bruteforce.hpp (the statistics log the side)

struct Anti_Aim_Base_Structure
{
	// Yaw towards the enemies (Angle_Y 180 then faces away)

	float Yaw;

	// Offset added instead of Angle_Y (freestanding), or Angle_Y itself

	float Yaw_Offset;
};

__int8 Anti_Aim_Compute_Base(void* Local_Player, float* Local_Origin, float View_Yaw, Anti_Aim_Base_Structure* Base)
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	float My_Head[3] = { Local_Origin[0], Local_Origin[1], Local_Origin[2] + 64.f };

	float Sum[2] = { 0.f, 0.f };

	float Weight_Total = 0.f;

	void* Primary = nullptr;

	__int32 Primary_Number = 0;

	float Primary_Weight = -1.f;

	float Primary_Distance = 0.f;

	__int32 Primary_Priority = 0;

	float Threat_Age = Global_Variables->Real_Time - Anti_Aim_Threat_Time;

	__int8 Threat_Recent = Interface_Anti_Aim_At_Threat.Integer == 1 && Threat_Age >= 0.f && Threat_Age < 3.f;

	for (__int32 Number = 1; Number <= Global_Variables->Maximum_Clients; Number += 1)
	{
		if (Number >= 65 || Players_Data[Number].Priority == -1)
		{
			continue;
		}

		void* Enemy = *(void**)((unsigned __int32)607973860 + ((Number - 4097) << 4));

		if (Enemy == nullptr || Enemy == Local_Player)
		{
			continue;
		}

		if (*(__int8*)((unsigned __int32)Enemy + 135) != 0 || *(__int32*)((unsigned __int32)Enemy + 144) == *(__int32*)((unsigned __int32)Local_Player + 144) || *(__int8*)((unsigned __int32)Enemy + 320) != 0)
		{
			continue;
		}

		float* Enemy_Origin = (float*)((unsigned __int32)Enemy + 668);

		float Direction[2] = { Enemy_Origin[0] - Local_Origin[0], Enemy_Origin[1] - Local_Origin[1] };

		float Distance = __builtin_hypotf(Direction[0], Direction[1]);

		if (Distance < 1.f)
		{
			continue;
		}

		float Weight = 1.f;

		if (Interface_Anti_Aim_Multi.Integer == 1)
		{
            auto& cached = Anti_Aim_Visibility[Number];
            const float bearing = std::atan2(Direction[1], Direction[0]) * 57.2957795f;
            if (!cached.Matches(Global_Variables->Real_Time, Local_Origin, Enemy_Origin, Enemy, nullptr, bearing))
            {
                float Enemy_Eye[3] = {Enemy_Origin[0], Enemy_Origin[1], Enemy_Origin[2] + 64.f};
                Autowall_Trace_Structure Trace;
                Autowall_Trace_Line_World(Enemy_Eye, My_Head, &Trace);
                cached.Store(Global_Variables->Real_Time, Local_Origin, Enemy_Origin, Enemy, nullptr, bearing);
                cached.Weight = Trace.Fraction == 1.f ? 1.f : .25f;
            }
            Weight = cached.Weight;
		}

		if (Threat_Recent == 1 && Number == Anti_Aim_Threat)
		{
			Weight *= 3.f;
		}

		Sum[0] += Direction[0] / Distance * Weight;

		Sum[1] += Direction[1] / Distance * Weight;

		Weight_Total += Weight;

		// The strongest: by weight, then (as before) by Set_Priority, then the nearest

		__int32 Priority = Players_Data[Number].Priority == -2 ? 0 : Players_Data[Number].Priority;

		__int8 Better = Primary == nullptr || Weight > Primary_Weight + 1e-3f;

		if (Better == 0 && __builtin_fabsf(Weight - Primary_Weight) <= 1e-3f)
		{
			Better = Priority > Primary_Priority || (Priority == Primary_Priority && Distance < Primary_Distance);
		}

		if (Better == 1)
		{
			Primary = Enemy;

			Primary_Number = Number;

			Primary_Weight = Weight;

			Primary_Distance = Distance;

			Primary_Priority = Priority;
		}
	}

	Base->Yaw_Offset = Interface_Angle_Y.Floating_Point;

	if (Primary == nullptr)
	{
		Anti_Aim_Bearing.Reset();
		Anti_Aim_Freestand_Side = 0;

		if (Interface_Anti_Aim_Always.Integer == 0)
		{
			return 0;
		}

		float Age = Global_Variables->Real_Time - Anti_Aim_Last_Enemy_Time;

		if (Anti_Aim_Last_Enemy_Time != 0.f && Age >= 0.f && Age < 10.f)
		{
			Base->Yaw = __builtin_atan2f(Anti_Aim_Last_Enemy_Origin[1] - Local_Origin[1], Anti_Aim_Last_Enemy_Origin[0] - Local_Origin[0]) * 180.f / 3.1415927f;
		}
		else
		{
			Base->Yaw = View_Yaw;
		}

		return 1;
	}

	// Anti_Aim_Learn draws the next state from this enemy's numbers

	Anti_Aim_Primary = Primary_Number;

	float* Primary_Origin = (float*)((unsigned __int32)Primary + 668);

	Byte_Manager::Copy_Bytes(1, Anti_Aim_Last_Enemy_Origin, sizeof(Anti_Aim_Last_Enemy_Origin), Primary_Origin);

	Anti_Aim_Last_Enemy_Time = Global_Variables->Real_Time;

	float Primary_Yaw = __builtin_atan2f(Primary_Origin[1] - Local_Origin[1], Primary_Origin[0] - Local_Origin[0]) * 180.f / 3.1415927f;

	Base->Yaw = Primary_Yaw;

	if (Interface_Anti_Aim_Multi.Integer == 1)
	{
		if (__builtin_hypotf(Sum[0], Sum[1]) >= Weight_Total * 0.3f)
		{
			Base->Yaw = __builtin_atan2f(Sum[1], Sum[0]) * 180.f / 3.1415927f;
		}
	}

	if (Interface_Freestanding.Integer == 1 && Anti_Aim_Freestand_Mode != 2)
	{
        using Get_Weapon_Type = void*(__thiscall*)(void* Entity);
        void* Primary_Weapon = Get_Weapon_Type(604036352)(Primary);
        int Side = Anti_Aim_Cover.Side;
        if (!Anti_Aim_Cover.Matches(Global_Variables->Real_Time, Local_Origin, Primary_Origin, Primary, Primary_Weapon, Primary_Yaw))
        {
		float Enemy_Eye[3] = { Primary_Origin[0], Primary_Origin[1], Primary_Origin[2] + 64.f };

		float Left_Yaw = (Primary_Yaw + 90.f) * 3.1415927f / 180.f;

		float Left[2] = { __builtin_cosf(Left_Yaw) * 20.f, __builtin_sinf(Left_Yaw) * 20.f };

		float Left_Point[3] = { My_Head[0] + Left[0], My_Head[1] + Left[1], My_Head[2] };

		float Right_Point[3] = { My_Head[0] - Left[0], My_Head[1] - Left[1], My_Head[2] };

		Autowall_Trace_Structure Left_Trace;

		Autowall_Trace_Line_World(Enemy_Eye, Left_Point, &Left_Trace);

		Autowall_Trace_Structure Right_Trace;

		Autowall_Trace_Line_World(Enemy_Eye, Right_Point, &Right_Trace);

		__int8 Left_Hidden = Left_Trace.Fraction < 1.f;

		__int8 Right_Hidden = Right_Trace.Fraction < 1.f;

        Side = 0;

		// Prefer the side with less bullet damage after the primary threat's weapon penetrates the cover. The stop
		// distance form traces the world up to the prospective head point, so it also works before the model actually
		// occupies that anti-aim pose. Fall back to the binary visibility test if no weapon is available.

		if (Primary_Weapon != nullptr)
		{
			auto Incoming_Damage = [&](float* Point) -> float
			{
				float Direction[3] = { Point[0] - Enemy_Eye[0], Point[1] - Enemy_Eye[1], Point[2] - Enemy_Eye[2] };

				float Distance = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

				if (Distance < 1.f)
				{
					return 1e30f;
				}

				Direction[0] /= Distance;
				Direction[1] /= Distance;
				Direction[2] /= Distance;

				__int32 Group = 0;

				__int8 Penetrated = 0;

				return Autowall_Damage(Enemy_Eye, Direction, Primary, Primary_Weapon, Local_Player, &Group, &Penetrated, Distance);
			};

			float Left_Damage = Incoming_Damage(Left_Point);

			float Right_Damage = Incoming_Damage(Right_Point);

			if (Left_Damage + 3.f < Right_Damage)
			{
				Side = 1;
			}
			else if (Right_Damage + 3.f < Left_Damage)
			{
				Side = 2;
			}
		}

		if (Side == 0 && Left_Hidden == 1 && Right_Hidden == 0)
		{
			Side = 1;
		}

		if (Side == 0 && Right_Hidden == 1 && Left_Hidden == 0)
		{
			Side = 2;
		}
        Anti_Aim_Cover.Store(Global_Variables->Real_Time, Local_Origin, Primary_Origin, Primary, Primary_Weapon, Primary_Yaw);
        Anti_Aim_Cover.Side = Side;
        }

		if (Side != 0)
		{
			Anti_Aim_Freestand_Side = Side;

			Anti_Aim_Freestand_Time = Global_Variables->Real_Time;
		}
		else
		{
			float Held = Global_Variables->Real_Time - Anti_Aim_Freestand_Time;

			if (Held < 0.f || Held > 0.3f)
			{
				Anti_Aim_Freestand_Side = 0;
			}
		}

		if (Anti_Aim_Freestand_Side != 0)
		{
			// The side is relative to the strongest enemy, so it is measured from his direction

			Base->Yaw = Primary_Yaw;

			float Offset = Anti_Aim_Freestand_Side == 1 ? 90.f : -90.f;

			// The pitch the server ends up with: Angle_X 180 is down unless Fake_Pitch picked up; a negative one is up

			float Pitch = Interface_Angle_X.Floating_Point;

			__int8 Pitch_Up = (Pitch == 180.f && Anti_Bruteforce_Real_Pitch_Up() == 1) || (Pitch < 0.f && Pitch >= -90.f);

			// Swapped by Statistics_Freestand_Evaluate when the side as designed took more head hits

			if ((Pitch_Up ^ (Anti_Aim_Freestand_Mode == 1)) == 1)
			{
				Offset = -Offset;
			}

			Base->Yaw_Offset = Offset;
		}
	}
	else
	{
		Anti_Aim_Freestand_Side = 0;
	}

	__int32 Bearing_Mode = Interface_Anti_Aim_Multi.Integer * 4 + Anti_Aim_Freestand_Side;
	if (Primary_Number != Anti_Aim_Bearing_Target || Bearing_Mode != Anti_Aim_Bearing_Mode)
	{
		Anti_Aim_Bearing.Reset();
	}
	Anti_Aim_Bearing_Target = Primary_Number;
	Anti_Aim_Bearing_Mode = Bearing_Mode;
	if (Anti_Aim_Bearing.Update(Base->Yaw, Global_Variables->Real_Time))
	{
		Base->Yaw = Anti_Aim_Bearing.Angle;
	}

	return 1;
}

// Choked-side-only edge cover selection: finds which side hides the real head behind wall geometry relative to
// Anti_Aim_Primary without rotating Sent Eye Yaw (keeps eye yaw steady while tucking desync into cover).
inline int Anti_Aim_Hidden_Cover_Side(void* Local_Player, const float* Local_Origin)
{
	if (!Local_Player || !Local_Origin || Anti_Aim_Primary <= 0 || Anti_Aim_Primary >= 65) return 0;
	void* Threat = *(void**)((unsigned __int32)607973860 + ((Anti_Aim_Primary - 4097) << 4));
	if (!Threat || Threat == Local_Player || *(__int8*)((unsigned __int32)Threat + 135) != 0
		|| *(__int8*)((unsigned __int32)Threat + 320) != 0)
		return 0;

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;
	if (!Global_Variables) return 0;

	const float* Threat_Origin = (const float*)((unsigned __int32)Threat + 668);
	const float Dx = Threat_Origin[0] - Local_Origin[0];
	const float Dy = Threat_Origin[1] - Local_Origin[1];
	const float Len = __builtin_hypotf(Dx, Dy);
	if (Len < 16.f) return 0;

	const float Bearing = __builtin_atan2f(Dy, Dx) * 57.29578f;
	if (!Anti_Aim_Hidden_Cover.Matches(Global_Variables->Real_Time, Local_Origin, Threat_Origin, Threat, nullptr, Bearing))
	{
		const float Head_Z = Local_Origin[2] + ((*(__int32*)((unsigned __int32)Local_Player + 692) & 2) ? 46.f : 64.f);
		const float Left_X = (-Dy / Len) * 20.f;
		const float Left_Y = (Dx / Len) * 20.f;
		float Enemy_Eye[3] = { Threat_Origin[0], Threat_Origin[1], Threat_Origin[2] + 64.f };
		float Left_Pt[3] = { Local_Origin[0] + Left_X, Local_Origin[1] + Left_Y, Head_Z };
		float Right_Pt[3] = { Local_Origin[0] - Left_X, Local_Origin[1] - Left_Y, Head_Z };
		Autowall_Trace_Structure Trace_L, Trace_R;
		Autowall_Trace_Line_World(Enemy_Eye, Left_Pt, &Trace_L);
		Autowall_Trace_Line_World(Enemy_Eye, Right_Pt, &Trace_R);
		int Side = 0;
		if (Trace_L.Fraction < 0.98f && Trace_L.Fraction + 0.10f < Trace_R.Fraction) Side = 1;
		else if (Trace_R.Fraction < 0.98f && Trace_R.Fraction + 0.10f < Trace_L.Fraction) Side = -1;
		Anti_Aim_Hidden_Cover.Store(Global_Variables->Real_Time, Local_Origin, Threat_Origin, Threat, nullptr, Bearing);
		Anti_Aim_Hidden_Cover.Side = Side;
	}
	return Anti_Aim_Hidden_Cover.Side;
}
