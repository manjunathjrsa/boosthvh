#pragma once

#include <algorithm>
#include <cmath>
#include "../aim/Boost_Combat_Policy.hpp"
#include "../aim/Combat_Angles.hpp"

// v7.6.33: a per-opponent shift of the elapsed ticks the packet-arrival model (Extrapolate_Mode 2,
// Boost_Combat_Policy::Last_Arrival) is evaluated at.
//
// The renewal model under-counts his packets before my shot runs. Over 3,826 graded forecast shots in all logs
// to 27 Nov (v7.6.1 sessions excluded), the mean predicted count was 2.69 against 3.09 observed; when the model's
// likeliest count was 0 it was right 41 of 138 times. In the v7.6.32 session (reed, NIGHT1717: 22-tick groups
// broken by 1-9 tick packets while fighting) it predicted 1.72 against 2.45, and 0 of 41 zero-lead shots found
// him where the model expected. A recency change of the group distribution did not fix it (0.65: count right
// 53.7% against 51.9%, log loss 1.516 against 1.504).
//
// Each graded forecast shot scores the packet count it found under shifts of 0..4 ticks, from the inputs the model
// had at fire time. The shift with the best decayed log score is used from the third graded shot on; shift 0 wins
// ties. Prequential replay of those 3,826 shots (each scored before it was learned from): log loss 1.504 -> 1.380,
// likeliest count right 51.9% -> 53.9%; 27 Nov sessions 2.060 -> 1.827. Every forecast shot is graded
// (Arrival_Grader below): learning only from the one-at-a-time PREDICT CHECK (the first shot of each burst, 726-1,465
// of the 3,826) reached log loss 1.42-1.45 and left the likeliest count at 50.9-52.1%. This calibrates the client's model
// against the client's own grading (simulation times against my tickbase); it is not a server measurement, and
// a better packet count does not by itself mean more head hits.

struct Arrival_Calibration
{
	static constexpr int Shifts = 5;

	static constexpr float Decay = 0.8f;

	static constexpr int Minimum_Checks = 3;

	float Score[Shifts] = {};

	int Checks = 0;

	void Reset()
	{
		*this = {};
	}

	int Shift() const
	{
		if (Checks < Minimum_Checks)
		{
			return 0;
		}

		int Best = 0;

		for (int Index = 1; Index < Shifts; Index += 1)
		{
			if (Score[Index] > Score[Best])
			{
				Best = Index;
			}
		}

		return Best;
	}

	// Log-score lead of the applied shift over no shift (0 when none is applied)
	float Margin() const
	{
		return Score[Shift()] - Score[0];
	}

	// The chance of exactly Packets of his packets (8 = 8 or more) under the model at Elapsed_Ticks
	static float Packet_Chance(const float* Cycle_Chance, float Age_Ticks, float Sigma_Ticks, int Elapsed_Ticks, int Packets)
	{
		float Last[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

		float Counts[9];

		Boost_Combat_Policy::Last_Arrival(Cycle_Chance, Age_Ticks, Sigma_Ticks,
			(std::clamp)(Elapsed_Ticks, 0, Boost_Combat_Policy::Arrival_Maximum_Ticks), Last, Counts);

		return Counts[(std::clamp)(Packets, 0, 8)];
	}

	// Elapsed_Ticks: unshifted, as the model computed it at fire time. Real_Packets: what the grading counted.
	void Observe(const float* Cycle_Chance, float Age_Ticks, float Sigma_Ticks, int Elapsed_Ticks, int Real_Packets)
	{
		if (Elapsed_Ticks < 1 || Elapsed_Ticks > Boost_Combat_Policy::Arrival_Maximum_Ticks || Real_Packets < 0
			|| !Combat_Angle_Finite(Age_Ticks) || !Combat_Angle_Finite(Sigma_Ticks) || Age_Ticks<0.f || Sigma_Ticks<0.f)
		{
			return;
		}

		for (int Index = 0; Index < Shifts; Index += 1)
		{
			const float Chance = Packet_Chance(Cycle_Chance, Age_Ticks, Sigma_Ticks, Elapsed_Ticks + Index, Real_Packets);

			Score[Index] = Score[Index] * Decay + std::log((std::max)(Chance, 1e-4f));
		}

		Checks += 1;
	}
};

// Every forecast shot's packet count, graded when his first update past the shot's server time arrives. Same rule as
// the PREDICT CHECK (Post_Data_Update.hpp): accepted updates with a simulation time up to my shot's server time
// count, a later one ends the grading; nothing is graded after 1.5 s.

struct Arrival_Grader
{
	struct Pending
	{
		bool Active;

		float Fire_Real_Time, Base_Simulation_Time, Last_Simulation_Time, Shot_Server_Time, Age_Ticks, Sigma_Ticks;

		int Elapsed_Ticks, Packets;

		float Cycle[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1];
	};

	static constexpr int Capacity = 8;

	Pending Ring[Capacity] = {};

	int Next = 0;

	void Reset()
	{
		*this = {};
	}

	int Open() const
	{
		int Count = 0;

		for (const Pending& Shot : Ring)
		{
			Count += Shot.Active;
		}

		return Count;
	}

	void Add(const float* Cycle_Chance, float Age_Ticks, float Sigma_Ticks, int Elapsed_Ticks, float Base_Simulation_Time, float Shot_Server_Time, float Real_Time)
	{
		Pending& Shot = Ring[Next];

		Next = (Next + 1) % Capacity;

		Shot = {};

		for (int Length = 0; Length <= Boost_Combat_Policy::Arrival_Maximum_Cycle; Length += 1)
		{
			Shot.Cycle[Length] = Cycle_Chance[Length];
		}

		Shot.Age_Ticks = Age_Ticks;

		Shot.Sigma_Ticks = Sigma_Ticks;

		Shot.Elapsed_Ticks = Elapsed_Ticks;

		Shot.Base_Simulation_Time = Shot.Last_Simulation_Time = Base_Simulation_Time;

		Shot.Shot_Server_Time = Shot_Server_Time;

		Shot.Fire_Real_Time = Real_Time;

		Shot.Active = true;
	}

	// Each accepted update of him; returns how many shots it graded
	int On_Update(float Simulation_Time, float Real_Time, Arrival_Calibration& Calibration)
	{
		int Graded = 0;

		for (Pending& Shot : Ring)
		{
			if (!Shot.Active)
			{
				continue;
			}

			if (Real_Time - Shot.Fire_Real_Time > 1.5f || Real_Time < Shot.Fire_Real_Time)
			{
				Shot.Active = false;

				continue;
			}

			if (Simulation_Time <= Shot.Last_Simulation_Time)
			{
				continue;
			}

			if (Simulation_Time <= Shot.Shot_Server_Time + 0.0005f)
			{
				Shot.Packets += 1;

				Shot.Last_Simulation_Time = Simulation_Time;

				continue;
			}

			Calibration.Observe(Shot.Cycle, Shot.Age_Ticks, Shot.Sigma_Ticks, Shot.Elapsed_Ticks, Shot.Packets);

			Shot.Active = false;

			Graded += 1;
		}

		return Graded;
	}
};
