#include "../src/movement/Bhop_Turn.hpp"
#include <cstdio>
#include <limits>
#include <cstdlib>

static int Failures = 0;
#define CHECK(Condition, Message) do { if (!(Condition)) { std::printf("FAIL: %s (line %d)\n", Message, __LINE__); ++Failures; } } while (0)

struct World
{
    // Vertical wall planes: the path may not pass x = Wall_X (when Has_X) in either direction
    bool Has_X = false; float Wall_X = 0.f;
    bool Has_Y = false; float Wall_Y = 0.f;
    int Calls = 0;

    bool operator()(const float* from, const float* to, float, float padding, Adaptive_Circle_Trace& hit)
    {
        ++Calls;
        float fraction = 1.f;
        auto cross = [&](bool has, float plane, int axis)
        {
            if (!has) return;
            const float a = from[axis] - plane, b = to[axis] - plane;
            // Padding widens the swept envelope on both sides
            const float low = (std::min)(a, b) - padding, high = (std::max)(a, b) + padding;
            if (low < 0.f && high > 0.f)
            {
                const bool crossing = (a < 0.f) != (b < 0.f);
                fraction = (std::min)(fraction, crossing ? std::fabs(a) / (std::fabs(a) + std::fabs(b) + 1e-6f) : 0.f);
            }
        };
        cross(Has_X, Wall_X, 0);
        cross(Has_Y, Wall_Y, 1);
        hit.Fraction = fraction;
        hit.Normal_Z = 0.f;
        return true;
    }
};

struct Result
{
    bool Hit_Wall = false;
    int Ticks_To_Target = -1;
    float Start_Speed = 0.f, End_Speed = 0.f, Minimum_Speed = 1e9f;
    int Evading_Ticks = 0;
};

static Adaptive_Circle_Input Make_Input(float air, float speed, float heading_degrees)
{
    Adaptive_Circle_Input in;
    in.Origin[2] = 500.f;
    in.Velocity[0] = std::cos(heading_degrees / 57.2957795f) * speed;
    in.Velocity[1] = std::sin(heading_degrees / 57.2957795f) * speed;
    in.Air_Accelerate = air; in.Wish_Speed = 250.f; in.Interval = .01f; in.Friction = 1.f; in.Height = 72.f;
    return in;
}

// One strafe of `seconds` towards world yaw `target`. Tight: the new mode; otherwise the plain max-gain strafe.
static Result Run(float air, float speed, float start_heading, float target, bool tight, bool evade, World world,
    float seconds = 3.f, float wall_start_x = 0.f)
{
    Result result;
    Adaptive_Circle_Input in = Make_Input(air, speed, start_heading);
    in.Origin[0] = wall_start_x;
    result.Start_Speed = speed;
    int previous_side = 0;
    const int ticks = static_cast<int>(seconds / in.Interval);
    for (int tick = 0; tick < ticks; ++tick)
    {
        const float current = std::hypot(in.Velocity[0], in.Velocity[1]);
        const float heading = std::atan2(in.Velocity[1], in.Velocity[0]) * 57.2957795f;
        const float error = std::remainder(target - heading, 360.f);
        Bhop_Turn_Decision decision;
        decision.Side = error > 0.f ? 1 : -1;
        decision.Strength = tight ? Bhop_Turn_Strength(error) : 1.f;
        if (tight && evade) decision = Bhop_Turn_Choose(in, target, error, previous_side, world);
        previous_side = decision.Evading ? decision.Side : 0;
        result.Evading_Ticks += decision.Evading;
        const auto control = Adaptive_Circle_Wish(in, in.Velocity, decision.Side, decision.Strength);
        float before[2] = {in.Origin[0], in.Origin[1]};
        Adaptive_Circle_Accelerate(in, control, in.Velocity);
        in.Origin[0] += in.Velocity[0] * in.Interval; in.Origin[1] += in.Velocity[1] * in.Interval;
        Adaptive_Circle_Trace hit;
        float from[3] = {before[0], before[1], in.Origin[2]}, to[3] = {in.Origin[0], in.Origin[1], in.Origin[2]};
        world(from, to, 72.f, 0.f, hit);
        if (hit.Fraction < 1.f) { result.Hit_Wall = true; break; }
        const float after = std::hypot(in.Velocity[0], in.Velocity[1]);
        result.Minimum_Speed = (std::min)(result.Minimum_Speed, after);
        (void)current;
        const float new_heading = std::atan2(in.Velocity[1], in.Velocity[0]) * 57.2957795f;
        if (result.Ticks_To_Target < 0 && std::fabs(std::remainder(target - new_heading, 360.f)) < 3.f) result.Ticks_To_Target = tick;
    }
    result.End_Speed = std::hypot(in.Velocity[0], in.Velocity[1]);
    return result;
}

int main()
{
    // Strength: plain inside the free band, constant speed from the full error, continuous in between
    CHECK(Bhop_Turn_Strength(0.f) == 1.f && Bhop_Turn_Strength(12.f) == 1.f, "no extra strength inside the free band");
    CHECK(Bhop_Turn_Strength(60.f) == 2.f && Bhop_Turn_Strength(-170.f) == 2.f, "full strength from the full error, either side");
    CHECK(std::fabs(Bhop_Turn_Strength(36.f) - 1.5f) < 1e-5f, "linear in between");
    CHECK(Bhop_Turn_Strength(std::numeric_limits<float>::quiet_NaN()) == 1.f, "non-finite error stays plain");

    if (std::getenv("BHOP_TURN_VERBOSE"))
    {
        World open;
        for (float flick : {90.f, 180.f})
            for (float speed : {400.f, 800.f, 1300.f})
            {
                const Result plain = Run(1000.f, speed, 0.f, flick, false, false, open);
                const Result tight = Run(1000.f, speed, 0.f, flick, true, false, open);
                std::printf("turn %3.0f at %4.0f u/s: plain %3d ticks (end %.0f u/s), tight %3d ticks (min %.0f, end %.0f)\n", flick, speed,
                    plain.Ticks_To_Target, plain.End_Speed, tight.Ticks_To_Target, tight.Minimum_Speed, tight.End_Speed);
            }
        for (float speed : {500.f, 800.f, 1300.f})
        {
            World wall; wall.Has_X = true; wall.Wall_X = 600.f;
            const Result evaded = Run(1000.f, speed, 0.f, 0.f, true, true, wall);
            const Result control = Run(1000.f, speed, 0.f, 0.f, true, false, wall);
            std::printf("wall at 600 ahead, %4.0f u/s: evaded=%d (evading ticks %d, min speed %.0f); without evasion hit=%d\n", speed,
                !evaded.Hit_Wall, evaded.Evading_Ticks, evaded.Minimum_Speed, control.Hit_Wall);
        }
    }

    // Sudden turns in open space: faster than the plain strafe, and never slower than the speed it started with
    for (float air : {100.f, 1000.f})
        for (float flick : {45.f, 90.f, 135.f, 180.f, -120.f})
            for (float speed : {400.f, 800.f, 1300.f})
            {
                World open;
                const Result plain = Run(air, speed, 0.f, flick, false, false, open);
                const Result tight = Run(air, speed, 0.f, flick, true, false, open);
                CHECK(tight.Ticks_To_Target >= 0, "the tight turn reaches the new heading");
                CHECK(tight.Minimum_Speed + 1.f >= speed, "a tight turn never loses speed");
                if (air >= 1000.f && std::fabs(flick) >= 90.f)
                    CHECK(tight.Ticks_To_Target * 10 <= plain.Ticks_To_Target * 7, "at least 30% fewer ticks for a 90+ degree turn");
                CHECK(tight.Ticks_To_Target <= plain.Ticks_To_Target || plain.Ticks_To_Target < 0, "never slower than the plain strafe");
            }

    // Open space with a small error: nothing changes (plain strength, no evasion, few queries)
    {
        World open;
        Adaptive_Circle_Input in = Make_Input(1000.f, 900.f, 0.f);
        const Bhop_Turn_Decision d = Bhop_Turn_Choose(in, 5.f, 5.f, 0, open);
        CHECK(!d.Evading && !d.Blocked && d.Strength == 1.f && d.Side == 1, "small error in the open is the plain strafe");
        CHECK(d.Traces > 0 && d.Traces <= 24, "a clear forecast is cheap");
    }

    // A wall ahead: the path is forecast blocked and an evasion that stays clear is taken, speed kept, never through the wall
    for (float air : {100.f, 1000.f})
        for (float speed : {500.f, 800.f, 1300.f})
        {
            World wall; wall.Has_X = true; wall.Wall_X = 600.f;
            Result result = Run(air, speed, 0.f, 0.f, true, true, wall, 3.f, 0.f);
            CHECK(!result.Hit_Wall, "does not run into a wall straight ahead");
            if (air >= 1000.f) CHECK(result.Minimum_Speed + 1.f >= speed, "evading a wall keeps the speed");
            CHECK(result.Evading_Ticks > 0, "evasion was used");
            // Without evasion the same run hits it
            Result plain = Run(air, speed, 0.f, 0.f, true, false, wall, 3.f, 0.f);
            CHECK(plain.Hit_Wall, "control: the same run without evasion hits the wall");
        }

    // A U-turn: the target is straight behind and a wall is close on the turning side
    {
        World room; room.Has_Y = true; room.Wall_Y = 220.f;
        Result result = Run(1000.f, 800.f, 0.f, 180.f, true, true, room, 3.f, 0.f);
        CHECK(!result.Hit_Wall, "a U-turn along a wall does not hit it");
        CHECK(result.Ticks_To_Target >= 0, "the U-turn completes");
        CHECK(result.Minimum_Speed + 1.f >= 800.f, "the U-turn keeps the speed");
    }

    // Query budget and failures: no evasion decision from an incomplete forecast
    {
        Adaptive_Circle_Input in = Make_Input(1000.f, 900.f, 0.f);
        int calls = 0;
        auto refuse = [&](const float*, const float*, float, float, Adaptive_Circle_Trace&) { ++calls; return false; };
        Bhop_Turn_Decision d = Bhop_Turn_Choose(in, 0.f, 0.f, 0, refuse);
        CHECK(d.Limited && !d.Evading && calls == 1, "a trace that is out of time stops the forecast and does not evade");
        auto solid = [&](const float*, const float*, float, float, Adaptive_Circle_Trace& hit) { hit.Solid = true; return true; };
        d = Bhop_Turn_Choose(in, 0.f, 0.f, 0, solid, 48);
        CHECK(d.Traces <= 48 && !d.Evading, "boxed in: bounded queries, keeps the tracking path");
        in.Velocity[0] = std::numeric_limits<float>::quiet_NaN();
        d = Bhop_Turn_Choose(in, 0.f, 10.f, 0, solid);
        CHECK(!d.Evading && d.Traces == 0, "invalid input is not forecast");
    }

    if (Failures) { std::printf("%d failure(s)\n", Failures); return 1; }
    std::puts("Bhop turn regressions passed: constant-speed tight turns, open-space parity, wall evasion, U-turn, budgets");
    return 0;
}
