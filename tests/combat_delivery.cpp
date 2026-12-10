#include "../src/aim/Combat_Delivery.hpp"
#include <cstdio>
#include <cstdlib>
#include <climits>
#include <limits>

void Check(bool value, const char* message)
{
    if (!value) { std::printf("FAIL: %s\n", message); std::exit(1); }
}

int main(int argc, char** argv)
{
    Check(!Combat_Defensive_Hold_Enabled(true,5),"global AA ignores saved defensive hold");
    Check(!Combat_Defensive_Hold_Enabled(true,8),"global AA cannot postpone scan at max hold");
    Check(!Combat_Defensive_Hold_Enabled(false,0),"zero hold disables legacy wait");
    Check(Combat_Defensive_Hold_Enabled(false,5),"explicit legacy hold remains available");

    struct Shot { int Target; int Serial; };
    Shot queue[] = {{1, 10}, {2, 11}, {1, 12}, {3, 13}};
    int count = 4;
    Check(Combat_Discard_Target(queue, count, 1) == 2 && count == 2, "rejoin discards only its target feedback");
    Check(queue[0].Serial == 11 && queue[1].Serial == 13, "other targets retain FIFO order");
    Check(Combat_Discard_Target(queue, count, 1) == 0 && count == 2, "duplicate reset preserves remaining feedback");
    const float high_ping_timeout = Combat_Prediction_Timeout(.215f, .01f);
    Check(high_ping_timeout > .449f && high_ping_timeout < .451f, "215 ms latency gives bounded confirmation time");
    Check(Combat_Prediction_Timeout(.01f, .01f) == .05f, "low latency retains two-tick confirmation floor");
    Check(Combat_Prediction_Timeout(.8f, .01f) == .5f, "very high latency cannot create indefinite wait");
    Check(Combat_Prediction_Timeout(std::numeric_limits<float>::quiet_NaN(), .01f) == .5f, "invalid timing retains fallback");
    Check(!Combat_Wait_For_Prediction(false, .01f, 9.f, 10.f, .5f), "weapon switch releases unrelated prediction wait");
    Check(Combat_Wait_For_Prediction(true, .44f, 9.f, 10.f, high_ping_timeout), "same weapon still waits for confirmation");
    Check(!Combat_Wait_For_Prediction(true, .46f, 9.f, 10.f, high_ping_timeout), "confirmation deadline releases stalled prediction");
    Check(!Combat_Wait_For_Prediction(true, .01f, 10.1f, 10.f, high_ping_timeout), "predicted cooldown advancement releases wait");
    Check(!Combat_Wait_For_Prediction(true, -.01f, 9.f, 10.f, high_ping_timeout), "clock rewind releases old wait");
    unsigned int seed = argc > 1 ? static_cast<unsigned int>(std::strtoul(argv[1], nullptr, 10)) : 1u;
    const unsigned int initial_seed = seed;
    auto random = [&]() { seed = seed * 1664525u + 1013904223u; return seed; };

    Combat_Wait_Budget wait;
    Check(wait.Hold(0.f, .02f), "zero timestamp starts a real wait");
    Check(wait.Hold(.01f, .02f), "second optional reason shares remaining budget");
    Check(!wait.Hold(.02f, .02f), "switch from mixture to sync cannot restart budget");
    for (int i = 3; i < 50; ++i)
        Check(!wait.Hold(i * .01f, .02f), "persistent optional hold cannot restart");
    Check(wait.Hold(2.f, .02f), "new encounter after idle has its own budget");
    Check(wait.Hold(2.01f, .02f), "episode continues tick to tick");
    Check(!wait.Hold(2.1f, .02f), "gap under 0.15 s keeps the spent budget");
    Check(wait.Hold(2.3f, .02f), "gap over 0.15 s starts a new episode with its own budget");
    Check(!wait.Hold(2.4f, .02f), "new episode is bounded too");
    Check(wait.Hold(2.6f, .02f, .5f) == false, "a longer max_gap keeps the episode");
    Check(wait.Hold(.1f, .02f), "clock rewind resets wait");
    wait.Reset();
    Check(!wait.Hold(0.f, 0.f), "zero budget disables optional waiting");
    wait.Reset();
    Check(wait.Hold(.5f, .02f), "shot or spawn reset permits next independent wait");

    // Replay feedback arriving for shot B before shot A. A must remain open,
    // even if a later event or a game-time correction is observed meanwhile.
    Check(!Combat_Feedback_Complete(false, 10.3f, 10.f, .5f), "older shot retained before deadline");
    Check(Combat_Feedback_Complete(true, 10.3f, 10.1f, .5f), "newer shot has feedback");
    Check(Combat_Feedback_Complete(true, 10.4f, 10.f, .5f), "delayed older feedback retained");
    Check(!Combat_Feedback_Complete(false, 10.5f, 10.f, .5f), "deadline boundary");
    Check(Combat_Feedback_Complete(false, 10.51f, 10.f, .5f), "missing feedback eventually expires");
    Check(Combat_Feedback_Complete(false, 1.f, 10.f, .5f), "real-time reset expires obsolete shot");

    Check(Combat_Command_In_Packet(100, 100, 115), "first serialized command");
    Check(Combat_Command_In_Packet(114, 100, 115), "last serialized command");
    Check(!Combat_Command_In_Packet(115, 100, 115), "exclusive packet end");
    Check(!Combat_Command_In_Packet(99, 100, 115), "prior command not submitted");
    Check(Combat_Command_In_Packet(INT_MIN, INT_MAX - 1, INT_MIN + 3), "sequence wrap");

    for (int bits = 0; bits < 8; ++bits)
        Check(Combat_Apply_Anti_Aim(bits & 1, bits & 2, bits & 4) == (bits == 4), "firing and use preserve aim; ordinary waits apply defense");

    // Repeated, independent timing scenarios. The reason requesting a wait may
    // change every tick; the production budget must still end on schedule.
    for (int scenario = 0; scenario < 20000; ++scenario)
    {
        Combat_Wait_Budget targets[2];
        const float interval = (random() & 1u) ? .01f : 1.f / 64.f;
        const float budget = 2.f * interval;
        const float origin = static_cast<float>(random() % 10000) * .01f;
        Check(targets[0].Hold(origin, budget), "stress starts wait");
        float now = origin;
        for (int tick = 1; tick < 30; ++tick)
        {
            now += interval * (1.f + (random() % 3) * .1f);
            const bool held = targets[0].Hold(now, budget);
            if (now - origin > budget + .0001f) Check(!held, "stress shared deadline never extended");
            Check(Combat_Apply_Anti_Aim(false, false, true), "defense available throughout wait");
        }
        Check(targets[1].Hold(now, budget), "opponents have independent budgets");
    }
    std::printf("PASS: delivery regressions and 20000 timing scenarios; seed %u. Gameplay gain not measured.\n", initial_seed);
}
