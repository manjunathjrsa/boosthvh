#pragma once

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
        if (!(Sample > -1.f && Sample < 1.f)) return false;

        Offset = Samples == 0 ? Sample : Offset + 0.05f * (Sample - Offset);

        if (Samples < 1000000) ++Samples;

        const float Limit = 2.5f * Interval;

        const bool Now = Samples >= 20 && Offset <= Limit && Offset >= -Limit;

        if (Now == Valid) return false;

        Valid = Now;

        return true;
    }
};
