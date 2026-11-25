// Strafing helpers and Circle_Strafe. Auto_Bhop (and its map grid and path checks) was removed in the fortieth round;
// the strafe math, the player-solid trace (Extrapolate's Simulate_Motion uses it) and the manual strafer in
// Copy_Command.hpp stay.
//
// Optimal strafe angle (CGameMovement::AirAccelerate): in the air the "add speed" test caps the wish speed at 30, but
// the acceleration itself uses the full wish speed (the weapon's max speed, 260 at most with the scout):
//   a = sv_airaccelerate * max speed * tick interval, and speed is only added while (velocity . wish direction) < 30.
// With the wish direction at angle T from the velocity, the speed squared grows by a^2 + 2 * a * v * cos(T) per tick,
// as long as v * cos(T) <= 30 - a. So the best angle is cos(T) = (30 - a) / v when a < 30, and exactly sideways
// (90 degrees) when a >= 30 (sv_airaccelerate 12 or more).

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

	if (Value > 0.f)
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

float Strafe_Optimal_Angle(float Speed, float Interval, float Wish_Speed = 260.f)
{
	float Acceleration = Strafe_Get_Air_Accelerate() * Wish_Speed * Interval;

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
	return Speed * Speed * Interval / Strafe_Turn_Acceleration(Interval);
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

	return (GetAsyncKeyState(Key) & 0x8000) != 0;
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

void Strafe_Trace_Hull(float* Start, float* End, void* Player, float Height, Autowall_Trace_Structure* Trace)
{
    Strafe_Hull_Ray Ray = {};
    for (int Axis = 0; Axis < 3; ++Axis)
    {
        Ray.Start[Axis] = Start[Axis];
        Ray.Delta[Axis] = End[Axis] - Start[Axis];
        Ray.Is_Swept |= Ray.Delta[Axis] != 0.f;
    }
    Ray.Extents[0] = Ray.Extents[1] = 16.f;
    Ray.Extents[2] = Height * .5f;
    Ray.Start[2] += Ray.Extents[2];
    Ray.Start_Offset[2] = -Ray.Extents[2];
    Autowall_Filter_Structure Filter = { (void*)607282692, Player, 0 };
    using Trace_Type = void(__thiscall*)(void*, void*, int, void*, void*);
    Trace_Type(537565888)((void*)540446304, &Ray, 33636363, &Filter, Trace);
}

// Forecast the curved path for a quarter second with bounded work per command.
// Floor contact ends the airborne segment and the held jump begins another arc.
float Circle_Strafe_Clear_Time(void* Player, const float* Origin, float Velocity_Yaw,
    float Speed, float Interval, int Side, float Acceleration, float Height)
{
    float Position[3] = { Origin[0], Origin[1], Origin[2] };
    float Vertical = *(float*)((unsigned int)Player + 232);
    const bool Grounded = *(void**)((unsigned int)Player + 456) != INVALID_HANDLE_VALUE;
    if (Grounded) Vertical = Boost_Combat_Policy::Motion_Jump_Speed;
    float Heading = Velocity_Yaw * 3.1415927f / 180.f;
    const int Steps = std::clamp((int)std::ceil(.25f / Interval), 1, 16);
    const float Step = .25f / Steps;
    float Time = 0.f;
    for (int Index = 0; Index < Steps; ++Index)
    {
        // The optimal strafe adds a perpendicular push. Integrate its turn and
        // speed growth over this forecast segment.
        const float Cosine = std::clamp(max(0.f, 30.f - Acceleration) / max(Speed, 1.f), 0.f, 1.f);
        const float Push = min(Acceleration, max(0.f, 30.f - Speed * Cosine));
        const float Forward_Push = Push * Cosine;
        const float Side_Push = Push * std::sqrt(max(0.f, 1.f - Cosine * Cosine));
        float Turn = std::atan2(Side_Push, max(Speed + Forward_Push, 1.f)) * Step / Interval;
        float New_Speed = std::sqrt(Speed * Speed + (2.f * Speed * Forward_Push + Push * Push) * Step / Interval);
        float Mid_Heading = Heading + Side * Turn * .5f;
        float End[3] = {
            Position[0] + std::cos(Mid_Heading) * (Speed + New_Speed) * .5f * Step,
            Position[1] + std::sin(Mid_Heading) * (Speed + New_Speed) * .5f * Step,
            Position[2] + Vertical * Step - .5f * Boost_Combat_Policy::Motion_Gravity * Step * Step
        };
        Autowall_Trace_Structure Trace = {};
        Strafe_Trace_Hull(Position, End, Player, Height, &Trace);
        if (Trace.Start_Solid || Trace.All_Solid) return Time;
        if (Trace.Fraction < 1.f)
        {
            if (Trace.Normal[2] < .7f || Vertical > 0.f) return Time + Step * Trace.Fraction;
            for (int Axis = 0; Axis < 3; ++Axis) Position[Axis] = Trace.End[Axis];
            Position[2] += .03125f;
            Vertical = Boost_Combat_Policy::Motion_Jump_Speed;
        }
        else
        {
            for (int Axis = 0; Axis < 3; ++Axis) Position[Axis] = End[Axis];
            Vertical -= Boost_Combat_Policy::Motion_Gravity * Step;
        }
        Heading += Side * Turn;
        Speed = New_Speed;
        Time += Step;
    }
    return Time;
}

__int8 Circle_Strafe_Choose_Side(void* Player, float* Origin, float Velocity_Yaw,
    float Speed, float Interval, float Real_Time)
{
    if (!Combat_Angle_Finite(Interval) || Interval <= 0.f || Interval > .1f ||
        !Combat_Angle_Finite(Speed) || !Combat_Angle_Finite(Velocity_Yaw)) return Circle_Strafe_Side;

    const float Maximum_Speed = *(float*)((unsigned int)Player + 0xDA0);
    const float Wish_Speed = Combat_Angle_Finite(Maximum_Speed) && Maximum_Speed > 0.f
        ? std::clamp(Maximum_Speed, 1.f, 450.f) : 250.f;
    const float Acceleration = Strafe_Get_Air_Accelerate() * Wish_Speed * Interval;
    const float Height = (*(__int32*)((unsigned int)Player + 0x2B4) & 2) != 0 ? 54.f : 72.f;
    static float Last_Check = -1.f;
    static float Last_Origin[3];
    static float Last_Heading;
    static float Last_Speed;
    static float Last_Height;
    float Distance_Squared = 0.f;
    for (int Axis = 0; Axis < 3; ++Axis)
        Distance_Squared += (Origin[Axis] - Last_Origin[Axis]) * (Origin[Axis] - Last_Origin[Axis]);
    if (Circle_Strafe_Was_Down && Real_Time >= Last_Check && Real_Time - Last_Check < .03f
        && Distance_Squared < 1024.f && std::fabs(std::remainder(Velocity_Yaw - Last_Heading, 360.f)) < 5.f
        && std::fabs(Speed - Last_Speed) < 40.f && Height == Last_Height)
        return Circle_Strafe_Side;
    Last_Check = Real_Time;
    Last_Heading = Velocity_Yaw;
    Last_Speed = Speed;
    Last_Height = Height;
    for (int Axis = 0; Axis < 3; ++Axis) Last_Origin[Axis] = Origin[Axis];
    float Left = Circle_Strafe_Clear_Time(Player, Origin, Velocity_Yaw, Speed, Interval, 1, Acceleration, Height);
    float Right = Circle_Strafe_Clear_Time(Player, Origin, Velocity_Yaw, Speed, Interval, -1, Acceleration, Height);

    if (!Circle_Strafe_Was_Down || Real_Time < Circle_Strafe_Flip_Time)
    {
        Circle_Strafe_Side = Left >= Right ? 1 : -1;
        Circle_Strafe_Flip_Time = Real_Time;
    }
    else
    {
        float Same = Circle_Strafe_Side > 0 ? Left : Right;
        float Other = Circle_Strafe_Side > 0 ? Right : Left;
        // Keep the direction in open space. Switch only for an imminent obstruction
        // and meaningful additional clearance, with a short hold against oscillation.
        if (Same < .2f && Other > Same + max(Interval * 2.f, .03f)
            && Real_Time - Circle_Strafe_Flip_Time >= .15f)
        {
            Circle_Strafe_Side = -Circle_Strafe_Side;
            Circle_Strafe_Flip_Time = Real_Time;
        }
    }
    return Circle_Strafe_Side;
}
