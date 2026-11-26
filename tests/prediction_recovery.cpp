#include "../src/prediction/Prediction_Recovery.hpp"
#include <cstdio>
#include <cstdlib>

void Check(bool ok, const char* name)
{
    if (!ok) { std::printf("FAIL: %s\n", name); std::exit(1); }
}

int main()
{
    Prediction_Recovery enemies[2];
    enemies[0].Reset(100.f);
    // Replay the observed failure: one head hit among twelve registered shots.
    for (int i = 0; i < 12; ++i)
        Check(enemies[0].Observe(101.f + i * .1f, 100.f + i * .1f, i == 0) == (i == 11), "12-shot failure window");
    Check(!enemies[0].Ready(103.f), "poor sample enters cooldown");
    Check(enemies[1].Ready(103.f), "other opponent remains available");
    Check(enemies[0].Ready(104.2f), "automatic recovery without respawn");
    enemies[0].Observe(104.3f, 101.f, false);
    Check(enemies[0].Attempts == 0, "late feedback cannot poison new window");
    for (int i = 0; i < 12; ++i) enemies[0].Observe(105.f + i * .1f, 104.5f + i * .1f, false);
    Check(!enemies[0].Ready(106.5f), "repeated poor sample pauses again");
    enemies[0].Reset(106.6f);
    Check(enemies[0].Ready(106.6f), "spawn clears cooldown immediately");
    for (int i = 0; i < 12; ++i) Check(!enemies[0].Observe(107.f + i * .1f, 106.7f + i * .1f, i < 3), "successful window stays available");
    Check(enemies[0].Attempts == 0, "successful window rolls forward");

    // Regression for the 20:45 session: even a 0/12 head window can only pause,
    // never permanently remove the only path to a lag-comp-breaking opponent.
    for (int i = 0; i < 12; ++i)
        Check(enemies[0].Observe(109.f + i * .1f, 108.9f + i * .1f, false) == (i == 11), "zero-hit window enters bounded cooldown");
    Check(!enemies[0].Ready(110.5f), "zero-hit window is briefly unavailable");
    Check(enemies[0].Ready(112.2f), "zero-hit window always retries automatically");
    Check(enemies[0].Ready(1.f), "map clock rewind resets state");
    std::puts("Prediction recovery lifecycle regression passed");
}
