// r12.9.34: the shared lead calibration (used until an enemy's own one is ready) and the rhythm forecast's whole-tick
// shift. Logs: his real feet were behind my forecast along his motion (median 17 units, 1,383 count-right checks).
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/prediction/Prediction_Calibration.hpp"

int main()
{
    // The prior pulls the lead back 1.5 ticks at once, for an enemy with no checks of his own
    Prediction_Calibration fresh;
    assert(std::fabs(Prediction_Lead_Ticks(fresh) + 1.5f) < 1e-4f);

    // His own calibration wins once it is ready
    Prediction_Calibration own;
    for (int i = 0; i < 5; ++i) assert(own.Observe(-5.f, 0.f, 1000.f, .01f)); // -0.5 ticks each
    assert(std::fabs(Prediction_Lead_Ticks(own) + .5f) < .01f);

    // The prior keeps learning: steady checks with no residual at a -1.5 correction leave it in place; checks that
    // show no bias at all (residual +1.5 after the -1.5 applied) walk it toward 0
    auto& global = Prediction_Global_Lead_Calibration();
    for (int i = 0; i < 40; ++i) global.Observe(15.f, 0.f, 1000.f, .01f, -1.5f); // absolute sample 0
    assert(std::fabs(global.Applied_Ticks()) < .05f);
    global = Prediction_Global_Lead_Prior();
    assert(global.Applied_Ticks() == -1.5f);

    // Rhythm shift: rounded, never under one tick, 0 and -1 untouched, non-finite ignored
    assert(Prediction_Rhythm_Shifted(19, -1.5f) == 17);   // the 12-11 case: 19 forecast, 16 real
    assert(Prediction_Rhythm_Shifted(19, -1.2f) == 18);
    assert(Prediction_Rhythm_Shifted(2, -1.5f) == 1);
    assert(Prediction_Rhythm_Shifted(1, -3.f) == 1);
    assert(Prediction_Rhythm_Shifted(0, -1.5f) == 0 && Prediction_Rhythm_Shifted(-1, -1.5f) == -1);
    assert(Prediction_Rhythm_Shifted(10, 2.f) == 12 && Prediction_Rhythm_Shifted(10, 9.f) == 14);
    assert(Prediction_Rhythm_Shifted(10, NAN) == 10);
    std::puts("Prediction global lead: shared -1.5 tick prior until his own calibration is ready, rhythm shift bounded");
    return 0;
}
