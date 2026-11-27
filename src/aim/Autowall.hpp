#include "Penetration_Math.hpp"

bool Autowall_Path_Verified = false;
unsigned int Autowall_Trace_Cache_Hits = 0, Autowall_Trace_Calls = 0;

// Autowall: a copy of the game's own bullet penetration loop, CCSPlayer::FireBullet (client.dll 0x241CEE30, v34).
// Everything below was read out of this client.dll:
//   weapon info (FX_FireBullets 0x241D5160): Penetration +0x7DC, Damage +0x7E0, Range +0x7E4, RangeModifier +0x7E8, AmmoType +0x620
//   GetBulletTypeParameters 0x241CE4B0 (ammo type -> penetration power / distance)
//   GetMaterialParameters 0x241CE670 (decoded into Autowall_Get_Material_Parameters below)
//   physprops [0x243EA310] -> GetSurfaceData (vtable +0x14) -> material at +0x48
//   enginetrace [0x243BEAB0] -> PointContents (vtable +0x0), used by TraceToExit (0x241CE960, step 24, max 128)

struct Autowall_Trace_Structure
{
	float Start[3];

	float End[3];

	float Normal[3];

	float Plane_Distance;

	unsigned __int8 Plane_Type;

	unsigned __int8 Plane_Sign_Bits;

	unsigned __int8 Plane_Pad[2];

	float Fraction;

	__int32 Contents;

	unsigned __int16 Displacement_Flags;

	__int8 All_Solid;

	__int8 Start_Solid;

	float Fraction_Left_Solid;

	char* Surface_Name;

	__int16 Surface_Props;

	unsigned __int16 Surface_Flags;

	__int32 Group;

	__int16 Physics_Bone;

	void* Entity;

	__int32 Hitbox;
};

static_assert(__builtin_offsetof(Autowall_Trace_Structure, Fraction) == 44);

static_assert(__builtin_offsetof(Autowall_Trace_Structure, Contents) == 48);

static_assert(__builtin_offsetof(Autowall_Trace_Structure, Surface_Props) == 64);

static_assert(__builtin_offsetof(Autowall_Trace_Structure, Group) == 68);

static_assert(__builtin_offsetof(Autowall_Trace_Structure, Entity) == 76);

static_assert(sizeof(Autowall_Trace_Structure) == 84);

struct alignas(16) Autowall_Ray_Structure
{
	__int8 Bytes[80];
};

struct Autowall_Filter_Structure
{
	void* Table;

	void* Skip;

	__int32 Collision_Group;
};

// Same trace calls and mask (MASK_SHOT | CONTENTS_HITBOX) as the aimbot's Perform_Trace and the game's FireBullet

void Autowall_Trace_Line(float* Start, float* End, void* Skip, Autowall_Trace_Structure* Trace)
{
	using Initialize_Ray_Type = void(__thiscall*)(void* Ray, float* Start, float* End);

	using Perform_Trace_Type = void(__thiscall*)(void* Tracer, void* Ray, __int32 Mask, void* Filter, void* Trace);

	Autowall_Ray_Structure Ray;

	Initialize_Ray_Type(537380224)(&Ray, Start, End);

	Autowall_Filter_Structure Filter = { (void*)607282692, Skip, 0 };

	Perform_Trace_Type(537565888)((void*)540446304, &Ray, 1174421515, &Filter, Trace);
}

// A trace filter that lets the ray pass through every player (ITraceFilter: ShouldHitEntity, GetTraceType; both
// __thiscall, written as __fastcall with the unused edx). Players are told apart by the C_CSPlayer vtable the resolver
// checks too. Used where the players' current hitboxes must not count: a lag record of the target (the server moves
// him back, so where the client shows him now is in the way of nothing), and the freestanding checks (walls only).

struct Autowall_World_Filter_Structure { void** Table; void* Skip; };

__int8 __fastcall Autowall_World_Should_Hit(void* Filter, void* Unused, void* Entity, __int32 Mask)
{
	if (Entity == nullptr)
	{
		return 1;
	}

	return Entity != ((Autowall_World_Filter_Structure*)Filter)->Skip && *(void**)Entity != (void*)607350148;
}

__int32 __fastcall Autowall_World_Trace_Type(void* Filter, void* Unused)
{
	return 0;
}

void* Autowall_World_Filter_Table[2] = { (void*)Autowall_World_Should_Hit, (void*)Autowall_World_Trace_Type };

void Autowall_Trace_Line_World_Raw(float* Start, float* End, Autowall_Trace_Structure* Trace, void* Skip)
{
	using Initialize_Ray_Type = void(__thiscall*)(void* Ray, float* Start, float* End);

	using Perform_Trace_Type = void(__thiscall*)(void* Tracer, void* Ray, __int32 Mask, void* Filter, void* Trace);

	Autowall_Ray_Structure Ray;

	Initialize_Ray_Type(537380224)(&Ray, Start, End);

	Autowall_World_Filter_Structure Filter = { Autowall_World_Filter_Table, Skip };

	Perform_Trace_Type(537565888)((void*)540446304, &Ray, 1174421515, &Filter, Trace);
}

// Scope is one command, including predicted commands. Doors and breakables are
// re-traced on the next command; live player/bone traces are NEVER cached.
Penetration_Math::Command_Trace_Cache<Autowall_Trace_Structure> Autowall_Trace_Cache;
void Autowall_Begin_Command() { Autowall_Trace_Cache.Reset(); }
void Autowall_Trace_Line_World(float* start, float* end, Autowall_Trace_Structure* trace, void* skip = nullptr) {
    if (Autowall_Trace_Cache.Find(start, end, skip, *trace)) { ++Autowall_Trace_Cache_Hits; return; }
    ++Autowall_Trace_Calls;
    Autowall_Trace_Line_World_Raw(start, end, trace, skip);
    Autowall_Trace_Cache.Store(start, end, skip, *trace);
}

void Autowall_Clip_Trace_To_Players(float* Start, float* End, void* Skip, Autowall_Trace_Structure* Trace)
{
	using Clip_Trace_Type = void(__cdecl*)(float* Start, float* End, __int32 Mask, void* Filter, void* Trace);

	Autowall_Filter_Structure Filter = { (void*)607282692, Skip, 0 };

	Clip_Trace_Type(605426672)(Start, End, 1174421515, &Filter, Trace);
}

unsigned __int16 Autowall_Get_Material(Autowall_Trace_Structure* Trace)
{
	void* Physics_Props = *(void**)0x243EA310;

	using Get_Surface_Data_Type = void*(__thiscall*)(void* Physics_Props, __int32 Surface_Props);

	void* Surface_Data = (*(Get_Surface_Data_Type**)Physics_Props)[5](Physics_Props, Trace->Surface_Props);

	if (Surface_Data == nullptr)
	{
		return 0;
	}

	return *(unsigned __int16*)((unsigned __int32)Surface_Data + 0x48);
}

// Decoded from the jump table of GetMaterialParameters (0x241CE670)

void Autowall_Get_Material_Parameters(unsigned __int16 Material, float* Penetration_Modifier, float* Damage_Modifier)
{
    Penetration_Math::Material(Material, *Penetration_Modifier, *Damage_Modifier);
}

// TraceToExit (0x241CE960): step forward until the point is outside solid geometry

__int8 Autowall_Trace_To_Exit(float* Start, float* Direction, float* End)
{
	void* Engine_Trace = *(void**)0x243BEAB0;

	using Point_Contents_Type = __int32(__thiscall*)(void* Engine_Trace, float* Position, void* Entity);

	float Distance = 0.f;

	Step_Label:
	{
		if (Distance <= 128.f)
		{
			Distance += 24.f;

			End[0] = Start[0] + Direction[0] * Distance;

			End[1] = Start[1] + Direction[1] * Distance;

			End[2] = Start[2] + Direction[2] * Distance;

			if (((*(Point_Contents_Type**)Engine_Trace)[0](Engine_Trace, End, nullptr) & 33570827) == 0)
			{
				return 1;
			}

			goto Step_Label;
		}
	}

	return 0;
}

// CCSPlayer::TraceAttack hitgroup multipliers (armor is not taken into account)

float Autowall_Hitgroup_Multiplier(__int32 Group)
{
	switch (Group)
	{
		case 1: return 4.f;

		case 3: return 1.25f;

		case 6: return 0.75f;

		case 7: return 0.75f;

		default: return 1.f;
	}
}

// Returns the damage the bullet would do to Target (0 if it never reaches him), its hitgroup,
// and whether it had to go through a wall on the way.
// Stop_Distance > 0 (lag records): the target is not traced at all. Players are passed through, and the result is the
// damage left when the bullet has travelled Stop_Distance (where Lag_Records.hpp found his hitbox on that record),
// before the hitgroup multiplier; Hitgroup stays 0, the caller knows it.

float Autowall_Damage(float* Eye_Position, float* Direction, void* Local_Player, void* Weapon, void* Target, __int32* Hitgroup, __int8* Penetrated, float Stop_Distance = 0.f)
{
	*Hitgroup = 0;
    Autowall_Path_Verified = true;

	*Penetrated = 0;

	using Get_Weapon_Data_Type = void*(__thiscall*)(void* Weapon);

	unsigned __int32 Weapon_Data = (unsigned __int32)Get_Weapon_Data_Type(604037872)(Weapon);

	__int32 Penetration = *(__int32*)(Weapon_Data + 0x7DC);

	float Damage = (float)*(__int32*)(Weapon_Data + 0x7E0);

	float Distance = *(float*)(Weapon_Data + 0x7E4);

	float Range_Modifier = *(float*)(Weapon_Data + 0x7E8);

	__int32 Ammo_Type = *(__int32*)(Weapon_Data + 0x620);

	float Penetration_Power = 0.f;

	float Penetration_Distance = 0.f;

	using Get_Bullet_Type_Parameters_Type = void(__stdcall*)(__int32 Ammo_Type, float* Penetration_Power, float* Penetration_Distance);

	Get_Bullet_Type_Parameters_Type(0x241CE4B0)(Ammo_Type, &Penetration_Power, &Penetration_Distance);

	float Current_Distance = 0.f;

	float Source[3] = { Eye_Position[0], Eye_Position[1], Eye_Position[2] };

	__int32 Segments = 0;

	Segment_Label:
	{
		if (Damage <= 0.f || Distance <= 0.f || Segments == 8)
		{
			return 0.f;
		}

		Segments += 1;

		float End[3] =
		{
			Source[0] + Direction[0] * Distance,

			Source[1] + Direction[1] * Distance,

			Source[2] + Direction[2] * Distance
		};

		Autowall_Trace_Structure Trace;

		if (Stop_Distance > 0.f)
		{
			Autowall_Trace_Line_World(Source, End, &Trace);

			// The record's hitbox comes before the next wall (or before the range runs out): the bullet gets there,
			// and the range falloff is the game's for a hit at that distance

			if (Current_Distance + Trace.Fraction * Distance >= Stop_Distance)
			{
				if (Trace.Start_Solid || Trace.All_Solid) { Autowall_Path_Verified = false; return 0.f; }
                return Penetration_Math::Falloff(Damage, Range_Modifier, Stop_Distance);
			}
		}
		else
		{
			Autowall_Trace_Line(Source, End, Local_Player, &Trace);

			float Clip_End[3] =
			{
				End[0] + Direction[0] * 40.f,

				End[1] + Direction[1] * 40.f,

				End[2] + Direction[2] * 40.f
			};

			Autowall_Clip_Trace_To_Players(Source, Clip_End, Local_Player, &Trace);
		}

		if (Trace.Fraction == 1.f)
		{
			return 0.f;
		}

		if (Trace.Start_Solid || Trace.All_Solid) { Autowall_Path_Verified = false; return 0.f; }
        unsigned __int16 Enter_Material = Autowall_Get_Material(&Trace);
        if (!Penetration_Math::Material_Trusted(Enter_Material, Trace.Entity == Target, (Trace.Contents & 8) != 0)) Autowall_Path_Verified = false;

		float Penetration_Modifier;

		float Damage_Modifier;

		Autowall_Get_Material_Parameters(Enter_Material, &Penetration_Modifier, &Damage_Modifier);

		__int8 Hit_Grate = (Trace.Contents & 8) != 0;

		if (Hit_Grate == 1)
		{
			Penetration_Modifier = 1.f;

			Damage_Modifier = 0.99f;
		}

		Current_Distance += Trace.Fraction * Distance;

		Damage = Penetration_Math::Falloff(Damage, Range_Modifier, Current_Distance);

		if (Current_Distance > Penetration_Distance)
		{
			if (Penetration > 0)
			{
				Penetration = 0;
			}
		}

		if (Trace.Entity == Target)
		{
			*Hitgroup = Trace.Group;

			return Damage * Autowall_Hitgroup_Multiplier(Trace.Group);
		}

		if (Penetration == 0)
		{
			if (Hit_Grate == 0)
			{
				return 0.f;
			}
		}
		else
		{
			if (Penetration < 0)
			{
				return 0.f;
			}
		}

		float Exit[3];

		if (Autowall_Trace_To_Exit(Trace.End, Direction, Exit) == 0)
		{
			return 0.f;
		}

		Autowall_Trace_Structure Exit_Trace;

		if (Stop_Distance > 0.f) Autowall_Trace_Line_World(Exit, Trace.End, &Exit_Trace);
        else Autowall_Trace_Line(Exit, Trace.End, nullptr, &Exit_Trace);

		if (Exit_Trace.Entity != Trace.Entity)
		{
			if (Exit_Trace.Entity != nullptr)
			{
				if (Stop_Distance > 0.f) Autowall_Trace_Line_World(Exit, Trace.End, &Exit_Trace, Exit_Trace.Entity);
                else Autowall_Trace_Line(Exit, Trace.End, Exit_Trace.Entity, &Exit_Trace);
			}
		}

		if (Exit_Trace.Start_Solid || Exit_Trace.All_Solid || Exit_Trace.Fraction >= 1.f) { Autowall_Path_Verified = false; return 0.f; }
        unsigned __int16 Exit_Material = Autowall_Get_Material(&Exit_Trace);
        if (!Penetration_Math::Known(Exit_Material) && !Hit_Grate) Autowall_Path_Verified = false;

		if (Enter_Material == Exit_Material)
		{
			if (Exit_Material == 'W' || Exit_Material == 'M')
			{
				Penetration_Modifier *= 2.f;
			}
		}

		float Trace_Distance = __builtin_sqrtf(__builtin_powf(Exit_Trace.End[0] - Trace.End[0], 2.f) + __builtin_powf(Exit_Trace.End[1] - Trace.End[1], 2.f) + __builtin_powf(Exit_Trace.End[2] - Trace.End[2], 2.f));

		if (Trace_Distance < .001f || Trace_Distance > Penetration_Power * Penetration_Modifier)
		{
			return 0.f;
		}

		Penetration_Power -= Trace_Distance / Penetration_Modifier;

		Current_Distance += Trace_Distance;

		Source[0] = Exit_Trace.End[0];

		Source[1] = Exit_Trace.End[1];

		Source[2] = Exit_Trace.End[2];

		Distance = (Distance - Current_Distance) * 0.5f;

		Damage *= Damage_Modifier;

		Penetration -= 1;

		*Penetrated = 1;

		goto Segment_Label;
	}
}

// Damage after armor, as CCSPlayer::OnTakeDamage does it. Armor covers generic, chest, stomach and arms, the head only
// with a helmet, never the legs. Health damage = damage * (0.5 * weapon armor ratio); the armor absorbs half of the rest,
// and if the armor runs out the remainder (2 per armor point) goes to health.
// Armor / helmet come from player_hurt events (see Event_Processor.hpp); unknown means 100 armor with a helmet.
// The weapon armor ratio is at +0x664 of the weapon data (same layout as Penetration +0x7DC etc.).

float Autowall_Apply_Armor(float Damage, __int32 Group, void* Weapon, void* Target)
{
	Player_Data_Structure* Target_Data = &Players_Data[*(__int32*)((unsigned __int32)Target + 80)];

	__int32 Armor = Target_Data->Armor_Known == 1 ? Target_Data->Armor : 100;

	__int8 Helmet = Target_Data->Helmet_Known == 1 ? Target_Data->Helmet : 1;

	__int8 Armored = 0;

	if (Armor > 0)
	{
		if (Group == 0 || Group == 2 || Group == 3 || Group == 4 || Group == 5)
		{
			Armored = 1;
		}

		if (Group == 1)
		{
			Armored = Helmet;
		}
	}

	if (Armored == 1)
	{
		using Get_Weapon_Data_Type = void*(__thiscall*)(void* Weapon);

		float Armor_Ratio = *(float*)((unsigned __int32)Get_Weapon_Data_Type(604037872)(Weapon) + 0x664);

		// Sanity check (every CS:S weapon is between 1.0 and 2.0); fall back to a typical rifle value

		if (Armor_Ratio <= 0.f || Armor_Ratio > 3.f)
		{
			Armor_Ratio = 1.5f;
		}

		return Penetration_Math::Armor(Damage, Armor_Ratio, Armor, true);
	}

	return __builtin_floorf(Damage);
}

// Minimum damage for a shot through a wall: Autowall_Minimum_Damage, but never more than his remaining health

float Autowall_Required_Damage(void* Target)
{
	__int32 Health = Players_Data[*(__int32*)((unsigned __int32)Target + 80)].Health;

	if (Health <= 0)
	{
		Health = 100;
	}

    const float requested = V7_Damage_Active ? Interface_V7_Override_Damage.Floating_Point : V7_Effective.Damage;
	return min(requested, (float)Health);
}

// Strict mode requires a known-material, non-solid, complete penetration path.
// Distance/damage alone cannot establish whether an otherwise valid path fails.
__int8 Autowall_Wall_Shot_Trusted(float Damage, float Distance)
{
	if (Interface_Autowall_Strict.Integer == 0)
	{
		return 1;
	}

	return Penetration_Math::Trusted(Damage, Distance, Autowall_Path_Verified);
}

float Autowall_Last_Damage;

__int8 Autowall_Last_Penetrated;
