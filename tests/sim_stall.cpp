// r12.3 (Sim_Stall): detection of enemies whose simulation time is frozen while they move, and the time their
// updates are given (src/prediction/Sim_Stall.hpp).
#include "../src/prediction/Sim_Stall.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>

static void Check(bool Ok, const char* Reason)
{
    if (!Ok) { std::printf("FAIL: %s\n", Reason); std::exit(1); }
}

int main()
{
    const float Interval = 0.01f;

    // A normal enemy: his simulation time advances on every update, moving or not. Never stalled.
    {
        Sim_Stall_Tracker T;
        float Sim = 500.f;
        for (int Update = 0; Update < 2000; ++Update)
        {
            Sim += Interval * static_cast<float>(1 + Update % 7);
            Check(T.Observe(Sim, true, Update % 3 != 0, Update * 0.015f, Interval) == Sim_Stall_Tracker::None, "normal enemy: no event");
        }
        Check(!T.Stalled, "normal enemy is never stalled");
    }

    // A choking enemy: snapshots between his packets keep his time and his origin. Never stalled.
    {
        Sim_Stall_Tracker T;
        float Sim = 500.f;
        for (int Snapshot = 0; Snapshot < 1000; ++Snapshot)
        {
            const bool Packet = Snapshot % 8 == 0;
            if (Packet) Sim += 8 * Interval;
            T.Observe(Sim, Packet, Packet, Snapshot * 0.015f, Interval);
        }
        Check(!T.Stalled, "a choking enemy is not stalled");
    }

    // Occasional same-time moves (a push, a respawn) spread over a session: never 3 within a second
    {
        Sim_Stall_Tracker T;
        for (int Event = 0; Event < 100; ++Event)
            T.Observe(700.f, false, true, Event * 1.5f, Interval);
        Check(!T.Stalled, "isolated same-time moves don't start a stall");
    }

    // The TARGET STUCK pattern (3 Dec, 14387.000 with the server at 14387.41): the time sits on a whole second and
    // changes only with the 100-tick base, while most snapshots move him
    {
        Sim_Stall_Tracker T;
        int Started = 0, Ended = 0;
        for (int Snapshot = 0; Snapshot < 600; ++Snapshot)
        {
            const float Real = Snapshot * 0.015f;
            const float Base = 14387.f + std::floor(Real);
            const bool Changed = Snapshot > 0 && std::floor(Real) != std::floor((Snapshot - 1) * 0.015f);
            const auto E = T.Observe(Base, Changed, Snapshot % 5 != 0, Real, Interval);
            Started += E == Sim_Stall_Tracker::Started;
            Ended += E == Sim_Stall_Tracker::Ended;
        }
        Check(Started == 1 && Ended == 0 && T.Stalled, "frozen whole-second time: one stall, kept through base jumps");

        // His time moves on normally again: one sane step ends it
        Check(T.Observe(T.Own_Simulation_Time + 0.03f, true, true, 9.5f, Interval) == Sim_Stall_Tracker::Ended && !T.Stalled,
            "a 1-32 tick step of his own time ends the stall");
    }

    // A stall starts on the third same-time move within 1 s, not before
    {
        Sim_Stall_Tracker T;
        Check(T.Observe(300.f, false, true, 0.0f, Interval) == Sim_Stall_Tracker::None, "1 move");
        Check(T.Observe(300.f, false, true, 0.3f, Interval) == Sim_Stall_Tracker::None, "2 moves");
        Check(T.Observe(300.f, false, true, 0.6f, Interval) == Sim_Stall_Tracker::Started, "3 moves in 1 s start a stall");
    }
    {
        Sim_Stall_Tracker T;
        T.Observe(300.f, false, true, 0.0f, Interval);
        T.Observe(300.f, false, true, 1.2f, Interval);
        Check(T.Observe(300.f, false, true, 2.4f, Interval) == Sim_Stall_Tracker::None, "moves more than 1 s apart don't add up");
    }

    // Which stalled snapshots are taken
    Check(Sim_Stall_Take_Update(true, 5.f, 4.99f), "a moved snapshot is taken");
    Check(!Sim_Stall_Take_Update(false, 5.1f, 5.f), "an unmoved one within 0.3 s is not (he is between packets)");
    Check(Sim_Stall_Take_Update(false, 5.4f, 5.f), "an unmoved one after 0.3 s is (he stands)");

    // Update times
    Check(std::fabs(Sim_Stall_Update_Time(true, 100.5f, 0.01f, true, 100.2f, 0.3f, Interval, 0.f) - 100.49f) < 1e-4f,
        "checked snapshot clock: the snapshot's server tick less the offset");
    Check(std::fabs(Sim_Stall_Update_Time(false, 0.f, 0.f, true, 100.2f, 0.084f, Interval, 0.f) - 100.28f) < 1e-4f,
        "no checked clock: whole ticks of my clock after the last update");
    Check(std::fabs(Sim_Stall_Update_Time(false, 0.f, 0.f, true, 100.2f, 0.f, Interval, 0.f) - 100.21f) < 1e-4f,
        "several snapshots in one frame: one tick after the last update");
    Check(std::fabs(Sim_Stall_Update_Time(true, 100.1f, 0.f, true, 100.2f, 0.f, Interval, 0.f) - 100.21f) < 1e-4f,
        "never at or before the last update");
    Check(Sim_Stall_Update_Time(false, 0.f, 0.f, false, 0.f, 0.f, Interval, 77.f) == 77.f, "first update: the anchor");

    // Snapshot clock check
    {
        Snapshot_Clock_Check C;
        bool Changed = false;
        for (int I = 0; I < 19; ++I) Changed |= C.Observe(0.005f, Interval);
        Check(!Changed && !C.Valid, "fewer than 20 samples: not trusted");
        Check(C.Observe(0.005f, Interval) && C.Valid, "20 agreeing samples: trusted");
        C.Reset();
        Check(!C.Valid && C.Samples == 0 && C.Offset == 0.f, "a new session forgets the trusted clock");
        Check(!C.Observe(5.f, Interval) && !C.Valid && C.Samples == 0,
            "an invalid first sample cannot restore trust from the previous session");
        for (int I = 0; I < 19; ++I) C.Observe(-0.01f, Interval);
        Check(!C.Valid, "the new session needs 20 fresh samples");
        Check(C.Observe(-0.01f, Interval) && C.Valid && std::fabs(C.Offset + 0.01f) < 1e-6f,
            "the new session calibrates its own offset");
        for (int I = 0; I < 200; ++I) C.Observe(0.2f, Interval);
        Check(!C.Valid, "a clock 200 ms off is dropped again");
        Check(!C.Observe(5.f, Interval) && C.Samples > 0, "an absurd sample is ignored");
    }

    std::puts("Sim stall regressions passed: normal and choking enemies never stall, the frozen whole-second pattern stalls once and ends on a sane step, update selection and timing, snapshot clock check");
}
