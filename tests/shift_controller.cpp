#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

unsigned int V7_Session = 1;
void Statistics_Log(const char*, ...) {}
double V7_Now_Ms() { return 0.; }
struct Network { float Ack_Timeout(float) const { return .5f; } } V7_Network;
#include "../src/network/Shift_Controller.hpp"

void Check(bool ok, const char* name)
{
    if (!ok) { std::printf("FAIL %s\n", name); std::exit(1); }
}

void Submit(V7_Shift_Controller& shift, int count, int first, int tick, float now)
{
    shift.Begin(count, tick - 1, true);
    for (int ordinal = 0; ordinal <= count; ++ordinal)
    {
        shift.Ordinal = ordinal;
        shift.Command(first + ordinal, tick + ordinal);
    }
    shift.Serialized(first, first + count, now);
    Check(shift.Waiting, "complete serialized trial awaits acknowledgement");
    shift.In_Burst = false; // CL_Move finishes the emitted burst before its acknowledgement arrives.
}

int main()
{
    V7_Shift_Controller shift;
    shift.Local_Ready = true; shift.Mode = 3;
    Check(!shift.Request_Shot(1, 10, 0, 10), "combat cannot burst before observation");
    int input = 10;
    for (int expected : {2, 4, 8, 14, 21})
    {
        Check(shift.Target() == expected, "bounded stage progression");
        for (int trial = 0; trial < 3; ++trial)
        {
            Submit(shift, expected, input, 100, 1.f);
            shift.Observe_Ack(input + expected);
            shift.Observe_Prediction(100 + expected, 1.2f);
            Check(!shift.Faulted && !shift.Waiting, "consistent trial accepted");
            input += 100;
        }
        Check(shift.Verified == expected, "three observations establish the tested window");
    }
    // v7.6.33: an idle-verified window does not carry over to combat; combat bursts climb their own ladder
    shift.Armed = true; shift.Charge = 21;
    Check(shift.Combat_Cap() == 2, "combat ladder starts at the first stage");
    Check(shift.Request_Shot(input, 200, 0, 23) && shift.Extra == 2, "first combat burst is capped at two ticks");
    for (int ordinal = 0; ordinal <= shift.Extra; ++ordinal) { shift.Ordinal = ordinal; shift.Command(input + ordinal, 200 + ordinal); }
    shift.Serialized(input, input + 2, 2.f); shift.In_Burst = false;
    shift.Observe_Ack(input + 2); shift.Observe_Prediction(202, 2.2f);
    Check(!shift.Faulted && shift.Combat_Verified == 2 && shift.Combat_Cap() == 4, "clean combat burst climbs one stage");
    input += 100;
    shift.Armed = true; shift.Charge = 21;
    Check(shift.Request_Shot(input, 300, 0, 23) && shift.Extra == 4, "second combat burst uses the next stage");
    for (int ordinal = 0; ordinal <= shift.Extra; ++ordinal) { shift.Ordinal = ordinal; shift.Command(input + ordinal, 300 + ordinal); }
    shift.Serialized(input, input + 4, 3.f); shift.In_Burst = false;
    shift.Observe_Ack(input + 4); shift.Observe_Prediction(301, 3.2f);
    Check(!shift.Faulted && !shift.Waiting && shift.Combat_Ceiling == 3 && shift.Combat_Failures == 1,
        "rejected combat burst lowers the ceiling below its size without disabling shifting");
    Check(shift.Combat_Cap() == 3, "next combat cap stays under the ceiling");
    input += 100;
    shift.Combat_Failures = V7_Shift_Controller::Combat_Failure_Limit;
    shift.Armed = true; shift.Charge = 21;
    Check(!shift.Request_Shot(input, 400, 0, 23) && !shift.Faulted, "repeated rejections end combat bursts but not idle shifting");
    shift.Combat_Failures = 0; shift.Combat_Ceiling = 21; shift.Combat_Verified = 21;
    shift.Armed = true; shift.Charge = 21;
    Check(shift.Request_Shot(input, 200, 4, 23), "long weapon cycle can use trailing AA commands");
    Check(shift.Extra == 17 && shift.Shot_Limit == 1, "serialization cap and native weapon cycle constrain burst");
    shift.Reset(false); shift.Mode = 1; shift.Armed = true; shift.Charge = 21;
    Check(shift.Combat_Verified == 21, "a session reset keeps the combat ladder of this connection");
    Check(!shift.Request_Shot(input, 200, 0, 23), "double tap requires the weapon cycle to fit");
    Check(shift.Request_Shot(input, 200, 0, 16) && shift.Shot_Limit == 2 && shift.Extra == 21, "extended observed window fits a 150ms weapon cycle plus margin");
    shift.Reset(); shift.Local_Ready = true;
    Submit(shift, 2, 1, 100, 1.f);
    shift.Observe_Ack(3); shift.Observe_Prediction(110, 1.2f);
    Check(shift.Faulted && !shift.Waiting, "tickbase disagreement rolls back");
    shift.Reset(); shift.Local_Ready = true;
    Submit(shift, 2, 1, 100, 1.f); shift.Tick(1.6f);
    Check(shift.Faulted, "missing acknowledgement rolls back");
    // v7.6.33: one position/velocity correction on an acknowledgement is a strike, two of the last three roll back
    shift.Reset(); shift.Local_Ready = true; shift.Mode = 3;
    Check(shift.Combat_Verified == 0 && shift.Combat_Ceiling == 21, "a new connection resets the combat ladder");
    Submit(shift, 2, 1, 100, 1.f);
    shift.Movement_Corrected = true; shift.Observe_Ack(3); shift.Observe_Prediction(102, 1.2f);
    Check(!shift.Faulted && !shift.Waiting && shift.Clean == 0 && shift.Movement_Strikes() == 1, "single correction is not a rollback and not a clean trial");
    Submit(shift, 2, 101, 200, 2.f);
    shift.Observe_Ack(103); shift.Observe_Prediction(202, 2.2f);
    Check(!shift.Faulted && shift.Clean == 1, "clean acknowledgement counts again");
    Check(!shift.Movement_Corrected, "the strike flag is consumed by its acknowledgement");
    Submit(shift, 2, 201, 300, 3.f);
    shift.Movement_Corrected = true; shift.Observe_Ack(203); shift.Observe_Prediction(302, 3.2f);
    Check(shift.Faulted, "two corrections in the last three checked shifts roll back");
    shift.Reset();shift.Local_Ready=true;shift.Mode=3;shift.Extra=4;
    shift.Combat_Rejected(-7);
    Check(shift.Combat_Ceiling==0&&!shift.Faulted&&std::strcmp(shift.Status(),"idle trials only")==0,
        "logged auto burst corrected beyond its window stops combat retries while idle remains available");
    shift.Reset(false);shift.Local_Ready=true;shift.Mode=3;shift.Armed=true;shift.Charge=21;
    Check(shift.Combat_Ceiling==0&&!shift.Request_Shot(501,500,0,23), "same connection cannot re-arm the rejected auto window");
    shift.Reset();shift.Local_Ready=true;shift.Mode=2;shift.Extra=4;shift.Combat_Rejected(-7);
    Check(shift.Combat_Ceiling==3, "explicit manual mode retains its observed combat ladder");
    shift.Reset();shift.Local_Ready=true;shift.Mode=3;shift.Extra=8;shift.Combat_Rejected(-8);
    Check(shift.Combat_Ceiling==0, "an exactly absorbed eight-extra burst stops the logged seven-extra retry");
    std::puts("PASS shift acceptance stages, combat ladder, weapon-cycle limits, serialization bounds, movement strikes and auto clock rejection");
}
