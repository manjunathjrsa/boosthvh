#include "Defense_History.hpp"
#include "Anti_Aim_Classic.hpp"
#include "Classic_Pitch_Defense.hpp"
#include "Classic_Global_Defense.hpp"
#include "Hybrid_Defense.hpp"

__int32 Anti_Bruteforce_Angles_Count;

float* Anti_Bruteforce_Angles;

__int32 Anti_Bruteforce_Index;

// Anti_Aim_Learn (below)

void Anti_Aim_Note_State();

void Anti_Aim_Forget_States();

// Hidden anti-aim choices must not share a predictable random stream with observable choices such as packet-group
// length. Use Windows' system generator first; it is designed for unpredictable output and does not expose a small
// recoverable state. The independent xorshift states below are compatibility fallbacks only.

bool Anti_Aim_System_Random_U32(unsigned __int32* Value)
{
	using System_Random_Type = BOOLEAN(WINAPI*)(void*, unsigned long);

	static System_Random_Type System_Random = []() -> System_Random_Type
	{
		HMODULE Library = GetModuleHandleA("advapi32.dll");

		if (Library == nullptr)
		{
			Library = LoadLibraryA("advapi32.dll");
		}

		return Library == nullptr ? nullptr : (System_Random_Type)GetProcAddress(Library, "SystemFunction036");
	}();

	return System_Random != nullptr && System_Random(Value, sizeof(*Value)) != 0;
}

unsigned __int32 Anti_Aim_Random_U32()
{
	unsigned __int32 Value;

	if (Anti_Aim_System_Random_U32(&Value))
	{
		return Value;
	}

	static unsigned __int64 State;

	if (State == 0)
	{
		LARGE_INTEGER Counter;

		QueryPerformanceCounter(&Counter);

		State = (unsigned __int64)Counter.QuadPart ^ ((unsigned __int64)GetTickCount() << 32) ^ (unsigned __int32)&State;

		if (State == 0)
		{
			State = 0x9e3779b97f4a7c15ull;
		}
	}

	State ^= State >> 12;

	State ^= State << 25;

	State ^= State >> 27;

	return (unsigned __int32)((State * 2685821657736338717ull) >> 32);
}

// Packet-group length jitter (Copy_Command.hpp, Choke_Jitter). Its output is observable (every enemy sees my packet
// intervals), so it has its own stream: not the CRT rand() (an LCG whose state follows from a few outputs, so a
// fakelag predictor could reconstruct the next lengths), and not the hidden stream above (the two must not correlate).
// Same xorshift64*, seeded separately with a different constant mixed in.

unsigned __int32 Choke_Random_U32()
{
	unsigned __int32 Value;

	if (Anti_Aim_System_Random_U32(&Value))
	{
		return Value;
	}

	static unsigned __int64 State;

	if (State == 0)
	{
		LARGE_INTEGER Counter;

		QueryPerformanceCounter(&Counter);

		State = ((unsigned __int64)Counter.QuadPart * 0xd1b54a32d192ed03ull) ^ ((unsigned __int64)GetCurrentThreadId() << 32) ^ (unsigned __int32)&State;

		if (State == 0)
		{
			State = 0xbf58476d1ce4e5b9ull;
		}
	}

	State ^= State >> 12;

	State ^= State << 25;

	State ^= State >> 27;

	return (unsigned __int32)((State * 2685821657736338717ull) >> 32);
}

// At most 32 angles: with Fake_Pitch that is 64 states, the most the learner holds (Anti_Aim_Maximum_States). Fixed storage,
// so a long list can't fail an allocation or leave the pointer null, and a reader never sees a block being resized.

constexpr __int32 Anti_Bruteforce_Maximum_Angles = 32;

float Anti_Bruteforce_Angle_Storage[Anti_Bruteforce_Maximum_Angles] = { 90.f };

void Anti_Bruteforce_Set_Angles(Interface_Structure* Interface)
{
	float Parsed[Anti_Bruteforce_Maximum_Angles];

	__int32 Parsed_Count = 1;

	Parsed[0] = (float)atof(Interface->String);

	const char* String = __builtin_strchr(Interface->String, ',');

	while (String != nullptr && Parsed_Count < Anti_Bruteforce_Maximum_Angles)
	{
		String += 1;

		Parsed[Parsed_Count] = (float)atof(String);

		Parsed_Count += 1;

		String = __builtin_strchr(String, ',');
	}

	__builtin_memcpy(Anti_Bruteforce_Angle_Storage, Parsed, Parsed_Count * sizeof(float));

	Anti_Bruteforce_Angles = Anti_Bruteforce_Angle_Storage;

	Anti_Bruteforce_Angles_Count = Parsed_Count;

	Anti_Bruteforce_Index = 0;

	Anti_Aim_Forget_States();
}

// Fake_Pitch: a second hidden state next to the desync angle, the real pitch.
// The user command carries the pitch in 16 bits (steps of 0.0055 degrees), and the server's rule is "over 180: subtract
// 360", then clamp to [-90, 90]. Exactly 180 is not over 180, so it becomes +90: looking down. One step more (180.0055)
// becomes -179.99, so -90: looking up. Other clients receive the pitch in 11 bits (steps of 0.176 degrees), where both
// values are the same number (about 180.09, see Update_Animation.hpp). So an enemy can't tell whether the head is
// tilted down or up, and a cheat that always corrects this value to "down" aims at a head that isn't there.
// Only used with Angle_X 180. It changes together with the desync angle (below).

__int8 Anti_Bruteforce_Pitch_Up;

constexpr float Anti_Bruteforce_Pitch_Up_Offset = 0.008f;

__int8 Anti_Bruteforce_Real_Pitch_Up()
{
	return Interface_Fake_Pitch.Integer == 1 && Anti_Bruteforce_Pitch_Up == 1;
}

// Mode 1: step to the next angle (used when an enemy hits me); with Fake_Pitch the pitch changes every full round

void Anti_Bruteforce_Switch()
{
	if (Anti_Bruteforce_Angles == nullptr || Anti_Bruteforce_Angles_Count <= 0)
	{
		return;
	}

	Anti_Bruteforce_Index = (Anti_Bruteforce_Index + 1) % Anti_Bruteforce_Angles_Count;

	if (Anti_Bruteforce_Index == 0)
	{
		Anti_Bruteforce_Pitch_Up ^= 1;
	}

	wprintf(L"[ + ] Anti_Bruteforce -> %f\n", Anti_Bruteforce_Angles[Anti_Bruteforce_Index]);

	Anti_Aim_Note_State();
}

// Modes 2 and 3: jump to a random state. A state is an angle, or with Fake_Pitch an angle and a pitch (down / up).
// The current state can be drawn again: "always a different one" told the enemy something (with two angles, that
// after every shot of his I'm on the other side), a draw from all states tells him nothing.

// Anti_Aim_Learn: the friends' resolvers learn which of my states hits, so this learns back. Per enemy (and for all of
// them, index 0), each state counts the shots he fired at me and his head hits. The next state is the one with the
// lowest sampled head-hit rate (Thompson sampling: a guess drawn around each state's rate, wider the less is known), so
// a clearly worse state is left and an unknown one still gets tried. One draw in four is plain random, so the choice
// never settles into something his resolver can learn. Counts are halved past 60 shots (300 for everyone): his
// resolver adapts as well.
// Whose numbers: the enemy the anti-aim faces (Anti_Aim_Primary, set by Anti_Aim_Compute_Base).
// The hit is booked on the state I had on the server when he fired, not the one when the event arrived: that is about
// one round trip plus half my choke earlier (Statistics_Anti_Aim_Lag), 0.2-0.4 s at my ping, about one whole state.

constexpr __int32 Anti_Aim_Maximum_States = 64;

float Anti_Aim_State_Shots[65][Anti_Aim_Maximum_States];

float Anti_Aim_State_Heads[65][Anti_Aim_Maximum_States];

__int32 Anti_Aim_Primary;

void Anti_Aim_Forget_Enemy(int Number)
{
    Defense_Reset_Enemy_Row(Anti_Aim_State_Shots, Number);
    Defense_Reset_Enemy_Row(Anti_Aim_State_Heads, Number);
}

struct Anti_Aim_State_Change_Structure
{
	float Time;

	__int32 State;
};

Anti_Aim_State_Change_Structure Anti_Aim_State_History[64];

__int32 Anti_Aim_State_History_Number;

__int32 Anti_Aim_Pitches()
{
	return Interface_Fake_Pitch.Integer == 1 ? 2 : 1;
}

__int32 Anti_Aim_States()
{
	return min(Anti_Bruteforce_Angles_Count * Anti_Aim_Pitches(), Anti_Aim_Maximum_States);
}

__int32 Anti_Aim_Current_State()
{
	return Anti_Bruteforce_Index * Anti_Aim_Pitches() + (Anti_Aim_Pitches() == 2 ? Anti_Bruteforce_Pitch_Up : 0);
}

void Anti_Aim_Note_State()
{
	__int32 State = Anti_Aim_Current_State();

	if (Anti_Aim_State_History_Number != 0)
	{
		if (Anti_Aim_State_History[(Anti_Aim_State_History_Number - 1) % 64].State == State)
		{
			return;
		}
	}

	Anti_Aim_State_History[Anti_Aim_State_History_Number % 64] = { (*(Global_Variables_Structure**)607726732)->Real_Time, State };

	Anti_Aim_State_History_Number += 1;
}

__int32 Anti_Aim_State_At(float Time)
{
	__int32 Count = min(Anti_Aim_State_History_Number, 64);

	for (__int32 Back = 1; Back <= Count; Back += 1)
	{
		Anti_Aim_State_Change_Structure* Entry = &Anti_Aim_State_History[(Anti_Aim_State_History_Number - Back) % 64];

		if (Entry->Time <= Time)
		{
			return Entry->State;
		}
	}

	return Count == 0 ? Anti_Aim_Current_State() : Anti_Aim_State_History[(Anti_Aim_State_History_Number - Count) % 64].State;
}

// Which state he shot at is only known to within a window: Time (Statistics_Anti_Aim_Lag) is one measured round trip
// plus half my last choke before the event, but the group he saw can be up to half a choke either side of that, and
// with lag compensation intact he shot a record from his own latency plus interpolation earlier (up to about 0.15 s).
// Twenty-third round: the shot and the head hit are split over the states I had during [Time - 0.15, Time + 0.03],
// by how long each one lasted in it, instead of all going to the state at Time. States hold 0.45 s or more, so most
// bookings still go to one state; the ones near a change no longer go wholly to a state he may never have seen.

constexpr float Anti_Aim_Learn_Window_Back = 0.15f;

constexpr float Anti_Aim_Learn_Window_Ahead = 0.03f;

void Anti_Aim_State_Weights(float Start, float End, float* Weights)
{
	__builtin_memset(Weights, 0, sizeof(float) * Anti_Aim_Maximum_States);

	__int32 Count = min(Anti_Aim_State_History_Number, 64);

	float Total = 0.f;

	for (__int32 Index = 0; Index != Count; Index += 1)
	{
		Anti_Aim_State_Change_Structure* Entry = &Anti_Aim_State_History[(Anti_Aim_State_History_Number - Count + Index) % 64];

		// The oldest change known also covers the time before it, the newest one lasts until now

		float Entry_Start = Index == 0 ? -1e30f : Entry->Time;

		float Entry_End = Index == Count - 1 ? 1e30f : Anti_Aim_State_History[(Anti_Aim_State_History_Number - Count + Index + 1) % 64].Time;

		float Overlap = min(End, Entry_End) - max(Start, Entry_Start);

		if (Overlap > 0.f && Entry->State >= 0 && Entry->State < Anti_Aim_Maximum_States)
		{
			Weights[Entry->State] += Overlap;

			Total += Overlap;
		}
	}

	if (Total <= 0.f)
	{
		__int32 State = Anti_Aim_State_At(Start);

		if (State >= 0 && State < Anti_Aim_Maximum_States)
		{
			Weights[State] = 1.f;
		}

		return;
	}

	for (__int32 State = 0; State != Anti_Aim_Maximum_States; State += 1)
	{
		Weights[State] /= Total;
	}
}

void Anti_Aim_Learn(__int32 Enemy, float Time, float Shot, float Head)
{
	float Weights[Anti_Aim_Maximum_States];

	Anti_Aim_State_Weights(Time - Anti_Aim_Learn_Window_Back, Time + Anti_Aim_Learn_Window_Ahead, Weights);

	__int32 States = Anti_Aim_States();

	for (__int32 Pass = 0; Pass != 2; Pass += 1)
	{
		__int32 Number = Pass == 0 ? 0 : Enemy;

		if (Number < 0 || Number >= 65 || (Pass == 1 && Number == 0))
		{
			continue;
		}

		for (__int32 State = 0; State != States; State += 1)
		{
			Anti_Aim_State_Shots[Number][State] += Shot * Weights[State];

			Anti_Aim_State_Heads[Number][State] += Head * Weights[State];
		}

		float Total = 0.f;

		for (__int32 Index = 0; Index != Anti_Aim_Maximum_States; Index += 1)
		{
			Total += Anti_Aim_State_Shots[Number][Index];
		}

		if (Total > (Number == 0 ? 300.f : 60.f))
		{
			for (__int32 Index = 0; Index != Anti_Aim_Maximum_States; Index += 1)
			{
				Anti_Aim_State_Shots[Number][Index] *= 0.5f;

				Anti_Aim_State_Heads[Number][Index] *= 0.5f;
			}
		}
	}
}

// The states mean something else after Anti_Bruteforce_Angles changes: forget what was learned. For the default
// "90, -90" with Fake_Pitch, every state starts at the whole log's 8.7% head hits per enemy shot at me (150 of 1715),
// worth 30 shots each, so it doesn't start blind. Twenty-third round: until then the seeds were per state (6.0% to
// 9.7%), but those rows were booked on the side the log showed, and with the BOOST choke the side mostly never
// changed on the server (Desync_Choked_Offset), so the differences were not the states' own.
// State = angle index * 2 + pitch up.

void Anti_Aim_Forget_States()
{
	__builtin_memset(Anti_Aim_State_Shots, 0, sizeof(Anti_Aim_State_Shots));

	__builtin_memset(Anti_Aim_State_Heads, 0, sizeof(Anti_Aim_State_Heads));

	if (Anti_Bruteforce_Angles_Count == 2 && Anti_Bruteforce_Angles[0] == 90.f && Anti_Bruteforce_Angles[1] == -90.f)
	{
		float Seed[4] = { 0.087f, 0.087f, 0.087f, 0.087f };

		for (__int32 State = 0; State != 4; State += 1)
		{
			Anti_Aim_State_Shots[0][State] = 30.f;

			Anti_Aim_State_Heads[0][State] = Seed[State] * 30.f;
		}
	}
}

float Anti_Aim_Random_Normal()
{
	float First = (float)((Anti_Aim_Random_U32() + 1.0) / 4294967297.0);

	float Second = (float)(Anti_Aim_Random_U32() / 4294967296.0);

	return __builtin_sqrtf(-2.f * __builtin_logf(First)) * __builtin_cosf(6.2831853f * Second);
}

__int32 Anti_Aim_Pick_State(__int32 States)
{
	// Thompson sampling already explores uncertain states.  The explicit random
	// branch is there against lock-in, and since the twenty-third round also
	// against being learned: the friends' cheats learn my pattern over a round
	// (head hits per shot of an enemy: 6% over his first 40 shots at me in a
	// session, 10-16% after 120), and a state picked 90% of the time is a
	// pattern. One draw in three is plain random, so no state is ever picked
	// more than about 3 times in 4 however good its numbers look. The states
	// differ little anyway (whole log, 7.6-9.7% head hits per shot each).
	if (Interface_Anti_Aim_Learn.Integer == 0 || Anti_Aim_Random_U32() % 3 == 0)
	{
		return Anti_Aim_Random_U32() % States;
	}

	__int32 Enemy = Anti_Aim_Primary > 0 && Anti_Aim_Primary < 65 ? Anti_Aim_Primary : 0;

	__int32 Best = Anti_Aim_Random_U32() % States;

	float Best_Rate = 1e30f;

	for (__int32 State = 0; State != States; State += 1)
	{
		// Everyone's rate is the prior for this enemy (worth 6 shots); everyone's own prior is 8% over 8 shots

		float Global_Rate = (Anti_Aim_State_Heads[0][State] + 0.64f) / (Anti_Aim_State_Shots[0][State] + 8.f);

		float Heads = Global_Rate * 8.f;

		float Shots = 8.f;

		if (Enemy != 0)
		{
			Heads = Anti_Aim_State_Heads[Enemy][State] + Global_Rate * 6.f;

			Shots = Anti_Aim_State_Shots[Enemy][State] + 6.f;
		}
		else
		{
			Heads = Anti_Aim_State_Heads[0][State] + 0.64f;

			Shots = Anti_Aim_State_Shots[0][State] + 8.f;
		}

		float Mean = std::clamp(Heads / Shots, 0.001f, 0.999f);

		float Rate = Mean + __builtin_sqrtf(Mean * (1.f - Mean) / (Shots + 1.f)) * Anti_Aim_Random_Normal();

		if (Rate < Best_Rate)
		{
			Best_Rate = Rate;

			Best = State;
		}
	}

	return Best;
}

void Anti_Bruteforce_Randomize()
{
	__int32 Pitches = Anti_Aim_Pitches();

	__int32 States = Anti_Aim_States();

	if (States > 1)
	{
		__int32 Next = Anti_Aim_Pick_State(States);

		Anti_Bruteforce_Index = Next / Pitches;

		if (Pitches == 2)
		{
			Anti_Bruteforce_Pitch_Up = Next % 2;
		}
	}

	Anti_Aim_Note_State();
}

#include "Pose_Break.hpp"

#include "Fake_Duck.hpp"

// Desync 1: the yaw of the choked commands, as an offset from the sent yaw, that leaves the server's feet yaw
// "Desync" degrees away from the sent (networked) eye yaw.
//
// Server animation, base_playeranimstate.cpp (ComputePoseParam_BodyYaw / ConvergeAngles), runs once per user command:
//   - moving (speed > 0.5): goal feet yaw = eye yaw of that command (CS:S uses 9-way legs), choked commands included;
//   - the current feet yaw (what the model and its hitboxes use) follows the goal at mp_feetyawrate (720 deg/s, scaled
//     down linearly below 45 degrees), and snaps to exactly 90 degrees (m_flMaxBodyYawDegrees) when it is further away.
// So the choked commands drag the feet towards the choked yaw, and the sent command - processed last, right before the
// lag compensation record of that tick - pulls them back by one step. The choked yaw is therefore set one step beyond
// the wanted desync (or past 90 degrees, so that the step back snaps to exactly 90).
// Standing still the goal only moves in 90 degree jumps and snaps back to the eyes after mp_facefronttime (3 s);
// Micro_Move keeps the server in the moving branch so the same rule applies there.
//
// Changing sides (twenty-third round). ConvergeAngles turns the short way round: it normalizes goal - current to
// [-180, 180] first. Feet at -90 with a choked yaw of +150 are 240 degrees away, normalized -120, so they turn the
// long way (through the back), and every sent command snaps them back to -90 until they have passed 180, which takes
// 10 choked commands at 100 tick (tests/anti_aim_desync.cpp). The BOOST choke is 3-9 commands, so almost no state
// change of the side reached the server: the side the log showed was often not the side I had.
// Now the first three choked commands of each group lead the feet the short way, through the eyes, whatever side
// they were on (a jump in ConvergeAngles puts the feet 90 degrees short of the goal, on the side the goal is nearer):
//   +75: under 180 degrees from any feet down to -104 (so the jump goes the right way); feet end between -15 and 165;
//   +150: under 180 from all of those; feet end between 60 and about 157;
//   +200: feet end between 110 and about 164, past 90 on the wanted side (they may stay away from the eyes while
//         choked, only the sent command has to find them past 90);
//   then +150 as before (stays past 90). The sent command snaps them to exactly 90.
// tests/anti_aim_desync.cpp: from any starting feet yaw, 3 choked commands land exactly on the wanted side, 2 on the
// right side (52.8 or more); with the eyes turning up to 100 deg/s and jumping 90 or 180 between groups (freestanding,
// a new strongest enemy), 100,000 random groups of 3-9 choked land every one. Already on that side, 1 choked command
// still keeps 80.4.

float Desync_Choked_Offset(float Desync, float Interval, __int32 Choked_Index)
{
	float Step = 720.f * Interval;

	float Amount = std::clamp(__builtin_fabsf(Desync), 0.f, 90.f);

	float Offset;

    // Direct convergence at 45-82 degrees can spend an entire short group
    // crossing zero after a side change. Use the same first two guides as
    // the maximum-angle path, then establish at least Amount + Step on the
    // desired side before the send command pulls the feet back by Step.
    // This follows the existing convergence model; server behavior still
    // needs gameplay validation. Preserve small explicit magnitudes.
	if (Amount >= 45.f)
	{
		if (Choked_Index == 0)
		{
			Offset = 75.f;
		}
		else if (Choked_Index == 1)
		{
			Offset = 150.f;
		}
		else if (Choked_Index == 2)
		{
			Offset = Amount > 90.f - Step ? 200.f : 90.f + Amount + Step;
		}
		else
		{
			Offset = Amount > 90.f - Step ? 150.f : Amount + Step;
		}
	}
	else
	{
		Offset = Amount + Step;

		if (Offset < 45.f)
		{
			// Below 45 degrees the step is Step * distance / 45

			Offset = Amount / (1.f - Step / 45.f);
		}
	}

	return __builtin_copysignf(Offset, Desync);
}

// Anti_Aim_At_Threat: the last enemy who shot at me (set by Flush_Shots_At_Me), anti-aim faces away from him for a while

__int32 Anti_Aim_Threat;

float Anti_Aim_Threat_Time;

// Classic anti-aim side (r6, Anti_Aim_Classic.hpp Classic_Yaw): +1 the old source's offsets, -1 mirrored.
// Flush_Shots_At_Me (Event_Processor.hpp) changes it after a head or fatal hit: Anti_Aim_Classic_Flip 1 always
// flips, 2 (r7) asks the per-shooter learner. r7 starts on -1: the two players who beat the classic anti-aim in
// the logs hit the old offsets far more ([T-B] Gamer CSS v34 in r5: 10 head hits in 25 shots, all on +1; Kaise in
// r6: 10.6% of his shots in the head on +1, 3.2% on -1), and everyone else hit both sides the same (3.6%).

float Anti_Aim_Classic_Side = -1.f;

__int32 Anti_Aim_Classic_Flips;

// Head hits per shot on each side, per shooter (Anti_Aim_Classic.hpp)

Classic_Side_Learner Anti_Aim_Classic_Sides;

// r12.9.16: the side used against each shooter (Anti_Aim_Classic_Flip 2). Up to r12.9.15 the learner kept head rates per
// shooter but applied one shared side, so any shooter's head hit moved it for everyone: on 7 December (15:33) petryk's
// kills kept putting me back on the side NIGHT1717 had just killed me on (15:39:36 NIGHT -> -1, 15:40:06 petryk -> +1,
// 15:40:40 NIGHT -> -1), and 101 of NIGHT1717's 109 shots met +1. Now a head hit changes only the shooter's own side,
// and the side faced is the faced enemy's. 0: no head hit from him yet, the start side.

float Anti_Aim_Classic_Shooter_Side[65];

inline float Anti_Aim_Classic_Side_For(__int32 Shooter)
{
	if (Shooter <= 0 || Shooter >= 65)
	{
		return Anti_Aim_Classic_Side;
	}

	return Anti_Aim_Classic_Shooter_Side[Shooter] != 0.f ? Anti_Aim_Classic_Shooter_Side[Shooter] : -1.f;
}

// r12.9.16: the classic fakelag's extra commands past the 64-unit break, learned per shooter (Fakelag.hpp).
// Every extra command is more time the server keeps me on one spot: of 7,373 enemy shots at me in the air with lag
// compensation broken, groups sent on the first command past 64 units were hit on 15.3% and in the head on 3.1%,
// groups with extra commands 17.9-19.2% and 4.0%. But a fixed send on the first command past 64 units gives every
// group the same length at a given speed, and a cheat that learns that rhythm (tiktok, r8: 10 head hits in 19 shots)
// beats it. So each shooter starts at 0 extra; a head hit from him while my lag compensation was broken (he found
// my spot between packets) raises his level by one, up to Anti_Aim_Classic_Jitter, and each group facing him draws
// 0..level extra commands. 40 of his shots in a row without a head hit lower it by one again.

unsigned __int8 Anti_Aim_Classic_Shooter_Jitter[65];

unsigned __int16 Anti_Aim_Classic_Jitter_Quiet[65];

inline __int32 Anti_Aim_Classic_Jitter_For(__int32 Shooter)
{
	const __int32 Cap = std::clamp(Interface_Anti_Aim_Classic_Jitter.Integer, 0, 6);

	if (Shooter <= 0 || Shooter >= 65)
	{
		return 0;
	}

	return (std::min)((__int32)Anti_Aim_Classic_Shooter_Jitter[Shooter], Cap);
}

void Statistics_Log(const char* Format, ...);

inline void Anti_Aim_Classic_Jitter_Observe(__int32 Shooter, bool Head, bool Broken)
{
	if (Shooter <= 0 || Shooter >= 65)
	{
		return;
	}

	const __int32 Cap = std::clamp(Interface_Anti_Aim_Classic_Jitter.Integer, 0, 6);

	unsigned __int8& Level = Anti_Aim_Classic_Shooter_Jitter[Shooter];

	unsigned __int16& Quiet = Anti_Aim_Classic_Jitter_Quiet[Shooter];

	if (Head)
	{
		Quiet = 0;

		if (Broken && Level < Cap)
		{
			Level += 1;

			Statistics_Log("AA CLASSIC JITTER -> #%d head hit on me between my packets | his extra commands now 0-%d", Shooter, (__int32)Level);
		}

		return;
	}

	Quiet += 1;

	if (Quiet >= 40 && Level > 0)
	{
		Level -= 1;

		Quiet = 0;

		Statistics_Log("AA CLASSIC JITTER -> #%d 40 shots without a head hit | his extra commands now 0-%d", Shooter, (__int32)Level);
	}
}

inline void Anti_Aim_Classic_Reset_Shooter_Side(__int32 Shooter)
{
	if (Shooter > 0 && Shooter < 65)
	{
		Anti_Aim_Classic_Shooter_Side[Shooter] = 0.f;

		Anti_Aim_Classic_Shooter_Jitter[Shooter] = 0;

		Anti_Aim_Classic_Jitter_Quiet[Shooter] = 0;
	}
}
Classic_Global_Defense_Policy Anti_Aim_Global_Defense;
Hybrid_Defense_Policy Anti_Aim_Hybrid;
int Classic_Active_Enemies = 0;
float Classic_Hybrid_Weight = 0.f;
Classic_Global_Packet Classic_Input_Packet;
unsigned Classic_Planned_Packet = 0, Classic_Group_Phase = 0;
// r12.9.12: the shared global defense (r12.7.1-r12.9.11) is retired and the classic anti-aim is r11's again: one side
// per shooter, changed only after he hits my head and only if his record on the other side is no worse
// (Classic_Side_Learner), and fake-up pitch per shooter, switched to down after 2 head hits in his last 10 shots on it
// (Classic_Pitch_Learner). The global layer redrew side and pitch at random every packet group. Against the same
// opponent (darkniger) r10-r11 took a head hit on 29 of his 1,043 logged shots (2.8%) and r12.8-r12.9.10 on 52 of 628
// (8.3%); over all opponents the head share of hits went from 25.6% to 41.0% (docs/AA_R12_9_12.md). The settings
// (Classic_Global_*) still load from old profiles and do nothing; this returns false so every caller takes the r11 path.
bool Classic_Global_Defense_Enabled()
{
    return false;
}

// r11 (Classic_Pitch_Learner): up or down per shooter (Anti_Aim_Classic.hpp); the enemy the classic anti-aim faces
// (Copy_Command.hpp, 0 when it faces the view) and whether the last anti-aim command sent the down pitch

Classic_Pitch_Learner Anti_Aim_Classic_Pitches;
Classic_Pitch_Defense_Learner Anti_Aim_Classic_Pitch_Defense;

__int32 Classic_Pitch_Target;

bool Classic_Pitch_Down_Sent;

__int32 Classic_Pitch_Switches;

// r12: per-packet-group latched classic state (drawn once at Choked_Commands == 0 so choked & sent commands match)
float Classic_Group_Side = -1.f;
float Classic_Group_Sent_Offset = -135.f;
float Classic_Group_Yaw_Jitter = 0.f;
float Classic_Choked_Desync_Side = -1.f;
float Classic_Choked_Desync_Mag = 90.f;
bool Classic_Post_Shot_Flip = false;
bool Classic_Group_Pitch_Down = false;
float Classic_Group_Pitch_Value = -180.0055f;
bool Classic_Group_Pitch_Defended = false;
// r12.9.28: this group's pitch was drawn for a standing group (Classic_Standing_Pitch_Draw), not read from the learner
bool Classic_Group_Standing_Mix = false;
bool Classic_Group_Intact = false;
__int32 Classic_Group_Choked_Commands = 0;

inline float Anti_Aim_Classic_Effective_Side();

void Classic_Group_Begin(__int32 Target, float Speed, float Interval, __int32 Maximum_Choke, bool Force_New, int Movement, int Cover_Side = 0)
{
	const int Max_Cap = std::clamp(Maximum_Choke, 0, 21);
	const bool Intact = Interval <= 0.f || Interval > 0.1f || Speed * Interval * static_cast<float>(Max_Cap + 1) <= 64.f;
	Classic_Group_Intact = Intact;

	if (Force_New)
	{
		Classic_Group_Pitch_Defended = false;
		Classic_Group_Standing_Mix = false;
		Classic_Group_Choked_Commands = 0;
        if (Classic_Global_Defense_Enabled() && Interface_Classic_Global_Joint.Integer != 0
            && Interface_Anti_Aim_Classic_Flip.Integer != 0 && Interface_Classic_Fake_Up.Integer >= 1)
        {
            float shared[4],personal[4]{};
            Anti_Aim_Global_Defense.Joint_Probabilities(Movement,shared,Interface_Classic_Global_Pitch_Recovery.Integer!=0);
            const float now=(*(Global_Variables_Structure**)607726732)->Real_Time;
            Classic_Hybrid_Weight=Interface_AA_Adaptation_Mode.Integer!=0
                ? Anti_Aim_Hybrid.Probabilities(Target,Target>0 && Target<65 ? V7_Combat_Generation[Target]:0,
                    Movement,Classic_Active_Enemies,now,shared,personal):0.f;
            const auto choice=Hybrid_Defense_Policy::Draw(
                Interface_AA_Adaptation_Mode.Integer==2 && Classic_Hybrid_Weight>0.f ? personal:shared,Anti_Aim_Random_U32());
            Anti_Aim_Global_Defense.Consume_Recovery(Movement);
            Anti_Aim_Random_U32(); // Preserve the old side/pitch/phase RNG cadence.
            Classic_Group_Side = choice.Side;
            Classic_Group_Pitch_Down = choice.Down;
            Classic_Group_Pitch_Defended = true;
            Classic_Group_Phase = Anti_Aim_Random_U32() & 1u;
            Classic_Post_Shot_Flip = false;
            return;
        }

		// Keep Sent_Yaw steady on the learned slow side so random group flips never leak over m_angEyeAngles.y.
		Classic_Group_Side = Interface_Anti_Aim_Classic_Flip.Integer == 0 ? 1.f
            : Classic_Global_Defense_Enabled() ? Anti_Aim_Global_Defense.Choose_Side(Movement, Anti_Aim_Random_U32(), false)
            : Interface_Anti_Aim_Classic_Flip.Integer == 2 ? Anti_Aim_Classic_Side_For(Target)
            : Anti_Aim_Classic_Side;
        Classic_Group_Sent_Offset = Classic_Group_Side * Interface_Angle_Y.Floating_Point;

        if (Classic_Global_Defense_Enabled())
        {
            Classic_Group_Pitch_Defended = true;
            Classic_Group_Pitch_Down = Anti_Aim_Global_Defense.Down(Movement, Anti_Aim_Random_U32(),
                Interface_Classic_Global_Pitch_Recovery.Integer != 0);
            Anti_Aim_Global_Defense.Consume_Recovery(Movement);
            Classic_Group_Phase = Anti_Aim_Random_U32() & 1u;
            Classic_Post_Shot_Flip = false;
            return;
        }

		// Determine group pitch before sent-yaw & cover orientation so head-lean cover tucks correctly.
		if (Interface_Classic_Fake_Up.Integer == 2)
		{
			Classic_Group_Pitch_Down = true;
		}
		else if (Interface_Classic_Fake_Up.Integer == 1 && Interface_Classic_Pitch_Learner.Integer == 1)
		{
			if (Interface_Classic_Pitch_Mix.Integer == 1)
			{
				const bool Priority_Threat = Target > 0 && Target < 65 && Players_Data[Target].Priority >= 1;
				Classic_Group_Pitch_Down = Anti_Aim_Classic_Pitches.Pick_For_Group_Hardened(
					Target, true, Priority_Threat, Anti_Aim_Random_U32());
			}
			else if (Classic_Pitch_Draw_Applies(Movement, Intact) && Target > 0 && Target < 65)
			{
				// Standing (r12.9.28): a fixed pitch is a pitch he learns; draw it per group
				Classic_Group_Standing_Mix = true;
				Classic_Group_Pitch_Down = Classic_Standing_Pitch_Draw(Anti_Aim_Classic_Pitches.Seen_Head[Target],
					Anti_Aim_Classic_Pitches.Use_Down(Target), Anti_Aim_Random_U32());
			}
			else
			{
				Classic_Group_Pitch_Down = Anti_Aim_Classic_Pitches.Use_Down(Target);
			}
		}
		else
		{
			Classic_Group_Pitch_Down = false;
		}
		Classic_Group_Pitch_Value = Classic_Fake_Pitch_Value(Classic_Group_Pitch_Down, Anti_Aim_Random_U32(), Interface_Classic_Pitch_Mix.Integer == 1);

		const bool Adaptive_Yaw = Interface_Classic_Adaptive_Yaw.Integer == 1;
		const float Prev_Choked_Side = Classic_Choked_Desync_Side;
		const unsigned int Desync_Rng = Anti_Aim_Random_U32();
		if (Cover_Side != 0)
		{
			Classic_Choked_Desync_Side = Cover_Side > 0 ? 1.f : -1.f;
		}
		else if (Classic_Post_Shot_Flip)
		{
			// Guarantee side flip right after firing; avoid rigid A->B->A alternating on intact groups (vulnerable at 2-group ping).
			Classic_Choked_Desync_Side = Prev_Choked_Side != 0.f ? -Prev_Choked_Side : 1.f;
		}
		else if (Interface_Anti_Aim_Classic_Flip.Integer == 2)
		{
			Classic_Choked_Desync_Side = Anti_Aim_Classic_Sides.Choose_Group(Target, Classic_Group_Side, true, Desync_Rng);
		}
		else
		{
			Classic_Choked_Desync_Side = (Desync_Rng & 1u) ? 1.f : -1.f;
		}
		static constexpr float Choke_Mags[3] = { 84.f, 88.f, 90.f };
		Classic_Choked_Desync_Mag = Choke_Mags[(Desync_Rng >> 1) % 3u];

		static unsigned int Classic_Group_Counter = 0;
		++Classic_Group_Counter;
		Classic_Group_Sent_Offset = Classic_Sent_Yaw_Choice(Classic_Group_Counter, Cover_Side,
			Classic_Group_Pitch_Down, Interface_Angle_Y.Floating_Point, Adaptive_Yaw, Intact,
			Classic_Group_Side, Anti_Aim_Random_U32());
		if (Classic_Ground_Jitter_Enabled() && Cover_Side == 0)
		{
			const float Jitter_Range = Adaptive_Yaw ? (Intact ? 14.f : 8.f) : (Intact ? 22.f : 10.f);
			Classic_Group_Yaw_Jitter = Classic_Three_Way_Jitter_Offset(Classic_Group_Counter, Anti_Aim_Random_U32(), true, Jitter_Range);
		}
		else
		{
			Classic_Group_Yaw_Jitter = 0.f;
		}
        // r12.9.12: the r12.6.1 per-movement pitch defense (Classic_Pitch_Defense) is retired; r11 had none

		Classic_Post_Shot_Flip = false;
	}
}

bool Classic_Pitch_Down_Now()
{
	if (Interface_Classic_Fake_Up.Integer == 2) return true;
	if (Interface_Classic_Pitch_Learner.Integer != 1) return false;
    if (Classic_Global_Defense_Enabled()) return Classic_Group_Pitch_Down;
	if (Interface_Classic_Pitch_Mix.Integer == 1 || Classic_Group_Standing_Mix) return Classic_Group_Pitch_Down;
	return Anti_Aim_Classic_Pitches.Use_Down(Classic_Pitch_Target);
}

float Classic_Pitch_Value_Now()
{
	if (Interface_Classic_Fake_Up.Integer == 2) return Classic_Fake_Down_Pitch;
	if (Interface_Classic_Pitch_Learner.Integer == 1 && (Interface_Classic_Pitch_Mix.Integer == 1 || Classic_Group_Standing_Mix))
		return Classic_Group_Pitch_Value;
	return Classic_Pitch_Down_Now() ? Classic_Fake_Down_Pitch : Classic_Fake_Up_Pitch;
}

// The side Copy_Command applies: Anti_Aim_Classic_Flip 0 keeps the old source's offsets

inline float Anti_Aim_Classic_Effective_Side()
{
	if (Interface_Anti_Aim_Classic_Flip.Integer == 0) return 1.f;
	if (Interface_Anti_Aim_Classic_Flip.Integer == 2) return Classic_Group_Side;
	return Anti_Aim_Classic_Side;
}

// The side the classic side learner counts a shot at me for (Copy_Command.hpp, Event_Processor.hpp)

inline float Anti_Aim_Classic_Learned_Side()
{
	return Classic_Feedback_Side(Classic_Ground_Jitter_Enabled(),
		Classic_Choked_Desync_Side, Anti_Aim_Classic_Effective_Side());
}

// Freestanding (Anti_Aim.hpp): 0 none, 1 my head goes to the left side of the strongest enemy (seen from me facing him),
// 2 to his right; and when a side was last seen

__int8 Anti_Aim_Freestand_Side;

float Anti_Aim_Freestand_Time;

// Freestanding grades itself (Statistics_Freestand_Evaluate): 0 as designed, 1 sides swapped (the head leans the
// other way than assumed), 2 off. Kept for the whole session.

__int8 Anti_Aim_Freestand_Mode;

// Mode 3: my eye positions over the last commands, to tell whether an enemy bullet was aimed at me.
// The bullet_impact event arrives a few hundred ms after the position he shot at (my ping, his ping, choke, interp),
// so the bullet is compared against every position I had during the last Anti_Bruteforce_Eye_Window seconds.

struct Anti_Bruteforce_Eye_Structure
{
	float Time;

	float Position[3];
};

Anti_Bruteforce_Eye_Structure Anti_Bruteforce_Eye_History[128];

__int32 Anti_Bruteforce_Eye_Number;

constexpr float Anti_Bruteforce_Eye_Window = 1.f;

void Anti_Bruteforce_Record_Eye(float Time, float* Position)
{
	Anti_Bruteforce_Eye_Structure* Entry = &Anti_Bruteforce_Eye_History[Anti_Bruteforce_Eye_Number % (sizeof(Anti_Bruteforce_Eye_History) / sizeof(Anti_Bruteforce_Eye_History[0]))];

	Entry->Time = Time;

	Byte_Manager::Copy_Bytes(1, Entry->Position, sizeof(Entry->Position), Position);

	Anti_Bruteforce_Eye_Number += 1;
}

// Shortest distance between the bullet path (Start -> End) and any of my recent eye positions

float Anti_Bruteforce_Bullet_Distance(float Time, float* Start, float* End, float Center = -1.f, float Uncertainty = .15f)
{
	float Segment[3] =
	{
		End[0] - Start[0],

		End[1] - Start[1],

		End[2] - Start[2]
	};

	float Segment_Length = Segment[0] * Segment[0] + Segment[1] * Segment[1] + Segment[2] * Segment[2];

	// Large finite value instead of infinity: the project builds with fast floating point (finite math assumed)

	float Least_Distance = 1e30f;

	__int32 Entry_Number = 0;

	Traverse_History_Label:
	{
		if (Entry_Number != sizeof(Anti_Bruteforce_Eye_History) / sizeof(Anti_Bruteforce_Eye_History[0]))
		{
			Anti_Bruteforce_Eye_Structure* Entry = &Anti_Bruteforce_Eye_History[Entry_Number];

			if (Entry->Time != 0.f)
			{
				if (Entry->Time <= Time)
				{
					if (Time - Entry->Time <= Anti_Bruteforce_Eye_Window
                            && (Center < 0.f || std::fabs(Entry->Time - Center) <= Uncertainty))
					{
						float* Position = Entry->Position;

						float Fraction = 0.f;

						if (Segment_Length > 0.f)
						{
							Fraction = std::clamp(((Position[0] - Start[0]) * Segment[0] + (Position[1] - Start[1]) * Segment[1] + (Position[2] - Start[2]) * Segment[2]) / Segment_Length, 0.f, 1.f);
						}

						float Distance = __builtin_powf(Start[0] + Segment[0] * Fraction - Position[0], 2.f) + __builtin_powf(Start[1] + Segment[1] * Fraction - Position[1], 2.f) + __builtin_powf(Start[2] + Segment[2] * Fraction - Position[2], 2.f);

						if (Distance < Least_Distance)
						{
							Least_Distance = Distance;
						}
					}
				}
			}

			Entry_Number += 1;

			goto Traverse_History_Label;
		}
	}

	return __builtin_sqrtf(Least_Distance);
}

// Set by weapon_fire (mode 2) or by a shot at me (mode 3), applied on the next command, so that player_hurt
// from the same shot (which arrives in the same packet) is still logged against the angle he actually shot at

__int8 Anti_Bruteforce_Pending_Switch;

__int8 Anti_Bruteforce_Pending_Shot_At_Me;

// Anti_Bruteforce_Interval: next time the state is drawn again without waiting for a shot (Real_Time)

float Anti_Bruteforce_Next_Time;

// When the state was last drawn (Real_Time): the clock running backwards (a new map) is told by this, not by
// Next_Time lying far ahead, which any Anti_Bruteforce_Interval over ~1.7 s did (it redrew every packet group)

float Anti_Bruteforce_Last_Draw_Time;

// Defined in Extended_Interface.hpp after this header is included

extern Interface_Structure Interface_Maximum_Choked_Commands;

extern Interface_Structure Interface_Break_Lag_Maximum;

extern Interface_Structure Interface_Lag_Exploit;

extern Interface_Structure Interface_Alternative;

void Anti_Bruteforce_Update()
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	// A new life: draw a new state at once instead of carrying the last one into the round, so what his cheat learned
	// about it at the end of the last round is stale (twenty-third round). This runs only while I'm alive (from
	// Copy_Command), so a gap of over 1 s since the last call is a death (or a freeze, also fine to redraw after).

	static float Anti_Bruteforce_Last_Call_Time;

	if (Global_Variables->Real_Time - Anti_Bruteforce_Last_Call_Time > 1.f || Global_Variables->Real_Time < Anti_Bruteforce_Last_Call_Time)
	{
		Anti_Bruteforce_Next_Time = 0.f;
	}

	Anti_Bruteforce_Last_Call_Time = Global_Variables->Real_Time;

	void* Local_Player = *(void**)607867332;

	// Never change a state in the middle of a packet group.  The choked commands
	// build the server pose and the sent command closes it; mixing two states in
	// that group weakens desync and makes delayed feedback impossible to assign.
	if (*(__int32*)540627872 != 0)
	{
		return;
	}

	float Real_Time = Global_Variables->Real_Time;
	__int8 Change = 0;

	// A flag only means something in its own mode: one left from the other mode would fire once after switching
	if (Interface_Anti_Bruteforce.Integer != 2) Anti_Bruteforce_Pending_Switch = 0;
	if (Interface_Anti_Bruteforce.Integer != 3) Anti_Bruteforce_Pending_Shot_At_Me = 0;

	if (Anti_Bruteforce_Pending_Shot_At_Me == 1 && Interface_Anti_Bruteforce.Integer == 3)
	{
		Anti_Bruteforce_Pending_Shot_At_Me = 0;
		Change = 1;
	}
	else if (Anti_Bruteforce_Pending_Switch == 1 && Interface_Anti_Bruteforce.Integer == 2)
	{
		Anti_Bruteforce_Pending_Switch = 0;
		Change = 1;
	}
	else if (Interface_Anti_Bruteforce.Integer >= 2 && Interface_Anti_Bruteforce_Interval.Floating_Point > 0.f)
	{
		Change = Real_Time >= Anti_Bruteforce_Next_Time || Real_Time < Anti_Bruteforce_Last_Draw_Time;
	}

	if (Change == 1)
	{
		Anti_Bruteforce_Randomize();

		Anti_Bruteforce_Last_Draw_Time = Real_Time;

		void* Channel = *(void**)540608912;
		using Latency_Type = float(__thiscall*)(void*, __int32);
		float Latency = Channel == nullptr ? 0.2f : Latency_Type(537919008)(Channel, 0);
		float Speed = Local_Player == nullptr ? 0.f : __builtin_hypotf(*(float*)((unsigned __int32)Local_Player + 224), *(float*)((unsigned __int32)Local_Player + 228));
		// The same rule and settings as the real choke (Copy_Command.hpp); it used a fixed 21 before. The jitter of
		// the next groups isn't drawn yet, so its middle (1 of 0-3) is used.

		__int32 Choke = Boost_Combat_Policy::Choke_Target(Speed, Global_Variables->Interval_Per_Tick, Interface_Maximum_Choked_Commands.Integer, 1, Break_Lag_Current(Real_Time, Speed));

		// Lag_Exploit: the groups are up to Maximum_Choked_Commands long whatever the speed

		if (Interface_Lag_Exploit.Integer == 1 && Interface_Alternative.Integer == 1)
		{
			Choke = std::clamp(Interface_Maximum_Choked_Commands.Integer, 1, 21);
		}
		float Minimum_Hold = Boost_Combat_Policy::Defense_Hold(Latency, Global_Variables->Interval_Per_Tick, Choke);
		float Hold = Interface_Anti_Bruteforce_Interval.Floating_Point > Minimum_Hold ? Interface_Anti_Bruteforce_Interval.Floating_Point : Minimum_Hold;
		Anti_Bruteforce_Next_Time = Real_Time + Hold * (0.80f + (Anti_Aim_Random_U32() % 401) / 1000.f);
	}
}
