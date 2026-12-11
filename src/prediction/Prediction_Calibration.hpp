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

// r12.9.34: the lead bias shared by every enemy, used until an enemy's own calibration is ready. A per-enemy one needs 3
// graded checks with the packet count right, and resets when he dies, so in practice it was almost never applied
// (12-11 log: 549 of ~640 shots at "0 samples"). Yet the logs agree on the sign: his real feet were behind my forecast
// along his motion, median 17 units with the count right (1,383 checks in 13 logs) and 22 graded by arrival; the
// per-enemy calibrations that did converge learned -1.0 to -1.5 ticks. Starts at -1.5 ticks with the weight of four
// samples and keeps learning from every enemy's graded checks.
inline Prediction_Calibration Prediction_Global_Lead_Prior()
{
    Prediction_Calibration prior;
    prior.Bias_Ticks = -1.5f;
    prior.Error_Ticks = 1.f;
    prior.Samples = 4;
    return prior;
}

inline Prediction_Calibration& Prediction_Global_Lead_Calibration()
{
    static Prediction_Calibration global = Prediction_Global_Lead_Prior();
    return global;
}

inline float Prediction_Lead_Ticks(const Prediction_Calibration& own)
{
    return own.Samples >= 3 && own.Error_Ticks <= 2.5f ? own.Applied_Ticks()
        : Prediction_Global_Lead_Calibration().Applied_Ticks();
}

// The whole-tick shift the rhythm forecast (Aimbot.hpp) takes from a calibration: a lead of Proposed ticks moves by the
// rounded bias, never under one tick (0 stays 0: no packet expected)
inline int Prediction_Rhythm_Shifted(int proposed, float calibration_ticks)
{
    if (proposed <= 0 || !Prediction_Calibration_Finite(calibration_ticks)) return proposed;
    const int shift = static_cast<int>(std::lround(std::clamp(calibration_ticks, -3.5f, 3.5f)));
    return (std::max)(1, proposed + shift);
}
