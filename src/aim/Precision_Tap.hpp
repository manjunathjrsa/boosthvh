#pragma once
#include "Combat_Angles.hpp"
#include <algorithm>
#include <cstdint>

// The native ready gate owns cadence. Only reject duplicate processing of the
// same input; adjacent native-ready inputs carry no extra client cooldown.
struct Precision_Tap {
    std::uintptr_t Weapon = 0;
    unsigned int Session = 0, Epoch = 0, Last_Command = 0;
    float Last_Time = -1.f;
    enum class Decision { Fire, Duplicate, Invalid };

    void Bind(std::uintptr_t weapon, unsigned int session, unsigned int epoch) {
        if (Weapon == weapon && Session == session && Epoch == epoch) return;
        *this = {}; Weapon = weapon; Session = session; Epoch = epoch;
    }
    Decision Check(unsigned int command, float now) {
        if (!Combat_Angle_Finite(now)) return Decision::Invalid;
        if (now < Last_Time) Last_Time = -1.f;
        if (Last_Time < 0.f) return Decision::Fire;
        if (command == Last_Command) return Decision::Duplicate;
        return Decision::Fire;
    }
    void Commit(unsigned int command, float now) {
        Last_Command = command; Last_Time = now;
    }
};
