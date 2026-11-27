#include "../src/aim/Weapon_Aim_Policy.hpp"
#include "../src/anti_aim/Defense_Side.hpp"
#include <cstdio>
#include <cstdlib>
void Check(bool ok,const char* text) { if(!ok){std::printf("FAIL %s\n",text);std::exit(1);} }
__declspec(noinline) void Inject_NaN(float* value) {
    volatile unsigned int observed=0x7fc00000u;const unsigned int bits=observed;std::memcpy(value,&bits,sizeof(bits));
}
int main() {
    static Weapon_Aim_Cache cache;
    auto* first=cache.Find(1,2);auto* other_weapon=cache.Find(2,2);auto* other_player=cache.Find(1,3);
    auto& model=first->Shot_Yield;
    Check(model.Pose_Factor(89.f,6,false)==1.f && model.Damage_Factor(89.f,true)==1.f,"unobserved policy is neutral");
    Check(!model.Observe(89.f,6,false,100.f,100.f,0.f,false,false),"unknown/unregistered outcome cannot become a miss");
    for(int i=0;i<4;++i) Check(model.Observe(89.f,6,false,100.f,100.f,0.f,false,true),"registered stale miss grades conversion");
    const float failed=model.Pose_Factor(89.f,6,false);
    Check(failed==.4f && model.Pose_Factor(89.f,1,false)==1.f,"repeated failures lower that pose without penalizing an untried pose");
    Check(model.Pose_Factor(-90.f,6,false)==1.f && model.Pose_Factor(89.f,6,true)==1.f,"pitch and wall paths stay separate");
    Check(other_weapon->Shot_Yield.Pose_Factor(89.f,6,false)==1.f && other_player->Shot_Yield.Pose_Factor(89.f,6,false)==1.f,
        "opponent and weapon evidence stay separate");
    const float old_failed_utility=90.f*1.3f, other_utility=80.f;
    Check(old_failed_utility>other_utility && old_failed_utility*failed<other_utility,
        "conversion evidence can change a geometry-favored failing choice");
    for(int i=0;i<4;++i) model.Observe(89.f,3,true,36.f,100.f,9.f,false,true);
    Check(model.Damage_Factor(89.f,true)==.5f && model.Effective_Damage(89.f,true,36.f)==18.f,
        "repeated chest yield is reflected in expected wall damage");
    Check(model.Effective_Damage(-90.f,true,36.f)==36.f && model.Effective_Damage(89.f,false,36.f)==36.f,
        "poor down-pitch wall yield cannot block an up-pitch trial or direct path");
    Check(model.Effective_Damage(89.f,true,30.f,1)==30.f,"poor pooled yield retains a first probe even at the damage threshold");
    model.Observe(89.f,1,true,40.f,100.f,40.f,true,true);
    Check(model.Effective_Damage(89.f,true,40.f,1)==40.f,"a successful alternative yaw survives poor pooled wall history");
    Shot_Yield_Evidence cold;
    for(int i=0;i<3;++i)cold.Observe(89.f,0,true,40.f,100.f,0.f,false,true);
    Check(cold.Damage_Factor(89.f,true)==1.f,"at least four registered wall outcomes are needed before damage adjustment");
    Shot_Yield_Evidence lethal;
    for(int i=0;i<4;++i)lethal.Observe(89.f,0,true,160.f,10.f,10.f,true,true);
    Check(lethal.Damage_Factor(89.f,true)==1.f,"a low-health kill realizes all useful damage");
    for(int i=0;i<100;++i)model.Observe(89.f,6,false,100.f,100.f,100.f,true,true);
    Check(model.Pose_Factor(89.f,6,false)>.95f && model.Poses[2][6][0].Shots<=16.f,"new head contacts can recover from old failures");
    float nan=0;Inject_NaN(&nan);
    Check(!model.Observe(nan,0,true,30,100,0,false,true) && !model.Observe(89.f,8,true,30,100,0,false,true)
        && !model.Observe(89.f,0,true,0,100,0,false,true),"invalid evidence abstains under release fast-math");
    cache.Reset_Player(2);
    Check(cache.Find(1,2)->Shot_Yield.Pose_Factor(89.f,6,false)==1.f,"slot reset cannot transfer conversion evidence to a new player");
    Defense_Side_Learner sides;Defense_Side_Feedback feedback;feedback.Known=1.f;feedback.Weight[1][1]=1.f;
    sides.Observe(2,feedback,false,false,80);
    Check(std::fabs(sides.Results[2][1][1].Risk-.8f)<.001f,"80 body health damage costs .8 rather than .28");
    sides.Observe(2,feedback,true,false,20);
    Check(std::fabs(sides.Results[2][1][1].Risk-1.8f)<.001f,"head vulnerability keeps full defensive cost");
    std::puts("PASS shot conversion: registered/unknown outcomes, pitch/path/weapon/opponent isolation, failed-pose ranking, wall yield, useful lethal damage, recency recovery and body-health defensive risk. Controlled choices, not gameplay gains.");
}
