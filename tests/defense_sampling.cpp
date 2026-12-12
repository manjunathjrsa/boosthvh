#include "../src/anti_aim/Defense_Sampling.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

int main()
{
    Defense_Cover_Risk cover;
    assert(cover.Side() == 0);
    cover.Add(5.f, 45.f); assert(cover.Side() == 1);
    cover.Add(80.f, 10.f); assert(cover.Side() == -1); // second threat exposes the initially safe side
    cover = {}; cover.Add(11.f, 12.f); assert(cover.Side(1) == 0);
    cover = {}; cover.Add(10.f, 12.f); assert(cover.Side() == 0 && cover.Side(1) == 1);
    cover.Known = false; assert(cover.Side(1) == 0);
    cover = {}; cover.Add(-1.f, 100.f); assert(!cover.Known && cover.Side() == 0);
    volatile unsigned bits = 0x7fc00000u; unsigned raw = bits; float nan; std::memcpy(&nan, &raw, 4);
    cover = {}; cover.Add(nan, 100.f); assert(!cover.Known);

    // The near enemy stays occluded; a farther enemy sees the predicted peek.
    int probes = 0;
    auto peek = Defense_Sample_Peek(2, [&](int enemy, int sample, int, bool& visible)
    { ++probes; visible = enemy == 1 && sample == 2; return true; });
    assert(probes == 18 && peek.Send() && !peek.Hold());
    peek = Defense_Sample_Peek(2, [](int enemy, int sample, int, bool& visible)
    { visible = enemy == 1 && sample == 0; return true; });
    assert(peek.Hold() && !peek.Send());
    peek = Defense_Sample_Peek(2, [](int enemy, int sample, int, bool& visible)
    { visible = sample == 2; return enemy == 0; });
    assert(!peek.Known && !peek.Send() && !peek.Hold()); // partial visibility is not evidence of cover
    peek = Defense_Sample_Peek(3, [](int enemy, int sample, int, bool& visible)
    { visible = enemy == 2 && sample < 2; return true; });
    assert(peek.Known && peek.Now && peek.Networked && !peek.Hold());

    const float origin[3] = {0.f, 0.f, 100.f}, velocity[3] = {100.f, 0.f, 0.f};
    float projected[3]{};
    auto clear = [](const float*, const float*, float&) { return true; };
    assert(Defense_Project(origin, velocity, .01f, 3, false, clear, projected));
    assert(std::fabs(projected[0] - 3.f) < .001f && projected[2] == 100.f);
    assert(Defense_Project(origin, velocity, .01f, 3, true, clear, projected));
    assert(std::fabs(projected[2] - 99.64f) < .001f);
    auto wall = [](const float* from, const float* to, float& fraction)
    { if (to[0] > 1.5f) fraction = (1.5f - from[0]) / (to[0] - from[0]); return true; };
    assert(Defense_Project(origin, velocity, .01f, 3, false, wall, projected));
    assert(std::fabs(projected[0] - 1.5f) < .001f); // never extrapolate through the wall
    auto unavailable = [](const float*, const float*, float&) { return false; };
    assert(!Defense_Project(origin, velocity, .01f, 3, false, unavailable, projected));
    assert(!Defense_Project(origin, velocity, nan, 3, false, clear, projected));
    assert(!Defense_Project(origin, velocity, .01f, 20, false, clear, projected));

    Defense_Fire_Timeline fires;
    Defense_Fire_Timeline::Entry matched;
    const float eye[3] = {10.f, 20.f, 46.f};
    assert(!fires.Match(10.f, 1, matched)); // impact first
    fires.Note(10.f, 9.75f, eye, 1);
    assert(fires.Match(10.f, 1, matched) && matched.Eye[2] == 46.f && matched.Feedback == 9.75f);
    assert(fires.Match(10.f, 1, matched)); // multiple pellets may belong to one fire
    assert(!fires.Match(10.f, 2, matched)); // reused slot
    assert(!fires.Match(10.2f, 1, matched)); // stale association
    fires.Note(10.02f, 9.77f, eye, 1);
    assert(!fires.Match(10.01f, 1, matched)); // overlapping shots stay ambiguous
    fires.Reset(); fires.Note(10.01f, 9.76f, eye, 1);
    assert(fires.Match(10.f, 1, matched)); // fire follows impact in the same packet
    fires.Note(1.f, .75f, eye, 1); // clock rewind discards previous map
    assert(!fires.Match(10.f, 1, matched) && fires.Match(1.f, 1, matched));
    fires.Reset(); fires.Note(nan, 0.f, eye, 1); assert(!fires.Match(1.f, 1, matched));
    fires.Note(1.f, 2.f, eye, 1); assert(!fires.Match(1.f, 1, matched));
    std::puts("Defense sampling: multi-threat risk, weak evidence, collision/gravity, chronology and ambiguous feedback passed");
}
