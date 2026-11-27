#include "../src/prediction/Source_Animation_Model.hpp"
#include "../src/anti_aim/Anti_Aim_Patterns.hpp"
#include "../src/anti_aim/Anti_Aim_Adaptive.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>

void Check(bool ok, const char* reason)
{
    if (!ok) { std::printf("FAIL %s\n", reason); std::exit(1); }
}

float Reference_Step(float feet, float eye, float interval)
{
    float delta = std::remainder(eye - feet, 360.f);
    float distance = std::fabs(delta);
    float scale = distance <= 45.f ? std::clamp(distance / 45.f, .01f, 1.f) : 1.f;
    float move = 720.f * interval * scale;
    if (distance > 90.f) move = distance - 90.f;
    if (distance < move) feet = eye;
    else if (delta > 0.f) feet += move;
    else feet -= move;
    return std::remainder(feet, 360.f);
}

int main()
{
    std::mt19937 random(20261126);
    double legacy_error = 0., modeled_error = 0.;
    int improved = 0;
    for (int trial = 0; trial < 12000; ++trial)
    {
        const float interval = trial & 1 ? .01f : 1.f / 66.f;
        const float start = static_cast<int>(random() % 360) - 180.f;
        const float base = static_cast<int>(random() % 360) - 180.f;
        const float desired = std::copysign(45.f + random() % 46, random() & 1 ? 1.f : -1.f);
        const int choked = 1 + random() % 14;
        float old_feet = start;
        Source_Animation_Model model;
        for (unsigned int warm = 1; warm <= 3; ++warm)
        {
            model.Prepare(warm, 1, start, true, interval);
            if (warm == 1) Check(model.Guide(base, desired, interval, 75.f) == 75.f, "new seed uses legacy until one continuous command");
            model.Advance(start, interval);
        }
        Check(model.Ready(), "tracked commands enable guidance");
        for (int command = 0; command < choked; ++command)
        {
            model.Prepare(command + 4, 1, start, true, interval);
            const float legacy = Source_Animation_Legacy_Offset(desired, interval, command);
            const float guide = model.Guide(base, desired, interval, legacy, command, choked - command);
            old_feet = Reference_Step(old_feet, base + legacy, interval);
            const float expected = Reference_Step(model.Feet, base + guide, interval);
            model.Advance(base + guide, interval);
            Check(std::fabs(std::remainder(expected - model.Feet, 360.f)) < .001f, "published convergence parity");
        }
        old_feet = Reference_Step(old_feet, base, interval);
        model.Prepare(choked + 4, 1, start, true, interval);
        model.Advance(base, interval);
        const float old_error = std::fabs(std::remainder(old_feet - base - desired, 360.f));
        const float new_error = std::fabs(std::remainder(model.Desync(base) - desired, 360.f));
        legacy_error += old_error;
        modeled_error += new_error;
        improved += new_error + .01f < old_error;
        Check(new_error <= old_error + .02f, "modeled group error does not regress against existing guide");
    }
    Check(improved > 500, "guidance improves short packet groups in the modeled cases");
    double short_old = 0., short_new = 0.; int short_improved = 0;
    for (int trial = 0; trial < 4000; ++trial) {
        const float start = static_cast<int>(random() % 360) - 180.f;
        const float base = static_cast<int>(random() % 360) - 180.f;
        const float desired = std::copysign(45.f + random() % 46, random() & 1 ? 1.f : -1.f);
        const int count = 4 + trial % 4, reset_at = trial % count;
        Source_Animation_Model old_model, new_model;
        float old_feet = start, new_feet = start;
        for (int i = 0; i < count; ++i) {
            if (i == reset_at) { old_model.Reset(); new_model.Reset(); }
            old_model.Prepare(i+1,1,old_feet,true,.01f); new_model.Prepare(i+1,1,new_feet,true,.01f);
            const float legacy = Source_Animation_Legacy_Offset(desired,.01f,i);
            const float old_guide = old_model.Samples >= 3 ? old_model.Guide(base,desired,.01f,legacy,i,count-i) : legacy;
            const float new_guide = new_model.Guide(base,desired,.01f,legacy,i,count-i);
            old_feet = Reference_Step(old_feet,base+old_guide,.01f);
            new_feet = Reference_Step(new_feet,base+new_guide,.01f);
            old_model.Advance(base+old_guide,.01f); new_model.Advance(base+new_guide,.01f);
        }
        old_feet = Reference_Step(old_feet,base,.01f); new_feet = Reference_Step(new_feet,base,.01f);
        const float before = std::fabs(std::remainder(old_feet-base-desired,360.f));
        const float after = std::fabs(std::remainder(new_feet-base-desired,360.f));
        short_old += before; short_new += after; short_improved += after + .01f < before;
    }
    Check(short_new < short_old && short_improved > 100, "short reset groups improve under native-seeded reference model");
    std::printf("RESET MODEL: 4000 short groups, %d improved; modeled total error %.2f -> %.2f degrees (not server measurements)\n",short_improved,short_old,short_new);
    Source_Animation_Model model;
    model.Prepare(0xffffffffu, 1, 50.f, true, .01f);
    model.Advance(100.f, .01f);
    const float feet = model.Feet;
    model.Prepare(0, 1, -70.f, true, .01f);
    Check(model.Feet == feet, "command wrap preserves continuity");
    model.Prepare(2, 1, -70.f, true, .01f);
    Check(model.Feet == -70.f && !model.Ready(), "command gap reseeds and restarts warm-up");
    model.Advance(-70.f,.01f); Check(model.Ready(), "one continuous command enables post-reset guidance");
    model.Prepare(3, 2, 80.f, true, .01f);
    Check(model.Feet == 80.f, "session change reseeds");
    Check(model.Guide(0.f, 180.f, .01f, 75.f) == model.Guide(0.f, 90.f, .01f, 75.f),
        "inherited magnitudes retain the existing 90-degree clamp");
    model.Prepare(4, 2, 80.f, false, .01f);
    Check(!model.Valid && model.Guide(0.f, 90.f, .01f, 75.f) == 75.f, "standing branch uses existing guide");
    volatile unsigned int invalid_bits = 0x7fc00000u;
    const unsigned int raw = invalid_bits;
    float invalid;
    std::memcpy(&invalid, &raw, sizeof(invalid));
    model.Prepare(5, 2, invalid, true, .01f);
    Check(!model.Valid, "invalid native seed rejected under fast math");
    for (int arm = 0; arm < 4; ++arm)
    {
        Anti_Aim_Pattern_Config config;
        Anti_Aim_Defense_Profile(config, arm);
        Check(config.Minimum_Desync >= 45.f && config.Maximum_Desync <= 90.f
            && config.Minimum_Desync <= config.Maximum_Desync && config.Yaw_Range <= 25.f, "joint profiles honor configured limits");
    }
    Defense_History history;
    Defense_Context context;
    context.Time = 10.f; context.Anti_Aim = true; context.Choked = context.Desync_Commands = 5;
    context.Condition = 0; context.Pattern_Arm = 2; context.Pattern_Family = 11;
    history.Record_Context(context);
    Anti_Aim_Pattern_Feedback legacy, profiles;
    legacy.Capture(history, 10.1f);
    profiles.Capture(history, 10.1f, 11);
    Check(legacy.Known == 0.f && profiles.Known > .7f, "profile feedback stays with its submitted policy family");
    std::printf("PASS 12000 modeled groups, %d improved, total modeled yaw error %.2f -> %.2f degrees; lifecycle, profile bounds and attribution\n", improved, legacy_error, modeled_error);
}
