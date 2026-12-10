#include "../src/anti_aim/Classic_Global_Defense.hpp"
#include <cassert>
#include <cstdio>

Classic_Defense_Feedback Evidence(float up,float down)
{
    Classic_Defense_Feedback f;f.Weighted_Capture=true;f.Coverage=1.f;
    auto& row=f.Global_Rows[3];row.Mass=up+down;row.Pitch[0]=up;row.Pitch[1]=down;
    return f;
}
int main()
{
    Classic_Global_Defense_Policy policy;
    auto up=Evidence(1.f,0.f);
    assert(policy.Observe(up,true));
    const float ordinary=policy.Down_Probability(3,false),recovery=policy.Down_Probability(3,true);
    assert(recovery>ordinary && std::fabs(recovery-(.25f*ordinary+.75f*.85f))<.00001f);
    assert(policy.Positive_Probability(3)==.5f); // Pitch-only evidence cannot create a side reaction.
    for(int packet=0;packet<3;++packet)
    {
        assert(policy.Down_Probability(3,true)>policy.Down_Probability(3,false));
        float probabilities[4];policy.Joint_Probabilities(3,probabilities,true);
        assert(std::fabs(probabilities[1]+probabilities[3]-policy.Down_Probability(3,true))<.00001f);
        policy.Choose_Pair(3,packet*1234567u,true);
    }
    assert(policy.Rows[3].Recovery_Groups==0 && policy.Down_Probability(3,true)==policy.Down_Probability(3,false));
    policy.Reset();assert(policy.Observe(up,true));
    for(int packet=0;packet<3;++packet)
    {
        policy.Choose_Side(3,123u,false); // Independent selection defers consumption until pitch is selected.
        assert(policy.Down_Probability(3,true)>policy.Down_Probability(3,false));
        policy.Consume_Recovery(3);
    }
    assert(policy.Rows[3].Recovery_Groups==0);
    policy.Reset();assert(policy.Observe(up,true));
    for(int packet=0;packet<3;++packet)
    {
        policy.Down(3,123u,true); // Fixed-side configuration has no side draw.
        policy.Consume_Recovery(3);
    }
    assert(policy.Rows[3].Recovery_Groups==0);
    policy.Reset();auto down=Evidence(0.f,1.f);assert(policy.Observe(down,true));
    assert(policy.Down_Probability(3,true)<policy.Down_Probability(3,false));
    policy.Reset();auto partial=Evidence(.25f,0.f);assert(policy.Observe(partial,true));
    assert(std::fabs(policy.Rows[3].Recovery_Down-.625f)<.00001f); // No normalization of uncertain mass.
    assert(policy.Rows[3].Recovery_Down<.85f);
    assert(policy.Down_Probability(3,true)>=policy.Down_Probability(3,false));
    assert(Classic_Global_Defense_Policy::Recovery_Probability(.7f,.625f)==.7f);
    assert(Classic_Global_Defense_Policy::Recovery_Probability(.3f,.375f)==.3f);
    assert(Classic_Global_Defense_Policy::Recovery_Probability(.7f,.5f)==.7f);
    for(int baseline=0;baseline<=100;++baseline)for(int target=0;target<=100;++target)
    {
        const float p=baseline/100.f,t=target/100.f;
        const float next=Classic_Global_Defense_Policy::Recovery_Probability(p,t);
        assert(next>=0.f && next<=1.f);
        if(t>.5f)assert(next>=p-.000001f);
        if(t<.5f)assert(next<=p+.000001f);
        if(t==.5f)assert(next==p);
    }
    policy.Reset();assert(policy.Observe(up,false) && policy.Rows[3].Recovery_Groups==0);
    policy.Reset();Classic_Defense_Feedback unknown;unknown.Weighted_Capture=true;unknown.Coverage=1.f;
    assert(!policy.Observe(unknown,true) && !policy.Rows[3].Recovery_Pitch_Known);
    std::printf("pitch recovery: old next-up %.3f new %.3f; three packet groups, then ordinary risk; synthetic only\n",1.f-ordinary,1.f-recovery);
}
