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
// its value was invalid). Large boost-server values are read and capped only for arithmetic. The status/raw bits
// distinguish a name/parent failure from a bad value. Forty-first round: the 16:08 log said "sv_airaccelerate 10" on the boost server, where a
// strafer was measured turning faster than 10 allows, so the lead now tells the two apart (Copy_Command.hpp).

__int8 Strafe_Air_Accelerate_Read;
float Strafe_Air_Accelerate_Raw;
unsigned int Strafe_Air_Accelerate_Raw_Bits;
const char* Strafe_Air_Accelerate_Status = "not read";

float Strafe_Read_Air_Accelerate()
{
	unsigned __int32 Variable = 608080704;

	Strafe_Air_Accelerate_Read = 0;
	Strafe_Air_Accelerate_Raw = 0.f;
	Strafe_Air_Accelerate_Raw_Bits = 0;
	Strafe_Air_Accelerate_Status = "name mismatch";

	if (*(unsigned __int32*)(Variable + 12) != 0x2431DC54)
	{
		return 10.f;
	}

	void* Parent = *(void**)(Variable + 24);

	Strafe_Air_Accelerate_Status = "unreadable parent";
	MEMORY_BASIC_INFORMATION Info{};
	if (Parent == nullptr || !VirtualQuery(Parent, &Info, sizeof(Info)) || Info.State != MEM_COMMIT
		|| (Info.Protect & (PAGE_GUARD | PAGE_NOACCESS))
		|| (std::uintptr_t)Parent + 44 < (std::uintptr_t)Parent
		|| (std::uintptr_t)Parent + 44 > (std::uintptr_t)Info.BaseAddress + Info.RegionSize)
		return 10.f;
	Variable = (unsigned __int32)Parent;

	float Value = *(float*)(Variable + 40);
	memcpy(&Strafe_Air_Accelerate_Raw_Bits, &Value, sizeof(Value));
	Strafe_Air_Accelerate_Status = "invalid value";

	if (Prediction_Time_Finite(Value) && Value >= 0.f)
	{
		// Boost servers may use values above 100000. They are valid reads;
		// cap the arithmetic input, rather than misreporting a read failure.
		Strafe_Air_Accelerate_Read = 1;
		Strafe_Air_Accelerate_Raw = Value;
		Strafe_Air_Accelerate_Status = "replicated value";
		return min(Value, 1000.f);
	}

	return 10.f;
}

float Strafe_Get_Air_Accelerate()
{
	// Movement and combat use one replicated snapshot per rendered frame.
	// Avoid repeating VirtualQuery for the same ConVar parent in one frame.
	static Global_Variables_Structure* Last_Clock;
	static int Last_Frame = -1;
	static float Value = 10.f;
	auto* Clock = *(Global_Variables_Structure**)607726732;
	if (!Clock) return Strafe_Read_Air_Accelerate();
	if (Clock != Last_Clock || Clock->Frame_Count != Last_Frame)
	{
		Last_Clock = Clock;
		Last_Frame = Clock->Frame_Count;
		Value = Strafe_Read_Air_Accelerate();
	}
	return Value;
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

// Circle strafe uses an accumulated movement yaw (Insomnia's circle branch).
__int8 Circle_Strafe_Was_Down;

// IVEngineClient012::Con_IsVisible and IEngineVGui001::IsGameUIVisible,
// checked against the installed build's vtables before calling either method.
bool V7_Gameplay_Key_Input_Allowed()
{
    if (V7_Menu_Open || V7_Profile_Editing || V7_Bind_Capture) return false;
    auto* player = *reinterpret_cast<void**>(607867332);
    if (!player) return false;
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

bool Circle_Strafe_Input_Allowed()
{
    auto* player = *reinterpret_cast<void**>(607867332);
    return player && !*reinterpret_cast<unsigned char*>(reinterpret_cast<unsigned int>(player) + 135)
        && V7_Gameplay_Key_Input_Allowed();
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

void Strafe_Trace_Hull(float* Start, float* End, void* Player, float Height, Autowall_Trace_Structure* Trace, float Padding = 0.f, int Mask = 33636363)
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
    Trace_Type(537565888)((void*)540446304, &Ray, Mask, &Filter, Trace);
}

float Strafe_Surface_Friction(void* player)
{
    const float value = *reinterpret_cast<float*>(reinterpret_cast<unsigned int>(player) + 3936);
    return Prediction_Time_Finite(value) && value >= 0.f && value <= 2.f ? value : 1.f;
}

// Ordinary Space bhop: choose a turn side towards the player's intended
// heading, then construct the wish direction from velocity on every command.
// Camera movement must never switch to an arbitrary braking wish direction.
struct Bhop_Strafe_State
{
    bool Active = false;
    int Command = 0;
    float Yaw = 0.f, Forward = 0.f, Side_Move = 0.f, Side = 1.f;
    float Reported = 0.f, Peak_Speed = 0.f;
    unsigned int Commands = 0;

    void Reset() { Active = false; }

    void Apply(const float* velocity, float view_yaw, float input_forward, float input_side,
        float interval, float wish_speed, float friction, float now,
        float& move_yaw, float& forward, float& side_move)
    {
        if (Active && Command == V7_Command.Input)
        { move_yaw = Yaw; forward = Forward; side_move = Side_Move; return; }
        const float speed = std::hypot(velocity[0], velocity[1]);
        if (!Combat_Angle_Finite(speed) || !Combat_Angle_Finite(view_yaw)
            || !Combat_Angle_Finite(input_forward) || !Combat_Angle_Finite(input_side))
        { Reset(); return; }
        if (!Active || V7_Command.Input != Command + 1) Side = 1.f;
        float target = view_yaw;
        if (std::hypot(input_forward, input_side) > 1.f)
            target += std::atan2(-input_side, input_forward) * 57.2957795f;
        float wish_angle = 0.f;
        if (speed < 30.f)
        {
            // At launch the velocity heading is undefined or too slow to
            // justify a perpendicular push. Accelerate towards input first.
            Yaw = std::remainder(target, 360.f);
            Forward = 450.f;
            Side_Move = 0.f;
        }
        else
        {
            const float heading = std::atan2(velocity[1], velocity[0]) * 57.2957795f;
            const float error = std::remainder(target - heading, 360.f);
            wish_angle = Strafe_Optimal_Angle(speed, interval, wish_speed, friction);
            // Deterministic balanced pushes near the desired heading prevent
            // float noise from selecting a new arbitrary side. Outside this
            // small band always turn towards input at the gain-optimal angle.
            const float band = std::atan2(30.f, speed) * 5.72957795f;
            Side = std::fabs(error) <= band ? -Side : (error > 0.f ? 1.f : -1.f);
            Yaw = std::remainder(heading + Side * (wish_angle - 90.f), 360.f);
            Forward = 0.f;
            Side_Move = -450.f * Side;
        }
        Command = V7_Command.Input;
        Active = true;
        ++Commands;
        Peak_Speed = (std::max)(Peak_Speed, speed);
        if (now < Reported || now - Reported >= 10.f)
        {
            Statistics_Log("BHOP STRAFE -> velocity-relative steering | commands %u | speed %.0f, peak %.0f | wish angle %.2f | effective wish speed %.1f | friction %.3f | WASD intent | no camera-angle edits",
                Commands, speed, Peak_Speed, wish_angle, wish_speed, friction);
            Commands = 0; Peak_Speed = speed; Reported = now;
        }
        move_yaw = Yaw; forward = Forward; side_move = Side_Move;
    }
};
Bhop_Strafe_State Bhop_Strafe;
void Bhop_Strafe_Reset() { Bhop_Strafe.Reset(); }

// Algorithm reference: deathcore2013/insomnia-css-v34, Stuff.cpp,
// commit 22513b9f74b53582c0a18da7cfadbe801b82eb8e, BigPolishAutostrafer.
// Preserve its accumulated yaw, atan(30 / speed) step, squared remaining-time
// correction and -450 sidemove. Bounds below replace its open-ended trace loop.
struct Circle_Strafe_Source_State
{
    float Yaw = 0.f, Step = 0.f, Correction = 0.f;
    float Checked = -100.f, Last_Valid = -100.f, Reported = 0.f;
    float Origin[3]{}, Heading = 0.f, Speed = 0.f, Height = 0.f, Interval = 0.f;
    int Command = 0;
    unsigned int Commands = 0, Plans = 0, Traces = 0, Cached = 0, Limited = 0;
    double Total_Ms = 0., Maximum_Ms = 0.;
    void Report(float now, double elapsed)
    {
        Total_Ms += elapsed; Maximum_Ms = (std::max)(Maximum_Ms, elapsed);
        if (now < Reported || now - Reported >= 10.f)
        {
            Statistics_Log("CIRCLE SOURCE -> accumulated yaw %.2f | base step %.3f | obstacle correction %.3f | commands %u plans %u hull traces %u cached %u budget stops %u | command avg/max %.3f/%.3f ms",
                Yaw, Step, Correction, Commands, Plans, Traces, Cached, Limited,
                Commands ? Total_Ms / Commands : 0., Maximum_Ms);
            Reported = now; Commands = Plans = Traces = Cached = Limited = 0;
            Total_Ms = Maximum_Ms = 0.;
        }
    }
};
Circle_Strafe_Source_State Circle_Source;

struct Circle_Strafe_Clearance { float Remaining = 0.f; bool Complete = false; };
Circle_Strafe_Clearance Circle_Strafe_Source_Clearance(void* player, const float* origin, float heading,
    float speed, float step, float interval, float height, double deadline)
{
    constexpr float horizon = 1.5f;
    const int ticks = std::clamp(static_cast<int>(std::ceil(horizon / interval)), 1, 2048);
    const int chunk = (ticks + 11) / 12;
    const float turn = step * .0174532925f, half_sine = std::sin(turn * .5f);
    const float distance = speed * interval;
    const float radius = half_sine > .000001f ? distance / (2.f * half_sine) : 0.f;
    const float initial[3] = {origin[0], origin[1], origin[2] + .03125f};
    int traces = 0;
    auto point = [&](int tick, float* out)
    {
        // Sum the discrete circular steps in constant work. This has the same
        // endpoints as tick-by-tick integration of a fixed-speed yaw increment.
        const float length = half_sine > .000001f ? distance * std::sin(tick * turn * .5f) / half_sine : distance * tick;
        const float middle = heading + (tick + 1) * turn * .5f;
        out[0] = initial[0] + std::cos(middle) * length;
        out[1] = initial[1] + std::sin(middle) * length;
        out[2] = initial[2];
    };
    auto sweep = [&](int first, int end, Autowall_Trace_Structure& trace)
    {
        if (traces >= 16 || V7_Now_Ms() >= deadline) return false;
        float from[3], to[3]; point(first, from); point(end, to);
        const float angle = (end - first) * turn;
        const float margin = angle >= 3.1415927f ? 2.f * radius : radius * (1.f - std::cos(angle * .5f));
        ++traces; ++Circle_Source.Traces;
        Strafe_Trace_Hull(from, to, player, height, &trace, margin, 1); // CONTENTS_SOLID, as in the reference.
        return true;
    };
    auto blocked = [](const Autowall_Trace_Structure& trace)
    { return trace.Start_Solid || trace.All_Solid || trace.Fraction < 1.f; };
    for (int first = 0; first < ticks; first += chunk)
    {
        const int end = (std::min)(ticks, first + chunk);
        Autowall_Trace_Structure trace{};
        if (!sweep(first, end, trace)) return {};
        if (!blocked(trace)) continue;
        int low = first, high = end;
        // Refine the first blocked interval using the four remaining trace slots.
        // If the time budget ends, the lower bound gives a conservative correction.
        while (high - low > 1 && traces < 16)
        {
            const int middle = low + (high - low) / 2;
            Autowall_Trace_Structure left{};
            if (!sweep(low, middle, left)) break;
            if (blocked(left)) high = middle;
            else low = middle;
        }
        if (high - low > 1) ++Circle_Source.Limited;
        return {(std::max)(0.f, horizon - low * interval), true};
    }
    return {0.f, true};
}

float Circle_Strafe_Movement_Yaw(void* player, const float* origin, const float* velocity,
    float view_yaw, float interval, float now)
{
    const float speed = std::hypot(velocity[0], velocity[1]);
    if (!Prediction_Time_Finite(speed) || !Prediction_Time_Finite(view_yaw)
        || !Prediction_Time_Finite(interval) || interval < .001f || interval > .1f)
    { Circle_Strafe_Was_Down = 0; return Prediction_Time_Finite(view_yaw) ? view_yaw : 0.f; }
    auto& state = Circle_Source;
    if (Circle_Strafe_Was_Down && state.Command == V7_Command.Input) return state.Yaw;
    const double start = V7_Now_Ms();
    const int gap = V7_Command.Input - state.Command;
    const bool pressed = !Circle_Strafe_Was_Down || gap < 0 || gap > 64 || now < state.Checked;
    if (pressed)
    {
        state.Yaw = std::remainder(view_yaw, 360.f);
        state.Correction = 0.f; state.Checked = state.Last_Valid = -100.f;
        Statistics_Log("CIRCLE START -> Insomnia accumulated-yaw steering | key %d | movement yaw %.1f | speed %.0f | fixed sidemove -450",
            Interface_Circle_Strafe_Key.Integer, state.Yaw, speed);
    }
    state.Step = std::atan2(30.f, speed) * 57.2957795f;
    const float heading = std::atan2(velocity[1], velocity[0]);
    const float height = (*reinterpret_cast<const int*>(reinterpret_cast<unsigned int>(player) + 0x2B4) & 2) ? 54.f : 72.f;
    if (now < state.Last_Valid || now - state.Last_Valid > .1f) state.Correction = 0.f;
    float moved = 0.f;
    for (int axis = 0; axis < 3; ++axis) moved += (origin[axis]-state.Origin[axis])*(origin[axis]-state.Origin[axis]);
    const bool cached = !pressed && now >= state.Checked && now - state.Checked < .04f
        && moved < 576.f && std::fabs(std::remainder(heading-state.Heading, 6.2831853f)) < .105f
        && std::fabs(speed-state.Speed) < 40.f && state.Height == height && state.Interval == interval;
    if (cached) ++state.Cached;
    else
    {
        ++state.Plans;
        const auto clearance = Circle_Strafe_Source_Clearance(player, origin, heading, speed, state.Step, interval, height, start + .35);
        if (clearance.Complete)
        { state.Correction = clearance.Remaining * clearance.Remaining; state.Last_Valid = now; }
        else
        {
            ++state.Limited;
            if (now < state.Last_Valid || now - state.Last_Valid > .1f) state.Correction = 0.f;
        }
        state.Checked = now; state.Heading = heading; state.Speed = speed; state.Height = height; state.Interval = interval;
        for (int axis = 0; axis < 3; ++axis) state.Origin[axis] = origin[axis];
    }
    // The movement yaw persists independently of both the camera and velocity.
    state.Yaw = std::remainder(state.Yaw + state.Step + state.Correction, 360.f);
    state.Command = V7_Command.Input; Circle_Strafe_Was_Down = 1; ++state.Commands;
    state.Report(now, V7_Now_Ms() - start);
    return state.Yaw;
}
