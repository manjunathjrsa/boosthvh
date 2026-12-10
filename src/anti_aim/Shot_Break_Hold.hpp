#pragma once
#include <cmath>
#include "../aim/Combat_Angles.hpp"

// r12.4 (Shot_Break_Hold): engine-free decision whether to hold the trigger for a few commands so that the packet that
// carries my shot also breaks lag compensation (Copy_Command.hpp; tests/shot_break_hold.cpp).
//
// With Hide_Shot the shot command is choked and the next command is sent. If my origin then is less than 64 units
// from my last sent origin, that packet leaves a record enemies can shoot. In the logs (r builds, me at 290 u/s or
// more), shots at me while my lag compensation was intact hit my head 40 of 459 times (8.7%); while it was broken,
// 224 of 5719 (3.9%).

// Ticks to hold before firing: 0 fires now (the send after this shot already breaks lag compensation, or holding
// can't make it break within Maximum_Hold ticks or before the fakelag's cap ends the group). Reference: my last sent
// origin before this command. Origin and Velocity: after this command ran in prediction. The forced send after a shot
// fired on this command carries my origin one command later.
inline int Shot_Break_Hold_Ticks(const float* Reference, const float* Origin, const float* Velocity, float Interval,
    int Choked, int Planned_Choke, int Maximum_Hold, float Turn = 0.f)
{
    if (Maximum_Hold <= 0 || Interval <= 0.f) return 0;

    for (int Hold = 0; Hold <= Maximum_Hold; ++Hold)
    {
        const float Ahead = Interval * static_cast<float>(Hold + 1);

        float Predicted[3] = {Origin[0] + Velocity[0]*Ahead, Origin[1] + Velocity[1]*Ahead, Origin[2] + Velocity[2]*Ahead};
        if (Combat_Angle_Finite(Turn) && std::fabs(Turn) > .0001f)
        {
            Predicted[0] = Origin[0]; Predicted[1] = Origin[1];
            float x = Velocity[0], y = Velocity[1];
            const float cosine = std::cos(Turn*Interval), sine = std::sin(Turn*Interval);
            for (int tick = 0; tick <= Hold; ++tick)
            {
                const float next_x = x*cosine-y*sine;
                y = x*sine+y*cosine; x = next_x;
                Predicted[0] += x*Interval; Predicted[1] += y*Interval;
            }
        }
        float Squared = 0.f;

        for (int Axis = 0; Axis != 3; ++Axis)
        {
            const float Delta = Predicted[Axis] - Reference[Axis];

            Squared += Delta * Delta;
        }

        if (Squared > 4096.f)
        {
            if (Hold == 0) return 0;

            // The command sent after the shot must still come before the fakelag's cap sends the group anyway
            return Choked + Hold + 1 <= Planned_Choke ? Hold : 0;
        }
    }

    return 0;
}
