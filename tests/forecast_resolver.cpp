#include "../src/aim/Combat_Inference.hpp"
#include "../src/aim/Boost_Combat_Policy.hpp"
#include <cassert>
#include <cstdio>
int main() {
    using namespace Combat_Inference;
    Forecast_Learner learner;
    learner.Bind(1,2);
    const signed char groups[3]{1,2,-1};
    learner.Reserve(1,90,0,4,5.f,10);
    assert(learner.Waiting(1) && learner.Waiting(1)->Record==4 && learner.Waiting(1)->Record_Time==5.f);
    assert(!learner.Waiting(2)); // unknown serial
    assert(!learner.Outcome(1,2,10.1f)); // no position grade yet
    assert(learner.Grade(1,groups,3,10.2f)); // body at his true position supports the second pose, not the first
    assert(!learner.Waiting(1));
    assert(learner.Belief.Factor(90,0,1,10.2f)>1);
    assert(learner.Belief.Factor(90,0,0,10.2f)<1);
    assert(learner.Belief.Factor(-90,0,1,10.2f)==1);
    const float learned=learner.Belief.Factor(90,0,1,10.2f);
    assert(!learner.Grade(1,groups,3,10.2f)); // duplicate is idempotent
    assert(learned==learner.Belief.Factor(90,0,1,10.2f));
    // v7.6.38: the path error no longer gates learning (groups come from his true position);
    // a record that is gone or rebuilt by the grade abstains
    learner.Reserve(2,90,0,4,5.f,10.2f);
    assert(!learner.Grade(2,groups,0,10.3f));
    assert(!learner.Outcome(2,2,10.3f));
    assert(learned==learner.Belief.Factor(90,0,1,10.2f)); // evidence unchanged (Factor fades with time, so same moment)
    // An outcome every known pose explains cannot separate them
    const signed char same[3]{2,2,-1};
    learner.Reserve(3,90,0,4,5.f,10.3f);
    assert(!learner.Grade(3,same,3,10.4f));
    assert(!learner.Outcome(3,2,10.4f));
    learner.Reserve(4,90,0,4,5.f,10.4f);
    assert(!learner.Grade(4,groups,3,10.5f));
    assert(!learner.Outcome(4,0,10.5f)); // misses never change pose
    learner.Reserve(5,90,0,4,5.f,10.5f);
    assert(!learner.Outcome(5,1,10.6f));
    assert(learner.Grade(5,groups,3,10.7f)); // either feedback order works
    learner.Reserve(6,90,0,4,5.f,10.5f);
    assert(!learner.Outcome(6,1,12.1f));
    assert(!learner.Grade(6,groups,3,12.1f)); // expiry
    learner.Reserve(7,90,0,4,5.f,12.2f);
    learner.Bind(2,2);
    assert(!learner.Waiting(7) && !learner.Outcome(7,1,12.3f));
    assert(learner.Belief.Factor(90,0,1,12.3f)==1);
    learner.Reserve(8,90,0,4,5.f,12.3f);
    learner.Bind(2,3);
    assert(!learner.Grade(8,groups,3,12.4f));

    using namespace Boost_Combat_Policy;
    auto floor=[](float* start,float* end,Motion_Trace_Result* hit) {
        *hit={1.f,{0,0,1},0};
        if(end[2]<2.f)hit->Fraction=(start[2]-2.f)/(start[2]-end[2]);
    };
    float start[3]{0,0,30},velocity[3]{1000,0,-100},jump[3],stay[3];
    int landed=Simulate_Motion(start,velocity,0,.3f,.01f,floor,jump);
    int stopped=Simulate_Motion(start,velocity,0,.3f,.01f,floor,stay,nullptr,0,nullptr,false);
    assert((landed&Motion_Landed)&&(stopped&Motion_Landed));
    assert((landed&Motion_Jumped)&&!(stopped&Motion_Jumped)); // v7.6.38: the bhop continuation is reported
    assert(jump[2]>stay[2]+10 && std::fabs(stay[2])<.1f);
    // v7.6.38: the no-jump hedge slows down on the ground (it landed after about 0.18 s at x 176) instead of sliding
    // on at 1000 u/s, but never below run speed: frictionless it would end near x 300, at run speed near x 207
    std::printf("no-jump hedge after 0.3 s: x %.1f (jump path x %.1f)\n",stay[0],jump[0]);
    assert(stay[0]<jump[0]-15.f && stay[0]>205.f);
    {
        float ground[3]{0,0,0},fast[3]{1000,0,0},end[3],path[201][3];
        Simulate_Motion(ground,fast,0,2.f,.01f,floor,end,path,201,nullptr,false,true);
        const float first=path[1][0]-path[0][0],last=path[200][0]-path[199][0];
        std::printf("grounded no-jump: first tick %.3f units, last tick %.3f units\n",first,last);
        assert(std::fabs(first-9.6f)<.05f); // one tick of friction: 1000 * (1 - 4 * 0.01) * 0.01
        assert(std::fabs(last-2.5f)<.01f); // settled at run speed
    }
    // v7.6.37 bug: a grounded start over 300 u/s jumped with On_Ground still set, so the next segment rose without
    // gravity (apex about 69 units). The jump must follow the game's arc, apex Motion_Jump_Speed^2 / 1600 = 57.
    {
        float ground[3]{0,0,0},fast[3]{1000,0,-80},end[3],path[61][3];
        const int flags=Simulate_Motion(ground,fast,0,.6f,.01f,floor,end,path,61,nullptr,true,true);
        float apex=-1e9f; for(auto& p:path) apex=p[2]>apex?p[2]:apex;
        std::printf("grounded fast start: apex %.2f units, flags %d\n",apex,flags);
        assert((flags&Motion_Jumped) && apex>52.f && apex<58.5f);
    }
    // Hedge paths are kept only when they put him somewhere else at the ticks carrying the timing mass
    {
        float main_path[4][3]{{0,0,0},{10,0,0},{20,0,0},{30,0,0}};
        float copy[4][3]{{0,0,0},{10,0,0},{20,0,0},{30,0,0}};
        float apart[4][3]{{0,0,0},{10,0,0},{20,5,0},{30,5,0}};
        float early[4][3]{{0,20,0},{10,0,0},{20,0,0},{30,0,0}};
        const float weights[4]{0,.1f,.5f,.4f};
        assert(!Alternative_Path_Distinct(main_path,copy,weights,3));
        assert(Alternative_Path_Distinct(main_path,apart,weights,3)); // RMS 4.7 units over the weighted ticks
        assert(!Alternative_Path_Distinct(main_path,early,weights,3)); // only where there is no timing mass
        const float none[4]{};
        assert(!Alternative_Path_Distinct(main_path,apart,none,3));
        assert(!Half_Turn_Can_Separate(1000,.1f,.2f)); // 1 unit: v7.6.37 simulated this
        assert(Half_Turn_Can_Separate(1000,1.f,.2f)); // 10 units
        assert(!Half_Turn_Can_Separate(1000,4.f,0)); // no horizon
    }
    std::puts("PASS forecast feedback delay, true-position grades, identity, pitch, duplicate, jump gravity, ground friction, distinct hedge paths");
}
