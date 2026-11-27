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

    bool Record_Valid(float simulation) const
    {
        if (!Valid || !Prediction_Time_Finite(simulation)) return false;
        const float age = Execution_Time - simulation;
        const float correction = std::clamp(Outgoing + Interpolation, 0.f, 1.f);
        return age >= -Interval && age < 1.f && std::fabs(correction - age) <= .2f;
    }

    float Confirmation_Timeout() const
    {
        if (!Valid) return .5f;
        return std::clamp((std::max)(Outgoing + Incoming, Observed_RTT) + 4.f * Jitter + 2.f * Interval, .05f, .75f);
    }
};

struct Combat_Threat_State
{
    int Target = 0;
    float Time = 0.f;
    constexpr void Observe(int target, float now)
    {
        if (target > 0 && target < 65) { Target = target; Time = now; }
    }
    constexpr bool Recent(int target, float now) const
    {
        return Target != 0 && Target == target && now >= Time && now - Time <= 1.f;
    }
};

struct Combat_Command_Spread_Sample
{
    bool Sampled = false;
    float Value = -1.f;
    template <typename Query> constexpr float Get(Query query)
    {
        if (!Sampled) { Value = query(); Sampled = true; }
        return Value;
    }
};

constexpr int Combat_Fast_Command_Rate(float interval)
{
    if (interval <= 0.f || interval > .1f) return 0;
    if (interval < 1.f / 128.f) return 128;
    const int rate = (int)(1.f / interval + .5f);
    return rate < 20 ? 20 : rate > 128 ? 128 : rate;
}

constexpr bool Combat_Scan_Over_Budget(double elapsed, float limit, bool burst, double burst_elapsed)
{
    return (limit > 0.f && elapsed > limit) || (burst && burst_elapsed > 4.);
}

constexpr float Combat_Confirmation_Limit(float fallback, float cycle, float interval, int margin, bool known_cycle)
{
    if (!known_cycle) return fallback;
    // Account for the existing fire margin plus one tick of cycle quantization.
    // This only shortens the old confirmation cap; native cooldown checks remain.
    const float ready = cycle + ((margin > 0 ? margin : 1) + 1) * interval;
    return ready < fallback ? ready : fallback;
}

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

constexpr bool Combat_Resolver_Context_Matches(int shot_context, int current_context,
    int shot_yaw, int current_yaw)
{
    return shot_context == current_context && shot_yaw == current_yaw;
}

// Scheduling only: unsuccessful timing/penetration attempts must not become yaw
// evidence, but also must not monopolize every recovery probe indefinitely.
struct Combat_Probe_History
{
    int Picks[8]{};
    unsigned int Next = 0, Count = 0;
    constexpr void Record(int candidate)
    {
        Picks[Next++ % 8] = candidate;
        if (Count < 8) ++Count;
    }
    constexpr int Uses(int candidate) const
    {
        int count = 0;
        for (unsigned int index = 0; index < Count; ++index) count += Picks[index] == candidate;
        return count;
    }
    constexpr float Score(float mean, float pending, float context_pending, int candidate) const
    {
        return mean / (1.f + .5f * pending + .5f * context_pending + .5f * Uses(candidate));
    }
};

// Angle indices repeat. A serial identifies the actual attempt, including when
// older feedback arrives after a newer hit or the same angle is tried again.
struct Combat_Resolver_Feedback
{
    unsigned int Epoch = 0, Revision = 0, Last_Shot = 0, Last_Success = 0;
    bool Active = false, Has_Success = false;

    constexpr void Bind(unsigned int epoch, unsigned int revision)
    {
        if (!Active || Epoch != epoch || Revision != revision)
        {
            *this = {};
            Epoch = epoch; Revision = revision; Active = true;
        }
    }
    constexpr void Fired(unsigned int serial, unsigned int epoch, unsigned int revision)
    {
        Bind(epoch, revision);
        Last_Shot = serial;
    }
    constexpr bool Promote(unsigned int serial, unsigned int epoch, unsigned int revision)
    {
        Bind(epoch, revision);
        if (Has_Success && serial - Last_Success >= 0x80000000u) return false;
        Last_Success = serial;
        Has_Success = true;
        return true; // The same shot's hurt and kill may both update memory.
    }
    constexpr bool Can_Roll_Back(unsigned int serial, unsigned int epoch, unsigned int revision) const
    {
        return Active && Epoch == epoch && Revision == revision && Last_Shot == serial
            && (!Has_Success || (serial != Last_Success && serial - Last_Success < 0x80000000u));
    }
};

// v7.6.24 record maintenance order. Only the first visit runs without a budget check, so it is the one build a
// command is sure of. It goes to the aimed target, unless another target's new update has waited
// Combat_Record_Starve_Limit commands in a row and the aimed one was not left waiting last command: then that
// target takes the first visit and the aimed one comes second. When one build alone overruns the budget, the
// aimed target is still built at least every other command and the others take turns, longest waiting first
// (before, a first visit pinned to list index 0 built 100 / 0 / 0 over three such targets). The rest follow by
// commands waited (most first), then when each was last built (oldest first), ties in list order.
// At most 64 entries; returns how many were ordered.
constexpr int Combat_Record_Starve_Limit = 2;

// The aimed target is the first one the aimbot can scan (Valid), not list index 0: the list is sorted by
// priority, threat and value, and the scan skips a target outside the record window. None valid: index 0.
template <typename Valid>
constexpr int Combat_Record_Aimed(int count, Valid valid)
{
    if (count > 64) count = 64;
    for (int index = 0; index < count; ++index) if (valid(index)) return index;
    return 0;
}

template <typename Waited, typename Key>
constexpr int Combat_Record_Order(int count, int aimed, Waited waited, Key key, int* order)
{
    if (count <= 0) return 0;
    if (count > 64) count = 64;
    if (aimed < 0 || aimed >= count) aimed = 0;
    const auto before = [&](int x, int y) { return waited(x) != waited(y) ? waited(x) > waited(y) : key(x) < key(y); };
    order[0] = aimed;
    int size = 1;
    for (int index = 0; index < count; ++index)
    {
        if (index == aimed) continue;
        int at = size;
        while (at > 1 && before(index, order[at - 1])) { order[at] = order[at - 1]; --at; }
        order[at] = index;
        ++size;
    }
    if (size > 1 && waited(aimed) == 0 && waited(order[1]) >= Combat_Record_Starve_Limit)
    {
        order[0] = order[1];
        order[1] = aimed;
    }
    return size;
}

// v7.6.24: per-enemy weapon_fire arrival summary, one log line per enemy per 10 s instead of one per shot.
// A negative gap is a first event or a reset; zero means several events arrived in one batch.
struct Combat_Fire_Cadence
{
    int Events = 0, Batched = 0, Spaced = 0, First = 0;
    float Gap_Sum = 0.f, Gap_Min = 0.f, Next_Log = 0.f;
    constexpr void Observe(float gap_ms)
    {
        ++Events;
        if (gap_ms < 0.f) ++First;
        else if (gap_ms == 0.f) ++Batched;
        else
        {
            Gap_Min = Spaced == 0 || gap_ms < Gap_Min ? gap_ms : Gap_Min;
            Gap_Sum += gap_ms;
            ++Spaced;
        }
    }
    constexpr bool Due(float now) const { return Events > 0 && (now >= Next_Log || now < Next_Log - 20.f); }
    constexpr float Mean() const { return Spaced ? Gap_Sum / Spaced : 0.f; }
    constexpr void Logged(float now)
    {
        const float next = now + 10.f;
        *this = {};
        Next_Log = next;
    }
};
