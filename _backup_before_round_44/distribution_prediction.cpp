// Forty-third round: Extrapolate_Mode 2 (Boost_Combat_Policy: Cycle_Distribution, Last_Arrival, Mixture_Hit,
// Mixture_Best_Aim) against the old single guess (Packet_Phase), in a synthetic duel shaped like the 20 Nov log:
// an enemy at 870 u/s with a random choke of 1-22 ticks per group, his path off by the measured spread (along 11%,
// sideways 20% of the distance covered, up 3 units), my shot reaching the server 25-35 ticks after his update.
// The world here is the model's own (same error shape), so this measures the method, not the game.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

#include "../Boost_Combat_Policy.hpp"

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

int main()
{
	// Distribution sums to 1 and puts a fixed rhythm where it belongs

	{
		unsigned __int8 History[32];

		for (int Index = 0; Index != 32; Index += 1)
		{
			History[Index] = 10;
		}

		float C[Arrival_Maximum_Cycle + 1];

		Cycle_Distribution(History, 32, C);

		float Sum = 0.f;

		for (int Length = 1; Length <= Arrival_Maximum_Cycle; Length += 1)
		{
			Sum += C[Length];
		}

		Check(std::fabs(Sum - 1.f) < 1e-4f, "cycle distribution sums to 1");

		Check(C[10] > 0.6f, "a steady 10-tick rhythm is mostly 10");

		float Last[Arrival_Maximum_Ticks + 1];

		float Packets[9];

		Last_Arrival(C, 3.f, 0.5f, 25, Last, Packets);

		float Total = 0.f;

		int Best = 0;

		for (int Tick = 0; Tick <= 25; Tick += 1)
		{
			Total += Last[Tick];

			if (Last[Tick] > Last[Best])
			{
				Best = Tick;
			}
		}

		Check(std::fabs(Total - 1.f) < 1e-3f, "last arrival sums to 1");

		Check(Best >= 19 && Best <= 21, "steady 10 ticks, 25 elapsed: last packet at about 20");

		Check(Packets[2] > 0.5f, "steady 10 ticks, 25 elapsed: two packets");

		// Seen 12 ticks ago and still nothing: the first one can't be under 12

		Last_Arrival(C, 12.f, 0.5f, 25, Last, Packets);

		Check(Last[10] < 0.05f, "a packet that would already be here is ruled out");
	}

	// Simulate_Motion's Path: every tick of a free flight, and the ticks after a landing on a floor at z = 0

	{
		float Start[3] = { 0.f, 0.f, 100.f };

		float Velocity[3] = { 800.f, 0.f, 0.f };

		float End[3];

		float Path[41][3];

		auto Free = [](float*, float*, Motion_Trace_Result* Result) -> void
		{
			Result->Fraction = 1.f;
		};

		Simulate_Motion(Start, Velocity, 0.f, 0.3f, 0.01f, Free, End, Path, 41);

		Check(std::fabs(Path[0][0]) < 1e-3f && std::fabs(Path[10][0] - 80.f) < 0.5f && std::fabs(Path[30][0] - 240.f) < 0.5f, "path: 8 units per tick");

		Check(std::fabs(Path[30][2] - (100.f - 0.5f * 800.f * 0.09f)) < 1.f, "path: gravity");

		Check(std::fabs(Path[40][0] - Path[30][0]) < 1e-3f, "path: ticks past the end repeat the last position");

		auto Floor = [](float* From, float* To, Motion_Trace_Result* Result) -> void
		{
			Result->Fraction = 1.f;

			Result->Start_Solid = 0;

			if (To[2] < 2.f && From[2] >= 2.f)
			{
				Result->Fraction = (From[2] - 2.f) / (From[2] - To[2]);

				Result->Normal[0] = 0.f;

				Result->Normal[1] = 0.f;

				Result->Normal[2] = 1.f;
			}
		};

		float Low[3] = { 0.f, 0.f, 10.f };

		float Falling[3] = { 800.f, 0.f, -300.f };

		int Flags = Simulate_Motion(Low, Falling, 0.f, 0.3f, 0.01f, Floor, End, Path, 31);

		bool Above = true;

		bool Forward = true;

		for (int Tick = 1; Tick <= 30; Tick += 1)
		{
			Above = Above && Path[Tick][2] > -1.f;

			Forward = Forward && Path[Tick][0] >= Path[Tick - 1][0] - 1e-3f;
		}

		Check((Flags & Motion_Landed) != 0 && Above && Forward, "path: a bhop landing stays above the floor and keeps going");
	}

	// Mixture_Hit: one sure hypothesis right on the ray is a hit; one far off the ray is not

	{
		float Head[1][3] = { { 500.f, 0.f, 60.f } };

		float Travel[1] = { 0.f };

		float Probability[1] = { 1.f };

		float Eye[3] = { 0.f, 0.f, 60.f };

		float Motion[3] = { 0.f, 1.f, 0.f };

		Check(Mixture_Hit(Head, Travel, Probability, 1, Eye, Head[0], Motion, 4.5f) > 0.6f, "a sure head on the ray hits");

		float Off[3] = { 500.f, 30.f, 60.f };

		Check(Mixture_Hit(Head, Travel, Probability, 1, Eye, Off, Motion, 4.5f) < 0.01f, "30 units off misses");
	}

	// The duel

	std::mt19937 Random(7);

	std::uniform_real_distribution<float> Unit(0.f, 1.f);

	std::normal_distribution<float> Normal(0.f, 1.f);

	const float Interval = 0.01f;

	const float Speed = 870.f;

	const float Radius = 4.5f;

	const int Trials = 20000;

	double Old_Hits = 0.0, Old_Shots = 0.0, New_Hits = 0.0, New_Shots = 0.0, New_Expected = 0.0, Old_Any_Hits = 0.0;

	const float Thresholds[3] = { 0.08f, 0.10f, 0.12f };

	double Gate_Shots[3] = {}, Gate_Hits[3] = {};

	for (int Trial = 0; Trial != Trials; Trial += 1)
	{
		// His groups: 1-22 ticks at random; 32 of them seen

		unsigned __int8 History[32];

		double Long_Sum = 0.0, Long_Count = 0.0;

		for (int Index = 0; Index != 32; Index += 1)
		{
			History[Index] = (unsigned __int8)(1 + Random() % 22);

			if (History[Index] >= 3)
			{
				Long_Sum += History[Index];

				Long_Count += 1.0;
			}
		}

		// The old cycle: mean and deviation of the groups of 3+ ticks

		float Old_Mean = (float)(Long_Sum / (std::max)(Long_Count, 1.0));

		double Deviation = 0.0;

		for (int Index = 0; Index != 32; Index += 1)
		{
			if (History[Index] >= 3)
			{
				Deviation += std::fabs(History[Index] - Old_Mean);
			}
		}

		float Old_Deviation = (float)(Deviation / (std::max)(Long_Count, 1.0));

		// The truth: his next groups after the update, and how far the server ran him before my shot

		int Elapsed = 25 + (int)(Random() % 11);

		int Age = (int)(Random() % 8);

		int Time = 0, Last_Packet = 0, Packets = 0;

		// The first group must not have reached me yet (longer than Age)

		int Group = 0;

		do
		{
			Group = 1 + (int)(Random() % 22);
		} while (Group <= Age);

		while (Time + Group <= Elapsed)
		{
			Time += Group;

			Last_Packet = Time;

			Packets += 1;

			Group = 1 + (int)(Random() % 22);
		}

		// Geometry: I am 600 units away, seeing his motion at a random angle

		float View = Unit(Random) * 6.2831853f;

		float Eye[3] = { -600.f * std::cos(View), -600.f * std::sin(View), 64.f };

		float Motion[3] = { 1.f, 0.f, 0.f };

		// His real head: the straight path plus the path error of his true lead

		float Covered = Speed * Last_Packet * Interval;

		float Real_Head[3] =
		{
			Covered + Normal(Random) * (Path_Sigma_Floor + Path_Sigma_Along * Covered),
			Normal(Random) * (Path_Sigma_Floor + Path_Sigma_Side * Covered),
			64.f + Normal(Random) * Path_Sigma_Up
		};

		auto Hits = [&](const float* Aim) -> bool
		{
			float Ray[3] = { Aim[0] - Eye[0], Aim[1] - Eye[1], Aim[2] - Eye[2] };

			float Length = std::sqrt(Ray[0] * Ray[0] + Ray[1] * Ray[1] + Ray[2] * Ray[2]);

			float To[3] = { Real_Head[0] - Eye[0], Real_Head[1] - Eye[1], Real_Head[2] - Eye[2] };

			float Along = (To[0] * Ray[0] + To[1] * Ray[1] + To[2] * Ray[2]) / Length;

			float Off[3] = { To[0] - Ray[0] / Length * Along, To[1] - Ray[1] / Length * Along, To[2] - Ray[2] / Length * Along };

			return Off[0] * Off[0] + Off[1] * Off[1] + Off[2] * Off[2] <= Radius * Radius;
		};

		// Old: the most likely whole number of his cycles, fired when 75% sure (Extrapolate_Minimum_Confidence)

		{
			float Cycle = Old_Mean * Interval;

			Packet_Phase_Result Phase = Packet_Phase(Elapsed * Interval, Age * Interval, Cycle, Packet_Sigma_Cycle(Old_Deviation, Interval), Packet_Sigma_Net(Interval));

			// As it behaved in the game (its confidence was overstated, so it fired): every moment

			{
				float Any_Aim[3] = { Speed * Phase.Cycles * Cycle, 0.f, 64.f };

				Old_Any_Hits += Hits(Any_Aim) ? 1.0 : 0.0;
			}

			if (Phase.Confidence >= 0.75f)
			{
				float Lead = Phase.Cycles * Cycle;

				float Aim[3] = { Speed * Lead, 0.f, 64.f };

				Old_Shots += 1.0;

				Old_Hits += Hits(Aim) ? 1.0 : 0.0;
			}
		}

		// New: the distribution, fired when the best aim point has a 5% chance or more

		{
			float C[Arrival_Maximum_Cycle + 1];

			Cycle_Distribution(History, 32, C);

			float Last[Arrival_Maximum_Ticks + 1];

			Last_Arrival(C, (float)Age, 0.5f, Elapsed, Last);

			float Head[Arrival_Maximum_Ticks + 1][3];

			float Travel[Arrival_Maximum_Ticks + 1];

			for (int Tick = 0; Tick <= Elapsed; Tick += 1)
			{
				Travel[Tick] = Speed * Tick * Interval;

				Head[Tick][0] = Travel[Tick];

				Head[Tick][1] = 0.f;

				Head[Tick][2] = 64.f;
			}

			float Aim[3];

			float Chance = Mixture_Best_Aim(Head, Travel, Last, Elapsed + 1, Eye, Motion, Radius, Aim);

			for (int Gate = 0; Gate != 3; Gate += 1)
			{
				if (Chance >= Thresholds[Gate])
				{
					Gate_Shots[Gate] += 1.0;

					Gate_Hits[Gate] += Hits(Aim) ? 1.0 : 0.0;
				}
			}

			if (Chance >= 0.05f)
			{
				New_Shots += 1.0;

				New_Expected += Chance;

				New_Hits += Hits(Aim) ? 1.0 : 0.0;
			}
		}
	}

	std::printf("duel, %d moments: old fires %5.1f%% of them, head %4.1f%% per shot, %4.2f heads per 100 moments\n", Trials, 100.0 * Old_Shots / Trials, 100.0 * Old_Hits / (std::max)(Old_Shots, 1.0), 100.0 * Old_Hits / Trials);

	std::printf("duel, %d moments: new fires %5.1f%% of them, head %4.1f%% per shot (it expected %4.1f%%), %4.2f heads per 100 moments\n", Trials, 100.0 * New_Shots / Trials, 100.0 * New_Hits / (std::max)(New_Shots, 1.0), 100.0 * New_Expected / (std::max)(New_Shots, 1.0), 100.0 * New_Hits / Trials);

	std::printf("duel: old firing at every moment (as in the game): head %4.1f%% per shot\n", 100.0 * Old_Any_Hits / Trials);

	for (int Gate = 0; Gate != 3; Gate += 1)
	{
		std::printf("duel: new with Extrapolate_Minimum_Hit %.2f: fires %5.1f%%, head %4.1f%% per shot\n", Thresholds[Gate], 100.0 * Gate_Shots[Gate] / Trials, 100.0 * Gate_Hits[Gate] / (std::max)(Gate_Shots[Gate], 1.0));
	}

	// What the method can claim here: at least as good per shot as the old guess fired at every moment, and its own
	// estimate within 1.5 points of what it hits. (First run: old 5.0%, new 5.7% at 0.05, expected 6.1%. The path
	// noise, not the timing, sets the ceiling: about 40 units sideways over a 200-unit lead against a 4.5 head.)

	Check(New_Hits / (std::max)(New_Shots, 1.0) >= Old_Any_Hits / Trials, "new hits at least as often per shot as the old guess at every moment");

	Check(std::fabs(New_Expected - New_Hits) / (std::max)(New_Shots, 1.0) < 0.015, "new estimate is calibrated");

	std::printf("%d checks, %d failures\n", Checks, Failures);

	return Failures != 0;
}
