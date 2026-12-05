#include "../src/aim/Record_Validation.hpp"
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>

void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

int main()
{
    Record_Validation opponent, other;
    opponent.Bind(1, 0, 7); other.Bind(1, 0, 7);
    // Replay the logged 35/44 agreement failure without disabling another target.
    for (int i = 0; i < 44; ++i)
    {
        Check(opponent.Permit(i * .01f), "normal validation permits checks");
        opponent.Observe(i < 35, i * .01f, i * .01f);
    }
    Check(opponent.Recovering && opponent.Checks == 44 && opponent.Agreements == 35, "35/44 pauses only the failed opponent");
    Check(other.Permit(1.f) && !other.Recovering, "other opponents keep their record path");
    Check(!opponent.Permit(3.f), "quarantine cannot be bypassed before its deadline");
    Check(opponent.Permit(3.5f), "recovery probe becomes available");
    Check(!opponent.Permit(3.51f), "recovery probes are rate limited");
    opponent.Observe(true, 3.5f, 10.f);
    Check(opponent.Recovering && opponent.Recovery_Wins == 1, "one agreeing update cannot restore record fire");
    opponent.Observe(true, 3.6f, 10.f);
    Check(opponent.Recovery_Wins == 1, "repeating the same update cannot build recovery evidence");
    Check(opponent.Permit(3.75f), "next probe is due");
    opponent.Observe(true, 3.75f, 10.1f);
    Check(opponent.Recovering, "two updates still leave older records blocked");
    Check(opponent.Permit(4.f), "third probe is due");
    Check(opponent.Observe(true, 4.f, 10.2f) == Record_Validation::Recovered && !opponent.Recovering,
        "three distinct newest updates restore the path");
    Check(opponent.Checks == 0 && opponent.Agreements == 0, "recovery starts fresh agreement evidence");

    for (int i = 0; i < 30; ++i) opponent.Observe(false, 5.f, 11.f);
    Check(opponent.Recovering && opponent.Permit(8.f), "a repeated failure enters bounded recovery again");
    opponent.Observe(true, 8.f, 12.f);
    opponent.Observe(false, 8.25f, 12.1f);
    Check(opponent.Recovery_Wins == 0 && !opponent.Permit(9.f), "a bad recovery check restarts quarantine");
    opponent.Bind(2, 0, 7);
    Check(!opponent.Recovering && opponent.Permit(9.f), "a different model gets independent validation");
    for (int i = 0; i < 30; ++i) opponent.Observe(false, 9.f, 12.f);
    opponent.Bind(2, 0, 8);
    Check(!opponent.Recovering, "angle-layout changes invalidate old failures");
    for (int i = 0; i < 30; ++i) opponent.Observe(i < 24, 10.f, 12.f);
    Check(!opponent.Recovering, "exactly 80 percent agreement stays usable");
    for (int i = 0; i < 2000; ++i) other.Observe(i % 10 != 0, 20.f, 13.f);
    Check(!other.Recovering && other.Checks <= 128, "long-running evidence stays bounded");
    opponent.Reset();
    Check(!opponent.Recovering && opponent.Checks == 0 && !opponent.Bound, "a new name/session starts fresh");
    Check(!opponent.Permit(std::numeric_limits<float>::quiet_NaN()), "invalid clock is rejected under release settings");
    Check(opponent.Permit(30.f), "sane clock accepted");
    for (int i = 0; i < 30; ++i) opponent.Observe(false, 30.f, 14.f);
    Check(opponent.Recovering && opponent.Permit(1.f) && !opponent.Recovering, "clock rewind clears old deadlines");

    Classic_Pitch_Learner pitch;
    pitch.Down[4] = true;
    const int visible = Classic_Base_Target(Classic_Base_Enemy, 4, 0);
    const int remembered = Classic_Base_Target(Classic_Base_Last_Seen, 0, visible);
    Check(remembered == 4 && pitch.Use_Down(remembered), "last-seen yaw retains the learned pitch opponent");
    Check(Classic_Base_Target(Classic_Base_View, 0, 4) == 0 && !pitch.Use_Down(Classic_Base_Target(Classic_Base_View, 0, 4)),
        "expired last-seen history uses the normal view fallback");
    Check(Classic_Base_Target(Classic_Base_Last_Seen, 0, 0) == 0
        && Classic_Base_Target(Classic_Base_Last_Seen, 0, 65) == 0, "cleared/invalid cached opponents cannot leak pitch");
    std::puts("Record validation passed: isolated failures, bounded recovery, native-check evidence, resets and last-seen pitch");
}
