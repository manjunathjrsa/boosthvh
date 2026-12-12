#include "qa_aa_stack_fixture.hpp"

int main()
{
    Map_Game_Memory();
    Fakelag_Config config; config.Maximum = 21; config.Network_Valid = true;
    Apply(config);
    Interface_Classic_Full_Choke.Integer = 2;
    Interface_V7_Network_Auto.Integer = 1;
    V7_Network.Raw_Outgoing = .18f; V7_Network.Raw_Incoming = 0.f; V7_Network.Jitter = 0.f;
    float origin[3]{}, velocity[3]{};
    auto decide = [&](int choked)
    {
        __int8 send = 0, force = 0; Fakelag_Structure result{};
        Fakelag_Decide(Local_Player_Memory, origin, origin, velocity, choked, send, force, &result);
        return std::pair<int, int>{send, result.Planned_Choke};
    };
    // r12.9.35: the high-ping budget is gone from classic. Standing with 4-7 choked took 39.1% head hits per enemy shot
    // against 6.2% with 14-21 (12-09..12-12 logs), so a standing group holds 20/21 at any latency
    const auto high = decide(0);
    QA_CHECK(!high.first && high.second >= 20 && high.second <= 21, "high ping standing classic group %d", high.second);
    QA_CHECK(decide(6).first == 0, "stationary high-ping group keeps choking");
    V7_Network.Raw_Outgoing = .02f;
    QA_CHECK(decide(0).second >= 19, "low-ping full policy preserved");
    V7_Network.Raw_Outgoing = .18f; Interface_Classic_Full_Choke.Integer = 1;
    QA_CHECK(decide(0).second >= 19, "explicit full-choke policy preserved");
    Interface_Classic_Full_Choke.Integer = 2; Fake_Duck_Last = Globals->Real_Time;
    QA_CHECK(decide(0).second >= 19, "active duck packet shape preserved");
    Fake_Duck_Last = 0.f; config.Minimum = 10; Apply(config);
    QA_CHECK(decide(0).second >= 10, "explicit minimum preserved");

    // Run the real delayed-impact path without engine calls. A fire event
    // supplies the frozen eye; only local geometry in its feedback window counts.
    const int enemy = 2;
    Interface_Anti_Bruteforce_Distance.Floating_Point = 30.f;
    V7_Combat_Generation[enemy] = 1;
    const float fire_eye[3] = {0.f, 0.f, 46.f};
    auto queue = [&]()
    {
        Incoming_Impact_Count[enemy] = 1;
        auto& p = Incoming_Impacts[enemy][0]; p.Time = Globals->Real_Time; p.Generation = 1;
        p.Position[0] = 100.f; p.Position[1] = 0.f; p.Position[2] = 46.f;
    };
    Anti_Bruteforce_Eye_History[0] = {Globals->Real_Time - .25f, {50.f, 0.f, 46.f}};
    queue(); Flush_Incoming_Impacts();
    QA_CHECK(!Shots_At_Me[enemy].Pending && Incoming_Impact_Count[enemy] == 1, "impact waits for fire");
    Incoming_Fire[enemy].Note(Globals->Real_Time, Globals->Real_Time - .25f, fire_eye, 1);
    Flush_Incoming_Impacts();
    QA_CHECK(Shots_At_Me[enemy].Pending && Shots_At_Me[enemy].Distance < .01f, "fire-aligned historical near miss recognized");
    QA_CHECK(Incoming_Impact_Count[enemy] == 0, "matched impact consumed once");
    Event_Reset_Incoming_Shot(enemy);
    Anti_Bruteforce_Eye_History[0].Position[1] = 100.f;
    Anti_Bruteforce_Eye_History[1] = {Globals->Real_Time - .01f, {50.f, 0.f, 46.f}};
    queue(); Incoming_Fire[enemy].Note(Globals->Real_Time, Globals->Real_Time - .25f, fire_eye, 1);
    Flush_Incoming_Impacts();
    QA_CHECK(!Shots_At_Me[enemy].Pending, "unrelated recent position must not create a near miss");
    Event_Reset_Incoming_Shot(enemy);
    QA_CHECK(Incoming_Impact_Count[enemy] == 0 && Incoming_Fire[enemy].Next == 0, "slot reset clears chronology");
    QA_EXPECT_NO_CROSSED_CLAMPS();
    QA_FINISH("defense_budget_runtime");
}
