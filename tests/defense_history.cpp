#include "../src/anti_aim/Defense_History.hpp"
#include <cstdio>
#include <cstdlib>
void Check(bool ok, const char* message)
{
    if (!ok) { std::printf("FAIL: %s\n", message); std::exit(1); }
}
int main()
{
    Defense_History history;
    Defense_Context out;
    Check(!history.Find(1.f, out), "no evidence before recording");
    for (int i = 0; i < 200; ++i)
        history.Record(i * .01f, i < 100 ? 1200.f : 600.f, i % 2, (i / 10) % 2);
    Check(history.Find(.905f, out) && out.Speed == 1200.f && out.Fast_Arm == 1,
        "delayed hit belongs to earlier fast context and arm");
    Check(history.Find(1.505f, out) && out.Speed == 600.f && out.Slow_Arm == 0,
        "later hit belongs to medium context");
    Check(!history.Find(-1.f, out), "no future evidence used for past");
    Check(!history.Find(3.f, out), "stale history rejected");
    for (int i = 200; i < 600; ++i) history.Record(i * .01f, 1000.f, 0, 1);
    Check(!history.Find(.9f, out), "overwritten evidence rejected");
    Check(history.Find(5.905f, out) && out.Fast_Arm == 1, "ring wrap");
    history.Record(.1f, 250.f, 1, 0);
    Check(!history.Find(5.9f, out), "clock rewind clears old epoch");
    history.Reset();
    Check(!history.Find(.1f, out), "spawn reset");
    history.Record(1.f, 250.f, 0, 0);
    volatile unsigned int nan_bits = 0x7fc00001u;
    unsigned int bits = nan_bits;
    float invalid;
    std::memcpy(&invalid, &bits, sizeof(invalid));
    Check(!history.Find(5.f, out, invalid), "invalid age cannot approve stale history");
    int visits = 0;
    history.Visit(invalid, 1.1f, [&](const Defense_Context&, float) { ++visits; });
    Check(visits == 0, "invalid window cannot fabricate coverage");
    history.Record(invalid, 250.f, 0, 0);
    Check(history.Count == 0, "invalid timestamp clears ambiguous history");
    history.Record(2.f, 250.f, 0, 0);
    Check(history.Find(2.f, out), "valid history resumes after invalid time");
    std::puts("Defense history regressions passed");
}
