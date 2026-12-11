// r12.9.29 anti-aim pass 3: (1) the pitch draw also covers the slow, lag-compensation-intact groups
// (Classic_Pitch_Draw_Applies), (2) a slow shot taken in a window of mixed pitches is still pitch evidence through the packet
// it was matched to (Classic_Pitch_Evidence), so the draw does not starve the pitch learner.
//
// Evidence (Release log, 10 December 2026, three sessions, 353 shots at me): fast air 317 shots, head 6.0%; slow or
// lag-compensation-intact 36 shots, 9 head hits (25%), pitch up on 31 of them.
#include "../src/anti_aim/Classic_Defense_Feedback.hpp"
#include "../src/anti_aim/Anti_Aim_Classic.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>

static void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

static Defense_Context Pose(float time, int pitch, float speed, bool firing = false)
{
    Defense_Context context;
    context.Time = time; context.Configuration = 7; context.Classic = true; context.Classic_Side = -1.f;
    context.Classic_Pitch_Down = pitch; context.Movement = 3; context.Speed = speed; context.Firing = firing;
    return context;
}

int main()
{
    // The draw gate: standing, or lag compensation intact; fast broken groups keep the learner
    Check(Classic_Pitch_Draw_Applies(0, false), "standing draws");
    Check(Classic_Pitch_Draw_Applies(0, true), "standing and intact draws");
    for (int movement = 1; movement <= 3; ++movement)
    {
        Check(Classic_Pitch_Draw_Applies(movement, true), "intact moving group draws");
        Check(!Classic_Pitch_Draw_Applies(movement, false), "fast broken group keeps the learner");
    }

    // A window that mixes up and down (two groups around the shot) is no evidence by itself
    Defense_History history;
    history.Record_Context(Pose(1.0f, 0, 200.f));
    history.Record_Context(Pose(1.1f, 1, 200.f));
    Classic_Defense_Feedback window;
    window.Capture(history, 1.0f, 1.2f, 7);
    Check(!window.Pitch_Known && !window.Pitch_Fast, "mixed slow window: no window evidence, not a fast one");

    // ... but the packet the shot matched is: its own pitch, slow
    const Defense_Context up = Pose(1.0f, 0, 200.f), down = Pose(1.1f, 1, 200.f);
    Check(Classic_Pitch_Evidence(window, true, up, 7) == 0, "matched slow packet, pitch up");
    Check(Classic_Pitch_Evidence(window, true, down, 7) == 1, "matched slow packet, pitch down");
    Check(Classic_Pitch_Evidence(window, false, down, 7) == -1, "no matched packet, no evidence");
    Check(Classic_Pitch_Evidence(window, true, Pose(1.1f, 1, 305.f), 7) == -1, "packet at the evidence speed is not evidence");
    Check(Classic_Pitch_Evidence(window, true, Pose(1.1f, 1, 1200.f), 7) == -1, "fast packet is not evidence");
    Check(Classic_Pitch_Evidence(window, true, Pose(1.1f, 1, std::numeric_limits<float>::quiet_NaN()), 7) == -1,
        "unreadable speed is not slow");
    Check(Classic_Pitch_Evidence(window, true, Pose(1.1f, 1, std::numeric_limits<float>::infinity()), 7) == -1,
        "infinite speed is not slow");
    Check(Classic_Pitch_Evidence(window, true, Pose(1.1f, 1, 200.f, true), 7) == -1, "a firing packet is not evidence");
    Check(Classic_Pitch_Evidence(window, true, Pose(1.1f, -1, 200.f), 7) == -1, "unknown pitch is not evidence");
    Check(Classic_Pitch_Evidence(window, true, down, 8) == -1, "another configuration epoch is not evidence");
    Defense_Context other = down; other.Classic = false;
    Check(Classic_Pitch_Evidence(window, true, other, 7) == -1, "non-classic packet is not evidence");

    // A window with a fast packet in it stays rejected whatever the matched packet says
    Defense_History fast_history;
    fast_history.Record_Context(Pose(2.0f, 0, 1200.f));
    fast_history.Record_Context(Pose(2.1f, 1, 200.f));
    Classic_Defense_Feedback fast_window;
    fast_window.Capture(fast_history, 2.0f, 2.2f, 7);
    Check(fast_window.Pitch_Fast, "window with a fast packet is flagged fast");
    Check(Classic_Pitch_Evidence(fast_window, true, Pose(2.1f, 1, 200.f), 7) == -1, "fast window stays rejected");

    // A clean one-pitch slow window is used as before, matched packet or not
    Defense_History clean;
    clean.Record_Context(Pose(3.0f, 1, 100.f));
    clean.Record_Context(Pose(3.1f, 1, 100.f));
    Classic_Defense_Feedback clean_window;
    clean_window.Capture(clean, 3.0f, 3.2f, 7);
    Check(clean_window.Pitch_Known, "clean slow window is known");
    Check(Classic_Pitch_Evidence(clean_window, false, Pose(0.f, 0, 0.f), 7) == 1, "window pitch wins");

    std::printf("aa4_pitch_evidence passed\n");
    return 0;
}
