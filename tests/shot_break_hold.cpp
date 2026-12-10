// r12.4 (Shot_Break_Hold): how long the trigger is held so the packet carrying my shot breaks lag compensation
// (src/anti_aim/Shot_Break_Hold.hpp).
#include "../src/anti_aim/Shot_Break_Hold.hpp"
#include <cstdio>
#include <cstdlib>

static void Check(bool Ok, const char* Reason)
{
    if (!Ok) { std::printf("FAIL: %s\n", Reason); std::exit(1); }
}

int main()
{
    const float Interval = 0.01f;
    const float Reference[3] = { 0.f, 0.f, 0.f };
    const float Fast[3] = { 1280.f, 0.f, 0.f };

    // 1280 u/s: 12.8 units per command. The send after a shot fired now is at Origin + 12.8.
    {
        const float At[3] = { 52.f, 0.f, 0.f };
        Check(Shot_Break_Hold_Ticks(Reference, At, Fast, Interval, 4, 21, 5) == 0, "64.8 units at the send: fire now");
    }
    {
        const float At[3] = { 15.f, 0.f, 0.f };
        Check(Shot_Break_Hold_Ticks(Reference, At, Fast, Interval, 1, 21, 5) == 3, "early in a group: hold 3 commands");
    }
    {
        const float At[3] = { 2.f, 0.f, 0.f };
        Check(Shot_Break_Hold_Ticks(Reference, At, Fast, Interval, 0, 21, 5) == 4, "just sent: hold 4 commands");
        Check(Shot_Break_Hold_Ticks(Reference, At, Fast, Interval, 0, 21, 3) == 0, "a break further than the limit: fire now");
        Check(Shot_Break_Hold_Ticks(Reference, At, Fast, Interval, 0, 21, 0) == 0, "0: off");
    }

    // The fakelag's cap would send the group before the break: holding gains nothing
    {
        const float At[3] = { 15.f, 0.f, 0.f };
        Check(Shot_Break_Hold_Ticks(Reference, At, Fast, Interval, 17, 21, 5) == 3, "cap 21 after 17 + 3 + 1: hold");
        Check(Shot_Break_Hold_Ticks(Reference, At, Fast, Interval, 18, 21, 5) == 0, "cap reached first: fire now");
    }

    // Slow (250 u/s): 64 units is far away; only the last commands before the break are held
    {
        const float Slow[3] = { 250.f, 0.f, 0.f };
        const float Early[3] = { 20.f, 0.f, 0.f };
        Check(Shot_Break_Hold_Ticks(Reference, Early, Slow, Interval, 8, 21, 5) == 0, "slow, far from the break: fire now");
        const float Late[3] = { 55.f, 0.f, 0.f };
        Check(Shot_Break_Hold_Ticks(Reference, Late, Slow, Interval, 10, 21, 5) == 3, "slow, close to the break: hold");
    }

    // Standing: never held
    {
        const float Still[3] = { 0.f, 0.f, 0.f };
        const float At[3] = { 1.f, 0.f, 0.f };
        Check(Shot_Break_Hold_Ticks(Reference, At, Still, Interval, 3, 21, 5) == 0, "standing: fire now");
    }

    // Vertical motion counts (the server measures the 3D distance)
    {
        const float Falling[3] = { 0.f, 0.f, -900.f };
        const float At[3] = { 0.f, 0.f, -40.f };
        Check(Shot_Break_Hold_Ticks(Reference, At, Falling, Interval, 4, 21, 5) == 2, "falling: hold 2 commands");
    }

    {
        const float Curve[3] = {1300.f,0.f,0.f}, At[3] = {51.001f,0.f,0.f};
        Check(Shot_Break_Hold_Ticks(Reference,At,Curve,Interval,2,21,5) == 0,"linear projection just clears 64");
        Check(Shot_Break_Hold_Ticks(Reference,At,Curve,Interval,2,21,5,4.f) == 1,"curved next send has not cleared 64 yet");
    }
    std::puts("Shot break hold regressions passed: fire when the send breaks, hold up to the limit, never past the fakelag cap, never standing");
}
