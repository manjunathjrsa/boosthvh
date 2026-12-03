#include "../src/prediction/Prediction_Timing.hpp"
#include <cassert>
#include <limits>
#include <cstdio>
int main()
{
    auto frame = Prediction_Select_Frame(0, 0);
    assert(frame.Valid && !frame.Comparable && frame.Index == 90);
    frame = Prediction_Select_Frame(0, 1);
    assert(frame.Valid && frame.Comparable && frame.Index == 0 && frame.Commands == 1);
    frame = Prediction_Select_Frame(5, 2);
    assert(frame.Index == 6 && frame.Commands == 7 && frame.Comparable);
    frame = Prediction_Select_Frame(5, 0);
    assert(frame.Index == 4 && frame.Commands == 5 && frame.Comparable);
    assert(Prediction_Select_Frame(89, 1).Index == 89);
    assert(Prediction_Select_Frame(89, 2).Index == 0);
    assert(!Prediction_Select_Frame(-1, 1).Valid);
    assert(!Prediction_Select_Frame(0, -1).Valid);
    assert(!Prediction_Select_Frame(INT_MAX, 1).Valid);
    assert(Prediction_Select_Frame(INT_MAX, 0).Index == (INT_MAX - 1) % 90);
    for (int acknowledged = 1; acknowledged <= 100000; ++acknowledged)
    {
        const int legacy_index = 90 - ((acknowledged - 1) % 90 + 1) * 90 % 91;
        assert(Prediction_Select_Frame(0, acknowledged).Index == legacy_index);
        const int pending = acknowledged / 2;
        assert(Prediction_Select_Frame(pending, acknowledged - pending).Index == legacy_index);
    }
    auto t = Prediction_Timing(.05f, .2f, .2f, true, .01f);
    assert(t.Valid && t.Server_Clock && t.Elapsed == .2f);
    assert(std::fabs(t.Sigma - .01f) < .00001f);
    t = Prediction_Timing(.05f, .3f, .2f, true, .01f);
    assert(t.Valid && t.Sigma > .05f && t.Elapsed == .3f);
    t = Prediction_Timing(.05f, .01f, .2f, true, .01f);
    assert(t.Valid && !t.Server_Clock && t.Elapsed == .2f);
    assert(!Prediction_Timing(.05f, .01f, -.1f, true, .01f).Valid);
    assert(!Prediction_Timing(.05f, 1.f, 2.f, true, .01f).Valid);
    assert(!Prediction_Timing(-.1f, .2f, .2f, true, .01f).Valid);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    assert(!Prediction_Timing(nan, .2f, .2f, true, .01f).Valid);
    assert(!Prediction_Timing(.05f, nan, nan, true, .01f).Valid);
    assert(!Prediction_Timing(.05f, .2f, .2f, true, nan).Valid);
    assert(!Prediction_Timing(.05f, .2f, 2.f, false, .01f).Valid);
    std::puts("Prediction timing regressions passed");
}
