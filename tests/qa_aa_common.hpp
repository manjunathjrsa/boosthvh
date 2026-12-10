// Shared harness for the tests/qa_aa_*.cpp anti-aim property tests (QA only; not used by the product).
//
//  - QA_CHECK / QA_FINISH: counted checks, first failures printed with details, exit code = failures > 0.
//  - qa::Rng: fixed-seed xorshift128+ so every run draws the same scenarios.
//  - Crossed-clamp guard: after this header every `clamp` in project headers included LATER goes through
//    std::qa_clamp, which records (file, line) whenever hi < lo (undefined for std::clamp, and the release STL does
//    not assert). qa::Crossed_Clamp_Count / QA_EXPECT_NO_CROSSED_CLAMPS() report them. The Standard Library is
//    included first (all public headers) so only project code is rewritten.
#pragma once

#include <__msvc_all_public_headers.hpp>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#include <cmath>
#include <limits>

namespace qa
{
    inline int Checks = 0;
    inline int Failures = 0;
    inline int Crossed_Clamp_Count = 0;
    inline int Crossed_Clamp_Distinct = 0;
    struct Crossed_Site { const char* File; int Line; int Hits; };
    inline Crossed_Site Crossed_Sites[64];

    inline void Note_Crossed_Clamp(const char* File, int Line)
    {
        ++Crossed_Clamp_Count;
        for (int i = 0; i < Crossed_Clamp_Distinct; ++i)
            if (Crossed_Sites[i].Line == Line && std::strcmp(Crossed_Sites[i].File, File) == 0) { ++Crossed_Sites[i].Hits; return; }
        if (Crossed_Clamp_Distinct < 64) Crossed_Sites[Crossed_Clamp_Distinct++] = { File, Line, 1 };
    }

    inline void Fail(const char* File, int Line, const char* Format, ...)
    {
        ++Failures;
        if (Failures > 25) return;
        std::printf("FAIL %s:%d: ", File, Line);
        va_list Args;
        va_start(Args, Format);
        std::vprintf(Format, Args);
        va_end(Args);
        std::printf("\n");
    }

    struct Rng
    {
        std::uint64_t S0, S1;
        explicit Rng(std::uint64_t Seed)
        {
            auto Mix = [&Seed]() { Seed += 0x9e3779b97f4a7c15ull; std::uint64_t Z = Seed; Z = (Z ^ (Z >> 30)) * 0xbf58476d1ce4e5b9ull; Z = (Z ^ (Z >> 27)) * 0x94d049bb133111ebull; return Z ^ (Z >> 31); };
            S0 = Mix(); S1 = Mix();
        }
        std::uint64_t Next64()
        {
            std::uint64_t X = S0; const std::uint64_t Y = S1; S0 = Y; X ^= X << 23; S1 = X ^ Y ^ (X >> 17) ^ (Y >> 26); return S1 + Y;
        }
        unsigned U32() { return static_cast<unsigned>(Next64() >> 32); }
        // [Lo, Hi]
        int Int(int Lo, int Hi) { return Lo + static_cast<int>(U32() % static_cast<unsigned>(Hi - Lo + 1)); }
        // [0, 1)
        float Unit() { return static_cast<float>(U32() >> 8) * (1.f / 16777216.f); }
        float Range(float Lo, float Hi) { return Lo + (Hi - Lo) * Unit(); }
        bool Coin(float P = .5f) { return Unit() < P; }
    };

    inline float From_Bits(std::uint32_t Bits) { float F; std::memcpy(&F, &Bits, sizeof(F)); return F; }
    inline bool Is_Finite(float F)
    {
        std::uint32_t Bits; std::memcpy(&Bits, &F, sizeof(Bits));
        volatile std::uint32_t Observed = Bits;
        return (Observed & 0x7f800000u) != 0x7f800000u;
    }
    inline float Quiet_Nan() { return From_Bits(0x7fc00000u); }
    inline float Infinity() { return From_Bits(0x7f800000u); }

    // Floats a hostile caller or a corrupted prediction could hand over
    inline const float* Nasty_Floats(int& Count)
    {
        static float List[16];
        static int N = 0;
        if (N == 0)
        {
            const float Values[] = { 0.f, -0.f, 1e-30f, -1e-30f, 1.f, -1.f, 360.f, -360.f, 1e9f, -1e9f, 3.4e38f, -3.4e38f };
            for (float V : Values) List[N++] = V;
            List[N++] = Quiet_Nan();
            List[N++] = Infinity();
            List[N++] = -Infinity();
        }
        Count = N;
        return List;
    }
}

namespace std
{
    template <class T>
    constexpr const T& qa_clamp(const T& Value, const T& Low, const T& High, const char* File = __builtin_FILE(), int Line = __builtin_LINE())
    {
        if (High < Low)
        {
            if (!__builtin_is_constant_evaluated()) qa::Note_Crossed_Clamp(File, Line);
        }
        return Value < Low ? Low : (High < Value ? High : Value);
    }
}

// Only project headers included after this point see the guard
#define clamp qa_clamp

namespace qa
{
    // Proves the guard sees a crossed clamp (and then forgets it), so "no crossed clamps" is not vacuous
    inline void Guard_Self_Test()
    {
        const int Before = Crossed_Clamp_Count, Distinct = Crossed_Clamp_Distinct;
        volatile int Low = 3, High = 1;
        const int Value = std::clamp(5, static_cast<int>(Low), static_cast<int>(High));
        ++Checks;
        if (Crossed_Clamp_Count != Before + 1) { ++Failures; std::printf("FAIL guard self test: crossed clamp not detected\n"); }
        Crossed_Clamp_Count = Before;
        Crossed_Clamp_Distinct = Distinct;
        (void)Value;
    }
}

#define QA_CHECK(Condition, ...) do { ++qa::Checks; if (!(Condition)) qa::Fail(__FILE__, __LINE__, __VA_ARGS__); } while (0)

#define QA_EXPECT_NO_CROSSED_CLAMPS() do { \
    ++qa::Checks; \
    if (qa::Crossed_Clamp_Count != 0) { \
        qa::Failures += 1; \
        for (int i_ = 0; i_ < qa::Crossed_Clamp_Distinct; ++i_) \
            std::printf("FAIL crossed std::clamp bounds (hi < lo) at %s:%d (%d hits)\n", qa::Crossed_Sites[i_].File, qa::Crossed_Sites[i_].Line, qa::Crossed_Sites[i_].Hits); \
    } } while (0)

#define QA_FINISH(Name) do { \
    std::printf("%s: %d checks, %d failures\n", Name, qa::Checks, qa::Failures); \
    return qa::Failures == 0 ? 0 : 1; } while (0)
