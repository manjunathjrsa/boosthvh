#pragma once

#include <cmath>
#include <cstring>
#include <cstdint>

struct Anti_Aim_Group_Base
{
    float Yaw;
    float Offset;
    unsigned int Last_Command;
    bool Active;

    void Apply(unsigned int command, int choked, bool sent, float& yaw, float& offset)
    {
        if (!Active || choked == 0 || command != Last_Command + 1u)
        {
            Yaw = yaw;
            Offset = offset;
        }
        yaw = Yaw;
        offset = Offset;
        Last_Command = command;
        Active = !sent;
    }
};

inline bool Combat_Angle_Finite(float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    volatile std::uint32_t observed = bits;
    return (observed & 0x7f800000u) != 0x7f800000u;
}

inline bool Pitch_Feedback_Matches(float used, float current)
{
    return Combat_Angle_Finite(used) && Combat_Angle_Finite(current) && std::fabs(used - current) < 0.5f;
}

// Stored evidence is a bounded prior, not a lifetime veto on current results.
// Reuse the existing eight-result restoration budget, with unchanged arm and
// head/body ratio. Apply it during learning too so long sessions remain adaptive.
inline bool Pitch_Evidence_Bound(float& heads, float& bodies)
{
    if (!Combat_Angle_Finite(heads) || !Combat_Angle_Finite(bodies) || heads < 0.f || bodies < 0.f)
    {
        heads = bodies = 0.f;
        return true;
    }
    const double total = static_cast<double>(heads) + static_cast<double>(bodies);
    if (total <= 8.0) return false;
    const double scale = 8.0 / total;
    heads = static_cast<float>(heads * scale);
    bodies = static_cast<float>(bodies * scale);
    return true;
}

// Call only for a matched, qualified result from the pitch actually used.
// Unsupported hitgroups cannot age, add, or clear evidence.
inline bool Pitch_Evidence_Observe(float& heads, float& bodies, int hitgroup, bool decay)
{
    if (hitgroup < 1 || hitgroup > 3) return false;
    Pitch_Evidence_Bound(heads,bodies);
    if (decay) { heads *= .85f; bodies *= .85f; }
    if (hitgroup == 1) heads += 1.f;
    else bodies += 1.f;
    Pitch_Evidence_Bound(heads,bodies);
    const float threshold = decay ? 2.5f : 3.f;
    return bodies >= threshold && heads * threshold < bodies;
}

// Network eye pitch is quantized. A stable fake value can move by one or two
// encoded steps and must keep the same learned arm; exact float equality loses
// that feedback. Keep the anchor fixed so a genuinely changing real pitch
// cannot walk indefinitely through the same slot.
inline bool Pitch_Key_Matches(float stored, float current)
{
    if (!Combat_Angle_Finite(stored) || !Combat_Angle_Finite(current)) return false;
    return std::fabs(std::remainder(current - stored, 360.f)) <= 0.36f;
}

// Phase 2: bucket jittered fake pitches into stable clamping families while keeping
// real pitches (-90..90) strictly under Pitch_Key_Matches's 0.36-deg window.
inline int Pitch_Fake_Family(float pitch)
{
    if (!Combat_Angle_Finite(pitch)) return 0;
    float p = std::remainder(pitch, 360.f);
    if (p < 0.f) p += 360.f;
    if (p >= 360.f) p -= 360.f;
    if (p > 90.5f && p < 179.5f) return 1;
    if (p >= 179.5f && p <= 180.5f) return 2;
    if (p > 180.5f && p < 269.5f) return 3;
    return 0;
}

inline bool Pitch_Family_Matches(float stored, float current)
{
    if (Pitch_Key_Matches(stored, current)) return true;
    const int family = Pitch_Fake_Family(stored);
    return family != 0 && family == Pitch_Fake_Family(current);
}

// r10 (Classic_Fake_Up): the user command's 16-bit quantization without the wrap into 0-360, so a negative pitch
// stays negative. Compress_Angle (Copy_Command.hpp) turned -180.0055 into 179.9945, which the server clamps down (+90);
// sent as -180.0055 it clamps up (-90), while every other client still receives it mod 360 (about 179.91).
inline float Compress_Angle_Signed(float value)
{
    const float wrapped = ((int)(value / 360.f * 65536) & 65535) * (360.f / 65536);
    return value < 0.f && wrapped > 0.f ? wrapped - 360.f : wrapped;
}

// r9 (Pitch_Arm_Keep): the pitch slot a new network value takes. Keep false is the old rule: the least recently seen.
// Learned arms were lost at round starts (of 13 switches to -90 at 179.91 in the 27-29 Nov logs, 6 went back to the
// network value, each right after "local spawn"): in freeze time his real pitch arrives as a new value nearly every update,
// and four of them pushed out his fake pitch's slot with its arm and hit counts. Keep true: replace a slot with no hits
// first, then one with hits still on its first arm, and one that moved to another arm only when all of them have.
inline int Pitch_Slot_Replace(const int* seen, const int* arm, const float* heads, const float* bodies, int count, bool keep)
{
    int best = 0;
    int best_rank = 3;
    for (int index = 0; index < count; ++index)
    {
        const int rank = !keep ? 0 : arm[index] != 0 ? 2 : (heads[index] + bodies[index] > 0.f ? 1 : 0);
        if (rank < best_rank || (rank == best_rank && seen[index] < seen[best]))
        {
            best = index;
            best_rank = rank;
        }
    }
    return best;
}

// Inspect bits because the release build assumes finite floating-point inputs.
inline float Anti_Aim_Roll_Value(float requested)
{
    if (!Combat_Angle_Finite(requested)) return 0.f;
    // Stay away from a 90-degree roll, where horizontal right can collapse.
    return requested < -45.f ? -45.f : (requested > 45.f ? 45.f : requested);
}

// Phase 2 Resolver: track rapid alternating yaw flips (jitter AA) and bias cold-start
// candidate selection before real hit feedback arrives.
inline void Resolver_Update_Jitter(int yaw_state, float yaw_delta, int& flip_streak, float& flip_avg)
{
    const float abs_delta = std::fabs(yaw_delta);
    if (yaw_state == 1 && abs_delta >= 45.f)
    {
        if (flip_streak < 16) ++flip_streak;
        flip_avg = flip_streak <= 1 ? abs_delta : flip_avg + 0.35f * (abs_delta - flip_avg);
    }
    else if (flip_streak > 0)
    {
        --flip_streak;
    }
}

inline float Resolver_Jitter_Prior(float candidate_angle, int yaw_state, int flip_streak, float /*flip_avg*/, float candidate_shots)
{
    if (yaw_state != 1 || flip_streak < 2 || candidate_shots >= 3.f) return 0.f;
    const float fade = 1.f - (candidate_shots < 0.f ? 0.f : candidate_shots) / 3.f;
    const float abs_angle = std::fabs(candidate_angle);
    if (abs_angle <= 5.f) return 0.07f * fade;
    if (abs_angle <= 45.f) return 0.04f * fade;
    return 0.f;
}

inline int Resolver_Wall_Edge_Side(float left_fraction, float right_fraction)
{
    if (left_fraction < 0.98f && left_fraction + 0.08f < right_fraction) return 1;
    if (right_fraction < 0.98f && right_fraction + 0.08f < left_fraction) return -1;
    return 0;
}

inline float Resolver_Freestand_Cold_Prior(const float* candidate_head, const float* enemy_center,
    const float* left_dir_2d, int wall_side, float candidate_shots)
{
    if (wall_side == 0 || !candidate_head || !enemy_center || !left_dir_2d || candidate_shots >= 3.f) return 0.f;
    const float fade = 1.f - (candidate_shots < 0.f ? 0.f : candidate_shots) / 3.f;
    const float dx = candidate_head[0] - enemy_center[0];
    const float dy = candidate_head[1] - enemy_center[1];
    const float side_dot = (dx * left_dir_2d[0] + dy * left_dir_2d[1]) * static_cast<float>(wall_side);
    return side_dot > 2.f ? 0.055f * fade : 0.f;
}

inline float Combat_Sanitize_Weapon_Spread(float spread)
{
    return Combat_Angle_Finite(spread) && spread >= 0.f ? spread : 0.f;
}

// Guards steep vertical shots where |forward_z|^2 >= 1 - spread_x^2 would take sqrt of a negative value.
inline void Combat_Compute_Spread_Rotation(float spread_x, float forward_z, float rotation[2])
{
    const float safe_spread_x = Combat_Angle_Finite(spread_x) ? spread_x : 0.f;
    const float safe_forward_z = Combat_Angle_Finite(forward_z)
        ? (forward_z < -1.f ? -1.f : (forward_z > 1.f ? 1.f : forward_z))
        : 0.f;
    const float raw_length = 1.f - safe_spread_x * safe_spread_x;
    const float length = raw_length > 0.f ? raw_length : 0.f;
    const float radicand = length - safe_forward_z * safe_forward_z;

    float rot0 = 1e-45f;
    if (Combat_Angle_Finite(radicand) && radicand > 0.f)
    {
        const float root = std::sqrt(radicand);
        if (Combat_Angle_Finite(root) && root > 1e-45f)
        {
            rot0 = root;
        }
    }

    const float clamped_z = std::copysign(std::sqrt(length), safe_forward_z);
    rotation[0] = rot0;
    rotation[1] = (rot0 == 1e-45f) ? clamped_z : safe_forward_z;
}
