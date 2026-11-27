#pragma once
#include "../aim/Combat_Angles.hpp"
#include "../prediction/Source_Animation_Model.hpp"
#include <algorithm>
#include <cmath>

// Client-estimated geometry only. These types never claim server hitbox truth.
namespace Defense_Game {
constexpr int Actions = 8, Rays = 24;
inline float Clamp(float v, float low, float high) { return (std::max)(low, (std::min)(v, high)); }
inline bool Ray_Covers(const float* eye, const float* aim, const float* center, float radius) {
    if (!Combat_Angle_Finite(radius) || radius <= 0.f) return false;
    float direction[3], delta[3]; float length = 0.f, projection = 0.f, squared = 0.f;
    for (int a = 0; a < 3; ++a) {
        if (!Combat_Angle_Finite(eye[a]) || !Combat_Angle_Finite(aim[a]) || !Combat_Angle_Finite(center[a])) return false;
        direction[a] = aim[a] - eye[a]; delta[a] = center[a] - eye[a];
        length += direction[a] * direction[a]; squared += delta[a] * delta[a];
        projection += direction[a] * delta[a];
    }
    if (length < .001f) return false;
    if (projection < 0.f) return squared <= radius * radius;
    float cross_squared = 0.f;
    for (int a = 0; a < 3; ++a) {
        const float cross = delta[(a+1)%3]*direction[(a+2)%3] - delta[(a+2)%3]*direction[(a+1)%3];
        cross_squared += cross * cross;
    }
    return cross_squared <= radius * radius * length;
}
// Forecast the same choked-command guide and send step used by the client.
// It is conditional on the planned choke remaining unchanged, not server truth.
template <typename Continue> inline bool Forecast_Feet(const Source_Animation_Model& seed, float yaw, float desired, float interval,
    int remaining, bool guided, float& feet, Continue can_continue) {
    if (!seed.Valid || !Combat_Angle_Finite(seed.Feet) || !Combat_Angle_Finite(yaw)
        || !Combat_Angle_Finite(desired) || !Combat_Angle_Finite(interval) || interval <= 0.f || interval > .05f
        || remaining < 0 || remaining > 21) return false;
    auto model = seed;
    for (int index = 0; index < remaining; ++index) {
        if (!can_continue()) return false;
        float offset = Source_Animation_Legacy_Offset(desired, interval, index);
        if (guided) offset = model.Guide(yaw, desired, interval, offset, index, remaining-index);
        model.Advance(yaw + offset, interval);
    }
    if (!can_continue()) return false;
    model.Advance(yaw, interval); feet = model.Feet;
    return model.Valid && Combat_Angle_Finite(feet);
}
inline bool Forecast_Feet(const Source_Animation_Model& seed, float yaw, float desired, float interval,
    int remaining, bool guided, float& feet) {
    return Forecast_Feet(seed,yaw,desired,interval,remaining,guided,feet,[](){return true;});
}
inline void Rotate_Head(const float* offset, float native_feet, float target_feet, float* rotated) {
    const float angle = std::remainder(target_feet - native_feet, 360.f) * .0174532925f;
    rotated[0] = std::cos(angle) * offset[0] - std::sin(angle) * offset[1];
    rotated[1] = std::sin(angle) * offset[0] + std::cos(angle) * offset[1]; rotated[2] = offset[2];
}
inline float Repeat_Cost(const float* candidate_offset, const float* previous_offset, float radius, float age) {
    if (age < 0.f || age > .35f || radius <= 0.f) return 0.f;
    float distance = 0.f;
    for (int a = 0; a < 3; ++a) distance += (candidate_offset[a]-previous_offset[a])*(candidate_offset[a]-previous_offset[a]);
    return 4.f * (1.f - age / .35f) * Clamp(1.f - distance / (radius * radius * 4.f), 0.f, 1.f);
}

struct Policy { float Probability[Actions]{}; float Worst_Loss = 0.f; bool Valid = false; };
inline Policy Solve(const float loss[Rays][Actions], int rows, const float* prior, const float* repeat) {
    Policy result;
    if (rows <= 0 || rows > Rays) return result;
    float worst[Actions]{}, weights[Actions]{}, minimum = 1e9f;
    for (int a = 0; a < Actions; ++a) {
        if (!Combat_Angle_Finite(prior[a]) || !Combat_Angle_Finite(repeat[a]) || prior[a] < 0.f) return result;
        for (int r = 0; r < rows; ++r) {
            // Keep validation before arithmetic under release fast-math.
            volatile float observed = loss[r][a]; const float value = observed;
            if (!Combat_Angle_Finite(value) || value < 0.f) return result;
            worst[a] = (std::max)(worst[a], value);
        }
        minimum = (std::min)(minimum, worst[a]);
    }
    bool allowed[Actions]{};
    for (int a = 0; a < Actions; ++a) {
        allowed[a] = worst[a] <= minimum + 8.f;
        weights[a] = allowed[a] ? (std::max)(prior[a], .0001f) : 0.f;
    }
    // Multiplicative weights against an adversary choosing the most damaging
    // ray. Average the iterates: selecting one deterministic endpoint is not
    // a solution when different rays cover different groups of poses.
    constexpr int Iterations = 48;
    for (int step = 0; step < Iterations; ++step) {
        const float rate = .6f / std::sqrt((float)step + 1.f);
        float total = 0.f; for (float weight : weights) total += weight;
        if (total <= 0.f) return {};
        int enemy = 0; float maximum = -1.f;
        for (int r = 0; r < rows; ++r) {
            float expected = 0.f;
            for (int a = 0; a < Actions; ++a) expected += weights[a] / total * loss[r][a];
            if (expected > maximum) { maximum = expected; enemy = r; }
        }
        float scale = 0.f;
        for (int a = 0; a < Actions; ++a) {
            result.Probability[a] += weights[a] / total / Iterations;
            if (allowed[a]) weights[a] *= std::exp(-rate * (loss[enemy][a] + Clamp(repeat[a], 0.f, 4.f)) / 100.f);
            scale = (std::max)(scale, weights[a]);
        }
        if (scale > 0.f) for (float& weight : weights) weight /= scale;
    }
    for (int r = 0; r < rows; ++r) {
        float expected = 0.f;
        for (int a = 0; a < Actions; ++a) expected += result.Probability[a] * loss[r][a];
        result.Worst_Loss = (std::max)(result.Worst_Loss, expected);
    }
    result.Valid = true; return result;
}
inline int Sample(const Policy& policy, unsigned int random) {
    float draw = (random >> 8) * (1.f / 16777216.f);
    for (int a = 0; a < Actions; ++a) { draw -= policy.Probability[a]; if (draw < 0.f) return a; }
    for (int a = Actions-1; a >= 0; --a) if (policy.Probability[a] > 0.f) return a;
    return 0;
}

inline float Worst_Loss(const float loss[Rays][Actions], int rows, const Policy& policy) {
    float worst = 0.f;
    for (int r = 0; r < rows; ++r) {
        float expected = 0.f;
        for (int a = 0; a < Actions; ++a) expected += policy.Probability[a] * loss[r][a];
        worst = (std::max)(worst, expected);
    }
    return worst;
}
// Keep the learned policy's advantage. Add a small independent draw only among
// pure actions already within two modeled damage units of its worst-case loss.
// Convex mixing bounds the modeled increase to .15 * 2 = .3, including flat
// geometry where a single learned profile otherwise becomes a repeated choice.
inline Policy Safe_Diversity(const Policy& policy, const float loss[Rays][Actions], int rows) {
    if (!policy.Valid || rows <= 0 || rows > Rays) return policy;
    bool allowed[Actions]{}; int count = 0;
    const float base = Worst_Loss(loss, rows, policy);
    for (int a = 0; a < Actions; ++a) {
        float worst = 0.f;
        for (int r = 0; r < rows; ++r) {
            if (!Combat_Angle_Finite(loss[r][a]) || loss[r][a] < 0.f) return policy;
            worst = (std::max)(worst, loss[r][a]);
        }
        allowed[a] = worst <= base + 2.f; count += allowed[a];
    }
    if (count < 2) return policy;
    Policy result = policy;
    for (int a = 0; a < Actions; ++a)
        result.Probability[a] = policy.Probability[a] * .85f + (allowed[a] ? .15f/count : 0.f);
    result.Worst_Loss = Worst_Loss(loss, rows, result);
    return result;
}
inline Policy Learned_Policy(const float loss[Rays][Actions], int rows, int profile, float positive) {
    Policy result;
    if (rows <= 0 || rows > Rays || profile < 0 || profile >= 4 || !Combat_Angle_Finite(positive)) return result;
    positive = Clamp(positive, .25f, .75f);
    result.Probability[profile*2] = positive; result.Probability[profile*2+1] = 1.f-positive;
    result.Worst_Loss = Worst_Loss(loss,rows,result); result.Valid = true; return result;
}
inline bool Prefer_Learned(const Policy& modeled, const Policy& learned) {
    // Flat/body-dominated geometry cannot erase an outcome-based choice.
    return learned.Valid && (!modeled.Valid || learned.Worst_Loss-modeled.Worst_Loss < 2.f);
}

// Generic/blast and melee damage do not locate a bullet relative to the head.
// Keep their health/event logs, but do not grade a gun-AA profile with them.
inline bool Aim_Damage(const char* weapon, int hitgroup) {
    if (hitgroup == 0) return false;
    if (!weapon || !weapon[0]) return true; // ordinary hitgroup with unavailable weapon metadata
    const char* excluded[] = {"knife","grenade","flashbang","molotov","inferno","incendiary","trigger_hurt","world","player","c4"};
    for (const char* name : excluded) if (std::strstr(weapon,name)) return false;
    return true;
}

enum class Hit_Explanation { Miss, Firing, Uncertain_History, Unavailable_Model, Diverged_Model, Head_Contact, Body_Contact };
inline Hit_Explanation Explain(bool hurt, bool head, bool known, bool firing, bool valid, float error, float known_mass) {
    if (!hurt) return Hit_Explanation::Miss;
    if (!known) return Hit_Explanation::Uncertain_History;
    if (firing) return Hit_Explanation::Firing;
    if (!Combat_Angle_Finite(known_mass) || known_mass < .5f) return Hit_Explanation::Uncertain_History;
    if (!valid || !Combat_Angle_Finite(error)) return Hit_Explanation::Unavailable_Model;
    if (std::fabs(error) > 10.f) return Hit_Explanation::Diverged_Model;
    return head ? Hit_Explanation::Head_Contact : Hit_Explanation::Body_Contact;
}
inline const char* Name(Hit_Explanation explanation) {
    switch (explanation) {
        case Hit_Explanation::Miss: return "observed miss";
        case Hit_Explanation::Firing: return "firing exposure";
        case Hit_Explanation::Uncertain_History: return "uncertain history";
        case Hit_Explanation::Unavailable_Model: return "model unavailable";
        case Hit_Explanation::Diverged_Model: return "modeled yaw mismatch";
        case Hit_Explanation::Head_Contact: return "head contact despite modeled yaw agreement";
        default: return "body contact";
    }
}
}
