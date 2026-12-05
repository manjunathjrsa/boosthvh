#pragma once
#include "../prediction/Prediction_Timing.hpp"

// Native head-ray agreement is checked per opponent/layout. A failed layout
// pauses its record shots; recovery must pass three distinct newest updates.
struct Record_Validation
{
    unsigned int Header = 0, Set = 0, Revision = 0;
    bool Bound = false, Recovering = false, Have_Recovery_Sample = false;
    int Checks = 0, Agreements = 0, Recovery_Wins = 0;
    float Next_Probe = 0.f, Last_Time = -1.f, Recovery_Sample = 0.f;
    static constexpr float Pause = 3.f, Probe_Interval = .25f;
    enum Event { None, Paused, Recovered };

    void Reset() { *this = {}; }
    void Bind(unsigned int header, unsigned int set, unsigned int revision)
    {
        if (Bound && Header == header && Set == set && Revision == revision) return;
        Reset(); Bound = true; Header = header; Set = set; Revision = revision;
    }
    bool Permit(float now)
    {
        if (!Prediction_Time_Finite(now) || now < 0.f) return false;
        if (Last_Time >= 0.f && now < Last_Time)
        {
            Checks = Agreements = Recovery_Wins = 0;
            Recovering = Have_Recovery_Sample = false; Next_Probe = 0.f;
        }
        Last_Time = now;
        if (!Recovering) return true;
        if (now < Next_Probe) return false;
        Next_Probe = now + Probe_Interval;
        return true;
    }
    Event Observe(bool agreement, float now, float simulation)
    {
        if (!Prediction_Time_Finite(now) || !Prediction_Time_Finite(simulation)) return None;
        if (Recovering)
        {
            if (!agreement)
            {
                Recovery_Wins = 0; Have_Recovery_Sample = false; Next_Probe = now + Pause;
                return Paused;
            }
            if (Have_Recovery_Sample && simulation <= Recovery_Sample) return None;
            Recovery_Sample = simulation; Have_Recovery_Sample = true;
            if (++Recovery_Wins < 3) return None;
            Recovering = false; Checks = Agreements = 0; Recovery_Wins = 0;
            Have_Recovery_Sample = false;
            return Recovered;
        }
        if (Checks >= 128) { Checks /= 2; Agreements /= 2; }
        ++Checks; Agreements += agreement;
        if (Checks >= 30 && Agreements * 5 < Checks * 4)
        {
            Recovering = true; Recovery_Wins = 0; Have_Recovery_Sample = false;
            Next_Probe = now + Pause;
            return Paused;
        }
        return None;
    }
};
