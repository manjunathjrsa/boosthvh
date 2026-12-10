#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

__declspec(noinline) inline bool Prediction_Calibration_Bits_Finite(std::uint32_t bits)
{
    return (bits & 0x7f800000u) != 0x7f800000u;
}

inline bool Prediction_Calibration_Finite(float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    return Prediction_Calibration_Bits_Finite(bits);
}

// Learns only the component of completed prediction checks that lies along the
// target's movement. Sideways error is mainly turn/path error and must not be
// mistaken for a timing error.
struct Prediction_Calibration
{
    float Bias_Ticks = 0.f;
    float Error_Ticks = 0.f;
    int Samples = 0;

    void Reset()
    {
        Bias_Ticks = 0.f;
        Error_Ticks = 0.f;
        Samples = 0;
    }

    __declspec(noinline) __attribute__((optnone)) bool Observe(float along_units, float sideways_units, float speed,
        float interval, float applied_ticks = 0.f)
    {
        if (!Prediction_Calibration_Finite(along_units) ||
            !Prediction_Calibration_Finite(sideways_units) ||
            !Prediction_Calibration_Finite(speed) ||
            !Prediction_Calibration_Finite(interval) ||
            !Prediction_Calibration_Finite(applied_ticks) ||
            speed < 100.f || interval <= 0.f)
        {
            return false;
        }

        // Curved and obstructed paths produce mostly sideways error. They are
        // handled by the path model, not by this timing calibration.
        if (std::fabs(sideways_units) > std::fabs(along_units) * 1.5f + 8.f)
        {
            return false;
        }

        // Feedback is the residual AFTER the shot's correction. Learn the
        // absolute bias by adding back that shot's correction. Learning only
        // residuals converges to half the bias and drifts with delayed feedback.
        float sample = std::clamp(applied_ticks + along_units / (speed * interval), -4.f, 4.f);
        float gain = Samples < 4 ? 0.35f : 0.15f;
        if (Samples == 0)
        {
            Bias_Ticks = sample;
            Error_Ticks = 0.f;
        }
        else
        {
            float residual = sample - Bias_Ticks;
            Bias_Ticks += gain * residual;
            Error_Ticks += gain * (std::fabs(residual) - Error_Ticks);
        }
        Samples = (std::min)(Samples + 1, 1000);
        return true;
    }

    float Applied_Ticks() const
    {
        // Require repeated feedback and reject a calibration whose samples are
        // too inconsistent to distinguish timing from movement changes.
        return Samples >= 3 && Error_Ticks <= 2.5f
            ? std::clamp(Bias_Ticks, -3.5f, 3.5f) : 0.f;
    }
};
