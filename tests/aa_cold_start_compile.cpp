// Compile-time checks of production learners; no gameplay or simulator runs.
#include "../src/anti_aim/Defense_Side.hpp"
#include "../src/anti_aim/Anti_Aim_Adaptive.hpp"

constexpr bool Early_Head_Feedback()
{
    Defense_Side_Learner learner;
    bool active = true;
    if (learner.Positive_Probability(3, 3, &active) != .5f || active) return false;
    Defense_Side_Feedback feedback;
    feedback.Weight[3][1] = .75f;
    feedback.Known = .75f;
    learner.Observe(3, feedback, true, true, 107);
    const float chance = learner.Positive_Probability(3, 3, &active);
    return active && chance < .5f && chance >= .4f
        && learner.Positive_Probability(4, 3) == .5f
        && learner.Positive_Probability(3, 0) == .5f;
}
static_assert(Early_Head_Feedback(), "React to first weighted fatal contact without crossing opponents/conditions.");

constexpr bool Mirrored_Feedback_Is_Symmetric()
{
    Defense_Side_Learner negative, positive;
    Defense_Side_Feedback a, b;
    a.Weight[3][0] = b.Weight[3][1] = 1.f;
    negative.Observe(3, a, true, true, 100);
    positive.Observe(3, b, true, true, 100);
    const float sum = negative.Positive_Probability(3, 3) + positive.Positive_Probability(3, 3);
    return sum > .99999f && sum < 1.00001f;
}
static_assert(Mirrored_Feedback_Is_Symmetric(), "No built-in preference for a side.");

constexpr bool Unknown_And_Balanced_Feedback()
{
    Defense_Side_Learner learner;
    Defense_Side_Feedback unknown, both;
    learner.Observe(3, unknown, true, true, 100);
    if (learner.Positive_Probability(3, 3) != .5f) return false;
    both.Weight[3][0] = both.Weight[3][1] = .25f;
    learner.Observe(3, both, true, true, 100);
    return learner.Positive_Probability(3, 3) == .5f;
}
static_assert(Unknown_And_Balanced_Feedback(), "Unknown/ambiguous side evidence cannot invent a directional advantage.");

constexpr bool Cold_Start_Remains_Bounded()
{
    Defense_Side_Learner learner;
    Defense_Side_Feedback feedback;
    feedback.Weight[3][1] = 1.f;
    for (int hit = 0; hit < 32; ++hit)
    {
        learner.Observe(3, feedback, true, true, 100);
        const float p = learner.Positive_Probability(3, 3);
        if (p < .39999f || p > .60001f) return false;
    }
    return true;
}
static_assert(Cold_Start_Remains_Bounded(), "Unobserved alternatives retain exploration; early feedback never forces a flip.");

constexpr bool Profile_Personal_Evidence_Is_Immediate()
{
    Anti_Aim_Adaptive learner;
    const float baseline = learner.Risk(3, 3, 0);
    learner.Results[3][3][0] = {1.f, 1.f};
    learner.Results[0][3][0] = {1.f, 1.f};
    float count = 0.f;
    return baseline == .25f && learner.Risk(3, 3, 0, &count) > baseline
        && count == 1.f && learner.Risk(3, 3, 1) == baseline
        && learner.Risk(4, 3, 1) == baseline;
}
static_assert(Profile_Personal_Evidence_Is_Immediate(), "One personal profile outcome acts without eight-shot gating or double counting.");

constexpr bool Profile_Prior_Is_Bounded()
{
    Anti_Aim_Adaptive learner;
    learner.Results[0][3][0] = {1000.f, 1000.f};
    float count = 0.f;
    const float risk = learner.Risk(3, 3, 0, &count);
    return count == 4.f && risk > .25f && risk < 1.f;
}
static_assert(Profile_Prior_Is_Bounded(), "Large pooled histories cannot swamp a new opponent's personal feedback.");
