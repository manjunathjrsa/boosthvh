// Compile-only checks: the compiler evaluates these contracts; no executable is run.
#include "../src/aim/Combat_Delivery.hpp"
#include "../src/aim/Combat_Angles.hpp"
#include "../src/anti_aim/Anti_Aim_Adaptive.hpp"
#include "../src/aim/Weapon_Aim_Policy.hpp"
#include "../src/aim/Boost_Combat_Policy.hpp"

constexpr bool Resolver_Ordering()
{
    Combat_Resolver_Feedback feedback;
    feedback.Fired(100, 1, 2);
    if (!feedback.Can_Roll_Back(100, 1, 2)) return false;
    feedback.Fired(101, 1, 2); // Same angle index, distinct attempt.
    if (feedback.Can_Roll_Back(100, 1, 2)) return false;
    if (!feedback.Promote(101, 1, 2) || feedback.Promote(100, 1, 2)) return false;
    if (!feedback.Promote(101, 1, 2)) return false; // Hurt followed by kill.
    if (feedback.Can_Roll_Back(101, 1, 2)) return false;
    feedback.Fired(102, 1, 2);
    if (!feedback.Can_Roll_Back(102, 1, 2)) return false;
    if (feedback.Can_Roll_Back(102, 2, 2) || feedback.Can_Roll_Back(102, 1, 3)) return false;
    feedback.Fired(1, 2, 3);
    return feedback.Can_Roll_Back(1, 2, 3) && feedback.Promote(1, 2, 3);
}
constexpr bool Resolver_Wrap()
{
    Combat_Resolver_Feedback feedback;
    feedback.Fired(0xfffffffeu, 1, 1);
    if (!feedback.Promote(0xfffffffeu, 1, 1)) return false;
    feedback.Fired(1, 1, 1);
    if (!feedback.Promote(1, 1, 1)) return false;
    return !feedback.Promote(0xfffffffeu, 1, 1);
}
constexpr bool Held_Base()
{
    Anti_Aim_Group_Base base{};
    float yaw = 170.f, offset = 205.f;
    base.Apply(10, 0, false, yaw, offset);
    yaw = 0.f; offset = 0.f;
    if (!base.Read(11, 1, yaw, offset) || yaw != 170.f || offset != 205.f) return false;
    base.Apply(11, 1, false, yaw, offset);
    if (!base.Read(12, 2, yaw, offset)) return false;
    base.Apply(12, 2, true, yaw, offset);
    if (base.Read(13, 0, yaw, offset)) return false;
    base.Apply(13, 0, false, yaw, offset);
    return !base.Read(18, 5, yaw, offset); // Gap starts a fresh reference.
}
constexpr Defense_Context Packet(float time, int arm)
{
    Defense_Context context;
    context.Time = time;
    context.Pattern_Arm = arm;
    context.Condition = 1;
    context.Anti_Aim = true;
    context.Choked = context.Desync_Commands = 5;
    return context;
}
constexpr bool Pattern_Attribution(bool firing, bool incomplete)
{
    Defense_History history;
    history.Record_Context(Packet(10.f, 0));
    auto second = Packet(10.09f, 1);
    second.Firing = firing;
    if (incomplete) second.Desync_Commands = 2; // Choke also contained earlier shot/use commands.
    history.Record_Context(second);
    Anti_Aim_Pattern_Feedback feedback;
    feedback.Capture(history, 10.15f);
    if (feedback.Weight[1][0] < .49f || feedback.Weight[1][0] > .51f) return false;
    if (firing || incomplete)
        return feedback.Weight[1][1] == 0.f && feedback.Known > .49f && feedback.Known < .51f;
    if (feedback.Weight[1][1] < .49f || feedback.Weight[1][1] > .51f || feedback.Known < .99f) return false;
    Anti_Aim_Adaptive learner;
    learner.Observe(7, feedback, true);
    for (int arm = 0; arm < 2; ++arm)
    {
        const auto& personal = learner.Results[7][1][arm];
        const auto& pool = learner.Results[0][1][arm];
        if (personal.Shots != personal.Heads || personal.Shots != pool.Shots || pool.Shots != pool.Heads) return false;
    }
    if (learner.Results[8][1][0].Shots != 0.f) return false;
    feedback.Capture(history, 20.f);
    if (feedback.Known != 0.f) return false;
    history.Record_Context(Packet(1.f, 2)); // Rewind discards the old epoch.
    feedback.Capture(history, 10.15f);
    return feedback.Known == 0.f;
}

static_assert(Resolver_Ordering(), "Old attempts cannot restore or replace newer successful resolver feedback");
static_assert(Resolver_Wrap(), "Resolver serial comparisons survive unsigned wrap");
static_assert(Combat_Resolver_Context_Matches(3, 3, 1, 1));
static_assert(!Combat_Resolver_Context_Matches(3, 4, 1, 1));
static_assert(!Combat_Resolver_Context_Matches(3, 3, 1, 2));
static_assert(Held_Base(), "Held anti-aim bases are reused only in the same uninterrupted packet group");
static_assert(Pattern_Attribution(false, false), "Uncertain packet timing divides head and exposure mass together");
static_assert(Pattern_Attribution(true, false), "Firing packets provide no adaptive pattern evidence");
static_assert(Pattern_Attribution(false, true), "Interrupted two-command sequences provide no pattern evidence");

constexpr bool Recent_Pitch_Recovery()
{
    Combat_Pitch_Evidence evidence;
    for (int hit = 0; hit < 20; ++hit) evidence.Observe(true);
    if (evidence.Samples != 6 || evidence.Heads() != 6 || evidence.Change_Pitch()) return false;
    evidence.Observe(false);
    if (evidence.Change_Pitch()) return false; // One body intersection is not a pitch diagnosis.
    for (int hit = 0; hit < 4; ++hit) evidence.Observe(false);
    if (!evidence.Change_Pitch() || evidence.Heads() != 1 || evidence.Bodies() != 5) return false;
    evidence = {};
    evidence.Observe(false); evidence.Observe(false);
    if (evidence.Change_Pitch()) return false;
    evidence.Observe(false);
    return evidence.Change_Pitch() && evidence.Bodies() == 3;
}
constexpr bool Recovery_Probe_Scheduling()
{
    Combat_Probe_History history;
    if (history.Uses(0) != 0 || history.Uses(1) != 0) return false;
    history.Record(1);
    if (history.Score(.25f, 0.f, 0.f, 1) >= history.Score(.25f, 0.f, 0.f, 2)) return false;
    if (history.Score(.25f, 1.f, 0.f, 2) >= history.Score(.25f, 0.f, 0.f, 2)) return false;
    for (int i = 0; i < 8; ++i) history.Record(2);
    if (history.Uses(1) != 0 || history.Uses(2) != 8) return false;
    return history.Score(.25f, 0.f, 0.f, 1) > history.Score(.25f, 0.f, 0.f, 2);
}
static_assert(Recent_Pitch_Recovery(), "Old successes cannot suppress recovery after five recent body contacts");
static_assert(Recovery_Probe_Scheduling(), "Recent probe use diversifies recovery without changing angle evidence");
static_assert(Defense_Body_Damage_Counts(true, 1));
static_assert(Defense_Body_Damage_Counts(true, 0, 22), "Observed health damage grades defense immediately");
static_assert(!Defense_Body_Damage_Counts(true, 0, 0), "Unknown body damage is not invented");
static_assert(Defense_Body_Damage_Counts(true, 2), "Forced head aiming does not conceal observed server body damage");
static_assert(Defense_Failed(false, true, true, false), "A fatal body shot is always a failed defense");
static_assert(Defense_Failed(false, false, true, true));
static_assert(!Defense_Failed(false, false, true, false));

constexpr bool Recent_Damage_Threat()
{
    Combat_Threat_State threat;
    if (threat.Recent(0, 0.f)) return false;
    threat.Observe(5, 10.f);
    if (!threat.Recent(5, 10.5f) || threat.Recent(1, 10.5f)) return false;
    if (threat.Recent(5, 9.f) || threat.Recent(5, 11.01f)) return false;
    threat.Observe(1, 10.75f);
    return !threat.Recent(5, 10.8f) && threat.Recent(1, 10.8f);
}
constexpr bool Completed_Exposure()
{
    auto context = Packet(10.f, -1);
    context.Speed = 200.f;
    context.Exposure_Arm = 0;
    context.Choked = 4;
    if (!Defense_Exposure_Eligible(context)) return false;
    context.Firing = true;
    if (Defense_Exposure_Eligible(context)) return false;
    context.Firing = false;
    context.Choked = 5;
    if (Defense_Exposure_Eligible(context)) return false;
    context.Exposure_Arm = 1;
    context.Desync_Commands = 2;
    if (Defense_Exposure_Eligible(context)) return false;
    context.Desync_Commands = 3;
    context.Speed = 300.f;
    if (Defense_Exposure_Eligible(context)) return false;
    context.Speed = 200.f;
    context.Send_Distance = 65.f;
    return !Defense_Exposure_Eligible(context);
}
constexpr bool Exposure_Timing_Mass()
{
    Defense_History history;
    auto packet = Packet(10.f, -1);
    packet.Speed = 200.f; packet.Exposure_Arm = 0; packet.Choked = 4;
    history.Record_Context(packet);
    packet.Time = 10.09f; packet.Exposure_Arm = 1; packet.Choked = 5;
    history.Record_Context(packet);
    Anti_Aim_Pattern_Feedback feedback;
    feedback.Capture_Exposure(history, 10.15f);
    if (feedback.Known < .99f || feedback.Weight[1][0] < .49f || feedback.Weight[1][0] > .51f) return false;
    if (feedback.Weight[1][1] < .49f || feedback.Weight[1][1] > .51f) return false;
    Anti_Aim_Adaptive learner;
    learner.Observe(7, feedback, true);
    return learner.Results[7][1][0].Shots == learner.Results[7][1][0].Heads
        && learner.Results[7][1][1].Shots == learner.Results[0][1][1].Shots;
}
constexpr Weapon_Aim_Result Body_Only_Result{0.f, 0.f, 8.f, 800.f, 0};
static_assert(Recent_Damage_Threat(), "Only recent actual damage creates an expiring target preference");
static_assert(Completed_Exposure(), "Only completed, non-firing, slow and intact groups train exposure length");
static_assert(Exposure_Timing_Mass(), "Exposure outcomes retain timing uncertainty and matched denominators");
static_assert(Weapon_Aim_Target_Value(Body_Only_Result, true, 100, 500.f)
    == Weapon_Aim_Target_Value(Weapon_Aim_Result{}, true, 100, 500.f), "Disabled body outcomes cannot alter head-only ranking");
static_assert(Weapon_Aim_Target_Value(Body_Only_Result, false, 100, 500.f)
    > Weapon_Aim_Target_Value(Body_Only_Result, true, 100, 500.f));
static_assert(Boost_Combat_Policy::Record_Score_Weighted(2.f, 0.f, 0, 0, 1.f)
    > Boost_Combat_Policy::Record_Score_Weighted(3.f, 0.f, 0, 0, .6f), "A robust head center beats a marginal high point even when cross-yaw coverage is disabled");
static_assert(Boost_Combat_Policy::Record_Score_Weighted(3.f, 1.f, 1, 0, 1.f)
    < Boost_Combat_Policy::Record_Score_Weighted(2.f, 0.f, 0, 0, 1.f), "Margin cannot overcome the newest-record preference");

constexpr bool Confirmed_Head_Damage()
{
    Weapon_Aim_Result result;
    result.Observe(false, 28.f, false, false);
    if (result.Head_Damage != 28.f || result.Head_Contact_Damage != 0.f) return false;
    const float chest_rank = Weapon_Aim_Target_Value(result, true, 100, 500.f);
    result.Observe(false, 80.f, true, false);
    if (result.Head_Damage != 108.f || result.Head_Contact_Damage != 80.f) return false;
    if (Weapon_Aim_Target_Value(result, true, 100, 500.f) <= chest_rank) return false;
    for (int shot = 0; shot < 100; ++shot) result.Observe(false, 100.f, true, false);
    return result.Head_Shots <= 30.f && result.Head_Contact_Damage <= result.Head_Damage
        && result.Head_Contact_Damage <= 100.f * result.Head_Shots;
}
static_assert(Confirmed_Head_Damage(), "Head-only ranking rewards confirmed heads and ages damage with its attempts");

constexpr bool Head_First_Equivalence()
{
    // All 1,728 combinations of head/body/invalid groups and missed/near/tied/far
    // distances for three boxes, compared with the original ordered sweep.
    for (int kinds = 0; kinds < 27; ++kinds)
    for (int hits = 0; hits < 64; ++hits)
    {
        int group[3]{}; float enter[3]{};
        int encoded_group = kinds, encoded_hit = hits;
        float nearest = 1e30f; int first = -1;
        for (int index = 0; index < 3; ++index)
        {
            const int type = encoded_group % 3; encoded_group /= 3;
            group[index] = type == 0 ? -1 : type;
            enter[index] = (float)(encoded_hit % 4) - 1.f; encoded_hit /= 4;
            if (group[index] != -1 && enter[index] >= 0.f && enter[index] < nearest)
            { first = group[index]; nearest = enter[index]; }
        }
        float distance = -1.f;
        const bool head = Combat_Head_First(3, [&](int index) { return group[index]; },
            [&](int index) { return enter[index]; }, distance);
        if (head != (first == 1) || (head && distance != nearest)) return false;
    }
    return true;
}
constexpr bool Head_Miss_Work()
{
    int intersections = 0; float distance = -1.f;
    const bool head = Combat_Head_First(8, [](int index) { return index == 3 ? 1 : 2; },
        [&](int index) { ++intersections; return index == 3 ? -1.f : 1.f; }, distance);
    return !head && intersections == 1;
}
constexpr bool Spread_Query_Once()
{
    int queries = 0;
    Combat_Command_Spread_Sample first;
    if (first.Get([&]() { ++queries; return .25f; }) != .25f) return false;
    if (first.Get([&]() { ++queries; return .5f; }) != .25f || queries != 1) return false;
    Combat_Command_Spread_Sample next;
    if (next.Get([&]() { ++queries; return .5f; }) != .5f || queries != 2) return false;
    Combat_Command_Spread_Sample failed;
    failed.Get([&]() { ++queries; return -1.f; });
    failed.Get([&]() { ++queries; return .5f; });
    return queries == 3 && failed.Value == -1.f;
}
static_assert(Head_First_Equivalence(), "Early head testing preserves nearest-hitbox and exact-tie classification");
static_assert(Head_Miss_Work(), "A head miss skips every body intersection");
static_assert(Spread_Query_Once(), "Spread is sampled at most once per command, including failed samples");
static_assert(Combat_Scan_Over_Budget(.5, 0.f, true, 4.1), "Disabling the ordinary limit cannot disable the burst budget");
static_assert(!Combat_Scan_Over_Budget(20., 0.f, false, 0.));
static_assert(!Combat_Scan_Over_Budget(2., 2.f, false, 0.));
static_assert(Combat_Scan_Over_Budget(2.01, 2.f, false, 0.));
static_assert(Combat_Confirmation_Limit(.6f, .09f, .01f, 1, true) < .111f
    && Combat_Confirmation_Limit(.6f, .09f, .01f, 1, true) > .109f);
static_assert(Combat_Confirmation_Limit(.6f, 0.f, .01f, 1, false) == .6f);
static_assert(Combat_Confirmation_Limit(.05f, .15f, .01f, 1, true) == .05f,
    "A known cycle never adds to the existing confirmation deadline");

constexpr bool Submitted_Defense_State()
{
    Defense_Submission_History pending;
    Defense_Context out;
    auto context = Packet(10.f, 1);
    context.Origin[0] = 33.f;
    pending.Stage(10, context);
    if (!pending.Submit(10, 11, 10.08f, out) || out.Time != 10.08f || out.Origin[0] != 33.f) return false;
    if (pending.Submit(10, 11, 10.09f, out)) return false;
    pending.Stage(11, context);
    if (pending.Submit(10, 13, 10.1f, out)) return false; // Missing final command must not borrow an earlier pose.
    if (pending.Submit(10, 12, 9.f, out) || pending.Submit(10, 12, 12.f, out)) return false;
    pending.Reset();
    if (pending.Submit(10, 12, 10.1f, out)) return false;
    pending.Stage(10, context); pending.Stage(100, context);
    if (pending.Submit(10, 11, 10.1f, out)) return false; // Ring overwrite.
    pending.Stage(0xffffffffu, context);
    return pending.Submit(0xfffffffeu, 0, 10.1f, out) && out.Pattern_Arm == 1;
}
static_assert(Submitted_Defense_State(), "Defensive feedback uses submitted command/time, never an unsent or expired pose");
static_assert(Boost_Combat_Policy::Confirmed_Head_Record_Contact(true, 0, false, false, false, 14, 2));
static_assert(!Boost_Combat_Policy::Confirmed_Head_Record_Contact(true, 1, false, false, false, 14, 2));
static_assert(!Boost_Combat_Policy::Confirmed_Head_Record_Contact(true, 0, true, false, false, 14, 2));
static_assert(!Boost_Combat_Policy::Confirmed_Head_Record_Contact(true, 0, false, true, false, 14, 2));
static_assert(!Boost_Combat_Policy::Confirmed_Head_Record_Contact(true, 0, false, false, true, 14, 2));
static_assert(!Boost_Combat_Policy::Confirmed_Head_Record_Contact(true, 0, false, false, false, 0, 2));
static_assert(Boost_Combat_Policy::Resolver_Feedback_Relevant(false, false, Boost_Combat_Policy::Miss_Penetration, true, 2, 5, true));
static_assert(!Boost_Combat_Policy::Resolver_Feedback_Relevant(false, false, Boost_Combat_Policy::Miss_Penetration, true, 2, 5));
static_assert(!Boost_Combat_Policy::Resolver_Feedback_Relevant(false, false, Boost_Combat_Policy::Miss_Penetration, true, 5, 5, true));
static_assert(!Boost_Combat_Policy::Resolver_Feedback_Relevant(true, false, Boost_Combat_Policy::Miss_Penetration, true, 2, 5, true));
static_assert(Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 2, true));
static_assert(!Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 2));
static_assert(!Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 4, true));
static_assert(Combat_Fast_Command_Rate(.01f) == 100);
static_assert(Combat_Fast_Command_Rate(1.f / 64.f) == 64);
static_assert(Combat_Fast_Command_Rate(0.f) == 0);
static_assert(Combat_Fast_Command_Rate(.2f) == 0);
static_assert(Combat_Fast_Command_Rate(1e-30f) == 128);

// v7.6.19 pitch arm trial: the logged case (received pitch ~31% contacts, -90 ~9%) must return to the received pitch.
constexpr Combat_Pitch_Trial Pitch_Trial_Base(int shots, int contacts)
{
    Combat_Pitch_Trial trial;
    for (int shot = 0; shot < shots; ++shot) trial.Observe_Base(shot < contacts);
    trial.Begin();
    return trial;
}
constexpr bool Pitch_Trial_Reverts_Misses()
{
    auto trial = Pitch_Trial_Base(16, 5);
    for (int shot = 0; shot < 5; ++shot) { trial.Observe_Trial(false, false); if (trial.Revert()) return false; }
    trial.Observe_Trial(false, false);
    return trial.Revert(); // Six registered misses: well under 60% of the received pitch's rate.
}
static_assert(Pitch_Trial_Reverts_Misses(), "An arm that turns contacts into misses is abandoned after six shots");
constexpr bool Pitch_Trial_Keeps_Head()
{
    auto trial = Pitch_Trial_Base(16, 5);
    trial.Observe_Trial(true, true);
    for (int shot = 0; shot < 11; ++shot) trial.Observe_Trial(false, false);
    return !trial.Revert();
}
static_assert(Pitch_Trial_Keeps_Head(), "A head contact keeps the tried arm");
constexpr bool Pitch_Trial_Old_Head_Expires()
{
    auto trial = Pitch_Trial_Base(16, 5);
    trial.Observe_Trial(true, true);
    for (int shot = 0; shot < 23; ++shot) trial.Observe_Trial(false, false);
    if (trial.Revert() || trial.Heads != 1) return false;
    trial.Observe_Trial(false, false);
    return trial.Shots == 24 && trial.Contacts == 0 && trial.Heads == 0 && trial.Revert();
}
static_assert(Pitch_Trial_Old_Head_Expires(), "A head followed by 24 misses cannot keep a failing trial alive");
static_assert(Combat_Pitch_Next_Arm(88.99f, 0) == 1);
static_assert(Combat_Pitch_Next_Arm(88.99f, 1) == 0, "Return to the baseline instead of trying its duplicate +90 pose");
static_assert(Combat_Pitch_Next_Arm(-88.99f, 0) == 2);
static_assert(Combat_Pitch_Next_Arm(-88.99f, 2) == 0);
static_assert(Combat_Pitch_Next_Arm(0.f, 0) == 1);
static_assert(Combat_Pitch_Next_Arm(0.f, 1) == 2);
static_assert(Combat_Pitch_Next_Arm(0.f, 2) == 0);
constexpr bool Pitch_Trial_Keeps_Comparable()
{
    auto trial = Pitch_Trial_Base(16, 5);
    for (int shot = 0; shot < 6; ++shot) trial.Observe_Trial(shot < 2, false);
    return !trial.Revert(); // 2 of 6 contacts is comparable to 5 of 16.
}
static_assert(Pitch_Trial_Keeps_Comparable(), "An arm reaching him as often as the received pitch is kept");
constexpr bool Pitch_Trial_Lock_Escalates()
{
    Combat_Pitch_Trial trial;
    trial.Fail(); if (trial.Locked != 20) return false;
    trial.Fail(); if (trial.Locked != 40) return false;
    trial.Fail(); if (trial.Locked != 80) return false;
    trial.Fail(); if (trial.Locked != 80 || trial.Shots != 0) return false;
    for (int shot = 0; shot < 80; ++shot) trial.Tick();
    return trial.Locked == 0;
}
static_assert(Pitch_Trial_Lock_Escalates(), "Failed arms wait 20, 40, then 80 registered shots");
constexpr bool Pitch_Trial_Base_Decays()
{
    Combat_Pitch_Trial trial;
    for (int shot = 0; shot < 100; ++shot) trial.Observe_Base(true);
    return trial.Base_Shots <= 25.f && trial.Base_Rate() > .9f;
}
static_assert(Pitch_Trial_Base_Decays(), "The received pitch's rate follows recent shots");
static_assert(Pitch_Slot_Count == 8);
constexpr bool Submission_Staging_Window()
{
    Defense_Submission_History pending;
    if (pending.Staging(1.f)) return false;
    auto context = Packet(10.f, 1);
    pending.Stage(5, context);
    if (!pending.Staging(10.2f) || pending.Staging(10.6f) || pending.Staging(9.f)) return false;
    pending.Reset();
    return !pending.Staging(10.2f);
}
static_assert(Submission_Staging_Window(), "Unmatched submissions count only while commands are being staged");

// v7.6.24 record maintenance: the aimed target first, then longest waiting, then least recently built (ties in list order).
constexpr bool Record_Order_Aimed_First()
{
    const float built[5] = {5.f, 1.f, 9.f, 0.f, 1.f};
    int order[64]{};
    const int count = Combat_Record_Order(5, 0, [](int) { return 0; }, [&](int index) { return built[index]; }, order);
    return count == 5 && order[0] == 0 && order[1] == 3 && order[2] == 1 && order[3] == 4 && order[4] == 2;
}
static_assert(Record_Order_Aimed_First(), "The aimed target is built first, then the least recently built");
constexpr bool Record_Order_Skipped_Leads()
{
    // Targets 1 and 2 were built last command, 3 and 4 were skipped by the budget once.
    const float built[5] = {10.f, 10.f, 10.f, 4.f, 6.f};
    const int waited[5] = {0, 0, 0, 1, 1};
    int order[64]{};
    Combat_Record_Order(5, 0, [&](int index) { return waited[index]; }, [&](int index) { return built[index]; }, order);
    return order[0] == 0 && order[1] == 3 && order[2] == 4;
}
static_assert(Record_Order_Skipped_Leads(), "A target the budget skipped leads the next command after the aimed one");
constexpr bool Record_Order_Bounds()
{
    int order[64]{};
    const auto none = [](int) { return 0; };
    if (Combat_Record_Order(0, 0, none, [](int) { return 0.f; }, order) != 0) return false;
    if (Combat_Record_Order(1, 0, none, [](int) { return 0.f; }, order) != 1 || order[0] != 0) return false;
    if (Combat_Record_Order(3, 7, none, [](int) { return 0.f; }, order) != 3 || order[0] != 0) return false;
    if (Combat_Record_Aimed(0, [](int) { return true; }) != 0) return false;
    return Combat_Record_Order(70, 0, none, [](int index) { return static_cast<float>(-index); }, order) == 64
        && order[0] == 0 && order[1] == 63;
}
static_assert(Record_Order_Bounds(), "Record order handles empty, single, out-of-range and oversized lists");
constexpr bool Record_Order_First_Valid()
{
    // List index 0 is outside the record window (the aimbot skips it); index 2 is what it scans first.
    const bool valid[4] = {false, false, true, true};
    const bool invalid[3] = {};
    const float built[4] = {1.f, 2.f, 3.f, 0.f};
    const int aimed = Combat_Record_Aimed(4, [&](int index) { return valid[index]; });
    if (aimed != 2 || Combat_Record_Aimed(3, [&](int index) { return invalid[index]; }) != 0) return false;
    int order[64]{};
    Combat_Record_Order(4, aimed, [](int) { return 0; }, [&](int index) { return built[index]; }, order);
    return order[0] == 2 && order[1] == 3 && order[2] == 0 && order[3] == 1;
}
static_assert(Record_Order_First_Valid(), "The budget's guaranteed build goes to the first valid target, not list index 0");
constexpr bool Record_Order_Waiting_Swap()
{
    const float built[3] = {9.f, 1.f, 2.f};
    int order[64]{};
    // Target 1 has waited two commands and the aimed one was built last command: 1 takes the first visit.
    const int long_wait[3] = {0, 2, 1};
    Combat_Record_Order(3, 0, [&](int index) { return long_wait[index]; }, [&](int index) { return built[index]; }, order);
    if (order[0] != 1 || order[1] != 0 || order[2] != 2) return false;
    // The aimed one was left waiting last command: it keeps the first visit.
    const int both_wait[3] = {1, 3, 0};
    Combat_Record_Order(3, 0, [&](int index) { return both_wait[index]; }, [&](int index) { return built[index]; }, order);
    if (order[0] != 0 || order[1] != 1) return false;
    // One command of waiting is not enough to displace it.
    const int short_wait[3] = {0, 1, 1};
    Combat_Record_Order(3, 0, [&](int index) { return short_wait[index]; }, [&](int index) { return built[index]; }, order);
    return order[0] == 0 && order[1] == 1 && order[2] == 2;
}
static_assert(Record_Order_Waiting_Swap(), "A target waiting two commands takes the guaranteed build from a freshly built aimed target");
constexpr bool Record_Order_Overload_Shares()
{
    // Three targets with a new update every command, and each build alone overruns the budget: only the first
    // visit is built. With the first visit pinned to the aimed target this was 100 / 0 / 0.
    int waited[3]{}, builds[3]{}, longest = 0;
    float built[3]{};
    for (int command = 1; command <= 100; ++command)
    {
        int order[64]{};
        const int count = Combat_Record_Order(3, 0, [&](int index) { return waited[index]; },
            [&](int index) { return built[index]; }, order);
        for (int visit = 0; visit < count; ++visit)
        {
            const int target = order[visit];
            if (visit == 0) { ++builds[target]; built[target] = static_cast<float>(command); waited[target] = 0; }
            else { ++waited[target]; longest = waited[target] > longest ? waited[target] : longest; }
        }
    }
    return builds[0] >= 50 && builds[1] >= 24 && builds[2] >= 24 && builds[0] + builds[1] + builds[2] == 100 && longest <= 4;
}
static_assert(Record_Order_Overload_Shares(), "An overrunning build keeps the aimed target at half the commands and starves no one");

// v7.6.24 pitch slots: a new value never takes a slot with a learned arm while an unlearned one exists.
constexpr bool Pitch_Replace_Keeps_Learned()
{
    const int seen[4] = {5, 2, 9, 3};
    const bool learned[4] = {false, true, false, false};
    const bool none[4] = {};
    const bool all[4] = {true, true, true, true};
    if (Combat_Pitch_Replace(4, [&](int i) { return seen[i]; }, [&](int i) { return learned[i]; }) != 3) return false;
    if (Combat_Pitch_Replace(4, [&](int i) { return seen[i]; }, [&](int i) { return none[i]; }) != 1) return false;
    if (Combat_Pitch_Replace(4, [&](int i) { return seen[i]; }, [&](int i) { return all[i]; }) != 1) return false;
    const int fresh[4] = {4, 0, 0, 7};
    return Combat_Pitch_Replace(4, [&](int i) { return fresh[i]; }, [&](int i) { return none[i]; }) == 1;
}
static_assert(Pitch_Replace_Keeps_Learned(), "Learned pitch slots survive new values; unused slots go first");

// v7.6.24 enemy fire summary: one line per enemy per 10 s.
constexpr bool Fire_Cadence_Summary()
{
    Combat_Fire_Cadence cadence;
    cadence.Observe(-1.f);
    if (!cadence.Due(5.f)) return false; // The first event is reported at once.
    cadence.Logged(5.f);
    cadence.Observe(150.f); cadence.Observe(0.f); cadence.Observe(100.f);
    if (cadence.Due(9.f)) return false; // Inside the 10 s window.
    if (!cadence.Due(15.f) || cadence.Events != 3 || cadence.Spaced != 2 || cadence.Batched != 1) return false;
    if (cadence.Gap_Min != 100.f || cadence.Mean() != 125.f) return false;
    cadence.Logged(15.f);
    if (cadence.Events != 0 || cadence.Due(16.f)) return false;
    cadence.Observe(50.f);
    return cadence.Due(-30.f); // A clock rewind reports instead of waiting.
}
static_assert(Fire_Cadence_Summary(), "Enemy fire events are summarized per 10 s window");
