#pragma once
#include "Combat_Angles.hpp"
#include <algorithm>

// Height along the vertical chord through an oriented head box. Independent
// world Z extrema can put the point outside a pitched box or its inset.
inline bool Head_Vertical_Point(const float (*matrix)[4], const float* minimum,
    const float* maximum, float height, float* point)
{
    if (!Combat_Angle_Finite(height)) return false;
    float center[3], half[3];
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!Combat_Angle_Finite(minimum[axis]) || !Combat_Angle_Finite(maximum[axis])
            || minimum[axis] >= maximum[axis]) return false;
        center[axis] = (minimum[axis] + maximum[axis]) * .5f;
        half[axis] = (maximum[axis] - minimum[axis]) * .5f;
        if (!Combat_Angle_Finite(center[axis]) || !Combat_Angle_Finite(half[axis])) return false;
        for (int column = 0; column < 4; ++column)
            if (!Combat_Angle_Finite(matrix[axis][column])) return false;
    }
    float chord = 1e30f;
    bool vertical = false;
    for (int axis = 0; axis < 3; ++axis)
    {
        const float step = std::fabs(matrix[2][axis]);
        if (step > 1e-7f) { chord = (std::min)(chord, half[axis] / step); vertical = true; }
        point[axis] = matrix[axis][3];
        for (int local = 0; local < 3; ++local) point[axis] += matrix[axis][local] * center[local];
    }
    if (!vertical) return false;
    point[2] += (2.f * std::clamp(height, 0.f, 1.f) - 1.f) * chord * .999f;
    for (int axis = 0; axis < 3; ++axis) if (!Combat_Angle_Finite(point[axis])) return false;
    return true;
}

enum class Head_Point_Path { None, Live, Record, Forecast, Mixture };
struct Head_Point_Policy
{
    bool Search = false;
    float Height = -1.f;
    int Arm = -1, Pitch_Class = -1;
};
struct Head_Point_Choice
{
    float Point[3]{}, Height = -1.f, Clearance = 0.f, Score = -1.f;
    int Point_Index = -1, Height_Arm = -1, Pitch_Class = -1, Yaw = -1, Timing_Tick = -1;
    Head_Point_Path Path = Head_Point_Path::None;
    bool Valid = false;
};

// Bone transforms are the same rigid transforms used by the existing ray-box
// test. Clearance is distance to the nearest local face, not a hit probability.
inline bool Head_Point_Make(const float (*matrix)[4], const float* minimum, const float* maximum,
    const float* point, Head_Point_Choice& choice)
{
    choice = {};
    float clearance = 1e30f;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!Combat_Angle_Finite(minimum[axis]) || !Combat_Angle_Finite(maximum[axis])
            || minimum[axis] >= maximum[axis] || !Combat_Angle_Finite(point[axis])) return false;
        float local = 0.f;
        for (int world = 0; world < 3; ++world)
        {
            if (!Combat_Angle_Finite(matrix[world][axis]) || !Combat_Angle_Finite(matrix[world][3])
                || !Combat_Angle_Finite(point[world])) return false;
            local += matrix[world][axis]*(point[world]-matrix[world][3]);
        }
        const float margin = (std::min)(local-minimum[axis],maximum[axis]-local);
        if (!Combat_Angle_Finite(margin) || margin < -.0001f) return false;
        clearance = (std::min)(clearance,(std::max)(0.f,margin));
    }
    std::copy(point,point+3,choice.Point);
    choice.Clearance = clearance; choice.Valid = true;
    return true;
}

inline bool Head_Point_Better(const Head_Point_Choice& candidate, const Head_Point_Choice& incumbent)
{
    if (!candidate.Valid || !Combat_Angle_Finite(candidate.Score) || candidate.Score < 0.f
        || !Combat_Angle_Finite(candidate.Clearance) || candidate.Clearance < 0.f) return false;
    return !incumbent.Valid || candidate.Score > incumbent.Score
        || (candidate.Score == incumbent.Score && candidate.Clearance > incumbent.Clearance);
}

inline int Head_Vertical_Choices(const float (*matrix)[4], const float* minimum,
    const float* maximum, const Head_Point_Policy& policy, Head_Point_Choice (&choices)[5])
{
    const float heights[5] = {policy.Height,.5f,.75f,.25f,.95f};
    int count = 0;
    for (int index = 0; index < 5; ++index)
    {
        float point[3];
        if (!Head_Vertical_Point(matrix,minimum,maximum,heights[index],point)) continue;
        bool duplicate = false;
        for (int previous = 0; previous < count; ++previous)
            duplicate |= std::fabs(point[0]-choices[previous].Point[0])+std::fabs(point[1]-choices[previous].Point[1])
                +std::fabs(point[2]-choices[previous].Point[2]) < .001f;
        if (duplicate || !Head_Point_Make(matrix,minimum,maximum,point,choices[count])) continue;
        auto& choice = choices[count++];
        choice.Height = std::clamp(heights[index],0.f,1.f); choice.Point_Index = index;
        choice.Height_Arm = index == 0 ? policy.Arm : -1;
        choice.Pitch_Class = policy.Pitch_Class;
    }
    return count;
}

inline bool Head_Height_Feedback_Relevant(bool extrapolated, bool registered, bool head, bool record_relevant)
{ return registered && (head || (!extrapolated && record_relevant)); }

// Retain the configured point first, then try interior heights in the same
// head box. No alternate hitgroup or confidence relaxation is introduced.
inline int Head_Vertical_Candidates(const float (*matrix)[4], const float* minimum,
    const float* maximum, float preferred, float (*points)[3])
{
    const float heights[5] = {preferred,.5f,.75f,.25f,.95f};
    int count = 0;
    for (float height : heights)
    {
        float point[3];
        if (!Head_Vertical_Point(matrix,minimum,maximum,height,point)) continue;
        bool duplicate = false;
        for (int i=0;i<count;++i)
            duplicate |= std::fabs(point[0]-points[i][0])+std::fabs(point[1]-points[i][1])+std::fabs(point[2]-points[i][2]) < .001f;
        if (!duplicate) { for (int axis=0;axis<3;++axis) points[count][axis]=point[axis]; ++count; }
    }
    return count;
}
