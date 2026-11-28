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
inline Classic_Choke_Result Classic_Choke_Decide(int Choked, int Minimum, int Maximum, const float* Previous_Origin,
    const float* Origin, float* Networked)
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
        if (Result.Send) Store();
        Result.Predicted_Send = Choked + 1 == Maximum ? true : Far(Origin);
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
