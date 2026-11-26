#include "../src/prediction/Prediction_Timing.hpp"

static_assert(Prediction_Frame_Index(-1) == -1);
static_assert(Prediction_Frame_Index(0) == -1);
static_assert(Prediction_Frame_Index(1) == 0);
static_assert(Prediction_Frame_Index(90) == 89);
static_assert(Prediction_Frame_Index(91) == -1, "Expired predictions cannot wrap into a different command's frame");
static_assert(Prediction_Frame_Index(180) == -1);
#include <cassert>
#include <limits>
#include <cstdio>
int main()
{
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
