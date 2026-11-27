#include "../src/anti_aim/Defense_Game.hpp"
#include "../src/anti_aim/Anti_Aim_Patterns.hpp"
#include "../src/anti_aim/Defense_History.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <random>

void Check(bool ok, const char* reason) {
    if (!ok) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}
// Runtime memory can contain invalid floats even when /fp:fast lets the
// compiler assume that source-level floating expressions are finite.
__declspec(noinline) void Inject_NaN(float* value) {
    volatile unsigned int observed=0x7fc00000u;
    const unsigned int bits=observed; std::memcpy(value,&bits,sizeof(bits));
}
float Reference_Step(float feet, float eye, float interval) {
    const float delta = std::remainder(eye-feet, 360.f), distance = std::fabs(delta);
    const float speed = 720.f * interval * (distance < 45.f ? (std::max)(.01f, distance/45.f) : 1.f);
    const float move = distance > 90.f ? distance-90.f : speed;
    return std::remainder(distance < move ? eye : feet + std::copysign(move, delta), 360.f);
}
int main() {
    using namespace Defense_Game;
    const float eye[3]{}, ray[3]{1000.f,0.f,0.f}, near_head[3]{1000.f,3.f,0.f};
    const float far_head[3]{1000.f,20.f,0.f}, behind[3]{-100.f,0.f,0.f};
    Check(Ray_Covers(eye,ray,near_head,6.f), "a ray covers nearby overlapping poses");
    Check(!Ray_Covers(eye,ray,far_head,6.f) && !Ray_Covers(eye,ray,behind,6.f), "separated and behind-eye heads are excluded");
    Check(!Ray_Covers(eye,eye,near_head,6.f), "zero-length ray rejected");
    const float long_ray[3]{16000.f,0.f,0.f}, long_miss[3]{16000.f,6.01f,0.f};
    Check(!Ray_Covers(eye,long_ray,long_miss,6.f), "long-range perpendicular test avoids cancellation");
    float invalid[3]{1000.f,0.f,0.f}; Inject_NaN(&invalid[1]);
    Check(!Ray_Covers(eye,ray,invalid,6.f), "NaN geometry rejected under fast math");
    float offset[3]{10.f,0.f,60.f}, rotated[3]; Rotate_Head(offset,0.f,90.f,rotated);
    Check(std::fabs(rotated[0]) < .001f && std::fabs(rotated[1]-10.f)<.001f && rotated[2]==60.f,
        "positive desync rotates head in positive feet-minus-eye direction");
    Check(Repeat_Cost(offset,offset,6.f,0.f)==4.f && Repeat_Cost(offset,offset,6.f,.4f)==0.f
        && Repeat_Cost(offset,offset,6.f,-.1f)==0.f && Repeat_Cost(offset,rotated,6.f,0.f)==0.f,
        "recent repeated geometry has a bounded, expiring penalty");

    float loss[Rays][Actions]{}, prior[Actions], repeat[Actions]{};
    for (float& weight : prior) weight=1.f;
    for (int a=0;a<Actions;++a) { loss[0][a]=a<4?100.f:15.f; loss[1][a]=a<4?15.f:100.f; }
    const auto split=Solve(loss,2,prior,repeat);
    float sum=0.f; for(float p:split.Probability) { Check(p>0.f,"equivalent poses retain mixed support"); sum+=p; }
    std::printf("Separated policy: valid %d probability sum %.6f worst %.3f\n",split.Valid,sum,split.Worst_Loss);
    Check(split.Valid && std::fabs(sum-1.f)<.001f && split.Worst_Loss<65.f,
        "mixed selection reduces worst expected modeled damage across two separated pose groups");
    std::mt19937 random(20261127); int selected[8]{};
    for (int trial=0;trial<100000;++trial) ++selected[Sample(split,random())];
    for (int a=0;a<8;++a) Check(std::fabs(selected[a]/100000.f-split.Probability[a])<.01f,"sampler follows computed distribution");
    const float split_loss=split.Worst_Loss;
    const auto learned_exposed=Learned_Policy(loss,2,2,.7f);
    Check(!Prefer_Learned(split,learned_exposed),"substantial modeled loss reduction can overrule the learned profile");
    for(int a=0;a<8;++a) loss[2][a]=80.f;
    Check(std::fabs(Solve(loss,3,prior,repeat).Worst_Loss-80.f)<.001f,"shared body exposure sets a damage floor");
    for(int a=0;a<8;++a) loss[0][a]=100.f;
    Check(std::fabs(Solve(loss,1,prior,repeat).Worst_Loss-100.f)<.001f,"different inputs with fully overlapping geometry gain no immunity");
    const auto learned_flat=Learned_Policy(loss,1,2,.7f);
    Check(Prefer_Learned(Solve(loss,1,prior,repeat),learned_flat),"flat model retains the empirical profile");
    int positive_draws=0;
    for(int i=0;i<10000;++i) { const int action=Sample(learned_flat,random());
        Check(action==4 || action==5,"flat-risk selection never erases the learned profile"); positive_draws+=action==4; }
    Check(positive_draws>6800 && positive_draws<7200,"retaining a profile keeps its learned side prior");
    auto tiny_improvement=learned_flat; tiny_improvement.Worst_Loss-=1.9f;
    Check(Prefer_Learned(tiny_improvement,learned_flat),"model needs at least two damage units of improvement");
    const auto varied_flat=Safe_Diversity(learned_flat,loss,2);
    float varied_mass=0.f;
    for(int a=0;a<8;++a){Check(varied_flat.Probability[a]>0.f,"equally safe profiles retain independent probability");varied_mass+=varied_flat.Probability[a];}
    Check(std::fabs(varied_mass-1.f)<.0001f&&varied_flat.Worst_Loss<=learned_flat.Worst_Loss+.301f,"safe variation is normalized and obeys its modeled risk bound");
    for(int a=0;a<8;++a) loss[0][a]=a<2?10.f:100.f;
    const auto safe=Solve(loss,1,prior,repeat);
    Check(safe.Valid && safe.Probability[0]>0.f && safe.Probability[1]>0.f,"safe actions available");
    for(int a=2;a<8;++a) Check(safe.Probability[a]==0.f,"diversity cannot choose a substantially worse action");
    const auto varied_safe=Safe_Diversity(safe,loss,1);
    for(int a=2;a<8;++a)Check(varied_safe.Probability[a]==0.f,"safe variation excludes known harmful alternatives");
    repeat[0]=4.f;
    const auto novel=Solve(loss,1,prior,repeat);
    Check(novel.Probability[1]>safe.Probability[1],"equal-risk repeated geometry gives way to an alternative");
    Inject_NaN(&loss[0][0]);
    Check(!Solve(loss,1,prior,repeat).Valid && !Solve(loss,0,prior,repeat).Valid,"incomplete or nonfinite policy abstains");

    // Forecast complete packet groups with the real command generator but an
    // independent convergence step. Include discontinuity seeds and one-command sends.
    Anti_Aim_Patterns held;
    unsigned int command=1; int forecasts=0;
    for (int trial=0;trial<1000;++trial) {
        Anti_Aim_Pattern_Config config; const int arm=trial%4; Anti_Aim_Defense_Profile(config,arm);
        const unsigned int yaw_sample=random(), magnitude_sample=random();
        const auto before=held;
        auto planned=before; planned.Update(command,0,false,1,config,yaw_sample,magnitude_sample);
        held.Update(command,0,false,1,config,yaw_sample,magnitude_sample);
        Check(held.Yaw_Shift==planned.Yaw_Shift && held.Desync_Magnitude==planned.Desync_Magnitude
            && held.Remaining_Yaws==planned.Remaining_Yaws,"planning clone and submitted yaw shuffle use identical samples");
        Check(held.Desync_Magnitude==Anti_Aim_Sampled_Magnitude(config,magnitude_sample),"profile magnitude is sampled once");
        const int remaining=trial%8; const float interval=trial%2?.01f:1.f/66.f;
        Source_Animation_Model seed; seed.Prepare(command,1,(int)(random()%360)-180.f,true,interval);
        seed.Samples=trial%4;
        const float yaw=(int)(random()%360)-180.f+held.Yaw_Shift;
        for(int side : {-1,1}) for(bool guided : {false,true}) {
            float forecast=0.f; const float desired=side*held.Desync_Magnitude;
            Check(Forecast_Feet(seed,yaw,desired,interval,remaining,guided,forecast),"forecast available for a valid group");
            auto replay=seed; float reference=seed.Feet;
            for(int index=0;index<remaining;++index) {
                float step=Source_Animation_Legacy_Offset(desired,interval,index);
                if(guided) step=replay.Guide(yaw,desired,interval,step,index,remaining-index);
                reference=Reference_Step(reference,yaw+step,interval);
                replay.Feet=reference; replay.Samples=(std::min)(replay.Samples+1,3);
            }
            reference=Reference_Step(reference,yaw,interval);
            Check(std::fabs(std::remainder(reference-forecast,360.f))<.01f,"forecast matches independent modeled command processing");
            ++forecasts;
        }
        command+=remaining+2; // The next group is a discontinuity; the shuffle bag remains held.
    }
    Source_Animation_Model unavailable; float feet=0.f;
    Check(!Forecast_Feet(unavailable,0.f,90.f,.01f,5,true,feet),"unseeded model cannot invent a reachable pose");
    unavailable.Valid=true;
    Check(!Forecast_Feet(unavailable,0.f,90.f,.01f,22,true,feet),"invalid command horizon rejected");
    int deadline_checks=0; feet=123.f;
    Check(!Forecast_Feet(unavailable,0.f,90.f,.01f,21,true,feet,[&](){return ++deadline_checks<3;})
        && deadline_checks==3 && feet==123.f && unavailable.Samples==0,
        "deadline can interrupt a long forecast between commands without publishing partial geometry");
    Defense_Submission_History submissions; Defense_Context staged,out;
    staged.Time=1.f; staged.Estimated_Head_Valid=true; staged.Estimated_Head[0]=10.f;
    staged.Sent_Yaw=70.f; staged.Sent_Pitch=180.f;
    submissions.Stage(9,staged);
    Check(!submissions.Submit(7,9,1.1f,out),"unsent projected pose cannot become packet history");
    Check(submissions.Submit(9,10,1.1f,out) && out.Estimated_Head_Valid && out.Estimated_Head[0]==10.f
        && out.Sent_Yaw==70.f,"projection follows the actually serialized final command");
    submissions.Reset();
    Check(!submissions.Submit(9,10,1.2f,out),"session reset clears projected submission");
    Check(Explain(false,false,true,false,true,0.f,1.f)==Hit_Explanation::Miss,"miss diagnostic");
    Check(Explain(true,true,false,false,true,0.f,1.f)==Hit_Explanation::Uncertain_History,"missing history stays uncertain");
    Check(Explain(true,true,true,false,true,0.f,.2f)==Hit_Explanation::Uncertain_History,"ambiguous historical mass stays uncertain");
    Check(Explain(true,true,true,true,true,0.f,1.f)==Hit_Explanation::Firing,"firing exposure is separate from AA");
    Check(Explain(true,true,true,true,true,0.f,0.f)==Hit_Explanation::Firing,"firing packets intentionally excluded from learning can still be diagnosed");
    Check(Explain(true,true,true,false,false,0.f,1.f)==Hit_Explanation::Unavailable_Model,"unavailable estimate is explicit");
    Check(Explain(true,true,true,false,true,20.f,1.f)==Hit_Explanation::Diverged_Model,"model yaw miss is visible");
    Check(Explain(true,true,true,false,true,2.f,1.f)==Hit_Explanation::Head_Contact,"model agreement cannot disprove observed head damage");
    Check(Explain(true,false,true,false,true,2.f,1.f)==Hit_Explanation::Body_Contact,"body damage remains relevant");
    Check(!Aim_Damage("hegrenade",0) && !Aim_Damage("knife",2) && !Aim_Damage("inferno",3)
        && !Aim_Damage("worldspawn",-1),"blast, melee and world damage do not grade gun-AA profiles");
    Check(Aim_Damage("scout",1) && Aim_Damage("ak47",2) && Aim_Damage("custom_rifle",3)
        && Aim_Damage("",1),"ordinary localized gun contacts and unavailable metadata remain usable");
    Check(!Aim_Damage("",0),"generic damage cannot establish head/torso exposure");
    std::printf("PASS defense geometry, overlapping-ray policy, sampler, history and diagnostics; %d modeled group forecasts. Controlled separated-pose worst expected loss 100 -> %.2f; fully overlapping loss 100 and common body floor 80. Not gameplay measurements.\n",forecasts,split_loss);
}
