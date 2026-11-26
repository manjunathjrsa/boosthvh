// Offline checks of the twenty-third round's resolver and prediction math (Boost_Combat_Policy.hpp):
//   - Packet_Phase against a Monte Carlo of the server's packet timing (he moves only when his packet arrives)
//   - Packet_Phase_Fire_Now waits out coin-flip phases
//   - Simulate_Motion: straight flight matches the closed form, the arc matches a circle, bhop landing, wall slide
//   - turn rate limits, No_Choke_Commands_Needed against the convergence rule, Will_Break_Fast on log cases
//
// Build: clang++ -std=c++17 -O2 tests/resolver_prediction.cpp -o resolver_prediction.exe

#include "../src/aim/Boost_Combat_Policy.hpp"
#include <cstdio>
#include <random>

static int Checks;

static int Failures;

static void Check(bool Value, const char* Name)
{
	Checks += 1;

	if (!Value)
	{
		Failures += 1;

		std::printf("FAIL: %s\n", Name);
	}
}

using namespace Boost_Combat_Policy;

// Monte Carlo of the server timeline: his packets arrive at k * Cycle + noise (each cycle varies by Sigma_Cycle, each
// arrival is seen with Sigma_Net), conditioned on the next one not having been seen here after Age.

static void Monte_Carlo(float Elapsed, float Age, float Cycle, float Sigma_Cycle, float Sigma_Net, float* Share, int* Best)
{
	std::mt19937 Random(1234);

	std::normal_distribution<float> Normal(0.f, 1.f);

	double Counts[Packet_Phase_Maximum_Cycles + 1] = {};

	double Total = 0.0;

	for (int Trial = 0; Trial != 400000; Trial += 1)
	{
		float First = Cycle + Normal(Random) * std::sqrt(Sigma_Cycle * Sigma_Cycle + Sigma_Net * Sigma_Net);

		if (First <= 0.f)
		{
			continue;
		}

		// Seen here at First + network noise: must be after Age

		if (First + Normal(Random) * Sigma_Net <= Age)
		{
			continue;
		}

		int Arrived = 0;

		float Arrival = First;

		while (Arrival <= Elapsed && Arrived < Packet_Phase_Maximum_Cycles)
		{
			Arrived += 1;

			Arrival += Cycle + Normal(Random) * Sigma_Cycle;
		}

		Counts[Arrived] += 1.0;

		Total += 1.0;
	}

	*Best = 0;

	for (int Count = 0; Count != Packet_Phase_Maximum_Cycles + 1; Count += 1)
	{
		if (Counts[Count] > Counts[*Best])
		{
			*Best = Count;
		}
	}

	*Share = (float)(Counts[*Best] / Total);
}

struct Flat_World
{
	float Floor;

	float Wall_X;

	void operator()(float* Start, float* End, Motion_Trace_Result* Result) const
	{
		Result->Fraction = 1.f;

		Result->Start_Solid = 0;

		float Best = 1.f;

		// Floor plane z = Floor (+ the 2 unit lift of the trace)

		float Floor_Height = Floor + 2.f;

		if (Start[2] >= Floor_Height && End[2] < Floor_Height)
		{
			float Fraction = (Start[2] - Floor_Height) / (Start[2] - End[2]);

			if (Fraction < Best)
			{
				Best = Fraction;

				Result->Normal[0] = 0.f;

				Result->Normal[1] = 0.f;

				Result->Normal[2] = 1.f;
			}
		}

		if (Start[0] <= Wall_X && End[0] > Wall_X)
		{
			float Fraction = (Wall_X - Start[0]) / (End[0] - Start[0]);

			if (Fraction < Best)
			{
				Best = Fraction;

				Result->Normal[0] = -1.f;

				Result->Normal[1] = 0.f;

				Result->Normal[2] = 0.f;
			}
		}

		Result->Fraction = Best;
	}
};

// A floor at z = 0 that ends at x = Edge (a ledge), nothing below it

struct Ledge_World
{
	float Edge;

	void operator()(float* Start, float* End, Motion_Trace_Result* Result) const
	{
		Result->Fraction = 1.f;

		Result->Start_Solid = 0;

		float Floor_Height = 2.f;

		if (Start[2] >= Floor_Height && End[2] < Floor_Height)
		{
			float Fraction = (Start[2] - Floor_Height) / (Start[2] - End[2]);

			float X = Start[0] + (End[0] - Start[0]) * Fraction;

			if (X <= Edge)
			{
				Result->Fraction = Fraction;

				Result->Normal[0] = 0.f;

				Result->Normal[1] = 0.f;

				Result->Normal[2] = 1.f;
			}
		}
	}
};

int main()
{
	Check(Choke_Target(1250.f, 0.01f, 21, 3, 4) == 4, "fast intact cap is not exceeded by jitter");

	const float Interval = 0.01f;

	// Packet_Phase against the Monte Carlo over the cases of the log: reed at choke 20-22 (cycle 0.21-0.23 s),
	// 200 ms ping, and the short 6-tick cycles of an adaptive fakelag

	float Worst_Error = 0.f;

	int Mismatches = 0;

	int Cases = 0;

	float Cycles[3] = { 0.06f, 0.15f, 0.22f };

	float Deviations[2] = { 0.004f, 0.012f };

	for (float Cycle : Cycles)
	{
		for (float Sigma_Cycle : Deviations)
		{
			for (float Age = 0.f; Age < Cycle; Age += Cycle / 5.f)
			{
				float Elapsed = Age + 0.2f + 0.01f;

				Packet_Phase_Result Phase = Packet_Phase(Elapsed, Age, Cycle, Sigma_Cycle, Packet_Sigma_Net(Interval));

				float Share;

				int Best;

				Monte_Carlo(Elapsed, Age, Cycle, Sigma_Cycle, Packet_Sigma_Net(Interval), &Share, &Best);

				Cases += 1;

				if (Phase.Cycles != Best && std::fabs(Share - 0.5f) > 0.08f)
				{
					Mismatches += 1;

					std::printf("  phase mismatch: cycle %.2f age %.3f: %d (%.2f) vs Monte Carlo %d (%.2f)\n", Cycle, Age, Phase.Cycles, Phase.Confidence, Best, Share);
				}

				if (Phase.Cycles == Best)
				{
					Worst_Error = (std::max)(Worst_Error, std::fabs(Phase.Confidence - Share));
				}
			}
		}
	}

	std::printf("Packet_Phase vs Monte Carlo: %d cases, %d mismatches, worst confidence error %.3f\n", Cases, Mismatches, Worst_Error);

	Check(Mismatches == 0, "phase picks the Monte Carlo's most likely cycle count");

	Check(Worst_Error < 0.08f, "phase confidence close to the Monte Carlo");

	// Clear cases: shot arrives well before his next packet -> 0 cycles; well after one -> 1

	Packet_Phase_Result Before = Packet_Phase(0.12f, 0.f, 0.22f, 0.005f, 0.009f);

	Check(Before.Cycles == 0 && Before.Confidence > 0.95f, "shot before his next packet: he has not moved");

	Packet_Phase_Result After = Packet_Phase(0.33f, 0.11f, 0.22f, 0.005f, 0.009f);

	Check(After.Cycles == 1 && After.Confidence > 0.95f, "half way into the next cycle: one cycle");

	Packet_Phase_Result Flip = Packet_Phase(0.22f, 0.02f, 0.22f, 0.005f, 0.009f);

	Check(Flip.Confidence < 0.65f, "at a cycle boundary it is a coin flip");
	Check(Flip.Runner_Up_Confidence > 0.25f, "phase exposes the runner-up probability");
	Check(Temporal_Safe_Confidence(Flip, 10.f, 0.22f, 5.f) > Flip.Confidence, "overlapping future hitboxes combine probability");
	Check(Temporal_Safe_Confidence(Flip, 1000.f, 0.22f, 5.f) == Flip.Confidence, "separate future hitboxes stay unsafe");

	// Far overdue (no update for many deviations): no confidence

	Check(Packet_Phase(0.6f, 0.4f, 0.1f, 0.003f, 0.009f).Confidence == 0.f, "overdue update gives no prediction");

	// The fire gate: at the boundary it waits, a few ticks later it fires

	Packet_Phase_Result Now;

	Check(!Packet_Phase_Fire_Now(0.22f, 0.02f, 0.22f, 0.005f, 0.009f, Interval, 0.55f, &Now), "coin flip: wait");

	Check(Packet_Phase_Fire_Now(0.30f, 0.10f, 0.22f, 0.005f, 0.009f, Interval, 0.55f, &Now) && Now.Cycles == 1, "clear phase: fire");

	// How much of a cycle is shootable for reed's cycle (fraction of phases with a fire decision)

	int Fire = 0;

	int Total_Phases = 0;

	for (float Age = 0.f; Age < 0.22f; Age += 0.01f)
	{
		Total_Phases += 1;

		Fire += Packet_Phase_Fire_Now(Age + 0.2f, Age, 0.22f, Packet_Sigma_Cycle(0.7f, Interval), Packet_Sigma_Net(Interval), Interval, 0.55f, &Now);
	}

	std::printf("reed-like cycle 220 ms: fires on %d of %d phases\n", Fire, Total_Phases);

	Check(Fire >= Total_Phases / 2, "most phases of a regular cycle are shootable");

	// Simulate_Motion, no walls: matches the closed form of a ballistic path (discrete half-gravity steps are exact)

	Flat_World Open = { -100000.f, 100000.f };

	float Start[3] = { 0.f, 0.f, 100.f };

	float Velocity[3] = { 1000.f, 0.f, 200.f };

	float End[3];

	__int32 Flags = Simulate_Motion(Start, Velocity, 0.f, 0.3f, Interval, Open, End);

	Check(Flags == 0, "open air: no contact");

	Check(std::fabs(End[0] - 300.f) < 0.01f && std::fabs(End[2] - (100.f + 200.f * 0.3f - 400.f * 0.09f)) < 0.05f, "open air: ballistic closed form");

	// Arc: constant turn rate over 1 s matches the circle

	float Turn = Turn_Rate_Limit(1000.f, Interval);

	float Level[3] = { 1000.f, 0.f, 0.f };

	Flat_World Space = { -1e9f, 1e9f };

	float Flat_Start[3] = { 0.f, 0.f, 0.f };

	// Turn without gravity: use a huge floor distance and cancel gravity by checking x/y only

	Simulate_Motion(Flat_Start, Level, Turn, 1.f, Interval, Space, End);

	float Radius = 1000.f / Turn;

	float Expected_X = Radius * std::sin(Turn * 1.f);

	float Expected_Y = Radius * (1.f - std::cos(Turn * 1.f));

	Check(std::fabs(End[0] - Expected_X) < 6.f && std::fabs(End[1] - Expected_Y) < 6.f, "arc follows the circle");

	std::printf("arc 1 s at %.0f deg/s: (%.1f, %.1f), circle (%.1f, %.1f)\n", Turn * 57.29578f, End[0], End[1], Expected_X, Expected_Y);

	// Bhop: falls onto the floor at speed 1200 and jumps again, so he is above the floor afterwards, not under it

	Flat_World Ground = { 0.f, 100000.f };

	float Air[3] = { 0.f, 0.f, 20.f };

	float Falling[3] = { 1200.f, 0.f, -150.f };

	Flags = Simulate_Motion(Air, Falling, 0.f, 0.4f, Interval, Ground, End);

	Check((Flags & Motion_Landed) != 0, "bhop: landing seen");

	Check(End[2] > 0.f && End[2] < 60.f, "bhop: jumped again, above the floor");

	Check(std::fabs(End[0] - 480.f) < 15.f, "bhop: keeps his speed");

	std::printf("bhop: end (%.1f, %.1f, %.1f)\n", End[0], End[1], End[2]);

	// Slow landing: stays on the floor

	float Slow[3] = { 200.f, 0.f, -150.f };

	Simulate_Motion(Air, Slow, 0.f, 0.4f, Interval, Ground, End);

	Check(std::fabs(End[2]) < 1.f, "walker lands and stays on the floor");

	// Ledge: a walker landing on a floor that ends at x = 60 walks off it and falls (On_Ground used to stay set)

	Ledge_World Ledge = { 60.f };

	float Ledge_Start[3] = { 0.f, 0.f, 5.f };

	float Walk[3] = { 200.f, 0.f, 0.f };

	Simulate_Motion(Ledge_Start, Walk, 0.f, 0.5f, Interval, Ledge, End);

	Check(End[0] > 90.f && End[2] < -10.f, "walker falls off a ledge");

	std::printf("ledge: end (%.1f, %.1f, %.1f)\n", End[0], End[1], End[2]);

	// Same walk on an endless floor stays on it

	Ledge_World No_Ledge = { 1e9f };

	Simulate_Motion(Ledge_Start, Walk, 0.f, 0.5f, Interval, No_Ledge, End);

	Check(std::fabs(End[2]) < 1.f && End[0] > 90.f, "walker on an endless floor stays on it");

	// Wall: slides along it instead of passing through

	Flat_World Wall = { -100000.f, 100.f };

	float Diagonal[3] = { 700.f, 700.f, 0.f };

	float Origin[3] = { 0.f, 0.f, 50.f };

	Flags = Simulate_Motion(Origin, Diagonal, 0.f, 0.3f, Interval, Wall, End);

	Check((Flags & Motion_Wall) != 0 && End[0] <= 100.f && End[1] > 150.f, "wall: slides along it");

	std::printf("wall: end (%.1f, %.1f, %.1f)\n", End[0], End[1], End[2]);

	// Velocity at the update: heading moved on by half a cycle of turn, vertical speed by half a cycle of gravity

	float Average[3] = { 1000.f, 0.f, 0.f };

	float At_Update[3];

	Velocity_At_Update(Average, 0.2f, 1.f, At_Update);

	Check(std::fabs(std::atan2(At_Update[1], At_Update[0]) - 0.1f) < 1e-4f && std::fabs(At_Update[2] + 80.f) < 1e-3f, "velocity at the end of his cycle");

	float Rising[3] = { 0.f, 0.f, 500.f };

	Velocity_At_Update(Rising, 0.1f, 0.f, At_Update);

	Check(At_Update[2] <= Motion_Jump_Speed + 1e-3f, "vertical speed capped at the jump impulse");

	// Turn rate: limits and sign rule

	// Forty-first round: the push per command is min(sv_airaccelerate * 250 * interval, 60), not 30

	Check(std::fabs(Turn_Rate_Limit(1300.f, Interval) * 57.29578f - 110.f) < 2.f, "air turn limit at 1300 u/s, sv_airaccelerate 10");

	Check(std::fabs(Turn_Rate_Limit(1300.f, Interval, 100.f) * 57.29578f - 264.f) < 3.f, "air turn limit at 1300 u/s, boost sv_airaccelerate 100");

	Check(std::fabs(Turn_Rate_Limit(1300.f, Interval, 24.f) - Turn_Rate_Limit(1300.f, Interval, 1000.f)) < 1e-4f, "the push stops growing at 60 (sv_airaccelerate 24)");

	{
		// The limiting push really keeps the speed: velocity + push at the chosen angle has the same length

		float Speed = 1250.f;

		float Push = 60.f;

		float Cosine = -Push / (2.f * Speed);

		float New_X = Speed + Push * Cosine;

		float New_Y = Push * std::sqrt(1.f - Cosine * Cosine);

		Check(std::fabs(std::hypot(New_X, New_Y) - Speed) < 0.01f, "limiting push keeps the speed");

		Check(std::fabs(std::atan2(New_Y, New_X) / Interval - Turn_Rate_Limit(Speed, Interval, 100.f)) < 1e-3f, "limit is that push's turn");
	}

	float Previous[3] = { 1000.f, 0.f, 0.f };

	float Current[3] = { 1000.f * std::cos(0.2f), 1000.f * std::sin(0.2f), 0.f };

	Check(std::fabs(Turn_Rate(Previous, Current, 0.2f) - 1.f) < 1e-3f, "measured turn rate");

	Check(Usable_Turn_Rate(1.f, -1.f, 1000.f, Interval) == 0.f, "zigzag goes straight");

	Check(Usable_Turn_Rate(5.f, 1.f, 1000.f, Interval) <= Turn_Rate_Limit(1000.f, Interval) + 1e-5f, "turn clamped to air acceleration");

	// No_Choke_Commands_Needed: 13 at 100 tick (the old fixed 8 left about 33 degrees)

	float Desync = 90.f;

	for (int Command = 0; Command != 8; Command += 1)
	{
		Desync = Converge_Desync(Desync, Interval);
	}

	std::printf("desync left after 8 sent commands: %.1f, commands to 15 degrees: %d\n", Desync, No_Choke_Commands_Needed(Interval));

	Check(Desync > 30.f && Desync < 36.f, "8 commands leave about 33 degrees");

	Check(No_Choke_Commands_Needed(Interval) == 13, "13 commands reach 15 degrees");

	// Will_Break_Fast on the log's cases: reed "choke 1, moved 13" with 21-tick cycles; a walker with short choke

	Check(Will_Break_Fast(13.f, 2, 21), "fast short update with long cycles breaks");

	Check(!Will_Break_Fast(5.f, 2, 21), "slow update does not");

	Check(!Will_Break_Fast(13.f, 2, 1), "no choking: never breaks");

	// Weighted safe point: a point covering the likely angles beats the main point covering one

	float Main = Record_Score_Weighted(3.f, 0.25f * 0.6f, 0, 0);

	float Safe = Record_Score_Weighted(1.f, 0.8f, 0, 0);

	Check(Safe > Main, "coverage-weighted safe point wins");

	Check(Record_Score_Weighted(3.f, 0.2f, 0, 0) > Record_Score_Weighted(0.f, 1.f, 1, 1), "newest update still beats an older one");

	std::printf("%d checks, %d failures\n", Checks, Failures);

	return Failures == 0 ? 0 : 1;
}
