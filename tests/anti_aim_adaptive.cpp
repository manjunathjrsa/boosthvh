// Adaptive yaw-family learner (Anti_Aim_Adaptive.hpp), v7.6.1-r2: the pooled prior leaves out the opponent's own
// rows and counts for at most four shots, so his own feedback acts from the first shots (the old code used the pool
// alone until he had eight).
#include "../src/anti_aim/Anti_Aim_Adaptive.hpp"
#include "../src/aim/Combat_Angles.hpp"
#include <cstdio>
#include <cstdlib>

void Check(bool ok, const char* reason)
{
    if (!ok) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

bool Near(float value, float expected)
{
    return std::fabs(value - expected) < 1e-5f;
}

// The selected arm for every non-exploring random value with this rotation start
bool Never_Selects(const Anti_Aim_Adaptive& learner, int enemy, int condition, int arm)
{
    for (unsigned int random = 0; random < 64; ++random)
        if ((random & 3u) != 0u && learner.Select(enemy, condition, random) == arm) return false;
    return true;
}

int main()
{
    static Anti_Aim_Adaptive learner;
    float effective = -1.f;

    Check(Near(learner.Risk(5, 0, 1, &effective), .25f) && effective == 0.f, "empty arm: Beta(1,3) prior");

    // His own shots are not counted twice (once personal, once through the pool)
    learner.Observe(5, 0, 1, 4.f, 4.f);
    Check(Near(learner.Risk(5, 0, 1, &effective), 5.f / 8.f) && effective == 4.f, "own rows excluded from the pooled prior");

    // Another opponent inherits the pool's view of that arm
    Check(Near(learner.Risk(7, 0, 1, &effective), 3.5f / 8.f) && effective == 4.f, "other opponents' evidence is a prior");
    Check(learner.Risk(7, 0, 1) > learner.Risk(7, 0, 0), "a pooled risky arm ranks above an unknown one");

    // The prior counts for at most four shots: eight clean personal shots outweigh forty pooled head hits
    learner.Observe(9, 0, 2, 40.f, 40.f);
    Check(Near(learner.Risk(7, 0, 2, &effective), (4.f * 41.f / 44.f + 1.f) / 8.f) && effective == 4.f, "prior weight bounded at four");
    learner.Observe(7, 0, 2, 8.f, 0.f);
    Check(learner.Risk(7, 0, 2, &effective) < .35f && effective == 12.f, "personal evidence dominates after a few shots");

    // Two personal head hits already steer him away from an arm the pool thinks is safe (old gate: pool until 8)
    learner.Observe(30, 2, 0, 20.f, 0.f);
    learner.Observe(31, 2, 0, 2.f, 2.f);
    Check(learner.Risk(31, 2, 0) > learner.Risk(31, 2, 1), "two head hits on an arm outweigh other players' clean record");
    Check(Never_Selects(learner, 31, 2, 0), "the hit arm is left on exploitation draws");
    Check(learner.Select(31, 2, 0u) == 0, "one draw in four still explores (random & 3 == 0)");

    // A clearly safest arm wins every exploitation draw; exploration covers every arm
    for (int arm = 0; arm < 3; ++arm) learner.Observe(20, 1, arm, 10.f, 5.f);
    learner.Observe(20, 1, 3, 10.f, 0.f);
    for (unsigned int random = 0; random < 64; ++random)
    {
        const int arm = learner.Select(20, 1, random);
        if ((random & 3u) == 0u) Check(arm == static_cast<int>((random >> 2) % 4u), "exploration arm from the random bits");
        else Check(arm == 3, "lowest risk arm selected");
    }

    // Ties keep the rotating first arm; indices are clamped
    Check(learner.Select(99, 9, 1u) == 0 && learner.Select(99, 9, 5u) == 1, "ties keep the rotation start, out-of-range clamped");

    // Pool halving can leave the pool smaller than one opponent's rows: the prior stays finite and non-negative
    learner.Observe(11, 3, 0, 60.f, 0.f);
    learner.Observe(12, 3, 0, 10.f, 10.f);
    const float halved = learner.Risk(11, 3, 0, &effective);
    Check(Combat_Angle_Finite(halved) && halved > 0.f && halved < .05f && effective == 60.f, "halved pool gives no negative prior");

    // Invalid observations are ignored; a reconnect clears only that opponent
    const float before = learner.Risk(5, 0, 1);
    learner.Observe(5, 0, 4, 10.f, 10.f);
    learner.Observe(5, -1, 1, 10.f, 10.f);
    learner.Observe(0, 0, 1, 10.f, 10.f);
    learner.Observe(65, 0, 1, 10.f, 10.f);
    Check(learner.Risk(5, 0, 1) == before, "invalid observations ignored");
    learner.Reset_Enemy(5);
    Check(Near(learner.Risk(5, 0, 1, &effective), (4.f * 5.f / 8.f + 1.f) / 8.f) && effective == 4.f, "reconnect: own rows gone, pooled rows become his prior");

    std::puts("Adaptive yaw learner regressions passed");
}
