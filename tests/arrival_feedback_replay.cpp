#define _CRT_SECURE_NO_WARNINGS
#include "../src/prediction/Arrival_Calibration.hpp"
#include <cstdio>
#include <map>
#include <string>
#include <vector>
using namespace Boost_Combat_Policy;
struct Previous_Calibration {
    float Score[5]{};int Checks=0;
    int Shift()const{if(Checks<3)return 0;int b=0;for(int i=1;i<5;++i)if(Score[i]>Score[b])b=i;return b;}
    void Observe(const float*C,float age,float sigma,int elapsed,int packets){
        for(int i=0;i<5;++i)Score[i]=Score[i]*.8f+std::log((std::max)(1e-4f,Arrival_Calibration::Packet_Chance(C,age,sigma,elapsed+i,packets)));
        ++Checks;
    }
};
struct Row { std::string Session;int Target,Elapsed,Packets;float Age,Real,Grade,C[25]{}; };
template<class Calibration> void Replay(const char* label,const std::vector<Row>& rows,bool comma){
    struct State {Calibration Model;std::vector<const Row*> Pending;};
    std::map<std::string,State> states;double loss=0,recent_loss=0,latest_loss=0;
    int count=0,right=0,recent=0,latest=0,extended=0;
    for(const auto& row:rows){
        auto& state=states[row.Session+"#"+std::to_string(row.Target)];
        for(auto it=state.Pending.begin();it!=state.Pending.end();){
            const auto& prior=**it;
            if(prior.Grade>=row.Real){++it;continue;} // Equal stamps have ambiguous event ordering; defer them.
            state.Model.Observe(prior.C,prior.Age,.9f,prior.Elapsed,prior.Packets);
            it=state.Pending.erase(it);
        }
        const int shift=state.Model.Shift();extended+=shift>4;
        float last[65],probability[9];Last_Arrival(row.C,row.Age,.9f,(std::min)(64,row.Elapsed+shift),last,probability);
        int best=0;for(int p=1;p<9;++p)if(probability[p]>probability[best])best=p;
        const double cost=-std::log((std::max)(1e-4f,probability[(std::min)(8,row.Packets)]));
        loss+=cost;++count;right+=best==(std::min)(8,row.Packets);
        if(row.Session>="2026-11-27"){recent_loss+=cost;++recent;}
        if(row.Session=="2026-11-27_20:57:59"){latest_loss+=cost;++latest;}
        state.Pending.push_back(&row);
    }
    std::printf("{\"policy\":\"%s\",\"rows\":%d,\"log_loss\":%.6f,\"count_accuracy\":%.6f,\"recent_rows\":%d,\"recent_log_loss\":%.6f,\"latest_rows\":%d,\"latest_log_loss\":%.6f,\"extended_predictions\":%d}%s\n",
        label,count,loss/(std::max)(1,count),(double)right/(std::max)(1,count),recent,recent_loss/(std::max)(1,recent),latest,latest_loss/(std::max)(1,latest),extended,comma?",":"");
}
int main(int argc,char**argv){
    if(argc!=2)return 2;FILE*f=std::fopen(argv[1],"r");if(!f)return 2;
    std::vector<Row> rows;char session[64];
    while(std::fscanf(f,"%63s",session)==1){Row r;r.Session=session;int n=0;
        if(std::fscanf(f,"%d %f %d %d %f %f %d",&r.Target,&r.Age,&r.Elapsed,&r.Packets,&r.Real,&r.Grade,&n)!=7||n<1||n>32)return 3;
        unsigned char history[32];for(int i=0;i<n;++i){int g=0;if(std::fscanf(f,"%d",&g)!=1)return 3;history[i]=(unsigned char)g;}
        if(r.Elapsed<1||r.Elapsed+4>64)continue;
        Cycle_Distribution(history,n,r.C);rows.push_back(r);
    }
    std::fclose(f);
    std::stable_sort(rows.begin(),rows.end(),[](const Row&a,const Row&b){return a.Session<b.Session||(a.Session==b.Session&&a.Real<b.Real);});
    std::puts("{\"feedback_rule\":\"Learn only after an earlier logged grading timestamp; equal stamps deferred; reset/sequence/gap/1.5s guards; same cohort; no future feedback\",\"policies\":[");
    Replay<Previous_Calibration>("v34_0_to_4",rows,true);Replay<Arrival_Calibration>("v35_guarded_8_12",rows,false);
    std::puts("],\"limits\":\"Client packet-count grading, not authoritative hitboxes or measured head/health gain. Retrospective comparison, not an independent future holdout.\"}");
}
