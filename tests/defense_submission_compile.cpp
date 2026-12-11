// Compile-time regression checks; no game, simulator, or test executable runs.
#include "../src/anti_aim/Defense_History.hpp"

constexpr bool Submit_Final_Command_Only()
{
    Defense_Submission_History pending;
    Defense_Context first, last, submitted;
    first.Anti_Aim = true; first.Pattern_Arm = 2; first.Time = 1.f;
    last.Firing = true; last.Time = 1.01f;
    const float a[3] = {1.f, 2.f, 3.f}, b[3] = {8.f, 9.f, 10.f};
    float origin[3];
    pending.Stage(20, first, a);
    pending.Stage(21, last, b);
    if (!pending.Submit(20, 22, 1.1f, submitted, origin)) return false;
    return submitted.Firing && !submitted.Anti_Aim && submitted.Pattern_Arm == -1
        && submitted.Time == 1.1f && submitted.Input_Command == 21u && origin[0] == 8.f && origin[2] == 10.f
        && !pending.Submit(20, 21, 1.2f, submitted, origin)
        && !pending.Submit(20, 22, 1.2f, submitted, origin);
}
static_assert(Submit_Final_Command_Only(), "Commit the final serialized input; consume earlier/backup inputs.");

constexpr bool Missing_Final_Is_Unknown()
{
    Defense_Submission_History pending;
    Defense_Context staged, submitted;
    staged.Anti_Aim = true; staged.Pattern_Arm = 3;
    const float at[3] = {4.f, 5.f, 6.f};
    float origin[3];
    pending.Stage(40, staged, at);
    if (pending.Submit(40, 42, 2.f, submitted, origin)) return false;
    return !submitted.Anti_Aim && submitted.Pattern_Arm == -1
        && submitted.Desync_Side == -1 && submitted.Time == 2.f
        && origin[0] == 0.f && !pending.Submit(40, 41, 2.1f, submitted, origin);
}
static_assert(Missing_Final_Is_Unknown(), "Never replace a missing final input with an earlier anti-aim state.");

constexpr bool Failed_Serialization_Does_Not_Commit()
{
    Defense_Submission_History pending;
    Defense_History submitted_history;
    Defense_Context staged, out;
    staged.Anti_Aim = true;
    staged.Pattern_Arm = 1;
    staged.Time = 1.f;
    const float at[3] = {3.f, 4.f, 5.f};
    float origin[3];
    pending.Stage(7, staged, at);
    if (submitted_history.Find(1.05f, out)) return false;
    // A failed serializer returns before Submit. A later successful packet
    // commits at its submission time, never back at the generation timestamp.
    if (!pending.Submit(7, 8, 1.2f, out, origin)) return false;
    submitted_history.Record_Context(out);
    return !submitted_history.Find(1.19f, out)
        && submitted_history.Find(1.21f, out) && out.Anti_Aim && out.Pattern_Arm == 1;
}
static_assert(Failed_Serialization_Does_Not_Commit(), "Generation and failed serialization cannot create packet evidence.");

constexpr bool Unknown_Submission_Ends_Known_Interval()
{
    Defense_History history;
    Defense_Context known, unknown, found;
    known.Time = 1.f; known.Anti_Aim = true; known.Desync_Side = 1;
    unknown.Time = 1.125f;
    history.Record_Context(known);
    history.Record_Context(unknown);
    float known_mass = 0.f, unknown_mass = 0.f;
    history.Visit(1.f, 1.25f, [&](const Defense_Context& context, float weight)
    {
        if (context.Anti_Aim) known_mass += weight;
        else unknown_mass += weight;
    });
    return known_mass == .5f && unknown_mass == .5f
        && history.Find(1.2f, found) && !found.Anti_Aim && found.Desync_Side == -1;
}
static_assert(Unknown_Submission_Ends_Known_Interval(), "Unknown packets must not inherit old defensive coverage.");

constexpr bool Ring_And_Command_Wrap()
{
    Defense_Submission_History pending;
    Defense_Context staged, out;
    staged.Anti_Aim = true; staged.Pattern_Arm = 2;
    const float at[3] = {1.f, 2.f, 3.f};
    float origin[3];
    pending.Stage(1, staged, at);
    pending.Stage(257, staged, at);
    if (pending.Submit(1, 2, 1.f, out, origin)) return false;
    if (!pending.Submit(257, 258, 1.f, out, origin) || out.Pattern_Arm != 2) return false;
    pending.Stage(~0u, staged, at);
    pending.Stage(0u, staged, at);
    if (!pending.Submit(~0u, 1u, 2.f, out, origin)) return false;
    return out.Anti_Aim && !pending.Submit(~0u, 0u, 2.f, out, origin);
}
static_assert(Ring_And_Command_Wrap(), "Keep full input identity across ring collisions and unsigned wrap.");

constexpr bool Reset_And_Invalid_Ranges()
{
    Defense_Submission_History pending;
    Defense_Context staged, out;
    const float at[3] = {};
    float origin[3];
    pending.Stage(10, staged, at);
    if (pending.Submit(10, 10, 1.f, out, origin)
        || pending.Submit(0, 23, 1.f, out, origin)) return false;
    pending.Reset();
    return !pending.Submit(10, 11, 1.f, out, origin);
}
static_assert(Reset_And_Invalid_Ranges(), "Spawn/session resets discard staged commands; packet bounds are checked.");

constexpr bool Reconnect_Reset_Is_Isolated()
{
    float evidence[65][4]{};
    evidence[0][0] = 30.f;
    evidence[3][0] = 10.f; evidence[3][3] = 2.f;
    evidence[4][0] = 7.f;
    if (!Defense_Reset_Enemy_Row(evidence, 3)) return false;
    if (Defense_Reset_Enemy_Row(evidence, 0) || Defense_Reset_Enemy_Row(evidence, -1)
        || Defense_Reset_Enemy_Row(evidence, 65)) return false;
    return evidence[0][0] == 30.f && evidence[3][0] == 0.f
        && evidence[3][3] == 0.f && evidence[4][0] == 7.f;
}
static_assert(Reconnect_Reset_Is_Isolated(), "Reconnect resets preserve the pool and unrelated opponent slots.");
