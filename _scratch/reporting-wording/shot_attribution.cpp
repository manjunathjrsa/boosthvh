// Real Statistics.hpp handlers are extracted by run_tests.ps1; only engine dependencies are stubbed.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cstdint>
#include <string>
using std::max;
struct Global_Variables_Structure { float Real_Time = 10.f; } Globals;
struct Statistics_Shot_Structure
{
    int Pending = 1, Serial = 1, Target = 3, Damage = 0, Hitgroup = 0;
    int Head = 0, Impact = 0, Killed = 0, Ambiguous = 0, Body = 0;
    int Serialized = 1, Fire_Slack_Ticks = 0, Has_Ray = 1;
    float Fire_Real_Time = 9.f, Event_Real_Time = 0.f, Last_Along = 0.f;
    float Eye[3]{}, Direction[3] = {1.f, 0.f, 0.f};
} Statistics_Shot, Statistics_Shot_Queue[32];
int Statistics_Queue_Count, Statistics_Last_Event_Serial, Statistics_Unmatched_Impacts;
int Statistics_Matched_Impacts, Statistics_Ray_Off, Combat_Local_Impact_Events;
float Statistics_Last_Event_Real_Time, Statistics_Local_Death_Real_Time;
int Learned;
std::string Last_Log;
void Statistics_Fire_Learn(int, int) { ++Learned; }
void Statistics_Get_Name(int, char* name) { std::strcpy(name, "fixture"); }
void Statistics_Log(const char* format, ...)
{
    char text[1024]; va_list args; va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args); va_end(args); Last_Log = text;
}
#include "../build/tests/shot_attribution_subject.hpp"
int Failures;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %d: %s\n", __LINE__, #x); ++Failures; } } while (0)
void Reset()
{
    Statistics_Shot = {}; Statistics_Queue_Count = 0;
    Statistics_Last_Event_Serial = 0; Statistics_Last_Event_Real_Time = -1.f;
    Statistics_Unmatched_Impacts = Statistics_Matched_Impacts = Statistics_Ray_Off = 0;
    Statistics_Local_Death_Real_Time = 0.f; Learned = 0; Last_Log.clear(); Globals.Real_Time = 10.f;
}
int main()
{
    const auto address = static_cast<std::uintptr_t>(607726732);
    void* base = reinterpret_cast<void*>(address & ~static_cast<std::uintptr_t>(65535));
    if (VirtualAlloc(base, 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != base) return 2;
    *reinterpret_cast<Global_Variables_Structure**>(address) = &Globals;
    float a[3] = {100.f, 0.f, 0.f}, b[3] = {0.f, 100.f, 0.f}, farther[3] = {200.f, 0.f, 0.f};
    Reset(); Statistics_On_Local_Impact(a);
    CHECK(Statistics_On_Local_Hurt(3, 1, 40) == &Statistics_Shot);
    CHECK(!Statistics_Shot.Ambiguous && Statistics_Shot.Damage == 40);
    CHECK(Statistics_On_Local_Kill(3) == &Statistics_Shot);

    Reset(); Statistics_On_Local_Impact(a); Statistics_On_Local_Impact(b);
    CHECK(Statistics_Last_Event_Serial == 0 && Statistics_Last_Event_Real_Time == Globals.Real_Time);
    CHECK(Statistics_On_Local_Hurt(3, 1, 40) == nullptr);
    CHECK(Statistics_Shot.Ambiguous && Statistics_Shot.Damage == 40);
    CHECK(Statistics_On_Local_Kill(3) == nullptr && Statistics_Shot.Killed);
    Statistics_Finalize_Shot();
    CHECK(Learned == 0 && Last_Log.find("UNKNOWN") != std::string::npos);
    CHECK(Last_Log.find("ambiguous") != std::string::npos);

    // Also catch a serial-only fix: the fallback must not promote the old ray.
    Reset(); Statistics_On_Local_Impact(a); Statistics_On_Local_Impact(b);
    Statistics_Last_Event_Serial = 0;
    CHECK(Statistics_On_Local_Hurt(3, 1, 40) == nullptr && Statistics_Shot.Ambiguous);

    // Fallback hurts must not erase unmatched provenance for another queued shot.
    for (int recovery : {0, 1, 2})
    {
        Reset(); Statistics_Queue_Count = 1; Statistics_Shot_Queue[0] = {};
        Statistics_Shot_Queue[0].Serial = 2;
        Statistics_On_Local_Impact(a); Statistics_On_Local_Impact(b);
        CHECK(Statistics_On_Local_Hurt(3, 1, 40) == nullptr);
        CHECK(Statistics_Shot.Ambiguous && Statistics_Shot.Damage == 40);
        CHECK(Statistics_Last_Event_Serial == 0 && Statistics_Last_Event_Real_Time == Globals.Real_Time);
        if (recovery == 1) Statistics_On_Local_Impact(a); // Same distance selects the next shot.
        if (recovery == 2) Globals.Real_Time += 1.f;
        auto second = Statistics_On_Local_Hurt(3, 2, 20);
        CHECK(second == (recovery ? &Statistics_Shot_Queue[0] : nullptr));
        CHECK(Statistics_Shot_Queue[0].Ambiguous == (recovery == 0));
        CHECK(Statistics_Shot_Queue[0].Damage == 20);
        CHECK(Statistics_On_Local_Kill(3) == (recovery ? &Statistics_Shot_Queue[0] : nullptr));
        CHECK(Statistics_Shot_Queue[0].Killed);
        if (!recovery)
        {
            CHECK(Statistics_Last_Event_Serial == 0);
            Statistics_Shot = Statistics_Shot_Queue[0];
            Statistics_Finalize_Shot();
            CHECK(Learned == 0 && Last_Log.find("ambiguous") != std::string::npos);
        }
    }

    // A newer matched impact restores association, including forward penetration.
    Reset(); Statistics_On_Local_Impact(a); Statistics_On_Local_Impact(b); Statistics_On_Local_Impact(farther);
    CHECK(Statistics_On_Local_Hurt(3, 1, 40) == &Statistics_Shot && !Statistics_Shot.Ambiguous);
    // An unmatched impact in the preceding frame must not taint a fresh shot.
    Reset(); Statistics_On_Local_Impact(b); Globals.Real_Time += 1.f;
    Statistics_On_Local_Impact(a);
    CHECK(Statistics_On_Local_Hurt(3, 1, 40) == &Statistics_Shot);
    Reset(); Statistics_On_Local_Impact(b);
    CHECK(Statistics_On_Local_Hurt(4, 1, 40) == nullptr && !Statistics_Shot.Damage);
    Reset(); Statistics_On_Local_Impact(b);
    CHECK(Statistics_On_Local_Hurt(3, 1, 40) == nullptr && Statistics_Shot.Damage == 40);
    Reset(); CHECK(Statistics_On_Local_Hurt(3, 1, 40) == &Statistics_Shot); // Existing no-impact fallback.
    Reset(); Statistics_Shot.Ambiguous = 1; Statistics_On_Local_Impact(a);
    CHECK(Statistics_On_Local_Hurt(3, 1, 40) == nullptr);
    CHECK(Statistics_On_Local_Kill(3) == nullptr);
    Reset(); Statistics_Queue_Count = 1; Statistics_Shot_Queue[0] = {};
    Statistics_Shot_Queue[0].Serial = 2; Statistics_Shot_Queue[0].Target = 4;
    Statistics_Shot_Queue[0].Direction[0] = 0.f; Statistics_Shot_Queue[0].Direction[1] = 1.f;
    Statistics_On_Local_Impact(a); Statistics_On_Local_Impact(b);
    CHECK(Statistics_On_Local_Hurt(4, 1, 40) == &Statistics_Shot_Queue[0]);
    CHECK(!Statistics_Shot.Damage && !Statistics_Shot_Queue[0].Ambiguous);

    for (int serialized : {0, 1}) for (float death : {0.f, 8.f, 9.f, 10.f})
    {
        Reset(); Statistics_Shot.Serialized = serialized; Statistics_Local_Death_Real_Time = death;
        Statistics_Finalize_Shot(); CHECK(Learned == (serialized && death < 9.f));
    }
    Reset(); Statistics_Local_Death_Real_Time = 10.f; Statistics_Shot.Impact = 1;
    Statistics_Finalize_Shot(); CHECK(Learned == 1);
    char result[96]{}; Test_Unknown_Result(1, result);
    CHECK(std::strstr(result, "server ran") == nullptr);
    CHECK(std::strstr(result, "death received") != nullptr && std::strstr(result, "serialized 1") != nullptr);
    Test_Unknown_Result(0, result); CHECK(std::strstr(result, "no matched feedback") != nullptr);
    VirtualFree(base, 0, MEM_RELEASE);
    std::printf("shot_attribution: %d failed\n", Failures);
    return Failures != 0;
}
