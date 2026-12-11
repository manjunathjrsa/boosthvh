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

// Circle strafe uses adaptive velocity-relative steering while its bind is held.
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

#include "Adaptive_Circle.hpp"
#include "Bhop_Turn.hpp"
#include "Circle_Steering.hpp"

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
    // Bhop_Turn.hpp: the side of the evasion in progress (0 none) and what the last report period did
    int Evade_Side = 0;
    unsigned int Tight = 0, Evasions = 0, Blocked = 0, Unjudged = 0, Queries = 0;

    void Reset() { Active = false; Evade_Side = 0; }

    void Apply(const float* velocity, float view_yaw, float input_forward, float input_side,
        float interval, float wish_speed, float friction, float now,
        float& move_yaw, float& forward, float& side_move,
        bool defensive_modulation = false, int mod_phase = 1,
        void* player = nullptr, const float* origin = nullptr)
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
            const int wanted_side = error > 0.f ? 1 : -1;
            Side = std::fabs(error) <= band ? -Side : static_cast<float>(wanted_side);

            // Tight turns for large errors and wall evasion (Bhop_Turn.hpp). Inside the free band, with a clear forecast,
            // this is the plain strafe below, unchanged.
            Adaptive_Circle_Input circle;
            for (int axis = 0; axis < 3; ++axis) circle.Velocity[axis] = velocity[axis];
            if (origin != nullptr) for (int axis = 0; axis < 3; ++axis) circle.Origin[axis] = origin[axis];
            circle.View_Yaw = target; circle.Interval = interval; circle.Wish_Speed = wish_speed;
            circle.Air_Accelerate = Strafe_Get_Air_Accelerate(); circle.Friction = friction;
            if (player != nullptr)
            {
                circle.Height = (*reinterpret_cast<const int*>(reinterpret_cast<unsigned int>(player) + 0x2B4) & 2) ? 54.f : 72.f;
                circle.Grounded = *reinterpret_cast<void**>(reinterpret_cast<unsigned int>(player) + 456) != INVALID_HANDLE_VALUE;
            }
            const bool circle_valid = Adaptive_Circle_Valid(circle);
            Bhop_Turn_Decision turn;
            turn.Side = wanted_side;
            turn.Strength = Bhop_Turn_Strength(error);
            if (circle_valid && player != nullptr && origin != nullptr)
            {
                const double started = V7_Now_Ms();
                auto trace = [&](const float* from, const float* to, float height, float padding, Adaptive_Circle_Trace& hit)
                {
                    if (V7_Now_Ms() - started >= .45) return false;
                    float begin[3], end[3];
                    for (int axis = 0; axis < 3; ++axis) { begin[axis] = from[axis]; end[axis] = to[axis]; }
                    Autowall_Trace_Structure native{};
                    Strafe_Trace_Hull(begin, end, player, height, &native, padding);
                    hit.Fraction = native.Fraction; hit.Normal_Z = native.Normal[2];
                    hit.Solid = native.Start_Solid || native.All_Solid;
                    return true;
                };
                turn = Bhop_Turn_Choose(circle, target, error, Evade_Side, trace);
                Queries += turn.Traces; Blocked += turn.Blocked; Unjudged += turn.Limited;
            }
            Evade_Side = turn.Evading ? turn.Side : 0;
            if (circle_valid && (turn.Evading || turn.Strength > 1.f))
            {
                const Adaptive_Circle_Control control = Adaptive_Circle_Wish(circle, velocity, turn.Side, turn.Strength);
                Side = static_cast<float>(turn.Side);
                Yaw = control.Yaw;
                Forward = 0.f;
                Side_Move = control.Side_Move;
                wish_angle = std::fabs(std::remainder(Yaw - heading, 360.f)) + 0.f;
                ++Tight; Evasions += turn.Evading;
            }
            else
            {
                float modulated_angle = wish_angle;
                if (defensive_modulation && speed >= 700.f && std::fabs(error) <= 15.f && wish_angle < 89.5f)
                {
                    const float max_delta = std::clamp(std::atan2(18.f, speed) * 57.2957795f, 0.3f, 2.0f);
                    const float delta = (mod_phase < 0 ? -1.f : 1.f) * max_delta;
                    // Never push wish angle past 90 deg, which opposes velocity and drains speed on boost servers.
                    modulated_angle = std::clamp(wish_angle + delta, 1.f, 90.f);
                }
                Yaw = std::remainder(heading + Side * (modulated_angle - 90.f), 360.f);
                Forward = 0.f;
                Side_Move = -450.f * Side;
            }
        }
        Command = V7_Command.Input;
        Active = true;
        ++Commands;
        Peak_Speed = (std::max)(Peak_Speed, speed);
        if (now < Reported || now - Reported >= 10.f)
        {
            Statistics_Log("BHOP STRAFE -> velocity-relative steering | commands %u | speed %.0f, peak %.0f | wish angle %.2f | effective wish speed %.1f | friction %.3f | WASD intent | no camera-angle edits | tight turns %u, evasions %u, blocked %u, unjudged %u, queries %u",
                Commands, speed, Peak_Speed, wish_angle, wish_speed, friction, Tight, Evasions, Blocked, Unjudged, Queries);
            Commands = 0; Peak_Speed = speed; Reported = now;
            Tight = Evasions = Blocked = Unjudged = Queries = 0;
        }
        move_yaw = Yaw; forward = Forward; side_move = Side_Move;
    }
};
Bhop_Strafe_State Bhop_Strafe;
void Bhop_Strafe_Reset() { Bhop_Strafe.Reset(); }

// r12.9.19 ground pre-speed (Adaptive_Circle_Prespeed_Continue): run straight before the circle strafe's jump
struct Circle_Prespeed_Runtime
{
    bool Active = false, Gain_Measured = false, Ran_This_Command = false;
    int Command = 0, Ground_Commands = 0;
    float Ground_Time = 0.f, Last_Gain = 0.f, Start_Speed = 0.f, Yaw = 0.f, Forward = 0.f;
};
Circle_Prespeed_Runtime Circle_Prespeed;
// r12.9.30: the ground run is for the first jump out of a standstill only. Once the circle has been airborne, every landing
// is a bhop landing: the ground command costs one tick of friction and measures a negative gain (Release log 10 Dec 21:47-21:51:
// 15 of 15 landings under 237 u/s ran one ground command, 120 -> 116, 197 -> 184, 174 -> 163 u/s, and reset the steering).
bool Circle_Prespeed_Flown;

void Circle_Prespeed_Reset() { Circle_Prespeed = {}; Circle_Prespeed_Flown = false; }

// True: this command runs on the ground (the caller clears the jump); the move is set here
bool Circle_Prespeed_Step(void* player, const float* origin, const float* velocity, float interval,
    float& move_yaw, float& forward, float& side_move)
{
    auto& state = Circle_Prespeed;
    if (state.Active && state.Command == V7_Command.Input)
    {
        move_yaw = state.Yaw; forward = state.Forward; side_move = 0.f;
        return true;
    }
    state.Ran_This_Command = false;
    const bool grounded = *reinterpret_cast<void**>(reinterpret_cast<unsigned int>(player) + 456) != INVALID_HANDLE_VALUE;
    Circle_Prespeed_Flown = Adaptive_Circle_Prespeed_Flown(Circle_Prespeed_Flown, grounded);
    if (Circle_Prespeed_Flown) { state = {}; return false; }
    const float speed = std::hypot(velocity[0], velocity[1]);
    if (state.Active && static_cast<unsigned int>(V7_Command.Input) - static_cast<unsigned int>(state.Command) != 1u)
        state = {};
    const float maximum = *reinterpret_cast<const float*>(reinterpret_cast<unsigned int>(player) + 0xDA0);
    const float run_speed = Prediction_Time_Finite(maximum) && maximum > 0.f ? std::clamp(maximum, 1.f, 450.f) : 250.f;
    const float yaw = speed >= 1.f ? std::atan2(velocity[1], velocity[0]) * 57.29578f : move_yaw;
    bool clear = false;
    if (grounded && Prediction_Time_Finite(yaw) && Prediction_Time_Finite(interval) && interval > 0.f)
    {
        const float distance = (std::max)(speed * .25f, 32.f);
        float begin[3] = { origin[0], origin[1], origin[2] + 18.f };
        float end[3] = { begin[0] + std::cos(yaw / 57.29578f) * distance, begin[1] + std::sin(yaw / 57.29578f) * distance, begin[2] };
        const float height = (*reinterpret_cast<const int*>(reinterpret_cast<unsigned int>(player) + 0x2B4) & 2) ? 54.f : 72.f;
        Autowall_Trace_Structure ahead{};
        Strafe_Trace_Hull(begin, end, player, height - 18.f, &ahead);
        clear = !ahead.Start_Solid && !ahead.All_Solid && ahead.Fraction >= 1.f;
    }
    if (!Adaptive_Circle_Prespeed_Continue(grounded, speed, run_speed, state.Gain_Measured, state.Last_Gain,
        state.Ground_Time, clear))
    {
        if (state.Active)
            Statistics_Log("CIRCLE PRESPEED -> ran %d ground commands (%.0f ms) from %.0f u/s, jumped at %.0f u/s | last ground gain %.0f (one air command adds %.0f) | %s",
                state.Ground_Commands, state.Ground_Time * 1000.f, state.Start_Speed, speed, state.Last_Gain,
                Adaptive_Circle_Prespeed_Air_Gain, !grounded ? "left the ground" : !clear ? "path ahead blocked"
                : speed >= .95f * run_speed ? "near run speed" : state.Ground_Time >= Adaptive_Circle_Prespeed_Maximum_Time
                ? "time limit" : "ground gain below one air command");
        state = {};
        return false;
    }
    if (!state.Active) { state = {}; state.Active = true; state.Start_Speed = speed; }
    // The circle strafe starts fresh (CIRCLE START) when it takes over after the run
    Circle_Strafe_Was_Down = 0;
    state.Command = V7_Command.Input; state.Ran_This_Command = true;
    ++state.Ground_Commands; state.Ground_Time += interval;
    move_yaw = state.Yaw = yaw; forward = state.Forward = run_speed; side_move = 0.f;
    return true;
}

// After the game's prediction ran this command: what running added to speed squared
void Circle_Prespeed_Note(const float* before, const float* after)
{
    auto& state = Circle_Prespeed;
    if (!state.Ran_This_Command) return;
    state.Ran_This_Command = false;
    const float gain = (after[0] * after[0] + after[1] * after[1]) - (before[0] * before[0] + before[1] * before[1]);
    if (!Prediction_Time_Finite(gain)) return;
    state.Last_Gain = gain; state.Gain_Measured = true;
}

// r12.9.32 map field: the current map's collision, decoded from its own .bsp on a background thread when the level
// changes (Map_Field.hpp), for the circle strafe's 1.5 s forecast. IVEngineClient::GetLevelName is index 52 of the
// engine client object and GetGameDirectory index 37 (read from v34 engine.dll: 52 returns "" until connected, then the
// client's "maps/<name>.bsp"; 37 returns the game directory buffer).
struct Map_Field_Loader_State
{
    Map_Field* Current = nullptr;           // the game thread's field
    Map_Field* volatile Pending = nullptr;  // handed over by the build thread
    volatile LONG Building = 0;
    char Level[128]{}, Requested[128]{}, Build_Level[128]{}, Path[2][MAX_PATH]{};
    double Build_Ms = 0.;
    int Brushes = 0, Triangles = 0, Spawns_On_Floor = 0, Spawns = 0;
    bool Failed = false, Disabled = false;
    unsigned int Inside = 0, Outside = 0; // field check against the real player position
};
Map_Field_Loader_State Map_Field_Loader;

const char* Engine_Level_Name()
{
    void* Engine = (void*)540435380;
    using Get_Level_Name_Type = const char*(__thiscall*)(void* Engine);
    const char* Name = (*reinterpret_cast<Get_Level_Name_Type**>(Engine))[52](Engine);
    return Name != nullptr ? Name : "";
}

const char* Engine_Game_Directory()
{
    void* Engine = (void*)540435380;
    using Get_Game_Directory_Type = const char*(__thiscall*)(void* Engine);
    const char* Directory = (*reinterpret_cast<Get_Game_Directory_Type**>(Engine))[37](Engine);
    return Directory != nullptr ? Directory : "";
}

DWORD __stdcall Map_Field_Build_Thread(void*)
{
    auto& loader = Map_Field_Loader;
    const double start = V7_Now_Ms();
    Map_Field* built = nullptr;
    for (int attempt = 0; attempt < 2 && built == nullptr; ++attempt)
    {
        HANDLE file = CreateFileA(loader.Path[attempt], GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) continue;
        auto read = [&](uint32_t offset, uint32_t size, void* out)
        {
            LARGE_INTEGER position; position.QuadPart = offset;
            if (!SetFilePointerEx(file, position, nullptr, FILE_BEGIN)) return false;
            DWORD done = 0;
            return ReadFile(file, out, size, &done, nullptr) != 0 && done == size;
        };
        Map_Field_Geometry geometry;
        const bool parsed = Map_Field_Parse(read, geometry);
        CloseHandle(file);
        if (!parsed) continue;
        Map_Field* field = new Map_Field;
        if (!Map_Field_Build(geometry, *field)) { delete field; continue; }
        // The decoder's own check: every spawn should stand over a decoded floor (spawns sit up to ~75 units above it)
        int on_floor = 0;
        for (size_t spawn = 0; spawn + 2 < geometry.Spawns.size(); spawn += 3)
        {
            const float* point = &geometry.Spawns[spawn];
            float top, normal, headroom;
            on_floor += field->Hit(point[0], point[1], point[2] + 1.f) == nullptr
                && field->Floor(point[0], point[1], point[2] + 1.f, top, normal, headroom) && point[2] - top < 128.f;
        }
        loader.Brushes = static_cast<int>(geometry.Brushes.size()); loader.Triangles = static_cast<int>(geometry.Triangles.size());
        loader.Spawns = static_cast<int>(geometry.Spawns.size() / 3); loader.Spawns_On_Floor = on_floor;
        built = field;
    }
    loader.Build_Ms = V7_Now_Ms() - start;
    loader.Failed = built == nullptr;
    InterlockedExchangePointer(reinterpret_cast<void* volatile*>(&loader.Pending), built);
    InterlockedExchange(&loader.Building, 0);
    return 0;
}

// The field for the level being played, or nullptr (not loaded yet, unreadable, or disabled). Game thread only.
const Map_Field* Map_Field_Current()
{
    auto& loader = Map_Field_Loader;
    const char* level = Engine_Level_Name();
    if (loader.Building == 0 && loader.Requested[0] != 0 && std::strcmp(loader.Level, loader.Requested) != 0)
    {
        // A build finished: take its field (or its failure)
        Map_Field* built = reinterpret_cast<Map_Field*>(InterlockedExchangePointer(reinterpret_cast<void* volatile*>(&loader.Pending), nullptr));
        delete loader.Current; loader.Current = built;
        std::strncpy(loader.Level, loader.Requested, sizeof(loader.Level) - 1);
        loader.Disabled = false; loader.Inside = loader.Outside = 0;
        if (built != nullptr)
            Statistics_Log("MAP FIELD -> %s | %d brushes %d displacement triangles | grid %dx%d cell %.0f, %u spans, %.1f MB | spawns on floor %d/%d | built in %.0f ms",
                loader.Level, loader.Brushes, loader.Triangles, built->Columns, built->Rows, built->Cell,
                static_cast<unsigned>(built->Spans.size()), (built->First.size() * 4. + built->Spans.size() * sizeof(Map_Field_Span)) / 1048576.,
                loader.Spawns_On_Floor, loader.Spawns, loader.Build_Ms);
        else Statistics_Log("MAP FIELD -> %s | could not decode (%s) | circle strafe uses hull traces only", loader.Level, loader.Path[0]);
    }
    if (level[0] == 0 || std::strlen(level) >= sizeof(loader.Requested)) return nullptr;
    if (std::strcmp(level, loader.Requested) != 0 && loader.Building == 0)
    {
        std::strncpy(loader.Requested, level, sizeof(loader.Requested) - 1);
        loader.Requested[sizeof(loader.Requested) - 1] = 0;
        const char* directory = Engine_Game_Directory();
        snprintf(loader.Path[0], MAX_PATH, "%s\\%s", directory, level);
        snprintf(loader.Path[1], MAX_PATH, "%s\\download\\%s", directory, level);
        InterlockedExchange(&loader.Building, 1);
        HANDLE thread = CreateThread(nullptr, 0, Map_Field_Build_Thread, nullptr, 0, nullptr);
        if (thread != nullptr) { SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(thread); }
        else InterlockedExchange(&loader.Building, 0);
    }
    if (loader.Current == nullptr || loader.Disabled || std::strcmp(level, loader.Level) != 0) return nullptr;
    return loader.Current;
}

// The field must agree with where the game says I am: an origin the field calls solid (beyond the grid's edge blur) in
// a fifth of circle commands means a different or misread map, and the field is dropped for this level.
void Map_Field_Check(const Map_Field* field, const float* origin)
{
    auto& loader = Map_Field_Loader;
    if (field == nullptr || loader.Disabled) return;
    if (field->Hit(origin[0], origin[1], origin[2] + 1.f) != nullptr) ++loader.Inside; else ++loader.Outside;
    if (loader.Inside >= 40 && loader.Inside * 4 > loader.Outside)
    {
        loader.Disabled = true;
        Statistics_Log("MAP FIELD -> %s disagrees with my position (%u of %u commands inside its solid) | dropped for this map",
            loader.Level, loader.Inside, loader.Inside + loader.Outside);
    }
}

// r12.9.32 in-air duck lift, measured: a duck pressed in the air moves the origin up so the head stays put (Source's
// FinishDuck). Measured from the game's own prediction of each command; 9 units (half the hull difference) until seen.
float Circle_Duck_Lift = 0.f;
unsigned int Circle_Duck_Lift_Samples = 0;
bool Circle_Strafe_Duck = false;

float Circle_Duck_Lift_Planned() { return Circle_Duck_Lift_Samples != 0 ? Circle_Duck_Lift : 9.f; }

void Circle_Duck_Note(int flags_before, bool air_before, float z_before, float vz_before,
    int flags_after, bool air_after, float z_after, float vz_after, float interval)
{
    if ((flags_before & 2) != 0 || (flags_after & 2) == 0 || !air_before || !air_after) return;
    if (!Prediction_Time_Finite(z_before) || !Prediction_Time_Finite(z_after) || !Prediction_Time_Finite(vz_before)
        || !Prediction_Time_Finite(vz_after) || !(interval > 0.f)) return;
    const float lift = (z_after - z_before) - .5f * (vz_before + vz_after) * interval;
    if (lift < -1.f || lift > 20.f) return;
    Circle_Duck_Lift = Circle_Duck_Lift_Samples == 0 ? lift : Circle_Duck_Lift * .7f + lift * .3f;
    Circle_Duck_Lift = std::clamp(Circle_Duck_Lift, 0.f, 18.f);
    if (Circle_Duck_Lift_Samples++ == 0)
        Statistics_Log("CIRCLE DUCK LIFT -> an in-air duck raised my origin %.1f units", lift);
}

struct Circle_Strafe_Adaptive_Runtime
{
    Circle_Steering_State Steering;
    Adaptive_Circle_Control Control;
    int Command = 0;
    float Last_Time = -100.f, Reported = 0.f;
    unsigned int Commands = 0, Traces = 0, Limited = 0, Reversals = 0, Tight = 0;
    unsigned int Blocked = 0, Braking = 0, Wall_Escapes = 0, Launch_Escapes = 0, Zero_Clearance = 0;
    unsigned int Far_Picks = 0, Ducks = 0, Field_Commands = 0;
    double Total_Ms = 0., Maximum_Ms = 0., Strength_Sum = 0.;
    unsigned int Modulation_Step = 0;
};
Circle_Strafe_Adaptive_Runtime Circle_Adaptive;

void Circle_Strafe_Apply(void* player, const float* origin, const float* velocity,
    float interval, float now, float& move_yaw, float& forward, float& side_move)
{
    auto& state = Circle_Adaptive;
    if (Circle_Strafe_Was_Down && state.Command == V7_Command.Input)
    {
        move_yaw = state.Control.Yaw; forward = state.Control.Forward; side_move = state.Control.Side_Move;
        return;
    }
    Adaptive_Circle_Input input;
    for (int axis = 0; axis < 3; ++axis) { input.Origin[axis] = origin[axis]; input.Velocity[axis] = velocity[axis]; }
    input.View_Yaw = move_yaw; input.Interval = interval;
    const float maximum = *reinterpret_cast<const float*>(reinterpret_cast<unsigned int>(player) + 0xDA0);
    input.Wish_Speed = Prediction_Time_Finite(maximum) && maximum > 0.f ? std::clamp(maximum, 1.f, 450.f) : 250.f;
    input.Air_Accelerate = Strafe_Get_Air_Accelerate(); input.Friction = Strafe_Surface_Friction(player);
    input.Height = (*reinterpret_cast<const int*>(reinterpret_cast<unsigned int>(player) + 0x2B4) & 2) ? 54.f : 72.f;
    input.Grounded = *reinterpret_cast<void**>(reinterpret_cast<unsigned int>(player) + 456) != INVALID_HANDLE_VALUE;
    if (!Adaptive_Circle_Valid(input) || !Prediction_Time_Finite(now))
    {
        // Cannot plan: keep the strafe going on the plain perpendicular push rather than let go of the move keys
        Circle_Strafe_Was_Down = 0; Circle_Strafe_Duck = false;
        const float speed = std::hypot(velocity[0], velocity[1]);
        if (Prediction_Time_Finite(speed) && speed >= 30.f)
        { move_yaw = std::atan2(velocity[1], velocity[0]) * 57.2957795f; forward = 0.f; side_move = -450.f; }
        return;
    }
    const bool pressed = !Circle_Strafe_Was_Down
        || static_cast<unsigned int>(V7_Command.Input) - static_cast<unsigned int>(state.Command) != 1u
        || now < state.Last_Time || now - state.Last_Time > .25f;
    if (pressed)
    {
        state.Steering.Reset();
        state.Modulation_Step = 0;
        Statistics_Log("CIRCLE START -> adaptive velocity-relative steering | key %d | speed %.0f | airaccelerate %.1f | friction %.3f",
            Interface_Circle_Strafe_Key.Integer, std::hypot(velocity[0], velocity[1]), input.Air_Accelerate, input.Friction);
    }
    const double start = V7_Now_Ms();
    const int previous_side = state.Steering.Side;
    // r12.9.34 (Circle_Strafe_Group_Flip): a new packet group (nothing choked yet), fast in the air, redraws the preferred
    // turn side. An enemy sees me once per packet; a steady circle is a path his extrapolation follows exactly (tiktok's
    // misses on me were 2-9 units, his spread), random S-turns are not. Strength 1 gains speed turning either way and the
    // hull and map checks still refuse a side that is blocked.
    if (Interface_Circle_Strafe_Group_Flip.Integer != 0 && !input.Grounded && !state.Steering.Recovering
        && !state.Steering.Duck_Held && *reinterpret_cast<const int*>(540627872) == 0
        && std::hypot(velocity[0], velocity[1]) >= 400.f)
    {
        static unsigned int flip_seed = 0x9E3779B9u;
        flip_seed ^= static_cast<unsigned int>(V7_Command.Input) * 2654435761u;
        flip_seed = flip_seed * 1664525u + 1013904223u;
        if ((flip_seed >> 16) & 1u) state.Steering.Side = -state.Steering.Side;
    }
    auto trace = [&](const float* from, const float* to, float height, float padding, Adaptive_Circle_Trace& hit)
    {
        if (V7_Now_Ms() - start >= 1.0) return false; // up to 192 hull sweeps, about 2 us each
        float begin[3], end[3];
        for (int axis = 0; axis < 3; ++axis) { begin[axis] = from[axis]; end[axis] = to[axis]; }
        Autowall_Trace_Structure native{};
        // Actual player-solid hull, including player clips, rather than a
        // contents-solid-only ray or a flat, padded circular approximation.
        Strafe_Trace_Hull(begin, end, player, height, &native, padding);
        hit.Fraction = native.Fraction; hit.Normal_Z = native.Normal[2];
        hit.Normal_X = native.Normal[0]; hit.Normal_Y = native.Normal[1];
        hit.Solid = native.Start_Solid || native.All_Solid;
        return true;
    };
    const Map_Field* field = Map_Field_Current();
    Map_Field_Check(field, origin);
    field = Map_Field_Loader.Disabled ? nullptr : field;
    const auto steering = state.Steering.Choose(input, trace, now,
        Interface_Circle_Strafe_Variation.Integer != 0, state.Modulation_Step++, field, Circle_Duck_Lift_Planned());
    Circle_Strafe_Duck = steering.Duck;
    state.Far_Picks += steering.Far; state.Ducks += steering.Duck; state.Field_Commands += field != nullptr;
    const auto& plan = steering.Path;
    state.Control = steering.Control;
    state.Command = V7_Command.Input; state.Last_Time = now; Circle_Strafe_Was_Down = 1;
    move_yaw = state.Control.Yaw; forward = state.Control.Forward; side_move = state.Control.Side_Move;
    ++state.Commands; state.Traces += plan.Traces; state.Limited += plan.Limited;
    state.Reversals += previous_side != plan.Side;
    state.Tight += plan.Strength > 1.f; state.Blocked += plan.Blocked; state.Strength_Sum += plan.Strength;
    state.Braking += steering.Braking;
    state.Wall_Escapes += steering.Escaping;
    state.Launch_Escapes += !steering.Braking && !steering.Escaping && plan.Launch_Offset != 0.f;
    state.Zero_Clearance += plan.Blocked && plan.Clear_Time <= .001f;
    const double elapsed = V7_Now_Ms() - start;
    state.Total_Ms += elapsed; state.Maximum_Ms = (std::max)(state.Maximum_Ms, elapsed);
    if (pressed || now < state.Reported || now - state.Reported >= 10.f)
    {
        Statistics_Log("CIRCLE ADAPTIVE -> side %d strength %.2f | speed %.0f | verified clearance %.0f ms complete %d blocked %d | commands %u hull attempts %u budget stops %u reversals %u tight turns %u avg strength %.2f | selected blocked %u braking %u wall escapes %u launch escapes %u zero clearance %u | last failure %d launch offset %.0f | command avg/max %.3f/%.3f ms | map field %s: %u commands, far picks %u, far clear %.2f s | ducked %u (lift %.1f)",
            plan.Side, plan.Strength, std::hypot(velocity[0], velocity[1]), plan.Clear_Time * 1000.f,
            plan.Complete, plan.Blocked, state.Commands, state.Traces, state.Limited, state.Reversals, state.Tight, state.Strength_Sum / state.Commands,
            state.Blocked, state.Braking, state.Wall_Escapes, state.Launch_Escapes, state.Zero_Clearance, plan.Failure, plan.Launch_Offset,
            state.Total_Ms / state.Commands, state.Maximum_Ms,
            Map_Field_Loader.Current == nullptr ? "none" : Map_Field_Loader.Disabled ? "dropped" : Map_Field_Loader.Level,
            state.Field_Commands, state.Far_Picks, steering.Far_Clear, state.Ducks, Circle_Duck_Lift_Planned());
        state.Reported = now; state.Commands = state.Traces = state.Limited = state.Reversals = state.Tight = 0;
        state.Blocked = state.Braking = state.Wall_Escapes = state.Launch_Escapes = state.Zero_Clearance = 0;
        state.Far_Picks = state.Ducks = state.Field_Commands = 0;
        state.Total_Ms = state.Maximum_Ms = state.Strength_Sum = 0.;
    }
}
