#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

// The bhop strafe of Segregation (github.com/qwertyuiop3/Segregation, Copy_Command.hpp, the Jump_State == 4 branch),
// engine-free so tests/bhop_mouse_strafe.cpp can compare it with that code line for line.
//
// The mouse turn per command picks the side. A turn slower than atan(30 / speed) degrees (the most one command's air
// acceleration can follow: the add-speed cap is 30 u/s) puts the movement yaw on the velocity, so the push is exactly
// perpendicular to it, on the side the view is on. A faster turn leaves the yaw on the view and pushes towards the turn.
// Forward is 0 and the side move is +-400 either way.
//
// The one difference from Segregation: with no velocity at all (standing, atan2 of 0, 0 is east) the view stays the
// movement yaw instead of turning to east.
struct Bhop_Mouse_Strafe_Result
{
    float Yaw = 0.f;

    float Side_Move = -400.f;
};

// Exponent-bit test: a NaN comparison is not reliable under /fp:fast
inline bool Bhop_Mouse_Strafe_Finite(float Value)
{
    std::uint32_t Bits;
    std::memcpy(&Bits, &Value, sizeof(Bits));
    volatile std::uint32_t Observed = Bits;
    return (Observed & 0x7f800000u) != 0x7f800000u;
}

inline Bhop_Mouse_Strafe_Result Bhop_Mouse_Strafe(float View_Yaw, float Previous_View_Yaw, float Velocity_X, float Velocity_Y)
{
    Bhop_Mouse_Strafe_Result Result;
    Result.Yaw = View_Yaw;
    if (!Bhop_Mouse_Strafe_Finite(View_Yaw) || !Bhop_Mouse_Strafe_Finite(Previous_View_Yaw)
        || !Bhop_Mouse_Strafe_Finite(Velocity_X) || !Bhop_Mouse_Strafe_Finite(Velocity_Y))
        return Result;

    const float Difference = std::remainder(View_Yaw - Previous_View_Yaw, 360.f);
    const float Speed = std::hypot(Velocity_X, Velocity_Y);

    if (std::fabs(Difference) < std::atan2(30.f, Speed) * 180.f / 3.1415927f)
    {
        const float Velocity_Yaw = std::atan2(Velocity_Y, Velocity_X) * 180.f / 3.1415927f;
        const float Strafe_Angle = Speed < 1.f ? 0.f : std::remainder(View_Yaw - Velocity_Yaw, 360.f);
        Result.Side_Move = std::signbit(Strafe_Angle) == 0 ? -400.f : 400.f;
        Result.Yaw = View_Yaw - Strafe_Angle;
    }
    else
    {
        Result.Side_Move = std::signbit(Difference) == 0 ? -400.f : 400.f;
    }
    return Result;
}
