// Offline check of Fake_Duck.hpp (the real header; interfaces stubbed, Pose_Break.hpp real): which modes act where, the
// duck state per packet group in the air, and the crouch-spam cycle on the ground against a model of the SDK's duck
// timing (gamemovement Duck: FL_DUCKING set once a duck held for TIME_TO_DUCK finishes, cleared once an unduck of
// TIME_TO_UNDUCK finishes; 2007 SDK 0.4 / 0.2 s, CS:S may differ, so a faster pair is run too).
//
// "Mismatch" is the share of his shots where my duck state when his shot reaches the server differs from the state in
// the record he aimed at, Delay seconds earlier: those are the shots whose head is about 18 units off.
//
// Build: clang++ -std=c++17 -O2 tests/fake_duck.cpp -o fake_duck.exe

#include <windows.h>

// Fake_Duck_Key_Down uses GetForegroundWindow, GetWindowThreadProcessId and GetAsyncKeyState
#pragma comment(lib, "user32")

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

struct Interface_Structure
{
	__int32 Integer;
};

Interface_Structure Interface_Desync;

Interface_Structure Interface_Pose_Break;

Interface_Structure Interface_Fake_Duck;

Interface_Structure Interface_Fake_Duck_Key;

float Anti_Aim_Random_Normal()
{
	return 0.f;
}

static unsigned __int32 Test_Random_State = 0x7654321u;

unsigned __int32 Anti_Aim_Random_U32()
{
	Test_Random_State ^= Test_Random_State << 13;

	Test_Random_State ^= Test_Random_State >> 17;

	Test_Random_State ^= Test_Random_State << 5;

	return Test_Random_State;
}

#include "../src/anti_aim/Pose_Break.hpp"

// Break_Lag (Pose_Break.hpp, forty-second round): its setting and log line live in Extended_Interface / Statistics

Interface_Structure Interface_Break_Lag_Maximum;

void Statistics_Log(const char*, ...)
{
}

#include "../src/anti_aim/Fake_Duck.hpp"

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

static const float Interval = 0.01f;

// Ground: the SDK duck as a small state machine

struct Duck_Model
{
	bool Ducked;

	float Timer;

	bool Moving;
};

static void Duck_Step(Duck_Model& Model, bool Hold, float Time_To_Duck, float Time_To_Unduck)
{
	if (Hold != Model.Ducked)
	{
		if (Model.Moving == false)
		{
			Model.Moving = true;

			Model.Timer = 0.f;
		}

		Model.Timer += Interval;

		if (Model.Timer > (Hold ? Time_To_Duck : Time_To_Unduck))
		{
			Model.Ducked = Hold;

			Model.Moving = false;
		}
	}
	else
	{
		Model.Moving = false;
	}
}

int main()
{
	srand(1);

	Interface_Desync.Integer = 1;

	Interface_Pose_Break.Integer = 0;

	// Which modes act where

	Interface_Fake_Duck.Integer = 0;

	Check(Fake_Duck_Decide_State(1, 0, 0, 0, 1.f, Interval) == -1, "Fake_Duck 0 never acts");

	Interface_Fake_Duck.Integer = 1;

	Check(Fake_Duck_Decide_State(0, 0, 0, 0, 2.f, Interval) == -1, "mode 1, key up, air: off");

	Check(Fake_Duck_Decide_State(0, 1, 0, 0, 2.f, Interval) == -1, "mode 1, key up, ground: off");

	Check(Fake_Duck_Decide_State(1, 1, 0, 0, 2.f, Interval) == 1, "mode 1, key held, ground standing: duck");

	Check(Fake_Duck_Decide_State(1, 1, 2, 0, 2.01f, Interval) == 0, "mode 1, key held, ground ducked: stand");

	Interface_Fake_Duck.Integer = 2;

	Check(Fake_Duck_Decide_State(0, 0, 0, 0, 3.f, Interval) == -1, "legacy mode 2, key up, air: off");

	Check(Fake_Duck_Decide_State(0, 1, 0, 0, 3.01f, Interval) == -1, "mode 2, key up, ground: off");

    Check(Fake_Duck_Decide_State(1, 0, 0, 0, 3.02f, Interval) != -1,
        "legacy mode 2 activates while held");
    Check(Fake_Duck_Decide_State(0, 0, 0, 1, 3.03f, Interval) == -1,
        "release stops fake duck within a choked packet group");
    Check(Fake_Duck_Decide_State(1, 0, 0, 2, 3.04f, Interval) != -1,
        "pressing again activates immediately");
    Check(Fake_Duck_Decide_State(0, 0, 0, 3, 3.05f, Interval) == -1,
        "second release does not leave a toggle latched");

	// Log tag

	Fake_Duck_Since = 10.f;

	Fake_Duck_Last = 12.f;

	Fake_Duck_On_Ground = 0;

	Check(std::strcmp(Fake_Duck_Tag_At(11.f), ", fake duck air") == 0, "tag inside the stretch");

	Check(Fake_Duck_Tag_At(9.f)[0] == 0 && Fake_Duck_Tag_At(12.2f)[0] == 0, "no tag outside it");

	{
		__int8 Flip = 0;
		Check(Air_Crouch_Desync_Decide(false, 2, false, 0, Flip, 1u) == -1, "air crouch off when disabled");
		Check(Air_Crouch_Desync_Decide(true, 2, true, 0, Flip, 1u) == -1, "air crouch off when grounded");
		Check(Air_Crouch_Desync_Decide(true, 8, false, 0, Flip, 1u) == -1, "air crouch off on ladder/non-walk");
		Check(Air_Crouch_Desync_Decide(true, 2, false, 0, Flip, 1u) == 1, "air crouch activates at group start (odd)");
		Check(Air_Crouch_Desync_Decide(true, 2, false, 2, Flip, 0u) == 1, "air crouch holds state inside group");
		Check(Air_Crouch_Desync_Decide(true, 2, false, 0, Flip, 2u) == 0, "air crouch switches cleanly on next group (even)");
	}

	// In the air: one state per packet group, alternating (Pose_Break off or its alternating arm), random with its
	// random arm; mismatch for a delay of L groups

	for (int Random_Arm = 0; Random_Arm != 2; Random_Arm += 1)
	{
		Interface_Fake_Duck.Integer = 1;

		Interface_Pose_Break.Integer = Random_Arm == 1 ? 1 : 0;

		Pose_Break_Arm = 0;

		std::vector<int> Group_States;

		bool Constant = true;

		float Time = 100.f;

		for (int Group = 0; Group != 4000; Group += 1)
		{
			int Size = 4 + rand() % 4;

			int First = -2;

			for (int Command = 0; Command != Size; Command += 1)
			{
				int State = Fake_Duck_Decide_State(1, 0, 0, Command, Time, Interval);

				Time += Interval;

				if (First == -2)
				{
					First = State;
				}

				Constant &= State == First;
			}

			Group_States.push_back(First);
		}

		Check(Constant, Random_Arm == 1 ? "random: state constant within a group" : "alternating: state constant within a group");

		int Changes = 0;

		for (size_t Index = 1; Index != Group_States.size(); Index += 1)
		{
			Changes += Group_States[Index] != Group_States[Index - 1];
		}

		std::printf("air, %-11s: duck changed on %.1f%% of groups;", Random_Arm == 1 ? "random" : "alternating", Changes * 100.f / (Group_States.size() - 1));

		for (int Lag = 1; Lag != 4; Lag += 1)
		{
			int Mismatch = 0;

			for (size_t Index = Lag; Index != Group_States.size(); Index += 1)
			{
				Mismatch += Group_States[Index] != Group_States[Index - Lag];
			}

			std::printf(" lag %d groups: mismatch %.0f%%", Lag, Mismatch * 100.f / (Group_States.size() - Lag));
		}

		std::printf("\n");

		if (Random_Arm == 0)
		{
			Check(Changes == (int)Group_States.size() - 1, "alternating flips every group");
		}
		else
		{
			Check(Changes > 1800 && Changes < 2200, "random flips about half the groups");
		}
	}

	// On the ground with the key held: the crouch-spam cycle and the mismatch for his delay

	Interface_Fake_Duck.Integer = 1;

	float Timings[2][2] = { { 0.4f, 0.2f }, { 0.2f, 0.2f } };

	for (auto& Timing : Timings)
	{
		Duck_Model Model = {};

		std::vector<bool> Visible;

		int Transitions = 0;

		float Time = 500.f;

		for (int Tick = 0; Tick != 6000; Tick += 1)
		{
			int State = Fake_Duck_Decide_State(1, 1, Model.Ducked ? 2 : 0, Tick % 6, Time, Interval);

			Time += Interval;

			bool Before = Model.Ducked;

			Duck_Step(Model, State == 1, Timing[0], Timing[1]);

			Transitions += Model.Ducked != Before;

			Visible.push_back(Model.Ducked);
		}

		float Cycle = 6000 * Interval / (Transitions / 2.f);

		std::printf("ground, duck %.1f s / unduck %.1f s: cycle %.2f s (crouched %.0f%% of the time);", Timing[0], Timing[1], Cycle, 100.f * std::count(Visible.begin(), Visible.end(), true) / Visible.size());

		for (float Delay : { 0.05f, 0.1f, 0.15f, 0.2f })
		{
			int Lag = (int)(Delay / Interval + 0.5f), Mismatch = 0;

			for (size_t Index = Lag; Index != Visible.size(); Index += 1)
			{
				Mismatch += Visible[Index] != Visible[Index - Lag];
			}

			std::printf(" delay %.2f s: %.0f%%", Delay, Mismatch * 100.f / (Visible.size() - Lag));
		}

		std::printf("\n");

		Check(Transitions > 10, "the ground crouch-spam keeps cycling");

		Check(Cycle < Timing[0] + Timing[1] + 0.05f, "one cycle takes no longer than a duck plus an unduck");
	}

	std::printf("%d checks, %d failures\n", Checks, Failures);

	return Failures != 0;
}
