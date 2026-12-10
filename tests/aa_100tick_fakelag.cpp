#include <cassert>
#include <cmath>
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include "../src/anti_aim/Native_Animation_Model.hpp"

int main()
{
    constexpr float Dt = 0.01f; // 100-tick server

    // 1. Slow/standing speeds (<480 u/s) cannot break 64u cleanly inside 11 ticks: force 3-6 tick short cycle.
    for (float slow_speed : { 0.f, 150.f, 250.f, 450.f })
    {
        for (unsigned int rng = 0; rng < 32; ++rng)
        {
            const int cap = Classic_Adaptive_Group_Cap(slow_speed, Dt, 2, 14, 7, rng);
            assert(cap >= 3 && cap <= 6);
        }
    }

    // 2. Medium and fast bhop speeds (>= 480 u/s, e.g. 507, 700, 950, 1280 u/s) break >64u cleanly instead of freezing intact at 58u.
    {
        for (unsigned int rng = 0; rng < 16; ++rng)
        {
            const int cap_507 = Classic_Adaptive_Group_Cap(507.f, Dt, 2, 14, 14, rng);
            assert(cap_507 >= 13 && cap_507 <= 14);
        }

        const int cap_700 = Classic_Adaptive_Group_Cap(700.f, Dt, 2, 14, 7, 0u);
        assert(cap_700 >= 10 && cap_700 <= 12);

        const int cap_950 = Classic_Adaptive_Group_Cap(950.f, Dt, 2, 14, 7, 1u);
        assert(cap_950 >= 7 && cap_950 <= 9);

        const int cap_1280 = Classic_Adaptive_Group_Cap(1280.f, Dt, 2, 14, 7, 2u);
        assert(cap_1280 >= 6 && cap_1280 <= 8);
    }

    // 3. Classic_Sent_Yaw_Choice: legacy mode stays exact; adaptive mode avoids frontal cone and tucks cover.
    assert(Classic_Sent_Yaw_Choice(0, 0, false, -135.f, false, true, -1.f, 0u) == 135.f);
    assert(Classic_Sent_Yaw_Choice(0, 1, true, -135.f, true, true, -1.f, 0u) == 115.f);
    assert(Classic_Sent_Yaw_Choice(0, 1, false, -135.f, true, true, -1.f, 0u) == -90.f);
    assert(Classic_Sent_Yaw_Choice(0, -1, true, -135.f, true, true, -1.f, 0u) == -115.f);
    assert(Classic_Sent_Yaw_Choice(0, -1, false, -135.f, true, true, -1.f, 0u) == 90.f);

    for (unsigned int g = 0; g < 16; ++g)
    {
        for (unsigned int r = 0; r < 16; ++r)
        {
            const float intact_off = Classic_Sent_Yaw_Choice(g, 0, false, -135.f, true, true, -1.f, r);
            const float broken_off = Classic_Sent_Yaw_Choice(g, 0, false, -135.f, true, false, 1.f, r);
            assert(intact_off <= -120.f && intact_off >= -155.f);
            assert(broken_off >= 120.f && broken_off <= 155.f);
        }
    }

    // 4. Short 4-tick moving packet groups at 100-tick achieve full Pose_Break FeetYaw reversal across consecutive groups.
    {
        AA_Animation_State state{};
        AA_Animation_Input in{};
        in.X = 250.f; in.Dt = Dt;
        const float sent_yaw = -135.f;

        // Group A (side -1): 3 choked + 1 sent
        const float chokes_minus[3] = { -75.f, -150.f, -200.f };
        for (int t = 0; t < 4; ++t)
        {
            in.Time += Dt;
            in.Eye = t < 3 ? AA_Wrap(sent_yaw + chokes_minus[t]) : sent_yaw;
            AA_Animation_Step(state, in);
        }
        const float body_a = AA_Wrap(in.Eye - state.Feet);
        assert(body_a >= 50.f);

        // Group B (side +1): 3 choked + 1 sent reverses FeetYaw & BodyYaw polarity
        const float chokes_plus[3] = { 75.f, 150.f, 200.f };
        for (int t = 0; t < 4; ++t)
        {
            in.Time += Dt;
            in.Eye = t < 3 ? AA_Wrap(sent_yaw + chokes_plus[t]) : sent_yaw;
            AA_Animation_Step(state, in);
        }
        const float body_b = AA_Wrap(in.Eye - state.Feet);
        assert(body_b <= -50.f);
        assert(std::fabs(AA_Wrap(body_b - body_a)) >= 120.f);
    }

    return 0;
}
