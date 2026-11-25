// Offline check of the Desync choked yaw (Anti_Bruteforce.hpp, Desync_Choked_Offset) against the server's animation
// code, base_playeranimstate.cpp of the 2007 SDK: ComputePoseParam_BodyYaw (moving branch, 9-way legs: goal feet yaw =
// eye yaw of that command) and ConvergeAngles (mp_feetyawrate 720, max body yaw 90, FADE_TURN_DEGREES 45), run once
// per user command with frametime = one tick.
//
// Build: clang++ -std=c++17 -O2 tests/anti_aim_desync.cpp -o anti_aim_desync.exe

#include <algorithm>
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

static float Angle_Normalize(float Angle)
{
	Angle = std::fmod(Angle, 360.f);

	if (Angle > 180.f)
	{
		Angle -= 360.f;
	}

	if (Angle < -180.f)
	{
		Angle += 360.f;
	}

	return Angle;
}

// ConvergeAngles, as in the SDK

static void Converge_Angles(float Goal, float Rate, float Gap, float Time, float& Current)
{
	float Difference = Angle_Normalize(Goal - Current);

	float Absolute = std::fabs(Difference);

	float Scale = 1.f;

	if (Absolute <= 45.f)
	{
		Scale = std::clamp(Absolute / 45.f, 0.01f, 1.f);
	}

	float Move = Rate * Time * Scale;

	if (Absolute > Gap)
	{
		Move = Absolute - Gap;
	}

	if (Absolute < Move)
	{
		Current = Goal;
	}
	else
	{
		Current += Difference > 0.f ? Move : -Move;
	}

	Current = Angle_Normalize(Current);
}

// The old rule (before the twenty-third round): every choked command at the same offset

static float Old_Offset(float Desync, float Interval)
{
	float Step = 720.f * Interval;

	float Amount = std::clamp(std::fabs(Desync), 0.f, 90.f);

	float Offset;

	if (Amount > 90.f - Step)
	{
		Offset = 150.f;
	}
	else
	{
		Offset = Amount + Step;

		if (Offset < 45.f)
		{
			Offset = Amount / (1.f - Step / 45.f);
		}
	}

	return std::copysign(Offset, Desync);
}

// The new rule: keep identical to Desync_Choked_Offset in Anti_Bruteforce.hpp

static float New_Offset(float Desync, float Interval, int Choked_Index)
{
	float Step = 720.f * Interval;

	float Amount = std::clamp(std::fabs(Desync), 0.f, 90.f);

	float Offset;

	if (Amount > 90.f - Step)
	{
		if (Choked_Index == 0)
		{
			Offset = 75.f;
		}
		else if (Choked_Index == 1)
		{
			Offset = 150.f;
		}
		else if (Choked_Index == 2)
		{
			Offset = 200.f;
		}
		else
		{
			Offset = 150.f;
		}
	}
	else
	{
		Offset = Amount + Step;

		if (Offset < 45.f)
		{
			Offset = Amount / (1.f - Step / 45.f);
		}
	}

	return std::copysign(Offset, Desync);
}

// One packet group: Choked commands at the choked yaw, then the sent one at the eye yaw. Returns the feet yaw relative
// to the sent eye yaw after the sent command (what the lag compensation record and the enemies' bullets see).

static float Run_Group(float& Feet, float Eye, float Desync, int Choked, bool New_Rule, float Interval, float Eye_Drift)
{
	for (int Index = 0; Index != Choked; Index += 1)
	{
		float Choked_Eye = Eye + Eye_Drift * Index + (New_Rule ? New_Offset(Desync, Interval, Index) : Old_Offset(Desync, Interval));

		Converge_Angles(Angle_Normalize(Choked_Eye), 720.f, 90.f, Interval, Feet);
	}

	float Sent_Eye = Eye + Eye_Drift * Choked;

	Converge_Angles(Angle_Normalize(Sent_Eye), 720.f, 90.f, Interval, Feet);

	return Angle_Normalize(Feet - Sent_Eye);
}

int main()
{
	const float Interval = 0.01f;

	// 1. The bug: the old rule never flips sides with a short choke. From -90 to +90 the feet go the long way round
	// (the 150 offset is 240 degrees away from the old feet, normalized to -120) and the sent command snaps them back.

	int Old_Minimum_Flip = 0;

	for (int Choked = 1; Choked <= 21; Choked += 1)
	{
		float Feet = -90.f;

		float Result = Run_Group(Feet, 0.f, 90.f, Choked, false, Interval, 0.f);

		std::printf("old rule, -90 -> +90, %2d choked: feet %+7.2f\n", Choked, Result);

		if (Old_Minimum_Flip == 0 && Result > 89.f)
		{
			Old_Minimum_Flip = Choked;
		}
	}

	Check(Old_Minimum_Flip >= 9, "old rule needs a long choke to flip");

	// 2. The new rule: from any starting feet yaw, 3 choked commands land exactly on the wanted side, 2 on the right side

	float Worst_Three = 0.f;

	float Worst_Two = 0.f;

	for (int Start = -180; Start < 180; Start += 1)
	{
		for (float Desync : { 90.f, -90.f })
		{
			for (int Choked = 2; Choked <= 21; Choked += 1)
			{
				float Feet = (float)Start;

				float Result = Run_Group(Feet, 37.f, Desync, Choked, true, Interval, 0.f);

				float Error = std::fabs(Result - Desync);

				if (Choked == 2)
				{
					Worst_Two = std::max(Worst_Two, Error);
				}
				else
				{
					Worst_Three = std::max(Worst_Three, Error);
				}
			}
		}
	}

	std::printf("new rule: worst error with 3+ choked %.3f, with 2 choked %.3f\n", Worst_Three, Worst_Two);

	Check(Worst_Three < 0.01f, "new rule lands exactly with 3 or more choked");

	Check(Worst_Two < 40.f, "new rule on the right side with 2 choked");

	// 3. Steady state (already on the wanted side), 1 choked: the old rule kept 90; the new one gives at least 80

	{
		float Feet = 90.f;

		float Result = Run_Group(Feet, 0.f, 90.f, 1, true, Interval, 0.f);

		std::printf("new rule, steady +90, 1 choked: feet %+7.2f\n", Result);

		Check(Result > 80.f, "one choked command still keeps most of the desync");
	}

	// 4. Alternating sides every group (worst case for the resolver to read) with the eye yaw turning 2 degrees per
	// command (an enemy running round me): every group lands on its side

	{
		float Feet = 0.f;

		float Eye = 0.f;

		float Worst = 0.f;

		for (int Group = 0; Group != 200; Group += 1)
		{
			float Desync = (Group % 2) == 0 ? 90.f : -90.f;

			int Choked = 3 + Group % 5;

			float Result = Run_Group(Feet, Eye, Desync, Choked, true, Interval, 2.f);

			Eye += 2.f * (Choked + 1);

			Worst = std::max(Worst, std::fabs(Result - Desync));
		}

		std::printf("new rule, alternating sides with turning eyes: worst error %.3f\n", Worst);

		Check(Worst < 0.5f, "alternating sides with turning eyes");
	}

	// 4b. Random sides, random choke 3-9, the eyes turning either way by up to 1 degree per command (100 degrees per second) and jumping by
	// 90 or 180 degrees between some groups (freestanding, a new strongest enemy)

	{
		unsigned Seed = 12345;

		auto Random = [&]() -> float
		{
			Seed = Seed * 1103515245u + 12345u;

			return ((Seed >> 8) & 0xFFFF) / 65535.f;
		};

		float Feet = 0.f;

		float Eye = 0.f;

		float Worst = 0.f;

		for (int Group = 0; Group != 100000; Group += 1)
		{
			float Desync = Random() < 0.5f ? 90.f : -90.f;

			int Choked = 3 + (int)(Random() * 6.99f);

			float Drift = (Random() * 2.f - 1.f) * 1.f;

			if (Random() < 0.05f)
			{
				Eye += Random() < 0.5f ? 90.f : 180.f;
			}

			float Before = Angle_Normalize(Feet - Eye);

			float Result = Run_Group(Feet, Eye, Desync, Choked, true, Interval, Drift);

			if (std::fabs(Result - Desync) > 0.5f && Worst <= 0.5f)
			{
				std::printf("first miss: feet %.2f from the eyes before, desync %.0f, choked %d, drift %.2f -> %.2f\n", Before, Desync, Choked, Drift, Result);
			}

			Eye += Drift * (Choked + 1);

			Worst = std::max(Worst, std::fabs(Result - Desync));
		}

		std::printf("new rule, random sides, drift and jumps: worst error %.3f\n", Worst);

		Check(Worst < 0.5f, "random sides with drifting and jumping eyes");
	}

	// 5. 66 tick for good measure (step 10.9 degrees)

	{
		float Worst = 0.f;

		for (int Start = -180; Start < 180; Start += 3)
		{
			for (float Desync : { 90.f, -90.f })
			{
				float Feet = (float)Start;

				float Result = Run_Group(Feet, 0.f, Desync, 3, true, 1.f / 66.f, 0.f);

				Worst = std::max(Worst, std::fabs(Result - Desync));
			}
		}

		Check(Worst < 0.01f, "66 tick, 3 choked");
	}

	std::printf("%d checks, %d failures\n", Checks, Failures);

	return Failures == 0 ? 0 : 1;
}
