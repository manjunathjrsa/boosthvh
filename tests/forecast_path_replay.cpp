// Flat/open-space path diagnostic using the runtime integrator. This cannot
// replay map collision, head geometry, or the runtime joint candidate selector.
#include "../src/aim/Boost_Combat_Policy.hpp"
#include <cstdio>
int main() {
    float p[3], average[3], cycle, turn, lead, interval;
    while(scanf_s("%f %f %f %f %f %f %f %f %f %f",p,p+1,p+2,average,average+1,average+2,&cycle,&turn,&lead,&interval)==10) {
        float velocity[3], full[3],half[3];
        Boost_Combat_Policy::Velocity_At_Update(average,cycle,turn,velocity);
        auto clear=[](float*,float*,Boost_Combat_Policy::Motion_Trace_Result* hit){*hit={1.f,{0,0,0},0};};
        Boost_Combat_Policy::Simulate_Motion(p,velocity,turn,lead,interval,clear,full);
        Boost_Combat_Policy::Simulate_Motion(p,velocity,turn*.5f,lead,interval,clear,half);
        std::printf("%.6f %.6f %.6f %.6f\n",full[0],full[1],half[0],half[1]);
    }
}
