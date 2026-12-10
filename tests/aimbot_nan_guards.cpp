// /fp:fast folds NaN comparisons ((x == x) becomes true, range guards may disappear), so the aim policies decide
// non-finite inputs with a bit test (Combat_Angle_Finite). Each check feeds a NaN or infinity built at run time.
#include "../src/aim/Aim_Height_Arms.hpp"
#include "../src/aim/Boost_Combat_Policy.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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

static float From_Bits(std::uint32_t Bits)
{
	volatile std::uint32_t Observed = Bits;
	std::uint32_t Copy = Observed;
	float Value;
	std::memcpy(&Value, &Copy, sizeof(Value));
	return Value;
}

int main()
{
	const float Nan = From_Bits(0x7FC00000u);
	const float Negative_Nan = From_Bits(0xFFC00000u);
	const float Infinity = From_Bits(0x7F800000u);
	const float Negative_Infinity = From_Bits(0xFF800000u);
	const float Bad[4] = { Nan, Negative_Nan, Infinity, Negative_Infinity };

	// Aim_Height_Arms: a non-finite configured height ends at the 0.9 default on every arm; a non-finite pitch is level
	for (int Arm = 0; Arm < Aim_Height_Arms::Arms; ++Arm)
	{
		const float Expected = Aim_Height_Arms::Height(Arm, 0.9f);
		for (float Value : Bad)
			Check(std::fabs(Aim_Height_Arms::Height(Arm, Value) - Expected) < 1e-6f, "non-finite configured height falls back to 0.9");
	}
	for (float Value : Bad)
		Check(Aim_Height_Arms::Class_Of(Value) == 0, "non-finite pitch is the level class");
	Check(Aim_Height_Arms::Class_Of(89.f) == 1 && Aim_Height_Arms::Class_Of(-60.f) == 1 && Aim_Height_Arms::Class_Of(59.f) == 0, "finite pitches keep their class");
	Check(std::fabs(Aim_Height_Arms::Height(0, 0.f) - 0.15f) < 1e-6f, "a configured 0 stays valid and clamps at 0.15");
	Check(std::fabs(Aim_Height_Arms::Height(0, 1.f) - 1.f) < 1e-6f, "a configured 1 stays valid");
	Check(std::fabs(Aim_Height_Arms::Height(0, 1.0001f) - 0.9f) < 1e-6f && std::fabs(Aim_Height_Arms::Height(0, -0.01f) - 0.9f) < 1e-6f, "just outside 0..1 falls back");

	using namespace Boost_Combat_Policy;
	const float Degree = 1.f / 57.29578f;

	// Steady_Turn_Budget: any non-finite turn, previous turn or speed means no wait
	for (float Value : Bad)
	{
		Check(Steady_Turn_Budget(Value, 0.f, 1280.f) == 0.f, "non-finite turn: no steady-turn wait");
		Check(Steady_Turn_Budget(0.f, Value, 1280.f) == 0.f, "non-finite previous turn: no steady-turn wait");
		Check(Steady_Turn_Budget(0.f, 28.f * Degree, Value) == 0.f, "non-finite speed: no steady-turn wait");
	}
	Check(std::fabs(Steady_Turn_Budget(0.f, 28.f * Degree, 1280.f) - 0.5f) < 1e-4f, "finite inputs keep the steady-turn budget");

	// Rhythm_Phase and its budget: no rhythm to measure
	for (float Value : Bad)
	{
		Check(Rhythm_Phase(Value, 6) == -1.f, "non-finite elapsed ticks: no phase");
		Check(Rhythm_Phase_Budget(6, Value) == 0.f, "non-finite interval: no phase budget");
	}
	Check(std::fabs(Rhythm_Phase(9.f, 6) - 0.5f) < 1e-4f, "finite phase unchanged");
	Check(std::fabs(Rhythm_Phase_Budget(5, 0.01f) - 0.03f) < 1e-6f, "finite phase budget unchanged");

	// Takeoff_Minimum_Ticks: a non-finite speed, target or air gain is -1, never a float-to-int conversion of NaN
	for (float Value : Bad)
	{
		Check(Takeoff_Minimum_Ticks(Value, 500.f, 10.f, 30.f, 0.01f) == -1, "non-finite speed: unreachable");
		Check(Takeoff_Minimum_Ticks(200.f, Value, 10.f, 30.f, 0.01f) == -1, "non-finite target: unreachable");
		Check(Takeoff_Minimum_Ticks(200.f, 500.f, Value, 30.f, 0.01f) == -1, "non-finite air accelerate: unreachable");
	}
	Check(Takeoff_Minimum_Ticks(600.f, 500.f, 10.f, 30.f, 0.01f) == 0, "already fast enough is 0 ticks");
	Check(Takeoff_Minimum_Ticks(200.f, 500.f, 10.f, 30.f, 0.01f) > 0, "a finite gain reaches the target in a positive number of ticks");

	std::printf("%d checks, %d failures\n", Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
