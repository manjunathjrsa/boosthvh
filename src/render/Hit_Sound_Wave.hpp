#pragma once

// A short hit tone as an in-memory WAV (16-bit mono PCM), built at run time so no sound file has to be embedded.
// A sine with a 2 ms attack (no click at the start) and an exponential decay to nearly zero at the end (no click there
// either). Engine-free: Event_Processor.hpp plays the result through the commentator's sound thread, and
// tests/hit_sound_wave.cpp checks the header, the envelope and the pitch.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

constexpr int Hit_Sound_Rate = 22050;
constexpr int Hit_Sound_Header_Size = 44;

// Bytes needed for a tone of this length (header included); 0 for a length that makes no sound or would not fit a WAV.
inline std::size_t Hit_Sound_Size(int Milliseconds)
{
	if (Milliseconds < 10 || Milliseconds > 1000) return 0;
	const std::size_t Samples = static_cast<std::size_t>(Hit_Sound_Rate) * static_cast<std::size_t>(Milliseconds) / 1000;
	return Hit_Sound_Header_Size + Samples * 2;
}

// Writes the WAV into Buffer and returns its size, or 0 when the buffer is too small or an argument is out of range.
// Amplitude is a fraction of full scale, at most 0.9: a hit tone must not be able to clip or startle.
inline std::size_t Hit_Sound_Build(unsigned char* Buffer, std::size_t Capacity, float Frequency, int Milliseconds, float Amplitude)
{
	const std::size_t Size = Hit_Sound_Size(Milliseconds);
	// The comparisons are written so that NaN fails them (no NaN assumptions under /fp:fast: the bits are not relied on here,
	// callers pass constants).
	if (!Buffer || Size == 0 || Capacity < Size || !(Frequency >= 100.f && Frequency <= 8000.f) || !(Amplitude > 0.f && Amplitude <= 0.9f)) return 0;

	const std::uint32_t Samples = static_cast<std::uint32_t>((Size - Hit_Sound_Header_Size) / 2);
	const std::uint32_t Data_Bytes = Samples * 2;
	auto Put32 = [&](std::size_t At, std::uint32_t Value) { std::memcpy(Buffer + At, &Value, 4); };
	auto Put16 = [&](std::size_t At, std::uint16_t Value) { std::memcpy(Buffer + At, &Value, 2); };

	std::memcpy(Buffer, "RIFF", 4);
	Put32(4, 36 + Data_Bytes);
	std::memcpy(Buffer + 8, "WAVEfmt ", 8);
	Put32(16, 16);                         // PCM format chunk size
	Put16(20, 1);                          // PCM
	Put16(22, 1);                          // mono
	Put32(24, Hit_Sound_Rate);
	Put32(28, Hit_Sound_Rate * 2);         // bytes per second
	Put16(32, 2);                          // block align
	Put16(34, 16);                         // bits per sample
	std::memcpy(Buffer + 36, "data", 4);
	Put32(40, Data_Bytes);

	const float Attack = Hit_Sound_Rate * 0.002f;
	// Decay so that the last sample is about 1/1000 of the peak
	const float Decay = 6.9f / static_cast<float>(Samples);
	const float Step = 6.2831853f * Frequency / static_cast<float>(Hit_Sound_Rate);
	for (std::uint32_t Index = 0; Index < Samples; ++Index)
	{
		const float Rise = Index < Attack ? static_cast<float>(Index) / Attack : 1.f;
		const float Envelope = Rise * std::exp(-Decay * static_cast<float>(Index));
		const float Value = Amplitude * Envelope * std::sin(Step * static_cast<float>(Index));
		const float Scaled = Value * 32767.f;
		const std::int16_t Sample = static_cast<std::int16_t>(static_cast<int>(Scaled + (Scaled >= 0.f ? .5f : -.5f)));
		std::memcpy(Buffer + Hit_Sound_Header_Size + Index * 2, &Sample, 2);
	}
	return Size;
}
