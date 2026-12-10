#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// Passive measurements only. These types neither select commands nor write engine state.
inline bool Diagnostic_Finite(double value)
{
    std::uint64_t bits;
    std::memcpy(&bits, &value, sizeof(bits));
    volatile std::uint64_t observed = bits; // Remains valid under /fp:fast.
    return (observed & 0x7ff0000000000000ull) != 0x7ff0000000000000ull;
}

inline unsigned int Diagnostic_Prediction_Field(const char* name)
{
    if (!name) return 8;
    if (!std::strcmp(name, "m_vecOrigin") || !std::strcmp(name, "m_vecNetworkOrigin")) return 1;
    if (!std::strcmp(name, "m_vecVelocity") || !std::strcmp(name, "m_vecBaseVelocity")) return 2;
    if (!std::strcmp(name, "m_nTickBase")) return 4;
    return 8; // Other differences can include gameplay transitions; not proof of rubber-banding.
}

struct Diagnostic_Moments
{
    std::uint64_t Count = 0;
    double Mean = 0., M2 = 0., Maximum = 0.;
    void Add(double value)
    {
        if (!Diagnostic_Finite(value) || value < 0.) return;
        const double delta = value - Mean;
        Mean += delta / ++Count;
        M2 += delta * (value - Mean);
        Maximum = (std::max)(Maximum, value);
    }
    double Deviation() const { return Count > 1 ? std::sqrt((std::max)(0., M2 / Count)) : 0.; }
};

struct Diagnostic_Cadence
{
    Diagnostic_Moments Intervals;
    double Last = 0.;
    unsigned int Events = 0, Bunched = 0, Gaps_250ms = 0, Rewinds = 0, Invalid = 0;
    bool Known = false;
    void Observe(double now)
    {
        if (!Diagnostic_Finite(now) || now < 0.) { ++Invalid; return; }
        ++Events;
        if (Known)
        {
            const double elapsed = now - Last;
            if (elapsed < 0.) ++Rewinds;
            else
            {
                Intervals.Add(elapsed);
                Bunched += elapsed < 1.;
                Gaps_250ms += elapsed > 250.;
            }
        }
        Known = true; Last = now;
    }
    double Age(double now) const
    { return Known && Diagnostic_Finite(now) && now >= Last ? now - Last : -1.; }
};

struct Diagnostic_Frames
{
    static constexpr unsigned int Capacity = 2048;
    float Values[Capacity]{};
    Diagnostic_Moments Times;
    unsigned int Stored = 0, Next = 0, Spikes[2]{}, Invalid = 0;
    int Last_Frame = -1;
    double Last_Clock = 0.;
    bool Known = false, Discontinuity = false;
    void Clear_Window() { Times = {}; Stored = Next = 0; Spikes[0] = Spikes[1] = Invalid = 0; }
    bool Observe(int frame, double clock, double milliseconds, bool focused)
    {
        Discontinuity = false;
        if (frame < 0 || !Diagnostic_Finite(clock) || !Diagnostic_Finite(milliseconds)
            || clock < 0. || milliseconds <= 0.) { ++Invalid; return false; }
        if (Known && (frame < Last_Frame || clock < Last_Clock))
        { Clear_Window(); Discontinuity = true; Known = false; }
        if (Known && frame == Last_Frame) return false;
        Known = true; Last_Frame = frame; Last_Clock = clock;
        Times.Add(milliseconds);
        Values[Next++ % Capacity] = static_cast<float>(milliseconds);
        Stored = (std::min)(Stored + 1, Capacity);
        Spikes[focused ? 1 : 0] += milliseconds > 50.;
        return true;
    }
    struct Percentiles { double P95 = 0., P99 = 0.; };
    Percentiles Tail() const
    {
        if (!Stored) return {};
        float sorted[Capacity];
        std::copy(Values, Values + Stored, sorted);
        std::sort(sorted, sorted + Stored);
        return {sorted[(Stored * 95 + 99) / 100 - 1], sorted[(Stored * 99 + 99) / 100 - 1]};
    }
};

struct Diagnostic_CPU
{
    double Last_Wall = 0., Process_Percent = 0., Thread_Percent = 0.;
    std::uint64_t Last_Process = 0, Last_Thread = 0;
    unsigned long Thread_Id = 0;
    bool Known = false;
    bool Observe(double wall, std::uint64_t process, std::uint64_t thread, unsigned long id)
    {
        if (!Diagnostic_Finite(wall) || wall < 0.) return false;
        const bool comparable = Known && wall > Last_Wall && process >= Last_Process
            && thread >= Last_Thread && Thread_Id == id;
        if (comparable)
        {
            // CPU counters are in 100 ns; wall time is milliseconds. 100% is one logical CPU.
            Process_Percent = (process - Last_Process) * .01 / (wall - Last_Wall);
            Thread_Percent = (thread - Last_Thread) * .01 / (wall - Last_Wall);
        }
        Last_Wall = wall; Last_Process = process; Last_Thread = thread; Thread_Id = id; Known = true;
        return comparable;
    }
};

struct Runtime_Diagnostic_State
{
    Diagnostic_Moments Outgoing, Incoming, Latency_Change, Velocity_Residual;
    Diagnostic_Cadence Snapshots, Send_Calls;
    double Last_Latency_Sample = 0., Previous_Outgoing = 0., Previous_Incoming = 0.;
    bool Latency_Known = false;
    unsigned int Invalid_Latency = 0, Nonpositive_Send_Returns = 0;
    unsigned int Observations = 0, Same_Time_Moves = 0, Simulation_Rewinds = 0, Ground_Transitions = 0, Invalid_Observations = 0;
    struct Player
    {
        std::uintptr_t Identity = 0;
        double Simulation = 0., Received = 0.;
        float Origin[3]{};
        bool Known = false, Ground = false;
    } Players[65]{};

    void Reset() { *this = {}; }
    void Sample_Latency(double now, double outgoing, double incoming)
    {
        if (!Diagnostic_Finite(now) || now < 0. || !Diagnostic_Finite(outgoing) || !Diagnostic_Finite(incoming)
            || outgoing < 0. || incoming < 0. || outgoing >= 2. || incoming >= 2.)
        { ++Invalid_Latency; return; }
        if (Latency_Known && now < Last_Latency_Sample) Latency_Known = false;
        if (Latency_Known && now - Last_Latency_Sample < 100.) return;
        if (Latency_Known)
        {
            Latency_Change.Add(std::fabs(outgoing - Previous_Outgoing) * 1000.);
            Latency_Change.Add(std::fabs(incoming - Previous_Incoming) * 1000.);
        }
        Outgoing.Add(outgoing * 1000.); Incoming.Add(incoming * 1000.);
        Previous_Outgoing = outgoing; Previous_Incoming = incoming;
        Last_Latency_Sample = now; Latency_Known = true;
    }
    void Observe_Player(int slot, std::uintptr_t identity, double now, double simulation,
        const float* origin, const float* velocity, bool ground, bool fresh)
    {
        if (slot < 1 || slot > 64 || !identity || !origin || !velocity
            || !Diagnostic_Finite(now) || now < 0. || !Diagnostic_Finite(simulation))
        { ++Invalid_Observations; return; }
        for (int axis = 0; axis < 3; ++axis)
            if (!Diagnostic_Finite(origin[axis]) || !Diagnostic_Finite(velocity[axis]))
            { ++Invalid_Observations; return; }
        auto& previous = Players[slot]; ++Observations;
        if (previous.Known && previous.Identity == identity && !fresh && now >= previous.Received)
        {
            const double dt = simulation - previous.Simulation;
            double moved2 = 0., residual2 = 0.;
            for (int axis = 0; axis < 3; ++axis)
            {
                const double delta = static_cast<double>(origin[axis]) - previous.Origin[axis];
                moved2 += delta * delta;
                if (dt > 0. && dt <= 1.)
                { const double difference = delta / dt - velocity[axis]; residual2 += difference * difference; }
            }
            Same_Time_Moves += dt == 0. && moved2 > .01;
            Simulation_Rewinds += dt < 0.;
            Ground_Transitions += ground != previous.Ground;
            if (dt > 0. && dt <= 1.) Velocity_Residual.Add(std::sqrt(residual2));
        }
        previous.Identity = identity; previous.Simulation = simulation; previous.Received = now;
        std::copy(origin, origin + 3, previous.Origin);
        previous.Known = true; previous.Ground = ground;
    }
    unsigned int Stale_Recent_Players(double now) const
    {
        unsigned int count = 0;
        for (const auto& player : Players)
            count += player.Known && now - player.Received > 250. && now - player.Received <= 1000.;
        return count; // Recently observed slots, not a count of alive/visible players.
    }
    void Clear_Window()
    {
        Outgoing = {}; Incoming = {}; Latency_Change = {}; Velocity_Residual = {};
        const auto clear = [](Diagnostic_Cadence& cadence)
        { const double last = cadence.Last; const bool known = cadence.Known; cadence = {}; cadence.Last = last; cadence.Known = known; };
        clear(Snapshots); clear(Send_Calls);
        Invalid_Latency = Nonpositive_Send_Returns = Observations = Same_Time_Moves = Simulation_Rewinds = Ground_Transitions = Invalid_Observations = 0;
    }
};
