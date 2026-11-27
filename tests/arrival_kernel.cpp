#include "../src/prediction/Arrival_Calibration.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace Boost_Combat_Policy;
void Check(bool ok,const char* why){if(!ok){std::printf("FAIL %s\n",why);std::exit(1);}}
int main(){
    unsigned int rng=20261127;unsigned comparisons=0;float cycle[25];
    for(int trial=0;trial<128;++trial){
        unsigned char history[32];
        for(auto& length:history){rng=rng*1664525u+1013904223u;length=(unsigned char)(1+(rng>>16)%24);}
        Cycle_Distribution(history,32,cycle);
        const float age=trial%4==0?40.f:(trial%27)*.75f,sigma=trial%3==0?0.f:.25f+(trial%7)*.3f;
        const Arrival_Count_Kernel kernel(cycle,age,sigma,64);
        for(int elapsed=0;elapsed<=64;++elapsed){
            float expected[9],actual[9],last[65];
            Last_Arrival(cycle,age,sigma,elapsed,last,expected);
            kernel.Counts(elapsed,actual);
            for(int count=0;count<9;++count){
                Check(std::fabs(actual[count]-expected[count])<.00003f,"shared kernel preserves independent renewal probabilities, including overdue and 8+ packets");
                ++comparisons;
            }
        }
    }
    float old_score=0;Arrival_Calibration calibrated;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<1000;++i)for(int shift=0;shift<5;++shift)
        old_score=old_score*.8f+std::log((std::max)(1e-4f,Arrival_Calibration::Packet_Chance(cycle,(i%31)*.2f,.9f,20+i%8+shift,2)));
    const double old_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    start=std::chrono::steady_clock::now();
    for(int i=0;i<1000;++i)calibrated.Observe(cycle,(i%31)*.2f,.9f,20+i%8,2);
    const double new_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    Check(Combat_Angle_Finite(old_score)&&calibrated.Checks==1000,"benchmark computations are consumed");
    std::printf("PASS %u arrival probability comparisons; controlled 1000-grade CPU benchmark: five independent hypotheses %.2f ms, seven shared hypotheses %.2f ms. Not gameplay FPS.\n",comparisons,old_ms,new_ms);
}
