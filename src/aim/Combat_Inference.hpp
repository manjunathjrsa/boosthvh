#pragma once
#include "Combat_Angles.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

// Bounded, engine-independent decisions. These are beliefs, not server state.
namespace Combat_Inference {
inline float Clamp(float v, float a, float b) { return (std::max)(a, (std::min)(v, b)); }
inline int Band(float pitch) { return pitch < -45.f ? 0 : pitch > 45.f ? 2 : 1; }
inline bool Forecast_Eye(const float* eye,const float* source_origin,const float* predicted_feet,float* translated) {
    for(int a=0;a<3;++a){
        if(!Combat_Angle_Finite(eye[a])||!Combat_Angle_Finite(source_origin[a])||!Combat_Angle_Finite(predicted_feet[a]))return false;
        translated[a]=eye[a]+source_origin[a]-predicted_feet[a];
        if(!Combat_Angle_Finite(translated[a]))return false;
    }
    return true;
}

// The point is only a preparation hint. The current world, head-first geometry
// and compensated bullet are checked again before a command can fire.
inline bool Prepared_View_Valid(const float* captured, const float* current, float then, float now) {
    if (!Combat_Angle_Finite(then) || !Combat_Angle_Finite(now) || now < then || now - then > .05f) return false;
    float squared = 0.f;
    for (int axis = 0; axis < 3; ++axis) {
        if (!Combat_Angle_Finite(captured[axis]) || !Combat_Angle_Finite(current[axis])) return false;
        const float delta = current[axis] - captured[axis]; squared += delta * delta;
    }
    // At 250 u/s a normal command moves 2.5 units. A one-unit bound meant
    // cooldown work could never be reused while walking. This remains a hint:
    // current world, native pose and compensated head-first ray must pass again.
    return squared <= 64.f;
}

// Explicit confidence remains a firing requirement. Precision mode and native
// weapon cycle no longer silently raise it or add an accuracy-recovery wait.
inline float Configured_Forecast_Minimum(float configured) {
    return Combat_Angle_Finite(configured) ? Clamp(configured, 0.f, 1.f) : .04f;
}
inline bool Forecast_Within_Weapon_Range(const float* eye, const float* point, float range) {
    if (!Combat_Angle_Finite(range) || range <= 0.f) return false;
    float distance_squared = 0.f;
    for (int axis = 0; axis < 3; ++axis) {
        if (!Combat_Angle_Finite(eye[axis]) || !Combat_Angle_Finite(point[axis])) return false;
        const float delta = point[axis]-eye[axis]; distance_squared += delta*delta;
    }
    return Combat_Angle_Finite(distance_squared) && distance_squared <= range*range;
}

// Only records still in the reachable history can supply a prepared point.
// Recompute age as the ring advances; a captured age of zero does not stay zero.
template <typename Matches, typename Breaks>
int History_Age(int count, Matches matches, Breaks breaks) {
    for (int age = 0; age < count; ++age) {
        if (matches(age)) return age;
        if (breaks(age)) break;
    }
    return -1;
}

struct Pose_Belief {
    struct Row { float Evidence[8]{}; float Time = 0.f; } Rows[3][27];
    void Reset() { *this = {}; }
    float Factor(float pitch, int context, int candidate, float now) const {
        if (context < 0 || context >= 27 || candidate < 0 || candidate >= 8) return 1.f;
        const auto& r = Rows[Band(pitch)][context];
        const float fade = now < r.Time ? 0.f : Clamp(1.f - (now - r.Time) / 30.f, 0.f, 1.f);
        return std::exp(Clamp(r.Evidence[candidate] * fade, -.7f, .7f));
    }
    // Only a differential, confirmed hitgroup can distinguish competing poses.
    // Missing geometry (-1), misses, and an outcome explained by no pose abstain.
    bool Contact(float pitch, int context, const signed char* groups, int count, int actual, float now) {
        if (context < 0 || context >= 27 || actual <= 0 || actual > 7) return false;
        count = (std::min)(count, 8);
        int matches = 0, known = 0;
        for (int i = 0; i < count; ++i) if (groups[i] >= 0) { ++known; matches += groups[i] == actual; }
        if (!matches || matches == known) return false;
        auto& r = Rows[Band(pitch)][context];
        const float fade = now < r.Time ? 0.f : Clamp(1.f - (now - r.Time) / 30.f, 0.f, 1.f);
        for (int i = 0; i < 8; ++i) {
            r.Evidence[i] *= fade * .85f;
            if (i < count && groups[i] >= 0)
                r.Evidence[i] = Clamp(r.Evidence[i] + (groups[i] == actual ? .24f : -.16f), -.7f, .7f);
        }
        r.Time = now;
        return true;
    }
};

struct Yaw_Track {
    float Error[4]{}, Last = 0.f, Delta = 0.f, Time = 0.f;
    int Count = 0;
    void Observe(float yaw, float time) {
        if (!Count || time <= Time || time - Time > 1.f) { *this = {}; Last = yaw; Time = time; Count = 1; return; }
        const float delta = std::remainder(yaw - Last, 360.f);
        // steady, alternating, rotating, irregular; the latter remains a hedge.
        const float prediction[4] = {0.f, -Delta, Delta, 0.f};
        for (int i = 0; i < 4; ++i)
            Error[i] = .8f * Error[i] + .2f * (i == 3 ? 45.f : std::fabs(std::remainder(delta - prediction[i], 360.f)));
        Last = yaw; Delta = delta; Time = time; Count = (std::min)(Count + 1, 1000);
    }
    float Confidence() const {
        if (Count < 3) return .25f;
        return Clamp(1.f - *(std::min_element)(Error, Error + 4) / 90.f, .25f, .9f);
    }
};

inline unsigned Candidate_Mask(int count, int primary, int best, int probe, bool all) {
    count = (std::max)(0, (std::min)(count, 8));
    if (!count) return 0;
    if (all) return (1u << count) - 1u;
    unsigned mask = 1u << (std::max)(0, (std::min)(primary, count - 1));
    if (best >= 0 && best < count) mask |= 1u << best;
    for (int i = 0; i < count && i < 8; ++i) {
        const int c = (probe + i) % count;
        if (!(mask & (1u << c))) { mask |= 1u << c; break; }
    }
    return mask;
}

inline float Record_Rank(int age, bool shot, float shot_confidence, float motion_similarity, int choke, float behavior) {
    return (age == 0 ? 4.f : 0.f) + (shot ? 2.f * shot_confidence : 0.f)
        + Clamp(motion_similarity, 0.f, 1.f) + behavior * .4f - age * .18f - (std::min)(choke, 16) * .025f;
}
inline float Shot_Utility(float damage, float health, float coverage, float margin, int age, bool wall) {
    const float useful = (std::min)((std::max)(damage, 0.f), Clamp(health, 1.f, 500.f));
    return useful * Clamp(.25f + .75f * coverage, 0.f, 1.f) * Clamp(.5f + .5f * margin, 0.f, 1.f)
        - age * 1.5f - (wall ? 4.f : 0.f);
}
inline float Prepared_Utility(float damage, float health, float coverage, float margin, float quality,
    int captured_covered, int current_covered, int age, bool wall) {
    coverage *= Clamp(current_covered / (float)(std::max)(captured_covered,1),0.f,1.f);
    return Shot_Utility(damage,health,coverage,margin,0,false) * quality - age*1.5f - (wall?4.f:0.f);
}

inline float Resolver_Quality(float rate, float prior, float pending = 0.f) {
    // Keep geometric overlap from repeatedly overriding a recently failing
    // pose. Unknown poses retain the pooled prior rather than an optimistic 50%.
    return Clamp(Clamp(rate / (std::max)(prior, .01f), .25f, 1.5f)
        / (1.f + .25f * Clamp(pending, 0.f, 4.f)), .25f, 1.5f);
}
inline float Defense_Evidence_Loss(float modeled, float shots, float failures, float total, float prior) {
    const float posterior = (Clamp(failures, 0.f, shots) + 4.f * Clamp(prior, 0.f, 1.f)) / (shots + 4.f);
    // Use total condition evidence for every arm. Weighting by each arm's own
    // count would leave under-sampled alternatives dominated by the simulator.
    const float weight = Clamp(total / (total + 6.f), 0.f, .85f);
    return (1.f - weight) * modeled + weight * posterior * 100.f;
}

// Sample a mixture over near-minimax actions. No predictable alternating side,
// and no exploration of an action whose worst-case damage is much higher.
inline int Robust_Action(const float risk[4][5], unsigned random, int fallback) {
    fallback = (std::max)(0, (std::min)(fallback, 3));
    float score[4]{}, best = 1e9f, weight[4]{}, total = 0.f;
    for (int a = 0; a < 4; ++a) {
        float worst = 0.f, average = 0.f;
        for (int m = 0; m < 5; ++m) { worst = (std::max)(worst, risk[a][m]); average += risk[a][m] / 5.f; }
        score[a] = .75f * worst + .25f * average;
        best = (std::min)(best, score[a]);
    }
    // The empirical learner already samples alternatives. Approximate geometry
    // must offer a meaningful reduction before overriding that choice; flat or
    // body-dominated losses otherwise erase learned preferences every group.
    if (score[fallback] - best < 2.f) return fallback;
    for (int a = 0; a < 4; ++a) {
        if (score[a] - best <= 8.f) weight[a] = std::exp(-(score[a] - best) / 3.f) * (a == fallback ? 1.15f : 1.f);
        total += weight[a];
    }
    float draw = (random & 0xffffffu) / 16777216.f * total;
    for (int a = 0; a < 4; ++a) { draw -= weight[a]; if (draw < 0.f) return a; }
    return fallback;
}
}
