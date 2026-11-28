#pragma once

#include <algorithm>
#include "Defense_History.hpp"

Defense_History Break_Lag_History;

#include <cstdlib>

// Needs Interface_Desync, Interface_Pose_Break, Anti_Aim_Random_Normal and Anti_Aim_Random_U32 declared before it
// (Anti_Bruteforce.hpp in the game, the stubs in tests/pose_break.cpp).

// Pose_Break (with Desync 1). The server's lag compensation (player_lagcompensation.cpp, this engine's version) moves me
// back to a record's origin and angles, and the angles' yaw is my feet yaw then (base_playeranimstate.cpp sets the
// server's abs yaw to m_flCurrentFeetYaw). It does not restore the pose parameters (the README links LagRecord: flags,
// origin, angles, mins / maxs, simulation time). The hitboxes it traces against are built from the record's feet yaw
// plus the pose parameters I have NOW, body_yaw = eyes - feet of my latest packet.
// So if my desync side has changed since the record he shot at, the server's head turns by twice the desync: with
// +-90, 180 degrees around the spine, to the far side of the body (with pitch down the head is bent forward, so it lands
// about 30 units from where it was). His resolver builds the record with a head where the record's own side put it (or
// wherever it guesses): he shoots that spot and the server finds a back, a shoulder, an arm or nothing.
// Only shots at a record (lag compensation intact) are affected. The log put 84 of the 150 head hits there
// (19.4% of those shots, against 5.1% with lag compensation broken).
// What decides it is whether my side changed between his record and his shot reaching the server, which takes his
// round trip plus interpolation: L of my packet groups (4-7 ticks each). There are two ways to change the side:
//   - random each group: changed with probability 1/2 for every L;
//   - alternating each group: always changed for L = 1, never for L = 2, and so on.
// Which one is better depends on the friends' pings, which aren't known here, so mode 3 learns it (Thompson sampling
// on head hits per enemy shot at me with my lag compensation intact, one arm per 10 s block). 0 off, 1 random,
// 2 alternating, 3 learn. With Pose_Break on, the side that Anti_Bruteforce / Anti_Aim_Learn picked is
// mirrored or not by this every group. Pitch is deliberately not changed here.

//
// Twenty-eighth round: mode 1 (random) is the default. Sessions 2026-11-15 23:05 and 23:45, head hits per enemy shot
// at me while I stood still: alternating 15 of 70 (21.4%), random 1 of 50 (2.0%); moving with lag compensation intact
// 7 of 87 and 5 of 48, no difference. Alternating never changes the side over a lag of two groups, and standing
// groups are 4-7 ticks, so two groups is about what a low-ping enemy's shot takes. Mode 3 did not find this: it sat on
// alternating for eight minutes of the 23:45 session, because 17% on that arm still looked better than the 19.4% both
// arms start from.
//
// Twenty-ninth round correction: do not change body_pitch per packet group.  Although this branch does not store pose
// parameters in lag records, the server computes body_pitch directly from every command.  Cycling it produced an
// obvious up/down animation and a timing signal.  The pitch now stays with the base anti-aim state; the default keeps
// Fake_Pitch off and sends a stable 180.  Only the hidden yaw side is randomized per group.

__int8 Pose_Break_Flip;

// 0 random each group, 1 alternating; the arm before the last change and when it changed (for booking a shot on the
// arm I had when he fired)

__int32 Pose_Break_Arm;

__int32 Pose_Break_Previous_Arm;

float Pose_Break_Arm_Time;

float Pose_Break_Next_Draw;

float Pose_Break_Shots[2];

float Pose_Break_Heads[2];

__int8 Pose_Break_Active()
{
	return Interface_Desync.Integer == 1 && Interface_Pose_Break.Integer != 0;
}

__int32 Pose_Break_Arm_At(float Time)
{
	return Time >= Pose_Break_Arm_Time ? Pose_Break_Arm : Pose_Break_Previous_Arm;
}

const char* Pose_Break_Arm_Name(__int32 Arm)
{
	return Arm == 0 ? "random" : "alternating";
}

// An enemy shot at me (Shot 1) or a head hit (Head 1) while my lag compensation was intact, booked on the arm I had
// when he fired

void Pose_Break_Learn(float Time, float Shot, float Head, int Selected_Arm = -1)
{
	if (Pose_Break_Active() == 0 || Interface_Pose_Break.Integer != 3)
	{
		return;
	}

	__int32 Arm = Selected_Arm >= 0 ? Selected_Arm : Pose_Break_Arm_At(Time);
    if (Arm < 0 || Arm >= 2) return;

	Pose_Break_Shots[Arm] += Shot;

	Pose_Break_Heads[Arm] += Head;

	// The friends change servers, pings and settings: old numbers fade

	if (Pose_Break_Shots[0] + Pose_Break_Shots[1] > 300.f)
	{
		for (__int32 Index = 0; Index != 2; Index += 1)
		{
			Pose_Break_Shots[Index] *= 0.5f;

			Pose_Break_Heads[Index] *= 0.5f;
		}
	}
}

// First choked command of a packet group (Copy_Command.hpp): which side this group's desync takes

void Pose_Break_New_Group(float Real_Time)
{
	__int32 Arm = Interface_Pose_Break.Integer == 2 ? 1 : 0;

	if (Interface_Pose_Break.Integer == 3)
	{
		Arm = Pose_Break_Arm;

		if (Real_Time >= Pose_Break_Next_Draw || Pose_Break_Next_Draw - Real_Time > 20.f)
		{
			// Lowest sampled head-hit rate; each arm starts at the log's 19.4% (lag compensation intact) over 10 shots

			float Best_Rate = 1e30f;

			for (__int32 Index = 0; Index != 2; Index += 1)
			{
				float Shots = Pose_Break_Shots[Index] + 10.f;

				float Mean = std::clamp((Pose_Break_Heads[Index] + 1.94f) / Shots, 0.001f, 0.999f);

				float Rate = Mean + __builtin_sqrtf(Mean * (1.f - Mean) / (Shots + 1.f)) * Anti_Aim_Random_Normal();

				if (Rate < Best_Rate)
				{
					Best_Rate = Rate;

					Arm = Index;
				}
			}

			Pose_Break_Next_Draw = Real_Time + 10.f;
		}
	}

	if (Arm != Pose_Break_Arm)
	{
		Pose_Break_Previous_Arm = Pose_Break_Arm;

		Pose_Break_Arm = Arm;

		Pose_Break_Arm_Time = Real_Time;
	}

	if (Arm == 0)
	{
		Pose_Break_Flip = Anti_Aim_Random_U32() & 1;
	}
	else
	{
		Pose_Break_Flip ^= 1;
	}

}

// Preserve the slower anti-aim pitch state. Packet groups must never create a visible up/down rhythm.

__int8 Pose_Break_Pitch_Up(__int8 Pitch_Up)
{
	return Pitch_Up;
}

float Pose_Break_Apply(float Desync)
{
	return Pose_Break_Active() == 1 && Pose_Break_Flip == 1 ? -Desync : Desync;
}

// ---------------------------------------------------------------------------------------------------------------
// Break_Lag_Maximum 0 (forty-second round default): learn per session between 7 and 14. For one build it was 7 and
// 21 (21 breaks from about 310 u/s), but a 21-command group is 22 commands in one packet, all that Send_Move can
// carry (15 new + 7 backup): the 19:26-19:38 sessions rubber-banded and felt laggy (0.21 s standing still on the
// server between packets, and a late or lost packet loses every command). 14 is 15 commands, as in the 39th-41st
// rounds, which ran without complaints.
// The fixed value flipped twice with the opponent. Against BY Insomnia (#2, predicts my packets) breaks of 8+ commands
// were hit 20.7% and intact 13.4%, so 7. Against noctorix (#1, 2026-11-20 18:26-18:43) at 450-940 u/s, where 7 keeps
// lag compensation intact and 14 breaks it, intact took 12 hits in 47 of his shots (25.5%), and broken at 940+ u/s
// 16 in 188 (8.5%).
// Only enemy shots fired while I was at 450-940 u/s are booked (outside that band both arms choke the same). They go
// on the arm I had when he fired. A head hit counts on a headshot-only server, any hit otherwise. Each 10 s block takes
// the arm with the lower sampled rate; both start at 15% over 10 shots. While an arm has fewer than 12 booked shots,
// a third of the blocks go to it, so neither can be left untried as Pose_Break mode 3 was. Old numbers fade
// (halved past 120 shots).
// ---------------------------------------------------------------------------------------------------------------

extern Interface_Structure Interface_Break_Lag_Maximum;

void Statistics_Log(const char* Format, ...);

constexpr __int32 Break_Lag_Arms[2] = { 7, 14 };

__int32 Break_Lag_Arm;

__int32 Break_Lag_Previous_Arm;

float Break_Lag_Arm_Time;

float Break_Lag_Next_Draw;

float Break_Lag_Shots[2];

float Break_Lag_Hits[2];

__int32 Break_Lag_Arm_At(float Time)
{
	return Time >= Break_Lag_Arm_Time ? Break_Lag_Arm : Break_Lag_Previous_Arm;
}

// ---------------------------------------------------------------------------------------------------------------
// Forty-fourth round: per opponent. The right value flipped with the opponent (above), and one pool for the whole
// session learns the mix. Whole log, enemy head hits per shot at me, 450-700 u/s: everyone, intact (short groups)
// 22.8% of 206, broken with 8-14 commands 18.5% of 173; ᴮ³™⁰ (15-16 Nov, the cap was 7, so never broken there)
// intact 31.9% of 91. So each enemy also gets his own two arms, starting from the pooled numbers (10 shots' worth),
// and the arm is drawn for the enemy who shot at me last, while that was under 3 s ago (Anti_Aim_Threat, the same
// threat the anti-aim turns to). Without a recent threat: the pooled arms, as before. A new threat redraws at once.
// Every enemy shot books on the pool and on his own arms, on the arm that was in use when he fired. Forgotten on
// connect (Write_Events.hpp): slot numbers belong to one server.
// ---------------------------------------------------------------------------------------------------------------

float Break_Lag_Enemy_Shots[65][2];

float Break_Lag_Enemy_Hits[65][2];

// At 940+ u/s both legacy arms (7 and 14) break lag compensation. Keep a
// separate contextual bandit whose arms are genuinely different there: 4
// choked commands for the shortest usable desync group, or 14 to break. Kaise
// preferred the short arm in the recorded exchange; other opponents in the
// log preferred broken lag compensation, so this must remain per-opponent.

constexpr __int32 Break_Lag_Fast_Arms[2] = { 4, 14 };

float Break_Lag_Fast_Shots[2];

float Break_Lag_Fast_Hits[2];

float Break_Lag_Fast_Enemy_Shots[65][2];

float Break_Lag_Fast_Enemy_Hits[65][2];

__int32 Break_Lag_Fast_Arm;

__int32 Break_Lag_Fast_Previous_Arm;

float Break_Lag_Fast_Arm_Time;

float Break_Lag_Fast_Next_Draw;

__int32 Break_Lag_Fast_Drawn_For;

__int32 Break_Lag_Threat;

float Break_Lag_Threat_Time;

// The threat the current arm was drawn for (0: the pool)
__int32 Break_Lag_Drawn_For;

void Break_Lag_Forget_Enemy(int Number)
{
    if (Number <= 0 || Number >= 65) return;
    Defense_Reset_Enemy_Row(Break_Lag_Enemy_Shots, Number);
    Defense_Reset_Enemy_Row(Break_Lag_Enemy_Hits, Number);
    Defense_Reset_Enemy_Row(Break_Lag_Fast_Enemy_Shots, Number);
    Defense_Reset_Enemy_Row(Break_Lag_Fast_Enemy_Hits, Number);
    if (Break_Lag_Threat == Number) { Break_Lag_Threat = 0; Break_Lag_Threat_Time = 0.f; }
    if (Break_Lag_Drawn_For == Number) { Break_Lag_Drawn_For = -1; Break_Lag_Next_Draw = 0.f; }
    if (Break_Lag_Fast_Drawn_For == Number) { Break_Lag_Fast_Drawn_For = -1; Break_Lag_Fast_Next_Draw = 0.f; }
}

void Break_Lag_Set_Threat(__int32 Enemy, float Real_Time)
{
	if (Enemy > 0 && Enemy < 65)
	{
		Break_Lag_Threat = Enemy;

		Break_Lag_Threat_Time = Real_Time;
	}
}

void Break_Lag_Forget_Enemies()
{
	Break_Lag_History.Reset();
	__builtin_memset(Break_Lag_Enemy_Shots, 0, sizeof(Break_Lag_Enemy_Shots));

	__builtin_memset(Break_Lag_Enemy_Hits, 0, sizeof(Break_Lag_Enemy_Hits));

	__builtin_memset(Break_Lag_Fast_Enemy_Shots, 0, sizeof(Break_Lag_Fast_Enemy_Shots));

	__builtin_memset(Break_Lag_Fast_Enemy_Hits, 0, sizeof(Break_Lag_Fast_Enemy_Hits));

	__builtin_memset(Break_Lag_Fast_Shots, 0, sizeof(Break_Lag_Fast_Shots));

	__builtin_memset(Break_Lag_Fast_Hits, 0, sizeof(Break_Lag_Fast_Hits));

	Break_Lag_Threat = 0;

	Break_Lag_Drawn_For = 0;

	Break_Lag_Fast_Drawn_For = 0;

	Break_Lag_Fast_Arm = 0;

	Break_Lag_Fast_Previous_Arm = 0;

	Break_Lag_Fast_Arm_Time = 0.f;

	Break_Lag_Fast_Next_Draw = 0.f;
}

__int32 Break_Lag_Recent_Threat(float Real_Time)
{
	float Age = Real_Time - Break_Lag_Threat_Time;

	return Break_Lag_Threat > 0 && Age >= 0.f && Age < 3.f ? Break_Lag_Threat : 0;
}

// The Break_Lag_Maximum to use now (Copy_Command.hpp and Anti_Bruteforce_Update)

__int32 Break_Lag_Fast_Arm_At(float Time)
{
	return Time >= Break_Lag_Fast_Arm_Time ? Break_Lag_Fast_Arm : Break_Lag_Fast_Previous_Arm;
}

__int32 Break_Lag_Fast_Current(float Real_Time)
{
	__int32 Threat = Break_Lag_Recent_Threat(Real_Time);

	if (Real_Time >= Break_Lag_Fast_Next_Draw || Break_Lag_Fast_Next_Draw - Real_Time > 20.f || Threat != Break_Lag_Fast_Drawn_For)
	{
		Break_Lag_Fast_Drawn_For = Threat;

		float* Shots = Threat != 0 ? Break_Lag_Fast_Enemy_Shots[Threat] : Break_Lag_Fast_Shots;

		float* Hits = Threat != 0 ? Break_Lag_Fast_Enemy_Hits[Threat] : Break_Lag_Fast_Hits;

		float Tried = Threat != 0 ? 8.f : 12.f;

		__int32 Arm = Break_Lag_Fast_Arm;

		__int32 Untried = Shots[0] < Tried ? 0 : (Shots[1] < Tried ? 1 : -1);

		if (Untried != -1 && Anti_Aim_Random_U32() % 3 == 0)
		{
			Arm = Untried;
		}
		else
		{
			float Best_Rate = 1e30f;

			for (__int32 Index = 0; Index != 2; Index += 1)
			{
				float Pool_Prior = std::clamp((Break_Lag_Fast_Hits[Index] + 2.f) / (Break_Lag_Fast_Shots[Index] + 10.f), 0.001f, 0.999f);

				float Prior = Threat != 0 ? Pool_Prior : 0.2f;

				float Total = Shots[Index] + 10.f;

				float Mean = std::clamp((Hits[Index] + Prior * 10.f) / Total, 0.001f, 0.999f);

				float Rate = Mean + __builtin_sqrtf(Mean * (1.f - Mean) / (Total + 1.f)) * Anti_Aim_Random_Normal();

				if (Rate < Best_Rate)
				{
					Best_Rate = Rate;

					Arm = Index;
				}
			}
		}

		if (Arm != Break_Lag_Fast_Arm)
		{
			Break_Lag_Fast_Previous_Arm = Break_Lag_Fast_Arm;

			Break_Lag_Fast_Arm = Arm;

			Break_Lag_Fast_Arm_Time = Real_Time;
		}

		Break_Lag_Fast_Next_Draw = Real_Time + 10.f;
	}

	return Break_Lag_Fast_Arms[Break_Lag_Fast_Arm];
}

__int32 Break_Lag_Current(float Real_Time, float Speed = 0.f)
{
	if (Interface_Break_Lag_Maximum.Integer != 0)
	{
		return Interface_Break_Lag_Maximum.Integer;
	}

	if (Speed >= 940.f)
	{
		return Break_Lag_Fast_Current(Real_Time);
	}

	__int32 Threat = Break_Lag_Recent_Threat(Real_Time);

	if (Real_Time >= Break_Lag_Next_Draw || Break_Lag_Next_Draw - Real_Time > 20.f || Threat != Break_Lag_Drawn_For)
	{
		Break_Lag_Drawn_For = Threat;

		__int32 Arm = Break_Lag_Arm;

		// The threat's own arms (8 shots each to count as tried) or the pool's (12)

		float* Arm_Shots = Threat != 0 ? Break_Lag_Enemy_Shots[Threat] : Break_Lag_Shots;

		float* Arm_Hits = Threat != 0 ? Break_Lag_Enemy_Hits[Threat] : Break_Lag_Hits;

		float Tried = Threat != 0 ? 8.f : 12.f;

		__int32 Untried = Arm_Shots[0] < Tried ? 0 : (Arm_Shots[1] < Tried ? 1 : -1);

		if (Untried != -1 && Anti_Aim_Random_U32() % 3 == 0)
		{
			Arm = Untried;
		}
		else
		{
			float Best_Rate = 1e30f;

			for (__int32 Index = 0; Index != 2; Index += 1)
			{
				// Prior: the pool's rate on this arm over 10 shots (the pool itself: 15% over 10)

				float Prior = Threat != 0 ? std::clamp((Break_Lag_Hits[Index] + 1.5f) / (Break_Lag_Shots[Index] + 10.f), 0.001f, 0.999f) : 0.15f;

				float Shots = Arm_Shots[Index] + 10.f;

				float Mean = std::clamp((Arm_Hits[Index] + Prior * 10.f) / Shots, 0.001f, 0.999f);

				float Rate = Mean + __builtin_sqrtf(Mean * (1.f - Mean) / (Shots + 1.f)) * Anti_Aim_Random_Normal();

				if (Rate < Best_Rate)
				{
					Best_Rate = Rate;

					Arm = Index;
				}
			}
		}

		if (Arm != Break_Lag_Arm)
		{
			Break_Lag_Previous_Arm = Break_Lag_Arm;

			Break_Lag_Arm = Arm;

			Break_Lag_Arm_Time = Real_Time;
		}

		Break_Lag_Next_Draw = Real_Time + 10.f;
	}

	return Break_Lag_Arms[Break_Lag_Arm];
}

// An enemy shot at me (Shot 1) or a hit (Hit 1), Time = when he fired (my Real_Time), Speed = my speed then

void Break_Lag_Learn(float Time, float Speed, float Shot, float Hit, int Selected_Arm = -1)
{
	if (Interface_Break_Lag_Maximum.Integer != 0 || Speed < 450.f || Speed >= 940.f)
	{
		return;
	}

	__int32 Arm = Selected_Arm >= 0 ? Selected_Arm : Break_Lag_Arm_At(Time);

	Break_Lag_Shots[Arm] += Shot;

	Break_Lag_Hits[Arm] += Hit;

	if (Break_Lag_Shots[0] + Break_Lag_Shots[1] > 120.f)
	{
		for (__int32 Index = 0; Index != 2; Index += 1)
		{
			Break_Lag_Shots[Index] *= 0.5f;

			Break_Lag_Hits[Index] *= 0.5f;
		}
	}

	// Every 10 booked shots: what it has learned

	static __int32 Booked;

	Booked += Shot > 0.f;

	if (Shot > 0.f && Booked % 10 == 0)
	{
		Statistics_Log("BREAK LAG -> at 450-940 u/s: up to 7 hit %.0f of %.0f, up to 14 hit %.0f of %.0f; using %d", Break_Lag_Hits[0], Break_Lag_Shots[0], Break_Lag_Hits[1], Break_Lag_Shots[1], Break_Lag_Arms[Break_Lag_Arm]);
	}
}

// An enemy's shot (Shot 1) or hit (Hit 1) at me: on the pool (Break_Lag_Learn) and on his own arms

void Break_Lag_Learn_Enemy(__int32 Enemy, float Time, float Speed, float Shot, float Hit, int Slow_Arm = -1, int Fast_Arm = -1)
{
	if (Interface_Break_Lag_Maximum.Integer == 0 && Speed >= 940.f && Enemy > 0 && Enemy < 65)
	{
		__int32 Arm = Fast_Arm >= 0 ? Fast_Arm : Break_Lag_Fast_Arm_At(Time);

		Break_Lag_Fast_Shots[Arm] += Shot;

		Break_Lag_Fast_Hits[Arm] += Hit;

		Break_Lag_Fast_Enemy_Shots[Enemy][Arm] += Shot;

		Break_Lag_Fast_Enemy_Hits[Enemy][Arm] += Hit;

		if (Break_Lag_Fast_Shots[0] + Break_Lag_Fast_Shots[1] > 120.f)
		{
			for (__int32 Index = 0; Index != 2; Index += 1)
			{
				Break_Lag_Fast_Shots[Index] *= 0.5f;

				Break_Lag_Fast_Hits[Index] *= 0.5f;
			}
		}

		if (Break_Lag_Fast_Enemy_Shots[Enemy][0] + Break_Lag_Fast_Enemy_Shots[Enemy][1] > 80.f)
		{
			for (__int32 Index = 0; Index != 2; Index += 1)
			{
				Break_Lag_Fast_Enemy_Shots[Enemy][Index] *= 0.5f;

				Break_Lag_Fast_Enemy_Hits[Enemy][Index] *= 0.5f;
			}
		}

		static float Fast_Booked[65];

		Fast_Booked[Enemy] += Shot;

		if (Shot > 0.f && (__int32)Fast_Booked[Enemy] % 10 == 0)
		{
			Statistics_Log("BREAK LAG FAST -> against #%d at 940+ u/s: cap 4 hit %.0f of %.0f, cap 14 hit %.0f of %.0f; using %d%s", Enemy, Break_Lag_Fast_Enemy_Hits[Enemy][0], Break_Lag_Fast_Enemy_Shots[Enemy][0], Break_Lag_Fast_Enemy_Hits[Enemy][1], Break_Lag_Fast_Enemy_Shots[Enemy][1], Break_Lag_Fast_Arms[Break_Lag_Fast_Arm], Break_Lag_Fast_Drawn_For == Enemy ? " (drawn for him)" : "");
		}

		return;
	}

	Break_Lag_Learn(Time, Speed, Shot, Hit, Slow_Arm);

	if (Interface_Break_Lag_Maximum.Integer != 0 || Speed < 450.f || Speed >= 940.f || Enemy <= 0 || Enemy >= 65)
	{
		return;
	}

	__int32 Arm = Slow_Arm >= 0 ? Slow_Arm : Break_Lag_Arm_At(Time);

	Break_Lag_Enemy_Shots[Enemy][Arm] += Shot;

	Break_Lag_Enemy_Hits[Enemy][Arm] += Hit;

	if (Break_Lag_Enemy_Shots[Enemy][0] + Break_Lag_Enemy_Shots[Enemy][1] > 80.f)
	{
		for (__int32 Index = 0; Index != 2; Index += 1)
		{
			Break_Lag_Enemy_Shots[Enemy][Index] *= 0.5f;

			Break_Lag_Enemy_Hits[Enemy][Index] *= 0.5f;
		}
	}

	static float Booked[65];

	Booked[Enemy] += Shot;

	if (Shot > 0.f && (__int32)Booked[Enemy] % 10 == 0)
	{
		Statistics_Log("BREAK LAG -> against #%d at 450-940 u/s: up to 7 hit %.0f of %.0f, up to 14 hit %.0f of %.0f; using %d%s", Enemy, Break_Lag_Enemy_Hits[Enemy][0], Break_Lag_Enemy_Shots[Enemy][0], Break_Lag_Enemy_Hits[Enemy][1], Break_Lag_Enemy_Shots[Enemy][1], Break_Lag_Arms[Break_Lag_Arm], Break_Lag_Drawn_For == Enemy ? " (drawn for him)" : "");
	}
}
