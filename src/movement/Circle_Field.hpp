#pragma once
#include "Adaptive_Circle.hpp"
#include "Map_Field.hpp"

// Far circle forecast over the map field (r12.9.32). The hull forecast (Adaptive_Circle_Forecast) sees .35-.75 s ahead
// with engine traces; a circle at 1000 u/s needs about 1.6 s to turn half way round, so a wall it finds that late leaves
// only a speed-bleeding turn. The field is the map's own collision, decoded from its .bsp: a forecast over it costs no
// engine queries, so it can look further ahead (.8 s, Circle_Steering.hpp) for every candidate curve.
//
// The arc is the same model as the hull forecast (Source air acceleration, half-step gravity, a jump on every landing). On
// top of a walkable span it lands, so boxes, crates and ledges the arc clears are floors, not walls: that is how a bhop
// reaches higher ground. While airborne it slides up walkable slopes, bonks on ceilings, and with Duck_Lift > 0 it may
// tuck the legs once (the in-air duck lifts the feet) to clear a lip a standing hull would hit.

struct Circle_Field_Result
{
    float Clear_Time = 0.f;   // seconds before the first obstruction (the full horizon when Complete)
    bool Complete = false;
    bool Ducked = false;      // the arc needed the in-air duck to clear a lip
    int Landings = 0;
    float Climb = 0.f;        // highest landing above the start, units
    float End_Speed = 0.f;
};

template <typename Steer>
inline Circle_Field_Result Circle_Field_Forecast(const Map_Field& field, const Adaptive_Circle_Input& in, int ticks,
    Steer steer, float duck_lift = 0.f)
{
    Circle_Field_Result result;
    if (!field.Ready() || !Adaptive_Circle_Valid(in)) return result;
    float position[3], velocity[3];
    for (int axis = 0; axis < 3; ++axis) { position[axis] = in.Origin[axis]; velocity[axis] = in.Velocity[axis]; }
    position[2] += .03125f;
    if (in.Grounded) velocity[2] = 301.993377f;
    // Already crouched: no second tuck
    bool ducked = in.Height < 60.f;
    const float start_z = position[2];
    const float dt = in.Interval;
    for (int tick = 0; tick < ticks; ++tick)
    {
        float next[3] = {velocity[0], velocity[1], velocity[2]};
        Adaptive_Circle_Accelerate(in, steer(velocity), next);
        next[2] -= 400.f * dt;
        float end[3];
        for (int axis = 0; axis < 3; ++axis) end[axis] = position[axis] + next[axis] * dt;
        next[2] -= 400.f * dt;
        // A crouched hull at z fills [z, z + 54], inside the standing hull's [z, z + 72]: the standing field is a
        // conservative test for it
        const Map_Field_Span* hit = field.Hit(end[0], end[1], end[2]);
        if (hit != nullptr)
        {
            const float rise = end[2] - position[2];
            const float step = std::hypot(end[0] - position[0], end[1] - position[1]);
            const float slope = hit->Top_Normal_Z >= .7f
                ? std::sqrt((std::max)(0.f, 1.f - hit->Top_Normal_Z * hit->Top_Normal_Z)) / hit->Top_Normal_Z : 0.f;
            const float allowance = .5f + step * slope + (std::max)(0.f, -rise);
            if (hit->Top_Normal_Z >= .7f && hit->Top <= position[2] + allowance && hit->Top >= end[2] - 1e-3f)
            {
                // Onto a walkable top from above or along a slope: falling lands and jumps again (the held jump),
                // rising slides up it
                end[2] = hit->Top + .03125f;
                if (field.Hit(end[0], end[1], end[2]) != nullptr) { result.Clear_Time = tick * dt; break; }
                if (next[2] <= 140.f) { next[2] = 301.993377f; ++result.Landings; result.Climb = (std::max)(result.Climb, end[2] - start_z); }
            }
            else if (rise > 0.f && hit->Bottom > position[2] - 1e-3f)
            {
                // Rising into a ceiling: the head bonks, vertical speed is cleared and the arc continues below it
                end[2] = (std::max)(position[2], hit->Bottom - .03125f);
                next[2] = 0.f;
                if (field.Hit(end[0], end[1], end[2]) != nullptr) { result.Clear_Time = tick * dt; break; }
            }
            else if (duck_lift > 0.f && !ducked && hit->Top <= end[2] + duck_lift && hit->Top_Normal_Z >= .7f)
            {
                // Tuck the legs: the feet rise by the lift, the head stays. The standing field over-reserves headroom
                // for a crouched hull, so this is conservative above the lip.
                ducked = true; result.Ducked = true;
                end[2] = (std::max)(end[2] + duck_lift, hit->Top + .03125f);
                if (field.Hit(end[0], end[1], end[2]) != nullptr) { result.Clear_Time = tick * dt; break; }
            }
            else { result.Clear_Time = tick * dt; break; }
        }
        for (int axis = 0; axis < 3; ++axis) { position[axis] = end[axis]; velocity[axis] = next[axis]; }
        result.Clear_Time = (tick + 1) * dt;
        if (tick + 1 == ticks) result.Complete = true;
    }
    result.End_Speed = std::hypot(velocity[0], velocity[1]);
    return result;
}

// One constant curve (side, strength) over the field
inline Circle_Field_Result Circle_Field_Curve(const Map_Field& field, const Adaptive_Circle_Input& in, int ticks,
    int side, float strength, float duck_lift = 0.f)
{
    return Circle_Field_Forecast(field, in, ticks,
        [&](const float* velocity) { return Adaptive_Circle_Wish(in, velocity, side, strength); }, duck_lift);
}
