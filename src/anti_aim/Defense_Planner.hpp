#pragma once
#include "../aim/Combat_Inference.hpp"
#include "Defense_Game.hpp"

// A small adversarial ensemble, NOT an enemy cheat simulator. Native model
// centers supply geometry; rotation is only a conservative pose approximation.
// It changes the profile at packet boundaries, never movement or packet validity.
unsigned int Defense_Planner_Complete = 0, Defense_Planner_Abstain = 0;
// v7.6.32: the abstain total split by cause. Every packet group with no enemy to plan against used to be counted as a
// budget/state fallback (about 150 per 10 s with nobody around), which hid the fallbacks that matter.
unsigned int Defense_Planner_No_Threat = 0, Defense_Planner_Over_Budget = 0;
struct Defense_Planner_Threat { void* Entity; float Weight; };
Defense_Planner_Threat Defense_Planner_Threats[2]{};
int Defense_Planner_Threat_Count = 0;
int Defense_Planner_Selected_Side = 0;
unsigned int Defense_Game_Choices[8]{};
unsigned int Defense_Game_Learned_Kept = 0;
float Defense_Game_Last_Worst = 0.f, Defense_Game_Last_Cover = 0.f;
struct Defense_Local_Sample {
    void* Entity = nullptr;
    unsigned int Session = 0, Epoch = 0;
    int Condition = -1;
    float Time = 0.f, Feet = 0.f, Offset[3]{}, Radius = 0.f;
    bool Valid = false;
} Defense_Local;

void Defense_Project_Submission(Defense_Context& context, void* local, float now) {
    const int number = *(int*)((unsigned int)local + 80);
    if (!context.Anti_Aim || !context.Animation_Valid || !Defense_Local.Valid || Defense_Local.Entity != local
        || Defense_Local.Session != V7_Session || number <= 0 || number >= 65
        || Defense_Local.Epoch != V7_Model_Epoch[number] || Defense_Local.Condition != context.Condition
        || now < Defense_Local.Time || now - Defense_Local.Time > .2f) return;
    float offset[3];
    Defense_Game::Rotate_Head(Defense_Local.Offset, Defense_Local.Feet,
        context.Sent_Yaw + context.Modeled_Desync, offset);
    for (int a = 0; a < 3; ++a) context.Estimated_Head[a] = context.Origin[a] + offset[a];
    context.Estimated_Head_Radius = Defense_Local.Radius;
    context.Estimated_Head_Valid = true;
}

void Defense_Planner_Add(void* entity, float weight) {
    int index = Defense_Planner_Threat_Count;
    if (index < 2) ++Defense_Planner_Threat_Count;
    else { index = Defense_Planner_Threats[0].Weight < Defense_Planner_Threats[1].Weight ? 0 : 1;
        if (weight <= Defense_Planner_Threats[index].Weight) return; }
    Defense_Planner_Threats[index] = {entity, weight};
}

int Defense_Planner_Select(void* local, float* origin, const float* velocity, float yaw,
    const Anti_Aim_Pattern_Config& config, int condition, int fallback, unsigned int random, float interval,
    unsigned int magnitude_sample, bool joint_side, const Anti_Aim_Patterns& pattern_state,
    unsigned int command, int choked, bool sent, unsigned int yaw_sample, int planned_choke, bool guided) {
    Defense_Planner_Selected_Side = 0;
    const double start = Statistics_Perf_Now();
    auto over = [&]() { const double now = Statistics_Perf_Now(); return now - start >= .6 || Combat_Frame_Work.Exhausted(now); };
    // A budget that has run out by the time of the abstain is its cause; anything else is model/state.
    auto abstain = [&]() { ++Defense_Planner_Abstain; Defense_Planner_Over_Budget += over(); return fallback; };
    if (!Defense_Planner_Threat_Count) { ++Defense_Planner_Abstain; ++Defense_Planner_No_Threat; return fallback; }
    if (Combat_Frame_Work.Exhausted(start)) { ++Combat_Optional_Skips; return abstain(); }
    Studio_Model_View model;
    if (!model.Read(local)) return abstain();
    static float bones[128][3][4];
    using Setup_Type = __int8(__thiscall*)(void*, void*, int, int, float);
    // Read the existing local bone cache; do not invalidate/reanimate the model.
    if (!Setup_Type(604209888)((void*)((unsigned int)local + 4), bones, 128, Studio_Bones_Hitbox,
        (*(Global_Variables_Structure**)607726732)->Time)) return abstain();
    float center[2][3]{}; bool found[2]{}; float head_radius = 0.f;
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
        if (part == 0) {
            float squared = 0.f;
            for (int a = 0; a < 3; ++a) squared += (hi[a]-lo[a])*(hi[a]-lo[a])*.25f;
            head_radius = std::sqrt(squared) + 2.f; // conservative client-model uncertainty
        }
    }
    if (!found[0] || !found[1] || over()) return abstain();
    for (int a = 0; a < 3; ++a)
        if (!Combat_Angle_Finite(origin[a]) || !Combat_Angle_Finite(center[0][a])
            || !Combat_Angle_Finite(center[1][a]) || !Combat_Angle_Finite(velocity[a])) return abstain();
    void* state = Lag_Records_Animation_State(local);
    if (!state) return abstain();
    const float feet = *(float*)((unsigned int)state + 64);
    if (!Combat_Angle_Finite(feet)) return abstain();
    const int local_number = *(int*)((unsigned int)local + 80);
    if (local_number <= 0 || local_number >= 65 || !Combat_Angle_Finite(head_radius) || head_radius < 1.f || head_radius > 24.f) return abstain();
    const float now = (*(Global_Variables_Structure**)607726732)->Real_Time;
    Defense_Local.Entity = local; Defense_Local.Session = V7_Session; Defense_Local.Epoch = V7_Model_Epoch[local_number];
    Defense_Local.Condition = condition; Defense_Local.Time = now; Defense_Local.Feet = feet; Defense_Local.Radius = head_radius;
    for (int a = 0; a < 3; ++a) Defense_Local.Offset[a] = center[0][a] - origin[a];
    Defense_Local.Valid = true;
    float points[8][3]{}, repeat[8]{};
    for (int arm = 0; arm < 4; ++arm) {
        auto profile = config; Anti_Aim_Defense_Profile(profile, arm, interval);
        auto candidate = pattern_state; candidate.Update(command, choked, sent, condition, profile, yaw_sample, magnitude_sample);
        const float magnitude = candidate.Desync_Magnitude;
        const float candidate_yaw = yaw + candidate.Yaw_Shift;
        for (int side = 0; side < 2; ++side) {
            const int action = arm * 2 + side;
            const float desired = (side ? -1.f : 1.f) * magnitude;
            float projected_feet = candidate_yaw + desired;
            if (joint_side && !Defense_Game::Forecast_Feet(Anti_Aim_Animation, candidate_yaw, desired, interval,
                sent ? 0 : std::clamp(planned_choke-choked, 1, 21), guided, projected_feet, [&](){return !over();})) return abstain();
            if (over()) return abstain();
            float offset[3]; Defense_Game::Rotate_Head(Defense_Local.Offset, feet, projected_feet, offset);
            for (int a = 0; a < 3; ++a) points[action][a] = origin[a] + offset[a];
            for (unsigned int back = 1; back <= Defense_Packet_History.Count && back <= 8; ++back) {
                const auto& old = Defense_Packet_History.Entries[(Defense_Packet_History.Next - back) % 256];
                const float age = now - old.Time;
                if (age > .35f) break;
                if (age < 0.f || !old.Estimated_Head_Valid || old.Condition != condition || old.Firing) continue;
                float previous_offset[3]; for (int a = 0; a < 3; ++a) previous_offset[a] = old.Estimated_Head[a] - old.Origin[a];
                repeat[action] = (std::max)(repeat[action], Defense_Game::Repeat_Cost(offset, previous_offset, head_radius, age));
            }
        }
    }
    float game_loss[Defense_Game::Rays][8]{}, ray_cover[Defense_Game::Rays][8]{}; int game_rows = 0;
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
        for (float axis : eye) if (!Combat_Angle_Finite(axis)) return abstain();
        auto damage = [&](float* point, int group) {
            float ray[3] = {point[0]-eye[0], point[1]-eye[1], point[2]-eye[2]};
            const float distance = std::sqrt(ray[0]*ray[0]+ray[1]*ray[1]+ray[2]*ray[2]);
            if (distance < 1.f) return 100.f;
            for (float& axis : ray) axis /= distance;
            int unused = 0; __int8 penetrated = 0;
            const float d = Autowall_Damage(eye, ray, enemy, weapon, local, &unused, &penetrated, distance);
            // Unknown materials cannot be mistaken for reliably protective cover.
            if (!Autowall_Path_Verified || !Combat_Angle_Finite(d) || d < 0.f) return 100.f;
            return (std::min)(100.f, Autowall_Apply_Armor(d * Autowall_Hitgroup_Multiplier(group), group, weapon, local));
        };
        const float body = damage(center[1], 2);
        float head_damage[8]{};
        if (over()) return abstain();
        for (int arm = 0; arm < 4; ++arm) {
            float worst[5]{};
            // Neither random side is assumed known before the packet group starts.
            for (int sign : {-1, 1}) {
                const int action = arm * 2 + (sign > 0 ? 1 : 0);
                float* point = points[action];
                const float head = damage(point, 1);
                head_damage[action] = head;
                if (over()) return abstain();
                for (int opponent = 0; !joint_side && opponent < 5; ++opponent) {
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
            if (joint_side) continue; // joint matrix replaces the legacy five-model risk
            const int number = *(int*)((unsigned int)enemy + 80);
            const int state_index = std::clamp(condition, 0, 3);
            int evidence_enemy = std::clamp(number, 0, 64);
            float total = 0.f, failures = 0.f;
            for (const auto& row : Adaptive_Defense_Learner.Results[evidence_enemy][state_index]) total += row.Shots;
            if (total < 8.f) evidence_enemy = 0;
            total = 0.f;
            for (const auto& row : Adaptive_Defense_Learner.Results[evidence_enemy][state_index]) {
                total += row.Shots; failures += (std::min)(row.Heads, row.Shots);
            }
            const auto& observed = Adaptive_Defense_Learner.Results[evidence_enemy][state_index][arm];
            const float prior = (failures + 1.f) / (total + 4.f);
            for (int m = 0; m < 5; ++m)
                risk[arm][m] += Combat_Inference::Defense_Evidence_Loss(worst[m], observed.Shots, observed.Heads, total, prior);
        }
        if (joint_side) {
            float rays[11][3]{}; int ray_count = 8;
            for (int a = 0; a < 8; ++a) __builtin_memcpy(rays[a], points[a], sizeof(rays[a]));
            // The visible client pose and two submitted historical estimates
            // are additional enemy aim choices; no assumption of exact resolving.
            __builtin_memcpy(rays[ray_count++], center[0], sizeof(center[0]));
            for (unsigned int back = 1; back <= Defense_Packet_History.Count && ray_count < 11; ++back) {
                const auto& old = Defense_Packet_History.Entries[(Defense_Packet_History.Next-back)%256];
                if (now - old.Time > .25f) break;
                if (now < old.Time || !old.Estimated_Head_Valid || old.Firing) continue;
                __builtin_memcpy(rays[ray_count++], old.Estimated_Head, sizeof(old.Estimated_Head));
            }
            const int number = *(int*)((unsigned int)enemy + 80), state_index = std::clamp(condition, 0, 3);
            int evidence_enemy = std::clamp(number, 0, 64); float total = 0.f, failures = 0.f;
            for (const auto& row : Adaptive_Defense_Learner.Results[evidence_enemy][state_index]) total += row.Shots;
            if (total < 8.f) evidence_enemy = 0;
            total = 0.f;
            for (const auto& row : Adaptive_Defense_Learner.Results[evidence_enemy][state_index]) { total += row.Shots; failures += (std::min)(row.Heads, row.Shots); }
            const float prior = (failures + 1.f) / (total + 4.f);
            for (int r = 0; r <= ray_count && game_rows < Defense_Game::Rays; ++r, ++game_rows) for (int a = 0; a < 8; ++a) {
                const bool covered = r < ray_count && Defense_Game::Ray_Covers(eye, rays[r], points[a], head_radius);
                const float physical = r == ray_count ? body : head_damage[a] * (covered ? 1.f : .15f);
                const auto& observed = Adaptive_Defense_Learner.Results[evidence_enemy][state_index][a/2];
                game_loss[game_rows][a] = Combat_Inference::Defense_Evidence_Loss(physical, observed.Shots, observed.Heads, total, prior);
                ray_cover[game_rows][a] = covered ? 1.f : 0.f;
            }
        }
    }
    if (joint_side) {
        float prior[8]{};
        const float positive = Defense_Side_Results.Positive_Probability(Anti_Aim_Primary, condition);
        for (int a = 0; a < 8; ++a) prior[a] = (a % 2 ? 1.f-positive : positive) * (a/2 == fallback ? 1.15f : 1.f);
        auto policy = Defense_Game::Solve(game_loss, game_rows, prior, repeat);
        if (!policy.Valid || over()) return abstain();
        const auto learned = Defense_Game::Learned_Policy(game_loss,game_rows,fallback,positive);
        if (Defense_Game::Prefer_Learned(policy,learned)) { policy = learned; ++Defense_Game_Learned_Kept; }
        if (Interface_AA_Safe_Diversity.Integer) policy = Defense_Game::Safe_Diversity(policy, game_loss, game_rows);
        const int action = Defense_Game::Sample(policy, random);
        Defense_Game_Last_Worst = policy.Worst_Loss; Defense_Game_Last_Cover = 0.f;
        for (int r = 0; r < game_rows; ++r) {
            float cover = 0.f; for (int a = 0; a < 8; ++a) cover += policy.Probability[a] * ray_cover[r][a];
            Defense_Game_Last_Cover = (std::max)(Defense_Game_Last_Cover, cover);
        }
        Defense_Planner_Selected_Side = action % 2 ? -1 : 1; // even actions request positive feet-minus-eye yaw
        ++Defense_Game_Choices[action]; ++Defense_Planner_Complete;
        return action / 2;
    }
    ++Defense_Planner_Complete;
    return Combat_Inference::Robust_Action(risk, random, fallback);
}
