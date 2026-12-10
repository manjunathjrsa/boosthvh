#pragma once
#include <algorithm>
#include <cmath>

// Attempt counts choose where to explore. They are deliberately independent
// of confirmed pose outcomes: a trajectory miss does not become a yaw miss.
inline float Extrapolated_Resolver_Mean(float shots, float hits, float record_shots,
    float record_hits, float prior)
{
    const float record = (record_hits + 2.f * prior) / (record_shots + 2.f);
    // Record geometry and a future extrapolated pose are different evidence.
    // Bound transferred record preference, so old memory cannot overwhelm
    // exploration while trajectory misses correctly remain ungraded for yaw.
    const float transferred = std::clamp(prior + std::clamp(record - prior, -.12f, .12f), 0.f, 1.f);
    return (hits + 2.f * transferred) / (shots + 2.f);
}
inline float Extrapolated_Resolver_Score(float shots, float hits, float record_shots,
    float record_hits, float prior, float attempts, float total_attempts)
{
    const float mean = Extrapolated_Resolver_Mean(shots, hits, record_shots, record_hits, prior);
    return mean + .16f * std::sqrt(std::log(total_attempts + 2.f) / (attempts + 1.f));
}

template <int Capacity> inline void Extrapolated_Resolver_Attempt(float (&attempts)[Capacity], int count, int index)
{
    count = std::clamp(count, 0, Capacity);
    if (index < 0 || index >= count) return;
    attempts[index] += 1.f;
    float total = 0.f;
    for (int i = 0; i < count; ++i) total += attempts[i];
    if (total > 128.f) for (int i = 0; i < count; ++i) attempts[i] *= .5f;
}

template <int Capacity> inline void Extrapolated_Resolver_Trial(float (&attempts)[Capacity], int count, int index,
    unsigned input, unsigned& last_input, bool& seen)
{
    if (index < 0 || index >= count || index >= Capacity || (seen && input == last_input)) return;
    seen = true; last_input = input;
    Extrapolated_Resolver_Attempt(attempts,count,index);
}
