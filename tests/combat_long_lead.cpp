// r12.9.29: Combat_Long_Lead_Hold. A forecast over 1.75 of his cycles waits at most one cycle (0.12 s at most), a short
// one never waits, and an exhausted hold never blocks the shot.
#include "../src/aim/Combat_Delivery.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>

static void Check(bool value, const char* message)
{
    if (!value) { std::printf("FAIL: %s\n", message); std::exit(1); }
}

int main()
{
    const float tick = 1.f / 66.f, cycle = 7.f * tick; // 7-tick choke, 106 ms
    Check(Combat_Long_Lead_Limit(cycle) > 0.18f && Combat_Long_Lead_Limit(cycle) < 0.19f, "7-tick limit sits between one and two cycles");
    Check(Combat_Long_Lead_Limit(4.f * tick) == .12f, "short cycle: floor");
    Check(Combat_Long_Lead_Limit(1.f) == .35f, "long cycle: ceiling");
    Check(Combat_Long_Lead_Limit(std::numeric_limits<float>::quiet_NaN()) == .12f, "unreadable cycle: floor");

    // One-cycle forecasts never wait
    Combat_Wait_Budget wait;
    for (float now = 0.f; now < 1.f; now += tick)
        Check(!Combat_Long_Lead_Hold(wait, .15f, cycle, now), "a one-cycle lead fires");

    // A two-cycle lead holds for one cycle, then fires
    wait.Reset();
    int held = 0;
    float now = 5.f;
    for (; now < 6.f; now += tick)
    {
        if (!Combat_Long_Lead_Hold(wait, .22f, cycle, now)) break;
        ++held;
    }
    Check(held >= 5 && held <= 8, "two-cycle lead holds about one cycle");
    Check(!Combat_Long_Lead_Hold(wait, .22f, cycle, now + tick), "the spent hold never blocks the shot");

    // The lead falling inside the hold fires at once
    wait.Reset();
    Check(Combat_Long_Lead_Hold(wait, .22f, cycle, 10.f), "holding");
    Check(!Combat_Long_Lead_Hold(wait, .12f, cycle, 10.f + tick), "the next packet shortened it: fire");

    // A later episode (gap over 0.15 s) gets its own budget
    wait.Reset();
    Combat_Long_Lead_Hold(wait, .22f, cycle, 20.f);
    for (float t = 20.f + tick; t < 20.5f; t += tick) Combat_Long_Lead_Hold(wait, .22f, cycle, t);
    Check(Combat_Long_Lead_Hold(wait, .22f, cycle, 21.f), "new episode, new budget");

    // Unreadable values never hold
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    wait.Reset();
    Check(!Combat_Long_Lead_Hold(wait, nan, cycle, 1.f), "NaN lead");
    Check(!Combat_Long_Lead_Hold(wait, inf, cycle, 1.f), "infinite lead");
    Check(!Combat_Long_Lead_Hold(wait, .3f, cycle, nan), "NaN clock");
    Check(Combat_Long_Lead_Hold(wait, .3f, nan, 2.f), "unreadable cycle falls back to the 0.12 s limit");

    std::printf("combat_long_lead passed\n");
    return 0;
}
