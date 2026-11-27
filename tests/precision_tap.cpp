#include "../src/aim/Precision_Tap.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
void Check(bool ok,const char* why){if(!ok){std::printf("FAIL %s\n",why);std::exit(1);}}
__declspec(noinline) void Inject_NaN(float* value){volatile unsigned bits=0x7fc00000u;unsigned observed=bits;std::memcpy(value,&observed,4);}
int main(){
    using D=Precision_Tap::Decision;
    Precision_Tap tap;tap.Bind(123,1,1);
    Check(tap.Check(10,1.f)==D::Fire,"first native-ready shot has no added delay");
    tap.Commit(10,1.f);
    Check(tap.Check(10,1.f)==D::Duplicate,"one input cannot create the attack twice");
    Check(tap.Check(11,1.01f)==D::Fire,"adjacent native-ready input has no added release delay");
    for(unsigned int input=11;input<1011;++input){
        const float now=1.f+(input-10)*.01f;
        Check(tap.Check(input,now)==D::Fire,"1000 eligible native-ready inputs cannot be blocked by client recovery");
        tap.Commit(input,now);
    }
    tap.Bind(124,1,1);Check(tap.Last_Time<0,"weapon definition change clears duplicate state");
    tap.Commit(40,2.f);tap.Bind(124,2,1);Check(tap.Last_Time<0,"session change clears duplicate state");
    tap.Commit(40,2.f);tap.Bind(124,2,2);Check(tap.Last_Time<0,"model/life epoch change clears duplicate state");
    tap.Commit(40,2.f);Check(tap.Check(40,1.f)==D::Fire,"clock rewind cannot reuse future duplicate state");
    float invalid=0;Inject_NaN(&invalid);Check(tap.Check(51,invalid)==D::Invalid,"invalid time is rejected under fast math");
    std::puts("PASS precision taps: 1000 consecutive native-ready inputs, duplicate rejection, identity/reset and fast-math inputs; no recovery wait.");
}
