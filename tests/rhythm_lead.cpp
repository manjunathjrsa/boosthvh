// r12.9.19 rhythm lead (Boost_Combat_Policy::Rhythm_Group_Ticks, Rhythm_Lead_Ticks)
#include "../src/aim/Boost_Combat_Policy.hpp"
#include <cmath>
#include <cstdio>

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

int main()
{
	using namespace Boost_Combat_Policy;

	unsigned __int8 History[32] = {};

	// Fewer than 5 groups: no rhythm
	for (int i = 0; i < 4; ++i) History[i] = 14;
	Check(Rhythm_Group_Ticks(History, 4) == 0, "four groups give no rhythm");
	Check(Rhythm_Group_Ticks(nullptr, 10) == 0, "no history gives no rhythm");

	// Median of the last five
	unsigned __int8 Ordered[5] = { 14, 2, 14, 13, 1 };
	for (int i = 0; i < 5; ++i) History[i] = Ordered[i];
	Check(Rhythm_Group_Ticks(History, 5) == 13, "median of 14 2 14 13 1 is 13");

	// The 1-2 tick packets count: three short of five make the rhythm short
	unsigned __int8 Short[5] = { 14, 1, 2, 14, 1 };
	for (int i = 0; i < 5; ++i) History[i] = Short[i];
	Check(Rhythm_Group_Ticks(History, 5) == 2, "short packets count in the median");

	// Only the newest five, across the ring's wrap
	for (int i = 0; i < 32; ++i) History[i] = 20;
	const int Count = 35; // newest at index 34 % 32 = 2, then 1, 0, 31, 30
	History[2] = 6; History[1] = 6; History[0] = 7; History[31] = 6; History[30] = 9;
	Check(Rhythm_Group_Ticks(History, Count) == 6, "newest five across the ring wrap");

	// Lead: the last whole group before the shot
	Check(Rhythm_Lead_Ticks(25, 0) == -1, "no rhythm, no lead");
	Check(Rhythm_Lead_Ticks(-1, 8) == -1, "negative elapsed, no lead");
	Check(Rhythm_Lead_Ticks(7, 8) == 0, "inside the first group: no new packet");
	Check(Rhythm_Lead_Ticks(8, 8) == 8, "exactly one group");
	Check(Rhythm_Lead_Ticks(25, 8) == 24, "three whole groups of 8 in 25");
	for (int Group = 1; Group <= 24; ++Group)
		for (int Elapsed = 0; Elapsed <= 64; ++Elapsed)
		{
			const int Lead = Rhythm_Lead_Ticks(Elapsed, Group);
			if (Lead < 0 || Lead > Elapsed || Lead % Group != 0 || Elapsed - Lead >= Group)
			{
				Check(false, "lead is the last whole group at or before the shot");
				Group = 25;
				break;
			}
		}

	// r12.9.21 phase hold: the fraction of his group elapsed at the shot, and the band the shot waits for
	Check(Rhythm_Phase(10.f, 2) == -1.f, "groups under 3 ticks have no phase");
	Check(Rhythm_Phase(-1.f, 6) == -1.f, "negative elapsed has no phase");
	Check(Rhythm_Phase(12.f, 6) == 0.f, "exactly two groups is the start of a group");
	Check(std::fabs(Rhythm_Phase(15.f, 6) - 0.5f) < 1e-5f, "three ticks into a group of six is 0.5");
	Check(std::fabs(Rhythm_Phase(5.99f, 6) - 0.9983f) < 1e-3f, "just before the next packet is near 1");
	Check(Rhythm_Phase(6.f - 0.0004f, 6) < 0.01f, "a hair under a group boundary counts as its start (replay's +0.001)");
	Check(!Rhythm_Phase_Bad(-1.f), "no rhythm is never held");
	Check(Rhythm_Phase_Bad(0.f) && Rhythm_Phase_Bad(0.29f), "start of the group is held");
	Check(!Rhythm_Phase_Bad(0.30f) && !Rhythm_Phase_Bad(0.5f) && !Rhythm_Phase_Bad(0.74f), "the middle fires");
	Check(Rhythm_Phase_Bad(0.75f) && Rhythm_Phase_Bad(0.99f), "end of the group is held");
	Check(std::fabs(Rhythm_Phase_Budget(6, .01f) - 0.036f) < 1e-5f, "budget is 0.6 of a group of six (36 ms)");
	Check(Rhythm_Phase(20.f, 9) == -1.f && Rhythm_Phase_Budget(9, .01f) == 0.f, "groups over 8 ticks are never held");
	Check(Rhythm_Phase_Budget(2, .01f) == 0.f && Rhythm_Phase_Budget(6, 0.f) == 0.f, "no group or no interval, no wait");
	// From any bad phase of a group of 5+ ticks, waiting out the budget one tick at a time reaches the band
	for (int Group = 5; Group <= Phase_Maximum_Group; ++Group)
	{
		const float Interval = .01f;
		const int Budget_Ticks = static_cast<int>(Rhythm_Phase_Budget(Group, Interval) / Interval + 0.5f);
		for (int Start = 0; Start != Group * 10; ++Start)
		{
			const float Elapsed = Start * 0.1f;
			if (!Rhythm_Phase_Bad(Rhythm_Phase(Elapsed, Group))) continue;
			bool Entered = false;
			for (int Wait = 1; Wait <= Budget_Ticks && !Entered; ++Wait)
				Entered = !Rhythm_Phase_Bad(Rhythm_Phase(Elapsed + Wait, Group));
			if (!Entered) { Check(false, "a held shot reaches the band within its budget"); Group = 99; break; }
		}
	}

	// r12.9.26 steady-turn hold: hold while the turn change is at least 8 deg/s + 40 deg/s per second waited
	{
		const float Degree = 1.f / 57.29578f;
		Check(Steady_Turn_Budget(1.0f, 1.0f, 1280.f) == 0.f, "a steady turn fires at once");
		Check(Steady_Turn_Budget(1.0f, 1.0f + 7.f * Degree, 1280.f) == 0.f, "a change under 8 deg/s fires at once");
		Check(std::fabs(Steady_Turn_Budget(0.f, 28.f * Degree, 1280.f) - 0.5f) < 1e-4f, "28 deg/s waits 0.5 s (8 + 40 * 0.5)");
		Check(std::fabs(Steady_Turn_Budget(28.f * Degree, 0.f, 1280.f) - 0.5f) < 1e-4f, "the sign of the change does not matter");
		Check(Steady_Turn_Budget(3.f, -3.f, 1280.f) == Steady_Turn_Maximum_Wait, "a wild turn waits at most 0.75 s");
		Check(Steady_Turn_Budget(0.f, 3.f, 299.f) == 0.f, "a slow target is never held");
		Check(Steady_Turn_Budget(NAN, 0.f, 1280.f) == 0.f && Steady_Turn_Budget(0.f, NAN, 1280.f) == 0.f && Steady_Turn_Budget(0.f, 1.f, NAN) == 0.f, "no valid turn or speed, no wait");
		// The relaxing rule: after waiting w seconds a change C fires exactly when C < 8 + 40 w
		for (int Change = 0; Change <= 60; Change += 3)
			for (int Wait_Ms = 0; Wait_Ms <= 800; Wait_Ms += 50)
			{
				const float Waited = Wait_Ms * 0.001f;
				const bool Held = Waited + 0.00001f < Steady_Turn_Budget(0.f, Change * Degree, 1280.f);
				const bool Expected = Change >= 8.f + 40.f * Waited + 1e-3f && Waited < Steady_Turn_Maximum_Wait;
				if (Held != Expected && std::fabs(Change - 8.f - 40.f * Waited) > 0.01f) { Check(false, "hold matches 8 + 40 * wait"); Change = 99; break; }
			}
	}

	// Phase 1 clean movement-cycle rhythm: ignores mixed 1-2 tick shot packets when >= 3 movement packets appear in the last 8 updates
	{
		unsigned __int8 Mixed[32]{};
		const unsigned __int8 Sequence[8] = { 6, 1, 6, 2, 5, 1, 6, 5 };
		for (int i = 0; i < 8; ++i) Mixed[i] = Sequence[i];
		Check(Rhythm_Movement_Group_Ticks(Mixed, 8) == 6, "mixed shot packets ignored when >=3 movement packets exist");

		// Ring-wrap check across Cycle_History_Size (32)
		unsigned __int8 Wrapped[32]{};
		for (int i = 0; i < 36; ++i) Wrapped[i % 32] = 1;
		const int Count = 36;
		Wrapped[(Count - 1) % 32] = 1;
		Wrapped[(Count - 2) % 32] = 7;
		Wrapped[(Count - 3) % 32] = 2;
		Wrapped[(Count - 4) % 32] = 6;
		Wrapped[(Count - 5) % 32] = 6;
		Check(Rhythm_Movement_Group_Ticks(Wrapped, Count) == 6, "movement rhythm handles ring wrap");

		// Fallback when < 3 long packets in last 8 updates
		unsigned __int8 Mostly_Short[32]{};
		const unsigned __int8 Short_Seq[8] = { 1, 6, 2, 1, 2, 5, 1, 2 };
		for (int i = 0; i < 8; ++i) Mostly_Short[i] = Short_Seq[i];
		Check(Rhythm_Movement_Group_Ticks(Mostly_Short, 8) == 2, "falls back to raw median when <3 movement packets");
	}

std::printf("%d checks, %d failures\n", Checks, Failures);
	return Failures;
}
