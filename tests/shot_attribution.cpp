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
using std::min;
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
struct Statistics_Anti_Aim_Structure
{
    float Angle;
    __int8 Has_Angle, State;
    int Enemy_Shots, Hurts, Head_Hurts, Deaths;
} Statistics_Anti_Aim[128];
int Statistics_Anti_Aim_Count;
__int8 Statistics_Last_Hurt_Has_Angle, Statistics_Last_Hurt_State;
float Statistics_Last_Hurt_Angle;
float Statistics_Freestand_Shots[2]{}, Statistics_Freestand_Head_Hits[2]{};
int Anti_Aim_Freestand_Side, Fired_State, Has_Angle = 1, Move_State = 2;
float Anti_Bruteforce_Angles[] = {-37.5f, 82.25f};
int Anti_Bruteforce_Angles_Count = 2;
int Statistics_Anti_Aim_Fired_State() { return Fired_State; }
int Anti_Aim_Pitches() { return 2; }
__int8 Statistics_Anti_Aim_Has_Angle() { return Has_Angle; }
__int8 Statistics_My_Move_State() { return Move_State; }
void Statistics_Freestand_Evaluate() {}
char Statistics_Alive_State_Text[256] = "me: air, speed 321";
float Statistics_Alive_State_Real_Time;
int State_Now_Calls;
void Statistics_Format_My_State_Now(char* text, int size)
{
    ++State_Now_Calls;
    std::snprintf(text, size, "me: current fixture");
}
void Statistics_Format_Speed_Before(char* text, int size)
{
    std::snprintf(text, size, " | speed before the hit 456");
}
std::string Table_Log;
void Statistics_Print(const char* format, ...)
{
    char text[1024]; va_list args; va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args); va_end(args);
    Table_Log += text; Table_Log += '\n';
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
void Test_Reporting(unsigned char* player)
{
    auto& local = *reinterpret_cast<void**>(607867332);
    local = player;
    char text[256];
    Globals.Real_Time = 10.f;
    State_Now_Calls = 0;
    player[308] = 0;
    for (float age : {0.f, .25f, 1.5f})
    {
        Statistics_Alive_State_Real_Time = Globals.Real_Time - age;
        Statistics_Format_My_State(text, sizeof(text));
        char expected[256];
        std::snprintf(expected, sizeof(expected), "me: air, speed 321, cached sample age %.0f ms", age * 1000.f);
        CHECK(std::strcmp(text, expected) == 0);
    }
    CHECK(State_Now_Calls == 0);
    for (float age : {-.25f, 1.75f})
    {
        Statistics_Alive_State_Real_Time = Globals.Real_Time - age;
        Statistics_Format_My_State(text, sizeof(text));
        CHECK(std::strcmp(text, "me: current fixture") == 0);
    }
    Statistics_Alive_State_Real_Time = 9.75f;
    player[308] = 2;
    Statistics_Format_My_State(text, sizeof(text));
    CHECK(std::strcmp(text, "me: current fixture") == 0);
    local = nullptr;
    Statistics_Format_My_State(text, sizeof(text));
    CHECK(std::strcmp(text, "me: current fixture") == 0 && State_Now_Calls == 4);
    local = player;
    player[308] = 0;

    for (int has_angle : {0, 1}) for (int state : {0, 2, 20})
    {
        Statistics_Anti_Aim_Count = 0;
        Has_Angle = has_angle; Fired_State = state; Move_State = 2;
        const float angle = state == 0 ? -37.5f : 82.25f;
        CHECK(Statistics_Anti_Aim_Angle() == angle);
        char angle_text[32];
        std::snprintf(angle_text, sizeof(angle_text), has_angle ? "%.1f" : "none", angle);
        const std::string estimate = std::string("legacy arm estimate ") + angle_text;
        const std::string suffix = " | me: air, speed 321, cached sample age 250 ms | speed before the hit 456";
        for (int hurt : {0, 1})
        {
            Statistics_On_Shot_At_Me(3, hurt, 12.f);
            CHECK(Last_Log == std::string("SHOT AT ME -> fixture (#3) | ") +
                (hurt ? "hit me" : "missed by 12 units") + " | " + estimate + suffix);
        }
        for (int hitgroup : {1, 2})
        {
            Fired_State = state; Has_Angle = has_angle; Move_State = 2;
            Statistics_On_Hurt_By(3, hitgroup, 40);
            CHECK(Last_Log == "HURT BY    -> fixture (#3) | " + estimate +
                (hitgroup == 1 ? " | head, 40 dmg" : " | chest, 40 dmg") + suffix);
            CHECK(Statistics_Last_Hurt_Angle == angle && Statistics_Last_Hurt_Has_Angle == has_angle);
            // Death must retain the hurt attribution even if the current arm changes.
            Fired_State = state == 0 ? 2 : 0; Has_Angle = !has_angle; Move_State = 0;
            Statistics_On_Killed_By(3, hitgroup == 1);
            CHECK(Last_Log == "KILLED BY  -> fixture (#3) | " + estimate +
                (hitgroup == 1 ? " | headshot" : " | body"));
            CHECK(Statistics_Local_Death_Real_Time == Globals.Real_Time);
        }
        CHECK(Statistics_Anti_Aim_Count == 1);
        const auto& entry = Statistics_Anti_Aim[0];
        CHECK(entry.Angle == angle && entry.Has_Angle == has_angle && entry.State == 2);
        CHECK(entry.Enemy_Shots == 2 && entry.Hurts == 2 && entry.Head_Hurts == 1 && entry.Deaths == 2);
        Table_Log.clear(); Test_Anti_Aim_Table();
        CHECK(Table_Log.find("per legacy arm estimate)") != std::string::npos);
        char row[256];
        std::snprintf(row, sizeof(row), "%19s %6s %6d %6d %6d %6d %5.0f%% %5.0f%%\n",
            "air", angle_text, 2, 2, 1, 2, 100., 50.);
        CHECK(Table_Log.find(row) != std::string::npos);
    }
    // The shared angle formatter's resolver-facing numeric/none output stays unchanged.
    Statistics_Format_Angle(text, sizeof(text), 1, -12.5f);
    CHECK(std::strcmp(text, "-12.5") == 0);
    Statistics_Format_Angle(text, sizeof(text), 0, -12.5f);
    CHECK(std::strcmp(text, "none") == 0);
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
    const auto local_address = static_cast<std::uintptr_t>(607867332);
    void* local_base = reinterpret_cast<void*>(local_address & ~static_cast<std::uintptr_t>(65535));
    if (VirtualAlloc(local_base, 65536, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != local_base) return 2;
    unsigned char player[512]{};
    Test_Reporting(player);
    VirtualFree(local_base, 0, MEM_RELEASE);
    VirtualFree(base, 0, MEM_RELEASE);
    std::printf("shot_attribution: %d failed\n", Failures);
    return Failures != 0;
}
