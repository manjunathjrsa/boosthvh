#pragma once
#include <algorithm>
#include "../prediction/Prediction_Timing.hpp"

struct Combat_Command_Timing
{
    float Outgoing = 0.f;
    float Incoming = 0.f;
    float Interval = 0.f;
    float Execution_Time = 0.f;
    float Interpolation = 0.f;
    float Jitter = 0.f;
    float Observed_RTT = 0.f;
    bool Valid = false;
    bool Server_Clock = false;
    unsigned Input = 0, Session = 0;
    float Base_Execution_Time = 0.f;
    float Max_Unlag = 1.f;
    int Planned_Delay_Ticks = 0;

    float Effective_RTT() const
    {
        const float out = Prediction_Time_Finite(Outgoing) && Outgoing > 0.f ? Outgoing : 0.f;
        const float in = Prediction_Time_Finite(Incoming) && Incoming > 0.f ? Incoming : 0.f;
        const float net = out + in;
        const float obs = Prediction_Time_Finite(Observed_RTT) && Observed_RTT > 0.f ? Observed_RTT : 0.f;
        // Only recover missing FLOW_INCOMING when Outgoing looks like half-RTT (<110 ms), never inflate full RTT with event delay.
        const float combined = (out < 0.11f && in <= 0.001f && obs > out * 1.6f + 0.04f)
            ? (std::min)(obs, out * 2.1f + 0.03f) : net;
        return std::clamp(combined, 0.f, 1.f);
    }

    bool Time_Tick(float time, int& tick) const
    {
        if (!Prediction_Time_Finite(time) || time < 0.f || !Prediction_Time_Finite(Interval)
            || Interval <= 0.f || Interval > .1f) return false;
        const float rounded = .5f + time / Interval;
        if (!Prediction_Time_Finite(rounded) || static_cast<double>(rounded) > INT_MAX) return false;
        tick = static_cast<int>(rounded);
        return true;
    }
    int Record_Tick(float simulation) const
    {
        int simulation_tick, interpolation_tick;
        if (!Time_Tick(simulation, simulation_tick) || !Time_Tick(Interpolation, interpolation_tick)
            || simulation_tick > INT_MAX - interpolation_tick) return INT_MIN;
        // The server subtracts TIME_TO_TICKS(lerp) from cmd.tick_count.
        return simulation_tick + interpolation_tick;
    }
    float Correction() const
    {
        int interpolation_tick;
        if (!Prediction_Time_Finite(Outgoing) || Outgoing < 0.f || !Time_Tick(Interpolation, interpolation_tick)) return -1.f;
        const float in = Prediction_Time_Finite(Incoming) && Incoming > 0.f ? Incoming : 0.f;
        const float cap = Prediction_Time_Finite(Max_Unlag) && Max_Unlag > 0.f ? std::clamp(Max_Unlag, 0.05f, 1.f) : 1.f;
        return std::clamp(Outgoing + in + interpolation_tick * Interval, 0.f, cap);
    }
    float Ideal_Record_Time() const
    {
        const float correction = Correction();
        return Valid && Prediction_Time_Finite(Execution_Time) && correction >= 0.f ? Execution_Time - correction : -1.f;
    }

    bool Record_Valid(float simulation) const
    {
        if (!Valid || !Prediction_Time_Finite(simulation) || !Prediction_Time_Finite(Execution_Time)
            || Record_Tick(simulation) == INT_MIN) return false;
        int target_tick;
        if (!Time_Tick(simulation, target_tick)) return false;
        const float age = Execution_Time - simulation;
        const float correction = Correction();
        const float cap = Prediction_Time_Finite(Max_Unlag) && Max_Unlag > 0.f ? std::clamp(Max_Unlag, 0.05f, 1.f) : 1.f;
        const float requested_age = Execution_Time - target_tick * Interval;
        return correction >= 0.f && age >= -Interval && age <= cap + Interval && std::fabs(correction - requested_age) <= .2f;
    }

    float Confirmation_Timeout() const
    {
        if (!Valid) return .5f;
        return std::clamp(Effective_RTT() + 4.f * Jitter + 2.f * Interval, .05f, .75f);
    }
};

template <typename Shot, unsigned int Size>
inline int Combat_Discard_Target(Shot (&queue)[Size], int& count, int target)
{
    int kept = 0;
    const int original = count;
    for (int index = 0; index < count; ++index)
        if (queue[index].Target != target) queue[kept++] = queue[index];
    count = kept;
    return original - kept;
}

inline float Combat_Prediction_Timeout(float latency, float interval)
{
    // Allow a round trip plus two server ticks for confirmation, bounded to avoid an indefinite hold.
    if (!Prediction_Time_Finite(latency) || !Prediction_Time_Finite(interval) || latency < 0.f || interval <= 0.f)
        return 0.5f;
    return std::clamp(2.f * latency + 2.f * interval, 0.05f, 0.5f);
}

inline bool Combat_Wait_For_Prediction(bool same_weapon, float since, float next_attack,
    float last_shot, float timeout)
{
    return same_weapon && next_attack <= last_shot && since >= 0.f && since < timeout;
}

// Optional prediction holds share one budget. Confidence/geometry rejection
// is deliberately separate: exhausting a hold must not force an invalid shot.
struct Combat_Wait_Budget
{
    float Start = 0.f;
    float Last = 0.f;
    bool Active = false;
    bool Had_Hold = false;

    void Reset() { Start = Last = 0.f; Active = Had_Hold = false; }
    float Elapsed(float now) const { return Active && now >= Start ? now - Start : 0.f; }
    // One budget per continuous wait episode. Hold requests come every command while a wait is
    // wanted; a gap over max_gap (no hold asked for, e.g. the target was rejected for another
    // reason) ends the episode, so the next "better moment" gets its own budget instead of
    // finding the old one spent. The callers pass 0.15 s: several ticks, and still longer than
    // a 10 fps frame, so low frame rates don't split one episode.
    bool Hold(float now, float budget, float max_gap = 0.15f)
    {
        if (!Active || now < Last || now - Last > max_gap)
        {
            Start = now;
            Active = true;
            Had_Hold = false;
        }
        Last = now;
        const bool hold = budget > 0.f && now - Start + 0.00001f < budget;
        Had_Hold |= hold;
        return hold;
    }
};

// r12.9.29: a forecast two of his packet cycles long is not worth firing when a one-cycle forecast is a few ticks away.
// 12-10 sessions (646 shots, 614 of them forecasts, lag compensation broken or no record), by the lead the forecast used:
// 100-149 ms 11.7% hit (77 shots), 150-199 ms 20.1% (189), 200-249 ms 8.2% (292), 250+ ms 9.1% (56). The 200 ms bucket is
// the second cycle of a 7-tick choke. The next packet of his resets the age, so the lead falls back to one cycle: hold
// while the lead is over 1.75 cycles (never under 120 ms), for at most one cycle (0.12 s at most), then fire as before.
// Nothing is held for a forecast that is already short, and an exhausted hold never blocks a shot.
inline float Combat_Long_Lead_Limit(float cycle)
{
    if (!Prediction_Time_Finite(cycle) || cycle <= 0.f) return 0.12f;
    return std::clamp(1.75f * cycle, 0.12f, 0.35f);
}

inline bool Combat_Long_Lead_Hold(Combat_Wait_Budget& wait, float lead, float cycle, float now)
{
    if (!Prediction_Time_Finite(lead) || !Prediction_Time_Finite(now) || lead <= Combat_Long_Lead_Limit(cycle)) return false;
    const float budget = Prediction_Time_Finite(cycle) ? std::clamp(cycle, 0.03f, 0.12f) : 0.06f;
    return wait.Hold(now, budget);
}

inline bool Combat_Feedback_Complete(bool has_feedback, float now, float fired, float timeout)
{
    // A newer shot's event cannot prove what happened to this shot.
    return has_feedback || now < fired || now - fired > timeout;
}

inline bool Combat_Apply_Anti_Aim(bool firing, bool preserve_view, bool has_base)
{
    return !firing && !preserve_view && has_base;
}

inline bool Combat_Command_In_Packet(int command, int first, int end)
{
    return static_cast<unsigned int>(command) - static_cast<unsigned int>(first)
        < static_cast<unsigned int>(end) - static_cast<unsigned int>(first);
}

// Global defense must not postpone an otherwise ready aim scan for a
// speculative future lag-compensation break, including saved legacy configs.
inline bool Combat_Defensive_Hold_Enabled(bool global_defense, int configured)
{
    return !global_defense && configured > 0;
}
