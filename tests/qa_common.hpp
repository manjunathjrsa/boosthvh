#pragma once
// Shared helpers for the qa_*.cpp property/fuzz tests (aim, resolver, prediction).
// Everything here must stay correct under /fp:fast: finiteness is tested on the bits, never with isfinite/isnan.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <map>
#include <string>

namespace QA
{
    inline int Checks = 0, Failures = 0;

    inline void Check(bool Value, const char* Name, long Detail = 0)
    {
        ++Checks;
        if (!Value)
        {
            static std::map<std::string, int> Seen;
            ++Failures;
            if (++Seen[Name] <= 3) std::printf("FAIL: %s (detail %ld)\n", Name, Detail);
        }
    }

    inline bool Finite(float Value)
    {
        std::uint32_t Bits;
        std::memcpy(&Bits, &Value, sizeof(Bits));
        volatile std::uint32_t Observed = Bits;
        return (Observed & 0x7f800000u) != 0x7f800000u;
    }

    inline float From_Bits(std::uint32_t Bits)
    {
        float Value;
        std::memcpy(&Value, &Bits, sizeof(Value));
        return Value;
    }

    struct Rng
    {
        std::uint32_t State;
        explicit Rng(std::uint32_t Seed = 1) : State(Seed ? Seed : 0x9e3779b9u) {}
        std::uint32_t Next()
        {
            State ^= State << 13; State ^= State >> 17; State ^= State << 5;
            return State;
        }
        int Int(int Low, int High) { return Low + static_cast<int>(Next() % static_cast<std::uint32_t>(High - Low + 1)); }
        bool Chance(int Percent) { return Int(0, 99) < Percent; }
        float Unit() { return (Next() >> 8) * (1.f / 16777216.f); }
        float Range(float Low, float High) { return Low + (High - Low) * Unit(); }
        // Finite, adversarial: mixes zeros, denormals, huge values, and ordinary ranges.
        float Wild()
        {
            switch (Next() % 14)
            {
            case 0: return 0.f;
            case 1: return -0.f;
            case 2: return 1e-30f;
            case 3: return -1e-30f;
            case 4: return 1e12f;
            case 5: return -1e12f;
            case 6: return Range(-1.f, 1.f);
            case 7: return Range(-360.f, 360.f);
            case 8: return Range(-4096.f, 4096.f);
            case 9: return Range(-1e6f, 1e6f);
            case 10: return Range(-1e9f, 1e9f);
            case 11: return 1e-7f;
            case 12: return Range(0.f, 0.02f);
            default: return Range(-90.f, 90.f);
            }
        }
        // Non-finite or finite, uniformly over bit patterns.
        float Any_Bits() { return From_Bits(Next()); }
        float Non_Finite()
        {
            switch (Next() % 4)
            {
            case 0: return From_Bits(0x7f800000u);
            case 1: return From_Bits(0xff800000u);
            case 2: return From_Bits(0x7fc00000u);
            default: return From_Bits(0xffc00001u);
            }
        }
    };

    inline int Finish(const char* Name)
    {
        std::printf("%s: %d checks, %d failures\n", Name, Checks, Failures);
        return Failures ? 1 : 0;
    }
}
