#pragma once

// v7.6.5: lethal body shots on a head-only server that gives back only the body damage a player survives.
//
// Evidence, 25 Nov logs: up to the 18:49 session I survived every 100+ damage body hit (5 of 5 at 109-110 chest), so
// body damage was always restored then. From 22:04, 3 of 3 such hits killed me (113 chest, 142 and 138 stomach), while
// 17 chest hits of 27 on one player over 20 s (21:56 session) did not kill him. Damage that kills counts; damage he
// survives is given back. Hits close together add up before the restore (47 + 47 + 79 chest killed within a second,
// 21:03:09), so survived body damage still counts for Lethal_Body_Window seconds after the hit.
//
// The server can also run the old mode, which restores even lethal body damage. Every lethal body hit seen (mine
// and everyone else's) is therefore checked against a player_death: two that don't kill, and more failures than
// kills, switch the lethal body fallback off for the session.

constexpr float Lethal_Body_Window = 0.5f;

constexpr float Lethal_Body_Death_Wait = 1.f;

struct Lethal_Body_Player
{
	__int32 Base = 100;

	float Body_Time = -1.f;

	__int32 Body_Pending = 0;

	float Expect_Time = -1.f;
};

Lethal_Body_Player Lethal_Body_Players[65];

__int32 Lethal_Body_Confirmed;

__int32 Lethal_Body_Failed;

__int8 Lethal_Body_Off_Logged;

#ifdef LETHAL_BODY_TEST_CLOCK
float Lethal_Body_Test_Time;
#endif

inline float Lethal_Body_Now()
{
#ifdef LETHAL_BODY_TEST_CLOCK
	return Lethal_Body_Test_Time;
#else
	return (float)(GetTickCount64() % 100000000ull) / 1000.f;
#endif
}

inline __int8 Lethal_Body_Disabled()
{
	return Lethal_Body_Failed >= 2 && Lethal_Body_Failed > Lethal_Body_Confirmed;
}

inline void Lethal_Body_Expire()
{
	float Now = Lethal_Body_Now();

	for (__int32 Number = 1; Number != 65; Number += 1)
	{
		Lethal_Body_Player& Player = Lethal_Body_Players[Number];

		if (Player.Expect_Time >= 0.f && (Now - Player.Expect_Time > Lethal_Body_Death_Wait || Now < Player.Expect_Time))
		{
			Player.Expect_Time = -1.f;

			Lethal_Body_Failed += 1;

			Statistics_Log("LETHAL BODY -> #%d survived a body hit of his remaining health or more | checks: killed %d, survived %d%s", Number, Lethal_Body_Confirmed, Lethal_Body_Failed, Lethal_Body_Disabled() ? " | lethal body fallback OFF for this session (the server restores lethal body damage)" : "");
		}
	}
}

inline void Lethal_Body_Reset_Player(__int32 Number)
{
	if (Number > 0 && Number < 65)
	{
		Lethal_Body_Players[Number] = {};
	}
}

inline void Lethal_Body_Reset_All()
{
	for (Lethal_Body_Player& Player : Lethal_Body_Players)
	{
		Player = {};
	}

	Lethal_Body_Confirmed = 0;

	Lethal_Body_Failed = 0;

	Lethal_Body_Off_Logged = 0;
}

inline __int32 Lethal_Body_Pending(const Lethal_Body_Player& Player, float Now)
{
	return Player.Body_Time >= 0.f && Now >= Player.Body_Time && Now - Player.Body_Time <= Lethal_Body_Window ? Player.Body_Pending : 0;
}

// player_hurt: Group is the hitgroup, Damage dmg_health, Health_After the health field

inline void Lethal_Body_On_Hurt(__int32 Number, __int32 Group, __int32 Damage, __int32 Health_After)
{
	if (Number <= 0 || Number >= 65 || Damage <= 0)
	{
		return;
	}

	Lethal_Body_Expire();

	float Now = Lethal_Body_Now();

	Lethal_Body_Player& Player = Lethal_Body_Players[Number];

	__int32 Pending = Lethal_Body_Pending(Player, Now);

	__int32 Before = max(1, Player.Base - Pending);

	if (Group >= 2 && Group <= 7)
	{
		if (Damage >= Before)
		{
			Player.Expect_Time = Now;
		}

		Player.Body_Pending = Pending + Damage;

		Player.Body_Time = Now;
	}
	else if (Group == 1)
	{
		// Head damage stays. The health field already includes the body damage still pending.

		Player.Base = std::clamp(Health_After + Pending, 1, 100);
	}
}

inline void Lethal_Body_On_Death(__int32 Number)
{
	if (Number <= 0 || Number >= 65)
	{
		return;
	}

	Lethal_Body_Player& Player = Lethal_Body_Players[Number];

	if (Player.Expect_Time >= 0.f)
	{
		Lethal_Body_Confirmed += 1;

		if (Lethal_Body_Confirmed <= 3)
		{
			Statistics_Log("LETHAL BODY -> #%d died to a body hit of his remaining health | checks: killed %d, survived %d", Number, Lethal_Body_Confirmed, Lethal_Body_Failed);
		}
	}

	Player = {};
}

// His health for lethal checks. Head-only server: 100 minus the head damage of this life, minus the body damage of the
// last Lethal_Body_Window seconds. Otherwise the player_hurt health as before.

inline __int32 Lethal_Body_Health(__int32 Number)
{
	if (Number <= 0 || Number >= 65)
	{
		return 100;
	}

	if (Headshot_Only_Active() == 1)
	{
		const Lethal_Body_Player& Player = Lethal_Body_Players[Number];

		return max(1, Player.Base - Lethal_Body_Pending(Player, Lethal_Body_Now()));
	}

	return Players_Data[Number].Health <= 0 ? 100 : Players_Data[Number].Health;
}

// Body shots on a head-only server: only lethal ones, with the fallback on and not switched off by the checks

inline __int8 Lethal_Body_Allowed()
{
	Lethal_Body_Expire();

	return Interface_Body_Aim_Lethal.Integer == 1 && Lethal_Body_Disabled() == 0;
}

// The most a body hit can do from Distance: weapon damage after range, times Multiplier (stomach 1.25, chest 1.0),
// before armor. Weapon data as in Autowall_Damage (+0x7E0 damage, +0x7E8 range modifier).

inline float Lethal_Body_Raw_Damage(void* Weapon, float Distance, float Multiplier)
{
	using Get_Weapon_Data_Type = void*(__thiscall*)(void* Weapon);

	unsigned __int32 Weapon_Data = (unsigned __int32)Get_Weapon_Data_Type(604037872)(Weapon);

	if (Weapon_Data == 0)
	{
		return 0.f;
	}

	float Damage = (float)*(__int32*)(Weapon_Data + 0x7E0);

	float Range_Modifier = *(float*)(Weapon_Data + 0x7E8);

	if (Damage <= 0.f || Damage > 500.f || Range_Modifier <= 0.f || Range_Modifier > 1.f)
	{
		return 0.f;
	}

	return Damage * __builtin_powf(Range_Modifier, Distance / 500.f) * Multiplier;
}
