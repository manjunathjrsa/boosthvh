// Offline check of Pose_Break.hpp (the real header, with the two interface variables and Anti_Aim_Random_Normal
// stubbed): what each mode does to the desync side per packet group, which arm a shot is booked on, the fade at 300
// shots, and whether mode 3 learns the better arm against a simulated enemy.
//
// The enemy model: he fires at a record that is L of my packet groups old. Head hit chance is 19.4% (the log, lag
// compensation intact) when my side is the same in that record and at his shot, and HEAD_CHANGED when it changed
// (the head is turned 180 degrees on the server). HEAD_CHANGED is a guess; the game has to tell the real value.
// Random sides change the side 50% of the time for any L, alternating sides 100% for odd L and 0% for even L.
//
// Build: clang++ -std=c++17 -O2 tests/pose_break.cpp -o pose_break.exe

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

struct Interface_Structure
{
	__int32 Integer;
};

Interface_Structure Interface_Desync;

Interface_Structure Interface_Pose_Break;

static unsigned __int32 Test_Random_State = 0x1234567u;

unsigned __int32 Anti_Aim_Random_U32()
{
	Test_Random_State ^= Test_Random_State << 13;

	Test_Random_State ^= Test_Random_State >> 17;

	Test_Random_State ^= Test_Random_State << 5;

	return Test_Random_State;
}

// Same as Anti_Bruteforce.hpp

float Anti_Aim_Random_Normal()
{
	float First = (rand() % 10000 + 1) / 10001.f;

	float Second = (rand() % 10000) / 10000.f;

	return __builtin_sqrtf(-2.f * __builtin_logf(First)) * __builtin_cosf(6.2831853f * Second);
}

#include "../src/anti_aim/Pose_Break.hpp"

// Break_Lag (Pose_Break.hpp, forty-second round): its setting and log line live in Extended_Interface / Statistics

Interface_Structure Interface_Break_Lag_Maximum;

void Statistics_Log(const char*, ...)
{
}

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

static void Reset(__int32 Mode)
{
	Interface_Desync.Integer = 1;

	Interface_Pose_Break.Integer = Mode;

	Pose_Break_Flip = 0;

	Pose_Break_Arm = 0;

	Pose_Break_Previous_Arm = 0;

	Pose_Break_Arm_Time = 0.f;

	Pose_Break_Next_Draw = 0.f;

	Pose_Break_Shots[0] = Pose_Break_Shots[1] = 0.f;

	Pose_Break_Heads[0] = Pose_Break_Heads[1] = 0.f;
}

static float Uniform()
{
	// RAND_MAX is 32767 here

	return rand() / (RAND_MAX + 1.f);
}

static const float Head_Same = 0.194f;

static const float Head_Changed = 0.03f;

// 66 tick, 5-tick groups

static const float Group_Time = 5.f / 66.f;

struct Learning_Result
{
	float Best_Share_First_5;

	float Best_Share_Last_10;

	float Head_Rate_Last_10;
};

// Lag: groups between his record and his shot. Shot_Interval: mean seconds between his shots at me (lag compensation
// intact). 30 simulated minutes.

static Learning_Result Simulate_Learning(__int32 Lag, float Shot_Interval, __int32 Best_Arm)
{
	Reset(3);

	std::vector<__int8> Sides;

	float Shot_Chance = Group_Time / Shot_Interval;

	__int32 Groups = (__int32)(1800.f / Group_Time);

	__int32 First_5 = (__int32)(300.f / Group_Time);

	__int32 Last_10 = Groups - (__int32)(600.f / Group_Time);

	__int32 Best_First = 0, Best_Last = 0, Shots_Last = 0, Heads_Last = 0;

	for (__int32 Group = 0; Group != Groups; Group += 1)
	{
		float Time = 100.f + Group * Group_Time;

		Pose_Break_New_Group(Time);

		Sides.push_back((__int8)(Pose_Break_Apply(90.f) > 0.f));

		if (Group < First_5)
		{
			Best_First += Pose_Break_Arm == Best_Arm;
		}

		if (Group >= Last_10)
		{
			Best_Last += Pose_Break_Arm == Best_Arm;
		}

		if (Group >= Lag && Uniform() < Shot_Chance)
		{
			bool Changed = Sides[Group] != Sides[Group - Lag];

			bool Head = Uniform() < (Changed ? Head_Changed : Head_Same);

			// Statistics.hpp books the shot when the event arrives, with the time he fired

			Pose_Break_Learn(Time, 1.f, 0.f);

			if (Head)
			{
				Pose_Break_Learn(Time, 0.f, 1.f);
			}

			if (Group >= Last_10)
			{
				Shots_Last += 1;

				Heads_Last += Head;
			}
		}
	}

	Learning_Result Result;

	Result.Best_Share_First_5 = Best_First / (float)First_5;

	Result.Best_Share_Last_10 = Best_Last / (float)(Groups - Last_10);

	Result.Head_Rate_Last_10 = Shots_Last != 0 ? Heads_Last / (float)Shots_Last : 0.f;

	return Result;
}

int main()
{
	srand(1);

	// Off: the side the anti-aim picked is kept

	Reset(0);

	Pose_Break_Flip = 1;

	Check(Pose_Break_Apply(90.f) == 90.f && Pose_Break_Active() == 0, "Pose_Break 0 leaves the desync alone");

	Reset(3);

	Interface_Desync.Integer = 0;

	Pose_Break_Flip = 1;

	Check(Pose_Break_Apply(90.f) == 90.f && Pose_Break_Active() == 0, "Desync 0 leaves the desync alone");

	// Mode 2: side flips on every group

	{
		Reset(2);

		__int32 Changes = 0;

		float Previous = 0.f;

		for (__int32 Group = 0; Group != 1000; Group += 1)
		{
			Pose_Break_New_Group(Group * Group_Time);

			float Side = Pose_Break_Apply(90.f);

			Changes += Group != 0 && Side != Previous;

			Previous = Side;
		}

		Check(Changes == 999, "mode 2 changes side on every group");

		Check(Pose_Break_Arm == 1, "mode 2 is the alternating arm");
	}

	// Mode 1: side changes on about half the groups, each side about half the time

	{
		Reset(1);

		__int32 Changes = 0, Positive = 0;

		float Previous = 0.f;

		for (__int32 Group = 0; Group != 20000; Group += 1)
		{
			Pose_Break_New_Group(Group * Group_Time);

			float Side = Pose_Break_Apply(90.f);

			Changes += Group != 0 && Side != Previous;

			Positive += Side > 0.f;

			Previous = Side;
		}

		std::printf("mode 1: side changed on %.1f%% of groups, +90 on %.1f%%\n", Changes / 199.99f, Positive / 200.f);

		Check(Changes > 9500 && Changes < 10500, "mode 1 changes side on about half the groups");

		Check(Positive > 9500 && Positive < 10500, "mode 1 uses both sides equally");

		Check(Pose_Break_Arm == 0, "mode 1 is the random arm");
	}

	// The magnitude is never changed, only the sign

	{
		Reset(1);

		bool Magnitude = true;

		for (__int32 Group = 0; Group != 200; Group += 1)
		{
			Pose_Break_New_Group(Group * Group_Time);

			Magnitude &= std::fabs(Pose_Break_Apply(-58.f)) == 58.f;
		}

		Check(Magnitude, "only the sign of the desync changes");
	}

	// Booking: a shot fired before the last arm change goes to the arm before it

	Check(Pose_Break_Pitch_Up(0) == 0, "packet groups do not turn a down pitch up");

	Check(Pose_Break_Pitch_Up(1) == 1, "packet groups do not turn an up pitch down");

	{
		Reset(3);

		Pose_Break_Arm = 1;

		Pose_Break_Previous_Arm = 0;

		Pose_Break_Arm_Time = 50.f;

		Pose_Break_Learn(49.9f, 1.f, 1.f);

		Pose_Break_Learn(50.1f, 1.f, 0.f);

		Check(Pose_Break_Shots[0] == 1.f && Pose_Break_Heads[0] == 1.f, "shot before the change booked on the old arm");

		Check(Pose_Break_Shots[1] == 1.f && Pose_Break_Heads[1] == 0.f, "shot after the change booked on the new arm");

		Interface_Pose_Break.Integer = 1;

		Pose_Break_Learn(60.f, 1.f, 1.f);

		Interface_Pose_Break.Integer = 3;

		Interface_Desync.Integer = 0;

		Pose_Break_Learn(60.f, 1.f, 1.f);

		Check(Pose_Break_Shots[0] + Pose_Break_Shots[1] == 2.f, "no learning outside mode 3 or without Desync 1");
	}

	// Fade: totals stay near 300, the head rates are kept

	{
		Reset(3);

		for (__int32 Shot = 0; Shot != 5000; Shot += 1)
		{
			Pose_Break_Arm = Shot % 2;

			Pose_Break_Learn(1000.f, 1.f, 0.f);

			if (Shot % 10 == 0)
			{
				Pose_Break_Learn(1000.f, 0.f, 1.f);
			}
		}

		float Total = Pose_Break_Shots[0] + Pose_Break_Shots[1];

		float Rate = Pose_Break_Heads[0] / Pose_Break_Shots[0];

		std::printf("fade: %.0f shots kept, random arm head rate %.3f (fed 0.200)\n", Total, Rate);

		Check(Total <= 301.f && Total >= 150.f, "the fade keeps 150-300 shots");

		Check(std::fabs(Rate - 0.2f) < 0.03f, "the fade keeps the head rate");
	}

	// Mode 3 redraws every 10 s, and at once if the clock went back more than 20 s

	{
		Reset(3);

		Pose_Break_New_Group(500.f);

		Check(Pose_Break_Next_Draw == 510.f, "mode 3 draws, next draw 10 s later");

		Pose_Break_New_Group(505.f);

		Check(Pose_Break_Next_Draw == 510.f, "no new draw inside the 10 s block");

		Pose_Break_New_Group(10.f);

		Check(Pose_Break_Next_Draw == 20.f, "a clock jump back of over 20 s redraws");
	}

	// Mode 3 learning against simulated enemies

	struct Case
	{
		__int32 Lag;

		float Shot_Interval;

		__int32 Best_Arm;

		const char* Name;
	};

	Case Cases[] =
	{
		{ 1, 1.f, 1, "lag 1 group, 1 shot/s" },
		{ 2, 1.f, 0, "lag 2 groups, 1 shot/s" },
		{ 3, 1.f, 1, "lag 3 groups, 1 shot/s" },
		{ 1, 5.f, 1, "lag 1 group, 1 shot/5 s" },
		{ 2, 5.f, 0, "lag 2 groups, 1 shot/5 s" },
	};

	for (const Case& Item : Cases)
	{
		float Best_Rate = Item.Best_Arm == 1 ? (Item.Lag % 2 == 1 ? Head_Changed : Head_Same) : (Head_Same + Head_Changed) / 2.f;

		Learning_Result Result = Simulate_Learning(Item.Lag, Item.Shot_Interval, Item.Best_Arm);

		std::printf("learn, %-24s best arm %-11s: on it %4.1f%% in the first 5 min, %4.1f%% in the last 10; head rate last 10 min %4.1f%% (best arm %.1f%%, no Pose_Break %.1f%%)\n", Item.Name, Pose_Break_Arm_Name(Item.Best_Arm), Result.Best_Share_First_5 * 100.f, Result.Best_Share_Last_10 * 100.f, Result.Head_Rate_Last_10 * 100.f, Best_Rate * 100.f, Head_Same * 100.f);

		if (Item.Shot_Interval == 1.f)
		{
			Check(Result.Best_Share_Last_10 > 0.8f, Item.Name);
		}
	}

	// Break_Lag_Current / Break_Lag_Learn: a fixed value is passed through; 0 learns between 7 and 14 and, when one
	// arm is hit in the head three times as often (24% against 8%, the noctorix numbers), settles on the other

	Interface_Break_Lag_Maximum.Integer = 14;

	Check(Break_Lag_Current(0.f) == 14, "break lag: fixed value kept");

	Interface_Break_Lag_Maximum.Integer = 0;

	{
		const float Rates[2] = { 0.24f, 0.08f };

		int On_Best = 0;

		int Blocks = 0;

		for (int Block = 0; Block != 360; Block += 1)
		{
			float Time = Block * 10.f + 1.f;

			int Value = Break_Lag_Current(Time);

			Check(Value == 7 || Value == 14, "break lag: 7 or 14");

			int Arm = Value == 7 ? 0 : 1;

			// About 3 enemy shots per 10 s at 450-940 u/s

			for (int Shot = 0; Shot != 3; Shot += 1)
			{
				Break_Lag_Learn(Time + 0.5f + Shot, 600.f, 1.f, 0.f);

				if (rand() % 10000 < Rates[Arm] * 10000.f)
				{
					Break_Lag_Learn(Time + 0.5f + Shot, 600.f, 0.f, 1.f);
				}
			}

			if (Block >= 180)
			{
				Blocks += 1;

				On_Best += Arm == 1;
			}
		}

		std::printf("break lag learn: on the better arm (14) %.1f%% of the last 30 min\n", On_Best * 100.f / Blocks);

		Check(On_Best * 10 >= Blocks * 8, "break lag: settles on the arm hit less");

		// Out of the 450-940 band nothing is booked

		float Before = Break_Lag_Shots[0] + Break_Lag_Shots[1];

		Break_Lag_Learn(5000.f, 1200.f, 1.f, 0.f);

		Check(Break_Lag_Shots[0] + Break_Lag_Shots[1] == Before, "break lag: 940+ u/s not booked");
	}

	// Forty-fourth round, per opponent: enemy 3 hits intact lag compensation (7) 30% and broken (14) 8% (ᴮ³™⁰-like),
	// enemy 5 the other way round, 6% against 22% (BY Insomnia, who predicts my packets). They take turns as the
	// threat, 30 s each; each arm has to end up on the one that is better against whoever is shooting.
	{
		Break_Lag_Forget_Enemies();

		const float Rates[2][2] = { { 0.30f, 0.08f }, { 0.06f, 0.22f } };

		const int Enemies[2] = { 3, 5 };

		int On_Best[2] = { 0, 0 };

		int Blocks[2] = { 0, 0 };

		float Start = 10000.f;

		for (int Block = 0; Block != 720; Block += 1)
		{
			int Who = (Block / 3) % 2;

			float Time = Start + Block * 10.f;

			// He fires about 3 times per 10 s: each shot makes him the threat again

			for (int Shot = 0; Shot != 3; Shot += 1)
			{
				float Shot_Time = Time + 1.f + Shot * 3.f;

				Break_Lag_Set_Threat(Enemies[Who], Shot_Time);

				int Value = Break_Lag_Current(Shot_Time);

				int Arm = Value == 7 ? 0 : 1;

				Break_Lag_Learn_Enemy(Enemies[Who], Shot_Time, 600.f, 1.f, 0.f);

				if (rand() % 10000 < Rates[Who][Arm] * 10000.f)
				{
					Break_Lag_Learn_Enemy(Enemies[Who], Shot_Time, 600.f, 0.f, 1.f);
				}

				if (Block >= 360)
				{
					Blocks[Who] += 1;

					On_Best[Who] += Arm == (Who == 0 ? 1 : 0);
				}
			}
		}

		std::printf("break lag per opponent: on his better arm %.1f%% (enemy 3, best 14) and %.1f%% (enemy 5, best 7) of the last hour\n", On_Best[0] * 100.f / Blocks[0], On_Best[1] * 100.f / Blocks[1]);

		Check(On_Best[0] * 10 >= Blocks[0] * 7, "break lag per opponent: 14 against the one who shoots intact records");

		Check(On_Best[1] * 10 >= Blocks[1] * 7, "break lag per opponent: 7 against the one who predicts my packets");

		// No recent threat: the pool decides, and a forgotten server starts over

		Check(Break_Lag_Recent_Threat(Start + 720 * 10.f + 100.f) == 0, "break lag per opponent: a threat fades after 3 s");

		Break_Lag_Forget_Enemies();

		Check(Break_Lag_Enemy_Shots[3][0] + Break_Lag_Enemy_Shots[3][1] == 0.f, "break lag per opponent: forgotten on connect");
	}

	// At 940+ u/s the contextual arms are cap 4 (short/intact where speed permits)
	// and cap 14 (break). They learn separately from the medium-speed arms.
	// Synthetic 25% / 37% rates exercise learning, not Kaise-specific efficacy:
	// those historical rates pooled all airborne speeds, including speed 2.
	{
		Break_Lag_Forget_Enemies();

		Interface_Break_Lag_Maximum.Integer = 0;

		int On_Best = 0, Blocks = 0;

		for (int Block = 0; Block != 360; Block += 1)
		{
			float Time = 20000.f + Block * 10.f;

			for (int Shot = 0; Shot != 3; Shot += 1)
			{
				float Shot_Time = Time + Shot * 2.f;

				Break_Lag_Set_Threat(3, Shot_Time);

				int Value = Break_Lag_Current(Shot_Time, 1250.f);

				int Arm = Value == 4 ? 0 : 1;

				Break_Lag_Learn_Enemy(3, Shot_Time, 1250.f, 1.f, 0.f);

				if (rand() % 10000 < (Arm == 0 ? 0.25f : 0.37f) * 10000.f)
				{
					Break_Lag_Learn_Enemy(3, Shot_Time, 1250.f, 0.f, 1.f);
				}

				if (Block >= 180)
				{
					Blocks += 1;

					On_Best += Arm == 0;
				}
			}
		}

		std::printf("break lag fast per opponent: on cap 4 %.1f%% of the last 30 min\n", On_Best * 100.f / Blocks);

		Check(On_Best * 10 >= Blocks * 6, "break lag fast: learns cap 4 under synthetic 25% / 37% rates");

		Check(Break_Lag_Current(30000.f, 1250.f) == 4 || Break_Lag_Current(30000.f, 1250.f) == 14, "break lag fast: valid arm");
	}

	std::printf("%d checks, %d failures\n", Checks, Failures);

	return Failures != 0;
}
