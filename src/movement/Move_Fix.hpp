#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

inline bool Move_Fix_Finite(float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    volatile std::uint32_t observed = bits;
    return (observed & 0x7f800000u) != 0x7f800000u;
}

inline bool Move_Fix_Normalize_2D(float& x, float& y)
{
    if (!Move_Fix_Finite(x) || !Move_Fix_Finite(y))
    {
        x = 0.f;
        y = 0.f;
        return false;
    }
    const float length_sq = x * x + y * y;
    if (length_sq <= 1e-12f)
    {
        x = 0.f;
        y = 0.f;
        return false;
    }
    if (std::fabs(length_sq - 1.f) <= 1e-6f)
    {
        return true;
    }
    const float length = std::sqrt(length_sq);
    x /= length;
    y /= length;
    return true;
}

// Builds the 2D world-space desired movement vector while guarding vertical pitch collapse.
inline void Compute_Desired_Ground_Move(const float* forward_in, const float* right_in,
    float yaw_deg, float cmd_forward, float cmd_side, float desired_out[2])
{
    if (!Move_Fix_Finite(cmd_forward) || !Move_Fix_Finite(cmd_side) || !Move_Fix_Finite(yaw_deg))
    {
        desired_out[0] = 0.f;
        desired_out[1] = 0.f;
        return;
    }
    float fx = forward_in[0], fy = forward_in[1];
    float rx = right_in[0], ry = right_in[1];
    const float yaw_rad = yaw_deg * 0.017453292519943295f;
    if (!Move_Fix_Normalize_2D(fx, fy))
    {
        fx = std::cos(yaw_rad);
        fy = std::sin(yaw_rad);
    }
    if (!Move_Fix_Normalize_2D(rx, ry))
    {
        rx = std::sin(yaw_rad);
        ry = -std::cos(yaw_rad);
    }
    desired_out[0] = fx * cmd_forward + rx * cmd_side;
    desired_out[1] = fy * cmd_forward + ry * cmd_side;
}

// Rotates world-space 2D movement into Command->Angles space without divide-by-zero NaNs
// at vertical pitch (+-90 deg) or extreme roll, preserving direction within [-450, 450].
inline void Compute_Ground_Move_Fix(const float* forward_in, const float* right_in,
    const float desired_in[2], float move_out[2])
{
    if (!Move_Fix_Finite(desired_in[0]) || !Move_Fix_Finite(desired_in[1]))
    {
        move_out[0] = 0.f;
        move_out[1] = 0.f;
        return;
    }
    float fx = forward_in[0], fy = forward_in[1];
    float rx = right_in[0], ry = right_in[1];
    const bool has_f = Move_Fix_Normalize_2D(fx, fy);
    const bool has_r = Move_Fix_Normalize_2D(rx, ry);

    const float divisor = fx * ry - rx * fy;
    float fwd = 0.f;
    float side = 0.f;
    if (Move_Fix_Finite(divisor) && std::fabs(divisor) > 1e-4f)
    {
        fwd = (desired_in[0] * ry - rx * desired_in[1]) / divisor;
        side = (fx * desired_in[1] - desired_in[0] * fy) / divisor;
    }
    else if (has_r)
    {
        fwd = 0.f;
        side = desired_in[0] * rx + desired_in[1] * ry;
    }
    else if (has_f)
    {
        fwd = desired_in[0] * fx + desired_in[1] * fy;
        side = 0.f;
    }

    if (!Move_Fix_Finite(fwd) || !Move_Fix_Finite(side))
    {
        move_out[0] = 0.f;
        move_out[1] = 0.f;
        return;
    }
    const float peak = (std::max)(std::fabs(fwd), std::fabs(side));
    if (peak > 450.f)
    {
        const float scale = 450.f / peak;
        fwd *= scale;
        side *= scale;
    }
    fwd = std::clamp(fwd, -450.f, 450.f);
    side = std::clamp(side, -450.f, 450.f);
    move_out[0] = static_cast<float>(static_cast<__int16>(std::lround(fwd)));
    move_out[1] = static_cast<float>(static_cast<__int16>(std::lround(side)));
}
