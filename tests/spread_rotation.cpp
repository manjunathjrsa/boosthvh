#include <cassert>
#include <cmath>
#include <limits>
#include "../src/aim/Combat_Angles.hpp"

int main()
{
    // 1. Sentinel negative spread (-1.f when PrimaryAttack skips Weapon_Spread hook) & NaN sanitize to 0.
    assert(Combat_Sanitize_Weapon_Spread(-1.f) == 0.f);
    assert(Combat_Sanitize_Weapon_Spread(std::numeric_limits<float>::quiet_NaN()) == 0.f);
    assert(Combat_Sanitize_Weapon_Spread(0.035f) == 0.035f);

    // 2. Horizontal shot: exact sqrt(1 - spread_x^2) and unchanged forward_z.
    {
        float rot[2] = {};
        Combat_Compute_Spread_Rotation(-0.04f, 0.f, rot);
        const float expected = std::sqrt(1.f - 0.04f * 0.04f);
        assert(Combat_Angle_Finite(rot[0]) && Combat_Angle_Finite(rot[1]));
        assert(std::fabs(rot[0] - expected) < 1e-5f);
        assert(rot[1] == 0.f);
    }

    // 3. Steep vertical shot where |forward_z|^2 >= 1 - spread_x^2 (negative radicand previously gave NaN).
    {
        float rot[2] = {};
        Combat_Compute_Spread_Rotation(-0.0417f, 1.f, rot);
        assert(Combat_Angle_Finite(rot[0]) && Combat_Angle_Finite(rot[1]));
        assert(rot[0] == 1e-45f);
        assert(std::fabs(rot[1] - std::sqrt(1.f - 0.0417f * 0.0417f)) < 1e-5f);

        Combat_Compute_Spread_Rotation(-0.0417f, -1.f, rot);
        assert(Combat_Angle_Finite(rot[0]) && Combat_Angle_Finite(rot[1]));
        assert(rot[0] == 1e-45f);
        assert(std::fabs(rot[1] + std::sqrt(1.f - 0.0417f * 0.0417f)) < 1e-5f);
    }

    // 4. Non-finite inputs stay finite.
    {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        float rot[2] = {};
        Combat_Compute_Spread_Rotation(nan, nan, rot);
        assert(Combat_Angle_Finite(rot[0]) && Combat_Angle_Finite(rot[1]));
    }

    return 0;
}
