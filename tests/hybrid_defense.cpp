#include "../src/anti_aim/Hybrid_Defense.hpp"
#include <cassert>
#include <cstdio>
int main()
{
    Hybrid_Defense_Policy policy;float shared[4]={.25f,.25f,.25f,.25f},out[4];
    assert(policy.Probabilities(2,1,0,1,5.f,shared,out)==0.f);
    Classic_Defense_Feedback feedback;feedback.Weighted_Capture=true;feedback.Coverage=1.f;
    feedback.Configuration=3;feedback.Global_Rows[0].Mass=1.f;
    for(int i=0;i<120;++i)
    {
        auto& mass=feedback.Global_Rows[0];mass.Side[0]=mass.Side[1]=.5f;
        mass.Pitch[0]=mass.Pitch[1]=.5f;
        for(auto& side:mass.Joint) for(auto& x:side) x=.25f;
        assert(policy.Observe(2,1,5.f,feedback,i%4==0));
    }
    float alpha=policy.Probabilities(2,1,0,1,6.f,shared,out);
    assert(policy.Slots[2].Policy.Rows[0].Recovery_Groups==0);
    assert(alpha>0.f && alpha<=.25f);
    float sum=0.f;for(float x:out) {assert(x>=0.f);sum+=x;}assert(std::fabs(sum-1.f)<.00001f);
    assert(policy.Probabilities(2,1,0,2,6.f,shared,out)==0.f);
    for(int i=0;i<4;++i) assert(out[i]==shared[i]);
    assert(policy.Probabilities(2,2,0,1,6.f,shared,out)==0.f);
    assert(policy.Probabilities(2,1,0,1,16.f,shared,out)==0.f);
    assert(policy.Probabilities(2,1,1,1,6.f,shared,out)==0.f);
    policy.Reset_Enemy(2);assert(policy.Probabilities(2,1,0,1,6.f,shared,out)==0.f);
    auto chosen=Hybrid_Defense_Policy::Draw(shared,0u);assert(chosen.Side==-1.f && !chosen.Down);
    chosen=Hybrid_Defense_Policy::Draw(shared,0xffffffffu);assert(chosen.Side==1.f && chosen.Down);
    std::puts("hybrid_defense: evidence, connection, crossfire and expiry checks passed");
}
