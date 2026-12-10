// Synthetic risk experiment. It validates policy adaptation, NOT headboxes,
// any real opponent's resolver, or future live headshot percentages.
#include "../src/anti_aim/Hybrid_Defense.hpp"
#include <cstdio>
static unsigned Next(unsigned& state){return state=state*1664525u+1013904223u;}
static double Run(int mode,int active)
{
    double risk_sum=0.;unsigned draws=0;
    for(unsigned seed=1;seed<=32;++seed)
    {
        Classic_Global_Defense_Policy global;Hybrid_Defense_Policy personal;unsigned rng=seed;
        for(int tick=0;tick<4000;++tick)
        {
            const int enemy=1+(tick/50)%2,movement=(tick/1000)%4;
            float shared[4],hybrid[4];global.Joint_Probabilities(movement,shared,true);
            personal.Probabilities(enemy,1,movement,active,tick*.01f,shared,hybrid);
            if(mode==1)personal.Slots[enemy].Policy.Joint_Probabilities(movement,hybrid,false);
            const auto choice=Hybrid_Defense_Policy::Draw(mode==0?shared:hybrid,Next(rng));
            const int arm=(choice.Side>0?2:0)+(choice.Down?1:0);
            const float a[4]={.4f,.3f,.1f,.05f},b[4]={.05f,.1f,.3f,.4f};
            const float risk=enemy==1?a[arm]:b[arm];
            if(tick>=1000){risk_sum+=risk;++draws;}
            const bool head=(Next(rng)>>8)/16777216.f<risk;
            Classic_Defense_Feedback feedback;feedback.Weighted_Capture=true;feedback.Coverage=1.f;
            auto& row=feedback.Global_Rows[movement];row.Mass=1.f;
            row.Side[arm/2]=row.Pitch[arm%2]=row.Joint[arm/2][arm%2]=1.f;
            global.Observe(feedback,head);global.Consume_Recovery(movement);
            personal.Observe(enemy,1,tick*.01f,feedback,head);
        }
    }
    return risk_sum/draws;
}
int main()
{
    const double shared=Run(0,1),personal=Run(1,1),hybrid=Run(2,1),crossfire=Run(2,2),shared_crossfire=Run(0,2);
    if(std::fabs(crossfire-shared_crossfire)>1e-9)return 1;
    std::printf("{\"kind\":\"synthetic-risk-policy-comparison\",\"shared_expected_risk\":%.9f,\"personal_expected_risk\":%.9f,\"hybrid_expected_risk\":%.9f,\"crossfire_matches_shared\":true,\"can_certify_headshot_reduction\":false}\n",shared,personal,hybrid);
}
