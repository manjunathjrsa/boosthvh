#include "../src/anti_aim/Classic_Global_Defense.hpp"
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include "../src/anti_aim/Defense_Controller.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

Defense_Context Pose(float time, float side, int pitch, int movement = 0)
{
    Defense_Context c;
    c.Time = time; c.Configuration = 7; c.Classic = true; c.Classic_Global_Profile = true;
    c.Classic_Side = side; c.Classic_Pitch_Down = pitch; c.Movement = movement;
    return c;
}
int main()
{
    static_assert(sizeof(Classic_Global_Defense_Policy) == 4 * sizeof(Classic_Global_Defense_Policy::Row));
    Classic_Global_Defense_Policy global;
    assert(global.Side(0) == -1.f && global.Down_Probability(0) == .5f);
    assert(global.Down(0, 0) && !global.Down(0, 0xffffffffu));
    Defense_History history;
    history.Record_Context(Pose(10.f, -1.f, 0));
    Classic_Defense_Feedback feedback;
    feedback.Capture(history, 10.01f, 10.2f, 7);
    assert(global.Observe(feedback, true));
    assert(global.Side(0) == 1.f && global.Down_Probability(0) > .5f);
    assert(global.Side(3) == -1.f && global.Down_Probability(3) == .5f);
    // Another shooter's event enters this same row, without a player lookup.
    const auto before = global.Rows[0];
    assert(global.Observe(feedback, false));
    assert(global.Rows[0].Pitch.Shots[0] > before.Pitch.Shots[0]);
    assert(global.Side(0) == 1.f); // Delayed feedback for -1 cannot flip the new +1 preference back.
    assert(global.Observe(feedback, true) && global.Side(0) == 1.f);

    // Legacy whole-window fields stay strict; global rows preserve only eligible duration.
    for (int kind = 0; kind < 5; ++kind)
    {
        history.Reset(); history.Record_Context(Pose(11.f, -1.f, 0));
        auto next = Pose(11.1f, 1.f, 1);
        if (kind == 0) next.Configuration = 8;
        if (kind == 1) next.Firing = true;
        if (kind == 2) next.Classic_Global_Profile = false;
        if (kind == 3) { next.Classic_Global_Profile = false; next.Classic_Pitch_Down = -1; next.Classic_Side = 0.f; }
        if (kind == 4) next.Movement = 3;
        history.Record_Context(next); feedback.Capture(history, 11.02f, 11.2f, 7);
        const auto unchanged = global;
        if (kind == 0)
        {
            assert(!global.Observe(feedback,true));
            assert(!std::memcmp(&global,&unchanged,sizeof(global)));
        }
        else
        {
            assert(global.Observe(feedback,true));
            assert(feedback.Global_Rows[0].Mass > .4f && feedback.Global_Rows[0].Mass < .5f);
            if (kind == 4) assert(global.Rows[3].Pitch.Heads[1] > 0.f);
            else assert(feedback.Global_Rows[3].Mass == 0.f);
        }
    }
    history.Reset(); history.Record_Context(Pose(12.f, -1.f, 0));
    feedback.Capture(history, 12.01f, 12.2f, 7);
    for (int i = 0; i < 10000; ++i) assert(global.Observe(feedback, i % 13 == 0));
    assert(global.Rows[0].Pitch.Shots[0] < 34.f && global.Rows[0].Pitch.Recent_Shots[0] < 7.f);
    assert(global.Down_Probability(0) >= .3f && global.Down_Probability(0) <= .7f);
    volatile unsigned incoming = 0x7fc00000u; const unsigned bits = incoming;
    std::memcpy(&feedback.Global_Rows[0].Pitch[0], &bits, sizeof(bits));
    assert(!global.Observe(feedback, true));
    global.Reset(); assert(global.Down_Probability(0) == .5f && global.Side(0) == -1.f);

    // A movement transition allocates fractional head evidence to both rows.
    // A firing segment contributes no mass and the remainder is not rescaled.
    history.Reset(); history.Record_Context(Pose(20.f,-1.f,0,0));
    auto firing = Pose(20.1f,1.f,1,3); firing.Firing = true;
    history.Record_Context(firing); feedback.Capture(history,20.02f,20.2f,7);
    global.Reset(); assert(global.Observe(feedback,true));
    assert(global.Rows[0].Pitch.Shots[0] > .4f && global.Rows[0].Pitch.Shots[0] < .5f);
    assert(global.Rows[3].Pitch.Shots[0] == 0.f && global.Rows[3].Pitch.Shots[1] == 0.f);
    auto invalid = feedback; invalid.Global_Rows[3].Mass = .8f;
    const auto before_invalid = global;
    assert(!global.Observe(invalid,true) && !std::memcmp(&global,&before_invalid,sizeof(global)));

    global.Reset();
    assert(global.Positive_Probability(0)==.5f);
    int positive = 0;
    for (unsigned draw = 0; draw < 10000; ++draw)
        positive += global.Choose_Side(0,draw*2654435761u)>0.f;
    assert(positive > 4900 && positive < 5100);
    for (float base : {-179.f,-30.f,0.f,80.f,179.f})
        for (int phase = 0; phase < 2; ++phase)
        {
            const float sent_positive = Classic_Global_Yaw(base,phase,true,46.f,136.f,-135.f,1.f);
            const float sent_negative = Classic_Global_Yaw(base,1-phase,true,46.f,136.f,-135.f,-1.f);
            assert(sent_positive==sent_negative && sent_positive==base-135.f);
            const float first = Classic_Global_Yaw(base,phase,false,46.f,136.f,-135.f,1.f);
            const float second = Classic_Global_Yaw(base,phase,false,46.f,136.f,-135.f,-1.f);
            assert(std::fabs(std::remainder(first+second-2.f*sent_positive,360.f))<.0001f);
            assert(first==Classic_Yaw(base,phase,false,46.f,136.f,-135.f,1.f));
        }
    assert(Classic_Global_Yaw(0.f,1,false,46.f,136.f,-135.f,1.f)
        != Classic_Global_Yaw(0.f,1,false,46.f,136.f,-135.f,-1.f));
    // The existing moving-animation model must still distinguish the two
    // choked families even though their final advertised yaw is identical.
    // This is a client-model regression, not an authoritative server pose test.
    for (float seed : {-180.f,-90.f,0.f,90.f,180.f})
        for (int phase = 0; phase < 2; ++phase)
            for (float rate : {612.f,720.f,828.f})
            {
                float positive_feet = seed, negative_feet = seed;
                for (int tick = 0; tick < 6; ++tick)
                {
                    positive_feet = Defense_Turn(positive_feet,Classic_Global_Yaw(0.f,tick^phase,false,46.f,136.f,-135.f,1.f),.01f,rate);
                    negative_feet = Defense_Turn(negative_feet,Classic_Global_Yaw(0.f,tick^phase,false,46.f,136.f,-135.f,-1.f),.01f,rate);
                }
                positive_feet=Defense_Turn(positive_feet,-135.f,.01f,rate);
                negative_feet=Defense_Turn(negative_feet,-135.f,.01f,rate);
                assert(std::fabs(std::remainder(positive_feet-negative_feet,360.f))>90.f);
            }
    global.Reset(); history.Reset(); history.Record_Context(Pose(30.f,1.f,0,3));
    feedback.Capture(history,30.01f,30.2f,7); assert(global.Observe(feedback,true));
    assert(global.Rows[3].Recovery_Groups==3 && global.Positive_Probability(3)<.3f);
    assert(global.Rows[0].Recovery_Groups==0);
    for (int group=0;group<3;++group) global.Choose_Side(3,0);
    assert(global.Rows[3].Recovery_Groups==0 && global.Positive_Probability(3)>=.3f);
    Classic_Global_Packet packet;
    packet.Observe(100, 0, 1, 1); const unsigned serial = packet.Serial;
    assert(packet.Hold_Base(170.f) == 170.f);
    packet.Observe(101, 1, 1, 1); packet.Firing = true;
    packet.Observe(102, 2, 1, 1);
    assert(packet.Serial == serial && packet.Firing && packet.Hold_Base(-165.f) == 170.f);
    packet.Observe(102, 2, 1, 1); assert(packet.Serial == serial); // Reprocessing the same input keeps the draw.
    packet.Observe(103, 0, 1, 1);
    assert(packet.Serial != serial && !packet.Firing && packet.Hold_Base(-165.f) == -165.f);
    const auto next = packet.Serial;
    packet.Observe(104, 1, 2, 1); assert(packet.Serial != next);
    const float sent0 = Classic_Yaw(25.f, Classic_Global_Packet::Phase_Command(200, 0), true, 46.f, 136.f, -135.f);
    const float sent1 = Classic_Yaw(25.f, Classic_Global_Packet::Phase_Command(200, 1), true, 46.f, 136.f, -135.f);
    assert(sent0 == sent1);
    assert(Classic_Yaw(25.f, Classic_Global_Packet::Phase_Command(200, 0), false, 46.f, 136.f, -135.f) == 71.f);
    assert(Classic_Yaw(25.f, Classic_Global_Packet::Phase_Command(200, 1), false, 46.f, 136.f, -135.f) == 161.f);
    std::puts("Global AA passed: fixed shared state, first-packet pitch mixing, historical evidence boundaries, packet latch and private phase");
}
