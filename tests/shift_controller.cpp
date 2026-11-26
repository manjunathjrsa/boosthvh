#include <cstdarg>
#include <cstdio>
#include <cstdlib>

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
    shift.Armed = true; shift.Charge = 21;
    Check(shift.Request_Shot(input, 200, 4, 23), "long weapon cycle can use trailing AA commands");
    Check(shift.Extra == 17 && shift.Shot_Limit == 1, "serialization cap and native weapon cycle constrain burst");
    shift.Reset(false); shift.Mode = 1; shift.Armed = true; shift.Charge = 21;
    Check(!shift.Request_Shot(input, 200, 0, 23), "double tap requires the weapon cycle to fit");
    Check(shift.Request_Shot(input, 200, 0, 16) && shift.Shot_Limit == 2 && shift.Extra == 21, "extended observed window fits a 150ms weapon cycle plus margin");
    shift.Reset(); shift.Local_Ready = true;
    Submit(shift, 2, 1, 100, 1.f);
    shift.Observe_Ack(3); shift.Observe_Prediction(110, 1.2f);
    Check(shift.Faulted && !shift.Waiting, "tickbase disagreement rolls back");
    shift.Reset(); shift.Local_Ready = true;
    Submit(shift, 2, 1, 100, 1.f); shift.Tick(1.6f);
    Check(shift.Faulted, "missing acknowledgement rolls back");
    std::puts("PASS shift acceptance stages, weapon-cycle limits, serialization bounds and rollback");
}
