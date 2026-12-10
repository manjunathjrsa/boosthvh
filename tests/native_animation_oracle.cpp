#include "../src/anti_aim/Native_Animation_Model.hpp"
#include "../src/anti_aim/Native_Animation_Profile.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <array>
#include "../third_party/Redirection_Manager/Redirection_Manager.hpp"
static bool V7_Readable(const void* pointer, size_t bytes)
{
    MEMORY_BASIC_INFORMATION info{};
    if (!pointer || !VirtualQuery(pointer, &info, sizeof(info)) || info.State != MEM_COMMIT
        || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    const auto start = reinterpret_cast<std::uintptr_t>(pointer);
    return start + bytes >= start && start + bytes <= reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
}
#include "../src/anti_aim/Native_Animation_Runtime.hpp"

// Runs the exact installed v34 body-yaw and ConvergeAngles machine code in
// an isolated process, WITHOUT initializing either game DLL. Only engine
// dependencies are replaced: clock, cvars, velocity, sqrt and SetOuterBodyYaw.
// The unresolved CRT remainder thunk is bound to the system's x87 _CIfmod.
// Client BodyYaw is exercised through the real project's six-byte hook and
// seven-byte trampoline; its native math and the server routine stay intact.
static float Clock[16], Rate[16], Face[16], Velocity[3], Body;
template<class T> static void Put(void* p, unsigned offset, T value)
{ std::memcpy(static_cast<char*>(p) + offset, &value, sizeof(value)); }
template<class T> static T Get(void* p, unsigned offset)
{ T value; std::memcpy(&value, static_cast<char*>(p) + offset, sizeof(value)); return value; }
static void Write(unsigned address, const void* bytes, unsigned size)
{
    DWORD old; if (!VirtualProtect(reinterpret_cast<void*>(address), size, PAGE_EXECUTE_READWRITE, &old)) std::abort();
    std::memcpy(reinterpret_cast<void*>(address), bytes, size);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(address), size);
    DWORD unused; VirtualProtect(reinterpret_cast<void*>(address), size, old, &unused);
}
static void Jump(unsigned address, const void* function)
{
    unsigned char bytes[5] = {0xe9};
    const int relative = static_cast<int>(reinterpret_cast<unsigned>(function) - address - 5);
    std::memcpy(bytes + 1, &relative, 4); Write(address, bytes, 5);
}
static void Pointer(unsigned address, const void* value) { Write(address, &value, 4); }
static void __fastcall GetVelocity(void*, void*, float* out) { std::memcpy(out, Velocity, 12); }
static float __fastcall SetBody(void*, void*, float value) { Body = value; return value; }
static float __cdecl SquareRoot(float value) { return std::sqrt(value); }
static void* Body_Trampoline;
static void __fastcall Body_Detour(void* state, void*)
{ reinterpret_cast<void(__thiscall*)(void*)>(Body_Trampoline)(state); }
static unsigned Random = 0x31415926;
static float Draw(float scale)
{ Random = Random * 1664525u + 1013904223u; return (Random >> 8) * (scale / 16777216.f); }
int main()
{
    unsigned tested = 0;
    for (bool server : {false, true})
    {
        const wchar_t* path = server
            ? L"C:\\Program Files (x86)\\Counter-Strike Source\\cstrike\\bin\\server.dll"
            : L"C:\\Program Files (x86)\\Counter-Strike Source\\cstrike\\bin\\client.dll";
        HMODULE module = LoadLibraryExW(path, nullptr, DONT_RESOLVE_DLL_REFERENCES);
        const unsigned base = server ? 0x22000000 : 0x24000000;
        if (reinterpret_cast<unsigned>(module) != base)
        { std::printf("FAIL: installed v34 %s DLL missing or relocated\n", server ? "server" : "client"); return 1; }
        const auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
        const auto* pe = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
        if (pe->FileHeader.TimeDateStamp != (server ? 0x4a959276u : 0x4a9590e7u)
            || pe->OptionalHeader.SizeOfImage != (server ? 0x642000u : 0x479000u)) return 2;
        const unsigned body = server ? 0x220c5980 : 0x2400a6e0;
        const unsigned converge = server ? 0x220c4aa0 : 0x24009ce0;
        if (!server && !AA_Client_Profile(reinterpret_cast<void*>(body + 6), reinterpret_cast<void*>(converge))) return 5;
        std::array<unsigned char, 600> original{}; std::memcpy(original.data(), reinterpret_cast<void*>(body), original.size());
        std::array<unsigned char, 241> original_converge{}; std::memcpy(original_converge.data(), reinterpret_cast<void*>(converge), original_converge.size());
        if (!server)
        {
            Body_Trampoline = Redirection_Manager::Redirect_Function(1, reinterpret_cast<void*>(body), reinterpret_cast<void*>(Body_Detour));
            if (*reinterpret_cast<unsigned char*>(body) != 0x68 || *reinterpret_cast<unsigned char*>(body + 5) != 0xc3) return 11;
            if (AA_Code_Hash(reinterpret_cast<void*>(body + 5), 486) == 0x9f218226u) return 12;
            if (!AA_Client_Profile(reinterpret_cast<void*>(body + 6), reinterpret_cast<void*>(converge))) return 13;
            unsigned char corrupt = original[32] ^ 1u;
            Write(body + 32, &corrupt, 1);
            if (AA_Client_Profile(reinterpret_cast<void*>(body + 6), reinterpret_cast<void*>(converge))) return 14;
            Write(body + 32, &original[32], 1);
        }
        auto remainder = GetProcAddress(LoadLibraryW(L"msvcrt.dll"), "_CIfmod");
        if (!remainder) return 8;
        Jump(server ? 0x223dd1fa : 0x242bddea, reinterpret_cast<void*>(remainder));
        using Normalize = float(__cdecl*)(float);
        auto normalize = reinterpret_cast<Normalize>(server ? 0x223743b0 : 0x2424e740);
        for (float angle : {-4096.f, -1080.f, -540.f, -360.f, -180.f, -0.f, .25f, 180.f, 360.f, 540.f, 1080.f, 4096.f})
            if (normalize(angle) != AA_Wrap(angle)) return 9;
        if (!server) Jump(0x2404b3a0, reinterpret_cast<void*>(GetVelocity));
        Pointer(server ? 0x225478f0 : 0x243a0070, reinterpret_cast<void*>(SquareRoot));
        Pointer(server ? 0x225774a0 : 0x24392c8c, Clock);
        Pointer(server ? 0x2254eb00 : 0x243a2528, Rate);
        Pointer(server ? 0x2254eb48 : 0x243a2570, Face);
        Put(Rate, 12, "mp_feetyawrate"); Put(Face, 12, "mp_facefronttime");
        unsigned char outer[1024]{};
        void* table[16]{}; table[9] = reinterpret_cast<void*>(SetBody);
        alignas(16) unsigned char state[128]{};
        for (int scenario = 0; scenario < 240; ++scenario)
        {
            AA_Animation_State model;
            model.Eye = Draw(720.f) - 360.f; model.Goal = Draw(360.f) - 180.f;
            model.Feet = Draw(360.f) - 180.f; model.Last_Turn = Draw(3.f);
            model.Max_Body = scenario % 3 == 0 ? 60.f : scenario % 3 == 1 ? 90.f : 75.f;
            model.Leg_Mode = scenario % 3; model.Initialized = scenario % 4 != 0;
            Put(state, 0, table); Put(state, 0x14, outer);
            Put(state, 8, model.Max_Body); Put(state, 12, model.Leg_Mode);
            Put(state, 0x20, model.Goal); Put(state, 0x24, model.Feet);
            Put(state, 0x28, model.Initialized); Put(state, 0x34, model.Last_Turn);
            for (int tick = 0; tick < 400; ++tick)
            {
                AA_Animation_Input in;
                in.Time = 5.f + tick * .015f; in.Dt = scenario & 1 ? .01f : .015f;
                in.Eye = tick % 43 == 0 ? 540.f : Draw(360.f) - 180.f;
                // Long idle runs exercise face-front timeout; later movement
                // alternates between thresholds, backwards and arbitrary yaw.
                if (scenario % 5 && tick > 210) { in.X = Draw(500.f) - 250.f; in.Y = Draw(500.f) - 250.f; }
                else if (scenario % 7 == 0) in.X = .5f;
                in.Rate = scenario % 2 ? 720.f : 612.f; in.Face_Front = scenario % 2 ? 3.f : .5f;
                Clock[3] = in.Time; Clock[4] = in.Dt; Rate[10] = in.Rate; Face[10] = in.Face_Front;
                Velocity[0] = in.X; Velocity[1] = in.Y;
                Put(outer, 0x22c, in.X); Put(outer, 0x230, in.Y); Put(state, 0x18, in.Eye);
                if (!server && !scenario && !tick)
                {
                    AA_Animation_State captured; AA_Animation_Input captured_input;
                    int status = -1;
                    if (!AA_Read_Native(state, Velocity, in.Dt, captured, captured_input, outer, &status) || status != 0
                        || captured.Goal != model.Goal || captured.Feet != model.Feet
                        || captured.Max_Body != model.Max_Body || captured_input.Rate != in.Rate
                        || captured_input.Time != in.Time || captured_input.Face_Front != in.Face_Front) return 6;
                    Put(Rate, 12, "wrong_cvar");
                    if (AA_Read_Native(state, Velocity, in.Dt, captured, captured_input, outer, &status) || status != 7) return 7;
                    Put(Rate, 12, "mp_feetyawrate");
                    if (AA_Read_Native(state, Velocity, in.Dt, captured, captured_input, state, &status) || status != 4) return 10;
                }
                using Native = void(__thiscall*)(void*);
                reinterpret_cast<Native>(body)(state);
                AA_Animation_Step(model, in);
                const float error = std::fabs(AA_Wrap(model.Feet - Get<float>(state, 0x24)));
                const float goal_error = std::fabs(AA_Wrap(model.Goal - Get<float>(state, 0x20)));
                if (error > .01f || goal_error > .01f || std::fabs(model.Last_Turn - Get<float>(state, 0x34)) > .001f
                    || std::fabs(AA_Wrap(Body - AA_Wrap(model.Eye - model.Feet))) > .01f)
                {
                    std::printf("FAIL %s scenario %d tick %d feet %.6f native %.6f goal %.6f native %.6f\n",
                        server ? "server" : "client", scenario, tick, model.Feet, Get<float>(state, 0x24), model.Goal, Get<float>(state, 0x20));
                    return 3;
                }
                ++tested;
            }
        }
        if (!server)
        {
            Write(body, original.data(), 7);
            VirtualFree(Body_Trampoline, 0, MEM_RELEASE); Body_Trampoline = nullptr;
        }
        if (std::memcmp(original.data(), reinterpret_cast<void*>(body), original.size())
            || std::memcmp(original_converge.data(), reinterpret_cast<void*>(converge), original_converge.size())) return 4;
        FreeLibrary(module);
    }
    std::printf("PASS: %u native body-yaw steps; client through actual six-byte hook; old guard rejected, fixed guard accepted, code corruption rejected; engine dependencies stubbed.\n", tested);
    return 0;
}
