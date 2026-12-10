// Classic anti-aim (Anti_Aim_Classic.hpp), v7.6.1-r5: the port must decide exactly as the old Segregation source
// (Segregation-master old, Copy_User_Command.hpp lines 132-229 and 650-686). The reference below keeps that code's
// control flow, including its jump from the minimum-choke branch into the dynamic prediction.
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cmath>
#include <limits>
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

// r8 jitter: runs the new decider alone with a per-group extra choke drawn from Draw(); returns the group lengths
template <typename Step, typename Draw_Extra> Run_Result Run_Jitter(int Commands, int Minimum, int Maximum, Step Path, Draw_Extra Draw)
{
    Run_Result Result{};
    float Networked[3];
    Path(0, Networked);
    int Choked = 0, Extra_Left = 0;
    for (int Command = 0; Command < Commands; ++Command)
    {
        if (Choked == 0) Extra_Left = Draw();
        float Before[3], After[3];
        Path(Command, Before);
        Path(Command + 1, After);
        const Classic_Choke_Result New = Classic_Choke_Decide(Choked, Minimum, Maximum, Before, After, Networked, &Extra_Left);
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

    // r8 jitter. Extra 0 on every group is the old source (8-command groups at 1000 u/s).
    {
        auto Fast_Path = [](int Command, float* At) { At[0] = 10.f * Command; At[1] = 0.f; At[2] = 0.f; };
        Run_Result None = Run_Jitter(400, 2, 21, Fast_Path, [] { return 0; });
        for (int Group = 0; Group < None.Group_Count; ++Group) Check(None.Groups[Group] == 8, "jitter 0: the old 8-command groups");

        // 0-2 extra per group: groups of 8-10, all three lengths seen, rhythm no longer fixed
        std::mt19937 Draws(42);
        Run_Result Jittered = Run_Jitter(4000, 2, 21, Fast_Path, [&] { return static_cast<int>(Draws() % 3); });
        int Seen[32] = {};
        for (int Group = 0; Group < Jittered.Group_Count; ++Group)
        {
            Check(Jittered.Groups[Group] >= 8 && Jittered.Groups[Group] <= 10, "jitter 2 at 1000 u/s: groups of 8-10");
            ++Seen[Jittered.Groups[Group]];
        }
        Check(Seen[8] > 0 && Seen[9] > 0 && Seen[10] > 0, "jitter 2: all three lengths occur");

        // Never past the maximum: a break near the cap sends at the cap whatever is left
        Run_Result Capped = Run_Jitter(400, 2, 9, Fast_Path, [] { return 6; });
        for (int Group = 0; Group < Capped.Group_Count; ++Group) Check(Capped.Groups[Group] <= 10, "jitter never passes Maximum_Choked_Commands");

        // Standing: no break, so the jitter changes nothing (22-command groups)
        auto Still_Path = [](int, float* At) { At[0] = 5.f; At[1] = 5.f; At[2] = 0.f; };
        Run_Result Standing_Jitter = Run_Jitter(220, 2, 21, Still_Path, [] { return 2; });
        for (int Group = 0; Group < Standing_Jitter.Group_Count; ++Group) Check(Standing_Jitter.Groups[Group] == 22, "jitter only acts past 64 units");

        // Predicted send stays truthful with jitter: after a "predicted send" the next command sends
        float Networked[3] = { 0.f, 0.f, 0.f };
        int Choked = 0, Extra_Left = 0;
        bool Previous_Predicted = false;
        std::mt19937 More(7);
        for (int Command = 0; Command < 2000; ++Command)
        {
            if (Choked == 0) Extra_Left = static_cast<int>(More() % 3);
            float Before[3], After[3];
            Fast_Path(Command, Before);
            Fast_Path(Command + 1, After);
            const Classic_Choke_Result R = Classic_Choke_Decide(Choked, 2, 21, Before, After, Networked, &Extra_Left);
            if (Command > 0 && Previous_Predicted) Check(R.Send, "jitter: a predicted send is the next command's send");
            Previous_Predicted = R.Predicted_Send;
            if (R.Send) Choked = 0; else ++Choked;
        }
    }

    // r12.9.17 exact break: at every speed the group ends on the first command whose own end is past 64 + margin
    // units, one command shorter than the old rule whenever the break needs no cap; every send still breaks
    for (float Step : { 3.1f, 4.4f, 7.3f, 8.3f, 9.9f, 13.f, 13.75f, 20.f })
    {
        auto Path = [Step](int Command, float* At) { At[0] = Step * Command; At[1] = .3f * Command; At[2] = 0.f; };
        for (float Margin : { 0.f, .5f })
        {
            float Old_Networked[3] = {}, New_Networked[3] = {};
            int Old_Choked = 0, New_Choked = 0, Old_Groups = 0, New_Groups = 0, Old_Total = 0, New_Total = 0;
            bool Previous_Predicted = false;
            int Predictions = 0, Predictions_Missed = 0;
            for (int Command = 0; Command < 3000; ++Command)
            {
                float Before[3], After[3];
                Path(Command, Before); Path(Command + 1, After);
                const float Start[3] = { New_Networked[0], New_Networked[1], New_Networked[2] };
                const Classic_Choke_Result Old = Classic_Choke_Decide(Old_Choked, 2, 21, Before, After, Old_Networked);
                const Classic_Choke_Result New = Classic_Choke_Decide(New_Choked, 2, 21, Before, After, New_Networked, nullptr, Margin);
                // Extrapolated from this command's displacement: float rounding exactly at the boundary may miss
                if (Command > 0 && Previous_Predicted) { ++Predictions; Predictions_Missed += !New.Send; }
                Previous_Predicted = New.Predicted_Send;
                if (Old.Send) { ++Old_Groups; Old_Total += Old_Choked + 1; Old_Choked = 0; } else ++Old_Choked;
                if (New.Send)
                {
                    const float X = After[0] - Start[0], Y = After[1] - Start[1];
                    if (New_Choked < 21)
                    {
                        Check(X * X + Y * Y > (64.f + Margin) * (64.f + Margin), "exact: a distance send is past 64 + margin");
                        const float Back_X = X - Step, Back_Y = Y - .3f;
                        Check(New_Choked < 2 || Back_X * Back_X + Back_Y * Back_Y <= (64.f + Margin) * (64.f + Margin),
                            "exact: the command before had not passed it");
                    }
                    ++New_Groups; New_Total += New_Choked + 1; New_Choked = 0;
                }
                else ++New_Choked;
            }
            Check(Predictions_Missed * 50 <= Predictions, "exact: predicted sends are the next command's send");
            const float Old_Length = static_cast<float>(Old_Total) / Old_Groups, New_Length = static_cast<float>(New_Total) / New_Groups;
            if (Step * 22.f > 64.f + Margin + Step && Step * 3.f < 64.f)
                Check(New_Length <= Old_Length - .99f, "exact: one command shorter than the old rule");
            else Check(New_Length <= Old_Length, "exact: never longer");
        }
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

    // r7 side learner. With nothing known, a head hit flips (as r6 did).
    {
        Classic_Side_Learner Learner;
        Learner.Observe(3, -1.f, true);
        Check(Learner.Choose(3, -1.f) == 1.f, "first head hit with no record flips");
    }
    // Kaise in r6: 19 head hits in 180 shots on +1, 18 in 569 on -1, interleaved. A head hit on -1 keeps -1; a head hit
    // on +1 goes to -1. Everyone else (others) hit both sides alike and still flip on a head hit.
    {
        Classic_Side_Learner Learner;
        int Plus_Shots = 0, Minus_Shots = 0, Plus_Heads = 0, Minus_Heads = 0;
        for (int Shot = 0; Shot < 749; ++Shot)
        {
            // Spread his 180 +1 shots evenly through the 749
            const bool On_Plus = (Shot * 180) / 749 != ((Shot + 1) * 180) / 749;
            if (On_Plus)
            {
                const bool Head = (Plus_Shots * 19) / 180 != ((Plus_Shots + 1) * 19) / 180;
                Learner.Observe(3, 1.f, Head);
                ++Plus_Shots; Plus_Heads += Head;
            }
            else
            {
                const bool Head = (Minus_Shots * 18) / 569 != ((Minus_Shots + 1) * 18) / 569;
                Learner.Observe(3, -1.f, Head);
                ++Minus_Shots; Minus_Heads += Head;
            }
        }
        Check(Plus_Shots == 180 && Minus_Shots == 569 && Plus_Heads == 19 && Minus_Heads == 18, "Kaise sample built as logged");
        Check(Learner.Rate(3, 0) > 2.f * Learner.Rate(3, 1), "his head rate on +1 is well above -1");
        Check(Learner.Choose(3, -1.f) == -1.f, "head hit on -1: keep -1 against Kaise");
        Check(Learner.Choose(3, 1.f) == -1.f, "head hit on +1: go to -1 against Kaise");

        // Another shooter with the same head rate on both sides (1 in 28 each): his own record can't decide, so the
        // pooled rates do, and Kaise made -1 the safer side overall: a head hit keeps -1 or goes to it
        for (int Shot = 0; Shot < 556; ++Shot)
            Learner.Observe(5, Shot % 2 ? 1.f : -1.f, (Shot / 2) % 28 == 0);
        Check(Learner.Rate(5, 0) > Learner.Rate(5, 1) && Learner.Rate(5, 0) < 1.5f * Learner.Rate(5, 1), "equal record: rates close, pool favours -1");
        Check(Learner.Choose(5, -1.f) == -1.f && Learner.Choose(5, 1.f) == -1.f, "equal record: the side everyone hits less wins");

        // A shooter who hits -1 far more than +1 is moved to +1 even though the pool favours -1
        for (int Shot = 0; Shot < 200; ++Shot)
            Learner.Observe(7, Shot % 2 ? 1.f : -1.f, Shot % 2 == 0 && Shot % 8 == 0);
        Check(Learner.Choose(7, -1.f) == 1.f, "his own record outweighs the pool");

        // A side he learns to hit stops looking safe: 60 shots on -1 with 15 heads after that
        for (int Shot = 0; Shot < 60; ++Shot) Learner.Observe(3, -1.f, Shot % 4 == 0);
        Check(Learner.Choose(3, -1.f) == 1.f, "after he adapts to -1, a head hit moves back to +1");

        Learner.Reset(3);
        Check(Learner.Shots[3][0] == 0.f && Learner.Heads[3][1] == 0.f, "reset clears his record");
        Check(Learner.Rate(0, 0) == Learner.Pooled(0) && Learner.Rate(65, 1) == Learner.Pooled(1), "out-of-range shooter uses the pool");
    }

    // Target order: priority first, then distance
    Check(Classic_Target_Before(0, 100.f, 0, 200.f) && !Classic_Target_Before(0, 300.f, 0, 200.f), "equal priority: nearer first");
    Check(Classic_Target_Before(1, 900.f, 0, 10.f) && !Classic_Target_Before(0, 10.f, 1, 900.f), "higher priority first at any distance");

    // r11 Classic_Pitch_Learner: up for everyone until a shooter hits the head twice in his last 10 shots on it
    {
        Classic_Pitch_Learner Pitch;
        Check(!Pitch.Use_Down(5) && !Pitch.Use_Down(0) && !Pitch.Use_Down(70), "everyone starts up, view and bad numbers too");
        // A naive shooter at 1 head in 10 never switches it
        for (int Shot = 0; Shot != 200; ++Shot) Check(!Pitch.Observe(3, false, Shot % 10 == 0), "one head per 10 shots keeps up");
        Check(!Pitch.Use_Down(3), "still up after 200 shots at 10%");
        // Two heads in 10: switched for him only
        Check(!Pitch.Observe(5, false, true), "first head hit only counts");
        for (int Shot = 0; Shot != 8; ++Shot) Check(!Pitch.Observe(5, false, false), "misses in between");
        Check(Pitch.Observe(5, false, true), "second head within 10 shots switches");
        Check(Pitch.Use_Down(5) && !Pitch.Use_Down(3), "down for him, up for the others");
        // Head hits landing on up (another enemy faced, or in flight) can't switch him again
        Check(!Pitch.Observe(5, false, true) && !Pitch.Observe(5, false, true), "hits on the pitch he no longer gets");
        Check(Pitch.Use_Down(5), "stays down");
        // Two heads in 11 shots: the first has left the window
        Check(!Pitch.Observe(5, true, true), "first head on down");
        for (int Shot = 0; Shot != 9; ++Shot) Check(!Pitch.Observe(5, true, false), "nine misses");
        Check(!Pitch.Observe(5, true, true), "second head 11 shots later does not switch");
        Check(Pitch.Observe(5, true, true), "a third right after does");
        Check(!Pitch.Use_Down(5), "back to up");
        Check(Pitch.Recent_Heads(5, false) == 0 && Pitch.Recent_Heads(5, true) == 0, "both histories clear after the switches");
        Pitch.Observe(7, false, true); Pitch.Observe(7, false, true);
        Check(Pitch.Use_Down(7), "two heads in a row switch");
        Pitch.Reset(7);
        Check(!Pitch.Use_Down(7) && Pitch.Recent_Heads(7, false) == 0, "reset on connect");
    }

    // r12 Classic_Mid_Choke_Cap, Classic_Ground_Jitter_Offset, Choose_Group, Classic_Pitch_Mix
    {
        for (unsigned int draw = 0; draw < 16; ++draw)
        {
            const int Ground_Cap = Classic_Mid_Choke_Cap(250.f, 0.01f, 2, 21, draw);
            Check(Ground_Cap >= 4 && Ground_Cap <= 7, "ground speed uses short 4-7 tick fakelag");
            const int Stand_Cap = Classic_Mid_Choke_Cap(0.f, 0.01f, 2, 21, draw);
            Check(Stand_Cap >= 4 && Stand_Cap <= 7, "standing uses short 4-7 tick fakelag");
            const int Fast_Cap = Classic_Mid_Choke_Cap(400.f, 0.01f, 2, 21, draw);
            Check(Fast_Cap == 21, "fast speed keeps 21-tick cap to break lagcomp");
        }
        Check(Classic_Ground_Jitter_Offset(0u, false, 28.f) == 0.f, "no ground jitter when lagcomp broken");
        int Pos_Jit = 0, Neg_Jit = 0;
        for (unsigned int draw = 0; draw < 64; ++draw)
        {
            const float j = Classic_Ground_Jitter_Offset(draw, true, 28.f);
            Check(std::fabs(j) >= 12.f && std::fabs(j) <= 28.5f, "ground jitter stays within configured band");
            if (j > 0.f) ++Pos_Jit; else ++Neg_Jit;
        }
        Check(Pos_Jit > 0 && Neg_Jit > 0, "ground jitter explores both signs");

        Classic_Side_Learner Side;
        for (int i = 0; i < 30; ++i) Side.Observe(4, 1.f, true);
        int Plus = 0, Minus = 0;
        std::mt19937 Rng(99);
        for (int i = 0; i < 400; ++i)
        {
            const float s = Side.Choose_Group(4, -1.f, true, Rng());
            if (s > 0.f) ++Plus; else ++Minus;
        }
        Check(Minus > Plus && Plus >= 80, "intact-lagcomp side mixing favors safer side while keeping >=25% mix");

        Classic_Pitch_Learner Mix;
        for (int i = 0; i < 50; ++i) Check(!Mix.Pick_For_Group(9, true, Rng()), "never-hit shooter stays up");
        Check(Mix.Observe(9, false, true, true), "Fast_Adapt switches immediately on first head hit");
        Check(Mix.Use_Down(9), "switched to down after first head hit");
        int Up_Count = 0, Down_Count = 0;
        for (int i = 0; i < 400; ++i)
        {
            if (Mix.Pick_For_Group(9, true, Rng())) ++Down_Count; else ++Up_Count;
        }
        Check(Up_Count >= 80 && Down_Count >= 80, "once shooter lands a head hit, per-group mixing uses both up and down");

        int Zero_Center = 0, Non_Zero = 0;
        for (unsigned int G = 0; G < 200; ++G)
        {
            const float J3 = Classic_Three_Way_Jitter_Offset(G, Rng(), true, 30.f);
            Check(std::fabs(J3) <= 30.5f, "3-way jitter stays bounded");
            if (J3 == 0.f) ++Zero_Center; else ++Non_Zero;
        }
        Check(Zero_Center >= 25 && Non_Zero >= 100, "3-way jitter mixes center 0 and outer offsets");
        Check(Classic_Three_Way_Jitter_Offset(0u, 0u, false, 30.f) == 0.f, "3-way jitter off when lagcomp broken");

        // Hardened zero-shot pitch mix activates for priority threats or once any opponent landed a head hit
        Classic_Pitch_Learner Hardened;
        Check(!Hardened.Any_Head_Seen(), "initially no head seen");
        Check(!Hardened.Pick_For_Group_Hardened(3, true, false, Rng()), "non-priority cold target starts up");
        int Pri_Up = 0, Pri_Down = 0;
        for (int i = 0; i < 200; ++i)
        {
            if (Hardened.Pick_For_Group_Hardened(3, true, true, Rng())) ++Pri_Down; else ++Pri_Up;
        }
        Check(Pri_Up >= 50 && Pri_Down >= 50, "priority threat gets immediate up/down mixing from shot 0");
        Hardened.Observe(4, false, true, true);
        Check(Hardened.Any_Head_Seen(), "any head hit activates session-wide pitch entropy");
        int Sess_Up = 0, Sess_Down = 0;
        for (int i = 0; i < 200; ++i)
        {
            if (Hardened.Pick_For_Group_Hardened(5, true, false, Rng())) ++Sess_Down; else ++Sess_Up;
        }
        Check(Sess_Up >= 50 && Sess_Down >= 50, "once any shooter hits head, other targets mix immediately too");
    }

    // r12.1: with ground jitter the side learner counts the choked desync side drawn for the group (the side
    // Choose_Group draws), not the fixed sent side; without it, the classic side as before
    {
        Check(Classic_Feedback_Side(false, 1.f, -1.f) == -1.f, "no ground jitter: the classic side is counted");
        Check(Classic_Feedback_Side(true, 1.f, -1.f) == 1.f && Classic_Feedback_Side(true, -1.f, 1.f) == -1.f,
            "ground jitter: the drawn desync side is counted, not the sent side");
        Check(Classic_Feedback_Side(true, 0.f, -1.f) == -1.f, "ground jitter without a drawn side falls back to the classic side");

        // Feeding the drawn side back makes Choose_Group prefer the side he misses: he hits the head only on +1
        Classic_Side_Learner Learner;
        unsigned int State = 12345u;
        auto Rng = [&]() { State = State * 1664525u + 1013904223u; return State; };
        for (int Shot = 0; Shot < 200; ++Shot)
        {
            const float Drawn = Learner.Choose_Group(3, -1.f, true, Rng());
            Learner.Observe(3, Classic_Feedback_Side(true, Drawn, -1.f), Drawn > 0.f && Shot % 3 == 0);
        }
        int Plus = 0;
        for (int Group = 0; Group < 1000; ++Group) Plus += Learner.Choose_Group(3, -1.f, true, Rng()) > 0.f;
        Check(Plus < 400, "learned from the drawn side, groups lean to the side he misses");
    }

    // Phase 3 / Pitch hardening: fake pitches must stay strictly inside the 179.91 (bucket 1023) mask
    {
        Check(Classic_Fake_Pitch_Value(false, 0u, false) == -180.0055f, "non-jitter fake-up stays -180.0055");
        Check(Classic_Fake_Pitch_Value(true, 0u, false) == 179.9945f, "non-jitter fake-down stays +179.9945");
        std::mt19937 Rng(777);
        for (int i = 0; i < 200; ++i)
        {
            const unsigned int Draw = Rng();
            const float Up = Classic_Fake_Pitch_Value(false, Draw, true);
            const float Down = Classic_Fake_Pitch_Value(true, Draw, true);
            Check(Up == -180.0055f, "fake-up stays inside negative 179.91 bucket without wire leak");
            Check(Down == 179.9945f, "fake-down stays inside positive 179.91 bucket without wire leak");
        }

        Check(Classic_Break_Margin(-1.f) == 0.5f, "negative origin margin clamps to 0.5");
        Check(Classic_Break_Margin(0.5f) == 0.5f, "small origin margin keeps 0.5 floor");
        Check(std::fabs(Classic_Break_Margin(4.f) - 2.2f) < 1e-4f, "moderate margin scales 0.55x");
        Check(Classic_Break_Margin(16.f) == 5.5f, "large origin margin capped at 5.5 units");
        // Non-finite margins (/fp:fast can fold NaN comparisons away) fall back to the floor
        Check(Classic_Break_Margin(std::numeric_limits<float>::quiet_NaN()) == 0.5f, "NaN origin margin falls back to 0.5");
        Check(Classic_Break_Margin(std::numeric_limits<float>::infinity()) == 0.5f, "infinite origin margin falls back to 0.5");
    }

    // Maximum_Choked_Commands 1-3 with slow movement used std::clamp(Break_Limit, 4, Cap) with 4 > Cap
    {
        for (int Cap = 1; Cap <= 21; ++Cap)
        {
            for (float Speed : { 0.f, 100.f, 400.f, 479.f, 480.f, 900.f })
            {
                for (int Limit : { 1, 4, 14, 21 })
                {
                    const int Group = Classic_Adaptive_Group_Cap(Speed, 0.01f, 1, Cap, Limit, 12345u);
                    Check(Group >= 1 && Group <= Cap, "adaptive group cap stays within 1..Maximum for every Maximum");
                }
            }
        }
    }

    std::puts("Classic anti-aim regressions passed: old-source parity on 90,000+ commands, standing/moving/slow/minimum groups, mirrored side, direction fallback, r12 mid-choke & mixing, r12.1 feedback side");
}
