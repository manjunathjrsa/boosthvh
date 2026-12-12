// r12.9.35: the one classic packet policy (Anti_Aim_Classic.hpp Classic_Packet_Start). Slow groups hold 20/21 at any
// latency, fast groups end at the 64-unit break, near the speed line the group kind does not flip every packet.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/anti_aim/Anti_Aim_Classic.hpp"

namespace
{
// Simulates a group in a straight line at a constant speed: the choked count when it sends
int Run_Group(const Classic_Packet_Group& group, float speed, float interval, float margin, int minimum, int maximum)
{
    float networked[3] = {0.f, 0.f, 0.f}, previous[3] = {0.f, 0.f, 0.f};
    const int limit = group.Fast ? maximum : std::clamp(group.Target, minimum, maximum);
    for (int choked = 0; choked <= 21; ++choked)
    {
        const float origin[3] = {(choked + 1) * speed * interval, 0.f, 0.f};
        const auto result = Classic_Choke_Decide(choked, minimum, limit, previous, origin, networked, nullptr, margin,
            group.Fast ? group.Avoid_Length : -1);
        if (result.Send) return choked;
        for (int axis = 0; axis < 3; ++axis) previous[axis] = origin[axis];
    }
    assert(false);
    return -1;
}
}

int main()
{
    const float tick = .01f, margin = 3.f;

    // Standing, walking and slow air: 20/21, alternating, never under 20, whatever the latency (no input for it)
    for (float speed : {0.f, 1.f, 120.f, 250.f, 300.f})
    {
        Classic_Packet_State state;
        int last = -1;
        for (int group = 0; group < 200; ++group)
        {
            const auto plan = Classic_Packet_Start(state, speed, tick, margin, 21, 2);
            assert(!plan.Fast && plan.Target >= 20 && plan.Target <= 21);
            const int length = Run_Group(plan, speed, tick, margin, 2, 21);
            assert(length >= 20 && length <= 21 && length != last); // 300 u/s * 21 ticks = 63 units: no break
            state.Note_Send(length);
            last = length;
        }
        assert(state.Flips == 0);
    }

    // tiktok's bhop speed: the send is the first command past 64 + margin, at most one more, never a repeated length
    {
        Classic_Packet_State state;
        const float speed = 1280.f;
        const int natural = Classic_Natural_Choked(speed, tick, margin, 0); // ceil(67 / 12.8) - 1 = 5
        assert(natural == 5);
        int last = -1;
        for (int group = 0; group < 10000; ++group)
        {
            const auto plan = Classic_Packet_Start(state, speed, tick, margin, 21, 2);
            assert(plan.Fast);
            const int length = Run_Group(plan, speed, tick, margin, 2, 21);
            assert(length >= natural && length <= natural + 1 && length != last);
            assert(Classic_Packet_Fast_Planned(speed, tick, margin, plan.Avoid_Length, 2, 21) == length);
            state.Note_Send(length);
            last = length;
        }
        assert(state.Flips == 1); // slow -> fast once
    }

    // A slow group that speeds up mid-group sends once it is itself past the break (no 21-command frozen fast air)
    {
        Classic_Packet_State state;
        const auto plan = Classic_Packet_Start(state, 0.f, tick, margin, 21, 2);
        assert(!plan.Fast);
        float networked[3] = {}, previous[3] = {};
        int sent = -1;
        for (int choked = 0; choked <= 21 && sent < 0; ++choked)
        {
            const float origin[3] = {(choked + 1) * 9.f, 0.f, 0.f}; // 900 u/s
            if (Classic_Choke_Decide(choked, 2, plan.Target, previous, origin, networked, nullptr, margin, -1).Send) sent = choked;
            for (int axis = 0; axis < 3; ++axis) previous[axis] = origin[axis];
        }
        assert(sent == 7); // 8 commands * 9 = 72 > 67
    }

    // Hysteresis: speeds that wander across the line keep the group kind instead of flipping every packet
    {
        // natural + 3 <= 21 enters fast (natural <= 18), natural + 1 > 21 leaves it (natural >= 21)
        Classic_Packet_State state;
        unsigned seed = 1u;
        for (int group = 0; group < 2000; ++group)
        {
            seed = seed * 1664525u + 1013904223u;
            const float speed = 330.f + (seed >> 8) / 16777216.f * 40.f; // 330-370 u/s: natural 17-20
            Classic_Packet_Start(state, speed, tick, margin, 21, 2);
        }
        assert(state.Flips <= 1);
        Classic_Packet_State fast_state;
        assert(Classic_Packet_Start(fast_state, 600.f, tick, margin, 21, 2).Fast);
        assert(Classic_Packet_Start(fast_state, 340.f, tick, margin, 21, 2).Fast);   // natural 19: stays fast
        assert(!Classic_Packet_Start(fast_state, 300.f, tick, margin, 21, 2).Fast);  // natural 22: back to slow
        assert(!Classic_Packet_Start(fast_state, 340.f, tick, margin, 21, 2).Fast);  // natural 19: stays slow
        assert(fast_state.Flips == 2);
    }

    // Limits: never past 21, the Hide_Shot maximum of 20 alternates 19/20, bad clocks and NaN are slow groups
    {
        Classic_Packet_State state;
        assert(Classic_Packet_Start(state, 0.f, tick, margin, 40, 2).Target == 21);
        Classic_Packet_State hide;
        hide.Note_Send(20);
        assert(Classic_Packet_Start(hide, 0.f, tick, margin, 20, 2).Target == 19);
        Classic_Packet_State bad;
        assert(!Classic_Packet_Start(bad, 1280.f, 0.f, margin, 21, 2).Fast);
        assert(!Classic_Packet_Start(bad, 1280.f, .5f, margin, 21, 2).Fast);
        assert(!Classic_Packet_Start(bad, NAN, tick, margin, 21, 2).Fast);
        assert(!Classic_Packet_Start(bad, 1280.f, tick, NAN, 21, 2).Fast);
        assert(Classic_Packet_Start(bad, NAN, tick, margin, 21, 2).Target == 21);
        Classic_Packet_State tight;
        tight.Note_Send(2);
        assert(Classic_Packet_Start(tight, 0.f, tick, margin, 2, 2).Target == 2); // minimum = maximum: may repeat
    }
    std::puts("Classic packet plan: slow 20/21 at any latency, fast at the 64-unit break, no repeats, hysteresis, bounded");
    return 0;
}
