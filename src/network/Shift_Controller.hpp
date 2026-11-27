#pragma once
#include <algorithm>
#include <cstdlib>

// Included after the session, network monitor, clock and logging declarations.
//
// v7.6.33, from every shift logged to 27 Nov (v7.6.1 excluded):
// - Idle trials shift in the packet right after their charge and passed 140 acknowledgements with tickbase error 0.
//   All seven combat bursts used a charge held 3-78 s and none passed: five were corrected by almost exactly their
//   extra ticks (-15/14, -20/21, -23/20, -18/17, -21/21), which is what a held charge that the server's clock
//   correction already absorbed looks like. A window verified by idle trials therefore does not carry over to
//   combat. Combat bursts climb their own ladder from the first stage; a rejected one lowers the combat ceiling
//   below its size and restores ordinary commands without disabling shifting; three rejections end combat bursts
//   for the connection (idle trials keep running).
// - Position/velocity corrections hit 2.7% of all acknowledged snapshots whether or not a shift was in flight
//   (346 of 12,848 in the v7.6.32 session, mostly in the air at 450-1250 u/s), and one of them disabled shifting
//   for the connection twice. A correction on a shift's acknowledgement is now a strike: that shift is not
//   counted as clean, and shifting is disabled only when 2 of the last 3 checked shifts were corrected (about
//   0.2% by chance at that rate).
struct V7_Shift_Controller
{
    bool Local_Ready = false, Faulted = false, In_Burst = false, Trial = false, Waiting = false;
    bool Armed = false, Idle = false;
    bool Checking_Prediction = false, Movement_Corrected = false;
    int Combat_Verified = 0, Combat_Ceiling = 21, Combat_Failures = 0, Movement_History = 0, Movement_Checks = 0;
    float Armed_Time = 0.f, Armed_Hold = -1.f;
    static constexpr int Combat_Failure_Limit = 3;
    int Mode = 0, Maximum = 21, Stage = 0, Clean = 0, Clean_Extra = 0, Charge = 0, Verified = 0;
    int Id = 0, Ordinal = 0, Extra = 0, First = 0, Last = 0, Base_Tick = 0, Expected_Tick = 0;
    int Emitted = 0, Burst_Shots = 0, Event_Count = 0, Ack_Command = 0, Shot_Limit = 1;
    float Submitted = 0.f, Interval = .01f, Trial_After = 0.f;
    double Scan_Start = 0.;
    const char* Reason = "waiting for client validation";
    int Stages[5] = {2, 4, 8, 14, 21};

    void Reset(bool connection = true)
    {
        const bool local = Local_Ready, fault = connection ? false : Faulted;
        const int id = Id, verified = connection ? 0 : Verified;
        const int stage = connection ? 0 : Stage, clean = connection ? 0 : Clean, clean_extra = connection ? 0 : Clean_Extra;
        const int combat_verified = connection ? 0 : Combat_Verified, combat_ceiling = connection ? 21 : Combat_Ceiling;
        const int combat_failures = connection ? 0 : Combat_Failures;
        const int movement_history = connection ? 0 : Movement_History, movement_checks = connection ? 0 : Movement_Checks;
        *this = {}; Local_Ready = local; Faulted = fault; Id = id;
        Verified = verified; Stage = stage; Clean = clean; Clean_Extra = clean_extra;
        Combat_Verified = combat_verified; Combat_Ceiling = combat_ceiling; Combat_Failures = combat_failures;
        Movement_History = movement_history; Movement_Checks = movement_checks;
        Mode = 0; Maximum = 21; Interval = .01f;
        Reason = fault ? "disabled for this connection" : "waiting for idle trial";
    }
    void Fail(const char* reason)
    {
        if (!Faulted) Statistics_Log("SHIFT ROLLBACK -> session %u shift %d | %s | ordinary commands restored", V7_Session, Id, reason);
        Reason = reason; Faulted = true; In_Burst = Waiting = Armed = false; Charge = 0;
    }
    // The largest combat burst to try: one stage above the largest clean combat burst, under the ceiling that
    // rejections set and never above the idle-verified window
    int Combat_Cap() const
    {
        if (Combat_Failures >= Combat_Failure_Limit) return 0;
        int cap = Stages[4];
        for (int stage : Stages) if (stage > Combat_Verified) { cap = stage; break; }
        return (std::max)(0, (std::min)({cap, Combat_Ceiling, Verified}));
    }
    // A rejected combat burst: ordinary commands come back; shifting stays available below the rejected size
    void Combat_Rejected(int error)
    {
        ++Combat_Failures;
        Combat_Ceiling = (std::max)(0, (std::min)(Combat_Ceiling, Extra - 1));
        const bool auto_clock_rejected=Mode==3&&std::abs(error)>=Extra+2;
        if(auto_clock_rejected)Combat_Ceiling=0;
        Combat_Verified = (std::min)(Combat_Verified, Combat_Ceiling);
        In_Burst = Waiting = Armed = false; Charge = 0;
        Reason = auto_clock_rejected ? "auto combat clock rejected beyond its extra window; idle trials only"
            : Combat_Failures >= Combat_Failure_Limit ? "combat bursts rejected repeatedly; idle trials only"
            : "combat burst rejected; combat ceiling lowered";
        Statistics_Log("SHIFT ROLLBACK -> session %u shift %d | combat burst of %d corrected by %d ticks | combat ceiling %d, next combat cap %d | %d of %d combat rejections | ordinary commands restored, shifting stays available",
            V7_Session, Id, Extra, error, Combat_Ceiling, Combat_Cap(), Combat_Failures, Combat_Failure_Limit);
    }
    // Checked acknowledgements among the last three whose snapshot corrected position or velocity
    int Movement_Strikes() const
    {
        return __builtin_popcount(static_cast<unsigned>(Movement_History & 7));
    }
    const char* Status() const
    {
        if (!Local_Ready) return "unavailable";
        if (!Mode) return "inactive";
        if (Faulted) return "disabled";
        if(Mode==3&&Combat_Ceiling==0&&!In_Burst&&!Waiting)return "idle trials only";
        if (In_Burst) return Trial ? "trial" : "burst";
        if (Waiting) return "awaiting acknowledgement";
        if (Armed) return "ready";
        return Charge ? "charging" : "idle";
    }
    int Target() const { return (std::min)(Stages[std::clamp(Stage, 0, 4)], std::clamp(Maximum, 0, 21)); }
    void Begin(int extra, int base_tick, bool trial)
    {
        Extra = std::clamp(extra, 0, 21); Base_Tick = base_tick;
        if (trial && Clean_Extra != Extra) { Clean = 0; Clean_Extra = Extra; }
        In_Burst = Extra > 0; Trial = trial; Ordinal = Emitted = Burst_Shots = 0;
        First = Last = Expected_Tick = Event_Count = 0; Armed = false; ++Id;
        Scan_Start = V7_Now_Ms();
        Reason = trial ? "automatic idle trial" : "experimental combat burst";
        Statistics_Log("SHIFT ATTEMPT -> session %u shift %d | %s | extra %d | previously observed cap %d", V7_Session, Id, Reason, Extra, Verified);
    }
    bool Request_Shot(int input, int tick, int choked, int second_ready_ticks)
    {
        if (In_Burst || Waiting || Faulted || !Local_Ready || !Mode || !Armed || Maximum <= 0) return false;
        const int extra = (std::min)({Charge, Verified, Maximum, 21 - choked, Combat_Cap()});
        if (extra <= 0) { if (Combat_Cap() <= 0) Reason = "combat bursts rejected repeatedly; idle trials only"; return false; }
        const int shots = Mode != 2 && second_ready_ticks > 0 && second_ready_ticks <= extra ? 2 : 1;
        if (Mode == 1 && shots < 2) { Reason = "weapon cycle does not fit the observed window"; return false; }
        Begin(extra, tick - 1, false); First = input; Shot_Limit = shots;
        Statistics_Log("SHIFT COMBAT -> session %u shift %d | extra %d of charge %d | combat cap %d ceiling %d clean %d | idle-verified %d | charge held %.2f s | choked %d",
            V7_Session, Id, Extra, Charge, Combat_Cap(), Combat_Ceiling, Combat_Verified, Verified, Armed_Hold, choked);
        return true;
    }
    void Command(int input, int tick)
    {
        if (!In_Burst) return;
        if (!First) First = input;
        Last = input; Expected_Tick = tick; ++Emitted;
    }
    void Serialized(int first, int last, float now)
    {
        if (!In_Burst || Last < first || Last > last || Ordinal != Extra) return;
        Submitted = now; Waiting = true; Charge = 0;
        Statistics_Log("SHIFT SERIALIZED -> session %u shift %d | commands %d..%d | generated %d | shots created %d | server support unconfirmed",
            V7_Session, Id, First, Last, Emitted, Burst_Shots);
    }
    void Observe_Ack(int command) { if (command > Ack_Command) Ack_Command = command; }
    void Observe_Prediction(int tick, float now)
    {
        if (!Waiting || Ack_Command < Last || Ack_Command - Last > 90) return;
        const int expected = Expected_Tick + Ack_Command - Last;
        const int error = tick - expected;
        Statistics_Log("SHIFT ACK -> session %u shift %d | acknowledged command %d | tickbase error %d | round trip %.0f ms",
            V7_Session, Id, Ack_Command, error, (now - Submitted) * 1000.f);
        const bool corrected = Movement_Corrected;
        Movement_Corrected = false;
        if (std::abs(error) > 2)
        {
            if (!Trial) { Combat_Rejected(error); return; }
            Fail("authoritative tickbase disagreed by more than two ticks"); return;
        }
        Movement_History = ((Movement_History << 1) | (corrected ? 1 : 0)) & 7;
        Movement_Checks = (std::min)(Movement_Checks + 1, 3);
        if (corrected)
        {
            Statistics_Log("SHIFT MOVEMENT -> session %u shift %d | position/velocity corrected on its acknowledgement | %d of the last %d checked shifts | %s",
                V7_Session, Id, Movement_Strikes(), Movement_Checks, Movement_Strikes() >= 2 ? "rolling back" : "not counted as clean; shifting continues");
            if (Movement_Strikes() >= 2) { Fail("movement prediction corrected on 2 of the last 3 acknowledged shifts"); return; }
        }
        Waiting = false; Trial_After = now + .25f;
        if (!Trial && !corrected) Combat_Verified = (std::max)(Combat_Verified, (std::min)(Extra, Combat_Ceiling));
        if (Trial && corrected) Clean = 0;
        else if (Trial)
        {
            ++Clean;
            if (Clean >= 3)
            {
                Verified = (std::max)(Verified, Extra); Clean = 0;
                if (Extra >= Target())
                {
                    if (Stage < 4 && Target() < Maximum) ++Stage;
                    else Clean = 3;
                }
            }
        }
        Reason = corrected ? "movement corrected on acknowledgement; not counted" : "prediction-consistent observation; weapon outcome separate";
        Statistics_Log("SHIFT OBSERVED -> shift %d | stage %d | clean trials %d | observed cap %d | %s | %s, combat cap %d ceiling %d",
            Id, Target(), Clean, Verified, Reason, Trial ? "idle trial" : "combat burst", Combat_Cap(), Combat_Ceiling);
    }
    void Tick(float now)
    {
        if (Waiting && now < Submitted) { Fail("clock rewound during acknowledgement"); return; }
        if (Waiting && now - Submitted > V7_Network.Ack_Timeout(Interval)) Fail("acknowledgement timeout");
    }
};
