#pragma once
#include "Combat_Angles.hpp"
#include <algorithm>

// Conversion of a selected shot policy, not a claim about the opponent's real
// yaw or the cause of a miss. Owners isolate weapon definition and opponent.
struct Shot_Yield_Evidence {
    struct Sample {
        float Shots = 0.f, Heads = 0.f, Yield = 0.f;
        void Observe(bool head, float yield) {
            Shots += 1.f; Heads += head ? 1.f : 0.f; Yield += yield;
            if (Shots > 16.f) { Shots *= .5f; Heads *= .5f; Yield *= .5f; }
        }
    };
    Sample Poses[3][8][2]{};
    Sample Paths[3][2]{};
    static int Band(float pitch) { return pitch < -20.f ? 0 : pitch > 20.f ? 2 : 1; }
    bool Observe(float pitch, int yaw, bool wall, float predicted, float health,
        float damage, bool head, bool registered) {
        if (!registered || yaw < 0 || yaw >= 8 || !Combat_Angle_Finite(pitch)
            || !Combat_Angle_Finite(predicted) || predicted <= 0.f
            || !Combat_Angle_Finite(health) || !Combat_Angle_Finite(damage) || damage < 0.f) return false;
        const float useful = (std::min)(predicted,(std::max)(health,1.f));
        const float yield = damage >= useful ? 1.f : std::clamp(damage/useful,0.f,1.f);
        Poses[Band(pitch)][yaw][wall].Observe(head,yield);
        Paths[Band(pitch)][wall].Observe(head,yield);
        return true;
    }
    float Pose_Factor(float pitch, int yaw, bool wall) const {
        if (!Combat_Angle_Finite(pitch) || yaw < 0 || yaw >= 8) return 1.f;
        const auto& row = Poses[Band(pitch)][yaw][wall];
        if (row.Shots == 0.f || row.Heads >= row.Shots) return 1.f;
        return std::clamp((row.Heads+2.f)/(row.Shots+2.f),.4f,1.f);
    }
    float Damage_Factor(float pitch, bool wall, int yaw = -1) const {
        if (!wall || !Combat_Angle_Finite(pitch)) return 1.f;
        const auto& row = Paths[Band(pitch)][1];
        if (row.Shots < 4.f || row.Yield >= row.Shots) return 1.f;
        float factor = (row.Yield+2.f)/(row.Shots+2.f);
        if (yaw >= 0 && yaw < 8) {
            const auto& pose = Poses[Band(pitch)][yaw][1];
            if (pose.Shots == 0.f || pose.Yield >= pose.Shots) return 1.f;
            // A bad pooled path must not block the first probe of another yaw
            // or erase a candidate that still realizes its useful damage.
            factor = (std::max)(factor,(pose.Yield+2.f)/(pose.Shots+2.f));
        }
        return std::clamp(factor,.25f,1.f);
    }
    float Effective_Damage(float pitch, bool wall, float native_damage, int yaw = -1) const {
        return native_damage*Damage_Factor(pitch,wall,yaw);
    }
};
