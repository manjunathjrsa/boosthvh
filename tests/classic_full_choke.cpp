// r12.9.33 full choke: classic packet groups held near Maximum_Choked_Commands at every speed, never the same length
// twice in a row, never past 21 (15 new + 7 backup commands per packet).
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/anti_aim/Anti_Aim_Classic.hpp"

int main()
{
    // The 12-11 complaint: groups of 5-6-7. With the maximum at 21 every group is 19-21 and no two in a row match
    unsigned int seed = 7u;
    auto random = [&]() { seed = seed * 1664525u + 1013904223u; return seed; };
    int last = -1, counts[22]{};
    for (int group = 0; group < 20000; ++group)
    {
        const int target = Classic_Full_Choke_Target(2, 21, last, random());
        assert(target >= 19 && target <= 21 && target != last);
        ++counts[target];
        last = target;
    }
    for (int length = 19; length <= 21; ++length) assert(counts[length] > 5000); // all three used

    // The limits: never above 21 or the maximum, never under the minimum, a lone length allowed to repeat
    assert(Classic_Full_Choke_Target(2, 40, -1, 0u) <= 21);
    assert(Classic_Full_Choke_Target(20, 21, 20, 0u) == 21 && Classic_Full_Choke_Target(20, 21, 21, 1u) == 20);
    assert(Classic_Full_Choke_Target(14, 14, 14, 3u) == 14);
    assert(Classic_Full_Choke_Target(0, 0, 0, 3u) == 0);
    for (unsigned int r = 0; r < 64; ++r)
    {
        const int target = Classic_Full_Choke_Target(2, 20, 19, r); // Hide_Shot keeps one command of headroom
        assert(target >= 18 && target <= 20 && target != 19);
    }

    // The decision: choke until the group holds its length, send on the command after, predict that send one ahead;
    // the networked origin moves only on the send, however far the group travelled (no 64-unit send)
    float networked[3] = {0.f, 0.f, 0.f};
    for (int choked = 0; choked <= 21; ++choked)
    {
        const float origin[3] = {choked * 15.f, 0.f, 0.f}; // 1000 u/s at 66 tick: 64 units after 5 commands
        const auto result = Classic_Full_Choke_Decide(choked, 20, origin, networked);
        assert(result.Send == (choked >= 20));
        assert(result.Predicted_Send == (choked == 19));
        assert(networked[0] == (choked >= 20 ? origin[0] : 0.f));
        if (result.Send) break;
    }

    // r12.9.34 mode 2: a group whose break fits with 3 commands to spare ends at the break, any other is held long
    const float tick66 = 1.f / 66.f, tick100 = .01f;
    assert(Classic_Adaptive_Fast_Group(1280.f, tick66, 0.f, 21));  // tiktok's bhop speed: 4 commands break
    assert(Classic_Adaptive_Fast_Group(800.f, tick100, 4.f, 21));  // 9 commands break
    assert(Classic_Adaptive_Fast_Group(1280.f, tick66, 0.f, 6));   // natural 3 + 3 fits a maximum of 6
    assert(!Classic_Adaptive_Fast_Group(1280.f, tick66, 0.f, 5));
    assert(!Classic_Adaptive_Fast_Group(0.f, tick66, 0.f, 21));    // standing: held long
    assert(!Classic_Adaptive_Fast_Group(200.f, tick66, 0.f, 21));  // 22 commands to break: out of reach
    assert(!Classic_Adaptive_Fast_Group(300.f, tick100, 0.f, 21)); // 100 tick, 300 u/s: 22 commands
    assert(!Classic_Adaptive_Fast_Group(1280.f, 0.f, 0.f, 21));    // no clock
    assert(!Classic_Adaptive_Fast_Group(NAN, tick66, 0.f, 21));
    assert(!Classic_Adaptive_Fast_Group(1280.f, tick66, NAN, 21));
    // Monotonic in speed: once fast, faster stays fast
    bool was_fast = false;
    for (float speed = 0.f; speed <= 3500.f; speed += 5.f)
    {
        const bool fast = Classic_Adaptive_Fast_Group(speed, tick66, 2.f, 21);
        assert(!was_fast || fast);
        was_fast = fast;
    }
    assert(was_fast);
    std::puts("Classic full choke: 19-21 command groups at maximum 21, no repeats, no 64-unit send, sends on time; mode 2 splits fast/slow groups");
    return 0;
}
