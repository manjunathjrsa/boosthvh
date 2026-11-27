#pragma once
#include "Combat_Angles.hpp"
#include <algorithm>
#include <cstdint>

// Automatic attack pulses use the native ready gate first. Recovery observes
// the same captured spread used for compensation; it never calls the weapon.
struct Precision_Tap {
    std::uintptr_t Weapon = 0;
    unsigned int Session = 0, Epoch = 0, Last_Command = 0;
    float Last_Time = -1.f, Last_Spread = 0.f;
    int Ready_Tick = -1;
    enum class Decision { Fire, Release, Recover, Invalid };

    void Bind(std::uintptr_t weapon, unsigned int session, unsigned int epoch) {
        if (Weapon == weapon && Session == session && Epoch == epoch) return;
        *this = {}; Weapon = weapon; Session = session; Epoch = epoch;
    }
    Decision Check(unsigned int command, int tick, float now, float spread, int recovery_ticks) {
        if (!Combat_Angle_Finite(now) || !Combat_Angle_Finite(spread) || spread < 0.f) return Decision::Invalid;
        if (now < Last_Time) { Last_Time = -1.f; Ready_Tick = -1; }
        if (Last_Time < 0.f) return Decision::Fire;
        if (command - Last_Command <= 1u) return Decision::Release;
        recovery_ticks = std::clamp(recovery_ticks, 0, 12);
        if (now - Last_Time <= 2.f && spread > Last_Spread * 1.2f + .0001f && recovery_ticks > 0) {
            if (Ready_Tick < 0 || tick < Ready_Tick) Ready_Tick = tick;
            if (tick - Ready_Tick < recovery_ticks) return Decision::Recover;
            return Decision::Fire; // Keep the spent deadline until an attack commits or accuracy recovers.
        }
        Ready_Tick = -1;
        return Decision::Fire;
    }
    void Commit(unsigned int command, float now, float spread) {
        Last_Command = command; Last_Time = now; Last_Spread = spread; Ready_Tick = -1;
    }
};

inline float Precision_Forecast_Minimum(float ordinary, bool enabled, float configured) {
    if (!enabled) return ordinary;
    configured = Combat_Angle_Finite(configured) ? std::clamp(configured, .04f, 1.f) : .25f;
    return (std::max)(ordinary, configured);
}
