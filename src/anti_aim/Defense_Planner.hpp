#pragma once
#include "../aim/Combat_Inference.hpp"

// A small adversarial ensemble, NOT an enemy cheat simulator. Native model
// centers supply geometry; rotation is only a conservative pose approximation.
// It changes the profile at packet boundaries, never movement or packet validity.
unsigned int Defense_Planner_Complete = 0, Defense_Planner_Abstain = 0;
struct Defense_Planner_Threat { void* Entity; float Weight; };
Defense_Planner_Threat Defense_Planner_Threats[2]{};
int Defense_Planner_Threat_Count = 0;

void Defense_Planner_Add(void* entity, float weight) {
    int index = Defense_Planner_Threat_Count;
    if (index < 2) ++Defense_Planner_Threat_Count;
    else { index = Defense_Planner_Threats[0].Weight < Defense_Planner_Threats[1].Weight ? 0 : 1;
        if (weight <= Defense_Planner_Threats[index].Weight) return; }
    Defense_Planner_Threats[index] = {entity, weight};
}

int Defense_Planner_Select(void* local, float* origin, const float* velocity, float yaw,
    const Anti_Aim_Pattern_Config& config, int condition, int fallback, unsigned int random, float interval) {
    const double start = Statistics_Perf_Now();
    auto over = [&]() { return Statistics_Perf_Now() - start >= .6; };
    auto abstain = [&]() { ++Defense_Planner_Abstain; return fallback; };
    if (!Defense_Planner_Threat_Count) return abstain();
    Studio_Model_View model;
    if (!model.Read(local)) return abstain();
    static float bones[128][3][4];
    using Setup_Type = __int8(__thiscall*)(void*, void*, int, int, float);
    // Read the existing local bone cache; do not invalidate/reanimate the model.
    if (!Setup_Type(604209888)((void*)((unsigned int)local + 4), bones, 128, Studio_Bones_Hitbox,
        (*(Global_Variables_Structure**)607726732)->Time)) return abstain();
    float center[2][3]{}; bool found[2]{};
    for (int h = 0; h < model.Count && h < 24; ++h) {
        const unsigned int box = model.Hitboxes + h * 68;
        const int group = *(int*)(box + 4), bone = *(int*)box;
        const int part = group == 1 ? 0 : group == 2 || group == 3 ? 1 : -1;
        if (part < 0 || found[part] || bone < 0 || bone >= 128) continue;
        const float* lo = (float*)(box + 8); const float* hi = (float*)(box + 20);
        for (int a = 0; a < 3; ++a) {
            center[part][a] = bones[bone][a][3];
            for (int b = 0; b < 3; ++b) center[part][a] += bones[bone][a][b] * (lo[b] + hi[b]) * .5f;
        }
        found[part] = true;
    }
    if (!found[0] || !found[1] || over()) return abstain();
    void* state = Lag_Records_Animation_State(local);
    if (!state) return abstain();
    const float feet = *(float*)((unsigned int)state + 64);
    if (!Combat_Angle_Finite(feet)) return abstain();
    float risk[4][5]{};
    const float horizon = std::clamp(Combat_Current_Timing.Outgoing + interval * 4.f, 0.f, .2f);
    const auto& previous = Statistics_Last_Defense_Context;
    for (int t = 0; t < Defense_Planner_Threat_Count; ++t) {
        void* enemy = Defense_Planner_Threats[t].Entity;
        using Weapon_Type = void*(__thiscall*)(void*);
        void* weapon = Weapon_Type(604036352)(enemy);
        if (!weapon) return abstain();
        using Eye_Type = void(__thiscall*)(void*, float*);
        float eye[3]; Eye_Type(604058320)(enemy, eye);
        auto damage = [&](float* point, int group) {
            float ray[3] = {point[0]-eye[0], point[1]-eye[1], point[2]-eye[2]};
            const float distance = std::sqrt(ray[0]*ray[0]+ray[1]*ray[1]+ray[2]*ray[2]);
            if (distance < 1.f) return 100.f;
            for (float& axis : ray) axis /= distance;
            int unused = 0; __int8 penetrated = 0;
            const float d = Autowall_Damage(eye, ray, enemy, weapon, local, &unused, &penetrated, distance);
            // Unknown materials cannot be mistaken for reliably protective cover.
            if (!Autowall_Path_Verified) return 100.f;
            return (std::min)(100.f, Autowall_Apply_Armor(d * Autowall_Hitgroup_Multiplier(group), group, weapon, local));
        };
        const float body = damage(center[1], 2);
        if (over()) return abstain();
        for (int arm = 0; arm < 4; ++arm) {
            auto profile = config; Anti_Aim_Defense_Profile(profile, arm, interval);
            const float magnitude = (profile.Minimum_Desync + profile.Maximum_Desync) * .5f;
            float worst[5]{};
            // Neither random side is assumed known before the packet group starts.
            for (int sign : {-1, 1}) {
                const float angle = (yaw - sign * magnitude - feet) * .0174532925f;
                const float dx = center[0][0] - origin[0], dy = center[0][1] - origin[1];
                float point[3] = {origin[0] + std::cos(angle)*dx - std::sin(angle)*dy,
                    origin[1] + std::sin(angle)*dx + std::cos(angle)*dy, center[0][2]};
                const float head = damage(point, 1);
                if (over()) return abstain();
                for (int opponent = 0; opponent < 5; ++opponent) {
                    float separation = 0.f;
                    for (int a = 0; a < 3; ++a) {
                        float predicted = center[0][a];
                        if (opponent == 0 && Statistics_Have_Submitted_Origin)
                            predicted += previous.Origin[a] - origin[a]; // last networked position
                        if (opponent == 1) predicted += velocity[a] * horizon; // linear extrapolation
                        if (opponent == 2) predicted += velocity[a] * interval * Statistics_Last_Send_Choked;
                        if (opponent == 3 && a < 2) predicted = origin[a] * 2.f - center[0][a]; // opposite-side guess
                        separation += (point[a]-predicted)*(point[a]-predicted);
                    }
                    // Wide uncertainty floor: an enemy can change resolver or aim body.
                    const float likelihood = .35f + .65f * std::exp(-separation / 72.f);
                    const float loss = opponent == 4 ? body : (std::max)(body * .5f, head * likelihood);
                    worst[opponent] = (std::max)(worst[opponent], loss);
                }
            }
            const int number = *(int*)((unsigned int)enemy + 80);
            const auto& observed = Adaptive_Defense_Learner.Results[std::clamp(number, 0, 64)][std::clamp(condition, 0, 3)][arm];
            const float observed_risk = 10.f * (observed.Heads + 1.f) / (observed.Shots + 4.f);
            for (int m = 0; m < 5; ++m) risk[arm][m] += worst[m] + observed_risk;
        }
    }
    ++Defense_Planner_Complete;
    return Combat_Inference::Robust_Action(risk, random, fallback);
}
