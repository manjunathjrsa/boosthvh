// Bhop_Mouse_Strafe (src/movement/Bhop_Mouse_Strafe.hpp) against the bhop strafe of Segregation
// (github.com/qwertyuiop3/Segregation, Copy_Command.hpp, the Jump_State == 4 branch), written out below as it is there.
#include "../src/movement/Bhop_Mouse_Strafe.hpp"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

static void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}

struct Random
{
    std::uint32_t State;
    explicit Random(std::uint32_t seed) : State(seed ? seed : 1u) {}
    unsigned int Next() { State ^= State << 13; State ^= State >> 17; State ^= State << 5; return State; }
    float Range(float low, float high) { return low + (high - low) * static_cast<float>(Next() >> 8) * (1.f / 16777216.f); }
};

// Segregation, verbatim: Move_Angles[1] is the view yaw, Previous_Move_Angle_Y the one of the command before
static void Reference(float View_Yaw, float Previous, const float* Velocity, float& Move_Angle_Y, float& Move_1)
{
    Move_Angle_Y = View_Yaw;
    float Difference = __builtin_remainderf(Move_Angle_Y - Previous, 360.f);
    if (__builtin_fabsf(Difference) < __builtin_atan2f(30.f, __builtin_hypotf(Velocity[0], Velocity[1])) * 180.f / 3.1415927f)
    {
        float Strafe_Angle = __builtin_remainderf(Move_Angle_Y - __builtin_atan2f(Velocity[1], Velocity[0]) * 180.f / 3.1415927f, 360.f);
        if (__builtin_signbitf(Strafe_Angle) == 0) Move_1 = -400.f; else Move_1 = 400.f;
        Move_Angle_Y -= Strafe_Angle;
    }
    else
    {
        if (__builtin_signbitf(Difference) == 0) Move_1 = -400.f; else Move_1 = 400.f;
    }
}

static void Same_As_Segregation()
{
    Random random(0xC0FFEEu);
    for (int trial = 0; trial != 200000; ++trial)
    {
        const float speed = trial % 7 == 0 ? random.Range(1.f, 300.f) : random.Range(250.f, 1800.f);
        const float heading = random.Range(-180.f, 180.f);
        const float velocity[2] = { speed * std::cos(heading * 0.0174532925f), speed * std::sin(heading * 0.0174532925f) };
        const float previous = random.Range(-180.f, 180.f);
        // Mouse turns from none to far past the limit; the view may wrap round +-180
        const float turn = (trial % 3 == 0 ? random.Range(-0.4f, 0.4f) : random.Range(-12.f, 12.f));
        const float view = std::remainder(previous + turn, 360.f);
        float reference_yaw, reference_side;
        Reference(view, previous, velocity, reference_yaw, reference_side);
        const Bhop_Mouse_Strafe_Result result = Bhop_Mouse_Strafe(view, previous, velocity[0], velocity[1]);
        Check(result.Side_Move == reference_side, "same side move as Segregation");
        Check(std::fabs(std::remainder(result.Yaw - reference_yaw, 360.f)) < 0.01f, "same movement yaw as Segregation");
    }
}

static void Slow_Turn_Is_Perpendicular_To_The_Velocity()
{
    Random random(0x5EEDu);
    int slow = 0;
    for (int trial = 0; trial != 50000; ++trial)
    {
        const float speed = random.Range(300.f, 1600.f);
        const float heading = random.Range(-180.f, 180.f);
        const float vx = speed * std::cos(heading * 0.0174532925f), vy = speed * std::sin(heading * 0.0174532925f);
        const float limit = std::atan2(30.f, speed) * 180.f / 3.1415927f;
        const float previous = random.Range(-180.f, 180.f);
        const float view = std::remainder(previous + random.Range(-0.9f, 0.9f) * limit, 360.f);
        const Bhop_Mouse_Strafe_Result result = Bhop_Mouse_Strafe(view, previous, vx, vy);
        slow += 1;
        // The push is the side move along the right vector of the movement yaw: perpendicular to the velocity
        const float yaw = result.Yaw * 0.0174532925f;
        const float push_x = std::sin(yaw) * result.Side_Move, push_y = -std::cos(yaw) * result.Side_Move;
        const float dot = (push_x * vx + push_y * vy) / (400.f * speed);
        Check(std::fabs(dot) < 0.002f, "a slow mouse turn pushes perpendicular to the velocity");
        // On the side the view is on: the push turns the velocity towards the view
        const float view_side = std::remainder(view - heading, 360.f);
        const float cross = vx * push_y - vy * push_x;
        if (std::fabs(view_side) > 0.05f) Check((cross > 0.f) == (view_side > 0.f), "the push turns the velocity towards the view");
        Check(result.Side_Move == -400.f || result.Side_Move == 400.f, "side move is +-400");
    }
    Check(slow == 50000, "ran");
}

static void Fast_Turn_Follows_The_Mouse()
{
    // Turning faster than the limit leaves the yaw on the view and pushes towards the turn, both ways
    const Bhop_Mouse_Strafe_Result left = Bhop_Mouse_Strafe(40.f, 30.f, 1000.f, 0.f);
    Check(left.Yaw == 40.f && left.Side_Move == -400.f, "mouse left (yaw up): view kept, -400");
    const Bhop_Mouse_Strafe_Result right = Bhop_Mouse_Strafe(20.f, 30.f, 1000.f, 0.f);
    Check(right.Yaw == 20.f && right.Side_Move == 400.f, "mouse right (yaw down): view kept, +400");
    // Across the +-180 seam
    const Bhop_Mouse_Strafe_Result seam = Bhop_Mouse_Strafe(-175.f, 175.f, 0.f, 1000.f);
    Check(seam.Yaw == -175.f && seam.Side_Move == -400.f, "a turn over +-180 keeps its direction");
}

static void Edge_Cases()
{
    // Standing: no velocity direction, the view stays the movement yaw
    const Bhop_Mouse_Strafe_Result still = Bhop_Mouse_Strafe(77.f, 77.f, 0.f, 0.f);
    Check(still.Yaw == 77.f, "standing: view kept");
    Check(still.Side_Move == -400.f || still.Side_Move == 400.f, "standing: a side move");
    // Non-finite input: view, -400
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    for (float bad : { nan, inf, -inf })
    {
        const Bhop_Mouse_Strafe_Result a = Bhop_Mouse_Strafe(10.f, 10.f, bad, 5.f);
        const Bhop_Mouse_Strafe_Result b = Bhop_Mouse_Strafe(bad, 10.f, 500.f, 5.f);
        const Bhop_Mouse_Strafe_Result c = Bhop_Mouse_Strafe(10.f, bad, 500.f, bad);
        Check(a.Yaw == 10.f && a.Side_Move == -400.f, "non-finite velocity: view, -400");
        Check(Bhop_Mouse_Strafe_Finite(c.Yaw) && Bhop_Mouse_Strafe_Finite(c.Side_Move), "non-finite input gives finite output");
        (void)b;
    }
}

int main()
{
    Same_As_Segregation();
    Slow_Turn_Is_Perpendicular_To_The_Velocity();
    Fast_Turn_Follows_The_Mouse();
    Edge_Cases();
    std::puts("bhop_mouse_strafe: ok");
    return 0;
}
