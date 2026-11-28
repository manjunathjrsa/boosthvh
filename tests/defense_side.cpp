// Desync side learner (Defense_Side.hpp), v7.6.1-r2: bounded cold-start feedback before the three-outcomes-per-side
// gate, the 25-75% bound after it, and the history filter that keeps firing/unknown packets out of side evidence.
#include "../src/anti_aim/Defense_Side.hpp"
#include <cstdio>
#include <cstdlib>

void Check(bool ok, const char* reason)
{
    if (!ok) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

// One whole-weight outcome on one side of one condition
Defense_Side_Feedback On(int condition, int side)
{
    Defense_Side_Feedback feedback;
    feedback.Weight[condition][side] = 1.f;
    feedback.Known = 1.f;
    return feedback;
}

// Share of 4096 evenly spaced draws that Choose sends to the positive side
float Positive_Share(const Defense_Side_Learner& learner, int enemy, int condition, float inherited)
{
    int positive = 0;
    for (unsigned int draw = 0; draw < 4096; ++draw)
        positive += learner.Choose(enemy, condition, inherited, draw << 20) > 0.f;
    return positive / 4096.f;
}

int main()
{
    static Defense_Side_Learner learner;
    bool ready = true;

    // Nothing known: neutral, not ready, the inherited side is kept
    Check(learner.Positive_Probability(3, 1, &ready) == .5f && !ready, "fresh learner is neutral and not ready");
    Check(learner.Choose(3, 1, -80.f, 0u) == -80.f && learner.Choose(3, 1, 80.f, ~0u) == 80.f, "fresh learner keeps the inherited side");

    // One head hit on the negative side: a small lean to the positive side, inside 40-60%
    learner.Observe(3, On(1, 0), true, false, 100);
    float early = learner.Positive_Probability(3, 1, &ready);
    Check(ready && early > .5f && early <= .6f, "one head hit on the negative side leans positive, bounded");
    Check(std::fabs(early - (.5f + .1f * .5f * (4.f * (2.f / 6.f - 1.f / 5.f)))) < 1e-5f, "cold-start formula: Beta(1,4) means, half confidence after one outcome");

    // Other conditions and other enemies stay neutral (the pool is not ready yet, and enemy 4 has no rows)
    Check(learner.Positive_Probability(3, 2, &ready) == .5f && !ready, "evidence stays in its condition");
    Check(learner.Positive_Probability(4, 1, &ready) == .5f && !ready, "cold start uses only the opponent's own rows");

    // Many hits on one side, none on the other: still cold start (the other side has under 3), capped at 60%
    for (int hit = 0; hit < 9; ++hit) learner.Observe(3, On(1, 0), true, false, 100);
    float capped = learner.Positive_Probability(3, 1, &ready);
    Check(ready && std::fabs(capped - .6f) < 1e-6f, "cold-start lean is capped at 60%");
    float share = Positive_Share(learner, 3, 1, -80.f);
    Check(share > .58f && share < .62f, "Choose follows the capped probability");
    Check(learner.Choose(3, 1, -30.f, 0u) == -30.f, "magnitudes under 45 keep their side");

    // Body damage weighs less than a head hit: risk .35 at 100 damage, scaled by damage
    static Defense_Side_Learner body;
    body.Observe(5, On(0, 1), false, false, 100);
    float body_lean = body.Positive_Probability(5, 0, &ready);
    static Defense_Side_Learner head;
    head.Observe(5, On(0, 1), true, false, 100);
    float head_lean = head.Positive_Probability(5, 0, &ready);
    Check(body_lean < .5f && head_lean < body_lean, "a hit on the positive side leans negative; head more than body");

    // Mature evidence (3+ outcomes per side): leaves the cold-start band but stays within 25-75%
    static Defense_Side_Learner mature;
    for (int shot = 0; shot < 6; ++shot)
    {
        mature.Observe(7, On(2, 0), true, false, 100);
        mature.Observe(7, On(2, 1), false, false, 0);
    }
    float strong = mature.Positive_Probability(7, 2, &ready);
    Check(ready && strong > .6f && strong <= .75f, "mature evidence can pass 60% but not 75%");
    mature.Reset_Enemy(7);
    float pooled = mature.Positive_Probability(7, 2, &ready);
    Check(ready && pooled > .5f && pooled <= .75f, "after a reconnect the pooled rows still inform the slot");
    Check(mature.Positive_Probability(0, 2, &ready) == pooled, "enemy 0 reads the pool");

    // Invalid indices are ignored / neutral
    mature.Observe(0, On(2, 0), true, false, 100);
    mature.Observe(65, On(2, 0), true, false, 100);
    Check(mature.Positive_Probability(65, 2, &ready) == .5f && mature.Positive_Probability(7, 4, &ready) == .5f, "out of range is neutral");

    // History: firing, non-anti-aim and partial (no side) packets give no side evidence
    Defense_History history;
    Defense_Context context;
    context.Time = 10.f; context.Anti_Aim = true; context.Condition = 1; context.Desync_Side = 0; context.Firing = true;
    history.Record_Context(context);
    Defense_Side_Feedback feedback;
    feedback.Capture(history, 10.1f);
    Check(feedback.Known == 0.f, "a firing packet is not side evidence");
    context.Time = 11.f; context.Firing = false; context.Desync_Side = -1;
    history.Record_Context(context);
    feedback.Capture(history, 11.1f);
    Check(feedback.Known == 0.f, "a packet without a complete choked sequence is not side evidence");
    context.Time = 12.f; context.Desync_Side = 1;
    history.Record_Context(context);
    // The window [t - 0.15, t + 0.03] lies inside this packet's interval [12, 12.25]
    feedback.Capture(history, 12.18f);
    Check(feedback.Known > .99f && feedback.Weight[1][1] > .99f, "a complete anti-aim packet is booked on its side");
    feedback.Capture(history, 12.1f);
    Check(feedback.Known > .7f && feedback.Known < .75f, "the part of the window before the packet stays unassigned");
    feedback.Capture(history, 20.f);
    Check(feedback.Known == 0.f, "a gap over 250 ms stays unknown");

    std::puts("Defense side learner regressions passed");
}
