#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

// The engine retains 90 predicted frames. Counts outside that history cannot
// identify a predicted command, including snapshots that acknowledge none.
constexpr int Prediction_Frame_Index(int acknowledged)
{
    return acknowledged > 0 && acknowledged <= 90 ? acknowledged - 1 : -1;
}

inline bool Prediction_Time_Finite(float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    // Preserve the check under the project's /fp:fast assumptions.
    volatile std::uint32_t observed = bits;
    return (observed & 0x7f800000u) != 0x7f800000u;
}

struct Prediction_Timing_Result
{
    bool Valid = false;
    bool Server_Clock = false;
    float Elapsed = 0.f;
    float Sigma = 0.f;
};

inline Prediction_Timing_Result Prediction_Timing(float age, float server,
    float latency, bool server_available, float baseline_sigma)
{
    Prediction_Timing_Result result;
    if (!Prediction_Time_Finite(age) || age < 0.f || age >= 1.f ||
        !Prediction_Time_Finite(baseline_sigma) || baseline_sigma <= 0.f) return result;
    const bool server_ok = server_available && Prediction_Time_Finite(server) && server >= age && server < 1.f;
    const bool latency_ok = Prediction_Time_Finite(latency) && latency >= age && latency < 1.f;
    if (!server_ok && !latency_ok) return result;
    result.Valid = true;
    result.Server_Clock = server_ok;
    result.Elapsed = server_ok ? server : latency;
    // Conservative uncertainty heuristic, not a calibrated probability model.
    const float disagreement = server_ok && latency_ok ? std::fabs(server - latency) * 0.5f : 0.f;
    result.Sigma = std::sqrt(baseline_sigma * baseline_sigma + disagreement * disagreement);
    return result;
}
