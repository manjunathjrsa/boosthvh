#pragma once

#include "../aim/Combat_Angles.hpp"

inline bool Diagnostic_Bone_Matrix_Valid(const float (*matrix)[4])
{
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 4; ++column)
            if (!Combat_Angle_Finite(matrix[row][column])) return false;

    // Inverse transforms in the ray diagnostic use the transpose. Check that
    // the basis is orthonormal, allowing for rounding in captured matrices.
    constexpr double tolerance = .001;
    for (int axis = 0; axis < 3; ++axis)
        for (int other = 0; other <= axis; ++other)
        {
            double dot = 0.0;
            for (int row = 0; row < 3; ++row)
                dot += static_cast<double>(matrix[row][axis]) * matrix[row][other];
            const double expected = axis == other ? 1.0 : 0.0;
            if (std::fabs(dot - expected) > tolerance) return false;
        }
    return true;
}
