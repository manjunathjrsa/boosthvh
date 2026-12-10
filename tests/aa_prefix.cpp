#include "../src/anti_aim/Native_Animation_Model.hpp"
#include <cassert>
#include <cstdio>
static double Clock(){return 0.;}
static double Timeout(){return 1.;}
int main()
{
    AA_Model_Controller model;AA_Animation_State seed;seed.Initialized=true;
    AA_Animation_Input input;input.Time=1.f;input.Dt=.01f;
    model.Prepare(1,1,1,seed,input,true);model.Advance(-135.f);model.Submit(true,-135.f,1.f,0.f,0.f);
    input.Time+=input.Dt;model.Prepare(2,1,1,seed,input,true);
    auto sequence=model.Evaluate(-135.f,-179.f,-89.f,0,1,8,75.f,true,Clock,0.);
    assert(sequence.Complete && model.Evaluate_Prefixes(sequence,8,Clock,0.));
    assert(sequence.Prefix_Gap>=0.f && sequence.Prefix_Gap<=sequence.Gap+.01f);
    assert(!model.Evaluate_Prefixes(sequence,8,Timeout,0.));
    auto baseline=model,shadow=model;
    float a=baseline.Plan(2,46.f,-135.f,-179.f,-89.f,0,1,8,0,false,Clock,0);
    float b=shadow.Plan(2,46.f,-135.f,-179.f,-89.f,0,1,8,0,false,Clock,1);
    assert(a==b && baseline.Guided==shadow.Guided);
    std::puts("aa_prefix: prefix scoring, timeout and unchanged shadow decisions passed");
}
