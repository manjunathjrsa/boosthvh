#include "../src/anti_aim/Classic_Global_Defense.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

int main()
{
    Defense_History history;
    Defense_Context context;
    context.Time=1.f; context.Classic=true; context.Classic_Global_Profile=true;
    context.Configuration=7; context.Movement=3; context.Classic_Side=-1.f; context.Classic_Pitch_Down=0;
    history.Record_Context(context);
    context.Time=1.1f; context.Classic_Side=1.f; context.Classic_Pitch_Down=1; history.Record_Context(context);
    Classic_Defense_Feedback feedback;
    feedback.Capture(history,1.f,1.2f,7);
    const auto& mass=feedback.Global_Rows[3];
    assert(std::fabs(mass.Joint[0][0]-.5f)<.0001f && std::fabs(mass.Joint[1][1]-.5f)<.0001f);
    assert(mass.Joint[0][1]==0.f && mass.Joint[1][0]==0.f); // Not the product of marginals.
    Classic_Global_Defense_Policy policy;
    assert(policy.Observe(feedback,true));
    assert(policy.Rows[3].Joint[0].Shots[0]>.49f && policy.Rows[0].Joint[0].Shots[0]==0.f);
    const float before=policy.Rows[3].Yaw.Shots[0];
    volatile unsigned invalid_bits=0x7fc00000u;
    const unsigned bits=invalid_bits;
    std::memcpy(&feedback.Global_Rows[0].Joint[0][0],&bits,sizeof(bits));
    assert(!policy.Observe(feedback,true) && policy.Rows[3].Yaw.Shots[0]==before);
    feedback.Global_Rows[0].Joint[0][0]=.2f; // Impossible joint mass with no side evidence.
    assert(!policy.Observe(feedback,true) && policy.Rows[3].Yaw.Shots[0]==before);

    policy.Reset();
    float p[4]; policy.Joint_Probabilities(0,p);
    for(float value:p) assert(value==.25f);
    // Same side/pitch marginals, but the two crossed combinations are poor.
    auto& row=policy.Rows[0];
    for(int side=0;side<2;++side) for(int pitch=0;pitch<2;++pitch)
    {
        row.Joint[side].Shots[pitch]=row.Joint[side].Recent_Shots[pitch]=20.f;
        row.Joint[side].Heads[pitch]=row.Joint[side].Recent_Heads[pitch]=side!=pitch ? 20.f:0.f;
    }
    policy.Joint_Probabilities(0,p);
    assert(p[0]>.25f && p[3]>.25f && p[1]<.25f && p[2]<.25f);
    assert(std::fabs(p[0]+p[1]+p[2]+p[3]-1.f)<.00001f);
    assert(std::fabs(p[2]+p[3]-.5f)<.00001f && std::fabs(p[1]+p[3]-.5f)<.00001f);
    unsigned random=12345,counts[4]{};
    for(int i=0;i<50000;++i)
    {
        random=random*1664525u+1013904223u;
        const auto choice=policy.Choose_Pair(0,random);
        ++counts[(choice.Side>0.f ? 2:0)+(choice.Down ? 1:0)];
    }
    for(int arm=0;arm<4;++arm) assert(std::fabs(counts[arm]/50000.f-p[arm])<.01f);
    // Unequal marginals and recovery must still be preserved exactly.
    row.Yaw.Shots[0]=20.f; row.Yaw.Heads[0]=10.f;
    row.Pitch.Shots[1]=10.f; row.Pitch.Heads[1]=7.f;
    row.Head_Recovery(.6f,.2f);
    for(int step=0;step<5;++step)
    {
        const float positive=policy.Positive_Probability(0),down=policy.Down_Probability(0);
        policy.Joint_Probabilities(0,p);
        assert(std::fabs(p[2]+p[3]-positive)<.00001f && std::fabs(p[1]+p[3]-down)<.00001f);
        for(float value:p) assert(value>0.f && value<1.f);
        const auto recovery=row.Recovery_Groups; policy.Choose_Pair(0,random);
        assert(row.Recovery_Groups==(recovery ? recovery-1:0));
    }
    // Firing/unknown duration cannot supply joint evidence.
    context.Time=2.f; context.Firing=true; history.Reset(); history.Record_Context(context);
    feedback.Capture(history,2.f,2.1f,7);
    assert(feedback.Global_Rows[3].Joint[1][1]==0.f);
    std::puts("Joint global AA: actual duration, coupled risk, preserved marginals and private sampling passed");
}
