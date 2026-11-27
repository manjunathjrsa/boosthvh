#include "../src/anti_aim/Defense_History.hpp"
#include <cstdio>
#include <cstdlib>
void Check(bool ok, const char* message)
{
    if (!ok) { std::printf("FAIL: %s\n", message); std::exit(1); }
}
int main()
{
    Defense_History history;
    Defense_Context out;
    Check(!history.Find(1.f, out), "no evidence before recording");
    for (int i = 0; i < 200; ++i)
        history.Record(i * .01f, i < 100 ? 1200.f : 600.f, i % 2, (i / 10) % 2);
    Check(history.Find(.905f, out) && out.Speed == 1200.f && out.Fast_Arm == 1,
        "delayed hit belongs to earlier fast context and arm");
    Check(history.Find(1.505f, out) && out.Speed == 600.f && out.Slow_Arm == 0,
        "later hit belongs to medium context");
    Check(!history.Find(-1.f, out), "no future evidence used for past");
    Check(!history.Find(3.f, out), "stale history rejected");
    for (int i = 200; i < 600; ++i) history.Record(i * .01f, 1000.f, 0, 1);
    Check(!history.Find(.9f, out), "overwritten evidence rejected");
    Check(history.Find(5.905f, out) && out.Fast_Arm == 1, "ring wrap");
    history.Record(.1f, 250.f, 1, 0);
    Check(!history.Find(5.9f, out), "clock rewind clears old epoch");
    history.Reset();
    Check(!history.Find(.1f, out), "spawn reset");
    Defense_Exposure_Pressure pressure;
    Check(!pressure.Recent(1,10.f), "no invented visible threat");
    pressure.Observe(1,4,10.f);
    Check(pressure.Recent(1,10.1f)&&!pressure.Recent(2,10.1f)
        &&!pressure.Recent(1,10.13f)&&!pressure.Recent(1,9.f), "visible pressure expires and respects session and clock");
    Check(Defense_Pressure_Cap(7,2.f,.01f,true,0,4)==4
        &&Defense_Pressure_Cap(7,2.f,.01f,true,1,4)==5, "exposed low-speed groups use stable four/five cap");
    Check(Defense_Pressure_Cap(7,2.f,.01f,false,0,4)==7
        &&Defense_Pressure_Cap(7,300.f,.01f,true,0,4)==7
        &&Defense_Pressure_Cap(7,2.f,.01f,true,0,6)==7
        &&Defense_Pressure_Cap(3,2.f,.01f,true,0,4)==3, "unpressured, fast, explicit-minimum and already-short groups are preserved");
    Defense_Context context{};context.Anti_Aim=true;context.Desync_Commands=3;
    context.Condition=0;context.Exposure_Arm=0;context.Choked=4;
    Check(Defense_Exposure_Eligible(context), "completed four-command cap can learn");
    context.Choked=6;
    Check(!Defense_Exposure_Eligible(context), "mid-group trim cannot mislabel six actual commands as four");
    std::puts("Defense history regressions passed");
}
