#include <cassert>
#include <cmath>
#include <limits>
#include "../src/movement/Move_Fix.hpp"

int main()
{
    // 1. Standard 180-deg backwards AA preserves world movement direction inside [-450, 450].
    {
        const float fwd[3] = { -1.f, 0.f, 0.f };
        const float right[3] = { 0.f, 1.f, 0.f };
        const float desired[2] = { 450.f, 0.f };
        float out[2] = {};
        Compute_Ground_Move_Fix(fwd, right, desired, out);
        assert(out[0] == -450.f && out[1] == 0.f);
    }

    // 2. Vertical pitch (+-90 deg) collapses Forward_xy to zero: must NOT divide by zero or produce NaN.
    {
        const float fwd[3] = { 0.f, 0.f, -1.f };
        const float right[3] = { 0.f, -1.f, 0.f };
        const float desired[2] = { 100.f, -200.f };
        float out[2] = {};
        Compute_Ground_Move_Fix(fwd, right, desired, out);
        assert(Move_Fix_Finite(out[0]) && Move_Fix_Finite(out[1]));
        assert(out[0] == 0.f && out[1] == 200.f);
    }

    // 3. Extreme roll making Forward_xy & Right_xy collinear must remain finite and clamped to [-450, 450].
    {
        const float fwd[3] = { 1.f, 0.f, 0.f };
        const float right[3] = { 1.f, 1e-6f, 0.f };
        const float desired[2] = { 400.f, 200.f };
        float out[2] = {};
        Compute_Ground_Move_Fix(fwd, right, desired, out);
        assert(Move_Fix_Finite(out[0]) && Move_Fix_Finite(out[1]));
        assert(std::fabs(out[0]) <= 450.f && std::fabs(out[1]) <= 450.f);
    }

    // 4. Diagonal W+D (450, 450) rotated by 45 deg exceeds 450 on one axis before uniform scaling:
    // scale both axes uniformly so wish direction stays exact and <= 450.
    {
        const float s = std::sqrt(0.5f);
        const float fwd[3] = { s, s, 0.f };
        const float right[3] = { s, -s, 0.f };
        const float desired[2] = { 450.f, 450.f };
        float out[2] = {};
        Compute_Ground_Move_Fix(fwd, right, desired, out);
        assert(out[0] == 450.f && out[1] == 0.f);
    }

    // 5. Compute_Desired_Ground_Move falls back to Move_Angles yaw when vertical pitch collapses basis.
    {
        const float zero[3] = { 0.f, 0.f, 1.f };
        float desired[2] = {};
        Compute_Desired_Ground_Move(zero, zero, 90.f, 400.f, 0.f, desired);
        assert(Move_Fix_Finite(desired[0]) && Move_Fix_Finite(desired[1]));
        assert(std::fabs(desired[0]) < 1e-3f && std::fabs(desired[1] - 400.f) < 1e-2f);
    }

    // 6. Non-finite inputs safely zero output.
    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float fwd[3] = { 1.f, 0.f, 0.f };
        const float right[3] = { 0.f, -1.f, 0.f };
        const float bad[2] = { nan, 100.f };
        float out[2] = { 123.f, 456.f };
        Compute_Ground_Move_Fix(fwd, right, bad, out);
        assert(out[0] == 0.f && out[1] == 0.f);
    }

    return 0;
}
