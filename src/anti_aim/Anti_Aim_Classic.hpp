#pragma once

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
inline Classic_Choke_Result Classic_Choke_Decide(int Choked, int Minimum, int Maximum, const float* Previous_Origin,
    const float* Origin, float* Networked, int* Extra_Left = nullptr)
{
    auto Far = [&](const float* At) -> bool
    {
        const float X = Networked[0] - At[0], Y = Networked[1] - At[1], Z = Networked[2] - At[2];
        return X * X + Y * Y + Z * Z > 4096.f;
    };

    auto Store = [&]() -> void
    {
        for (int Axis = 0; Axis != 3; ++Axis) Networked[Axis] = Origin[Axis];
    };

    Classic_Choke_Result Result;

    if (Choked < Minimum)
    {
        if (Choked + 1 == Minimum) Result.Predicted_Send = Choked + 1 < Maximum ? Far(Origin) : true;
        return Result;
    }

    if (Choked < Maximum)
    {
        Result.Send = Far(Previous_Origin);
        if (Result.Send && Extra_Left != nullptr && *Extra_Left > 0 && Choked + 1 < Maximum)
        {
            // Past the break, but this group chokes a little longer
            *Extra_Left -= 1;
            Result.Send = false;
        }
        if (Result.Send) Store();
        const bool Extra_Pending = Extra_Left != nullptr && *Extra_Left > 0;
        Result.Predicted_Send = Choked + 1 == Maximum ? true : Far(Origin) && !Extra_Pending;
        return Result;
    }

    Store();
    Result.Send = true;
    return Result;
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

    // One shot of his at me while Side was on; Head: it hit my head or killed me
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
};

// r11 (Classic_Pitch_Learner): two pitches look the same to every other client. -180.0055 (Classic_Fake_Up) is clamped
// by the server to -90 (head up), +179.9945 to +90 (head down); both arrive as 179.91. Most cheats model 179.91 as
// down, so up is the start (r10.3 against darkniger: 0 head hits in his 35 shots, his hits per shot 6% against 21-33%
// before). A shooter whose resolver learns the pitch, as ours learned wd40's and Kaise's, starts hitting the head on
// the pitch I keep: Needed head hits in his last Window shots on it switch the pitch I use while facing him. The switch
// can't be seen on the network, so a learner chasing it stays one step behind.
struct Classic_Pitch_Learner
{
    static constexpr int Window = 10;

    static constexpr int Needed = 2;

    // His recent shots at me on each pitch (0 up, 1 down), newest in bit 0, a set bit for a head hit
    unsigned int History[65][2] = {};

    bool Down[65] = {};

    void Reset(int Shooter)
    {
        if (Shooter <= 0 || Shooter >= 65) return;
        History[Shooter][0] = History[Shooter][1] = 0u;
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

    // One shot of his at me while Was_Down was sent; Head: it hit my head. True when his pitch switched.
    bool Observe(int Shooter, bool Was_Down, bool Head)
    {
        if (Shooter <= 0 || Shooter >= 65) return false;
        unsigned int& Bits = History[Shooter][Was_Down ? 1 : 0];
        Bits = ((Bits << 1) | (Head ? 1u : 0u)) & ((1u << Window) - 1u);
        // He hit a pitch I don't use against him any more (another enemy was faced): nothing to switch
        if (Was_Down != Down[Shooter] || Recent_Heads(Shooter, Was_Down) < Needed) return false;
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
