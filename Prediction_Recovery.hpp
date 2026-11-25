#pragma once

// Poor prediction samples pause one opponent briefly, then start a fresh window.
// Prediction is never removed permanently because it can be the only firing path.
struct Prediction_Recovery
{
    int Attempts = 0;
    int Hits = 0;
    float Resume_At = 0.f;
    float Window_Start = 0.f;
    void Reset(float now)
    {
        Attempts = Hits = 0;
        Resume_At = 0.f;
        Window_Start = now;
    }

    bool Ready(float now)
    {
        if (now < Window_Start) Reset(now);
        if (Resume_At == 0.f) return true;
        if (now < Resume_At) return false;
        Reset(now);
        return true;
    }

    bool Observe(float now, float fired, bool hit)
    {
        if (!Ready(now) || fired < Window_Start) return false;
        ++Attempts;
        Hits += hit ? 1 : 0;
        if (Attempts < 12) return false;
        if (Hits * 100 < Attempts * 15)
        {
            Resume_At = now + 2.f;
            return true;
        }
        Reset(now);
        return false;
    }
};
