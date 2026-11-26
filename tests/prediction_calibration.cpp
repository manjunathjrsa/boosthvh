#include "../src/prediction/Prediction_Calibration.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

int main()
{
    Prediction_Calibration calibration;
    for (int i = 0; i != 6; ++i)
        assert(calibration.Observe(20.f, 3.f, 1000.f, .01f));
    assert(calibration.Applied_Ticks() > 1.5f);
    assert(calibration.Applied_Ticks() <= 2.5f);

    Prediction_Calibration curved;
    for (int i = 0; i != 10; ++i)
        assert(!curved.Observe(2.f, 40.f, 1000.f, .01f));
    assert(curved.Samples == 0 && curved.Applied_Ticks() == 0.f);

    Prediction_Calibration noisy;
    for (int i = 0; i != 12; ++i)
        noisy.Observe((i & 1) ? 40.f : -40.f, 0.f, 1000.f, .01f);
    assert(noisy.Applied_Ticks() == 0.f);

    float nan = std::numeric_limits<float>::quiet_NaN();
    assert(!Prediction_Calibration_Bits_Finite(0x7fc00000u));
    assert(!Prediction_Calibration_Finite(nan));
    assert(!calibration.Observe(nan, 0.f, 1000.f, .01f));
    calibration.Reset();
    assert(calibration.Samples == 0 && calibration.Applied_Ticks() == 0.f);
    std::puts("Prediction calibration regressions passed");

    // Closed-loop test: true timing bias is +2 ticks. Feedback arrives three
    // shots late and describes residual error after THAT shot's correction.
    Prediction_Calibration loop;
    float applied[120] = {};
    float first_error = 0.f, final_error = 0.f;
    for (int i = 0; i < 120; ++i)
    {
        applied[i] = loop.Applied_Ticks();
        if (i < 10) first_error += std::fabs(2.f - applied[i]);
        if (i >= 110) final_error += std::fabs(2.f - applied[i]);
        if (i >= 3)
        {
            float used = applied[i - 3];
            assert(loop.Observe((2.f - used) * 10.f, 0.f, 1000.f, .01f, used));
        }
    }
    assert(final_error < first_error * .1f);
    assert(std::fabs(loop.Applied_Ticks() - 2.f) < .01f);
    std::printf("Closed-loop timing model: first/final residual sums %.3f -> %.3f ticks (not game hit rate)\n", first_error, final_error);

    // Paired old/new reference across bias and feedback delay. The legacy
    // learner sees corrected residuals as absolute bias; fixed learns the
    // original bias. Both receive their own residuals on identical trajectories.
    double old_total = 0., fixed_total = 0.;
    for (int step = -10; step <= 10; ++step)
    for (int delay = 0; delay <= 9; ++delay)
    {
        const float true_bias = step * .2f;
        Prediction_Calibration old_model, fixed_model;
        float old_used[200] = {}, fixed_used[200] = {};
        for (int i = 0; i < 200; ++i)
        {
            old_used[i] = old_model.Applied_Ticks();
            fixed_used[i] = fixed_model.Applied_Ticks();
            if (i >= 150)
            {
                old_total += std::fabs(true_bias - old_used[i]);
                fixed_total += std::fabs(true_bias - fixed_used[i]);
            }
            if (i >= delay)
            {
                int source = i - delay;
                old_model.Observe((true_bias - old_used[source]) * 10.f, 0.f, 1000.f, .01f);
                fixed_model.Observe((true_bias - fixed_used[source]) * 10.f, 0.f, 1000.f, .01f, fixed_used[source]);
            }
        }
    }
    assert(old_total > 0. && fixed_total < old_total * .1);
    std::printf("210 paired constant-bias/delay models: old/fixed late residual sums %.3f -> %.3f ticks; synthetic feedback only\n", old_total, fixed_total);
}
