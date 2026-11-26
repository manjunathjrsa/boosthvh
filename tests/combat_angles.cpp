#include "../src/aim/Combat_Angles.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    Anti_Aim_Group_Base group = {};
    float yaw = 170.f, offset = 180.f;
    group.Apply(10, 0, false, yaw, offset);
    yaw = -170.f;
    offset = 90.f;
    group.Apply(11, 1, false, yaw, offset);
    assert(yaw == 170.f && offset == 180.f);
    yaw = 20.f;
    group.Apply(12, 2, true, yaw, offset);
    assert(yaw == 170.f && offset == 180.f);
    yaw = -170.f;
    group.Apply(13, 0, false, yaw, offset);
    assert(yaw == -170.f);
    yaw = 45.f;
    group.Apply(18, 3, false, yaw, offset);
    assert(yaw == 45.f); // Interrupted command stream starts a fresh reference.
    assert(Pitch_Feedback_Matches(-90.f, -90.f));
    assert(!Pitch_Feedback_Matches(-90.f, 90.f));
    assert(!Combat_Angle_Finite(std::nanf("")));
    assert(!Pitch_Feedback_Matches(std::nanf(""), 90.f));
    assert(Pitch_Key_Matches(179.91f, 179.74f));
    assert(Pitch_Key_Matches(359.9f, 0.1f));
    assert(!Pitch_Key_Matches(179.91f, 179.40f));
    assert(!Pitch_Key_Matches(std::nanf(""), 179.91f));
    std::puts("Combat angle regressions passed");
}
