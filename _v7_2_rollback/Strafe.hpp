// Strafing helpers and Circle_Strafe. Auto_Bhop (and its map grid and path checks) was removed in the fortieth round;
// the strafe math, the player-solid trace (Extrapolate's Simulate_Motion uses it) and the manual strafer in
// Copy_Command.hpp stay.
//
// Optimal strafe angle (CGameMovement::AirAccelerate): in the air the "add speed" test caps the wish speed at 30, but
// the acceleration itself uses the full wish speed (the weapon's max speed, 260 at most with the scout):
//   a = sv_airaccelerate * max speed * tick interval * surface friction.
// Speed is added only while (velocity . wish direction) < 30.
// With the wish direction at angle T from the velocity, the speed squared grows by a^2 + 2 * a * v * cos(T) per tick,
// as long as v * cos(T) <= 30 - a. So the best angle is cos(T) = (30 - a) / v when a < 30, and exactly sideways
// (90 degrees) when a >= 30.

// sv_airaccelerate as the server set it: client.dll keeps a replicated copy (ConVar at 0x243E9340, v34;
// +12 name, +24 parent, +40 float value). The name pointer is checked first, so a different layout falls back to 10.

// 1 when the last call read the server's value, 0 when it fell back to 10 (the ConVar wasn't where it was expected, or
// its value was out of range). Forty-first round: the 16:08 log said "sv_airaccelerate 10" on the boost server, where a
// strafer was measured turning faster than 10 allows, so the lead now tells the two apart (Copy_Command.hpp).

__int8 Strafe_Air_Accelerate_Read;

float Strafe_Get_Air_Accelerate()
{
	unsigned __int32 Variable = 608080704;

	Strafe_Air_Accelerate_Read = 0;

	if (*(unsigned __int32*)(Variable + 12) != 0x2431DC54)
	{
		return 10.f;
	}

	void* Parent = *(void**)(Variable + 24);

	if (Parent != nullptr)
	{
		Variable = (unsigned __int32)Parent;
	}

	float Value = *(float*)(Variable + 40);

	if (Prediction_Time_Finite(Value) && Value >= 0.f)
	{
		if (Value < 100000.f)
		{
			Strafe_Air_Accelerate_Read = 1;

			return Value;
		}
	}

	return 10.f;
}

// Angle in degrees between the velocity and the wish direction that adds the most speed this tick

float Strafe_Optimal_Angle(float Speed, float Interval, float Wish_Speed = 260.f, float Friction = 1.f)
{
	float Acceleration = Strafe_Get_Air_Accelerate() * Wish_Speed * Interval * Friction;

	if (Acceleration >= 30.f)
	{
		return 90.f;
	}

	if (Speed <= 30.f - Acceleration)
	{
		return 0.f;
	}

	return __builtin_acosf((30.f - Acceleration) / Speed) * 180.f / 3.1415927f;
}

// Smallest circle (radius) I can strafe around at this speed: each tick a sideways push of a (at most 30) turns the
// velocity by about a / v radians, so the turn rate is a / v * tick rate and the radius v^2 / (a * tick rate).
// At 100 tick: about 330 units at 1000 u/s, 560 at 1300 u/s.

float Strafe_Turn_Acceleration(float Interval)
{
	return min(30.f, Strafe_Get_Air_Accelerate() * 250.f * Interval);
}

float Strafe_Turn_Radius(float Speed, float Interval)
{
    const float acceleration = Strafe_Turn_Acceleration(Interval);
	return acceleration > 0.f ? Speed * Speed * Interval / acceleration : 1e30f;
}

// Same ray as the aimbot's traces, but with MASK_PLAYERSOLID (what blocks player movement)

void Strafe_Trace(float* Start, float* End, void* Skip, Autowall_Trace_Structure* Trace)
{
	using Initialize_Ray_Type = void(__thiscall*)(void* Ray, float* Start, float* End);

	using Perform_Trace_Type = void(__thiscall*)(void* Tracer, void* Ray, __int32 Mask, void* Filter, void* Trace);

	Autowall_Ray_Structure Ray;

	Initialize_Ray_Type(537380224)(&Ray, Start, End);

	Autowall_Filter_Structure Filter = { (void*)607282692, Skip, 0 };

	Perform_Trace_Type(537565888)((void*)540446304, &Ray, 33636363, &Filter, Trace);
}

// Circle strafe holds a direction and forecasts the swept player hull along both arcs.

__int8 Circle_Strafe_Side = 1;

__int8 Circle_Strafe_Was_Down;

float Circle_Strafe_Flip_Time;
float Circle_Strafe_Wish_Angle = 90.f;

// IVEngineClient012::Con_IsVisible and IEngineVGui001::IsGameUIVisible,
// checked against the installed build's vtables before calling either method.
bool Circle_Strafe_Input_Allowed()
{
    if (V7_Menu_Open || V7_Profile_Editing || V7_Bind_Capture) return false;
    auto* player = *reinterpret_cast<void**>(607867332);
    if (!player || *reinterpret_cast<unsigned char*>(reinterpret_cast<unsigned int>(player) + 135)) return false;
    if (*reinterpret_cast<unsigned int*>(540435380) != 0x202e62b4
        || *reinterpret_cast<unsigned int*>(0x2053a398) != 0x20318714) return false;
    using Visible = bool(__thiscall*)(void*);
    if (Visible(0x20023fc0)(reinterpret_cast<void*>(540435380))
        || Visible(0x201a72f0)(reinterpret_cast<void*>(0x2053a398))) return false;
    // Native VGUI keyboard focus owns chat/text input. The v34 GetFocus
    // getter and singleton were recovered from VGUI_Input005, not guessed
    // from a later SDK's object layout. vgui2.dll may be relocated.
    static const unsigned char* gui = reinterpret_cast<const unsigned char*>(GetModuleHandleW(L"vgui2.dll"));
    static const bool verified = []
    {
        if (!gui) return false;
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(gui);
        const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(gui + dos->e_lfanew);
        const unsigned char signature[] = {0x8b,0x91,0x80,0x04,0x00,0x00};
        return pe->FileHeader.TimeDateStamp == 0x473a5866 && pe->OptionalHeader.SizeOfImage == 0x75000
            && !memcmp(gui + 0x9660, signature, sizeof(signature));
    }();
    if (!verified || *reinterpret_cast<const unsigned int*>(gui + 0x6c420) != reinterpret_cast<unsigned int>(gui + 0x5b0ec)) return false;
    using Get_Focus = unsigned int(__thiscall*)(const void*);
    return Get_Focus(gui + 0x9660)(gui + 0x6c420) == 0;
}

__int8 Circle_Strafe_Key_Down()
{
	if (Interface_Circle_Strafe.Integer == 0)
	{
		return 0;
	}

	DWORD Foreground_Process = 0;

	GetWindowThreadProcessId(GetForegroundWindow(), &Foreground_Process);

	if (Foreground_Process != GetCurrentProcessId())
	{
		return 0;
	}

	__int32 Key = Interface_Circle_Strafe_Key.Integer;

	if (Key <= 0 || Key > 254)
	{
		return 0;
	}

	return (GetAsyncKeyState(Key) & 0x8000) != 0 && Circle_Strafe_Input_Allowed();
}

// Hull layout verified against engine.dll 0x2007C580: four packed Vector3
// fields at 0/12/24/36, followed by IsRay/IsSwept at 48/49.
struct Strafe_Hull_Ray
{
    float Start[3];
    float Delta[3];
    float Start_Offset[3];
    float Extents[3];
    unsigned char Is_Ray;
    unsigned char Is_Swept;
};
static_assert(__builtin_offsetof(Strafe_Hull_Ray, Extents) == 36);
static_assert(__builtin_offsetof(Strafe_Hull_Ray, Is_Ray) == 48);

void Strafe_Trace_Hull(float* Start, float* End, void* Player, float Height, Autowall_Trace_Structure* Trace, float Padding = 0.f)
{
    Strafe_Hull_Ray Ray = {};
    for (int Axis = 0; Axis < 3; ++Axis)
    {
        Ray.Start[Axis] = Start[Axis];
        Ray.Delta[Axis] = End[Axis] - Start[Axis];
        Ray.Is_Swept |= Ray.Delta[Axis] != 0.f;
    }
    Ray.Extents[0] = Ray.Extents[1] = 16.f + Padding;
    Ray.Extents[2] = Height * .5f;
    Ray.Start[2] += Ray.Extents[2];
    Ray.Start_Offset[2] = -Ray.Extents[2];
    Autowall_Filter_Structure Filter = { (void*)607282692, Player, 0 };
    using Trace_Type = void(__thiscall*)(void*, void*, int, void*, void*);
    Trace_Type(537565888)((void*)540446304, &Ray, 33636363, &Filter, Trace);
}

// Collision planning is a bounded forecast, not a second movement prediction.
// Integrate Source air acceleration per tick, then sweep a hull enclosing each
// short curved segment. A clear held side needs only six hull traces per plan.
struct Circle_Strafe_Planner
{
    float Checked = -100.f, Origin[3]{}, Heading = 0.f, Speed = 0.f, Vertical = 0.f;
    float Height = 72.f, Acceleration = 0.f, Interval = 0.f, Tightness = 0.f;
    float Escape_Yaw = 0.f;
    bool Grounded = false, Escape = false;
    int Command = 0;
    unsigned int Plans = 0, Traces = 0, Cached = 0, Limited = 0, Switches = 0;
    double Total_Ms = 0., Maximum_Ms = 0.;
    float Reported = 0.f;
    void Report(float now, double start)
    {
        const double elapsed = V7_Now_Ms() - start;
        Total_Ms += elapsed; Maximum_Ms = (std::max)(Maximum_Ms, elapsed);
        if (now < Reported || now - Reported >= 10.f)
        {
            Statistics_Log("CIRCLE PERF -> plans %u | hull traces %u | cached %u | budget stops %u | direction changes %u | plan avg/max %.3f/%.3f ms | held side %d tightness %.1f escape %d",
                Plans, Traces, Cached, Limited, Switches, Plans ? Total_Ms / Plans : 0., Maximum_Ms, Circle_Strafe_Side, Tightness, Escape);
            Reported = now; Plans = Traces = Cached = Limited = Switches = 0;
            Total_Ms = Maximum_Ms = 0.;
        }
    }
};
Circle_Strafe_Planner Circle_Planner;

float Strafe_Surface_Friction(void* player)
{
    // The existing prediction descriptor registers m_surfaceFriction at +3936.
    const float value = *reinterpret_cast<float*>(reinterpret_cast<unsigned int>(player) + 3936);
    return Prediction_Time_Finite(value) && value >= 0.f && value <= 2.f ? value : 1.f;
}

struct Circle_Strafe_Forecast { float Clear = 0.f; bool Complete = false; float Normal_X = 0.f, Normal_Y = 0.f; };
Circle_Strafe_Forecast Circle_Strafe_Forecast_Path(void* player, const float* origin, const float* velocity,
    float interval, int side, float acceleration, float height, bool grounded,
    float tightness, int& trace_budget, double deadline)
{
    float position[3] = {origin[0], origin[1], origin[2] + .03125f};
    float vx = velocity[0], vy = velocity[1], vz = grounded ? Boost_Combat_Policy::Motion_Jump_Speed : velocity[2];
    const int ticks = std::clamp(static_cast<int>(std::ceil(.18f / interval)), 1, 36);
    const int group = (ticks + 5) / 6;
    float elapsed = 0.f;
    for (int first = 0; first < ticks; first += group)
    {
        if (trace_budget <= 0 || V7_Now_Ms() >= deadline) return {elapsed, false};
        const int steps = (std::min)(group, ticks - first);
        float path[7][3]{};
        for (int axis = 0; axis < 3; ++axis) path[0][axis] = position[axis];
        for (int step = 1; step <= steps; ++step)
        {
            const float speed = std::hypot(vx, vy);
            const float cosine = std::clamp((std::max)(0.f, 30.f - acceleration) / (std::max)(speed, 1.f), 0.f, 1.f);
            const float angle = std::acos(cosine) + tightness * .0174532925f;
            const float wish = std::atan2(vy, vx) + side * angle;
            const float push = (std::min)(acceleration, (std::max)(0.f, 30.f - speed * std::cos(angle)));
            vx += std::cos(wish) * push; vy += std::sin(wish) * push;
            path[step][0] = path[step-1][0] + vx * interval;
            path[step][1] = path[step-1][1] + vy * interval;
            path[step][2] = path[step-1][2] + vz * interval - .5f * Boost_Combat_Policy::Motion_Gravity * interval * interval;
            vz -= Boost_Combat_Policy::Motion_Gravity * interval;
        }
        // Enclose the tick polyline instead of trusting the chord through a bend.
        float horizontal_margin = 0.f, upper_margin = 0.f;
        for (int step = 1; step < steps; ++step)
            for (int axis = 0; axis < 3; ++axis)
            {
                const float error = path[step][axis] - (path[0][axis] + (path[steps][axis]-path[0][axis]) * step / steps);
                if (axis < 2) horizontal_margin = (std::max)(horizontal_margin, std::fabs(error));
                else upper_margin = (std::max)(upper_margin, error);
            }
        Autowall_Trace_Structure trace{};
        --trace_budget; ++Circle_Planner.Traces;
        Strafe_Trace_Hull(path[0], path[steps], player, height + upper_margin, &trace, horizontal_margin);
        if (trace.Start_Solid || trace.All_Solid) return {elapsed, true};
        if (trace.Fraction < 1.f)
        {
            if (trace.Normal[2] < .7f || vz > 0.f)
                return {elapsed + steps * interval * trace.Fraction, true, trace.Normal[0], trace.Normal[1]};
            for (int axis = 0; axis < 3; ++axis) position[axis] = trace.End[axis];
            position[2] += .03125f;
            vz = Boost_Combat_Policy::Motion_Jump_Speed;
        }
        else for (int axis = 0; axis < 3; ++axis) position[axis] = path[steps][axis];
        elapsed += steps * interval;
    }
    return {elapsed, true};
}

__int8 Circle_Strafe_Choose_Side(void* player, float* origin, float velocity_yaw,
    float speed, float interval, float now, int preferred_side = 0)
{
    if (!Prediction_Time_Finite(interval) || interval <= 0.f || interval > .1f
        || !Prediction_Time_Finite(speed) || !Prediction_Time_Finite(velocity_yaw)) return Circle_Strafe_Side;
    auto& planner = Circle_Planner;
    const auto at = reinterpret_cast<unsigned int>(player);
    const auto* velocity = reinterpret_cast<float*>(at + 224);
    const bool grounded = *reinterpret_cast<void**>(at + 456) != INVALID_HANDLE_VALUE;
    const float maximum = *reinterpret_cast<float*>(at + 0xDA0);
    const float wish_speed = Prediction_Time_Finite(maximum) && maximum > 0.f ? std::clamp(maximum, 1.f, 400.f) : 250.f;
    const float acceleration = Strafe_Get_Air_Accelerate() * wish_speed * interval * Strafe_Surface_Friction(player);
    const float height = (*reinterpret_cast<int*>(at + 0x2B4) & 2) ? 54.f : 72.f;
    const bool pressed = !Circle_Strafe_Was_Down;
    if (pressed)
    {
        if (preferred_side) Circle_Strafe_Side = preferred_side > 0 ? 1 : -1;
        Circle_Strafe_Flip_Time = now; planner.Checked = -100.f; planner.Tightness = 0.f; planner.Escape = false;
        Statistics_Log("CIRCLE START -> key %d | speed %.0f | airaccelerate %.1f | surface friction %.2f | tick %.4f | side %d",
            Interface_Circle_Strafe_Key.Integer, speed, Strafe_Get_Air_Accelerate(), Strafe_Surface_Friction(player), interval, Circle_Strafe_Side);
    }
    float moved = 0.f;
    for (int axis = 0; axis < 3; ++axis) moved += (origin[axis]-planner.Origin[axis])*(origin[axis]-planner.Origin[axis]);
    const int command_delta = V7_Command.Input - planner.Command;
    const bool cached = !pressed && now >= planner.Checked && now - planner.Checked < .04f && moved < 576.f
        && std::fabs(std::remainder(velocity_yaw - planner.Heading, 360.f)) < 6.f
        && std::fabs(speed - planner.Speed) < 40.f && std::fabs(velocity[2]-planner.Vertical) < 40.f
        && planner.Grounded == grounded && planner.Height == height && planner.Interval == interval
        && std::fabs(acceleration-planner.Acceleration) < .01f && command_delta > 0 && command_delta <= 4;
    if (cached) ++planner.Cached;
    else if (speed >= 30.f)
    {
        const double start = V7_Now_Ms(), deadline = start + .35;
        ++planner.Plans;
        int budget = 24;
        auto forecast = [&](int side, float tightness)
        { return Circle_Strafe_Forecast_Path(player, origin, velocity, interval, side, acceleration, height, grounded, tightness, budget, deadline); };
        auto best = forecast(Circle_Strafe_Side, 0.f);
        if (best.Complete) planner.Tightness = 0.f;
        const float horizon = std::clamp(static_cast<float>(std::ceil(.18f / interval)), 1.f, 36.f) * interval;
        // Tighten the existing turn before changing its direction. Only complete
        // forecasts can justify changing a control; a budget stop is not clearance.
        if (best.Complete && best.Clear < horizon - interval * .5f)
        {
            for (float tightness : {5.f, 10.f})
            {
                auto candidate = forecast(Circle_Strafe_Side, tightness);
                if (!candidate.Complete) { ++planner.Limited; break; }
                if (candidate.Clear > best.Clear + interval)
                { best = candidate; planner.Tightness = tightness; }
                if (best.Clear >= horizon - interval * .5f) break;
            }
        }
        if (best.Complete && (pressed || best.Clear < horizon - interval * .5f))
        {
            auto other = forecast(-Circle_Strafe_Side, 0.f);
            if (other.Complete && other.Clear > best.Clear + (std::max)(2.f * interval, .03f)
                && (pressed || now - Circle_Strafe_Flip_Time >= .3f))
            { Circle_Strafe_Side = -Circle_Strafe_Side; Circle_Strafe_Flip_Time = now; planner.Tightness = 0.f; best = other; ++planner.Switches; }
        }
        if (best.Complete)
        {
            // If the wall is already inside the next two ticks, an ordinary
            // tangential turn cannot clear it. Accelerate away from its plane
            // briefly instead of oscillating into it on repeated C commands.
            planner.Escape = best.Clear < 2.f * interval
                && best.Normal_X * best.Normal_X + best.Normal_Y * best.Normal_Y > .1f
                && velocity[0] * best.Normal_X + velocity[1] * best.Normal_Y < -1.f;
            if (planner.Escape) planner.Escape_Yaw = std::atan2(best.Normal_Y, best.Normal_X) * 57.2957795f;
        }
        if (!best.Complete) ++planner.Limited;
        planner.Checked = now; planner.Heading = velocity_yaw; planner.Speed = speed; planner.Vertical = velocity[2];
        planner.Grounded = grounded; planner.Height = height; planner.Acceleration = acceleration; planner.Interval = interval;
        for (int axis = 0; axis < 3; ++axis) planner.Origin[axis] = origin[axis];
        planner.Report(now, start);
    }
    planner.Command = V7_Command.Input;
    Circle_Strafe_Wish_Angle = Strafe_Optimal_Angle(speed, interval, wish_speed, Strafe_Surface_Friction(player)) + planner.Tightness;
    Circle_Strafe_Was_Down = 1;
    return Circle_Strafe_Side;
}
