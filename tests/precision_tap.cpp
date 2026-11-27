#include "../src/aim/Precision_Tap.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
void Check(bool ok,const char* why){if(!ok){std::printf("FAIL %s\n",why);std::exit(1);}}
__declspec(noinline) void Inject_NaN(float* value){volatile unsigned bits=0x7fc00000u;unsigned observed=bits;std::memcpy(value,&observed,4);}
int main(){
    using D=Precision_Tap::Decision;
    Precision_Tap tap;tap.Bind(123,1,1);
    Check(tap.Check(10,100,1.f,.01f,6)==D::Fire,"first native-ready shot has no invented delay");
    tap.Commit(10,1.f,.01f);
    Check(tap.Check(10,100,1.f,.01f,6)==D::Release&&tap.Check(11,101,1.01f,.01f,6)==D::Release,"attack pulses need a release input");
    Check(tap.Check(20,110,1.1f,.02f,6)==D::Recover,"worsening spread starts bounded recovery after native readiness");
    for(int tick=111;tick<116;++tick)Check(tap.Check(20+tick-110,tick,1.f+(tick-100)*.01f,.02f,6)==D::Recover,"hold stays within ready-tick deadline");
    Check(tap.Check(26,116,1.16f,.02f,6)==D::Fire,"deadline ends even if accuracy does not recover");
    Check(tap.Check(27,117,1.17f,.02f,6)==D::Fire,"a rejected geometry candidate cannot restart the spent recovery deadline");
    tap.Commit(26,1.16f,.02f);
    Check(tap.Check(36,126,1.26f,.021f,6)==D::Fire,"similar accuracy retains native cadence");
    Check(tap.Check(37,127,1.27f,.04f,6)==D::Recover,"next opportunity can wait on a new accuracy penalty");
    Check(tap.Check(38,128,1.28f,.01f,6)==D::Fire,"recovered accuracy fires before the deadline");
    Check(tap.Check(39,129,1.29f,.04f,0)==D::Fire,"zero recovery ticks keeps attack pulse policy only");
    tap.Bind(124,1,1);Check(tap.Last_Time<0,"weapon definition change clears recovery");
    tap.Commit(40,2.f,.01f);tap.Bind(124,2,1);Check(tap.Last_Time<0,"session change clears recovery");
    tap.Commit(40,2.f,.01f);tap.Bind(124,2,2);Check(tap.Last_Time<0,"model/life epoch change clears recovery");
    tap.Commit(40,2.f,.01f);Check(tap.Check(50,10,1.f,.1f,6)==D::Fire,"clock rewind cannot reuse a future recovery window");
    float invalid=0;Inject_NaN(&invalid);Check(tap.Check(51,11,1.01f,invalid,6)==D::Invalid,"invalid spread is rejected under fast math");
    Check(Precision_Forecast_Minimum(.04f,true,.25f)==.25f&&Precision_Forecast_Minimum(.3f,true,.25f)==.3f,"precision raises only a weaker forecast threshold");
    Check(Precision_Forecast_Minimum(.04f,false,.25f)==.04f,"disabled precision preserves configured forecast policy");
    std::puts("PASS precision taps: native-ready first shot, pulse release, bounded recovery, recovery arrival, disable, identity/reset and fast-math inputs.");
}
