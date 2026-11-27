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
// v7.6.35 adds guarded +8/+12 boundary hypotheses. Replay now delays learning
// until the grading update actually arrived; see arrival_feedback_replay.cpp.

// All elapsed hypotheses share the same renewal process. Build it once per
// graded shot, then query packet counts at each elapsed time. This is not a
// world-trace cache; it avoids repeating identical probability convolutions.
struct Arrival_Count_Kernel {
    static constexpr int Maximum = Boost_Combat_Policy::Arrival_Maximum_Ticks;
    static constexpr int Cycle = Boost_Combat_Policy::Arrival_Maximum_Cycle;
    float First[Cycle + 1]{}, Survive[Maximum + 1]{}, Arrival[9][Maximum + 1]{};
    int Extent = 0;
    Arrival_Count_Kernel(const float* cycle, float age, float sigma, int extent) {
        Extent = std::clamp(extent, 0, Maximum);
        sigma = (std::max)(sigma, .25f);
        float total = 0.f;
        for (int length = 1; length <= Cycle; ++length) {
            First[length] = cycle[length] * Boost_Combat_Policy::Normal_Cdf((length-age)/sigma);
            total += First[length];
        }
        if (total <= 1e-9f) {
            for (int length = 1; length <= Cycle; ++length) First[length] = 1.f/Cycle;
            total = 1.f;
        }
        for (int length = 1; length <= Cycle; ++length) First[length] /= total;
        for (int age_tick = 0; age_tick <= Extent; ++age_tick)
            for (int length = age_tick+1; length <= Cycle; ++length) Survive[age_tick] += cycle[length];
        for (int tick = 1; tick <= Extent && tick <= Cycle; ++tick) Arrival[1][tick] = First[tick];
        for (int row = 2; row <= 8; ++row) {
            for (int tick = 1; tick <= Extent; ++tick)
                for (int length = 1; length <= Cycle && length < tick; ++length)
                    Arrival[row][tick] += Arrival[row-1][tick-length] * cycle[length];
            if (row == 8)
                for (int tick = 1; tick <= Extent; ++tick) {
                    float sum = 0.f;
                    for (int length = 1; length <= Cycle && length < tick; ++length)
                        sum += Arrival[8][tick-length] * cycle[length];
                    Arrival[8][tick] += sum;
                }
        }
    }
    void Counts(int elapsed, float* counts) const {
        const int end = std::clamp(elapsed, 0, Extent);
        for (int row = 0; row < 9; ++row) counts[row] = 0.f;
        for (int length = end+1; length <= Cycle; ++length) counts[0] += First[length];
        float total = counts[0];
        for (int tick = 1; tick <= end; ++tick) {
            float sum = 0.f;
            for (int row = 1; row <= 8; ++row) {
                const float part = Arrival[row][tick] * Survive[end-tick];
                counts[row] += part; sum += part;
            }
            total += sum;
        }
        if (total > 1e-9f) for (int row = 0; row < 9; ++row) counts[row] /= total;
    }
};

struct Arrival_Calibration
{
	static constexpr int Shifts = 7;
    static constexpr int Offset[Shifts] = {0, 1, 2, 3, 4, 8, 12};

	static constexpr float Decay = 0.8f;

	static constexpr int Minimum_Checks = 3;

	float Score[Shifts] = {};

	int Checks = 0;
    unsigned int Boundary_Under_History = 0;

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

		for (int Index = 1; Index < 5; Index += 1)
		{
			if (Score[Index] > Score[Best])
			{
				Best = Index;
			}
		}

        // Extend only after the ordinary bank repeatedly saturates at +4.
        // Two distant hypotheses cost less than a dense twelve-tick search.
        if (Best == 4 && Checks >= 6 && Score[4] - Score[0] > 2.f
            && __builtin_popcount(Boundary_Under_History & 15u) >= 3) {
            for (int Index = 5; Index < Shifts; ++Index) {
                if (Score[Index] > Score[Best] + 1.f) Best = Index;
            }
        }
        return Offset[Best];
	}

	// Log-score lead of the applied shift over no shift (0 when none is applied)
	float Margin() const
	{
        const int shift = Shift();
        for (int index = 0; index < Shifts; ++index)
            if (Offset[index] == shift) return Score[index] - Score[0];
        return 0.f;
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

        const Arrival_Count_Kernel kernel(Cycle_Chance, Age_Ticks, Sigma_Ticks, Elapsed_Ticks + Offset[Shifts-1]);
		for (int Index = 0; Index < Shifts; Index += 1)
		{
            float counts[9]; kernel.Counts(Elapsed_Ticks + Offset[Index], counts);
            const float Chance = counts[(std::min)(Real_Packets,8)];
            if (Index == 4) {
                int boundary_mode = 0;
                for (int count = 1; count < 9; ++count)
                    if (counts[count] > counts[boundary_mode]) boundary_mode = count;
                Boundary_Under_History = ((Boundary_Under_History << 1)
                    | ((std::min)(Real_Packets,8) > boundary_mode ? 1u : 0u)) & 15u;
            }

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
