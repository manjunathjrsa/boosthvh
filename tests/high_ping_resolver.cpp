#include <cassert>
#include <cmath>
#include <cstdio>
#include "../src/aim/Boost_Combat_Policy.hpp"
#include "../src/aim/Combat_Delivery.hpp"
#include "../src/aim/Backtrack_Window.hpp"
#include "../src/aim/Resolver_Animstate.hpp"
#include "../src/prediction/Prediction_Calibration.hpp"
#include "../src/prediction/Forecast_Selection.hpp"
#include "../src/prediction/Sim_Stall.hpp"
#include "../src/anti_aim/Shot_Break_Hold.hpp"

int main()
{
    constexpr float Dt = 0.01f;

    // 1. High-ping Effective_RTT & Max_Unlag Record_Valid checks
    {
        Combat_Command_Timing timing{};
        timing.Valid = true;
        timing.Server_Clock = true;
        timing.Interval = Dt;
        timing.Interpolation = 0.01f;
        timing.Execution_Time = 100.25f;

        // Case A: engine reports full ~200 ms RTT in Outgoing and 0 in Incoming (do NOT inflate with noisy 310 ms event delay)
        timing.Outgoing = 0.20f;
        timing.Incoming = 0.0f;
        timing.Observed_RTT = 0.31f;
        assert(std::fabs(timing.Effective_RTT() - 0.20f) < 0.01f);
        assert(timing.Record_Valid(100.04f));

        // Case B: engine reports one-way Outgoing (~0.10 s) with broken Incoming (0), recovered via Observed_RTT
        timing.Outgoing = 0.10f;
        timing.Incoming = 0.0f;
        timing.Observed_RTT = 0.205f;
        assert(timing.Effective_RTT() >= 0.20f && timing.Effective_RTT() <= 0.22f);

        // Max_Unlag bound: 0.20s sv_maxunlag caps records past 0.20s+dt; default 1.0s keeps 0.30s age inside tol
        timing.Outgoing = 0.20f;
        assert(timing.Record_Valid(99.95f));
        timing.Max_Unlag = 0.20f;
        assert(!timing.Record_Valid(99.95f));
    }

    // 2. Backtrack_Record_Window inspects all 24 slots for high-ping fast updaters
    {
        float times[24]{};
        bool compat[24]{}, breaks[24]{};
        for (int i = 0; i < 24; ++i)
        {
            times[i] = 50.f - i * 0.02f; // 460 ms history span
            compat[i] = true;
        }
        auto valid = [](float t) { return t >= 49.55f && t <= 50.f; };
        Backtrack_Record_Window win;
        win.Build(times, compat, breaks, 24, false, times[18], valid);
        assert(win.Count == 4 && win.Ages[0] == 0 && win.Ages[1] == 1);
        assert(win.Ages[2] == 18); // Slot beyond old 12-record limit reachable
    }

    // 3. Multi-step v34 Pose_Break ramp (+-{75,150,200}) resolution & delayed-feedback anchor safety
    {
        const float Angles[8] = { 0.f, 90.f, -90.f, 45.f, -45.f, 135.f, -135.f, 180.f };
        float Prior[8]{};
        Resolver_Anim_Tracker Tracker;
        Resolver_Anim_Simulate_Packet(Tracker, -135.f, 89.f, 250.f, 0.f, 0, 10.00f, Dt, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        // Enemy runs 3 choked ticks (+75, +150, +200) -> Feet = Sent - 90 => BodyYaw = Eye - Feet = +90 or -90 depending on sign
        // Simulate 4-tick group with negative ramp -> Feet = Eye - 90 => BodyYaw = +90 (Angles[1])
        Resolver_Anim_Simulate_Packet(Tracker, -135.f, 89.f, 250.f, 0.f, 3, 10.04f, Dt, 90.f, 0, 720.f, 3.f, Angles, 8, Prior);
        assert(Prior[1] > 0.f && Prior[2] > 0.f); // Both +-90 ramps recognized as reachable

        // Anchor guard: stale shot_sim (200 ms old) must not clobber current live Tracker.State.Feet
        const float Before_Feet = Tracker.State.Feet;
        Resolver_Anim_Anchor(Tracker, -135.f, 45.f, 9.80f);
        assert(Tracker.State.Feet == Before_Feet);
        // Fresh match anchors cleanly
        Resolver_Anim_Anchor(Tracker, -135.f, -90.f, 10.04f);
        assert(std::fabs(AA_Wrap(Tracker.State.Feet - (-45.f))) < 0.01f);
    }

    // 4. Calibration early activation (Samples >= 3), 80-tick DP Last_Arrival, Sim_Stall jitter, and Forecast_Selection
    {
        Prediction_Calibration cal;
        for (int i = 0; i < 3; ++i) assert(cal.Observe(20.f, 2.f, 1000.f, Dt));
        assert(cal.Applied_Ticks() > 1.0f && cal.Applied_Ticks() <= 3.5f);

        // Usable_Turn_Rate tolerates tiny (<12 deg/s) opposite noise, rejects real zigzag
        assert(Boost_Combat_Policy::Usable_Turn_Rate(0.08f, -0.05f, 1000.f, Dt) > 0.f);
        assert(Boost_Combat_Policy::Usable_Turn_Rate(1.f, -1.f, 1000.f, Dt) == 0.f);

        // 45-tick (~450 ms) high-ping renewal sum across 3-tick chokes (>15 packets, guarded Packets[9])
        unsigned char hist[32];
        for (int i = 0; i < 32; ++i) hist[i] = 3;
        float C[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1]{};
        Boost_Combat_Policy::Cycle_Distribution(hist, 32, C);
        float Last[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1]{};
        float Packets[9]{};
        Boost_Combat_Policy::Last_Arrival(C, 2.f, 1.5f, 45, Last, Packets);
        float sum_last = 0.f, sum_pkts = 0.f;
        for (int t = 0; t <= 45; ++t) sum_last += Last[t];
        for (int p = 0; p < 9; ++p) sum_pkts += Packets[p];
        assert(std::fabs(sum_last - 1.f) < 0.001f);
        assert(std::fabs(sum_pkts - 1.f) < 0.001f);
        assert(Packets[8] > 0.5f); // 15-cycle renewals populate tail bin 8 without overflowing Packets[9]

        // Sim_Stall Snapshot_Clock_Check keeps ~32 ms ping jitter valid
        Snapshot_Clock_Check clk;
        for (int i = 0; i < 20; ++i) clk.Observe(0.032f, Dt);
        assert(clk.Valid);

        // Forecast_Selector handles +-2 tick high-ping horizon jitter
        Forecast_Selector sel;
        Forecast_Identity key{1, 2, 3, 1, 10000, 2};
        Forecast_Parameters models[4]{};
        for (auto& m : models) { m.Valid = true; m.Velocity[0] = 100.f; }
        models[0].Velocity[0] = 220.f;
        float pos[3]{};
        for (int i = 0; i < 18; ++i)
        {
            const float t = 1.f + i * 0.04f;
            pos[0] = i * 4.f;
            sel.Observe(t, t, pos, true, key);
            sel.Stage(t, t, Dt, 20 + (i % 3), pos, true, key, models);
        }
        assert(sel.Completed >= 6);
        assert(sel.Choose(22, true, models, 2.2f) == 1);
    }

    // 5. Shot_Break_Hold_Ticks at max_hold=6: holds early mid-air shots so Hide_Shot crosses >64u, fires immediately when standing/slow
    {
        const float Ref[3] = { 0.f, 0.f, 0.f };
        const float Fast[3] = { 950.f, 0.f, 0.f };
        const float NearBreak[3] = { 46.f, 0.f, 0.f }; // 46 + 2*9.5 = 65 > 64 -> hold 1 tick
        assert(Shot_Break_Hold_Ticks(Ref, NearBreak, Fast, Dt, 4, 14, 6) == 1);
        const float MidAir[3] = { 31.f, 0.f, 0.f }; // Before post-shot tick at 1000 u/s: 31 + 3*10 = 61 <= 64 (fails hold=2), 31 + 4*10 = 71 > 64 (holds 3 at hold=6)
        const float Fast1000[3] = { 1000.f, 0.f, 0.f };
        assert(Shot_Break_Hold_Ticks(Ref, MidAir, Fast1000, Dt, 2, 14, 2) == 0);
        assert(Shot_Break_Hold_Ticks(Ref, MidAir, Fast1000, Dt, 2, 14, 6) == 3);
        const float MidAir667[3] = { 27.f, 0.f, 0.f }; // 27 + 6*6.67 = 67.02 > 64 -> holds 5 ticks within cap 14
        const float Vel667[3] = { 667.f, 0.f, 0.f };
        assert(Shot_Break_Hold_Ticks(Ref, MidAir667, Vel667, Dt, 3, 14, 6) == 5);
        const float Slow[3] = { 250.f, 0.f, 0.f };
        const float Early[3] = { 10.f, 0.f, 0.f };
        assert(Shot_Break_Hold_Ticks(Ref, Early, Slow, Dt, 1, 6, 6) == 0);
    }

    // 6. Mixed 1-tick shot + 6-tick move packet rhythm: Last_Arrival MAP peak beats floored Rhythm_Lead_Ticks(23, 6)=18
    {
        unsigned char mixed[32];
        for (int i = 0; i < 32; ++i) mixed[i] = (i % 3 == 0) ? 1 : 6;
        float C[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1]{};
        Boost_Combat_Policy::Cycle_Distribution(mixed, 32, C);
        float Last[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1]{};
        float Packets[9]{};
        Boost_Combat_Policy::Last_Arrival(C, 2.f, 0.8f, 23, Last, Packets);
        int peak = 1;
        for (int t = 2; t <= 23; ++t)
            if (Last[t] > Last[peak]) peak = t;
        int map_pkts = 0;
        for (int p = 1; p < 9; ++p)
            if (Packets[p] > Packets[map_pkts]) map_pkts = p;
        assert(peak >= 19 && peak <= 23);
        assert(map_pkts >= 4); // Floored 23/6=3 under-predicted mixed 1+6 groups
    }

    std::puts("high_ping_resolver checks passed: Effective_RTT, 24-slot backtrack, v34 pose ramps, 80t DP, MAP cluster & hold=6");
    return 0;
}
