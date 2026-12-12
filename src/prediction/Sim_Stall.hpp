#pragma once

#include "Prediction_Timing.hpp"

// r12.3 (Sim_Stall): engine-free decisions for enemies whose simulation time is frozen while they move
// (Post_Data_Update.hpp; tests/sim_stall.cpp).
//
// The server sends a simulation time as an 8-bit tick offset from a 100-tick network base. One more than ~1 s old
// can't be encoded, arrives as offset 0, and the client reads the bare base: a whole second that changes only when the
// base does. That old a time is past sv_maxunlag, so the server's lag compensation keeps only his current position.

struct Sim_Stall_Tracker
{
    // Snapshots that moved him without a new simulation time, within a window that restarts after 1 s without one
    int Score = 0;

    float Last_Move_Real = 0.f;

    bool Stalled = false;

    // His networked simulation time in the previous snapshot (0: none yet)
    float Own_Simulation_Time = 0.f;

    static constexpr int Needed = 3;

    static constexpr float Window = 1.f;

    enum Event { None, Started, Ended };

    // One snapshot of his. Simulation_Changed: his networked simulation time differs from the previous snapshot's;
    // Moved: his origin differs from the previous snapshot's.
    Event Observe(float Own_Simulation, bool Simulation_Changed, bool Moved, float Real_Time, float Interval)
    {
        Event Result = None;

        // A sane step of his own simulation time (1-32 ticks) ends a stall; a stalled one only jumps with the base
        if (Stalled && Simulation_Changed && Own_Simulation_Time != 0.f && Interval > 0.f)
        {
            const float Step = (Own_Simulation - Own_Simulation_Time) / Interval;

            if (Step >= 0.5f && Step <= 32.5f)
            {
                Stalled = false;
                Score = 0;
                Result = Ended;
            }
        }

        Own_Simulation_Time = Own_Simulation;

        if (!Simulation_Changed && Moved)
        {
            if (Real_Time - Last_Move_Real > Window || Real_Time < Last_Move_Real) Score = 0;
            if (Score < 16) ++Score;
            Last_Move_Real = Real_Time;

            if (!Stalled && Score >= Needed)
            {
                Stalled = true;
                Result = Started;
            }
        }

        return Result;
    }
};

// Which snapshots of a stalled enemy are taken as updates: one that moved him, or one after 0.3 s without movement
// (he stands, and his last position must stay fresh for the aimbot's 1 s age limit)
inline bool Sim_Stall_Take_Update(bool Moved, float Real_Time, float Last_Move_Real)
{
    return Moved || Real_Time - Last_Move_Real >= 0.3f || Real_Time < Last_Move_Real;
}

// The time a stalled enemy's update belongs to. With a checked snapshot clock: the snapshot's server tick (curtime
// while reading it, less the measured offset). Otherwise my clock's whole ticks since his last accepted update.
// Never at or before the last accepted update (several snapshots in one frame).
inline float Sim_Stall_Update_Time(bool Snapshot_Clock_Valid, float Snapshot_Time, float Snapshot_Offset,
    bool Has_Last, float Last_Time, float Real_Since_Last, float Interval, float Fallback_Anchor)
{
    float Time;

    if (Snapshot_Clock_Valid) Time = Snapshot_Time - Snapshot_Offset;
    else if (Has_Last)
    {
        float Steps = Interval > 0.f ? static_cast<float>(static_cast<int>(Real_Since_Last / Interval + 0.5f)) : 1.f;
        if (Steps < 1.f) Steps = 1.f;
        Time = Last_Time + Steps * Interval;
    }
    else Time = Fallback_Anchor;

    if (Has_Last && Time <= Last_Time) Time = Last_Time + Interval;

    return Time;
}

// r12.9.22: velocity of a stalled enemy whose updates are timed with my own clock (no checked snapshot clock).
//
// Each snapshot that moves him is an update, 26 ms apart on average (3 Dec - 9 Dec logs: 33,812 stalled updates, 58 ms
// for a normal enemy). Their times are my clock's whole ticks, so a 2-3 tick chord carries up to 5 ms of rounding
// error, about 20% of its length: the speed and above all the turn between two such chords are noise. Replayed over
// the 1,603 extrapolated shots at such enemies (6-9 Dec, forecast to the packet of his the shot found, same lead,
// same turn gate), chords merged to at least 50 ms cut the mean position error from 50.8 to 34.9 units
// (paired -15.8 +- 0.7; 12.5% -> 19.3% of shots within 12 units; 0.04-0.06 s are all within 0.5 units of the best).
// Enemies with a checked snapshot clock (112 shots) and normal enemies (3,969, where it costs 2.5 units) keep the
// per-update chords.
//
// The tracker holds the accepted updates of one such enemy. The newest chord runs from the newest update back to the
// latest one at least Minimum_Span older; the chord before it continues from there by the same rule. Both feed the
// existing velocity and turn code in place of the single-update chords.
struct Stall_Chords
{
    static constexpr int Capacity = 32;

    static constexpr float Minimum_Span = 0.05f;

    // A chord longer than a normal update (32 ticks at most) isn't one: leave the single-update values
    static constexpr float Maximum_Span = 0.32f;

    float Time[Capacity];

    float Origin[Capacity][3];

    int Count = 0;

    struct Result
    {
        float Velocity[3];

        float Span;

        float Previous_Velocity[3];

        float Previous_Span;
    };

    void Reset() { Count = 0; }

    void Add(float Update_Time, const float* Update_Origin)
    {
        // Bit test, not std::isfinite: the release build's /fp:fast lets the compiler fold isfinite to true
        if (!Prediction_Time_Finite(Update_Time) || !Prediction_Time_Finite(Update_Origin[0])
            || !Prediction_Time_Finite(Update_Origin[1]) || !Prediction_Time_Finite(Update_Origin[2]))
        {
            Reset();
            return;
        }

        if (Count > 0 && Update_Time <= Time[Count - 1]) Reset();

        if (Count == Capacity)
        {
            for (int Index = 1; Index < Count; ++Index)
            {
                Time[Index - 1] = Time[Index];
                for (int Axis = 0; Axis < 3; ++Axis) Origin[Index - 1][Axis] = Origin[Index][Axis];
            }
            --Count;
        }

        Time[Count] = Update_Time;

        for (int Axis = 0; Axis < 3; ++Axis) Origin[Count][Axis] = Update_Origin[Axis];

        ++Count;
    }

    bool Estimate(Result& Out) const
    {
        if (Count < 3) return false;

        const int Last = Count - 1;

        int Middle = Last - 1;

        while (Middle >= 0 && static_cast<double>(Time[Last]) - Time[Middle] < Minimum_Span) --Middle;

        if (Middle < 1) return false;

        int First = Middle - 1;

        while (First >= 0 && static_cast<double>(Time[Middle]) - Time[First] < Minimum_Span) --First;

        if (First < 0) return false;

        const double Span = static_cast<double>(Time[Last]) - Time[Middle];

        const double Previous_Span = static_cast<double>(Time[Middle]) - Time[First];

        if (Span > Maximum_Span || Previous_Span > Maximum_Span) return false;

        for (int Axis = 0; Axis < 3; ++Axis)
        {
            Out.Velocity[Axis] = static_cast<float>((static_cast<double>(Origin[Last][Axis]) - Origin[Middle][Axis]) / Span);

            Out.Previous_Velocity[Axis] = static_cast<float>((static_cast<double>(Origin[Middle][Axis]) - Origin[First][Axis]) / Previous_Span);
        }

        Out.Span = static_cast<float>(Span);

        Out.Previous_Span = static_cast<float>(Previous_Span);

        return true;
    }
};

// r12.9.22: PREDICT CHECK grades a shot against his updates' simulation times and my command's server time. A stalled
// enemy timed with my clock (no checked snapshot clock, Update_Server_Timed in the aimbot) has no simulation time in
// that domain: his times are my clock's ticks since his last update and drift from my tickbase. Such a check counts
// his updates by arrival instead: those that reached me by my shot's real time plus my round trip.

inline bool Sim_Stall_Check_Uses_Real_Time(bool Stalled, bool Sim_Stall_Enabled, bool Snapshot_Clock_Valid)
{
    return Stalled && Sim_Stall_Enabled && !Snapshot_Clock_Valid;
}

inline bool Sim_Stall_Check_Counts_By_Arrival(float Update_Real_Time, float Shot_Real_Time)
{
    return Update_Real_Time <= Shot_Real_Time + 0.0005f;
}

// Running check of the snapshot clock against unchoked enemies' simulation time
struct Snapshot_Clock_Check
{
    float Offset = 0.f;

    int Samples = 0;

    bool Valid = false;

    void Reset() { *this = {}; }

    // True when Valid changed
    bool Observe(float Sample, float Interval)
    {
        if (!Prediction_Time_Finite(Sample) || !Prediction_Time_Finite(Interval)
            || Interval <= 0.f || Interval > .1f || !(Sample > -1.f && Sample < 1.f)) return false;

        Offset = Samples == 0 ? Sample : Offset + 0.05f * (Sample - Offset);

        if (Samples < 1000000) ++Samples;

        const float Limit = 4.f * Interval > 0.045f ? 4.f * Interval : 0.045f;

        const bool Now = Samples >= 20 && Offset <= Limit && Offset >= -Limit;

        if (Now == Valid) return false;

        Valid = Now;

        return true;
    }
};
