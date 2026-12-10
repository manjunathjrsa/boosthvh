#include "../src/diagnostics/Opponent_Capture_State.hpp"
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main()
{
    CHECK(Opponent_Name_Matches("[hvh] MAXpro", "Maxpro"));
    CHECK(!Opponent_Name_Matches("player", "Maxpro"));
    CHECK(!Opponent_Name_Matches("Maxpro", ""));
    CHECK(Opponent_Name_Matches("[hvh] KAISE", "Maxpro, Kaise"));
    CHECK(Opponent_Name_Matches("MAXPRO", "Maxpro, Kaise"));
    CHECK(!Opponent_Name_Matches("unrelated", ", ,Maxpro,Kaise,"));
    Opponent_Capture_State capture; capture.Configure(1, "Maxpro");
    auto& slot = capture.Slots[3]; const auto generation = slot.Generation;
    CHECK(slot.Match("Maxpro", capture.Focus));
    CHECK(slot.Match("renamed player", capture.Focus));
    CHECK(!std::strcmp(slot.Name, "renamed player"));
    slot.Reset(); CHECK(slot.Generation == generation + 1 && !slot.Bound);
    CHECK(!slot.Match("unrelated new player", capture.Focus));
    CHECK(slot.Match("Maxpro", capture.Focus));
    Opponent_Capture_Sample sample; sample.Pitch = 180.09f; sample.Yaw = 359.8f;
    CHECK(slot.Observe(sample)); CHECK(!slot.Observe(sample));
    sample.Pitch = 89.f; CHECK(slot.Observe(sample)); // changed angles at identical sim time must survive
    sample.Origin[0] = 1.f; CHECK(slot.Observe(sample)); // same-time movement must survive too
    for (int i = 0; i < 192; ++i) CHECK(capture.Allow(1.f));
    CHECK(!capture.Allow(1.f));
    for (int i = 192; i < 256; ++i) CHECK(capture.Allow(1.f, true));
    CHECK(!capture.Allow(1.f, true)); CHECK(capture.Dropped == 2);
    CHECK(capture.Allow(2.f)); CHECK(capture.Allow(.5f)); // rewind resets the rate window
    capture.Configure(2, "Maxpro"); CHECK(!capture.Slots[3].Bound);
    capture.Slots[3].Match("Maxpro", capture.Focus);
    capture.Configure(2, "Other"); CHECK(!capture.Slots[3].Bound);
    CHECK(!capture.Slots[3].Match("Maxpro", capture.Focus));
    char json[65]{}; Opponent_JSON_Name("Max\"pro\\\n", json);
    CHECK(!std::strcmp(json, "Max\\\"pro\\\\?"));
    std::puts("PASS: focus matching, rename tracking, connection/session isolation, dedup and event-reserved rate limit.");
    return 0;
}
