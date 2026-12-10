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

    // r12.9.22: chords of a stalled enemy timed with my clock. A strafer on a circle (1200 u/s, 150 deg/s) seen every
    // 2-3 ticks with times rounded to my 10 ms ticks: single-update velocities are far off, merged chords are close.
    {
        const float Speed = 1200.f, Turn = 2.618f, Radius = Speed / Turn;
        Stall_Chords Chords;
        Stall_Chords::Result R = {};
        float Real = 100.f, Worst_Single = 0.f, Worst_Merged = 0.f, Previous_Time = 0.f, Previous_Origin[3] = {};
        unsigned Seed = 12345u;
        int Merged_Estimates = 0;
        for (int Snapshot = 0; Snapshot < 120; ++Snapshot)
        {
            Seed = Seed * 1664525u + 1013904223u;
            Real += 0.012f + 0.004f * static_cast<float>((Seed >> 16) % 7);          // 12-36 ms between snapshots
            const float Stamp = std::floor(Real / Interval + 0.5f) * Interval;       // my clock's whole ticks
            const float Origin[3] = { Radius * std::sin(Turn * Real), Radius * (1.f - std::cos(Turn * Real)), 0.f };
            if (Snapshot > 0 && Stamp > Previous_Time)
            {
                const float Step = Stamp - Previous_Time;
                const float Single = std::hypot((Origin[0] - Previous_Origin[0]) / Step - Speed * std::cos(Turn * Real),
                    (Origin[1] - Previous_Origin[1]) / Step - Speed * std::sin(Turn * Real));
                if (Snapshot > 40) Worst_Single = Worst_Single > Single ? Worst_Single : Single;
            }
            if (Stamp > Previous_Time)
            {
                Chords.Add(Stamp, Origin);
                if (Chords.Estimate(R))
                {
                    ++Merged_Estimates;
                    Check(R.Span >= Stall_Chords::Minimum_Span - 1e-5f && R.Previous_Span >= Stall_Chords::Minimum_Span - 1e-5f,
                        "merged chords are at least 50 ms");
                    // The chord's mean velocity belongs to its middle: Speed along the heading half a span back
                    const float Middle = Real - R.Span * 0.5f;
                    if (Snapshot > 40)
                    {
                        const float Merged = std::hypot(R.Velocity[0] - Speed * std::cos(Turn * Middle),
                            R.Velocity[1] - Speed * std::sin(Turn * Middle));
                        Worst_Merged = Worst_Merged > Merged ? Worst_Merged : Merged;
                    }
                }
                Previous_Time = Stamp;
                for (int Axis = 0; Axis < 3; ++Axis) Previous_Origin[Axis] = Origin[Axis];
            }
        }
        Check(Merged_Estimates > 60, "a steady stream of snapshots yields merged chords");
        Check(Worst_Single > 150.f, "single 2-3 tick chords are far off the true velocity (the problem)");
        Check(Worst_Merged < 0.35f * Worst_Single, "merged chords are much closer to the true velocity");
    }

    // Stall_Chords edge cases
    {
        Stall_Chords Chords;
        Stall_Chords::Result R = {};
        const float Start[3] = { 0.f, 0.f, 0.f };
        Check(!Chords.Estimate(R), "no samples: no estimate");
        // Two chords of 60 ms each at 500 u/s along x, 100 u/s up, one update every 20 ms
        for (int Index = 0; Index <= 6; ++Index)
        {
            const float Time = 50.f + 0.02f * static_cast<float>(Index);
            const float Origin[3] = { 500.f * 0.02f * static_cast<float>(Index), 0.f, 100.f * 0.02f * static_cast<float>(Index) };
            Chords.Add(Time, Origin);
            if (Index < 5) Check(!Chords.Estimate(R), "less than two full chords of history: keep the single-update values");
        }
        Check(Chords.Estimate(R), "two full chords");
        Check(std::fabs(R.Velocity[0] - 500.f) < 0.5f && std::fabs(R.Velocity[2] - 100.f) < 0.5f && std::fabs(R.Span - 0.06f) < 1e-4f,
            "newest chord: velocity and span (vertical velocity too)");
        Check(std::fabs(R.Previous_Velocity[0] - 500.f) < 0.5f && std::fabs(R.Previous_Span - 0.06f) < 1e-4f, "previous chord");

        // Time going back (new map, new life) forgets the old samples
        Chords.Add(10.f, Start);
        Check(Chords.Count == 1 && !Chords.Estimate(R), "a rewound clock restarts the history");

        // A non-finite sample clears it, even under /fp:fast
        for (int Index = 0; Index < 8; ++Index)
        {
            const float Origin[3] = { 10.f * static_cast<float>(Index), 0.f, 0.f };
            Chords.Add(20.f + 0.03f * static_cast<float>(Index), Origin);
        }
        Check(Chords.Estimate(R), "a second history is usable");
        const float Bad[3] = { std::nanf(""), 0.f, 0.f };
        Chords.Add(21.f, Bad);
        Check(Chords.Count == 0, "a non-finite origin clears the history");

        // Updates a second apart are not chords of a moving enemy: leave the single-update values
        Chords.Reset();
        for (int Index = 0; Index < 6; ++Index) Chords.Add(30.f + 0.5f * static_cast<float>(Index), Start);
        Check(!Chords.Estimate(R), "chords over 0.32 s are refused");

        // The ring keeps the newest samples when it fills
        Chords.Reset();
        for (int Index = 0; Index < 100; ++Index)
        {
            const float Origin[3] = { 1000.f * 0.01f * static_cast<float>(Index), 0.f, 0.f };
            Chords.Add(40.f + 0.01f * static_cast<float>(Index), Origin);
        }
        Check(Chords.Count == Stall_Chords::Capacity && Chords.Estimate(R) && std::fabs(R.Velocity[0] - 1000.f) < 1.f,
            "a full history still estimates from its newest samples");
    }

    // r12.9.22: which checks are graded by arrival
    Check(Sim_Stall_Check_Uses_Real_Time(true, true, false), "stalled, no snapshot clock: graded by arrival");
    Check(!Sim_Stall_Check_Uses_Real_Time(true, true, true), "stalled with a checked snapshot clock: server time");
    Check(!Sim_Stall_Check_Uses_Real_Time(false, true, false), "a normal enemy: server time");
    Check(!Sim_Stall_Check_Uses_Real_Time(true, false, false), "Sim_Stall off: server time");
    Check(Sim_Stall_Check_Counts_By_Arrival(10.2f, 10.2f) && Sim_Stall_Check_Counts_By_Arrival(10.1f, 10.2f)
        && !Sim_Stall_Check_Counts_By_Arrival(10.21f, 10.2f), "an update counts while it arrived by the shot's answer time");

    std::puts("Sim stall regressions passed: normal and choking enemies never stall, the frozen whole-second pattern stalls once and ends on a sane step, update selection and timing, snapshot clock check, merged chords of a stalled enemy");
}
