#pragma once

#include <cmath>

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
        if (!std::isfinite(time) || !std::isfinite(position[0]) || !std::isfinite(position[1]))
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
