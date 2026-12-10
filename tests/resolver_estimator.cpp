// Resolver_Estimator.hpp: heavier shrinkage and calmer exploration of the per-enemy angle estimate.
//
// Evidence (Release logs, 4144 record-path head-aimed shots, last 40% held out, Brier score): constant head rate
// 0.1852, previous estimate 0.1929, this estimate 0.1833. The simulation below reproduces the selection effect:
// enemies whose angle rates scatter around the logged pooled rates (0: 30.7%, 45: 29.4%, -90: 27.6%, 90: 25.6%,
// 135: 19.1%), shots in flight counted as misses until their result is back.
#include "../src/aim/Boost_Combat_Policy.hpp"
#include "../src/aim/Resolver_Estimator.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

static int Failures = 0;
static void Check(bool Condition, const char* Text)
{
	if (!Condition) { std::printf("FAILED: %s\n", Text); ++Failures; }
}

constexpr int Angle_Count = 5;
constexpr float Angles[Angle_Count] = { -90.f, 0.f, 45.f, 90.f, 135.f };
constexpr float Pooled[Angle_Count] = { .276f, .307f, .294f, .256f, .191f };

struct Generator
{
	std::uint32_t State;
	float Next()
	{
		State = State * 1664525u + 1013904223u;
		return (float)(State >> 8) / 16777216.f;
	}
};

using Score_Function = float (*)(float, float, float, float, float, float);

static float Old_Score(float Gs, float Gh, float Cs, float Ch, float Total, float Prior)
{
	return Boost_Combat_Policy::Resolver_Score(Gs, Gh, Cs, Ch, Total, Prior);
}

static float New_Score(float Gs, float Gh, float Cs, float Ch, float Total, float Prior)
{
	return Resolver_Shrunk_Score(Gs, Gh, Cs, Ch, Total, Prior);
}

// Expected head-hit chance per shot: the true rate of the chosen angle, summed (no sampling noise in the measure).
// Outcomes are sampled for learning. Three shots in flight at all times, counted as misses of their angle.
static float Run_Policy(Score_Function Score, int Enemies, int Shots, int In_Flight, float Scatter, std::uint32_t Seed)
{
	Generator Random{ Seed };
	double Reward = 0.0;
	for (int Enemy = 0; Enemy < Enemies; ++Enemy)
	{
		float Truth[Angle_Count];
		for (int Index = 0; Index < Angle_Count; ++Index)
		{
			const float Z = Random.Next() + Random.Next() + Random.Next() + Random.Next() - 2.f;
			Truth[Index] = std::fmin(std::fmax(Pooled[Index] * std::exp(Scatter * Z), .02f), .9f);
		}
		float Shots_At[Angle_Count] = {}, Hits_At[Angle_Count] = {};
		int Queue_Angle[8] = {}, Queue_Hit[8] = {}, Queue_Size = 0;
		for (int Shot = 0; Shot < Shots; ++Shot)
		{
			float Pending[Angle_Count] = {}, Total = 0.f;
			for (int Index = 0; Index < Queue_Size; ++Index) Pending[Queue_Angle[Index]] += 1.f;
			for (int Index = 0; Index < Angle_Count; ++Index) Total += Shots_At[Index] + Pending[Index];
			int Best = 0;
			float Best_Score = -1.f;
			for (int Index = 0; Index < Angle_Count; ++Index)
			{
				const float Value = Shots_At[Index] + Pending[Index];
				const float Result = Score(Value, Hits_At[Index], Value, Hits_At[Index], Total,
					Boost_Combat_Policy::Resolver_Angle_Prior(Angles[Index]));
				if (Result > Best_Score + 1e-4f) { Best_Score = Result; Best = Index; }
			}
			Reward += Truth[Best];
			Queue_Angle[Queue_Size] = Best;
			Queue_Hit[Queue_Size] = Random.Next() < Truth[Best] ? 1 : 0;
			++Queue_Size;
			if (Queue_Size > In_Flight)
			{
				Shots_At[Queue_Angle[0]] += 1.f;
				Hits_At[Queue_Angle[0]] += (float)Queue_Hit[0];
				for (int Index = 1; Index < Queue_Size; ++Index) { Queue_Angle[Index - 1] = Queue_Angle[Index]; Queue_Hit[Index - 1] = Queue_Hit[Index]; }
				--Queue_Size;
				float Sum = 0.f;
				for (int Index = 0; Index < Angle_Count; ++Index) Sum += Shots_At[Index];
				if (Sum > 40.f)
					for (int Index = 0; Index < Angle_Count; ++Index) { Shots_At[Index] *= .5f; Hits_At[Index] *= .5f; }
			}
		}
	}
	return (float)(Reward / ((double)Enemies * Shots));
}

int main()
{
	using Boost_Combat_Policy::Resolver_Angle_Prior;

	// Nothing known: every angle is worth its prior, in both estimators.
	for (int Index = 0; Index < Angle_Count; ++Index)
	{
		const float Prior = Resolver_Angle_Prior(Angles[Index]);
		Check(std::fabs(Resolver_Shrunk_Mean(0.f, 0.f, 0.f, 0.f, Prior) - Prior) < 1e-6f, "untried angle is worth its prior");
	}

	// Enough results still move the estimate: 20 head hits in 24 shots beat the best prior by a wide margin, and 0 in
	// 24 sits well under the worst prior.
	{
		const float Proven = Resolver_Shrunk_Mean(24.f, 20.f, 24.f, 20.f, Resolver_Angle_Prior(135.f));
		const float Dead = Resolver_Shrunk_Mean(24.f, 0.f, 24.f, 0.f, Resolver_Angle_Prior(0.f));
		Check(Proven > Resolver_Angle_Prior(0.f) + .2f, "a proven angle is rated far above the best prior");
		Check(Dead < Resolver_Angle_Prior(135.f) - .03f, "an angle that never hits falls below the worst prior");
	}

	// Two misses of the best-prior angle do not rank it below the worst untried one by mean (previous estimate: 0.071
	// against 0.116), and the exploration bonus stays under the gap between the best and worst priors.
	{
		const float After_Misses = Resolver_Shrunk_Mean(2.f, 0.f, 2.f, 0.f, Resolver_Angle_Prior(0.f));
		const float Old_After = Boost_Combat_Policy::Resolver_Mean(2.f, 0.f, 2.f, 0.f, Resolver_Angle_Prior(0.f));
		Check(After_Misses > Resolver_Angle_Prior(135.f), "two misses keep the best angle above an untried worst one");
		Check(Old_After < Resolver_Angle_Prior(135.f), "the previous estimate dropped it below");
		const float Bonus = Resolver_Shrunk_Score(0.f, 0.f, 0.f, 0.f, 20.f, .5f) - Resolver_Shrunk_Mean(0.f, 0.f, 0.f, 0.f, .5f);
		Check(Bonus > 0.f && Bonus < .12f, "exploration bonus of an untried angle is small");
	}

	// Degenerate inputs stay finite (the build uses /fp:fast: no NaN checks, so the arguments are kept in range).
	{
		const float Score = Resolver_Shrunk_Score(0.f, 0.f, 0.f, 0.f, -5.f, .2f);
		const std::uint32_t Bits = *reinterpret_cast<const std::uint32_t*>(&Score);
		Check((Bits & 0x7f800000u) != 0x7f800000u && Score > 0.f, "negative totals give a finite score");
	}

	// A burst of shots in flight (no result back yet) stays on the two best-prior angles. With the previous weights
	// the third shot was already at -90/90 and the fifth at 135.
	{
		auto Burst = [](Score_Function Score, int Length, int* Chosen)
		{
			float Pending[Angle_Count] = {};
			for (int Shot = 0; Shot < Length; ++Shot)
			{
				float Total = 0.f;
				for (int Index = 0; Index < Angle_Count; ++Index) Total += Pending[Index];
				int Best = 0;
				float Best_Score = -1.f;
				for (int Index = 0; Index < Angle_Count; ++Index)
				{
					const float Value = Score(Pending[Index], 0.f, Pending[Index], 0.f, Total,
						Resolver_Angle_Prior(Angles[Index]));
					if (Value > Best_Score + 1e-4f) { Best_Score = Value; Best = Index; }
				}
				Chosen[Shot] = Best;
				Pending[Best] += 1.f;
			}
		};
		int New_Burst[6], Old_Burst[6];
		Burst(New_Score, 6, New_Burst);
		Burst(Old_Score, 6, Old_Burst);
		int New_Worst = 0, Old_Worst = 0;
		for (int Shot = 0; Shot < 6; ++Shot)
		{
			New_Worst += New_Burst[Shot] == 4;
			Old_Worst += Old_Burst[Shot] == 4;
		}
		Check(New_Worst == 0, "a burst of six does not reach angle 135");
		Check(Old_Worst > 0, "the previous weights walked a burst to angle 135");
	}

	// Selection value over simulated enemies. The margin is below the measured gain at each setting.
	{
		constexpr int Enemies = 4000;
		const float Scatters[2] = { .30f, .45f };
		const int Pings[2] = { 1, 4 };
		for (float Scatter : Scatters)
		{
			for (int In_Flight : Pings)
			{
				const float Old_Rate = Run_Policy(Old_Score, Enemies, 120, In_Flight, Scatter, 12345u);
				const float New_Rate = Run_Policy(New_Score, Enemies, 120, In_Flight, Scatter, 12345u);
				std::printf("scatter %.2f in flight %d: previous %.4f, shrunk %.4f (%+.4f)\n", Scatter, In_Flight, Old_Rate,
					New_Rate, New_Rate - Old_Rate);
				Check(New_Rate > Old_Rate + .003f, "shrunk estimate raises the expected head-hit rate");
			}
		}
	}

	if (Failures == 0) std::puts("Resolver estimator: shrinkage keeps selection on informative angles");
	return Failures;
}
