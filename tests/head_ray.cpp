#include "../src/aim/Head_Trace.hpp"
#include <cassert>
#include <cstdio>
int main()
{
    float eye[3]{},ray[3]={1.f,0.f,0.f};int groups[2]={1,2};
    float low[2][3]={{-1,-1,-1},{-1,-1,-1}},high[2][3]={{1,1,1},{1,1,1}};
    float matrices[2][3][4]={{{1,0,0,10},{0,1,0,0},{0,0,1,0}},{{1,0,0,5},{0,1,0,0},{0,0,1,0}}};
    auto r=Head_Ray_Trace(eye,ray,100.f,2,groups,low,high,matrices);
    assert(r.Valid && r.First_Group==2 && r.First_Distance==4.f && r.Head_Distance==9.f);
    matrices[1][1][3]=10.f;r=Head_Ray_Trace(eye,ray,100.f,2,groups,low,high,matrices);
    assert(r.Valid && r.First_Group==1);
    r=Head_Ray_Trace(eye,ray,5.f,2,groups,low,high,matrices);assert(r.Valid && r.First_Group==0 && r.Head_Distance<0);
    matrices[1][1][3] = 0.f;
    matrices[1][0][1] = .5f; // A shear leaves the determinant at 1.
    const auto sheared = Head_Ray_Trace(eye, ray, 100.f, 2, groups, low, high, matrices);
    assert(!sheared.Valid);
    assert(!std::strcmp(Head_Outcome_Classify(false, false, true, false, sheared), "unresolved-record-miss"));
    matrices[1][0][1] = 0.f;
    ray[0]=0.f;assert(!Head_Ray_Trace(eye,ray,100.f,2,groups,low,high,matrices).Valid);
    assert(!std::strcmp(Head_Outcome_Classify(true,true,true,false,r),"confirmed-head"));
    assert(!std::strcmp(Head_Outcome_Classify(true,false,true,true,r),"confirmed-non-head"));
    assert(!std::strcmp(Head_Outcome_Classify(false,false,false,true,r),"unknown-no-matched-feedback"));
    Head_Ray_Result unavailable;
    assert(!std::strcmp(Head_Outcome_Classify(false,false,true,true,unavailable),"unresolved-forecast-miss"));
    std::puts("head_ray: finite segment, head and intervening hitgroup checks passed");
}
