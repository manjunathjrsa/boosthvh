#include "../src/prediction/Forecast_Selection.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    Forecast_Selector selector; Forecast_Identity key{1,2,3};
    Forecast_Parameters models[4]{};
    for(auto& m:models) { m.Valid=true;m.Velocity[0]=100.f; }
    models[0].Velocity[0]=200.f;
    float position[3]{};
    assert(selector.Choose(10,true,models)==0);
    for(int i=0;i<35;++i)
    {
        const float time=1.f+i*.04f;position[0]=i*4.f;
        selector.Observe(time,time,position,true,key);
        selector.Stage(time,time,.01f,10,position,true,key,models);
        assert(!selector.Stage(time,time,.01f,10,position,true,key,models));
        if(selector.Completed<6) assert(selector.Choose(10,true,models)==0);
    }
    assert(selector.Choose(10,true,models)==1);
    assert(selector.Choose(10,true,models,100.f)==0);
    // A withheld packet must not make a correct velocity look too fast.
    Forecast_Selector held;float start[3]{};Forecast_Parameters exact[4]{};
    for(auto& m:exact){m.Valid=true;m.Velocity[0]=100.f;}
    assert(held.Stage(1.f,1.f,.01f,10,start,true,key,exact));
    float latest[3]={6.f,0.f,0.f};held.Observe(1.06f,1.06f,latest,true,key);
    latest[0]=12.f;held.Observe(1.12f,1.12f,latest,true,key);
    assert(held.Completed==1 && held.History[0].Error[0]<.001f);
    held.Observe(.5f,.5f,latest,true,key);assert(held.Count==0 && held.Completed==0);
    assert(selector.Choose(13,true,models)==0 && selector.Choose(10,false,models)==0);
    models[1].Valid=models[2].Valid=models[3].Valid=false;
    assert(selector.Choose(10,true,models)==0);
    selector.Bind({1,3,3});assert(selector.Count==0 && selector.Completed==0);
    selector.Bind({1,3,3,1,10000});assert(selector.Identity.Clock==1 && selector.Identity.Interval_Us==10000);
    models[1].Valid=true;
    selector.Stage(5.f,5.f,.01f,10,position,true,{1,3,3},models);
    selector.Observe(5.04f,5.04f,position,false,{1,3,3});
    assert(selector.Count==0 && selector.Dropped==1);
    selector.Reset();
    for(int i=0;i<8;++i) assert(selector.Stage(10.f+i*.001f,10.f,.01f,10,position,true,key,models));
    assert(!selector.Stage(10.02f,10.f,.01f,10,position,true,key,models));
    assert(selector.Dropped==1);
    Forecast_Parameters curved;curved.Valid=true;curved.Velocity[0]=100.f;curved.Turn=1.f;
    float out[2];assert(Forecast_Selector::Point(curved,.01f,100,position,out));
    assert(std::fabs(out[0]-position[0]-100.f*std::sin(1.f))<.01f);
    assert(std::fabs(out[1]-position[1]-100.f*(1.f-std::cos(1.f)))<.01f);
    std::puts("forecast_selection: causal, bounded, horizon-matched checks passed");
}
