#include "../src/aim/Resolver_Animstate.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

int main()
{
    const float Angles[8] = { 0.f, 90.f, -90.f, 45.f, -45.f, 135.f, -135.f, 180.f };
    float Prior[8]{};

    // 1. Unchoked turn: eye jumps from 0 to +90 with 0 choked ticks -> Feet move ~7.2 deg, body yaw ~+82.8 -> +90 favored, -90 penalized
    {
        Resolver_Anim_Tracker Tracker;
        Resolver_Anim_Simulate_Packet(Tracker, 0.f, 89.f, 0.f, 0.f, 0, 1.00f, 0.01f, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        Resolver_Anim_Simulate_Packet(Tracker, 90.f, 89.f, 0.f, 0.f, 0, 1.01f, 0.01f, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        assert(Prior[1] > 0.f);  // +90
        assert(Prior[2] < 0.f);  // -90 unreachable on unchoked +90 jump
        assert(Prior[7] < 0.f);  // 180 unreachable on unchoked tick
    }

    // 2. Low choke (1 choked tick) from settled 0-deg pose: small angles reachable, 180/-135/135 impossible to hold away from sent eye
    {
        Resolver_Anim_Tracker Tracker;
        Resolver_Anim_Simulate_Packet(Tracker, 0.f, 89.f, 0.f, 0.f, 0, 2.00f, 0.01f, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        Resolver_Anim_Simulate_Packet(Tracker, 0.f, 89.f, 0.f, 0.f, 1, 2.02f, 0.01f, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        assert(Prior[0] > 0.f);  // 0 reachable
        assert(Prior[1] < 0.f);  // +90 unreachable in 1 tick starting from 0
        assert(Prior[5] < 0.f);  // +135 unreachable
        assert(Prior[7] < 0.f);  // 180 unreachable
    }

    // 3. Leg_Mode == 2 moving perpendicular (+250 Y velocity, eye 0): Goal locks onto movement heading (~+90)
    {
        Resolver_Anim_Tracker Tracker;
        Resolver_Anim_Simulate_Packet(Tracker, 0.f, 89.f, 0.f, 250.f, 0, 3.00f, 0.01f, 90.f, 2, 720.f, 3.f, Angles, 8, Prior);
        for (int k = 1; k <= 5; ++k)
            Resolver_Anim_Simulate_Packet(Tracker, 0.f, 89.f, 0.f, 250.f, 4, 3.00f + k * 0.05f, 0.01f, 90.f, 2, 720.f, 3.f, Angles, 8, Prior);
        // After converging toward +90 Goal, Eye(0) - Feet(+90) == -90
        assert(Prior[2] > 0.f);  // -90 reachable
        assert(Prior[7] < 0.f);  // 180 unreachable under velocity-locked Leg_Mode 2
    }

    // 4. Hit anchor & fade decay
    {
        Resolver_Anim_Tracker Tracker;
        Resolver_Anim_Simulate_Packet(Tracker, 0.f, 89.f, 0.f, 0.f, 0, 4.00f, 0.01f, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        Resolver_Anim_Anchor(Tracker, 0.f, -90.f);
        assert(std::fabs(AA_Wrap(Tracker.State.Feet - 90.f)) < 0.1f);
        assert(Resolver_Anim_Fade_Prior(0.08f, 0.f) == 0.08f);
        assert(Resolver_Anim_Fade_Prior(0.08f, 2.f) == 0.04f);
        assert(Resolver_Anim_Fade_Prior(0.08f, 4.f) == 0.f);
    }

    // 5. Non-finite safety under /fp:fast
    {
        Resolver_Anim_Tracker Tracker;
        Resolver_Anim_Simulate_Packet(Tracker, std::nanf(""), 89.f, 0.f, 0.f, 2, 5.0f, 0.01f, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        for (float Value : Prior) assert(Value == 0.f);
    }

    std::puts("Resolver animstate tests passed");
    return 0;
}
