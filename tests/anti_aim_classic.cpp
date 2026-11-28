// Classic anti-aim (Anti_Aim_Classic.hpp), v7.6.1-r5: the port must decide exactly as the old Segregation source
// (Segregation-master old, Copy_User_Command.hpp lines 132-229 and 650-686). The reference below keeps that code's
// control flow, including its jump from the minimum-choke branch into the dynamic prediction.
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

void Check(bool ok, const char* reason)
{
    if (!ok) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

// The old source, with its statics turned into parameters. Send_Packet 0/1, Predicted_Send_Packet 1 / -1.
void Old_Decide(int Choked_Commands_Count, int Minimum, int Maximum, const float* Local_Player_Previous_Origin,
    const float* Local_Player_Origin, float* Previous_Networked_Origin, int& Send_Packet, int& Predicted_Send_Packet)
{
    int Predicted_Choked_Commands_Count = Choked_Commands_Count + 1;
    auto Dynamic = [&]()
    {
        if (Predicted_Choked_Commands_Count == Maximum)
        {
            Predicted_Send_Packet = 1;
        }
        else
        {
            float Difference[3] = { Previous_Networked_Origin[0] - Local_Player_Origin[0],
                Previous_Networked_Origin[1] - Local_Player_Origin[1], Previous_Networked_Origin[2] - Local_Player_Origin[2] };
            Predicted_Send_Packet = std::pow(Difference[0], 2.f) + std::pow(Difference[1], 2.f) + std::pow(Difference[2], 2.f) <= 4096 ? -1 : 1;
        }
    };
    if (Choked_Commands_Count < Minimum)
    {
        Send_Packet = 0;
        if (Predicted_Choked_Commands_Count == Minimum)
        {
            if (Predicted_Choked_Commands_Count < Maximum) Dynamic();
            else Predicted_Send_Packet = 1;
        }
        else
        {
            Predicted_Send_Packet = -1;
        }
    }
    else
    {
        if (Choked_Commands_Count < Maximum)
        {
            float Difference[3] = { Previous_Networked_Origin[0] - Local_Player_Previous_Origin[0],
                Previous_Networked_Origin[1] - Local_Player_Previous_Origin[1], Previous_Networked_Origin[2] - Local_Player_Previous_Origin[2] };
            if (std::pow(Difference[0], 2.f) + std::pow(Difference[1], 2.f) + std::pow(Difference[2], 2.f) <= 4096)
            {
                Send_Packet = 0;
            }
            else
            {
                for (int Axis = 0; Axis < 3; ++Axis) Previous_Networked_Origin[Axis] = Local_Player_Origin[Axis];
                Send_Packet = 1;
            }
            Dynamic();
        }
        else
        {
            for (int Axis = 0; Axis < 3; ++Axis) Previous_Networked_Origin[Axis] = Local_Player_Origin[Axis];
            Send_Packet = 1;
            Predicted_Send_Packet = -1;
        }
    }
}

// The old yaw (Copy_User_Command.hpp 669-683), from the direction to the target
float Old_Yaw(float Direction, int Command_Number, int Send_Packet, float First, float Second, float Sent)
{
    if (Send_Packet == 0)
    {
        if ((Command_Number % 2) == 0) return Direction + First;
        return Direction + Second;
    }
    return Direction + Sent;
}

// Runs a path through both deciders the way the engine does (choke count back to 0 after a send) and returns the
// packet group lengths. Positions: before prediction Path[k], after it Path[k + 1].
struct Run_Result { int Groups[512]; int Group_Count; bool Predicted_Matches_Next_Send; };

template <typename Step> Run_Result Run(int Commands, int Minimum, int Maximum, Step Path)
{
    Run_Result Result{};
    Result.Predicted_Matches_Next_Send = true;
    // The last sent packet left me where the path starts
    float Networked[3], Old_Networked[3];
    Path(0, Networked);
    Path(0, Old_Networked);
    int Choked = 0, Previous_Predicted = -1;
    for (int Command = 0; Command < Commands; ++Command)
    {
        float Before[3], After[3];
        Path(Command, Before);
        Path(Command + 1, After);
        const Classic_Choke_Result New = Classic_Choke_Decide(Choked, Minimum, Maximum, Before, After, Networked);
        int Old_Send = -7, Old_Predicted = -7;
        Old_Decide(Choked, Minimum, Maximum, Before, After, Old_Networked, Old_Send, Old_Predicted);
        Check(New.Send == (Old_Send == 1), "send decision matches the old source");
        Check(New.Predicted_Send == (Old_Predicted == 1), "predicted send matches the old source");
        for (int Axis = 0; Axis < 3; ++Axis) Check(Networked[Axis] == Old_Networked[Axis], "networked origin matches the old source");
        if (Command > 0 && Previous_Predicted != -1 && (Previous_Predicted == 1) != New.Send) Result.Predicted_Matches_Next_Send = false;
        Previous_Predicted = New.Predicted_Send ? 1 : 0;
        if (New.Send)
        {
            if (Result.Group_Count < 512) Result.Groups[Result.Group_Count++] = Choked + 1;
            Choked = 0;
        }
        else ++Choked;
    }
    return Result;
}

int main()
{
    // Standing still: never 64 units, so every group runs to the maximum (21 choked + the sent one)
    auto Still = [](int, float* At) { At[0] = 100.f; At[1] = -40.f; At[2] = 8.f; };
    Run_Result Standing = Run(220, 2, 21, Still);
    Check(Standing.Group_Count == 10, "ten standing groups in 220 commands");
    for (int Group = 0; Group < Standing.Group_Count; ++Group) Check(Standing.Groups[Group] == 22, "standing groups are 22 commands");
    Check(Standing.Predicted_Matches_Next_Send, "standing: predicted send is the next command's send");

    // 10 units per command (1000 u/s at 100 tick): sent once 70 units from the last sent spot, groups of 8
    auto Fast = [](int Command, float* At) { At[0] = 10.f * Command; At[1] = 0.f; At[2] = 0.f; };
    Run_Result Moving = Run(400, 2, 21, Fast);
    Check(Moving.Group_Count >= 49, "fast movement sends often");
    for (int Group = 0; Group < Moving.Group_Count; ++Group) Check(Moving.Groups[Group] == 8, "1000 u/s: 8-command groups (lag compensation broken)");
    Check(Moving.Predicted_Matches_Next_Send, "moving: predicted send is the next command's send");

    // Slow: 1 unit per command never reaches 64 inside 21 choked commands
    auto Slow = [](int Command, float* At) { At[0] = 1.f * Command; At[1] = 0.f; At[2] = 0.f; };
    Run_Result Walking = Run(220, 2, 21, Slow);
    for (int Group = 0; Group < Walking.Group_Count; ++Group) Check(Walking.Groups[Group] == 22, "slow movement still chokes to the maximum");

    // Very fast: the minimum still holds (2 choked, 3-command groups)
    auto Teleport = [](int Command, float* At) { At[0] = 100.f * Command; At[1] = 0.f; At[2] = 0.f; };
    Run_Result Jumping = Run(90, 2, 21, Teleport);
    for (int Group = 0; Group < Jumping.Group_Count; ++Group) Check(Jumping.Groups[Group] == 3, "minimum choke holds at any speed");

    // Edge settings: maximum 0 sends every command, minimum equal to maximum
    Run_Result Off = Run(50, 0, 0, Still);
    Check(Off.Group_Count == 50, "maximum 0: no fakelag");
    Run_Result Fixed = Run(60, 5, 5, Fast);
    for (int Group = 0; Group < Fixed.Group_Count; ++Group) Check(Fixed.Groups[Group] == 6, "minimum = maximum: fixed groups");

    // Random paths and settings: identical to the old source on every command
    std::mt19937 Random(1717);
    for (int Trial = 0; Trial < 300; ++Trial)
    {
        const int Maximum = static_cast<int>(Random() % 22), Minimum = static_cast<int>(Random() % (Maximum + 1));
        const float Speed = static_cast<float>(Random() % 2000) / 100.f;
        const float Turn = static_cast<float>(Random() % 100) / 1000.f;
        auto Curved = [&](int Command, float* At)
        {
            At[0] = 30.f * std::sin(Command * Turn) + Speed * Command;
            At[1] = 30.f * std::cos(Command * Turn);
            At[2] = (Command % 37 < 20) ? 0.f : 18.f;
        };
        Run(300, Minimum, Maximum, Curved);
    }

    // Yaw: the same angles as the old source for both parities, sent and choked, negative command numbers too
    for (int Command = -5; Command < 6; ++Command)
        for (int Send = 0; Send < 2; ++Send)
            Check(Classic_Yaw(30.f, Command, Send != 0, 46.f, 136.f, -135.f) == Old_Yaw(30.f, Command, Send, 46.f, 136.f, -135.f),
                "yaw matches the old source");
    Check(Classic_Yaw(30.f, 10, false, 46.f, 136.f, -135.f) == 76.f && Classic_Yaw(30.f, 11, false, 46.f, 136.f, -135.f) == 166.f
        && Classic_Yaw(30.f, 11, true, 46.f, 136.f, -135.f) == -105.f, "default classic yaws");

    // r6 side: +1 is the old source exactly, -1 mirrors every offset around the base
    for (int Command = -5; Command < 6; ++Command)
        for (int Send = 0; Send < 2; ++Send)
        {
            const float Plus = Classic_Yaw(30.f, Command, Send != 0, 46.f, 136.f, -135.f, 1.f);
            const float Minus = Classic_Yaw(30.f, Command, Send != 0, 46.f, 136.f, -135.f, -1.f);
            Check(Plus == Old_Yaw(30.f, Command, Send, 46.f, 136.f, -135.f), "side +1 is the old source");
            Check(Plus - 30.f == -(Minus - 30.f), "side -1 mirrors the offset");
        }
    Check(Classic_Yaw(30.f, 10, false, 46.f, 136.f, -135.f, -1.f) == -16.f && Classic_Yaw(30.f, 11, false, 46.f, 136.f, -135.f, -1.f) == -106.f
        && Classic_Yaw(30.f, 11, true, 46.f, 136.f, -135.f, -1.f) == 165.f, "mirrored classic yaws");

    // r6 direction source: enemy when one is sent, otherwise (Anti_Aim_Always 1) the last one for 10 s, then the view;
    // with Anti_Aim_Always 0 nothing, as in the old source
    Check(Classic_Base_Choose(true, true, 0.f, 50.f) == Classic_Base_Enemy && Classic_Base_Choose(true, false, 0.f, 50.f) == Classic_Base_Enemy,
        "a sent enemy is always faced");
    Check(Classic_Base_Choose(false, false, 45.f, 50.f) == Classic_Base_None, "Anti_Aim_Always 0: no anti-aim without an enemy");
    Check(Classic_Base_Choose(false, true, 45.f, 50.f) == Classic_Base_Last_Seen, "last enemy within 10 s");
    Check(Classic_Base_Choose(false, true, 40.5f, 50.f) == Classic_Base_Last_Seen, "last enemy at 9.5 s");
    Check(Classic_Base_Choose(false, true, 40.f, 50.f) == Classic_Base_View, "view at 10 s");
    Check(Classic_Base_Choose(false, true, 0.f, 50.f) == Classic_Base_View, "view when no enemy was ever faced");
    Check(Classic_Base_Choose(false, true, 60.f, 50.f) == Classic_Base_View, "view after a clock rewind");

    // Target order: priority first, then distance
    Check(Classic_Target_Before(0, 100.f, 0, 200.f) && !Classic_Target_Before(0, 300.f, 0, 200.f), "equal priority: nearer first");
    Check(Classic_Target_Before(1, 900.f, 0, 10.f) && !Classic_Target_Before(0, 10.f, 1, 900.f), "higher priority first at any distance");

    std::puts("Classic anti-aim regressions passed: old-source parity on 90,000+ commands, standing/moving/slow/minimum groups, mirrored side, direction fallback");
}
