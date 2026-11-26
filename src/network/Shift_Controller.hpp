#pragma once
#include <algorithm>
#include <cstdlib>

// Included after the session, network monitor, clock and logging declarations.
struct V7_Shift_Controller
{
    bool Local_Ready = false, Faulted = false, In_Burst = false, Trial = false, Waiting = false;
    bool Armed = false, Idle = false;
    bool Checking_Prediction = false;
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
        *this = {}; Local_Ready = local; Faulted = fault; Id = id;
        Verified = verified; Stage = stage; Clean = clean; Clean_Extra = clean_extra;
        Mode = 0; Maximum = 21; Interval = .01f;
        Reason = fault ? "disabled for this connection" : "waiting for idle trial";
    }
    void Fail(const char* reason)
    {
        if (!Faulted) Statistics_Log("SHIFT ROLLBACK -> session %u shift %d | %s | ordinary commands restored", V7_Session, Id, reason);
        Reason = reason; Faulted = true; In_Burst = Waiting = Armed = false; Charge = 0;
    }
    const char* Status() const
    {
        if (!Local_Ready) return "unavailable";
        if (!Mode) return "inactive";
        if (Faulted) return "disabled";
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
        const int extra = (std::min)({Charge, Verified, Maximum, 21 - choked});
        if (extra <= 0) return false;
        const int shots = Mode != 2 && second_ready_ticks > 0 && second_ready_ticks <= extra ? 2 : 1;
        if (Mode == 1 && shots < 2) { Reason = "weapon cycle does not fit the observed window"; return false; }
        Begin(extra, tick - 1, false); First = input; Shot_Limit = shots; return true;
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
        if (std::abs(error) > 2) { Fail("authoritative tickbase disagreed by more than two ticks"); return; }
        Waiting = false; Trial_After = now + .25f;
        if (Trial)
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
        Reason = "prediction-consistent observation; weapon outcome separate";
        Statistics_Log("SHIFT OBSERVED -> shift %d | stage %d | clean trials %d | observed cap %d | %s", Id, Target(), Clean, Verified, Reason);
    }
    void Tick(float now)
    {
        if (Waiting && now < Submitted) { Fail("clock rewound during acknowledgement"); return; }
        if (Waiting && now - Submitted > V7_Network.Ack_Timeout(Interval)) Fail("acknowledgement timeout");
    }
};
