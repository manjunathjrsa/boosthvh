#include "../src/prediction/Motion_Window.hpp"
#include <cassert>
#include <cstdio>
int main()
{
    Motion_Arc clean;
    for (int i = 0; i < 8; ++i)
    { const float a = i * .1f; float p[3] = {300.f * std::cos(a), 300.f * std::sin(a), 0.f}; clean.Add(p, 1.f + i * .03f); }
    auto baseline = clean;
    assert(baseline.Fit()); clean.Prepare();
    assert(clean.Ready && clean.Fit_Count == 8 && clean.Turn == baseline.Turn
        && clean.Velocity[0] == baseline.Velocity[0] && clean.Velocity[1] == baseline.Velocity[1]);
    Motion_Arc changed;
    const float old[3][3] = {{-150.f, 0.f, 0.f}, {-60.f, 130.f, 0.f}, {90.f, 220.f, 0.f}};
    for (int i = 0; i < 3; ++i) changed.Add(old[i], 2.f + i * .03f);
    for (int i = 0; i < 5; ++i)
    { const float a = i * .1f; float p[3] = {300.f * std::cos(a), 300.f * std::sin(a), 0.f}; changed.Add(p, 2.09f + i * .03f); }
    auto legacy = changed;
    assert(!legacy.Fit()); changed.Prepare();
    assert(changed.Ready && changed.Fit_Count >= 5 && changed.Fit_Count < 8);
    assert(std::fabs(changed.Turn - .1f / .03f) < .001f);
    assert(std::fabs(std::hypot(changed.Velocity[0], changed.Velocity[1]) - 1000.f) < .1f);
    changed.Reset(); assert(!changed.Ready && changed.Fit_Count == 0);
    std::puts("Recent arc passed: valid baseline preserved exactly, coherent recent turn recovered after path change");
}
