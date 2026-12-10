#pragma once

#include "../anti_aim/Native_Animation_Model.hpp"
#include <algorithm>
#include <cmath>

// Tracks an opponent's CS:S v34 BodyYaw animation state across packets using the
// verified AA_Animation_Step math so low-choke, unchoked, and velocity-locked
// (Leg_Mode == 2) updates constrain which candidate desync offsets are reachable.
struct Resolver_Anim_Tracker
{
    AA_Animation_State State{};
    float Last_Sim_Time = 0.f;
    float Last_Body_Yaw = 0.f;
    bool Valid = false;
};

inline bool Resolver_Anim_Finite(float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    volatile std::uint32_t observed = bits;
    return (observed & 0x7f800000u) != 0x7f800000u;
}

inline void Resolver_Anim_Reset(Resolver_Anim_Tracker& tracker)
{
    tracker = {};
}

inline void Resolver_Anim_Anchor(Resolver_Anim_Tracker& tracker, float eye_yaw, float resolved_body_yaw, float shot_sim = -1.f)
{
    if (!tracker.Valid || !Resolver_Anim_Finite(eye_yaw) || !Resolver_Anim_Finite(resolved_body_yaw)) return;
    if (shot_sim >= 0.f && std::fabs(shot_sim - tracker.Last_Sim_Time) > 0.05f) return;
    tracker.State.Feet = AA_Wrap(eye_yaw - resolved_body_yaw);
    tracker.State.Goal = AA_Wrap(eye_yaw);
    tracker.Last_Body_Yaw = AA_Wrap(resolved_body_yaw);
}

inline float Resolver_Anim_Fade_Prior(float prior, float context_shots)
{
    if (!Resolver_Anim_Finite(prior) || context_shots >= 4.f) return 0.f;
    const float clamped = context_shots < 0.f ? 0.f : context_shots;
    return prior * (1.f - clamped / 4.f);
}

inline float Resolver_Anim_Context_Fade(float prior, float context_shots, int choked_ticks)
{
    if (choked_ticks == 0) return Resolver_Anim_Fade_Prior(prior, 0.f);
    return Resolver_Anim_Fade_Prior(prior, choked_ticks <= 3 ? context_shots * 0.5f : context_shots);
}

inline void Resolver_Anim_Simulate_Packet(Resolver_Anim_Tracker& tracker,
    float network_yaw, float pitch, float vx, float vy,
    int choked_ticks, float sim_time, float dt,
    float max_body, int leg_mode, float rate, float face_front,
    const float* candidate_angles, int candidate_count, float* out_prior)
{
    if (!candidate_angles || candidate_count <= 0 || !out_prior) return;
    for (int i = 0; i < candidate_count; ++i) out_prior[i] = 0.f;

    if (!Resolver_Anim_Finite(network_yaw) || !Resolver_Anim_Finite(vx) || !Resolver_Anim_Finite(vy) || !Resolver_Anim_Finite(sim_time))
        return;

    const float wrapped_yaw = AA_Wrap(network_yaw);
    const float safe_pitch = Resolver_Anim_Finite(pitch) ? std::clamp(pitch, -4096.f, 4096.f) : 0.f;
    const float safe_vx = std::clamp(vx, -5000.f, 5000.f);
    const float safe_vy = std::clamp(vy, -5000.f, 5000.f);
    const int choked = std::clamp(choked_ticks, 0, 21);
    const float safe_dt = Resolver_Anim_Finite(dt) ? std::clamp(dt, 0.005f, 0.05f) : 0.01f;
    const float safe_max_body = Resolver_Anim_Finite(max_body) ? std::clamp(max_body, 15.f, 90.f) : 90.f;
    const int safe_leg = std::clamp(leg_mode, 0, 2);
    const float safe_rate = Resolver_Anim_Finite(rate) ? std::clamp(rate, 100.f, 2000.f) : 720.f;
    const float safe_face = Resolver_Anim_Finite(face_front) ? std::clamp(face_front, 0.f, 60.f) : 3.f;

    if (!tracker.Valid || sim_time < tracker.Last_Sim_Time || sim_time - tracker.Last_Sim_Time > 1.5f)
    {
        tracker.State = {};
        tracker.State.Eye = wrapped_yaw;
        tracker.State.Pitch = safe_pitch;
        tracker.State.Goal = wrapped_yaw;
        tracker.State.Feet = wrapped_yaw;
        tracker.State.Last_Turn = sim_time;
        tracker.State.Max_Body = safe_max_body;
        tracker.State.Leg_Mode = safe_leg;
        tracker.State.Initialized = false;
        tracker.Last_Body_Yaw = 0.f;
        tracker.Valid = true;
    }

    tracker.State.Max_Body = safe_max_body;
    tracker.State.Leg_Mode = safe_leg;

    AA_Animation_Input in{};
    in.Pitch = safe_pitch;
    in.X = safe_vx;
    in.Y = safe_vy;
    in.Dt = safe_dt;
    in.Rate = safe_rate;
    in.Face_Front = safe_face;

    if (choked == 0)
    {
        in.Time = sim_time;
        in.Eye = wrapped_yaw;
        AA_Animation_Step(tracker.State, in);
        const float exact = AA_Wrap(wrapped_yaw - tracker.State.Feet);
        tracker.Last_Body_Yaw = exact;
        tracker.Last_Sim_Time = sim_time;

        for (int i = 0; i < candidate_count; ++i)
        {
            const float err = std::fabs(AA_Wrap(candidate_angles[i] - exact));
            if (err <= 12.f) out_prior[i] = 0.08f;
            else if (err <= 25.f) out_prior[i] = 0.04f;
            else if (err >= 55.f) out_prior[i] = -0.05f;
        }
        return;
    }

    const float held_delta = AA_Wrap(tracker.State.Eye - wrapped_yaw);
    const float offsets[9] = { 0.f, 90.f, -90.f, 45.f, -45.f, 135.f, -135.f, 180.f, held_delta };
    float reachable[11]{};
    const float base_time = sim_time - choked * safe_dt;

    // Evaluate 9 constant choked offsets plus +-90 CS:S v34 multi-step convergence ramps.
    for (int h = 0; h < 11; ++h)
    {
        AA_Animation_State sim = tracker.State;
        for (int tick = 0; tick < choked; ++tick)
        {
            float step_off = 0.f;
            if (h < 9)
            {
                step_off = offsets[h];
            }
            else
            {
                const float sign = h == 9 ? 1.f : -1.f;
                step_off = sign * (tick == 0 ? 75.f : tick == 1 ? 150.f : tick == 2 ? 200.f : 150.f);
            }
            in.Time = base_time + tick * safe_dt;
            in.Eye = AA_Wrap(wrapped_yaw + step_off);
            AA_Animation_Step(sim, in);
        }
        in.Time = sim_time;
        in.Eye = wrapped_yaw;
        AA_Animation_Step(sim, in);
        reachable[h] = AA_Wrap(wrapped_yaw - sim.Feet);
    }

    const float track_eye = AA_Wrap(wrapped_yaw + tracker.Last_Body_Yaw);
    for (int tick = 0; tick < choked; ++tick)
    {
        in.Time = base_time + tick * safe_dt;
        in.Eye = track_eye;
        AA_Animation_Step(tracker.State, in);
    }
    in.Time = sim_time;
    in.Eye = wrapped_yaw;
    AA_Animation_Step(tracker.State, in);
    tracker.Last_Sim_Time = sim_time;

    const bool low_choke = choked <= 3;
    const float reward = low_choke ? 0.06f : 0.035f;
    const float near_reward = low_choke ? 0.025f : 0.01f;
    const float penalty = low_choke ? -0.06f : -0.045f;
    const float far_threshold = low_choke ? 45.f : 50.f;

    for (int i = 0; i < candidate_count; ++i)
    {
        float best_err = 360.f;
        for (int h = 0; h < 11; ++h)
        {
            const float err = std::fabs(AA_Wrap(candidate_angles[i] - reachable[h]));
            if (err < best_err) best_err = err;
        }
        if (best_err <= 12.f) out_prior[i] = reward;
        else if (best_err <= 25.f) out_prior[i] = near_reward;
        else if (best_err >= far_threshold) out_prior[i] = penalty;
    }
}
