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

    // r9 Pitch_Slot_Replace: wd40's 179.91 learned -90 (arm 1) in slot 0; then freeze time sends real pitches.
    {
        int seen[4] = { 1, 0, 0, 0 }, arm[4] = { 1, 0, 0, 0 };
        float heads[4] = {}, bodies[4] = {};
        int clock = 1;
        for (int value = 0; value < 12; ++value)
        {
            int slot = Pitch_Slot_Replace(seen, arm, heads, bodies, 4, true);
            assert(slot != 0); // the learned slot is never the one replaced
            seen[slot] = ++clock; arm[slot] = 0; heads[slot] = bodies[slot] = 0.f;
        }
        assert(arm[0] == 1);
        // The old rule (keep false) replaces it by the fourth new value.
        int old_seen[4] = { 1, 0, 0, 0 }, old_arm[4] = { 1, 0, 0, 0 };
        float old_heads[4] = {}, old_bodies[4] = {};
        clock = 1;
        bool replaced = false;
        for (int value = 0; value < 4; ++value)
        {
            int slot = Pitch_Slot_Replace(old_seen, old_arm, old_heads, old_bodies, 4, false);
            replaced |= slot == 0;
            old_seen[slot] = ++clock; old_arm[slot] = 0;
        }
        assert(replaced);
        // Hits still on the first arm outrank an empty slot; a learned arm outranks both.
        int s2[4] = { 5, 6, 7, 8 }, a2[4] = { 0, 2, 0, 1 };
        float h2[4] = { 0.f, 0.f, 1.f, 0.f }, b2[4] = { 0.f, 0.f, 2.f, 0.f };
        assert(Pitch_Slot_Replace(s2, a2, h2, b2, 4, true) == 0);
        h2[0] = 1.f;
        assert(Pitch_Slot_Replace(s2, a2, h2, b2, 4, true) == 0); // oldest of the two with hits on arm 0
        s2[0] = 9;
        assert(Pitch_Slot_Replace(s2, a2, h2, b2, 4, true) == 2);
        a2[0] = a2[2] = 1;
        assert(Pitch_Slot_Replace(s2, a2, h2, b2, 4, true) == 1); // all learned: least recently seen
    }
    // r10 Compress_Angle_Signed: -180.0055 stays negative (server clamps it to -90), 11-bit network value about 179.91
    {
        const float sent = Compress_Angle_Signed(-180.0055f);
        assert(sent < -180.f && sent > -180.012f);
        const float wrapped = sent + 360.f;
        const int network_bucket = (int)(wrapped / 360.f * 2048.f);
        assert(network_bucket == 1023); // decoded as 179.91, the value wd40 and Kaise send
        const float step = 360.f / 65536.f;
        assert(std::fabs(Compress_Angle_Signed(91.f) - 91.f) < step);
        assert(Compress_Angle_Signed(91.f) == ((int)(91.f / 360.f * 65536) & 65535) * step);
        assert(Compress_Angle_Signed(-0.001f) == 0.f);
        assert(Compress_Angle_Signed(-90.f) < 0.f && std::fabs(Compress_Angle_Signed(-90.f) + 90.f) < step);
        // r11 Classic_Fake_Down_Pitch: +179.9945 stays under 180 (server clamps to +90) and lands in the same network bucket
        const float down = Compress_Angle_Signed(179.9945f);
        assert(down > 179.99f && down < 180.f);
        assert(std::fabs(down - wrapped) < step);
        assert((int)(down / 360.f * 2048.f) == 1023);
        // r12: 88.99 pitch key matching (for Extra / RNB style -271/+89 senders)
        assert(Pitch_Key_Matches(88.99f, 89.0f));
        assert(Pitch_Key_Matches(88.99f, 88.81f));
    }
    // Phase 2 Resolver helpers: anti-jitter & wall-edge freestanding prior
    {
        int Streak = 0;
        float Avg = 0.f;
        Resolver_Update_Jitter(1, 90.f, Streak, Avg);
        Resolver_Update_Jitter(1, -90.f, Streak, Avg);
        assert(Streak == 2 && Avg > 80.f);
        assert(Resolver_Jitter_Prior(0.f, 1, Streak, Avg, 0.f) > Resolver_Jitter_Prior(40.f, 1, Streak, Avg, 0.f));
        assert(Resolver_Jitter_Prior(40.f, 1, Streak, Avg, 0.f) > Resolver_Jitter_Prior(135.f, 1, Streak, Avg, 0.f));
        assert(Resolver_Jitter_Prior(0.f, 1, Streak, Avg, 3.f) == 0.f);

        assert(Resolver_Wall_Edge_Side(0.45f, 1.0f) == 1);
        assert(Resolver_Wall_Edge_Side(1.0f, 0.50f) == -1);
        assert(Resolver_Wall_Edge_Side(0.99f, 1.0f) == 0);
        const float Enemy_Center[3] = { 0.f, 0.f, 0.f };
        const float Left_Dir[2] = { 1.f, 0.f };
        const float Cand_Left[3] = { 10.f, 0.f, 64.f };
        const float Cand_Right[3] = { -10.f, 0.f, 64.f };
        assert(Resolver_Freestand_Cold_Prior(Cand_Left, Enemy_Center, Left_Dir, 1, 0.f) > 0.f);
        assert(Resolver_Freestand_Cold_Prior(Cand_Right, Enemy_Center, Left_Dir, 1, 0.f) == 0.f);
    }
    // Phase 2 Fake-Pitch families: keep real pitches (<= 90.5) strict while bucketing jittered fake pitches
    {
        assert(Pitch_Fake_Family(89.f) == 0 && Pitch_Fake_Family(271.f) == 0);
        assert(!Pitch_Family_Matches(88.99f, 89.60f));
        assert(Pitch_Fake_Family(91.f) == 1 && Pitch_Fake_Family(175.f) == 1);
        assert(Pitch_Family_Matches(91.f, 175.f));
        assert(Pitch_Fake_Family(179.91f) == 2 && Pitch_Fake_Family(180.09f) == 2);
        assert(Pitch_Family_Matches(179.91f, 180.09f));
        assert(!Pitch_Family_Matches(179.91f, 181.14f));
        assert(Pitch_Fake_Family(181.14f) == 3 && Pitch_Fake_Family(189.76f) == 3);
        assert(Pitch_Family_Matches(181.14f, 189.76f));
        assert(!Pitch_Family_Matches(std::nanf(""), 181.14f));
    }
    // Phase 4 / Audit: Anti_Aim_Roll_Value finite check and bounds under /fp:fast
    {
        unsigned int inf_bits = 0x7f800000u;
        float inf_value = 0.f;
        std::memcpy(&inf_value, &inf_bits, sizeof(inf_value));
        assert(Anti_Aim_Roll_Value(std::nanf("")) == 0.f);
        assert(Anti_Aim_Roll_Value(inf_value) == 0.f);
        assert(Anti_Aim_Roll_Value(60.f) == 45.f);
        assert(Anti_Aim_Roll_Value(-60.f) == -45.f);
        assert(Anti_Aim_Roll_Value(25.f) == 25.f);
    }
    std::puts("Combat angle regressions passed");
}
