#pragma once

#include <cmath>

// Adaptive angle/velocity filter from tests/turntable_animation.py.
// Angles and angular speeds use degrees and degrees per second.
struct Heading_Filter
{
    float Angle;
    float Speed;
    float Trend;
    float Time;
    int Samples;

    static float Wrap(float angle)
    {
        return std::remainder(angle, 360.f);
    }

    void Reset()
    {
        Samples = 0;
    }

    bool Update(float sample, float time)
    {
        if (!std::isfinite(sample) || !std::isfinite(time))
        {
            Reset();
            return false;
        }
        float elapsed = time - Time;
        if (Samples == 0 || elapsed < 0.f || elapsed > 0.32f)
        {
            Angle = Wrap(sample);
            Speed = Trend = 0.f;
            Time = time;
            Samples = 1;
            return true;
        }
        // Multiple callbacks in a frame must not count as extra observations.
        if (elapsed < 0.0001f) return true;

        float prior = Wrap(Angle + Speed * elapsed);
        float residual = Wrap(sample - prior);
        if (std::fabs(residual) > 60.f)
        {
            Reset();
            return Update(sample, time);
        }
        Trend += -std::expm1(-elapsed / 0.055f) * (residual - Trend);
        float response = 0.060f / (1.f + std::fabs(Trend) / 1.5f);
        float gain = -std::expm1(-elapsed / response);
        Angle = Wrap(prior + gain * (2.f - gain) * residual);
        Speed += gain * gain * residual / elapsed;
        Time = time;
        if (Samples < 3) ++Samples;
        return true;
    }
};
