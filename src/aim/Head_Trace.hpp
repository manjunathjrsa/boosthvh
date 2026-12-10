#pragma once
#include "Combat_Angles.hpp"
#include <algorithm>

struct Head_Ray_Result
{
    bool Valid = false;
    int First_Group = 0;
    float First_Distance = -1.f, Head_Distance = -1.f;
};

inline const char* Head_Outcome_Classify(bool registered,bool head,bool impact,bool forecast,const Head_Ray_Result& ray)
{
    if(registered)return head ? "confirmed-head":"confirmed-non-head";
    if(!impact)return "unknown-no-matched-feedback";
    if(ray.Valid && ray.First_Group!=1)return "modeled-ray-not-head-first";
    return forecast ? "unresolved-forecast-miss":"unresolved-record-miss";
}

// Diagnostic finite segment against captured rigid OBBs. It tests the first
// hitgroup, not merely whether a ray eventually passes through the head.
inline Head_Ray_Result Head_Ray_Trace(const float* eye, const float* ray, float range, int count,
    const int* groups, const float (*minimum)[3], const float (*maximum)[3], const float (*matrices)[3][4])
{
    Head_Ray_Result result;
    if (count<1 || count>64 || !Combat_Angle_Finite(range) || range<=0.f) return result;
    float norm=0.f;
    for(int i=0;i<3;++i)
    {
        if(!Combat_Angle_Finite(eye[i]) || !Combat_Angle_Finite(ray[i])) return result;
        norm+=ray[i]*ray[i];
    }
    if(norm<.999f || norm>1.001f) return result;
    for(int box=0;box<count;++box)
    {
        float enter=0.f,exit=range; bool hit=true;
        for(int axis=0;axis<3;++axis)
        {
            if(!Combat_Angle_Finite(minimum[box][axis]) || !Combat_Angle_Finite(maximum[box][axis])
                || minimum[box][axis]>=maximum[box][axis]) return {};
            float local=0.f,step=0.f;
            for(int world=0;world<3;++world)
            {
                if(!Combat_Angle_Finite(matrices[box][world][axis]) || !Combat_Angle_Finite(matrices[box][world][3])) return {};
                local+=matrices[box][world][axis]*(eye[world]-matrices[box][world][3]);
                step+=matrices[box][world][axis]*ray[world];
            }
            if(std::fabs(step)<1e-7f) { if(local<minimum[box][axis] || local>maximum[box][axis]) hit=false; }
            else
            {
                float a=(minimum[box][axis]-local)/step,b=(maximum[box][axis]-local)/step;
                if(a>b) std::swap(a,b); enter=(std::max)(enter,a);exit=(std::min)(exit,b);
                if(enter>exit) hit=false;
            }
        }
        if(!hit) continue;
        if(result.First_Distance<0.f || enter<result.First_Distance)
        { result.First_Distance=enter;result.First_Group=groups[box]; }
        if(groups[box]==1 && (result.Head_Distance<0.f || enter<result.Head_Distance)) result.Head_Distance=enter;
    }
    result.Valid=true;return result;
}
