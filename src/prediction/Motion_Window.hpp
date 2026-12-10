#pragma once

#include <algorithm>
#include <cmath>
#include "../aim/Combat_Angles.hpp"

// Horizontal displacement over up to five 60 Hz frames. Keep raw vertical
// velocity for the existing gravity and collision simulation.
struct Motion_Window
{
    float Positions[16][2];
    float Times[16];
    int Count;

    void Reset()
    {
        Count = 0;
    }

    void Add(const float* position, float time)
    {
        // Bit test, not std::isfinite: the release build's /fp:fast lets the compiler fold isfinite to true
        if (!Combat_Angle_Finite(time) || !Combat_Angle_Finite(position[0]) || !Combat_Angle_Finite(position[1]))
        {
            Reset();
            return;
        }
        if (Count > 0 && (time <= Times[Count - 1] || time - Times[Count - 1] > 0.32f))
            Reset();
        if (Count == 16)
        {
            for (int index = 1; index < Count; ++index)
            {
                Positions[index - 1][0] = Positions[index][0];
                Positions[index - 1][1] = Positions[index][1];
                Times[index - 1] = Times[index];
            }
            --Count;
        }
        Positions[Count][0] = position[0];
        Positions[Count][1] = position[1];
        Times[Count++] = time;
    }

    bool Estimate(float* velocity) const
    {
        if (Count < 3) return false;
        int last = Count - 1;
        float start = Times[last] - 5.f / 60.f;
        int first = 0;
        while (first + 1 < last && Times[first + 1] <= start) ++first;
        if (first + 1 == last) return false;
        float fraction = start > Times[first]
            ? (start - Times[first]) / (Times[first + 1] - Times[first]) : 0.f;
        float duration = Times[last] - (start > Times[first] ? start : Times[first]);
        for (int axis = 0; axis < 2; ++axis)
        {
            float origin = Positions[first][axis] + fraction * (Positions[first + 1][axis] - Positions[first][axis]);
            velocity[axis] = (Positions[last][axis] - origin) / duration;
        }
        return true;
    }
};

// A simulation-time step can grow without a proportional movement step on
// this server. Recover a coherent arc from several positions instead of
// treating one packet's chord/time as the instantaneous endpoint velocity.
// Collect on network updates; fit on the first prediction query for that
// update, then reuse the cached result for subsequent commands.
struct Motion_Arc
{
    float Positions[8][2]{};
    float Times[8]{};
    int Count = 0;
    bool Ready = false;
    bool Dirty = false;
    int Fit_Count = 0;
    float Velocity[2]{}, Turn = 0.f, Radius = 0.f;
    float Radial_Error = 0.f, Phase_Error = 0.f;

    void Reset()
    {
        Count = 0;
        Ready = false;
        Dirty = false;
        Fit_Count = 0;
    }

    void Prepare()
    {
        if (!Dirty) return;
        Ready = Fit();
        Fit_Count = Ready ? Count : 0;
        // Preserve a valid full-window fit exactly. After a turn change, try
        // progressively shorter recent windows with the same physical gates.
        if (!Ready)
            for (int samples = Count - 1; samples >= 5; --samples)
            {
                Motion_Arc recent = *this;
                recent.Count = samples;
                for (int i = 0; i < samples; ++i)
                {
                    recent.Times[i] = Times[Count - samples + i];
                    for (int axis = 0; axis < 2; ++axis)
                        recent.Positions[i][axis] = Positions[Count - samples + i][axis];
                }
                if (!recent.Fit()) continue;
                Velocity[0] = recent.Velocity[0]; Velocity[1] = recent.Velocity[1];
                Turn = recent.Turn; Radius = recent.Radius;
                Radial_Error = recent.Radial_Error; Phase_Error = recent.Phase_Error;
                Ready = true; Fit_Count = samples; break;
            }
        Dirty = false;
    }

    bool Fit()
    {
        if (Count < 5) return false;
        const int last = Count - 1;
        const double duration = Times[last] - Times[0];
        if (duration < 0.08 || duration > 0.5) return false;

        // Center coordinates before the least-squares circle solve, avoiding
        // cancellation at distant map coordinates or on nearly straight paths.
        double mean_x = 0., mean_y = 0.;
        for (int i = 0; i < Count; ++i)
        {
            mean_x += Positions[i][0] - Positions[last][0];
            mean_y += Positions[i][1] - Positions[last][1];
        }
        mean_x /= Count;
        mean_y /= Count;
        double xx = 0., xy = 0., yy = 0., xq = 0., yq = 0.;
        for (int i = 0; i < Count; ++i)
        {
            double x = Positions[i][0] - Positions[last][0] - mean_x;
            double y = Positions[i][1] - Positions[last][1] - mean_y;
            double q = x * x + y * y;
            xx += x * x; xy += x * y; yy += y * y;
            xq += x * q; yq += y * q;
        }
        double determinant = xx * yy - xy * xy;
        if (determinant <= (xx + yy) * (xx + yy) * 0.0001) return false;
        const double center_x = mean_x + 0.5 * (xq * yy - yq * xy) / determinant;
        const double center_y = mean_y + 0.5 * (yq * xx - xq * xy) / determinant;
        double radii[8]{}, angles[8]{};
        double radius = 0., previous_x = 0., previous_y = 0., previous_delta = 0.;
        for (int i = 0; i < Count; ++i)
        {
            double x = Positions[i][0] - Positions[last][0] - center_x;
            double y = Positions[i][1] - Positions[last][1] - center_y;
            radii[i] = std::hypot(x, y);
            radius += radii[i];
            if (i)
            {
                double delta = std::atan2(previous_x * y - previous_y * x,
                    previous_x * x + previous_y * y);
                // Reversals, collisions and an undersampled sharp turn do not
                // establish a persistent arc. Keep the existing predictor.
                if (std::fabs(delta) > 0.9 || delta * previous_delta < 0.) return false;
                angles[i] = angles[i - 1] + delta;
                previous_delta = delta;
            }
            previous_x = x;
            previous_y = y;
        }
        radius /= Count;
        if (radius < 32. || radius > 4096. || std::fabs(angles[last]) < 0.35
            || std::fabs(angles[last]) > 2.8) return false;

        double radial_error = 0., mean_time = 0., mean_angle = 0.;
        for (int i = 0; i < Count; ++i)
        {
            radial_error += (radii[i] - radius) * (radii[i] - radius);
            mean_time += Times[i] - Times[last];
            mean_angle += angles[i];
        }
        radial_error = std::sqrt(radial_error / Count);
        if (radial_error > (std::min)(4., (std::max)(1.5, radius * 0.015))) return false;
        mean_time /= Count;
        mean_angle /= Count;
        double tt = 0., ta = 0.;
        for (int i = 0; i < Count; ++i)
        {
            double t = Times[i] - Times[last] - mean_time;
            tt += t * t;
            ta += t * (angles[i] - mean_angle);
        }
        if (tt <= 0.000001) return false;
        double turn = ta / tt;
        double phase_error = 0.;
        for (int i = 0; i < Count; ++i)
        {
            double error = angles[i] - mean_angle - turn * (Times[i] - Times[last] - mean_time);
            phase_error += error * error;
        }
        phase_error = std::sqrt(phase_error / Count);
        const double speed = std::fabs(turn) * radii[last];
        if (phase_error > 0.20 || speed < 100. || speed > 3500.) return false;
        Turn = static_cast<float>(turn);
        Velocity[0] = static_cast<float>(center_y * turn);
        Velocity[1] = static_cast<float>(-center_x * turn);
        Radius = static_cast<float>(radius);
        Radial_Error = static_cast<float>(radial_error);
        Phase_Error = static_cast<float>(phase_error);
        return Combat_Angle_Finite(Turn) && Combat_Angle_Finite(Velocity[0])
            && Combat_Angle_Finite(Velocity[1]);
    }

    void Add(const float* position, float time)
    {
        Ready = false;
        if (!Combat_Angle_Finite(time) || !Combat_Angle_Finite(position[0])
            || !Combat_Angle_Finite(position[1])) { Reset(); return; }
        if (Count)
        {
            float distance = std::hypot(position[0] - Positions[Count - 1][0],
                position[1] - Positions[Count - 1][1]);
            if (time <= Times[Count - 1] || time - Times[Count - 1] > 0.32f
                || distance < 0.1f || distance > 512.f) Reset();
        }
        while (Count && (Count == 8 || time - Times[0] > 0.5f))
        {
            for (int i = 1; i < Count; ++i)
            {
                Positions[i - 1][0] = Positions[i][0];
                Positions[i - 1][1] = Positions[i][1];
                Times[i - 1] = Times[i];
            }
            --Count;
        }
        Positions[Count][0] = position[0];
        Positions[Count][1] = position[1];
        Times[Count++] = time;
        Dirty = true;
    }
};
