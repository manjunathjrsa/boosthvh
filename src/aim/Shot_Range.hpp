#pragma once
#include "Combat_Angles.hpp"
#include <algorithm>
inline bool Shot_Point_In_Range(const float* eye, const float* point, float weapon, float optional)
{
    if (!Combat_Angle_Finite(weapon) || weapon <= 0.f || !Combat_Angle_Finite(optional) || optional < 0.f) return false;
    const float limit = optional > 0.f ? (std::min)(weapon, optional) : weapon;
    double distance = 0.;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!Combat_Angle_Finite(eye[axis]) || !Combat_Angle_Finite(point[axis])) return false;
        const double delta = static_cast<double>(point[axis]) - eye[axis];
        distance += delta * delta;
    }
    return distance <= static_cast<double>(limit) * limit;
}
