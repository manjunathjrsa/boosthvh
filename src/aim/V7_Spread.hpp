#pragma once

// The installed client seeds at FX_FireBullets 0x241D5230 and sums four
// RandomFloat(-.5,.5) draws into x/y. vstdlib exports an independent stream;
// this sampler never reseeds the engine's shared random generator.
struct V7_Spread_Model
{
    bool Checked = false, Ready = false;
    float Samples[64][2]{};
    const char* Status = "spread model not initialized";
    bool Initialize()
    {
        if (Checked) return Ready;
        Checked = true;
        HMODULE library = GetModuleHandleW(L"vstdlib.dll");
        if (!library) { Status = "vstdlib unavailable"; return false; }
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(library);
        const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(reinterpret_cast<const unsigned char*>(library) + dos->e_lfanew);
        if (pe->FileHeader.TimeDateStamp != 0x4472151a || pe->OptionalHeader.SizeOfImage != 0x1e000)
        { Status = "private RNG build is unverified"; return false; }
        using Construct = void*(__thiscall*)(void*);
        using Seed = void(__thiscall*)(void*, int);
        using Uniform = float(__thiscall*)(void*, float, float);
        const auto construct = reinterpret_cast<Construct>(GetProcAddress(library, "??0CUniformRandomStream@@QAE@XZ"));
        const auto seed = reinterpret_cast<Seed>(GetProcAddress(library, "?SetSeed@CUniformRandomStream@@UAEXH@Z"));
        const auto uniform = reinterpret_cast<Uniform>(GetProcAddress(library, "?RandomFloat@CUniformRandomStream@@UAEMMM@Z"));
        if (!construct || !seed || !uniform) { Status = "private stream exports unavailable"; return false; }
        const unsigned char ctor_bytes[6] = {0x8b,0xc1,0x33,0xc9,0xc7,0x00};
        const unsigned char seed_bytes[6] = {0x8b,0x44,0x24,0x04,0x33,0xd2};
        const unsigned char client_bytes[7] = {0x55,0xff,0x15,0xc4,0x21,0x2f,0x24};
        if (memcmp(reinterpret_cast<const void*>(construct), ctor_bytes, 6)
            || memcmp(reinterpret_cast<const void*>(seed), seed_bytes, 6)
            || memcmp(reinterpret_cast<const void*>(0x241d5230), client_bytes, 7))
        { Status = "spread binary signatures differ"; return false; }
        alignas(16) unsigned char stream[160]{}; // inspected CUniformRandomStream is 0x8c bytes
        construct(stream);
        auto pair = [&](int value, float* out)
        {
            seed(stream, value);
            const float x1 = uniform(stream, -.5f, .5f), x2 = uniform(stream, -.5f, .5f);
            const float y1 = uniform(stream, -.5f, .5f), y2 = uniform(stream, -.5f, .5f);
            out[0] = x1 + x2; out[1] = y1 + y2;
        };
        float reference[2]; pair(33, reference);
        Ready = std::fabs(reference[0] - -.041726127f) < .00002f && std::fabs(reference[1] - -.015735209f) < .00002f;
        if (!Ready)
        {
            Status = "seed-32 coefficient verification failed";
            Statistics_Log("SPREAD MODEL -> unavailable | seed 33 coefficients %.8f %.8f", reference[0], reference[1]);
            return false;
        }
        for (int sample = 0; sample < 64; ++sample) pair(sample * 4 + 1, Samples[sample]);
        Status = "64 private seeds; conditional geometry score";
        Statistics_Log("SPREAD MODEL -> verified private stream and seed-32 coefficients | 64 stratified seeds | shared RNG untouched");
        return true;
    }
    template <typename Hit, typename Budget> bool Allow(float minimum, float spread, const float* forward,
        const float* right, const float* up, Hit hit, Budget over_budget)
    {
        if (minimum <= 0.f) return true;
        if (!Initialize()) return true; // exact compensated ray remains mandatory
        const int required = static_cast<int>(std::ceil(std::clamp(minimum, 0.f, 1.f) * 64.f));
        int hits = 0;
        for (int sample = 0; sample < 64; ++sample)
        {
            if (over_budget()) { Status = "sampling budget exhausted; exact ray retained"; return true; }
            float ray[3], length = 0.f;
            for (int axis = 0; axis < 3; ++axis)
            {
                ray[axis] = forward[axis] + Samples[sample][0] * spread * right[axis] + Samples[sample][1] * spread * up[axis];
                length += ray[axis] * ray[axis];
            }
            if (length > 1e-8f)
            {
                length = std::sqrt(length); for (float& value : ray) value /= length;
                hits += hit(ray) ? 1 : 0;
            }
            if (hits >= required) { Status = "conditional spread threshold passed"; return true; }
            if (hits + 63 - sample < required) { Status = "conditional spread threshold rejected"; return false; }
        }
        return hits >= required;
    }
};
V7_Spread_Model V7_Spread;
