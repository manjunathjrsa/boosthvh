#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// Classic anti-aim (Anti_Aim_Classic 1, default since v7.6.1-r5), ported from the old Segregation source
// (Segregation-master old, Copy_User_Command.hpp). Everything here is engine-free so tests/anti_aim_classic.cpp can
// compare it with that code line for line; Anti_Aim.hpp picks the target and Copy_Command.hpp / Fakelag.hpp call it.
//
// What the old source does, and what this mode does:
//   - faces the highest-priority, then nearest, enemy the server sends (origin to origin); the old source had no
//     anti-aim while none is sent (r6: with Anti_Aim_Always 1 the last one faced for 10 s, then the view);
//   - pitch Angle_X (91);
//   - choked commands: that direction + First_Choked_Angle_Y (46) on even command numbers, + Second_Choked_Angle_Y
//     (136) on odd ones; the sent command: + Angle_Y (-135);
//   - fakelag: always choke up to Minimum_Choked_Commands (2), then send once the origin before this command's
//     prediction is more than 64 units from the last sent origin (lag compensation broken), or at
//     Maximum_Choked_Commands (21). Standing still that is a 22-command group.
// None of the newer layers run in this mode: desync solver, anti-bruteforce states, pose break, yaw/desync
// patterns, side/state learners, freestanding, fake pitch, roll, micro-move, fake duck, choke caps and jitter.

struct Classic_Choke_Result
{
    bool Send = false;

    // The next command will be sent (the old source fired only on a choked command followed by a send; here it is
    // what Alternative 0 reads)
    bool Predicted_Send = false;
};

// Previous_Origin: before this command's prediction ran; Origin: after it. Networked: where the last sent command
// left me, updated with Origin when this command is sent.
//
// r8 Extra_Left (nullptr = the old source exactly): commands this group still chokes after it is past 64 units, drawn
// per group by the caller (Anti_Aim_Classic_Jitter). The old rule sends on the first command past 64 units, so at a
// given speed every packet group has the same length (9 commands at 730 u/s, 5 at 1280 u/s, 100 tick): a rhythm an
// enemy's packet predictor times exactly. tiktok in r7.1: 17 hits in 19 shots at me while I was fast, 10 in the head
// (52.6% of shots; 22.5% against the jittered pipeline). Never past Maximum.
//
// r12.9.17 Break_Margin (negative = the old source's rule): the old rule sends on the command after the one that
// passed 64 units (it tests the origin before this command's prediction), so every broken group froze me on the
// server one command longer than the break needs. Break_Margin >= 0 sends on the command whose own predicted end is
// more than 64 + Break_Margin units from the last sent origin. Log (13,564 classic shots): in the air at 800-1200 u/s
// a broken packet one command past the break took 3.1% head hits per shot, two commands past 8.6%.
//
// r12.9.29 Avoid_Length (negative = off): the length (commands choked before the send) of the packet group before this
// one. A send that would give the same length is held one command, so no two fast groups repeat even when the speed
// moved between the draw of Classic_Group_Extra at the group's start and the break (log, 12-09 sessions, group length
// predicted from the speed at the group's start: 41% exact, 85% within one command). Not past Maximum - 1.
inline Classic_Choke_Result Classic_Choke_Decide(int Choked, int Minimum, int Maximum, const float* Previous_Origin,
    const float* Origin, float* Networked, int* Extra_Left = nullptr, float Break_Margin = -1.f, int Avoid_Length = -1)
{
    const bool Exact = Break_Margin >= 0.f;
    const float Limit = Exact ? (64.f + Break_Margin) * (64.f + Break_Margin) : 4096.f;
    auto Far = [&](const float* At) -> bool
    {
        const float X = Networked[0] - At[0], Y = Networked[1] - At[1], Z = Networked[2] - At[2];
        return X * X + Y * Y + Z * Z > Limit;
    };
    // Exact: where the next command will end, at this command's displacement
    float Next[3];
    for (int Axis = 0; Axis != 3; ++Axis) Next[Axis] = Origin[Axis] + (Origin[Axis] - Previous_Origin[Axis]);

    auto Store = [&]() -> void
    {
        for (int Axis = 0; Axis != 3; ++Axis) Networked[Axis] = Origin[Axis];
    };

    Classic_Choke_Result Result;

    if (Choked < Minimum)
    {
        if (Choked + 1 == Minimum) Result.Predicted_Send = Choked + 1 < Maximum ? Far(Exact ? Next : Origin) : true;
        return Result;
    }

    if (Choked < Maximum)
    {
        Result.Send = Far(Exact ? Origin : Previous_Origin);
        if (Result.Send && Extra_Left != nullptr && *Extra_Left > 0 && Choked + 1 < Maximum)
        {
            // Past the break, but this group chokes a little longer
            *Extra_Left -= 1;
            Result.Send = false;
        }
        // The group would repeat the length of the one before: one command longer
        if (Result.Send && Avoid_Length >= 0 && Choked == Avoid_Length && Choked + 1 < Maximum) Result.Send = false;
        if (Result.Send) Store();
        const bool Extra_Pending = Extra_Left != nullptr && *Extra_Left > 0;
        // The next command would send a group of the length to avoid, and is held in turn
        const bool Next_Held = Avoid_Length >= 0 && Choked + 1 == Avoid_Length && Choked + 2 < Maximum;
        Result.Predicted_Send = Choked + 1 == Maximum ? true : Far(Exact ? Next : Origin) && !Extra_Pending && !Next_Held;
        // Exact can break on the last command before the cap: the next command starts a new group
        if (Exact && Result.Send) Result.Predicted_Send = Far(Next);
        return Result;
    }

    Store();
    Result.Send = true;
    return Result;
}

// r12 (Classic_Mid_Choke): when speed cannot cover 64 units within Maximum ticks (ground movement, slow air, or
// standing), choking 21 ticks leaves a frozen 220 ms hitbox with lagcomp intact. Use short jittered 4-7 tick groups
// instead; fast movement (>= ~305 u/s) retains the full 64-unit + jitter break.
inline int Classic_Mid_Choke_Cap(float Speed, float Interval, int Minimum, int Maximum, unsigned int Random_U32)
{
    Maximum = std::clamp(Maximum, 0, 21);
    Minimum = std::clamp(Minimum, 0, Maximum);
    if (Maximum <= 7 || Interval <= 0.f || Interval > 0.1f) return Maximum;
    const float Reachable = Speed * Interval * static_cast<float>(Maximum + 1);
    if (Reachable > 64.f) return Maximum;
    const int High = (std::min)(Maximum, (std::max)(Minimum, 7));
    const int Low = (std::min)(High, (std::max)(Minimum, 4));
    return Low + static_cast<int>(Random_U32 % static_cast<unsigned int>(High - Low + 1));
}

// 100-tick speed-gated choke cap: when current speed can break >64u cleanly inside Effective_Break
// (allowing up to 11 ticks from ~480 u/s up, instead of starving 500-928 u/s bhops intact at 58u),
// grant break + jitter headroom; hold truly slow speeds (<480 u/s) on 3-6 tick randomized cycles.
inline int Classic_Adaptive_Group_Cap(float Speed, float Interval, int Minimum, int Maximum, int Break_Limit, unsigned int Random_U32)
{
    const int Cap = std::clamp(Maximum, 1, 21);
    const int Min_Choke = std::clamp(Minimum, 1, Cap);
    if (Interval <= 0.f || Interval > 0.1f) return (std::min)(Cap, (std::max)(Min_Choke, 6));
    const int Needed = Speed > 1.f
        ? static_cast<int>(std::ceil(65.0f / (Speed * Interval)))
        : Cap + 1;
    const int Effective_Break = Speed >= 480.f
        ? std::clamp(Break_Limit, (std::min)(14, Cap), Cap)
        : std::clamp(Break_Limit, (std::min)(4, Cap), Cap);
    if (Needed <= Effective_Break)
    {
        return std::clamp(Needed + 2, Min_Choke, Cap);
    }
    const int High = (std::min)(Cap, (std::max)(Min_Choke, 6));
    const int Low = (std::min)(High, (std::max)(Min_Choke, 3));
    return Low + static_cast<int>(Random_U32 % static_cast<unsigned int>(High - Low + 1));
}

// Asymmetric wall-tucking & learned-side Sent_Yaw selector (relative to Classic_Base_Yaw):
// avoids random >180-deg Sent_Yaw swings that spoil FeetYaw convergence on short groups, while
// keeping back-diagonal shoulder angles and tucking behind walls when Anti_Aim_Hidden_Cover_Side triggers.
inline float Classic_Sent_Yaw_Choice(unsigned int Group_Index, int Cover_Side, bool Pitch_Down,
    float Configured_Sent, bool Adaptive_Yaw, bool Intact_Lagcomp, float Learned_Side, unsigned int Random_U32)
{
    const float Safe_Side = Learned_Side < 0.f ? -1.f : 1.f;
    if (!Adaptive_Yaw)
    {
        return Safe_Side * Configured_Sent;
    }
    if (Cover_Side != 0)
    {
        const float Sign = Cover_Side > 0 ? 1.f : -1.f;
        return Pitch_Down ? Sign * 115.f : Sign * -90.f;
    }
    if (Intact_Lagcomp)
    {
        static constexpr float Intact_Diagonals[4] = { 122.f, 130.f, 138.f, 146.f };
        return Safe_Side * Intact_Diagonals[(Group_Index + (Random_U32 >> 4)) & 3u];
    }
    static constexpr float Broken_Diagonals[4] = { 124.f, 134.f, 142.f, 150.f };
    return Safe_Side * Broken_Diagonals[(Group_Index + (Random_U32 >> 3)) & 3u];
}

// Retired on 9 December 2026. In the r12.9.26 sessions of 8-9 December it was switched on and off in the menu: head hits per shot
// at me were 14.9% with it on (545 shots) against 6.0% off (3,728 shots); 14.0% against 7.9% on 8 December, 15.3% against
// 6.5% on 9 December, and 16.2% against 7.5% for darkniger alone. (AA_Model_Mode 2 was also on in those sessions and only
// acts inside this branch, so the two are not separated.) The setting still loads from old profiles and does nothing, as
// Classic_Global_Defense_Enabled does; every caller takes the plain classic path.
inline bool Classic_Ground_Jitter_Enabled()
{
    return false;
}

// r12.1: the side a shot at me is counted for. With Classic_Ground_Jitter the sent yaw stays on the learned side and the
// choked desync side is drawn per group (Classic_Group_Begin); that drawn side places the head, and it is the side
// Choose_Group picks from the learner's rates. r12 counted the sent side, so the rates and the draw were different sides.
inline float Classic_Feedback_Side(bool Ground_Jitter, float Choked_Desync_Side, float Effective_Side)
{
    if (Ground_Jitter && Choked_Desync_Side != 0.f) return Choked_Desync_Side < 0.f ? -1.f : 1.f;
    return Effective_Side;
}

// Controlled sent-yaw jitter around Base + Side * Sent when lagcomp is intact, preventing static-yaw lock-in.
inline float Classic_Ground_Jitter_Offset(unsigned int Random_U32, bool Intact_Lagcomp, float Range = 28.f)
{
    if (!Intact_Lagcomp || Range <= 0.f) return 0.f;
    static constexpr float Magnitudes[4] = { 0.45f, 0.70f, 0.85f, 1.0f };
    const float Sign = (Random_U32 & 1u) != 0u ? 1.f : -1.f;
    const float Scale = Magnitudes[(Random_U32 >> 1) & 3u];
    return Sign * Range * Scale;
}

// Phase 3 AA: 3-way irregular jitter mixes 0-center groups with +/- edges so 2-way predictors desync less predictably.
inline float Classic_Three_Way_Jitter_Offset(unsigned int Group_Index, unsigned int Random_U32, bool Intact_Lagcomp, float Range = 30.f)
{
    if (!Intact_Lagcomp || Range <= 0.f) return 0.f;
    if (((Group_Index + (Random_U32 >> 4)) & 3u) == 0u) return 0.f;
    static constexpr float Magnitudes[4] = { 0.55f, 0.72f, 0.86f, 1.0f };
    const float Sign = (Random_U32 & 1u) != 0u ? 1.f : -1.f;
    const float Scale = Magnitudes[(Random_U32 >> 1) & 3u];
    return Sign * Range * Scale;
}

// The yaw sent in this command, from the direction to the target (degrees). Side (r6) is +1 for the old source's
// offsets and -1 for their mirror image (base-46 / base-136 choked, base+135 sent); Anti_Aim_Classic_Flip switches
// it after a head hit, so a resolver that found one side has to search again.
inline float Classic_Yaw(float Base, int Command_Number, bool Send, float First_Choked, float Second_Choked, float Sent,
    float Side = 1.f)
{
    if (Send) return Base + Side * Sent;
    return Base + Side * ((Command_Number % 2) == 0 ? First_Choked : Second_Choked);
}

// r7: which side to be on, learned per shooter (Anti_Aim_Classic_Flip 2). r6 flipped after every head hit, which
// also flipped away from a side that was working. In the r6 log Kaise/maxpro (#3) hit my head on 19 of his 180 shots
// on side +1 (the old source's offsets) but on 18 of 569 on side -1 (10.6% against 3.2%); every other shooter
// together hit the head 3.6% on both sides. So: every shot he fires at me counts for the side that was on, and after
// he hits my head the side changes only if his record on the other side is no worse. His own numbers are shrunk
// toward everyone's on that side (Prior_Weight shots' worth), and old shots fade (Decay per shot of his), so a side
// he learns to hit stops looking safe.
struct Classic_Side_Learner
{
    static constexpr float Decay = 0.995f;

    static constexpr float Prior_Weight = 20.f;

    float Shots[65][2] = {};

    float Heads[65][2] = {};

    static int Index(float Side) { return Side < 0.f ? 1 : 0; }

    void Reset(int Shooter)
    {
        if (Shooter <= 0 || Shooter >= 65) return;
        for (int S = 0; S != 2; ++S) Shots[Shooter][S] = Heads[Shooter][S] = 0.f;
    }

    // One shot of his at me while Side was on; Head: it hit my head (body deaths are separate)
    void Observe(int Shooter, float Side, bool Head)
    {
        if (Shooter <= 0 || Shooter >= 65) return;
        for (int S = 0; S != 2; ++S)
        {
            Shots[Shooter][S] *= Decay;
            Heads[Shooter][S] *= Decay;
        }
        Shots[Shooter][Index(Side)] += 1.f;
        Heads[Shooter][Index(Side)] += Head ? 1.f : 0.f;
    }

    // Everyone's head hits per shot on side S (1 head in 25 shots before anything is known)
    float Pooled(int S) const
    {
        float All_Shots = 0.f, All_Heads = 0.f;
        for (int Shooter = 1; Shooter != 65; ++Shooter)
        {
            All_Shots += Shots[Shooter][S];
            All_Heads += Heads[Shooter][S];
        }
        return (All_Heads + 1.f) / (All_Shots + 25.f);
    }

    float Rate(int Shooter, int S) const
    {
        if (Shooter <= 0 || Shooter >= 65) return Pooled(S);
        return (Heads[Shooter][S] + Prior_Weight * Pooled(S)) / (Shots[Shooter][S] + Prior_Weight);
    }

    // After Shooter hit my head on Current: the other side, unless his head rate on it is higher
    float Choose(int Shooter, float Current) const
    {
        const int C = Index(Current), O = 1 - C;
        return Rate(Shooter, O) <= Rate(Shooter, C) ? -Current : Current;
    }

    // Per-group probabilistic side choice on intact lagcomp (Pose_Break effect: each side keeps at least 25% share,
    // preventing resolvers from locking onto a static side while still favoring the safer side).
    float Choose_Group(int Shooter, float Fallback, bool Intact_Lagcomp, unsigned int Random_U32) const
    {
        if (!Intact_Lagcomp) return Fallback;
        const float Rate_Plus = Rate(Shooter, 0);
        const float Rate_Minus = Rate(Shooter, 1);
        const float Prob_Plus = std::clamp(0.5f + (Rate_Minus - Rate_Plus) * 2.5f, 0.25f, 0.75f);
        const float Draw = static_cast<float>((Random_U32 >> 8) * (1.0 / 16777216.0));
        return Draw < Prob_Plus ? 1.f : -1.f;
    }
};

// r11 (Classic_Pitch_Learner): two pitches look the same to every other client. -180.0055 (Classic_Fake_Up) is clamped
// by the server to -90 (head up), +179.9945 to +90 (head down); both arrive as 179.91. Most cheats model 179.91 as
// down, so up is the start (r10.3 against darkniger: 0 head hits in his 35 shots, his hits per shot 6% against 21-33%
// before). A shooter whose resolver learns the pitch, as ours learned wd40's and Kaise's, starts hitting the head on
// the pitch I keep: Needed head hits in his last Window shots on it switch the pitch I use while facing him. The switch
// can't be seen on the network, so a learner chasing it stays one step behind.
// r12.9.27: only shots at me while I was slow are observed (Classic_Defense_Feedback::Pitch_Known,
// Classic_Pitch_Evidence_Speed): fast, the pitch made no difference in the logs, and its head hits were switching the
// pitch used while slow.
// r12 (Classic_Pitch_Mix): once a shooter lands a headshot on us, decay-weighted rates drive per-group mixing between
// up and down behind the identical 179.91 network value so pitch learners cannot camp either pitch.
struct Classic_Pitch_Learner
{
    static constexpr int Window = 10;

    static constexpr int Needed = 2;

    static constexpr float Decay = 0.90f;

    // His recent shots at me on each pitch (0 up, 1 down), newest in bit 0, a set bit for a head hit
    unsigned int History[65][2] = {};

    float Decayed_Shots[65][2] = {};

    float Decayed_Heads[65][2] = {};

    bool Seen_Head[65] = {};

    bool Down[65] = {};

    void Reset(int Shooter)
    {
        if (Shooter <= 0 || Shooter >= 65) return;
        History[Shooter][0] = History[Shooter][1] = 0u;
        Decayed_Shots[Shooter][0] = Decayed_Shots[Shooter][1] = 0.f;
        Decayed_Heads[Shooter][0] = Decayed_Heads[Shooter][1] = 0.f;
        Seen_Head[Shooter] = false;
        Down[Shooter] = false;
    }

    // The pitch to send while facing Target (0: none, up)
    bool Use_Down(int Target) const { return Target > 0 && Target < 65 && Down[Target]; }

    int Recent_Heads(int Shooter, bool On_Down) const
    {
        if (Shooter <= 0 || Shooter >= 65) return 0;
        int Count = 0;
        for (unsigned int Bits = History[Shooter][On_Down ? 1 : 0]; Bits != 0u; Bits >>= 1) Count += (int)(Bits & 1u);
        return Count;
    }

    float Pitch_Rate(int Shooter, bool On_Down) const
    {
        if (Shooter <= 0 || Shooter >= 65) return 0.05f;
        const int Arm = On_Down ? 1 : 0;
        return (Decayed_Heads[Shooter][Arm] + 0.25f) / (Decayed_Shots[Shooter][Arm] + 5.f);
    }

    bool Pick_For_Group(int Target, bool Mix_Enabled, unsigned int Random_U32) const
    {
        if (Target <= 0 || Target >= 65) return false;
        if (!Mix_Enabled || !Seen_Head[Target]) return Down[Target];
        const float Up_Rate = Pitch_Rate(Target, false);
        const float Down_Rate = Pitch_Rate(Target, true);
        const float Prob_Down = std::clamp(0.5f + (Up_Rate - Down_Rate) * 2.5f, 0.25f, 0.75f);
        const float Draw = static_cast<float>((Random_U32 >> 8) * (1.0 / 16777216.0));
        return Draw < Prob_Down;
    }

    // Hardened mixing against top opponents with pitch memory/auto pitch learners: starts 50/50 per-group
    // Up/Down mixing immediately once priority threat is present or any enemy in the session has landed a head hit,
    // keeping [0.30, 0.70] entropy so neither pitch can be camped.
    bool Any_Head_Seen() const
    {
        for (int S = 1; S != 65; ++S)
            if (Seen_Head[S]) return true;
        return false;
    }

    bool Pick_For_Group_Hardened(int Target, bool Mix_Enabled, bool Priority_Or_PostShot, unsigned int Random_U32) const
    {
        if (Target <= 0 || Target >= 65) return false;
        if (!Mix_Enabled) return Down[Target];
        const bool Has_Record = Seen_Head[Target] || (Decayed_Shots[Target][0] + Decayed_Shots[Target][1]) >= 1.f;
        if (!Has_Record && !Priority_Or_PostShot && !Any_Head_Seen()) return Down[Target];
        const float Up_Rate = Pitch_Rate(Target, false);
        const float Down_Rate = Pitch_Rate(Target, true);
        const float Prob_Down = std::clamp(0.5f + (Up_Rate - Down_Rate) * 2.5f, 0.30f, 0.70f);
        const float Draw = static_cast<float>((Random_U32 >> 8) * (1.0 / 16777216.0));
        return Draw < Prob_Down;
    }

    // One shot of his at me while Was_Down was sent; Head: it hit my head. True when his pitch switched.
    bool Observe(int Shooter, bool Was_Down, bool Head, bool Fast_Adapt = false)
    {
        if (Shooter <= 0 || Shooter >= 65) return false;
        for (int Arm = 0; Arm != 2; ++Arm)
        {
            Decayed_Shots[Shooter][Arm] *= Decay;
            Decayed_Heads[Shooter][Arm] *= Decay;
        }
        const int Used = Was_Down ? 1 : 0;
        Decayed_Shots[Shooter][Used] += 1.f;
        Decayed_Heads[Shooter][Used] += Head ? 1.f : 0.f;
        if (Head) Seen_Head[Shooter] = true;

        unsigned int& Bits = History[Shooter][Used];
        Bits = ((Bits << 1) | (Head ? 1u : 0u)) & ((1u << Window) - 1u);
        const bool Triggered = Recent_Heads(Shooter, Was_Down) >= Needed
            || (Fast_Adapt && Head && Pitch_Rate(Shooter, !Was_Down) <= Pitch_Rate(Shooter, Was_Down) + 0.02f);
        // He hit a pitch I don't use against him any more (another enemy was faced): nothing to switch
        if (Was_Down != Down[Shooter] || !Triggered) return false;
        Down[Shooter] = !Was_Down;
        // Both start over: old head hits on the pitch switched to (in flight, or while another enemy was faced) must
        // not switch him straight back on its first head hit
        History[Shooter][0] = History[Shooter][1] = 0u;
        return true;
    }
};

// r6: where the classic anti-aim takes its direction from. The old source had no anti-aim while no enemy was sent to
// me; r5 kept that, and its log had no anti-aim on 42% of the commands I was alive, with deaths in those windows.
// With Anti_Aim_Always 1 (as r4 does) it faces the last enemy it faced for up to 10 s, then the view.
enum Classic_Base_Source : int
{
    Classic_Base_None = 0,
    Classic_Base_Enemy = 1,
    Classic_Base_Last_Seen = 2,
    Classic_Base_View = 3,
};

// Have_Enemy: an enemy is sent to me now. Last_Time: when the last one was (0 = never). Now: the current real time.
inline Classic_Base_Source Classic_Base_Choose(bool Have_Enemy, bool Always, float Last_Time, float Now)
{
    if (Have_Enemy) return Classic_Base_Enemy;
    if (!Always) return Classic_Base_None;
    const float Age = Now - Last_Time;
    if (Last_Time != 0.f && Age >= 0.f && Age < 10.f) return Classic_Base_Last_Seen;
    return Classic_Base_View;
}

// Last-seen yaw and learned pitch must refer to the same opponent. A view
// fallback (expired history) has no opponent and must not inherit its pitch.
inline int Classic_Base_Target(int Source, int Visible, int Remembered)
{
    const int Target = Source == Classic_Base_Enemy ? Visible
        : (Source == Classic_Base_Last_Seen ? Remembered : 0);
    return Target > 0 && Target < 65 ? Target : 0;
}

inline const char* Classic_Base_Name(int Source)
{
    switch (Source)
    {
    case Classic_Base_Enemy: return "enemy";
    case Classic_Base_Last_Seen: return "last seen";
    case Classic_Base_View: return "view";
    default: return "none";
    }
}

// Target order: higher priority first, then nearer. The old comparator returned "X first" whenever X had the higher
// priority and otherwise compared distance, which is not an ordering std::sort accepts once priorities differ; with
// equal priorities (the default) both pick the nearest.
inline bool Classic_Target_Before(int Priority, float Distance, int Best_Priority, float Best_Distance)
{
    if (Priority != Best_Priority) return Priority > Best_Priority;
    return Distance < Best_Distance;
}

// Keep Classic fake pitch strictly inside the 179.91 (11-bit bucket 1023) window so neither Up (-180.0055 -> -90)
// nor Down (+179.9945 -> +90) leaks true server pitch over the wire.
inline float Classic_Fake_Pitch_Value(bool Down, unsigned int /*Random_U32*/, bool /*Jitter*/)
{
    return Down ? 179.9945f : -180.0055f;
}

// Phase 3: cap origin-error break-LC safety margin so fast air breaks at ~65-70 units instead of ~78-85 units.
// Exponent-bit test: a NaN comparison is not reliable under /fp:fast (finite math may be assumed)
inline bool Classic_Margin_Finite(float Value)
{
    std::uint32_t Bits;
    std::memcpy(&Bits, &Value, sizeof(Bits));
    volatile std::uint32_t Observed = Bits;
    return (Observed & 0x7f800000u) != 0x7f800000u;
}

inline float Classic_Break_Margin(float Origin_Margin)
{
    if (!Classic_Margin_Finite(Origin_Margin) || Origin_Margin < 0.f) return 0.5f;
    return std::clamp(Origin_Margin * 0.55f, 0.5f, 5.5f);
}

// r12.9.28 (Classic_Group_Rhythm): do not send two packet groups of the same length in a row while I am fast.
// Log (Release/Compitator_Ware_Log.20261207-212056 .. 20261209-232212, 3,344 fast-air shots at me with lag compensation
// broken, the packet that carried the shot matched to its two predecessors in MY PATH): when that packet had the
// length of the one before it, 6.3% of the shots took a head hit (E2, 12-07/08) and 10.4% (12-09 sessions); when the
// length changed, 4.1% and 6.2% (pooled 6.8% against 4.4%, 1,138 against 2,206 shots; every hit 20% either way, so the
// repeat buys him precision, not more hits). At 1,100+ u/s the break needs the same number of commands every group
// (5 at 1280 u/s), and the old draw (30% of groups one extra command) repeated the last length 58% of the time at a
// steady speed (34% in the log). Natural is the length (commands choked before the send) the break gives at the
// current speed; Pick_Extra chooses the extra commands that keep this group's length off the last one's (and the one
// before it when three or more choices exist). Without a repeat to avoid it keeps the old odds (30% one extra).
struct Classic_Group_Rhythm
{
    int Last = -1;

    int Before = -1;

    void Reset() { Last = Before = -1; }

    // A packet was sent after Length choked commands
    void Note_Send(int Length)
    {
        Before = Last;
        Last = Length;
    }

    // Extra commands 0..Max_Extra (never past Maximum). Uniform: every choice weighs the same (the learned levels of
    // Anti_Aim_Classic_Jitter_For); otherwise 0 weighs 7 and 1 weighs 3 when only one extra is allowed
    int Pick_Extra(int Natural, int Max_Extra, int Maximum, unsigned int Random_U32, bool Uniform) const
    {
        Maximum = std::clamp(Maximum, 0, 21);
        if (Natural < 0 || Natural >= Maximum) return 0;
        const int Top = (std::min)(std::clamp(Max_Extra, 0, 6), Maximum - Natural);
        if (Top <= 0) return 0;

        bool Allowed[7] = {};
        auto Fill = [&](bool Skip_Last, bool Skip_Before) -> int
        {
            int Count = 0;
            for (int Extra = 0; Extra <= Top; ++Extra)
            {
                const int Length = Natural + Extra;
                Allowed[Extra] = !((Skip_Last && Length == Last) || (Skip_Before && Length == Before));
                Count += Allowed[Extra] ? 1 : 0;
            }
            return Count;
        };
        int Count = Top >= 2 ? Fill(true, true) : 0;
        if (Count == 0) Count = Fill(true, false);
        if (Count == 0) Count = Fill(false, false);

        unsigned int Total = 0;
        auto Weight = [&](int Extra) -> unsigned int
        {
            return (Uniform || Top >= 2) ? 1u : (Extra == 0 ? 7u : 3u);
        };
        for (int Extra = 0; Extra <= Top; ++Extra) Total += Allowed[Extra] ? Weight(Extra) : 0u;
        unsigned int Pick = (Random_U32 >> 4) % Total;
        for (int Extra = 0; Extra <= Top; ++Extra)
        {
            if (!Allowed[Extra]) continue;
            if (Pick < Weight(Extra)) return Extra;
            Pick -= Weight(Extra);
        }
        return 0;
    }
};

// Diagnostic only: classify classic sends by the path that selected them, not by displacement alone.
enum Classic_Send_Cause { Classic_No_Send, Classic_Distance_Break, Classic_Full_Target, Classic_Choke_Cap };

inline Classic_Send_Cause Classic_Classify_Send(bool Send, bool Full, int Choked, int Maximum)
{
    if (!Send) return Classic_No_Send;
    if (Full) return Classic_Full_Target;
    return Choked < Maximum ? Classic_Distance_Break : Classic_Choke_Cap;
}

// Aimbot (Hide Shot included) and burst processing can replace the fakelag decision before submission.
inline Classic_Send_Cause Classic_Final_Send_Cause(Classic_Send_Cause Planned, bool Final_Send, int Send_Reason)
{
    return Final_Send && Send_Reason == 1 ? Planned : Classic_No_Send;
}

// r12.9.33 full choke (Classic_Full_Choke 1, the default). The 64-unit break send ended fast groups after 4-6 commands
// and Classic_Mid_Choke capped slow ones at 3-6 (12-11 log: 2/3 of packets carried 4-7 choked commands, caps moving
// 4/5/6/8): long groups at every speed instead. A group's length is drawn at its start from the top of the range,
// [Maximum - Spread, Maximum] (Spread 2, never under Minimum), and is not the length of the group before when another
// length is possible, so the rhythm is neither short nor fixed. 21 is the ceiling: 15 new and 7 backup commands per
// packet (Send_Move.hpp); older logs show 13,696 packets sent at 21 and no COMMANDS LOST.
inline int Classic_Full_Choke_Target(int Minimum, int Maximum, int Last_Length, unsigned int Random_U32, int Spread = 2)
{
    const int High = std::clamp(Maximum, 0, 21);
    const int Low = std::clamp((std::max)(Minimum, High - (std::max)(Spread, 0)), 0, High);
    const int Count = High - Low + 1;
    int Target = Low + static_cast<int>(Random_U32 % static_cast<unsigned int>(Count));
    if (Count > 1 && Target == Last_Length)
        Target = Low + static_cast<int>((Target - Low + 1 + (Random_U32 >> 8) % static_cast<unsigned int>(Count - 1)) % Count);
    return Target;
}

// Send on the command that ends the group: Choked commands are already choked, the group carries Target of them. The
// networked origin is stored on a send, as Classic_Choke_Decide does.
inline Classic_Choke_Result Classic_Full_Choke_Decide(int Choked, int Target, const float* Origin, float* Networked)
{
    Classic_Choke_Result Result;
    Result.Send = Choked >= Target;
    Result.Predicted_Send = !Result.Send && Choked + 1 >= Target;
    if (Result.Send) for (int Axis = 0; Axis != 3; ++Axis) Networked[Axis] = Origin[Axis];
    return Result;
}

// The commands the break needs at this speed (the Exact rule of Classic_Choke_Decide sends on the command whose own
// end is past 64 + Margin units, so the packet carries ceil((64 + Margin) / step) commands, one of them the sent one)
inline int Classic_Natural_Choked(float Speed, float Interval, float Margin, int Minimum)
{
    if (!Classic_Margin_Finite(Speed) || !Classic_Margin_Finite(Interval) || !Classic_Margin_Finite(Margin)
        || Speed <= 1.f || Interval <= 0.f || Interval > 0.1f)
        return -1;
    const float Step = Speed * Interval;
    const float Ticks = std::ceil((64.f + (std::max)(Margin, 0.f)) / Step);
    if (!(Ticks < 64.f)) return -1;
    return (std::max)(Minimum, static_cast<int>(Ticks) - 1);
}

// r12.9.34 speed-adaptive full choke (Classic_Full_Choke 2, the default). Pooled logs, enemy shots at me by my state
// and packet group length:
//   air 600+ u/s, lag compensation broken: 1-4 choked 17.5% hit (1,193 shots), 5-7 16.3% (9,024), 8-12 22.2%
//   (1,773), 13-17 39% (28), 18-21 24% (21);
//   standing, intact: 1-4 30.4%, 5-7 42.4%, 13-17 19.5%, 18-21 18.8% (730); moving under 300: 18-21 lowest too.
// Fast, every command past the break is a command the server shows me frozen on a spot a low-ping enemy hits directly
// (his window is the group's duration minus his RTT); a group that ends at the break makes him extrapolate instead.
// Slow, the break is out of reach and a long group is the anti-aim's best cover. So: a group whose break fits with room
// (natural length + 3 <= Maximum) is a fast group (the 64-unit break rule, per-shooter extra, no repeated length);
// any other group is a full-choke group (19-21 at Maximum 21). Classic_Mid_Choke's 3-6 slow caps are never used.
inline bool Classic_Adaptive_Fast_Group(float Speed, float Interval, float Margin, int Maximum)
{
    const int Natural = Classic_Natural_Choked(Speed, Interval, Margin, 0);
    return Natural >= 0 && Natural + 3 <= std::clamp(Maximum, 0, 21);
}

// r12.9.35 the one classic packet policy (Fakelag.hpp). Head hits per enemy shot at me, 12-09..12-12 logs (darkniger,
// NIGHT1717, tiktok): standing 4-7 choked 39.1% (23 shots) against 14-21 choked 6.2% (16); air under 600 u/s with
// lag compensation intact 1-3 choked 40.7%, 4-7 25.0%; air 600+ broken 4-7 8.5% (744), 8-13 12.8% (86), 14-21 33% (15).
// The classic sessions that held 20-21 when slow and sent at the break when fast took 6.2% (darkniger) and 6.8%
// (NIGHT1717); the latency budget that capped slow groups at 4-9 commands and the r4 pipeline (4.4 choked) took 40%.
//   Fast group (its break fits with room): send on the first command whose own end is past 64 + margin; one command
//     more only when the send would repeat the last group's length. No per-shooter extra, no caps under Maximum.
//   Slow group (standing, ground, slow air): Maximum, alternating with Maximum - 1 so no two lengths repeat.
//   Hysteresis, decided only at a group's start: fast from natural + 3 <= Maximum, back to slow only when
//   natural + 1 > Maximum, so a speed near the line does not swap 5-command and 21-command groups every packet.
struct Classic_Packet_State
{
    bool Fast = false;

    int Last_Length = -1;

    unsigned int Flips = 0;

    void Reset() { *this = {}; }

    // A packet was sent after Length choked commands
    void Note_Send(int Length) { Last_Length = Length; }
};

struct Classic_Packet_Group
{
    bool Fast = false;

    // Slow groups: the choked commands before the send. Fast groups: -1 (the break decides)
    int Target = -1;

    // Fast groups: the length the send must not repeat (Classic_Choke_Decide Avoid_Length), -1 none
    int Avoid_Length = -1;
};

inline Classic_Packet_Group Classic_Packet_Start(Classic_Packet_State& State, float Speed, float Interval, float Margin,
    int Maximum, int Minimum = 0)
{
    Maximum = std::clamp(Maximum, 0, 21);
    Minimum = std::clamp(Minimum, 0, Maximum);
    const int Natural = Classic_Natural_Choked(Speed, Interval, Margin, 0);
    bool Fast = false;
    if (Natural >= 0) Fast = State.Fast ? Natural + 1 <= Maximum : Natural + 3 <= Maximum;
    if (Fast != State.Fast) State.Flips += 1;
    State.Fast = Fast;

    Classic_Packet_Group Group;
    Group.Fast = Fast;
    if (Fast)
    {
        Group.Avoid_Length = State.Last_Length;
        return Group;
    }
    int Target = Maximum;
    if (State.Last_Length == Maximum && Maximum - 1 >= Minimum) Target = Maximum - 1;
    Group.Target = Target;
    return Group;
}

// The planned length a fast group will carry at this speed (for Planned_Choke and the log), never past Maximum
inline int Classic_Packet_Fast_Planned(float Speed, float Interval, float Margin, int Avoid_Length, int Minimum, int Maximum)
{
    Maximum = std::clamp(Maximum, 0, 21);
    int Planned = Classic_Natural_Choked(Speed, Interval, Margin, 0);
    if (Planned < 0) return Maximum;
    if (Avoid_Length >= 0 && Planned == Avoid_Length) Planned += 1;
    return std::clamp(Planned, (std::min)(Minimum, Maximum), Maximum);
}

// The extra commands of a group about to start (Fakelag.hpp). Learned_Level: the faced shooter's level
// (Anti_Aim_Classic_Jitter_For); Jitter_Setting: Anti_Aim_Classic_Jitter. Under 305 u/s, or when Natural is unknown, the
// old draws: a learned level draws 0..level, otherwise none
inline int Classic_Group_Extra(const Classic_Group_Rhythm& Rhythm, float Speed, float Interval, float Margin, int Minimum,
    int Maximum, int Learned_Level, int Jitter_Setting, unsigned int Random_U32)
{
    const int Natural = Speed >= 305.f && Jitter_Setting >= 1
        ? Classic_Natural_Choked(Speed, Interval, Margin, Minimum) : -1;
    if (Natural >= 0)
        return Rhythm.Pick_Extra(Natural, (std::max)(1, Learned_Level), Maximum, Random_U32, Learned_Level != 0);
    if (Learned_Level != 0) return static_cast<int>(Random_U32 % static_cast<unsigned int>(Learned_Level + 1));
    return 0;
}

// r12.9.28: the pitch of a standing group (see Classic_Group_Begin). Up and down are the same 179.91 on the wire, and
// every shooter's cheat decides which one it aims at. 12-09 sessions (mode 0, 81 slow ground shots, one player under
// two names: darkniger / darkCEO): 33% head hits per shot, 36% on the FIRST shot of an encounter (14-16% in the
// 12-05..08 sessions), pitch up all session: the pitch learner saw 7 of darkCEO's 39 standing shots (its windows mixed
// speeds) and never switched. Whatever he has learned of the pitch I hold, a fixed pitch stays learned, so a standing
// group draws it: 50/50 until he has hit my head, then 65% for the pitch the learner moved to.
// r12.9.29: which groups draw their pitch. Standing was the only one; the 12-10 sessions (353 shots at me) put the next
// largest exposure in the slow, lag-compensation-intact air/ground groups: 36 slow shots, 9 head hits (25%) against 6% for
// the fast ones, with the pitch up on 31 of the 36 (the learner's fixed answer). Fast groups keep the learner: the pitch made
// no difference there (Classic_Pitch_Evidence_Speed).
inline bool Classic_Pitch_Draw_Applies(int Movement, bool Intact)
{
    return Movement == 0 || Intact;
}

inline bool Classic_Standing_Pitch_Draw(bool Seen_Head, bool Learned_Down, unsigned int Random_U32)
{
    const float Prob_Down = !Seen_Head ? 0.5f : (Learned_Down ? 0.65f : 0.35f);
    const float Draw = static_cast<float>((Random_U32 >> 8) * (1.0 / 16777216.0));
    return Draw < Prob_Down;
}
