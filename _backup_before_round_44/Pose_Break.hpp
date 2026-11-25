#pragma once

#include <algorithm>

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

void Pose_Break_Learn(float Time, float Shot, float Head)
{
	if (Pose_Break_Active() == 0 || Interface_Pose_Break.Integer != 3)
	{
		return;
	}

	__int32 Arm = Pose_Break_Arm_At(Time);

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

// The Break_Lag_Maximum to use now (Copy_Command.hpp and Anti_Bruteforce_Update)

__int32 Break_Lag_Current(float Real_Time)
{
	if (Interface_Break_Lag_Maximum.Integer != 0)
	{
		return Interface_Break_Lag_Maximum.Integer;
	}

	if (Real_Time >= Break_Lag_Next_Draw || Break_Lag_Next_Draw - Real_Time > 20.f)
	{
		__int32 Arm = Break_Lag_Arm;

		__int32 Untried = Break_Lag_Shots[0] < 12.f ? 0 : (Break_Lag_Shots[1] < 12.f ? 1 : -1);

		if (Untried != -1 && Anti_Aim_Random_U32() % 3 == 0)
		{
			Arm = Untried;
		}
		else
		{
			float Best_Rate = 1e30f;

			for (__int32 Index = 0; Index != 2; Index += 1)
			{
				float Shots = Break_Lag_Shots[Index] + 10.f;

				float Mean = std::clamp((Break_Lag_Hits[Index] + 1.5f) / Shots, 0.001f, 0.999f);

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

void Break_Lag_Learn(float Time, float Speed, float Shot, float Hit)
{
	if (Interface_Break_Lag_Maximum.Integer != 0 || Speed < 450.f || Speed >= 940.f)
	{
		return;
	}

	__int32 Arm = Break_Lag_Arm_At(Time);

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
