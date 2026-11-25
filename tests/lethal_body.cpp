// Lethal_Body.hpp: health estimate on a head-only server that restores survived body damage, and the self-check
// that switches the lethal body fallback off where lethal body damage is restored too.

#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <cstdarg>

using std::max;
using std::min;

struct Interface_Structure { int Integer; float Floating_Point; };
Interface_Structure Interface_Body_Aim_Lethal = { 1, 1.f };

struct Player_Data_Structure { int Health; };
Player_Data_Structure Players_Data[65];

int Head_Only = 1;
__int8 Headshot_Only_Active() { return (__int8)Head_Only; }

int Log_Lines;
void Statistics_Log(const char* Format, ...) { Log_Lines += 1; (void)Format; }

#define LETHAL_BODY_TEST_CLOCK
#include "../Lethal_Body.hpp"

int Checks, Failures;

void Check(bool Condition, const char* Name)
{
	Checks += 1;
	if (!Condition) { Failures += 1; printf("FAIL: %s\n", Name); }
}

int main()
{
	Lethal_Body_Reset_All();
	Lethal_Body_Test_Time = 10.f;

	// Full health, a survived chest hit counts only inside the window
	Lethal_Body_On_Hurt(3, 2, 27, 73);
	Check(Lethal_Body_Health(3) == 73, "survived body hit counts at once");
	Lethal_Body_Test_Time = 10.6f;
	Check(Lethal_Body_Health(3) == 100, "survived body hit restored after the window");

	// Head damage stays
	Lethal_Body_On_Hurt(3, 1, 51, 49);
	Lethal_Body_Test_Time = 20.f;
	Check(Lethal_Body_Health(3) == 49, "head damage stays");

	// Hits close together add up: 47 + 47 then 79 is lethal
	Lethal_Body_Reset_Player(4);
	Lethal_Body_Test_Time = 30.f;
	Lethal_Body_On_Hurt(4, 2, 47, 53);
	Lethal_Body_Test_Time = 30.2f;
	Lethal_Body_On_Hurt(4, 2, 47, 6);
	Check(Lethal_Body_Health(4) == 6, "two quick body hits add up");
	Lethal_Body_Test_Time = 30.4f;
	Lethal_Body_On_Hurt(4, 2, 79, 0);
	Lethal_Body_On_Death(4);
	Check(Lethal_Body_Confirmed == 1 && Lethal_Body_Failed == 0, "lethal body hit followed by death is confirmed");
	Check(Lethal_Body_Allowed() == 1, "fallback allowed after a confirmed kill");

	// One-shot AWP stomach at full health
	Lethal_Body_Reset_Player(5);
	Lethal_Body_Test_Time = 40.f;
	Lethal_Body_On_Hurt(5, 3, 142, 0);
	Lethal_Body_On_Death(5);
	Check(Lethal_Body_Confirmed == 2, "AWP stomach kill confirmed");

	// Old mode: lethal body damage restored. Two survivals beyond the kills... first one survival
	Lethal_Body_Reset_All();
	Lethal_Body_Test_Time = 50.f;
	Lethal_Body_On_Hurt(6, 2, 110, 0);
	Lethal_Body_Test_Time = 51.5f;
	Check(Lethal_Body_Allowed() == 1 && Lethal_Body_Failed == 1, "one survived lethal hit does not switch it off");
	Lethal_Body_Test_Time = 60.f;
	Lethal_Body_On_Hurt(7, 2, 109, 0);
	Lethal_Body_Test_Time = 61.5f;
	Check(Lethal_Body_Allowed() == 0 && Lethal_Body_Failed == 2, "two survived lethal hits switch it off");

	// Not head-only: the player_hurt health as before, unknown health means 100
	Head_Only = 0;
	Players_Data[8].Health = 35;
	Check(Lethal_Body_Health(8) == 35, "non head-only uses player_hurt health");
	Players_Data[9].Health = 0;
	Check(Lethal_Body_Health(9) == 100, "unknown health is 100");
	Head_Only = 1;

	// Respawn resets the estimate
	Lethal_Body_Reset_All();
	Lethal_Body_Test_Time = 70.f;
	Lethal_Body_On_Hurt(10, 1, 60, 40);
	Lethal_Body_Reset_Player(10);
	Check(Lethal_Body_Health(10) == 100, "respawn resets health");

	// Clock going backwards (GetTickCount64 wrap) doesn't count pending damage or leave a check hanging
	Lethal_Body_Test_Time = 80.f;
	Lethal_Body_On_Hurt(11, 2, 30, 70);
	Lethal_Body_Test_Time = 1.f;
	Check(Lethal_Body_Health(11) == 100, "backwards clock drops pending body damage");

	printf("%d checks, %d failures\n", Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
