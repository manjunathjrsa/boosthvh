#pragma once

#include <algorithm>
#include <cmath>
#include "Combat_Angles.hpp"

// Pure policy/math used by the BOOST-only combat paths.  Keeping these rules
// independent from engine addresses makes them testable without loading the game.
namespace Boost_Combat_Policy
{
	// r10.3 (Pitch_Wall_Feedback): Wall_Counts lets a record shot through a wall count like one in the open. The bullet
	// keeps its line through a wall, so a head-aimed chest hit says the same. Kaise (28 Nov, r6): 12 head-aimed hits
	// through a wall on records at 179.91 (he stood: moved 9 units), all chest, all ignored; he never got a PITCH ARM.
	inline bool Pitch_Feedback_Relevant(bool Extrapolated, bool Wall, int Hitgroup, bool Wall_Counts = false)
	{
		return Hitgroup == 1 || (!Extrapolated && (!Wall || Wall_Counts) && (Hitgroup == 2 || Hitgroup == 3));
	}

	// r10 (Pitch_Close_Pass): PREDICT CHECK knows where an extrapolated bullet passed his real spot. Passing within 8
	// units of the vertical line through his feet, at the height it was aimed at (-4 to +8), the position was right, so a
	// chest/stomach hit says his head is not where the pitch put it. wd40 and Kaise, both 179.91: 0 head and 18 chest/arm
	// hits on such passes (15 misses), while their records were also all chest at 90.
	inline bool Close_Pass_Geometry(float Bullet_Miss, float Bullet_Height, float Aimed_Height)
	{
		const float Offset = Bullet_Height - Aimed_Height;
		return Bullet_Miss >= 0.f && Bullet_Miss <= 8.f && Offset >= -4.f && Offset <= 8.f;
	}

	inline bool Close_Pass_Pitch_Evidence(float Bullet_Miss, float Bullet_Height, float Aimed_Height, bool Wall, int Hitgroup)
	{
		return !Wall && (Hitgroup == 2 || Hitgroup == 3) && Close_Pass_Geometry(Bullet_Miss, Bullet_Height, Aimed_Height);
	}

	// r10 (Takeoff_Guard): a jump from the ground while an enemy sees me. In the air under 290 u/s lag compensation
	// can't break (22 commands at most, 64 units), and enemies hit my head on 43.9% of those shots (61 of 139; 0-99
	// u/s: 29 of 43). Mode 1 holds the jump only under 100 u/s, mode 2 under 290. A bhop chain lands at 290 or more
	// and is never held.
	inline bool Takeoff_Guard_Blocks(int Mode, bool On_Ground, float Speed, bool Enemy_Sees_Me)
	{
		if (Mode <= 0 || !On_Ground || !Enemy_Sees_Me) return false;
		return Speed < (Mode == 1 ? 100.f : 290.f);
	}

	// Air strafing adds at most 60a - a^2 to speed^2 per command, a = min(air accelerate * wish speed * interval, 30)
	// (CGameMovement::AirAccelerate, 30 is the air wish speed cap). Ticks from Speed to Target at that best rate.
	inline int Takeoff_Minimum_Ticks(float Speed, float Target, float Air_Accelerate, float Wish_Speed, float Interval)
	{
		// Bit tests: /fp:fast may fold NaN comparisons, and ceil of a non-finite value converted to int is undefined
		if (!Combat_Angle_Finite(Speed) || !Combat_Angle_Finite(Target) || !Combat_Angle_Finite(Air_Accelerate)
			|| !Combat_Angle_Finite(Wish_Speed) || !Combat_Angle_Finite(Interval)) return -1;
		const float Add = (std::min)((std::max)(Air_Accelerate * Wish_Speed * Interval, 0.f), 30.f);
		const float Gain = 60.f * Add - Add * Add;
		if (Speed >= Target) return 0;
		if (!(Gain > 0.f)) return -1;
		return (int)std::ceil((Target * Target - Speed * Speed) / Gain);
	}

	inline bool Record_Layout_Compatible(unsigned int Stored, unsigned int Current, int Candidate, int Count)
	{
		return Stored == Current && Candidate >= 0 && Candidate < Count;
	}

	inline __int32 Resolver_Context(__int32 Choked)
	{
		if (Choked <= 2) return 0;
		if (Choked <= 9) return 1;
		return 2;
	}

	// Twenty-seventh round: the same enemy plays two anti-aims, told apart by the pitch he sends: the fake pitch
	// (networked 179.91 / 180.09) and a plain one (88.99). Log 23:05 (BY Insomnia, records, head hits per registered
	// shot): fake pitch 90: 16 of 31, every other angle 4 of 32; plain pitch 90: 3 of 15, -90: 3 of 15, 0: 2 of 12.
	// One table for both spent the fake-pitch shots on what the plain-pitch misses said. Contexts 3-5 are the choke
	// contexts with the fake pitch.

	// Choke (3) x pitch kind (3) x movement state (standing / moving / air).
	constexpr __int32 Resolver_Contexts = 27;

	inline bool Resolver_Fake_Pitch(float Network_Pitch)
	{
		return Network_Pitch > 135.f && Network_Pitch < 225.f;
	}

	inline __int32 Resolver_Context(__int32 Choked, float Network_Pitch)
	{
		float Pitch = std::remainder(Network_Pitch, 360.f);
		int Kind = std::fabs(Pitch) > 135.f ? 1 : Pitch < -45.f ? 2 : 0;
		return Resolver_Context(Choked) + Kind * 3;
	}

	inline __int32 Resolver_Context(__int32 Choked, float Network_Pitch, __int32 Movement)
	{
		return Resolver_Context(Choked, Network_Pitch) + (std::clamp)(Movement, 0, 2) * 9;
	}

	// Keep multipoints near the box centre when the record is old, the packet carried a large move, or velocity is
	// changing. Stable records retain the configured scale and can use the outer points.
	inline float Adaptive_Point_Scale(float Configured, float Update_Distance, __int32 Choked, float Velocity_Similarity, __int32 Record_Age)
	{
		float Confidence = 1.f;
		Confidence -= (std::clamp)(Update_Distance / 64.f, 0.f, 1.f) * 0.25f;
		Confidence -= (std::clamp)(Choked / 21.f, 0.f, 1.f) * 0.10f;
		Confidence -= (std::clamp)((1.f - Velocity_Similarity) * 0.25f, 0.f, 0.25f);
		Confidence -= (std::clamp)(Record_Age * 0.10f, 0.f, 0.20f);
		return (std::clamp)(Configured * (std::clamp)(Confidence, 0.45f, 1.f), 0.f, 1.f);
	}

	// A cheap prior used only to order targets before the expensive bone, wall and record scans. The actual shot still
	// has to pass those scans. Learned damage beats raw distance, while a likely kill gets a strong bonus.
    inline float Target_Value(float Head_Shots, float Head_Damage, float Body_Shots, float Body_Damage, __int32 Health, float Distance, bool Head_Only = false)
	{
		float Head = (Head_Damage + 40.f) / (Head_Shots + 2.f);
		float Body = (Body_Damage + 30.f) / (Body_Shots + 2.f);
		float Damage = Head_Only ? Head : (std::max)(Head, Body);
		float Kill = Damage >= (Health > 0 ? Health : 100) ? 75.f : 0.f;
		return Damage + Kill - (std::max)(Distance, 0.f) / 5000.f;
	}

	enum Miss_Reason
	{
		Miss_Unknown,
		Miss_Prediction,
		Miss_Record_Timing,
		Miss_Penetration,
		Miss_Resolver
	};

	// Stale_Units_Per_Tick: how far his last update moved him per tick (Target_Update_Distance / (choke + 1)); below 0
	// unknown. A stale record (no new update since) only goes out of date if he moves meanwhile. Under 0.25 units a
	// tick (25 u/s) he stays within about 5 units over a 21-command choke, inside the head box, so a miss there is not
	// a timing miss and the resolver must learn from it. 23 Nov 21:33: stale records hit the head 8 of 42, fresh ones
	// 6 of 26; every stale miss was booked as timing and kept from the resolver, while stale hits were learned.
	inline Miss_Reason Classify_Miss(__int8 Extrapolated, __int8 Stale, __int32 Record_Age, __int8 Wall, __int8 Record_Path, __int32 Safe_Covered, __int32 Safe_Total, float Stale_Units_Per_Tick = -1.f)
	{
		if (Extrapolated == 1) return Miss_Prediction;
		__int8 Stale_Moving = Stale == 1 && (Stale_Units_Per_Tick < 0.f || Stale_Units_Per_Tick > 0.25f);
		if (Stale_Moving == 1 || Record_Age > 0) return Miss_Record_Timing;
		if (Wall == 1) return Miss_Penetration;
		if (Record_Path == 1 && Safe_Total > 0 && Safe_Covered < Safe_Total) return Miss_Resolver;
		return Miss_Unknown;
	}

	inline bool Resolver_Feedback_Relevant(bool Body_Aim, bool Head_Hit, Miss_Reason Reason,
		bool Record_Path, int Safe_Covered, int Safe_Total)
	{
		if (Body_Aim) return false;
		if (Head_Hit) return true;
		// Every tested yaw covered this point. A miss provides no evidence for choosing between those yaws.
		if (Record_Path && Safe_Total > 0 && Safe_Covered >= Safe_Total) return false;
		return Reason == Miss_Resolver || Reason == Miss_Unknown;
	}

	// r7 (Resolver_Extrapolated): an extrapolated head-aimed shot says something about his angle only when it hit him.
	// A head hit confirms the angle; a body hit means the bullet reached him but his head wasn't where the angle put
	// it. A plain miss can be a path error, so it stays out, as before.
	inline bool Resolver_Extrapolated_Relevant(bool Body_Aim, bool Damaged)
	{
		return !Body_Aim && Damaged;
	}

	// r12.5 (Resolver_Angle_Prior): the head-hit chance an angle starts with before he was shot at it. Record shots,
	// r7-r12.4 logs, by resolver angle: 0: 21.4% (514), 45: 20.7% (416), -45: 26.1% (23), 90: 14.7% (525), -90: 14.4%
	// (514), 135: 11.6% (584), -135: 7.1% (14). A flat 50% made every untried angle look better than a tried one, so after
	// one miss all of them were tried in list order (0, 90, 45, ...) before the evidence counted. 0.5 is the old prior.
	inline float Resolver_Angle_Prior(float Angle)
	{
		const float Size = std::fabs(std::remainder(Angle, 360.f));

		if (Size <= 22.5f) return 0.214f;
		if (Size <= 67.5f) return 0.207f;
		if (Size <= 112.5f) return 0.145f;
		return 0.116f;
	}

	inline float Resolver_Score(float Global_Shots, float Global_Hits, float Context_Shots, float Context_Hits, float Context_Total, float Prior = 0.5f)
	{
		// The global result is a four-shot empirical Bayes prior for this choke
		// context.  The smaller exploration term still samples unknown angles but
		// stops repeatedly spending shots on a clearly losing one.
		float Global_Mean = (Global_Hits + 2.f * Prior) / (Global_Shots + 2.f);
		float Mean = (Context_Hits + Global_Mean * 4.f) / (Context_Shots + 4.f);
		float Explore = 0.16f * std::sqrt(std::log(Context_Total + 2.f) / (Context_Shots + 1.f));
		return Mean + Explore;
	}

	// Break_Maximum (Break_Lag_Maximum, twenty-seventh round): the longest group that is still worth choking to get
	// past 64 units. Between two packets the server keeps me on one spot, and with lag compensation broken that spot
	// is all an enemy needs: no record, no resolver for an old pose, and Pose_Break does nothing (it only spoils
	// shots at records). The longer the group, the longer the spot stands. Head hits per enemy shot at me, lag
	// compensation broken, by commands choked (whole log / 23:05 session):
	//   4-5: 27 of 798 (3.4%) / 3 of 83      6-7: 18 of 393 (4.6%) / 4 of 87
	//   8-9: 20 of 182 (11.0%) / 9 of 52     10+: 23 of 163 (14.1%) / 6 of 32
	// against 8 of 95 (8.4%) in the air with lag compensation intact since Pose_Break. So a break that needs more than
	// 7 commands (under about 940 u/s at 100 tick) is not tried: short groups, lag compensation intact.
	inline __int32 Choke_Target(float Speed, float Interval, __int32 Configured, __int32 Jitter = 0, __int32 Break_Maximum = 7)
	{
		Configured = (std::clamp)(Configured, 1, 21);
		Jitter = (std::clamp)(Jitter, 0, 3);
		Break_Maximum = (std::clamp)(Break_Maximum, 1, 21);
		if (Interval <= 0.f || Interval > 0.1f) return (std::min)(Configured, 4);

		// Twenty-third round: the desync needs 3 choked commands to change sides on
		// the server (Desync_Choked_Offset, tests/anti_aim_desync.cpp), so no group
		// is shorter than 4.  Standing there is no old position to leave behind (it
		// is the same spot), and the log had standing with 3 choked at 8 head hits
		// in 33 enemy shots (24%) against 7 in 103 (7%) with 4 or more.
		// Jitter (0-3, drawn per packet group by the caller) varies the length, so
		// a fakelag predictor can't time my packets from a fixed cycle: the short
		// window is 4-7 commands, and the cap leaves room for a late send after the
		// 64-unit break (the caller holds the send 0-2 commands past it).
		if (Speed < 80.f) return (std::min)(Configured, 4 + Jitter);

		// Send as soon as the projected displacement clears lag compensation.
		// If the configured window cannot reach 66 units, a long stationary-looking
		// choke only leaves an easy old position, so use a short 4-7 command window.
		__int32 Needed = (__int32)std::ceil(66.f / (Speed * Interval));
		if (Needed > Configured || Needed > Break_Maximum)
			return (std::min)(Configured, (std::min)(Break_Maximum, 4 + Jitter));
		return (std::clamp)(Needed + Jitter, (std::min)(Configured, 4), Configured);
	}

	inline float Defense_Hold(float Latency, float Interval, __int32 Choke)
	{
		// A state must survive the delayed feedback window or a hit gets attributed
		// to a different state.  The caller adds a small random multiplier.
		return (std::clamp)(2.f * (std::max)(Latency, 0.f) + (Choke + 1) * Interval + 0.10f, 0.45f, 1.15f);
	}

	inline float Record_Score(float Preference, __int32 Covered, __int32 Total, __int32 Age, __int8 Fired)
	{
		float Coverage = Total > 0 ? (float)Covered / Total : 0.f;
		// The latest session: newest records hit 33%; older and on-shot records 0%.
		// Safety remains useful within the same update, but cannot outweigh being a
		// full network update older at 180+ ms latency.
		return Preference + Coverage * 5.f - Age * 8.f + (Fired == 1 ? 0.5f : 0.f);
	}

	inline float Velocity_Similarity(float* Previous, float* Current)
	{
		float Previous_Length = std::hypot(Previous[0], Previous[1]);
		float Current_Length = std::hypot(Current[0], Current[1]);
		if (Previous_Length < 20.f || Current_Length < 20.f) return 1.f;
		return (std::clamp)((Previous[0] * Current[0] + Previous[1] * Current[1]) / (Previous_Length * Current_Length), -1.f, 1.f);
	}

	inline bool Extrapolation_Reliable(float Similarity, __int32 Samples)
	{
		return Samples < 2 || Similarity >= 0.70f;
	}

	inline float Extrapolation_Lead(float Age, float Latency, float Hidden_Delay, float Interval)
	{
		// The server advances movement every command even while packets are choked;
		// rounding down to whole choke cycles under-led by almost a full cycle.
		// Twenty-third round: superseded by Packet_Phase (the server runs choked commands only when his packet
		// arrives, so he moves in jumps); kept for the old test and as the logged upper bound.
		return (std::clamp)(Age + Latency + Hidden_Delay * Interval, 0.f, 0.35f);
	}

	// ---------------------------------------------------------------------------------------------------------------
	// Twenty-third round: resolver and prediction
	// ---------------------------------------------------------------------------------------------------------------

	// The posterior head-hit rate of one resolver angle (Resolver_Score without the exploration term): what the safe
	// point weighting uses as the belief that this angle is his real one.

	inline float Resolver_Mean(float Global_Shots, float Global_Hits, float Context_Shots, float Context_Hits, float Prior = 0.5f)
	{
		float Global_Mean = (Global_Hits + 2.f * Prior) / (Global_Shots + 2.f);

		return (Context_Hits + Global_Mean * 4.f) / (Context_Shots + 4.f);
	}

	// Record_Score with the safe point coverage as an expected head-hit share (0..1): each resolver angle that reaches the
	// head counts with its belief weight and with how much of a small error around the point still stays in its head box.
	// Log 23:01-23:51 (records, head-aim): the coverage count alone did not separate (newest record: 1 of 5 angles 21%,
	// 4 of 5 33%), while edge points sit about one unit from the box border (Hitscan_Point_Scale 0.7). The preference of
	// the main point is now a tie breaker; the age penalty still makes the newest update win, as before.

	inline float Record_Score_Weighted(float Preference, float Expected_Head, __int32 Age, __int8 Fired)
	{
		return Preference * 0.25f + Expected_Head * 5.f - Age * 8.f + (Fired == 1 ? 0.5f : 0.f);
	}

	// Only un-choked shot records carry the shooter's un-desynced firing eye angles;
	// Hide_Shot chokes the shot and follows it with an AA command in the same tick.
	inline bool On_Shot_Record_Eligible(bool Enabled, __int8 Shot, __int32 Choked)
	{
		return Enabled && Shot != 0 && Choked == 0;
	}

	// Forty-fourth round: how much the safe-point coverage counts in Record_Score_Weighted, by the pitch his bones are
	// set up with. Head-aimed record shots, registered, whole log: looking down (60+), head hits by the share of
	// resolver angles the point covers were flat, 1/5 15.4% (149), 2/5 15.2% (336), 3/5 15.5% (181), and at 4/5 only
	// 2 of 59 (3.4%): bent forward, the head swings around his yaw, and the spot common to most angles is low at the
	// back of the head, where bullets end in the chest. Level (-20..20): 3/5 28.6%, 4/5 41.8%. So the coverage counts
	// fully for a level head and not at all for one looking down; the hitbox order (Aim_Height first) decides there.

	inline float Coverage_Weight(float Pitch)
	{
		if (Pitch >= 60.f)
		{
			return 0.f;
		}

		if (Pitch <= 20.f)
		{
			return 1.f;
		}

		return (60.f - Pitch) / 40.f;
	}

	// Server feet yaw convergence (base_playeranimstate.cpp ConvergeAngles, mp_feetyawrate 720, 45 degree fade, 90 cap),
	// one call per user command. Same rule as Desync_Choked_Offset in Anti_Bruteforce.hpp and tests/anti_aim_desync.cpp.

	inline float Converge_Desync(float Desync, float Interval)
	{
		float Absolute = std::fabs(Desync);

		if (Absolute > 90.f)
		{
			Absolute = 90.f;
		}

		float Scale = Absolute <= 45.f ? (std::clamp)(Absolute / 45.f, 0.01f, 1.f) : 1.f;

		float Move = 720.f * Interval * Scale;

		return Absolute <= Move ? 0.f : Absolute - Move;
	}

	// Resolver_No_Choke: how many commands in a row, all sent (nothing choked), it takes the server's feet to come from
	// the largest desync (90) to within Residual degrees of his eyes. The old fixed 8 left about 33 degrees at 100 tick:
	// 7 steps of 7.2 down to 45, then only 16% of the rest per command.

	inline __int32 No_Choke_Commands_Needed(float Interval, float Residual = 15.f)
	{
		float Desync = 90.f;

		__int32 Commands = 0;

		while (Desync > Residual && Commands < 64)
		{
			Desync = Converge_Desync(Desync, Interval);

			Commands += 1;
		}

		return Commands;
	}

	inline float Normal_Cdf(float X)
	{
		return 0.5f * std::erfc(-X * 0.70710678f);
	}

	// When the server will next move him. The server runs a player's choked commands only when the packet that carries
	// them arrives, all in that frame; between his packets he stands still there. With his lag compensation broken my
	// shot meets him where his last packet before it left him, so the right lead is a whole number of his cycles, not
	// a continuous time: the continuous lead of the BOOST code was right only near whole cycles (log: reed at choke 20-22,
	// leads 1.5 cycles hit the head 0 of 37 times).
	//
	//   Elapsed      from his last update reaching the server until my shot runs there (age here + my round trip +
	//                my hidden ticks)
	//   Age          how long ago that update arrived here; his next one has not arrived yet, so it reached the server
	//                later than about Age (soft, with Sigma_Net)
	//   Cycle        his measured packet interval, Sigma_Cycle how much it varies per cycle, Sigma_Net arrival jitter
	//
	// Returns the most likely number of his packets that arrive before my shot, and its probability.

	struct Packet_Phase_Result
	{
		__int32 Cycles;

		float Confidence;

		__int32 Runner_Up_Cycles;

		float Runner_Up_Confidence;
	};

	constexpr __int32 Packet_Phase_Maximum_Cycles = 8;

	inline Packet_Phase_Result Packet_Phase(float Elapsed, float Age, float Cycle, float Sigma_Cycle, float Sigma_Net)
	{
		Packet_Phase_Result Result = { 0, 0.f, 0, 0.f };

		if (Cycle <= 0.f || Elapsed < 0.f)
		{
			return Result;
		}

		Sigma_Cycle = (std::max)(Sigma_Cycle, 0.0005f);

		Sigma_Net = (std::max)(Sigma_Net, 0.0005f);

		float Mass[Packet_Phase_Maximum_Cycles + 1] = {};

		float Total = 0.f;

		// The arrival of his next packet, over its distribution (later cycles add their own variation below)

		constexpr __int32 Steps = 81;

		float First_Sigma = std::sqrt(Sigma_Cycle * Sigma_Cycle + Sigma_Net * Sigma_Net);

		for (__int32 Step = 0; Step != Steps; Step += 1)
		{
			float Z = -4.f + 8.f * Step / (Steps - 1);

			float First = Cycle + Z * First_Sigma;

			if (First <= 0.f)
			{
				continue;
			}

			float Weight = std::exp(-0.5f * Z * Z) * Normal_Cdf((First - Age) / Sigma_Net);

			if (Weight <= 1e-12f)
			{
				continue;
			}

			Total += Weight;

			if (Elapsed < First)
			{
				Mass[0] += Weight;

				continue;
			}

			// At least one arrived: P(N >= Count) for the later ones

			float Previous_At_Least = 1.f;

			for (__int32 Count = 1; Count != Packet_Phase_Maximum_Cycles + 1; Count += 1)
			{
				float At_Least = 0.f;

				if (Count == Packet_Phase_Maximum_Cycles)
				{
					At_Least = 0.f;
				}
				else
				{
					float Later = (float)Count;

					At_Least = Normal_Cdf((Elapsed - First - Later * Cycle) / (Sigma_Cycle * std::sqrt(Later)));
				}

				Mass[Count] += Weight * (Previous_At_Least - At_Least);

				Previous_At_Least = At_Least;
			}
		}

		// He is far past his rhythm (the next update is overdue by many deviations): nothing to say

		if (Total <= 1e-9f)
		{
			return Result;
		}

		for (__int32 Count = 0; Count != Packet_Phase_Maximum_Cycles + 1; Count += 1)
		{
			if (Mass[Count] > Mass[Result.Cycles])
			{
				Result.Cycles = Count;
			}
		}

		Result.Confidence = Mass[Result.Cycles] / Total;

		for (__int32 Count = 0; Count != Packet_Phase_Maximum_Cycles + 1; Count += 1)
		{
			if (Count != Result.Cycles && Mass[Count] / Total > Result.Runner_Up_Confidence)
			{
				Result.Runner_Up_Cycles = Count;
				Result.Runner_Up_Confidence = Mass[Count] / Total;
			}
		}

		return Result;
	}

	inline float Temporal_Safe_Confidence(const Packet_Phase_Result& Phase, float Speed, float Cycle, float Hitbox_Radius)
	{
		float Separation = std::fabs((float)(Phase.Cycles - Phase.Runner_Up_Cycles)) * (std::max)(Speed, 0.f) * (std::max)(Cycle, 0.f);
		return Separation <= Hitbox_Radius ? (std::min)(1.f, Phase.Confidence + Phase.Runner_Up_Confidence) : Phase.Confidence;
	}

	// Fire now, or wait: a whole cycle of phases passes while his next update is on its way, so if a clearly more certain
	// moment comes within the next ticks (before that update is due here), wait for it. A shot fired where the outcome is
	// a coin flip between two of his positions 64+ units apart is a shot thrown away.

	inline bool Packet_Phase_Fire_Now(float Elapsed, float Age, float Cycle, float Sigma_Cycle, float Sigma_Net, float Interval, float Minimum_Confidence, Packet_Phase_Result* Now)
	{
		*Now = Packet_Phase(Elapsed, Age, Cycle, Sigma_Cycle, Sigma_Net);

		if (Now->Confidence <= 0.f)
		{
			return false;
		}

		float Best_Later = 0.f;

		float Due = Cycle + 2.f * std::sqrt(Sigma_Cycle * Sigma_Cycle + Sigma_Net * Sigma_Net);

		for (__int32 Wait = 1; Wait != 9; Wait += 1)
		{
			float Later_Age = Age + Wait * Interval;

			if (Later_Age > Due)
			{
				break;
			}

			Best_Later = (std::max)(Best_Later, Packet_Phase(Elapsed + Wait * Interval, Later_Age, Cycle, Sigma_Cycle, Sigma_Net).Confidence);
		}

		if (Best_Later >= Now->Confidence + 0.15f)
		{
			return false;
		}

		return Now->Confidence >= Minimum_Confidence;
	}

	// His cycle's variation in seconds from the measured mean absolute deviation (ticks), at least half a tick

	inline float Packet_Sigma_Cycle(float Deviation_Ticks, float Interval)
	{
		return (std::max)(1.25f * Deviation_Ticks, 0.5f) * Interval;
	}

	// Arrival jitter: Post_Data_Update runs once per frame, and both packets cross the network

	inline float Packet_Sigma_Net(float Interval)
	{
		return 0.5f * Interval + 0.004f;
	}

	// Air strafing (CGameMovement::AirAccelerate): the 30 u/s cap is on the speed along the wish direction
	// (addspeed = 30 - velocity . wish), not on what is added. A push of a per command is limited by
	// accelspeed = sv_airaccelerate * wish speed (250 at most) * interval, and by addspeed. Pointing the wish direction
	// a little backwards (velocity . wish = -a / 2) keeps the speed and allows a = 30 + a / 2, so up to 60:
	// the most a strafer can turn per command without losing speed is the angle of that push, about a / speed.
	//
	// Forty-first round: this was asin(30 / speed), 132 deg/s at 1300 u/s. The 15:31-15:50 log (boost server, #2 circle
	// strafing at 1200-1300 u/s) had 57% of all lead turns sitting exactly on that cap, and those predictions ended
	// 16 units short of his turn and 14 behind along it; turns under the cap were off by 4.5 and +0.7. With
	// sv_airaccelerate 10 (a = 25) the limit is 110 deg/s at 1300 u/s; from 24 up (a = 60) 264 deg/s.

	inline float Turn_Rate_Limit(float Speed, float Interval, float Air_Accelerate = 10.f)
	{
		if (Speed <= 30.f || Interval <= 0.f)
		{
			return 0.f;
		}

		float Push = (std::min)((std::max)(Air_Accelerate, 0.f) * 250.f * Interval, 60.f);

		// Push at an angle whose cosine is -Push / (2 * Speed) from the velocity: the speed stays the same

		float Back = Push * Push / (2.f * Speed);

		float Across = Push * std::sqrt((std::max)(0.f, 1.f - (Push / (2.f * Speed)) * (Push / (2.f * Speed))));

		return std::atan2(Across, Speed - Back) / Interval;
	}

	// Signed turn of the horizontal velocity from Previous to Current (radians per second), Time_Between apart
	// (the midpoints of the two updates they average over). 0 when either is too slow to have a direction.

	inline float Turn_Rate(const float* Previous, const float* Current, float Time_Between)
	{
		float Previous_Length = std::hypot(Previous[0], Previous[1]);

		float Current_Length = std::hypot(Current[0], Current[1]);

		if (Previous_Length < 100.f || Current_Length < 100.f || Time_Between <= 0.f)
		{
			return 0.f;
		}

		float Cross = Previous[0] * Current[1] - Previous[1] * Current[0];

		float Dot = Previous[0] * Current[0] + Previous[1] * Current[1];

		return std::atan2(Cross, Dot) / Time_Between;
	}

	// The turn rate used for the lead: only when the last two measured turns go the same way (a strafer curving on an
	// arc; a zigzag averages out over his cycle and goes straight), and never faster than air acceleration allows

	inline float Usable_Turn_Rate(float Turn, float Previous_Turn, float Speed, float Interval, float Air_Accelerate = 10.f)
	{
		if (Turn == 0.f || Previous_Turn == 0.f)
		{
			return 0.f;
		}
		if (Turn * Previous_Turn < 0.f && (std::fabs(Turn) > 0.21f || std::fabs(Previous_Turn) > 0.21f))
		{
			return 0.f;
		}

		float Limit = Turn_Rate_Limit(Speed, Interval, Air_Accelerate);

		return (std::clamp)(Turn, -Limit, Limit);
	}

	// His velocity when his last update was made: the update's average velocity is the chord of the cycle, its heading
	// is the one in the middle of the cycle, and gravity (800) took half a cycle more off the vertical speed. A jump
	// can't go up faster than the jump impulse (sqrt(2 * 800 * 57)).

	constexpr float Motion_Gravity = 800.f;

	constexpr float Motion_Jump_Speed = 301.993377f;

	inline void Velocity_At_Update(const float* Average, float Cycle, float Turn, float* Velocity)
	{
		float Angle = Turn * Cycle * 0.5f;

		float Cosine = std::cos(Angle);

		float Sine = std::sin(Angle);

		// A circular chord is shorter than the traveled arc. Rotation alone
		// recovers its heading but still underestimates endpoint speed.
		float Chord_Scale = std::fabs(Angle) < 0.0001f ? 1.f
			: (std::clamp)(Angle / Sine, 1.f, 1.25f);

		Velocity[0] = (Average[0] * Cosine - Average[1] * Sine) * Chord_Scale;

		Velocity[1] = (Average[0] * Sine + Average[1] * Cosine) * Chord_Scale;

		Velocity[2] = (std::clamp)(Average[2] - 0.5f * Motion_Gravity * Cycle, -3500.f, Motion_Jump_Speed);
	}

	// Where he is Time later: his commands one tick at a time (half gravity before and after the move, as the game's
	// movement does), the horizontal velocity turning at Turn rad/s. Every Segment ticks the path is traced:
	//   - a floor (normal up by 0.7 or more) while falling: a bhopper (over 300 u/s, faster than anyone runs) jumps
	//     again at once, anyone slower stays on the ground;
	//   - a wall: the velocity loses its part into the wall (ClipVelocity, overbounce 1) and he slides along it.
	// Trace(Start, End, Result) traces a line Lift units above the feet. Returns Motion_* flags; End gets the feet.

	struct Motion_Trace_Result
	{
		float Fraction;

		float Normal[3];

		__int8 Start_Solid;
	};

	constexpr __int32 Motion_Landed = 1;

	constexpr __int32 Motion_Wall = 2;

	constexpr __int32 Motion_Stuck = 4;

	inline void Byte_Copy_3(float* Destination, const float* Source)
	{
		Destination[0] = Source[0];

		Destination[1] = Source[1];

		Destination[2] = Source[2];
	}

	// Path (optional, forty-third round): Path[t] gets his feet after t ticks, t = 0 .. Steps (at most Path_Capacity - 1;
	// ticks past the end of the simulation repeat the last position)

	template <typename Trace_Type> __int32 Simulate_Motion(const float* Start, const float* Start_Velocity, float Turn, float Time, float Interval, Trace_Type&& Trace, float* End, float (*Path)[3] = nullptr, __int32 Path_Capacity = 0, int* First_Obstruction = nullptr)
	{
		if (First_Obstruction != nullptr) *First_Obstruction = -1;
		constexpr float Lift = 2.f;

		constexpr __int32 Segment = 4;

		// 24 path traces plus room for the floor probes of a walker (below)

		constexpr __int32 Maximum_Traces = 32;

		// Floor probe while on the ground: from the lifted feet to this far below the feet
		constexpr float Probe_Depth = 4.f;

		float Position[3] = { Start[0], Start[1], Start[2] };

		float Velocity[3] = { Start_Velocity[0], Start_Velocity[1], Start_Velocity[2] };

		__int32 Flags = 0;

		auto Record = [&](__int32 Tick, const float* Feet) -> void
		{
			if (Path != nullptr && Tick >= 0 && Tick < Path_Capacity)
			{
				Byte_Copy_3(Path[Tick], Feet);
			}
		};

		Record(0, Position);

		__int8 On_Ground = 0;

		__int32 Steps = (__int32)(Time / Interval + 0.5f);

		__int32 Traces = 0;

		// Half the turn before the move and half after it (midpoint rule): a whole turn first leads the arc by half a
		// tick of heading, 10 units off the circle after one second at 1000 u/s

		float Cosine = std::cos(Turn * Interval * 0.5f);

		float Sine = std::sin(Turn * Interval * 0.5f);

		auto Rotate = [&](float* Vector) -> void
		{
			float X = Vector[0] * Cosine - Vector[1] * Sine;

			Vector[1] = Vector[0] * Sine + Vector[1] * Cosine;

			Vector[0] = X;
		};

		for (__int32 Done = 0; Done < Steps;)
		{
			__int32 Count = (std::min)(Segment, Steps - Done);

			float Next[3] = { Position[0], Position[1], Position[2] };

			float Next_Velocity[3] = { Velocity[0], Velocity[1], Velocity[2] };

			float Tick_Positions[Segment][3];

			for (__int32 Tick = 0; Tick != Count; Tick += 1)
			{
				Rotate(Next_Velocity);

				if (On_Ground == 0)
				{
					Next_Velocity[2] -= 0.5f * Motion_Gravity * Interval;
				}

				Next[0] += Next_Velocity[0] * Interval;

				Next[1] += Next_Velocity[1] * Interval;

				Next[2] += Next_Velocity[2] * Interval;

				Byte_Copy_3(Tick_Positions[Tick], Next);

				Rotate(Next_Velocity);

				if (On_Ground == 0)
				{
					Next_Velocity[2] -= 0.5f * Motion_Gravity * Interval;
				}
			}

			if (Traces == Maximum_Traces)
			{
				// Out of traces: the rest goes untraced

				for (__int32 Tick = 0; Tick != Count; Tick += 1)
				{
					Record(Done + 1 + Tick, Tick_Positions[Tick]);
				}

				Byte_Copy_3(Position, Next);

				Byte_Copy_3(Velocity, Next_Velocity);

				Done += Count;

				continue;
			}

			float Trace_Start[3] = { Position[0], Position[1], Position[2] + Lift };

			float Trace_End[3] = { Next[0], Next[1], Next[2] + Lift };

			Motion_Trace_Result Hit = { 1.f, { 0.f, 0.f, 0.f }, 0 };

			Trace(Trace_Start, Trace_End, &Hit);

			Traces += 1;

			if (Hit.Start_Solid != 0)
			{
				if (First_Obstruction != nullptr && *First_Obstruction < 0) *First_Obstruction = Done;
				Byte_Copy_3(End, Position);

				for (__int32 Tick = Done + 1; Tick < Path_Capacity; Tick += 1)
				{
					Record(Tick, Position);
				}

				return Flags | Motion_Stuck;
			}

			if (Hit.Fraction >= 1.f)
			{
				for (__int32 Tick = 0; Tick != Count; Tick += 1)
				{
					Record(Done + 1 + Tick, Tick_Positions[Tick]);
				}

				Byte_Copy_3(Position, Next);

				Byte_Copy_3(Velocity, Next_Velocity);

				Done += Count;

				// A walker who left the floor (walked off a ledge) falls from here on; before, On_Ground was never
				// cleared and he walked on through the air. No ground friction is modelled on purpose: a player
				// running on the ground holds his keys, so his speed stays about where it was.

				if (On_Ground == 1 && Traces != Maximum_Traces)
				{
					float Probe_Start[3] = { Position[0], Position[1], Position[2] + Lift };

					float Probe_End[3] = { Position[0], Position[1], Position[2] - Probe_Depth };

					Motion_Trace_Result Floor = { 1.f, { 0.f, 0.f, 0.f }, 0 };

					Trace(Probe_Start, Probe_End, &Floor);

					Traces += 1;

					if (Floor.Fraction >= 1.f || Floor.Normal[2] < 0.7f)
					{
						On_Ground = 0;
					}
				}

				continue;
			}

			// Contact somewhere in this segment: move to it (a little short of it), at the speed he had there

			float Fraction = (std::max)(Hit.Fraction, 0.f);

			__int32 Used = (std::max)(1, (__int32)(Count * Fraction + 0.5f));

			float Delta[3] = { Next[0] - Position[0], Next[1] - Position[1], Next[2] - Position[2] };

			float Length = std::sqrt(Delta[0] * Delta[0] + Delta[1] * Delta[1] + Delta[2] * Delta[2]);

			float Back = Length > 0.1f ? 0.1f / Length : 0.f;

			Fraction = (std::max)(Fraction - Back, 0.f);

			float Before[3] = { Position[0], Position[1], Position[2] };

			for (__int32 Axis = 0; Axis != 3; Axis += 1)
			{
				Position[Axis] += Delta[Axis] * Fraction;
			}

			// The ticks up to the contact, evenly along the part of the segment that was moved

			for (__int32 Tick = 1; Tick <= Used; Tick += 1)
			{
				float Part_Moved = (float)Tick / Used;

				float Feet[3] = { Before[0] + (Position[0] - Before[0]) * Part_Moved, Before[1] + (Position[1] - Before[1]) * Part_Moved, Before[2] + (Position[2] - Before[2]) * Part_Moved };

				Record(Done + Tick, Feet);
			}

			float Part = (float)Used / Count;

			Velocity[0] = Next_Velocity[0];

			Velocity[1] = Next_Velocity[1];

			Velocity[2] = Velocity[2] + (Next_Velocity[2] - Velocity[2]) * Part;

			if (Hit.Normal[2] >= 0.7f)
			{
				Flags |= Motion_Landed;

				if (Velocity[2] <= 0.f)
				{
					if (std::hypot(Velocity[0], Velocity[1]) > 300.f)
					{
						Velocity[2] = Motion_Jump_Speed;
					}
					else
					{
						Velocity[2] = 0.f;

						On_Ground = 1;
					}
				}
			}
			else
			{
				Flags |= Motion_Wall;
				if (First_Obstruction != nullptr && *First_Obstruction < 0) *First_Obstruction = Done + Used;

				float Into = Velocity[0] * Hit.Normal[0] + Velocity[1] * Hit.Normal[1] + Velocity[2] * Hit.Normal[2];

				if (Into < 0.f)
				{
					for (__int32 Axis = 0; Axis != 3; Axis += 1)
					{
						Velocity[Axis] -= Hit.Normal[Axis] * Into;
					}
				}
			}

			Done += Used;
		}

		Byte_Copy_3(End, Position);

		for (__int32 Tick = Steps + 1; Tick < Path_Capacity; Tick += 1)
		{
			Record(Tick, Position);
		}

		return Flags;
	}

	// Will_Break for a short or slow-looking update: he is moving fast enough that his longest recent choke cycle
	// (Capacity ticks) carries him over 64 units, so his next long packet breaks lag compensation before a 200 ms shot
	// arrives. Log 23:01-23:51: records of enemies moving 4+ units per tick hit the head 1 of 44 times (whole log 6 of
	// 465), records of slower ones 28 of 124.

	inline bool Will_Break_Fast(float Distance, __int32 Ticks, __int32 Capacity)
	{
		if (Ticks <= 0 || Capacity <= 1)
		{
			return false;
		}

		return Distance / Ticks * Capacity > 64.f;
	}

	// ---------------------------------------------------------------------------------------------------------------
	// Forty-third round: Extrapolate_Mode 2, a distribution instead of one guess.
	//
	// What the 20 Nov log showed about the old Packet_Phase lead (1,035 PREDICT CHECKs over the whole log):
	//   - His rhythm was a normal curve around the mean of his groups of 3+ ticks. Against a random choke (noctorix:
	//     0-21 per group) the right packet count came out 33 of 89 times, and the real count was higher in 53: the
	//     1-2 tick packets he sends in between were left out of the mean.
	//   - With the count right (639 checks) his feet were still a median 41 units off: up 2, along his motion 16,
	//     sideways 28. In robust sigmas against the distance he covered: along about 11%, sideways about 20%, up 3
	//     units. The turn model has no bias (sideways error against predicted turn offset: slope 0.04; with no turn
	//     at all the error is 52), so what is left is his strafing, which nothing predicts.
	// So the shot is aimed at the point with the best chance over every place he can be:
	//   1. Cycle_Distribution: his last 32 packet groups (every length, 1-24 ticks), smoothed by a tick each way.
	//   2. Last_Arrival: the chance that his last packet before my shot is the one that left him after t ticks of
	//      commands, t = 0 (no new packet) .. E (E = ticks from his update to my shot on the server). A renewal sum:
	//      the first group is conditioned on not having reached me yet (it would be here after Age).
	//   3. The caller simulates his path once, tick by tick (Simulate_Motion with Path), so every t has a head point.
	//   4. Mixture_Hit: each t is an error ellipsoid around its head point (the sigmas above, growing with the distance
	//      covered), projected onto the plane across my line of fire. The chance the head (radius R) is on the ray
	//      through an aim point is summed over t. Seen from the side, the along error lies across the view but is the
	//      smaller one; seen head-on, the timing spread lies along the ray and costs nothing.
	// ---------------------------------------------------------------------------------------------------------------

	constexpr __int32 Arrival_Maximum_Cycle = 24;

	constexpr __int32 Arrival_Maximum_Ticks = 80;

	constexpr __int32 Cycle_History_Size = 32;

	// Probability of a group of n ticks, C[1 .. 24] (C[0] = 0). History holds his last group lengths (ring buffer,
	// Count written so far). Each sample is spread 70% / 15% / 15% over n, n - 1, n + 1 (the simulation time is read
	// once per frame) and weighted by recency (Cycle_Recency_Decay).

	// Recency weight per group of age (0 = newest). A flat 32-group average kept long groups from standing or spawn
	// for seconds after he started moving, so the packet count came out one short (tiktok, 25 Nov 18:41-18:51:
	// 58 under-counts against 10 over-counts in 131 checks). Offline replay of the logged group sequences
	// (cycle_replay, all three logs, 11,890 predictions): count right 50.6% flat, 56.7% at 0.80; tiktok 58.0% -> 73.9%.
	constexpr float Cycle_Recency_Decay = 0.8f;

	inline void Cycle_Distribution(const unsigned __int8* History, __int32 Count, float* C)
	{
		for (__int32 Length = 0; Length <= Arrival_Maximum_Cycle; Length += 1)
		{
			C[Length] = 0.f;
		}

		__int32 Samples = (std::min)(Count, Cycle_History_Size);

		float Weight_Sum = 0.f;

		for (__int32 Index = 0; Index != Samples; Index += 1)
		{
			__int32 Length = (std::clamp)((__int32)History[Index], 1, Arrival_Maximum_Cycle);

			// History is a ring buffer: the newest group sits at (Count - 1) % 32
			__int32 Age = ((Count - 1 - Index) % Cycle_History_Size + Cycle_History_Size) % Cycle_History_Size;

			float Weight = __builtin_powf(Cycle_Recency_Decay, (float)Age);

			Weight_Sum += Weight;

			C[Length] += 0.7f * Weight;

			C[Length > 1 ? Length - 1 : Length] += 0.15f * Weight;

			C[Length < Arrival_Maximum_Cycle ? Length + 1 : Length] += 0.15f * Weight;
		}

		// One average sample's worth spread over all lengths, so nothing is ever impossible
		float Floor = Samples != 0 ? Weight_Sum / Samples : 1.f;

		float Total = 0.f;

		for (__int32 Length = 1; Length <= Arrival_Maximum_Cycle; Length += 1)
		{
			C[Length] += Floor / Arrival_Maximum_Cycle;

			Total += C[Length];
		}

		for (__int32 Length = 1; Length <= Arrival_Maximum_Cycle; Length += 1)
		{
			C[Length] /= Total;
		}
	}

	// ---------------------------------------------------------------------------------------------------------------
	// Packet-synchronised fire (forty-fourth round, Extrapolate_Sync). Between two of his packets the server keeps him
	// on the spot the last one left him. If I fire on the tick his next update reaches me, my shot runs on the server
	// Sync_Ticks after that update (my round trip plus interpolation, Elapsed - Age): if his next group lasts longer,
	// he is still exactly where I see him and nothing has to be predicted. The log (whole, 2,087 extrapolated shots):
	// shots that ran within 1.0-1.5 of his cycles after his update hit the head 2.8%, later ones 0.8%; newest records,
	// where he stands where I see him, 16-20%. Firing at a random moment of a long group wastes the shot (and the
	// weapon's cycle) on a guess. Against short groups (ᴮ³™⁰: 60 ms, my round trip 180+ ms) the chance is ~0 and
	// nothing changes.
	// ---------------------------------------------------------------------------------------------------------------

	// P(one of his groups lasts more than Ticks ticks), from C (Cycle_Distribution), linear between whole ticks

	inline float Group_Outlasts(const float* C, float Ticks)
	{
		if (Ticks < 0.f)
		{
			return 1.f;
		}

		__int32 Whole = (__int32)Ticks;

		float Fraction = Ticks - Whole;

		float Above = 0.f;

		for (__int32 Length = Whole + 1; Length <= Arrival_Maximum_Cycle; Length += 1)
		{
			Above += C[Length];
		}

		// Groups of exactly Whole + 1 ticks only outlast the part of the tick past Ticks

		float Next = Whole + 1 <= Arrival_Maximum_Cycle ? C[Whole + 1] : 0.f;

		return (std::clamp)(Above - Next * Fraction, 0.f, 1.f);
	}

	// Hold this shot for his next update? Still_Now: the chance he is still on his last spot if I fire now (Last[0]).
	// Still_Next: the same for a shot fired the moment his next update arrives (Group_Outlasts at Sync_Ticks). Hold
	// while the next one is likely (half or more) and clearly better (twice), for at most Wait_Limit seconds in a row.

	inline bool Sync_Hold(float Still_Now, float Still_Next, float Waited, float Wait_Limit)
	{
		return Still_Next >= 0.5f && Still_Now < 0.5f * Still_Next && Waited >= 0.f && Waited < Wait_Limit;
	}

	// How long to hold at most: his mean group plus 5 ticks (the update is due by then), never over 0.35 s

	inline float Sync_Wait_Limit(float Mean_Group_Ticks, float Interval)
	{
		return (std::clamp)((Mean_Group_Ticks + 5.f) * Interval, 0.f, 0.35f);
	}

	// Last[t], t = 0 .. Elapsed_Ticks: the chance that the last packet of his to reach the server before my shot left
	// him t ticks after his update (Last[0]: none came). Age_Ticks: how long ago his update reached me; his next packet
	// would have reached me one group length after it, so a group shorter than that (Sigma_Net_Ticks soft) is out.
	// Packets[k], k = 0 .. 8 (8 = 8 or more): how many of his packets that is, for PREDICT CHECK.

	inline void Last_Arrival(const float* C, float Age_Ticks, float Sigma_Net_Ticks, __int32 Elapsed_Ticks, float* Last, float* Packets = nullptr)
	{
		__int32 E = (std::clamp)(Elapsed_Ticks, 0, Arrival_Maximum_Ticks);

		Sigma_Net_Ticks = (std::max)(Sigma_Net_Ticks, 0.25f);

		// The first group, conditioned on not having arrived yet

		float First[Arrival_Maximum_Cycle + 1] = {};

		float First_Total = 0.f;

		for (__int32 Length = 1; Length <= Arrival_Maximum_Cycle; Length += 1)
		{
			First[Length] = C[Length] * Normal_Cdf((Length - Age_Ticks) / Sigma_Net_Ticks);

			First_Total += First[Length];
		}

		if (First_Total <= 1e-9f)
		{
			// Overdue past every length: he left his rhythm; the next one can come any tick

			for (__int32 Length = 1; Length <= Arrival_Maximum_Cycle; Length += 1)
			{
				First[Length] = 1.f / Arrival_Maximum_Cycle;
			}

			First_Total = 1.f;
		}

		// P(a group lasts more than m ticks)

		float Survive[Arrival_Maximum_Ticks + 1];

		for (__int32 M = 0; M <= Arrival_Maximum_Ticks; M += 1)
		{
			float Sum = 0.f;

			for (__int32 Length = M + 1; Length <= Arrival_Maximum_Cycle; Length += 1)
			{
				Sum += C[Length];
			}

			Survive[M] = Sum;
		}

		// Arrival[k][t]: the k-th packet comes t ticks after his update (up to 16+ internal cycles for high-ping coverage; folded into Packets[0..8]).

		constexpr __int32 Rows = 16;

		float Arrival[Rows + 1][Arrival_Maximum_Ticks + 1] = {};

		for (__int32 Tick = 1; Tick <= E && Tick <= Arrival_Maximum_Cycle; Tick += 1)
		{
			Arrival[1][Tick] = First[Tick] / First_Total;
		}

		for (__int32 Row = 2; Row <= Rows; Row += 1)
		{
			for (__int32 Tick = 1; Tick <= E; Tick += 1)
			{
				float Sum = 0.f;

				for (__int32 Length = 1; Length <= Arrival_Maximum_Cycle && Length < Tick; Length += 1)
				{
					Sum += Arrival[Row - 1][Tick - Length] * C[Length];
				}

				Arrival[Row][Tick] = Sum;
			}

			// The last row keeps renewing into itself: Rows packets or more

			if (Row == Rows)
			{
				for (__int32 Tick = 1; Tick <= E; Tick += 1)
				{
					float Sum = 0.f;

					for (__int32 Length = 1; Length <= Arrival_Maximum_Cycle && Length < Tick; Length += 1)
					{
						Sum += Arrival[Rows][Tick - Length] * C[Length];
					}

					Arrival[Rows][Tick] += Sum;
				}
			}
		}

		float None = 0.f;

		for (__int32 Length = E + 1; Length <= Arrival_Maximum_Cycle; Length += 1)
		{
			None += First[Length] / First_Total;
		}

		Last[0] = None;

		if (Packets != nullptr)
		{
			for (__int32 Row = 0; Row <= 8; Row += 1)
			{
				Packets[Row] = 0.f;
			}

			Packets[0] = None;
		}

		float Total = None;

		for (__int32 Tick = 1; Tick <= E; Tick += 1)
		{
			float Sum = 0.f;

			for (__int32 Row = 1; Row <= Rows; Row += 1)
			{
				float Part = Arrival[Row][Tick] * Survive[E - Tick];

				Sum += Part;

				if (Packets != nullptr)
				{
					Packets[(std::min)(Row, 8)] += Part;
				}
			}

			Last[Tick] = Sum;

			Total += Sum;
		}

		// Rounding and the 24-tick cap: normalize

		if (Total > 1e-9f)
		{
			for (__int32 Tick = 0; Tick <= E; Tick += 1)
			{
				Last[Tick] /= Total;
			}

			if (Packets != nullptr)
			{
				for (__int32 Row = 0; Row <= 8; Row += 1)
				{
					Packets[Row] /= Total;
				}
			}
		}
	}

	// Path error of a predicted position (the 20 Nov PREDICT CHECKs with the packet count right): robust sigmas as a
	// share of the distance he covered, plus a floor

	constexpr float Path_Sigma_Along = 0.11f;

	constexpr float Path_Sigma_Side = 0.20f;

	constexpr float Path_Sigma_Floor = 2.f;

	constexpr float Path_Sigma_Up = 3.f;

	// Chance that his head (radius Radius) is on my ray through Aim: the sum over t of Probability[t] times the
	// chance that the head of hypothesis t (Head[t], with its error ellipsoid) is within Radius of the ray.
	// Motion: his horizontal direction of travel (unit). Travel[t]: the distance covered after t ticks.
	// Each ellipsoid is projected onto the plane across the ray; the disc integral is approximated by
	// pi R^2 times the normal density with the covariance widened by R^2 / 4, capped at 1 (exact enough for
	// R small against the sigmas, and 1 when they are 0).

	inline float Mixture_Hit(const float (*Head)[3], const float* Travel, const float* Probability, __int32 Count, const float* Eye, const float* Aim, const float* Motion, float Radius)
	{
		float Ray[3] = { Aim[0] - Eye[0], Aim[1] - Eye[1], Aim[2] - Eye[2] };

		float Length = std::sqrt(Ray[0] * Ray[0] + Ray[1] * Ray[1] + Ray[2] * Ray[2]);

		if (Length < 1.f)
		{
			return 0.f;
		}

		for (__int32 Axis = 0; Axis != 3; Axis += 1)
		{
			Ray[Axis] /= Length;
		}

		// Plane across the ray: U horizontal, V the other one

		float U[3] = { -Ray[1], Ray[0], 0.f };

		float U_Length = std::sqrt(U[0] * U[0] + U[1] * U[1]);

		if (U_Length < 1e-4f)
		{
			U[0] = 1.f;

			U[1] = 0.f;

			U_Length = 1.f;
		}

		U[0] /= U_Length;

		U[1] /= U_Length;

		float V[3] = { Ray[1] * U[2] - Ray[2] * U[1], Ray[2] * U[0] - Ray[0] * U[2], Ray[0] * U[1] - Ray[1] * U[0] };

		// His axes: along (horizontal travel), side (horizontal across), up; their components in U and V

		float Along[3] = { Motion[0], Motion[1], 0.f };

		float Side[3] = { -Motion[1], Motion[0], 0.f };

		float Along_U = Along[0] * U[0] + Along[1] * U[1];

		float Along_V = Along[0] * V[0] + Along[1] * V[1] + Along[2] * V[2];

		float Side_U = Side[0] * U[0] + Side[1] * U[1];

		float Side_V = Side[0] * V[0] + Side[1] * V[1] + Side[2] * V[2];

		float Up_U = U[2];

		float Up_V = V[2];

		float Total = 0.f;

		for (__int32 Tick = 0; Tick != Count; Tick += 1)
		{
			if (Probability[Tick] < 1e-5f)
			{
				continue;
			}

			float Sigma_Along = Path_Sigma_Floor + Path_Sigma_Along * Travel[Tick];

			float Sigma_Side = Path_Sigma_Floor + Path_Sigma_Side * Travel[Tick];

			float Sigma_Up = Path_Sigma_Up;

			float A2 = Sigma_Along * Sigma_Along;

			float S2 = Sigma_Side * Sigma_Side;

			float H2 = Sigma_Up * Sigma_Up;

			float Widen = Radius * Radius * 0.25f;

			float Cuu = A2 * Along_U * Along_U + S2 * Side_U * Side_U + H2 * Up_U * Up_U + Widen;

			float Cvv = A2 * Along_V * Along_V + S2 * Side_V * Side_V + H2 * Up_V * Up_V + Widen;

			float Cuv = A2 * Along_U * Along_V + S2 * Side_U * Side_V + H2 * Up_U * Up_V;

			float Determinant = Cuu * Cvv - Cuv * Cuv;

			if (Determinant <= 1e-6f)
			{
				continue;
			}

			// Offset of his head from the ray, across it (the same at any distance along the ray)

			float To[3] = { Head[Tick][0] - Eye[0], Head[Tick][1] - Eye[1], Head[Tick][2] - Eye[2] };

			float Along_Ray = To[0] * Ray[0] + To[1] * Ray[1] + To[2] * Ray[2];

			float Off[3] = { To[0] - Ray[0] * Along_Ray, To[1] - Ray[1] * Along_Ray, To[2] - Ray[2] * Along_Ray };

			float Off_U = Off[0] * U[0] + Off[1] * U[1] + Off[2] * U[2];

			float Off_V = Off[0] * V[0] + Off[1] * V[1] + Off[2] * V[2];

			float Mahalanobis = (Cvv * Off_U * Off_U - 2.f * Cuv * Off_U * Off_V + Cuu * Off_V * Off_V) / Determinant;

			float Hit = Radius * Radius / (2.f * std::sqrt(Determinant)) * std::exp(-0.5f * Mahalanobis);

			Total += Probability[Tick] * (std::min)(Hit, 1.f);
		}

		return (std::min)(Total, 1.f);
	}

	// The best aim point among the head points of the likelier hypotheses and their probability-weighted mean;
	// Best gets it, the return value is its Mixture_Hit

	inline float Mixture_Best_Aim(const float (*Head)[3], const float* Travel, const float* Probability, __int32 Count, const float* Eye, const float* Motion, float Radius, float* Best)
	{
		float Mean[3] = { 0.f, 0.f, 0.f };

		float Mass = 0.f;

		for (__int32 Tick = 0; Tick != Count; Tick += 1)
		{
			for (__int32 Axis = 0; Axis != 3; Axis += 1)
			{
				Mean[Axis] += Head[Tick][Axis] * Probability[Tick];
			}

			Mass += Probability[Tick];
		}

		float Best_Hit = -1.f;

		if (Mass > 1e-6f)
		{
			for (__int32 Axis = 0; Axis != 3; Axis += 1)
			{
				Mean[Axis] /= Mass;
			}

			Best_Hit = Mixture_Hit(Head, Travel, Probability, Count, Eye, Mean, Motion, Radius);

			Byte_Copy_3(Best, Mean);
		}

		for (__int32 Tick = 0; Tick != Count; Tick += 1)
		{
			if (Probability[Tick] < 0.01f)
			{
				continue;
			}

			float Hit = Mixture_Hit(Head, Travel, Probability, Count, Eye, Head[Tick], Motion, Radius);

			if (Hit > Best_Hit)
			{
				Best_Hit = Hit;

				Byte_Copy_3(Best, Head[Tick]);
			}
		}

		return (std::max)(Best_Hit, 0.f);
	}

	// r12.9.19 rhythm lead. His packet rhythm is the median of his last 5 group lengths (every length, the 1-2 tick
	// packets included); the packet the server has when my shot runs is the last whole group that fits before it.
	// Replayed over 673 extrapolated shots against the packet the server really had (14 logs): this time is right
	// within 8 ms on 40.6% of shots against 26.6% for the distribution's likeliest tick, and with the raw turn it puts
	// the forecast within 16 units on 26.6% against 19.6% (better in 7 of 9 files). Nothing in it is fitted.

	constexpr __int32 Rhythm_Groups = 5;

	inline __int32 Rhythm_Group_Ticks(const unsigned __int8* History, __int32 Count)
	{
		if (History == nullptr || Count < Rhythm_Groups)
		{
			return 0;
		}

		__int32 Recent[Rhythm_Groups];

		for (__int32 Back = 0; Back != Rhythm_Groups; Back += 1)
		{
			Recent[Back] = History[(Count - 1 - Back) % Cycle_History_Size];
		}

		std::sort(Recent, Recent + Rhythm_Groups);

		__int32 Median = Recent[Rhythm_Groups / 2];

		return Median >= 1 && Median <= Arrival_Maximum_Cycle ? Median : 0;
	}

	// Filter out 1-2 tick shot/flush packets when at least 3 movement packets (>= 3 ticks)
	// appear in the last 8 updates, preventing shot bursts from collapsing the rhythm group.
	inline __int32 Rhythm_Movement_Group_Ticks(const unsigned __int8* History, __int32 Count)
	{
		if (History == nullptr || Count < Rhythm_Groups)
		{
			return 0;
		}

		const __int32 Window = (std::min)(Count, 8);
		__int32 Long[Rhythm_Groups] = {};
		__int32 Long_Count = 0;

		for (__int32 Back = 0; Back != Window && Long_Count != Rhythm_Groups; Back += 1)
		{
			const __int32 Ticks = History[(Count - 1 - Back) % Cycle_History_Size];
			if (Ticks >= 3 && Ticks <= Arrival_Maximum_Cycle)
			{
				Long[Long_Count++] = Ticks;
			}
		}

		if (Long_Count >= 3)
		{
			std::sort(Long, Long + Long_Count);
			return Long[Long_Count / 2];
		}

		return Rhythm_Group_Ticks(History, Count);
	}

	inline __int32 Rhythm_Lead_Ticks(__int32 Elapsed_Ticks, __int32 Group)
	{
		if (Group <= 0 || Elapsed_Ticks < 0)
		{
			return -1;
		}

		return (Elapsed_Ticks / Group) * Group;
	}

	// r12.9.21 phase hold. Where my shot falls inside his packet rhythm decides how well the rhythm forecast lands:
	// the fraction of his group that has elapsed since his last packet, (Elapsed / Group) mod 1, was known before
	// every shot. Replayed over 579 extrapolated shots (10 logs, tools/replay_extrapolation.py's forecast against the
	// packet the server really had), the forecast landed within 16 units on 33.5% of shots at 0.30-0.75 of his group
	// against 18.4% outside it (odd files 36.8 / 21.0, even files 30.8 / 15.3); the last tenth of the group scored
	// 0 of 21 and the first tenth 5 of 46. Near either end a packet of his is about to arrive or just did, and one
	// packet is a whole group of travel. A shot outside the band is held for the band, at most a share of one group
	// (about 35 ms against a 60 ms group), then fires anyway, so no shot is lost and none waits for long.

	constexpr float Phase_Band_Low = 0.30f;

	constexpr float Phase_Band_High = 0.75f;

	constexpr __int32 Phase_Minimum_Group = 3;

	// Longer groups are left alone: the longest wait (0.55 of a group) would pass the budget, and 518 of the 579 replayed
	// shots had groups of 8 ticks or less

	constexpr __int32 Phase_Maximum_Group = 8;

	// The fraction of his group elapsed at the shot (0 up to 1), or -1 when there is no rhythm to measure

	inline float Rhythm_Phase(float Elapsed_Ticks_Exact, __int32 Group)
	{
		if (Group < Phase_Minimum_Group || Group > Phase_Maximum_Group || !Combat_Angle_Finite(Elapsed_Ticks_Exact)
			|| !(Elapsed_Ticks_Exact >= 0.f) || !(Elapsed_Ticks_Exact < 1000.f))
		{
			return -1.f;
		}

		const float Size = static_cast<float>(Group);

		const float Fraction = (Elapsed_Ticks_Exact - std::floor(Elapsed_Ticks_Exact / Size + 0.001f) * Size) / Size;

		return Fraction < 0.f ? 0.f : (Fraction > 1.f ? 1.f : Fraction);
	}

	inline bool Rhythm_Phase_Bad(float Phase)
	{
		return Phase >= 0.f && (Phase < Phase_Band_Low || Phase >= Phase_Band_High);
	}

	// Seconds one episode may spend waiting for the band: the longest wait there is (from the end of a group to 0.30 of
	// the next) is 0.55 of it

	inline float Rhythm_Phase_Budget(__int32 Group, float Interval)
	{
		if (Group < Phase_Minimum_Group || Group > Phase_Maximum_Group || !Combat_Angle_Finite(Interval) || !(Interval > 0.f))
		{
			return 0.f;
		}

		return 0.6f * static_cast<float>(Group) * Interval;
	}

	// r12.9.26 steady-turn hold. The arc forecast lands far better while his turn rate holds steady: the change
	// between his last two turn rates (Turn_Rate against Previous_Turn_Rate) under 10 deg/s put 18.0% of amd's
	// forecasts within 4 units against 3.8% above it (15,049 replayed moments, both logs agree; 80,301 moments of
	// every player in the Dec 6-7 logs: 14.9% against 5.7%). Averaged, trend and straight turn models all scored
	// lower than the raw turn in the unsteady moments, so the lever is when to fire, not how to aim.
	// The hold relaxes while it waits: hold while the change is at least 8 deg/s plus 40 deg/s per second already
	// waited, at most 0.75 s. Replayed AK fights (10 shots/s, 30 rounds, 2.5 s reload) against amd: within 4 units
	// per shot 7.8% -> 14.0% (halves 4.7 -> 10.3, 8.7 -> 15.1) at 1.05x the hits per second; every player 8.5% ->
	// 14.3% at 0.91x. Returns the seconds the current wait episode may last (0: fire now).

	constexpr float Steady_Turn_Base = 8.f / 57.29578f;

	constexpr float Steady_Turn_Relax = 40.f / 57.29578f;

	constexpr float Steady_Turn_Maximum_Wait = 0.75f;

	constexpr float Steady_Turn_Minimum_Speed = 300.f;

	inline float Turn_Change(float Turn, float Previous_Turn)
	{
		const float Change = Turn - Previous_Turn;

		return Change < 0.f ? -Change : Change;
	}

	inline float Steady_Turn_Budget(float Turn, float Previous_Turn, float Speed)
	{
		// Bit tests: (Turn == Turn) is folded to true under /fp:fast, so a NaN turn rate used to reach the budget
		if (!Combat_Angle_Finite(Speed) || !Combat_Angle_Finite(Turn) || !Combat_Angle_Finite(Previous_Turn)
			|| !(Speed >= Steady_Turn_Minimum_Speed))
		{
			return 0.f;
		}

		const float Budget = (Turn_Change(Turn, Previous_Turn) - Steady_Turn_Base) / Steady_Turn_Relax;

		if (!(Budget > 0.f))
		{
			return 0.f;
		}

		return Budget > Steady_Turn_Maximum_Wait ? Steady_Turn_Maximum_Wait : Budget;
	}
}
