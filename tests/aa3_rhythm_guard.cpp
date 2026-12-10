// r12.9.29 anti-aim pass 3: Classic_Choke_Decide Avoid_Length, the send-time guard behind Classic_Group_Rhythm.
//
// Why a guard on top of Classic_Group_Extra: the extra commands are drawn at the group's start from the speed then, but
// the group's length is decided at the break. Release logs of 9 December 2026 (six classic sessions, 5,287 consecutive
// fast-air packet records): the length predicted from the speed at the group's start matched the real one in 41% of
// the groups, within one command in 85%. And a group that repeated the length before it took head hits on 5.9% of the
// shots against 3.6% (1000-1300 u/s), 15.3% against 7.1% (600-1000 u/s) and 5.6% against 2.8% (1300+ u/s), joined to MY
// PATH on the packet that carried each shot (2,687 shots), so a repeat that slips past the draw still costs.
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

static void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

struct Random
{
    std::uint32_t State;
    explicit Random(std::uint32_t seed) : State(seed ? seed : 1u) {}
    unsigned int Next()
    {
        State ^= State << 13; State ^= State >> 17; State ^= State << 5;
        return State;
    }
    float Unit() { return static_cast<float>(Next() >> 8) * (1.f / 16777216.f); }
};

struct Run
{
    int Groups = 0;
    int Repeats = 0;
    long Length_Sum = 0;
    long Natural_Sum = 0;
    int Sent_Cap_Breaks = 0;
    int Prediction_Misses = 0;
    int Predictions = 0;
};

// A bhop at Speed with a random-walk drift per command (Drift = 0: constant). Policy: 0 = old extra odds, no guard;
// 1 = Classic_Group_Extra only (the r12.9.28 rule); 2 = Classic_Group_Extra and the guard.
static Run Simulate(int policy, float speed0, float drift, int groups, std::uint32_t seed, int maximum = 14, int minimum = 2)
{
    Random random(seed);
    Classic_Group_Rhythm rhythm;
    float networked[3] = { 0.f, 0.f, 0.f };
    float origin[3] = { 0.f, 0.f, 0.f };
    float speed = speed0;
    const float interval = 0.01f, margin = 3.f;
    Run run;
    bool predicted_send = false, have_prediction = false;
    for (int group = 0; group != groups; ++group)
    {
        int extra_left = 0;
        const int plan = policy == 0 ? ((random.Next() >> 4) % 10 < 3 ? 1 : 0)
            : Classic_Group_Extra(rhythm, speed, interval, margin, minimum, maximum, 0, 1, random.Next());
        extra_left = plan;
        const int natural = Classic_Natural_Choked(speed, interval, margin, minimum);
        int choked = 0;
        for (;;)
        {
            float previous[3] = { origin[0], origin[1], origin[2] };
            speed = (std::max)(450.f, speed + drift * (random.Unit() * 2.f - 1.f));
            // Back to the speed the bhop holds, so it wanders around Speed0 instead of away
            speed += (speed0 - speed) * 0.05f;
            origin[0] += speed * interval;
            const Classic_Choke_Result decision = Classic_Choke_Decide(choked, minimum, maximum, previous, origin, networked,
                &extra_left, margin, policy == 2 ? rhythm.Last : -1);
            if (have_prediction && choked > minimum)
            {
                run.Predictions += 1;
                run.Prediction_Misses += predicted_send != decision.Send ? 1 : 0;
            }
            predicted_send = decision.Predicted_Send;
            have_prediction = true;
            if (decision.Send)
            {
                run.Groups += 1;
                // A group one command below Maximum cannot be held (the next command is the cap), so that repeat is not counted
                run.Repeats += choked == rhythm.Last && choked + 1 < maximum ? 1 : 0;
                run.Length_Sum += choked;
                run.Natural_Sum += natural;
                run.Sent_Cap_Breaks += choked >= maximum ? 1 : 0;
                rhythm.Note_Send(choked);
                break;
            }
            choked += 1;
            Check(choked <= maximum, "a group never runs past Maximum");
        }
    }
    return run;
}

static void Default_Argument_Is_The_Old_Rule()
{
    // Avoid_Length left out, or negative, is Classic_Choke_Decide as it was: same Send and Predicted_Send for any state
    Random random(0xBEEF123u);
    for (int trial = 0; trial != 20000; ++trial)
    {
        const int minimum = random.Next() % 4, maximum = 4 + random.Next() % 18;
        const int choked = random.Next() % (maximum + 2);
        float previous[3] = { 0.f, 0.f, 0.f }, origin[3], first[3], second[3];
        const float step = 3.f + random.Unit() * 20.f;
        origin[0] = step; origin[1] = origin[2] = 0.f;
        first[0] = second[0] = random.Unit() * 90.f - 20.f; first[1] = second[1] = first[2] = second[2] = 0.f;
        const float margin = (random.Next() & 1u) != 0u ? random.Unit() * 5.5f : -1.f;
        int extra_a = static_cast<int>(random.Next() % 3), extra_b = extra_a;
        const Classic_Choke_Result a = Classic_Choke_Decide(choked, minimum, maximum, previous, origin, first, &extra_a, margin);
        const Classic_Choke_Result b = Classic_Choke_Decide(choked, minimum, maximum, previous, origin, second, &extra_b, margin, -1);
        Check(a.Send == b.Send && a.Predicted_Send == b.Predicted_Send && extra_a == extra_b, "Avoid_Length -1 is the old rule");
        Check(first[0] == second[0], "Avoid_Length -1 stores the same origin");
    }
}

static void Guard_Holds_One_Command()
{
    // Constant speed, no extra commands drawn: 1000 u/s breaks at 7 choked (64 + 3 over 10 u per command); with the
    // length before it at 7 the send moves one command on, and the next group is free to be 7 again
    float networked[3] = { 0.f, 0.f, 0.f };
    float origin[3] = { 0.f, 0.f, 0.f };
    int extra_left = 0;
    int sent[8] = {};
    int count = 0;
    int last = -1;
    int choked = 0;
    for (int command = 0; command != 200 && count != 8; ++command)
    {
        float previous[3] = { origin[0], origin[1], origin[2] };
        origin[0] += 10.f;
        const Classic_Choke_Result decision = Classic_Choke_Decide(choked, 2, 14, previous, origin, networked, &extra_left, 3.f, last);
        if (decision.Send) { sent[count++] = choked; last = choked; choked = 0; }
        else choked += 1;
    }
    Check(count == 8, "eight groups were sent");
    for (int index = 1; index != 8; ++index) Check(sent[index] != sent[index - 1], "no two groups of one length in a row");
    Check(sent[0] == 6 || sent[0] == 7, "the first group is the natural length");
    for (int index = 0; index != 8; ++index) Check(sent[index] <= 7, "never more than one command past the break");
}

static void Guard_Respects_The_Cap()
{
    // At the cap the send is not held: Choked + 1 == Maximum sends whatever the last length was
    float networked[3] = { 0.f, 0.f, 0.f };
    float origin[3] = { 0.f, 0.f, 0.f };
    int choked = 0;
    for (int command = 0; command != 60; ++command)
    {
        float previous[3] = { origin[0], origin[1], origin[2] };
        origin[0] += 0.5f; // slower than the break can ever happen inside the cap
        const Classic_Choke_Result decision = Classic_Choke_Decide(choked, 2, 8, previous, origin, networked, nullptr, 3.f, 8);
        if (decision.Send)
        {
            Check(choked <= 8, "the cap holds");
            choked = 0;
        }
        else choked += 1;
    }
    // Held right up to Maximum - 1, then the guard stops
    float previous[3] = { 0.f, 0.f, 0.f }, current[3] = { 80.f, 0.f, 0.f }, store[3] = { 0.f, 0.f, 0.f };
    Check(!Classic_Choke_Decide(6, 2, 8, previous, current, store, nullptr, 3.f, 6).Send, "held one command below the cap");
    Check(Classic_Choke_Decide(7, 2, 8, previous, current, store, nullptr, 3.f, 7).Send, "not held with only the cap left");
}

static void Guard_Beats_Speed_Drift()
{
    // The drawn extras alone (r12.9.28) leave repeats when the speed moves inside the group; the guard removes them
    int old_repeats_total = 0, plan_repeats_total = 0, guard_repeats_total = 0, groups_total = 0;
    long plan_extra = 0, guard_extra = 0;
    for (float speed : { 700.f, 900.f, 1100.f, 1250.f, 1400.f })
        for (float drift : { 6.f, 20.f, 45.f })
        {
            const Run old_run = Simulate(0, speed, drift, 4000, 77u + static_cast<unsigned>(speed));
            const Run plan_run = Simulate(1, speed, drift, 4000, 77u + static_cast<unsigned>(speed));
            const Run guard_run = Simulate(2, speed, drift, 4000, 77u + static_cast<unsigned>(speed));
            Check(guard_run.Repeats == 0, "with the guard no group repeats the one before");
            old_repeats_total += old_run.Repeats; plan_repeats_total += plan_run.Repeats; guard_repeats_total += guard_run.Repeats;
            groups_total += guard_run.Groups;
            plan_extra += plan_run.Length_Sum - plan_run.Natural_Sum;
            guard_extra += guard_run.Length_Sum - guard_run.Natural_Sum;
            // The guard does not make the groups much longer than the drawn extras alone
            Check(guard_run.Length_Sum <= plan_run.Length_Sum + guard_run.Groups / 3, "the guard costs at most a third of a command per group");
        }
    std::printf("repeats of %d fast groups: old odds %d, drawn extras %d, drawn extras + guard %d\n",
        groups_total, old_repeats_total, plan_repeats_total, guard_repeats_total);
    std::printf("commands past the natural length per group: drawn extras %.3f, with the guard %.3f\n",
        static_cast<double>(plan_extra) / groups_total, static_cast<double>(guard_extra) / groups_total);
    Check(old_repeats_total > groups_total / 4, "the old odds repeat a lot");
    Check(plan_repeats_total < old_repeats_total / 3, "the drawn extras already cut the repeats");
}

static void Predicted_Send_Follows_The_Guard()
{
    // Constant speed: the command that sends is the one Predicted_Send named on the command before
    const Run run = Simulate(2, 1000.f, 0.f, 2000, 5u);
    Check(run.Predictions > 0, "predictions were checked");
    Check(run.Prediction_Misses == 0, "constant speed: Predicted_Send is the next command's Send");
    Check(run.Repeats == 0, "constant speed: no repeats");
    const Run drifting = Simulate(2, 1000.f, 25.f, 4000, 6u);
    Check(drifting.Prediction_Misses * 20 < drifting.Predictions, "a drifting speed still predicts 95% of the commands");
}

int main()
{
    Default_Argument_Is_The_Old_Rule();
    Guard_Holds_One_Command();
    Guard_Respects_The_Cap();
    Guard_Beats_Speed_Drift();
    Predicted_Send_Follows_The_Guard();
    std::puts("aa3_rhythm_guard: ok");
    return 0;
}
