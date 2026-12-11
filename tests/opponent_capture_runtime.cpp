// Isolated adapter fixture. No game DLL is loaded or game process touched.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <string>
#include <vector>
#include "../src/anti_aim/Native_Animation_Model.hpp"
struct Setting { int Integer = 1; const char* String = "Maxpro"; };
Setting Interface_Opponent_Capture, Interface_Opponent_Capture_Name, Interface_Statistics_Log;
unsigned V7_Session = 1;
struct Global_Variables_Structure { float Real_Time = 10.f, Interval_Per_Tick = .01f; } Globals;
struct Player { int Pitch_Written = 0; float Pitch_Applied = 0.f, Network_Pitch = 0.f; } Players_Data[65];
struct Defense_Context
{
    bool Eye_Angles_Known = true, Firing = false, AA_Model_Guided = true;
    float Eye_Angles[2] = {180.09f, 225.f}; int Choked = 4, Movement = 0, AA_Model_Mode = 2;
    int AA_Model_Configured = 2; bool AA_Model_Mode_Mixed = false;
    unsigned Input_Command = 123, Configuration = 7;
    float Time = 9.7f, Speed = 900.f;
};
struct History
{
    bool Known = true;
    bool Find(float, Defense_Context&, float) { return Known; }
} Defense_Packet_History;
float Statistics_Anti_Aim_Lag() { return 9.8f; }
static const char* Name = "Maxpro";
void Statistics_Get_Name(int, char* name) { strcpy_s(name, 132, Name); }
static std::vector<std::string> Lines;
void Statistics_Log(const char* format, ...)
{
    char line[2048]; va_list args; va_start(args, format);
    int count = vsnprintf(line, sizeof(line), format, args); va_end(args);
    if (count < 0 || count >= sizeof(line)) { std::puts("FAIL: truncated capture record"); std::exit(1); }
    Lines.emplace_back(line);
}
#include "../src/diagnostics/Opponent_Capture.hpp"
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %d: %s\n", __LINE__, #x); return 1; } } while (0)
template<class T> static void Put(void* p, unsigned offset, T value)
{ std::memcpy(static_cast<char*>(p) + offset, &value, sizeof(value)); }
static void Map(unsigned address, size_t size)
{
    if (VirtualAlloc(reinterpret_cast<void*>(address), size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)
        != reinterpret_cast<void*>(address)) { std::puts("FAIL: fixture address unavailable"); std::exit(1); }
}
static void Jump(unsigned address, void* function)
{
    unsigned char code[5] = {0xe9}; int displacement = reinterpret_cast<unsigned>(function) - address - 5;
    std::memcpy(code + 1, &displacement, 4); std::memcpy(reinterpret_cast<void*>(address), code, 5);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(address), 5);
}
static int __fastcall Integer(void*, void*, const char* key, int)
{
    if (!std::strcmp(key, "userid")) return 3;
    if (!std::strcmp(key, "attacker")) return 1;
    if (!std::strcmp(key, "dmg_health")) return 100;
    if (!std::strcmp(key, "hitgroup")) return 1;
    return 0;
}
static int __fastcall Index(void*, void*, int id) { return id; }
static float __fastcall Float(void*, void*, const char* key, float)
{ return !std::strcmp(key, "x") ? 123.125f : !std::strcmp(key, "y") ? -43.375f : 64.75f; }
static void __fastcall Eye(void*, void*, float* out) { out[0] = 3.125f; out[1] = -5.375f; out[2] = 64.75f; }
static const char* __fastcall String(void*, void*, const char*, const char*) { return "weapon_awp"; }
int main()
{
    Map(0x24390000, 0x40000); Map(0x200a0000, 0x10000); Map(0x20020000, 0x10000); Map(0x24010000, 0x10000);
    Jump(0x200ace80, reinterpret_cast<void*>(Integer)); Jump(0x200ace90, reinterpret_cast<void*>(Float));
    Jump(0x20024660, reinterpret_cast<void*>(Index)); Jump(0x240132d0, reinterpret_cast<void*>(Eye));
    Jump(0x200acea0, reinterpret_cast<void*>(String));
    alignas(16) unsigned char enemy[5000]{}, local[5000]{};
    Put(enemy, 0, 607350148u); Put(enemy, 104, 8.f); Put(enemy, 4124, 180.09f); Put(enemy, 4128, 225.f);
    Put(enemy, 692, 1u); Put(local, 668, 100.f);
    *reinterpret_cast<void**>(607726732) = &Globals;
    *reinterpret_cast<void**>(607867332) = local;
    *reinterpret_cast<void**>(607973860u + ((3u - 4097u) << 4)) = enemy;
    const auto original = std::vector<unsigned char>(enemy, enemy + sizeof(enemy));
    Opponent_Capture_Snapshot(3, enemy);
    CHECK(Lines.size() == 2 && Lines.back().find("\"pitch\":180.0900") != std::string::npos);
    Opponent_Capture_Snapshot(3, enemy); CHECK(Lines.size() == 2);
    Players_Data[3] = {1, 90.f, 180.09f}; Put(enemy, 4124, 90.f);
    Opponent_Capture_Snapshot(3, enemy); CHECK(Lines.size() == 2); // our rewrite is not a new remote pitch
    Put(enemy, 4128, 226.f); Opponent_Capture_Snapshot(3, enemy);
    CHECK(Lines.back().find("\"pitch_preserved\":1") != std::string::npos);
    unsigned methods[9]{}; methods[1] = 0x200acf10; methods[6] = 0x200ace80; methods[7] = 0x200ace90;
    methods[8] = 0x200acea0;
    const unsigned* event = methods;
    Opponent_Capture_Event(&event, "weapon_fire", 1);
    Opponent_Capture_Event(&event, "bullet_impact", 1);
    CHECK(Lines.back().find("123.1250,-43.3750,64.7500") != std::string::npos);
    CHECK(Lines.back().find("\"eye_valid\":1") != std::string::npos);
    Opponent_Capture_Event(&event, "player_hurt", 1);
    CHECK(Lines.back().find("\"attacker\":1,\"victim\":3") != std::string::npos);
    CHECK(Lines.back().find("\"hitgroup\":1") != std::string::npos);
    CHECK(Lines.back().find("\"weapon\":\"weapon_awp\"") != std::string::npos);
    CHECK(Lines.back().find("\"my_input\":123") != std::string::npos);
    CHECK(Lines.back().find("\"my_configuration\":7") != std::string::npos);
    CHECK(Lines.back().find("\"my_history_age\":0.1000") != std::string::npos);
    Defense_Packet_History.Known = false;
    Opponent_Capture_Event(&event, "player_hurt", 1);
    CHECK(Lines.back().find("\"my_history\":0") != std::string::npos);
    CHECK(Lines.back().find("\"my_input\":0") != std::string::npos);
    CHECK(Lines.back().find("\"my_history_age\":-1.0000") != std::string::npos);
    Defense_Packet_History.Known = true;
    Name = "Maxpro\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\\"\\";
    Globals.Real_Time += 1.f; Opponent_Capture_Event(&event, "bullet_impact", 1);
    // Apart from the intentional fixture mutations, telemetry leaves the
    // entire entity byte-for-byte unchanged (including network eye angles).
    auto expected = original; Put(expected.data(), 4124, 90.f); Put(expected.data(), 4128, 226.f);
    CHECK(!std::memcmp(enemy, expected.data(), expected.size()));
    FILE* output = nullptr; fopen_s(&output, "build/tests/opponent_capture_fixture.log", "wb");
    if (output) { for (const auto& line : Lines) std::fprintf(output, "%s\n", line.c_str()); std::fclose(output); }
    std::puts("PASS: native-address adapter fixture, raw/preserved pitch, float impact/eye coordinates, JSON size and read-only entity state.");
    return 0;
}
