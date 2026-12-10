#include "../src/render/Hit_Sound_Wave.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static void Check(bool Ok, const char* Reason)
{
    if (!Ok)
    {
        std::printf("FAIL: %s\n", Reason);
        std::exit(1);
    }
}

static std::uint32_t Read32(const unsigned char* At) { std::uint32_t V; std::memcpy(&V, At, 4); return V; }
static std::uint16_t Read16(const unsigned char* At) { std::uint16_t V; std::memcpy(&V, At, 2); return V; }
static std::int16_t Sample(const std::vector<unsigned char>& Wav, int Index)
{
    std::int16_t V;
    std::memcpy(&V, Wav.data() + Hit_Sound_Header_Size + Index * 2, 2);
    return V;
}

int main()
{
    // Sizes: 90 ms at 22.05 kHz is 1984 samples
    Check(Hit_Sound_Size(90) == Hit_Sound_Header_Size + 1984 * 2, "size of a 90 ms tone");
    Check(Hit_Sound_Size(9) == 0 && Hit_Sound_Size(1001) == 0 && Hit_Sound_Size(-5) == 0, "unusable lengths give no sound");

    std::vector<unsigned char> Wav(Hit_Sound_Size(90));
    const std::size_t Written = Hit_Sound_Build(Wav.data(), Wav.size(), 1500.f, 90, 0.5f);
    Check(Written == Wav.size(), "build returns the full size");

    // A header PlaySound accepts: RIFF/WAVE, PCM, mono, 16 bit, sizes that add up
    Check(!std::memcmp(Wav.data(), "RIFF", 4) && !std::memcmp(Wav.data() + 8, "WAVEfmt ", 8) && !std::memcmp(Wav.data() + 36, "data", 4), "chunk tags");
    Check(Read32(Wav.data() + 4) == Wav.size() - 8, "RIFF size is file size minus 8");
    Check(Read32(Wav.data() + 16) == 16 && Read16(Wav.data() + 20) == 1 && Read16(Wav.data() + 22) == 1 && Read16(Wav.data() + 34) == 16, "PCM mono 16 bit");
    Check(Read32(Wav.data() + 24) == 22050 && Read32(Wav.data() + 28) == 44100 && Read16(Wav.data() + 32) == 2, "rate, byte rate and block align agree");
    Check(Read32(Wav.data() + 40) == Wav.size() - Hit_Sound_Header_Size, "data size matches what follows");

    // No click: starts at silence, ends nearly silent, never above the requested amplitude
    const int Samples = static_cast<int>((Wav.size() - Hit_Sound_Header_Size) / 2);
    Check(Sample(Wav, 0) == 0, "first sample is zero");
    Check(std::abs(Sample(Wav, Samples - 1)) < 200, "last sample is nearly silent");
    int Peak = 0;
    for (int I = 0; I < Samples; ++I) Peak = std::max(Peak, std::abs(static_cast<int>(Sample(Wav, I))));
    Check(Peak <= static_cast<int>(0.5f * 32767.f) + 1 && Peak > 0.3f * 32767.f, "peak is near the requested amplitude and never above it");

    // The 2 ms attack ramp: without it a sine reaches full scale within a few samples, which is an audible click
    int Start = 0;
    for (int I = 0; I < 10; ++I) Start = std::max(Start, std::abs(static_cast<int>(Sample(Wav, I))));
    Check(Start < Peak * 3 / 10, "the first samples ramp up instead of starting at full scale");

    // The envelope decays: the last quarter is much quieter than the second quarter
    int Early = 0, Late = 0;
    for (int I = Samples / 4; I < Samples / 2; ++I) Early = std::max(Early, std::abs(static_cast<int>(Sample(Wav, I))));
    for (int I = Samples * 3 / 4; I < Samples; ++I) Late = std::max(Late, std::abs(static_cast<int>(Sample(Wav, I))));
    Check(Late * 4 < Early, "tone decays");

    // Pitch: count sign changes; a sine of f Hz over T s crosses zero about 2 f T times
    auto Crossings = [&](const std::vector<unsigned char>& W) {
        int Count = 0, Prev = 0;
        const int N = static_cast<int>((W.size() - Hit_Sound_Header_Size) / 2);
        for (int I = 0; I < N; ++I)
        {
            const int Sign = Sample(W, I) > 0 ? 1 : (Sample(W, I) < 0 ? -1 : 0);
            if (Sign && Prev && Sign != Prev) ++Count;
            if (Sign) Prev = Sign;
        }
        return Count;
    };
    const int High = Crossings(Wav);
    std::vector<unsigned char> Low_Wav(Hit_Sound_Size(90));
    Check(Hit_Sound_Build(Low_Wav.data(), Low_Wav.size(), 700.f, 90, 0.5f) == Low_Wav.size(), "build a lower tone");
    const int Low = Crossings(Low_Wav);
    Check(High > Low * 2 - 6 && High < Low * 3, "1500 Hz crosses zero about twice as often as 700 Hz");
    Check(std::abs(High - 2 * 1500 * 90 / 1000) < 12, "crossing count matches the frequency");

    // Deterministic: the same arguments give the same bytes
    std::vector<unsigned char> Again(Wav.size());
    Hit_Sound_Build(Again.data(), Again.size(), 1500.f, 90, 0.5f);
    Check(Again == Wav, "output is deterministic");

    // Bad arguments write nothing and report 0; a larger buffer than needed is fine
    std::vector<unsigned char> Small(100, 0xAA);
    Check(Hit_Sound_Build(Small.data(), Small.size(), 1500.f, 90, 0.5f) == 0 && Small[0] == 0xAA, "buffer too small writes nothing");
    Check(Hit_Sound_Build(nullptr, 5000, 1500.f, 90, 0.5f) == 0, "null buffer");
    Check(Hit_Sound_Build(Wav.data(), Wav.size(), 50.f, 90, 0.5f) == 0 && Hit_Sound_Build(Wav.data(), Wav.size(), 9000.f, 90, 0.5f) == 0, "pitch out of range");
    Check(Hit_Sound_Build(Wav.data(), Wav.size(), 1500.f, 90, 0.f) == 0 && Hit_Sound_Build(Wav.data(), Wav.size(), 1500.f, 90, 1.5f) == 0, "amplitude out of range");
    Check(Hit_Sound_Build(Wav.data(), Wav.size(), 1500.f, 5, 0.5f) == 0, "length out of range");
    std::vector<unsigned char> Large(Wav.size() + 500);
    Check(Hit_Sound_Build(Large.data(), Large.size(), 1500.f, 90, 0.5f) == Wav.size(), "oversized buffer returns the tone size");

    std::puts("hit_sound_wave: all checks passed");
    return 0;
}
