#include "Extrapolated_Resolver.hpp"
#include "Offline_Resolver_Policy.hpp"
#include "Resolver_Estimator.hpp"
#include "../core/Write_Binary_Snapshot.hpp"
void Statistics_Log(const char* Format, ...);
void Lag_Records_Reset_Validation(int Number);

__int32 Recent_Player_Data_Number;

void Bruteforce_Reset_Memory_Tolerance()
{
	__int32 Player_Number = 0;

	Traverse_Players_Data_Label:
	{
		Player_Data_Structure* Player_Data = &Players_Data[Player_Number];

		if (Player_Data->Memory_Tolerance != 0)
		{
			Player_Data->Memory_Tolerance = Interface_Bruteforce_Memory_Tolerance.Integer;
		}

		Player_Number += 1;

		if (Player_Number != sizeof(Players_Data) / sizeof(Player_Data_Structure))
		{
			goto Traverse_Players_Data_Label;
		}
	}

	Recent_Player_Data_Number = 0;
}

void Bruteforce_Reset_Tolerance()
{
	__int32 Player_Number = 0;

	Traverse_Players_Data_Label:
	{
		Player_Data_Structure* Player_Data = &Players_Data[Player_Number];

		if (Player_Data->Memory_Tolerance == 0)
		{
			Player_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
		}

		Player_Number += 1;

		if (Player_Number != sizeof(Players_Data) / sizeof(Player_Data_Structure))
		{
			goto Traverse_Players_Data_Label;
		}
	}

	Recent_Player_Data_Number = 0;
}

void Bruteforce_Reset()
{
	__int32 Player_Number = 0;

	Traverse_Players_Data_Label:
	{
		Player_Data_Structure* Player_Data = &Players_Data[Player_Number];

		Player_Data->Memory_Tolerance = 0;

		Player_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;

		Player_Data->Shots_Fired = 0;

		Player_Number += 1;

		if (Player_Number != sizeof(Players_Data) / sizeof(Player_Data_Structure))
		{
			goto Traverse_Players_Data_Label;
		}
	}

	Recent_Player_Data_Number = 0;
}

// Bruteforce_Adaptive: per enemy, how many registered head-aim shots each angle got and how many of them hit the head
// (filled by Statistics_Finalize_Shot, where the result of a shot is known), and the angle index of my last shot at him

constexpr __int32 Bruteforce_Maximum_Angles = 32;

float Bruteforce_Angle_Shots[65][Bruteforce_Maximum_Angles];

float Bruteforce_Angle_Head_Hits[65][Bruteforce_Maximum_Angles];

// Contexts: his choke (none / medium / long) times his pitch kind (plain / fake), Boost_Combat_Policy::Resolver_Context

constexpr __int32 Bruteforce_Contexts = Boost_Combat_Policy::Resolver_Contexts;

float Bruteforce_Context_Shots[65][Bruteforce_Contexts][Bruteforce_Maximum_Angles];

float Bruteforce_Context_Head_Hits[65][Bruteforce_Contexts][Bruteforce_Maximum_Angles];
unsigned char Bruteforce_Context_Failures[65][Bruteforce_Contexts];
float Bruteforce_Yaw_Shots[65][4][Bruteforce_Maximum_Angles];
float Bruteforce_Yaw_Hits[65][4][Bruteforce_Maximum_Angles];
unsigned char Bruteforce_Yaw_Failures[65][4];

// r12 (Resolver_Extrapolated 2): separate extrapolated yaw table so extrapolated body/head hits don't pollute record yaws
float Bruteforce_Extrap_Shots[65][Bruteforce_Maximum_Angles];
float Bruteforce_Extrap_Attempts[65][Bruteforce_Maximum_Angles];
unsigned Bruteforce_Extrap_Last_Trial[65];
bool Bruteforce_Extrap_Trial_Seen[65];
float Bruteforce_Extrap_Hits[65][Bruteforce_Maximum_Angles];
float Bruteforce_Extrap_Pitch_Shots[65][3][Bruteforce_Maximum_Angles];
float Bruteforce_Extrap_Pitch_Hits[65][3][Bruteforce_Maximum_Angles];
__int32 Bruteforce_Extrap_Index[65];

inline int Bruteforce_Extrap_Pitch_Class(float Pitch)
{
	return Pitch >= 50.f ? 1 : (Pitch <= -50.f ? 2 : 0);
}

bool Bruteforce_Yaw_Ready(int Number, int State)
{
    if (Number <= 0 || Number >= 65) return false;
    State = std::clamp(State, 0, 3);
    float Total = 0.f;
    for (int Angle = 0; Angle < Bruteforce_Maximum_Angles; ++Angle)
        Total += Bruteforce_Yaw_Shots[Number][State][Angle];
    return Total >= 3.f;
}

// r12.5 (Resolver_Angle_Prior, Boost_Combat_Policy::Resolver_Angle_Prior): what an angle is worth before he was shot at it
extern __int32 Bruteforce_Angles_Count;

extern float* Bruteforce_Angles;

float Bruteforce_Angle_Prior(int Index)
{
    if (Interface_Resolver_Angle_Prior.Integer != 1 || Index < 0 || Index >= Bruteforce_Angles_Count) return 0.5f;
    return Boost_Combat_Policy::Resolver_Angle_Prior(Bruteforce_Angles[Index]);
}

float Bruteforce_Resolver_Mean(int Number, int Context, int State, int Index)
{
    float Prior = Resolver_Shrunk_Mean(Bruteforce_Angle_Shots[Number][Index],
        Bruteforce_Angle_Head_Hits[Number][Index], Bruteforce_Context_Shots[Number][Context][Index],
        Bruteforce_Context_Head_Hits[Number][Context][Index], Bruteforce_Angle_Prior(Index));
    State = std::clamp(State, 0, 3);
    if (!Bruteforce_Yaw_Ready(Number, State)) return Prior;
    return (Bruteforce_Yaw_Hits[Number][State][Index] + 4.f * Prior)
        / (Bruteforce_Yaw_Shots[Number][State][Index] + 4.f);
}


__int32 Bruteforce_Shot_Index[65];

// Whose counters each slot holds (player name, filled by Bruteforce_Bind_Name); cleared with the counters

char Bruteforce_Slot_Name[65][32];

void Bruteforce_Forget()
{
    __builtin_memset(Bruteforce_Yaw_Shots, 0, sizeof(Bruteforce_Yaw_Shots));
    __builtin_memset(Bruteforce_Yaw_Hits, 0, sizeof(Bruteforce_Yaw_Hits));
    __builtin_memset(Bruteforce_Yaw_Failures, 0, sizeof(Bruteforce_Yaw_Failures));
	__builtin_memset(Bruteforce_Context_Failures, 0, sizeof(Bruteforce_Context_Failures));
	__builtin_memset(Bruteforce_Slot_Name, 0, sizeof(Bruteforce_Slot_Name));

	__builtin_memset(Bruteforce_Angle_Shots, 0, sizeof(Bruteforce_Angle_Shots));

	__builtin_memset(Bruteforce_Angle_Head_Hits, 0, sizeof(Bruteforce_Angle_Head_Hits));

	__builtin_memset(Bruteforce_Context_Shots, 0, sizeof(Bruteforce_Context_Shots));

	__builtin_memset(Bruteforce_Context_Head_Hits, 0, sizeof(Bruteforce_Context_Head_Hits));

	__builtin_memset(Bruteforce_Extrap_Shots, 0, sizeof(Bruteforce_Extrap_Shots));
    __builtin_memset(Bruteforce_Extrap_Attempts, 0, sizeof(Bruteforce_Extrap_Attempts));
    __builtin_memset(Bruteforce_Extrap_Last_Trial,0,sizeof(Bruteforce_Extrap_Last_Trial));
    __builtin_memset(Bruteforce_Extrap_Trial_Seen,0,sizeof(Bruteforce_Extrap_Trial_Seen));

	__builtin_memset(Bruteforce_Extrap_Hits, 0, sizeof(Bruteforce_Extrap_Hits));
	__builtin_memset(Bruteforce_Extrap_Pitch_Shots, 0, sizeof(Bruteforce_Extrap_Pitch_Shots));
	__builtin_memset(Bruteforce_Extrap_Pitch_Hits, 0, sizeof(Bruteforce_Extrap_Pitch_Hits));

	__builtin_memset(Bruteforce_Extrap_Index, 0, sizeof(Bruteforce_Extrap_Index));

	__builtin_memset(Bruteforce_Shot_Index, 0, sizeof(Bruteforce_Shot_Index));

	Aim_Height_Learner.Reset_All();
}

__int32 Bruteforce_Angles_Count;

float* Bruteforce_Angles;
unsigned int Bruteforce_Angles_Revision;

void Bruteforce_Offline_Mode_Changed(Interface_Structure* Interface)
{
	Bruteforce_Reset();
	for (int Number = 1; Number < 65; ++Number)
	{
		int Selected = Offline_Resolver_Select(Bruteforce_Slot_Name[Number], Bruteforce_Angles,
			Bruteforce_Angles_Count, Interface->Integer);
		if (Selected >= 0) Players_Data[Number].Shots_Fired = Selected;
	}
}

// The Bruteforce_Angles text the remembered counters belong to (Bruteforce_Memory below)

char Bruteforce_Angles_Text[256];

void Bruteforce_Memory_Clear();

void Bruteforce_Memory_Load_File();

void Bruteforce_Set_Angles(Interface_Structure* Interface)
{
	++Bruteforce_Angles_Revision;
	Bruteforce_Angles_Count = 1;

	Bruteforce_Angles = (float*)__builtin_realloc(Bruteforce_Angles, Bruteforce_Angles_Count * sizeof(float));

	Bruteforce_Angles[Bruteforce_Angles_Count - 1] = atof(Interface->String);

	char* String = __builtin_strchr(Interface->String, ',');

	Set_Bruteforce_Angles_Label:
	{
		if (String != nullptr)
		{
			Bruteforce_Angles_Count += 1;

			Bruteforce_Angles = (float*)__builtin_realloc(Bruteforce_Angles, Bruteforce_Angles_Count * sizeof(float));

			String = (char*)((unsigned __int32)String + 1);

			Bruteforce_Angles[Bruteforce_Angles_Count - 1] = atof(String);

			String = __builtin_strchr(String, ',');

			goto Set_Bruteforce_Angles_Label;
		}
	}

	Bruteforce_Reset();

	Bruteforce_Forget();

	// Other angles: what was remembered counts for the old list's indices, it starts again (unless the file on disk
	// was made with this same list)

	__builtin_memset(Bruteforce_Angles_Text, 0, sizeof(Bruteforce_Angles_Text));

	if (Interface->String != nullptr)
	{
		__builtin_strncpy(Bruteforce_Angles_Text, Interface->String, sizeof(Bruteforce_Angles_Text) - 1);
	}

	Bruteforce_Memory_Clear();

	Bruteforce_Memory_Load_File();
}

// The result of a registered head-aim shot at this enemy with this angle

void Bruteforce_Learn(__int32 Player_Number, float Angle, __int8 Head_Hit, __int32 Choked_Ticks, float Network_Pitch, __int32 Movement_Context, int Yaw_State, float Shot_Sim_Time = -1.f)
{
	if (Player_Number <= 0 || Player_Number >= 65)
	{
		return;
	}

	__int32 Count = min(Bruteforce_Angles_Count, Bruteforce_Maximum_Angles);

	float Total = 0.f;
    Yaw_State = std::clamp(Yaw_State, 0, 3);
    auto& State_Failures = Bruteforce_Yaw_Failures[Player_Number][Yaw_State];
    State_Failures = Head_Hit == 1 ? 0 : min(State_Failures + 1, 6);
    if (State_Failures == 5)
    {
        for (int Index = 0; Index < Count; ++Index)
        {
            Bruteforce_Yaw_Shots[Player_Number][Yaw_State][Index] *= .5f;
            Bruteforce_Yaw_Hits[Player_Number][Yaw_State][Index] *= .5f;
        }
        Statistics_Log("RESOLVER STATE ADAPT -> #%d state %d: five relevant misses, aged yaw-state evidence", Player_Number, Yaw_State);
    }

	__int8 Found = 0;

	__int32 Context = Boost_Combat_Policy::Resolver_Context(Choked_Ticks, Network_Pitch, Movement_Context);
	if (Head_Hit == 1) Bruteforce_Context_Failures[Player_Number][Context] = 0;
	else Bruteforce_Context_Failures[Player_Number][Context] = min(Bruteforce_Context_Failures[Player_Number][Context] + 1, 6);
	if (Bruteforce_Context_Failures[Player_Number][Context] == 5)
	{
		for (int Index = 0; Index < Count; ++Index)
		{
			Bruteforce_Context_Shots[Player_Number][Context][Index] *= .5f;
			Bruteforce_Context_Head_Hits[Player_Number][Context][Index] *= .5f;
		}
		auto* Data = &Players_Data[Player_Number];
		if (Context == Boost_Combat_Policy::Resolver_Context(Data->Choked_Ticks, Data->Network_Pitch, Data->Movement_Context))
		{
			Data->Memory_Tolerance = 0;
			Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
		}
		Statistics_Log("RESOLVER ADAPT -> #%d context %d: five relevant misses, aged context evidence", Player_Number, Context);
	}

	for (__int32 Index = 0; Index != Count; Index += 1)
	{
		if (Found == 0)
		{
			if (Bruteforce_Angles[Index] == Angle)
			{
				Found = 1;

				Bruteforce_Angle_Shots[Player_Number][Index] += 1.f;

				Bruteforce_Angle_Head_Hits[Player_Number][Index] += Head_Hit;

				Bruteforce_Context_Shots[Player_Number][Context][Index] += 1.f;

				Bruteforce_Context_Head_Hits[Player_Number][Context][Index] += Head_Hit;
				Bruteforce_Yaw_Shots[Player_Number][Yaw_State][Index] += 1.f;
				Bruteforce_Yaw_Hits[Player_Number][Yaw_State][Index] += Head_Hit;
				if (Head_Hit == 1)
				{
					auto& Tracker = Players_Data[Player_Number].Anim_Tracker;
					if (Tracker.Valid) Resolver_Anim_Anchor(Tracker, Tracker.State.Eye, Angle, Shot_Sim_Time);
				}
			}
		}

		Total += Bruteforce_Angle_Shots[Player_Number][Index];
	}

    float State_Total = 0.f;
    for (int Index = 0; Index < Count; ++Index) State_Total += Bruteforce_Yaw_Shots[Player_Number][Yaw_State][Index];
    if (State_Total > 32.f)
    {
        for (int Index = 0; Index < Count; ++Index)
        {
            Bruteforce_Yaw_Shots[Player_Number][Yaw_State][Index] *= .5f;
            Bruteforce_Yaw_Hits[Player_Number][Yaw_State][Index] *= .5f;
        }
    }

	// Old results fade: he changes his settings too (halved whenever 40 shots are on record)

	if (Total > 40.f)
	{
		for (__int32 Index = 0; Index != Count; Index += 1)
		{
			Bruteforce_Angle_Shots[Player_Number][Index] *= 0.5f;

			Bruteforce_Angle_Head_Hits[Player_Number][Index] *= 0.5f;

			for (__int32 Context_Number = 0; Context_Number != Bruteforce_Contexts; Context_Number += 1)
			{
				Bruteforce_Context_Shots[Player_Number][Context_Number][Index] *= 0.5f;
				Bruteforce_Context_Head_Hits[Player_Number][Context_Number][Index] *= 0.5f;
			}
		}
	}
}

// The angle to try after a shot with the angle "Current". Without Bruteforce_Adaptive: the next one in the list.
// With it: the other angle with the best head-hit rate on this enemy so far, plus a bonus for angles tried rarely,
// so that an angle that never hits him gets a shot now and then instead of every fifth one (log, reed: -90 hit 0 of 31
// and 135 hit 3 of 30, while 0, 45 and 90 hit 19-32%). With nothing on record all angles score the same and the
// order is the list's, as before.

// Include_Current: also consider "Current" itself (checked last, so it only wins when strictly better).
//
// Twenty-seventh round: shots whose result hasn't arrived count as misses of their angle (Bruteforce_Pending_Misses,
// Statistics.hpp), and "Current" is no longer left out at shot time. Leaving it out made every second shot of a burst
// go to the second-best angle: at 190 ms ping three or four shots are in flight before the first result is back. Log
// 23:05, BY Insomnia with the fake pitch: 90 hit the head 16 of 31 times and got 31 of 63 shots; the other 32 shots
// went to angles that hit 4 times together. With the pending shots counted, an angle that is clearly his best keeps
// the burst (16 of 31 with three more assumed misses still beats 4 of 14), and with nothing known every shot in
// flight pushes its angle down, so the burst walks through the list as before.

void Bruteforce_Pending_Counts(__int32 Player_Number, __int32 Context, float* Pending, float* Context_Pending, __int32 Count);
void Bruteforce_Pending_Extrap_Counts(__int32 Player_Number, float* Pending, __int32 Count);

inline float Bruteforce_Candidate_Score(__int32 Player_Number, __int32 Context, __int32 Yaw_State, __int32 Index,
	float Pending_Global, float Pending_Context, float Context_Total)
{
	const auto& Data = Players_Data[Player_Number];
	const float Shots = Bruteforce_Angle_Shots[Player_Number][Index] + Pending_Global;
	const float Context_Shots = Bruteforce_Context_Shots[Player_Number][Context][Index] + Pending_Context;
	// Resolver_Estimator.hpp: heavier shrinkage and a smaller exploration bonus than Boost_Combat_Policy::Resolver_Score
	float Score = Resolver_Shrunk_Score(Shots, Bruteforce_Angle_Head_Hits[Player_Number][Index],
		Context_Shots, Bruteforce_Context_Head_Hits[Player_Number][Context][Index], Context_Total,
		Bruteforce_Angle_Prior(Index));
	const float Context_Mean = Resolver_Shrunk_Mean(Bruteforce_Angle_Shots[Player_Number][Index],
		Bruteforce_Angle_Head_Hits[Player_Number][Index], Bruteforce_Context_Shots[Player_Number][Context][Index],
		Bruteforce_Context_Head_Hits[Player_Number][Context][Index], Bruteforce_Angle_Prior(Index));
	Score += Bruteforce_Resolver_Mean(Player_Number, Context, Yaw_State, Index) - Context_Mean;
	Score += Resolver_Jitter_Prior(Bruteforce_Angles[Index], Yaw_State,
		Data.Yaw_Flip_Streak, Data.Yaw_Flip_Average, Context_Shots);
	if (Index < 8)
		Score += Resolver_Anim_Context_Fade(Data.Anim_Prior[Index], Context_Shots, Data.Choked_Ticks);
	return Score;
}

__int32 Bruteforce_Next_Angle(__int32 Player_Number, __int32 Current, __int8 Include_Current = 0)
{
	__int32 Next = (Current + 1) % Bruteforce_Angles_Count;

	if (Interface_Bruteforce_Adaptive.Integer == 0 || Bruteforce_Angles_Count < 3 || Bruteforce_Angles_Count > Bruteforce_Maximum_Angles)
	{
		return Next;
	}

	int Offline = Offline_Resolver_Select(Bruteforce_Slot_Name[Player_Number], Bruteforce_Angles,
		Bruteforce_Angles_Count, Interface_Resolver_Offline_Mode.Integer);
	if (Offline >= 0) return Offline;

	__int32 Context = Boost_Combat_Policy::Resolver_Context(Players_Data[Player_Number].Choked_Ticks, Players_Data[Player_Number].Network_Pitch, Players_Data[Player_Number].Movement_Context);

	float Pending[Bruteforce_Maximum_Angles] = {};
	float Context_Pending[Bruteforce_Maximum_Angles] = {};
	Bruteforce_Pending_Counts(Player_Number, Context, Pending, Context_Pending, Bruteforce_Angles_Count);

	float Context_Total = 0.f;

	for (__int32 Index = 0; Index != Bruteforce_Angles_Count; Index += 1)
	{

		Context_Total += Bruteforce_Context_Shots[Player_Number][Context][Index] + Context_Pending[Index];
	}

	float Best_Score = -1.f;

	for (__int32 Step = 1; Step != Bruteforce_Angles_Count + Include_Current; Step += 1)
	{
		__int32 Index = (Current + Step) % Bruteforce_Angles_Count;

		const float Score = Bruteforce_Candidate_Score(Player_Number, Context,
			Players_Data[Player_Number].Yaw_State, Index, Pending[Index], Context_Pending[Index], Context_Total);
		if (Score > Best_Score + 1e-4f)
		{
			Best_Score = Score;

			Next = Index;
		}
	}

	return Next;
}

// r12: separate extrapolated resolver learner (Resolver_Extrapolated 2), using record rates as a weak prior
// and stratifying feedback by target pitch class for 180-220 ms RTT bursts.
float Bruteforce_Extrapolated_Mean(__int32 Player_Number, __int32 Index)
{
	if (Player_Number <= 0 || Player_Number >= 65 || Index < 0 || Index >= Bruteforce_Maximum_Angles) return 0.5f;
    const float Global_Mean = Extrapolated_Resolver_Mean(Bruteforce_Extrap_Shots[Player_Number][Index],
        Bruteforce_Extrap_Hits[Player_Number][Index], Bruteforce_Angle_Shots[Player_Number][Index],
        Bruteforce_Angle_Head_Hits[Player_Number][Index], Bruteforce_Angle_Prior(Index));
    const int Pitch_Class = Bruteforce_Extrap_Pitch_Class(Players_Data[Player_Number].Network_Pitch);
    return (Bruteforce_Extrap_Pitch_Hits[Player_Number][Pitch_Class][Index] + 4.f * Global_Mean)
        / (Bruteforce_Extrap_Pitch_Shots[Player_Number][Pitch_Class][Index] + 4.f);
}

__int32 Bruteforce_Next_Extrapolated(__int32 Player_Number, __int32 Current, __int8 Include_Current = 0)
{
	if (Bruteforce_Angles_Count <= 0) return 0;
	__int32 Next = (Current + 1) % Bruteforce_Angles_Count;
	if (Interface_Bruteforce_Adaptive.Integer == 0 || Bruteforce_Angles_Count < 3 || Bruteforce_Angles_Count > Bruteforce_Maximum_Angles)
		return Next;
	float Pending_Extrap[Bruteforce_Maximum_Angles]{};
	Bruteforce_Pending_Extrap_Counts(Player_Number, Pending_Extrap, Bruteforce_Angles_Count);
	const int Pitch_Class = Bruteforce_Extrap_Pitch_Class(Players_Data[Player_Number].Network_Pitch);
	float Total = 0.f;
	for (__int32 Index = 0; Index != Bruteforce_Angles_Count; ++Index)
		Total += Bruteforce_Extrap_Attempts[Player_Number][Index] + Pending_Extrap[Index];
	float Best_Score = -1.f;
	for (__int32 Step = 1; Step != Bruteforce_Angles_Count + Include_Current; ++Step)
	{
		const __int32 Index = (Current + Step) % Bruteforce_Angles_Count;
        const float Global_Score = Extrapolated_Resolver_Score(
            Bruteforce_Extrap_Shots[Player_Number][Index] + Pending_Extrap[Index],
            Bruteforce_Extrap_Hits[Player_Number][Index], Bruteforce_Angle_Shots[Player_Number][Index],
            Bruteforce_Angle_Head_Hits[Player_Number][Index], Bruteforce_Angle_Prior(Index),
            Bruteforce_Extrap_Attempts[Player_Number][Index] + Pending_Extrap[Index], Total);
        const float Pitch_Mean = (Bruteforce_Extrap_Pitch_Hits[Player_Number][Pitch_Class][Index] + 3.f * Global_Score)
            / (Bruteforce_Extrap_Pitch_Shots[Player_Number][Pitch_Class][Index] + Pending_Extrap[Index] + 3.f);
        const float Score = 0.5f * Global_Score + 0.5f * Pitch_Mean;
		if (Score > Best_Score + 1e-4f)
		{
			Best_Score = Score;
			Next = Index;
		}
	}
	return Next;
}

void Bruteforce_Learn_Extrapolated(__int32 Player_Number, float Angle, __int8 Head_Hit, float Pitch = 0.f)
{
	if (Player_Number <= 0 || Player_Number >= 65 || Bruteforce_Angles_Count <= 0) return;
	const __int32 Count = min(Bruteforce_Angles_Count, Bruteforce_Maximum_Angles);
	const int Pitch_Class = Bruteforce_Extrap_Pitch_Class(Pitch);
	float Total = 0.f, Pitch_Total = 0.f;
	for (__int32 Index = 0; Index != Count; ++Index)
	{
		if (Bruteforce_Angles[Index] == Angle)
		{
			Bruteforce_Extrap_Shots[Player_Number][Index] += 1.f;
			Bruteforce_Extrap_Hits[Player_Number][Index] += Head_Hit;
			Bruteforce_Extrap_Pitch_Shots[Player_Number][Pitch_Class][Index] += 1.f;
			Bruteforce_Extrap_Pitch_Hits[Player_Number][Pitch_Class][Index] += Head_Hit;
			if (Head_Hit == 1) Bruteforce_Extrap_Index[Player_Number] = Index;
		}
		Total += Bruteforce_Extrap_Shots[Player_Number][Index];
		Pitch_Total += Bruteforce_Extrap_Pitch_Shots[Player_Number][Pitch_Class][Index];
	}
	if (Total > 40.f)
	{
		for (__int32 Index = 0; Index != Count; ++Index)
		{
			Bruteforce_Extrap_Shots[Player_Number][Index] *= 0.5f;
			Bruteforce_Extrap_Hits[Player_Number][Index] *= 0.5f;
		}
	}
	if (Pitch_Total > 32.f)
	{
		for (__int32 Index = 0; Index != Count; ++Index)
		{
			Bruteforce_Extrap_Pitch_Shots[Player_Number][Pitch_Class][Index] *= 0.5f;
			Bruteforce_Extrap_Pitch_Hits[Player_Number][Pitch_Class][Index] *= 0.5f;
		}
	}
	if (Head_Hit == 0)
		Bruteforce_Extrap_Index[Player_Number] = Bruteforce_Next_Extrapolated(Player_Number, Bruteforce_Extrap_Index[Player_Number], 1);
}

__int32 Bruteforce_Active_Extrapolated_Index(__int32 Player_Number)
{
	if (Player_Number <= 0 || Player_Number >= 65 || Bruteforce_Angles_Count <= 0) return 0;
	if (Interface_Resolver_Extrapolated.Integer >= 2)
		return Interface_Bruteforce_Adaptive.Integer == 1 && Bruteforce_Angles_Count >= 3 && Bruteforce_Angles_Count <= Bruteforce_Maximum_Angles
            ? Bruteforce_Next_Extrapolated(Player_Number, Bruteforce_Extrap_Index[Player_Number], 1)
            : Bruteforce_Extrap_Index[Player_Number] % Bruteforce_Angles_Count;
	return Players_Data[Player_Number].Shots_Fired % Bruteforce_Angles_Count;
}
// A registered head-aim shot at this enemy has its result (Statistics_Finalize_Shot, right after Bruteforce_Learn).
// On a miss the angle picked at shot time came from scores that only assumed this miss; now it is counted, in the
// context he was in. Pick again from all angles (the shots still in flight stay assumed misses).
// A head hit needs nothing: Event_Processor already went back to the angle that hit.

void Bruteforce_On_Result(__int32 Player_Number, __int8 Head_Hit)
{
	if (Head_Hit == 1 || Interface_Bruteforce_Adaptive.Integer == 0)
	{
		return;
	}

	if (Player_Number <= 0 || Player_Number >= 65)
	{
		return;
	}

	Player_Data_Structure* Player_Data = &Players_Data[Player_Number];

	// Memorized angle, or Bruteforce_Tolerance is keeping the angle for its count of shots

	if (Player_Data->Memory_Tolerance != 0 || Player_Data->Tolerance != Interface_Bruteforce_Tolerance.Integer)
	{
		return;
	}

	Player_Data->Shots_Fired = Bruteforce_Next_Angle(Player_Number, Player_Data->Shots_Fired % Bruteforce_Angles_Count, 1);
}

// ---------------------------------------------------------------------------------------------------------------
// Forty-first round: resolver memory by player name.
//
// Bruteforce_Adaptive's counters were per slot and wiped on every connect (Write_Events), so every map started each
// enemy again at the list's first angle. Whole log against BY Insomnia (#2), record head shots by resolver angle:
// 90 hit 26 of 86 (30.2%), 45 13 of 77, 0 5 of 43 (11.6%), 135 8 of 67, -90 5 of 48. His angle is stable across
// maps, but each map spent its first shots finding it again.
//
// Now each slot's counters belong to the player's name: when the name in a slot changes (or the slot is new) they
// are kept under the old name and the new name's are brought back, and his angle starts at his best one. On
// disconnect and quit (Shutdown.hpp) everything is written to Compitator_Ware_Resolver.bin next to Compitator_Ware.cpl and read
// back at start, if it was made with the same Bruteforce_Angles. Old results still fade as before (Bruteforce_Learn).
// ---------------------------------------------------------------------------------------------------------------

void Statistics_Log(const char* Format, ...);

struct Bruteforce_Memory_Structure
{
	char Name[32];

	unsigned __int32 Last_Used;

	float Angle_Shots[Bruteforce_Maximum_Angles];

	float Angle_Head_Hits[Bruteforce_Maximum_Angles];

	float Context_Shots[Bruteforce_Contexts][Bruteforce_Maximum_Angles];

	float Context_Head_Hits[Bruteforce_Contexts][Bruteforce_Maximum_Angles];
};

constexpr __int32 Bruteforce_Memory_Size = 64;

Bruteforce_Memory_Structure Bruteforce_Memory[Bruteforce_Memory_Size];

__int32 Bruteforce_Memory_Count;

unsigned __int32 Bruteforce_Memory_Clock;

void Bruteforce_Memory_Clear()
{
	Bruteforce_Memory_Count = 0;

	Bruteforce_Memory_Clock = 0;
}

Bruteforce_Memory_Structure* Bruteforce_Memory_Find(const char* Name, __int8 Create)
{
	for (__int32 Index = 0; Index != Bruteforce_Memory_Count; Index += 1)
	{
		if (__builtin_strncmp(Bruteforce_Memory[Index].Name, Name, sizeof(Bruteforce_Memory[Index].Name)) == 0)
		{
			return &Bruteforce_Memory[Index];
		}
	}

	if (Create == 0)
	{
		return nullptr;
	}

	Bruteforce_Memory_Structure* Entry;

	if (Bruteforce_Memory_Count != Bruteforce_Memory_Size)
	{
		Entry = &Bruteforce_Memory[Bruteforce_Memory_Count];

		Bruteforce_Memory_Count += 1;
	}
	else
	{
		// Full: the one not seen for the longest time makes room

		Entry = &Bruteforce_Memory[0];

		for (__int32 Index = 1; Index != Bruteforce_Memory_Size; Index += 1)
		{
			if (Bruteforce_Memory[Index].Last_Used < Entry->Last_Used)
			{
				Entry = &Bruteforce_Memory[Index];
			}
		}
	}

	__builtin_memset(Entry, 0, sizeof(Bruteforce_Memory_Structure));

	__builtin_strncpy(Entry->Name, Name, sizeof(Entry->Name) - 1);

	return Entry;
}

// Slot -> memory, under the name the slot belongs to (nothing if it has no name or no shots yet)

void Bruteforce_Memory_Store(__int32 Player_Number)
{
	if (Bruteforce_Slot_Name[Player_Number][0] == 0)
	{
		return;
	}

	float Total = 0.f;

	for (__int32 Index = 0; Index != Bruteforce_Maximum_Angles; Index += 1)
	{
		Total += Bruteforce_Angle_Shots[Player_Number][Index];
	}

	if (Total <= 0.f)
	{
		return;
	}

	Bruteforce_Memory_Structure* Entry = Bruteforce_Memory_Find(Bruteforce_Slot_Name[Player_Number], 1);

	__builtin_memcpy(Entry->Angle_Shots, Bruteforce_Angle_Shots[Player_Number], sizeof(Entry->Angle_Shots));

	__builtin_memcpy(Entry->Angle_Head_Hits, Bruteforce_Angle_Head_Hits[Player_Number], sizeof(Entry->Angle_Head_Hits));

	__builtin_memcpy(Entry->Context_Shots, Bruteforce_Context_Shots[Player_Number], sizeof(Entry->Context_Shots));

	__builtin_memcpy(Entry->Context_Head_Hits, Bruteforce_Context_Head_Hits[Player_Number], sizeof(Entry->Context_Head_Hits));

	Bruteforce_Memory_Clock += 1;

	Entry->Last_Used = Bruteforce_Memory_Clock;
}

void Bruteforce_Memory_Store_All()
{
	for (__int32 Player_Number = 1; Player_Number != 65; Player_Number += 1)
	{
		Bruteforce_Memory_Store(Player_Number);
	}
}

// Forget_Memory: the player taking the slot is the one who had it (same name), so his remembered counters start fresh.
// Otherwise the slot still holds a different, departed player: his counters are kept under his own name, as
// Bruteforce_Bind_Name does when a slot changes hands. Clearing them here erased the memory of whoever left.
void Bruteforce_Reset_Player_History(int Number, bool Forget_Memory)
{
	if (Number <= 0 || Number >= 65) return;
	if (!Forget_Memory) Bruteforce_Memory_Store(Number);
	__builtin_memset(Bruteforce_Context_Failures[Number], 0, sizeof(Bruteforce_Context_Failures[Number]));
    __builtin_memset(Bruteforce_Yaw_Shots[Number], 0, sizeof(Bruteforce_Yaw_Shots[Number]));
    __builtin_memset(Bruteforce_Yaw_Hits[Number], 0, sizeof(Bruteforce_Yaw_Hits[Number]));
    __builtin_memset(Bruteforce_Yaw_Failures[Number], 0, sizeof(Bruteforce_Yaw_Failures[Number]));
	auto* Entry = Forget_Memory ? Bruteforce_Memory_Find(Bruteforce_Slot_Name[Number], 0) : nullptr;
	if (Entry != nullptr)
	{
		__builtin_memset(Entry->Angle_Shots, 0, sizeof(Entry->Angle_Shots));
		__builtin_memset(Entry->Angle_Head_Hits, 0, sizeof(Entry->Angle_Head_Hits));
		__builtin_memset(Entry->Context_Shots, 0, sizeof(Entry->Context_Shots));
		__builtin_memset(Entry->Context_Head_Hits, 0, sizeof(Entry->Context_Head_Hits));
	}
	__builtin_memset(Bruteforce_Angle_Shots[Number], 0, sizeof(Bruteforce_Angle_Shots[Number]));
	__builtin_memset(Bruteforce_Angle_Head_Hits[Number], 0, sizeof(Bruteforce_Angle_Head_Hits[Number]));
	__builtin_memset(Bruteforce_Context_Shots[Number], 0, sizeof(Bruteforce_Context_Shots[Number]));
	__builtin_memset(Bruteforce_Context_Head_Hits[Number], 0, sizeof(Bruteforce_Context_Head_Hits[Number]));
	__builtin_memset(Bruteforce_Extrap_Shots[Number], 0, sizeof(Bruteforce_Extrap_Shots[Number]));
    __builtin_memset(Bruteforce_Extrap_Attempts[Number], 0, sizeof(Bruteforce_Extrap_Attempts[Number]));
    Bruteforce_Extrap_Last_Trial[Number] = 0; Bruteforce_Extrap_Trial_Seen[Number] = false;
	__builtin_memset(Bruteforce_Extrap_Hits[Number], 0, sizeof(Bruteforce_Extrap_Hits[Number]));
	__builtin_memset(Bruteforce_Extrap_Pitch_Shots[Number], 0, sizeof(Bruteforce_Extrap_Pitch_Shots[Number]));
	__builtin_memset(Bruteforce_Extrap_Pitch_Hits[Number], 0, sizeof(Bruteforce_Extrap_Pitch_Hits[Number]));
	Bruteforce_Extrap_Index[Number] = 0;
	Bruteforce_Slot_Name[Number][0] = 0;
	Bruteforce_Shot_Index[Number] = 0;
	Aim_Height_Learner.Reset(Number);
}

void Pitch_Memory_Restore(__int32 Player_Number, const char* Name);

// Every command for every enemy in the target list (Copy_Command.hpp): make sure the slot holds this player's counters

void Bruteforce_Bind_Name(__int32 Player_Number)
{
	if (Player_Number <= 0 || Player_Number >= 65)
	{
		return;
	}

	// IVEngineClient::GetPlayerInfo (the name is the first 32 bytes), as Get_Priorities and the statistics read it

	using Get_Name_Type = void(__thiscall*)(void* Engine, __int32 Number, char* Name);

	char Information[132] = { };

	Get_Name_Type(537018208)((void*)540435380, Player_Number, Information);

	Information[31] = 0;

	if (Information[0] == 0 || __builtin_strncmp(Information, Bruteforce_Slot_Name[Player_Number], 32) == 0)
	{
		return;
	}

	// Someone else had this slot: keep his counters under his name

	Bruteforce_Memory_Store(Player_Number);
	Lag_Records_Reset_Validation(Player_Number);

	__builtin_memset(Bruteforce_Slot_Name[Player_Number], 0, sizeof(Bruteforce_Slot_Name[Player_Number]));

	__builtin_strncpy(Bruteforce_Slot_Name[Player_Number], Information, 31);

	// r10: his remembered fake-pitch arm (Pitch_Memory, below)

	Pitch_Memory_Restore(Player_Number, Information);
	__builtin_memset(Bruteforce_Context_Failures[Player_Number], 0, sizeof(Bruteforce_Context_Failures[Player_Number]));
    __builtin_memset(Bruteforce_Yaw_Shots[Player_Number], 0, sizeof(Bruteforce_Yaw_Shots[Player_Number]));
    __builtin_memset(Bruteforce_Yaw_Hits[Player_Number], 0, sizeof(Bruteforce_Yaw_Hits[Player_Number]));
    __builtin_memset(Bruteforce_Yaw_Failures[Player_Number], 0, sizeof(Bruteforce_Yaw_Failures[Player_Number]));

	Bruteforce_Memory_Structure* Entry = Bruteforce_Memory_Find(Information, 0);

	if (Entry == nullptr)
	{
		__builtin_memset(Bruteforce_Angle_Shots[Player_Number], 0, sizeof(Bruteforce_Angle_Shots[Player_Number]));

		__builtin_memset(Bruteforce_Angle_Head_Hits[Player_Number], 0, sizeof(Bruteforce_Angle_Head_Hits[Player_Number]));

		__builtin_memset(Bruteforce_Context_Shots[Player_Number], 0, sizeof(Bruteforce_Context_Shots[Player_Number]));

		__builtin_memset(Bruteforce_Context_Head_Hits[Player_Number], 0, sizeof(Bruteforce_Context_Head_Hits[Player_Number]));

		return;
	}

	__builtin_memcpy(Bruteforce_Angle_Shots[Player_Number], Entry->Angle_Shots, sizeof(Entry->Angle_Shots));

	__builtin_memcpy(Bruteforce_Angle_Head_Hits[Player_Number], Entry->Angle_Head_Hits, sizeof(Entry->Angle_Head_Hits));

	__builtin_memcpy(Bruteforce_Context_Shots[Player_Number], Entry->Context_Shots, sizeof(Entry->Context_Shots));

	__builtin_memcpy(Bruteforce_Context_Head_Hits[Player_Number], Entry->Context_Head_Hits, sizeof(Entry->Context_Head_Hits));

	Bruteforce_Extrap_Index[Player_Number] = Bruteforce_Next_Extrapolated(Player_Number, 0, 1);

	Bruteforce_Memory_Clock += 1;

	Entry->Last_Used = Bruteforce_Memory_Clock;

	// Start at his best angle (all angles considered, the current one included), not the list's first

	float Shots = 0.f;

	float Heads = 0.f;

	for (__int32 Index = 0; Index != Bruteforce_Maximum_Angles; Index += 1)
	{
		Shots += Entry->Angle_Shots[Index];

		Heads += Entry->Angle_Head_Hits[Index];
	}

	Player_Data_Structure* Player_Data = &Players_Data[Player_Number];

	if (Interface_Bruteforce_Adaptive.Integer == 1 && Player_Data->Memory_Tolerance == 0 && Bruteforce_Angles_Count >= 3 && Bruteforce_Angles_Count <= Bruteforce_Maximum_Angles)
	{
		Player_Data->Shots_Fired = Bruteforce_Next_Angle(Player_Number, Bruteforce_Angles_Count - 1, 1);
	}

	Statistics_Log("RESOLVER MEMORY -> #%d %s: %.0f head-aimed shots remembered (%.0f head hits), starting at angle %.0f", Player_Number, Information, Shots, Heads, Bruteforce_Angles[Player_Data->Shots_Fired % Bruteforce_Angles_Count]);
}

// On disk: Compitator_Ware_Resolver.bin next to the .cpl (header, then the entries as they are in memory)

struct Bruteforce_Memory_File_Header
{
	unsigned __int32 Magic;

	__int32 Version;

	__int32 Maximum_Angles;

	__int32 Contexts;

	__int32 Count;

	char Angles_Text[256];
};

constexpr unsigned __int32 Bruteforce_Memory_Magic = 0x31524D57;

__int8 Bruteforce_Memory_Path(wchar_t* Path, DWORD Size)
{
	HMODULE Module = nullptr;

	if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (wchar_t*)&Bruteforce_Memory_Path, &Module) == 0)
	{
		return 0;
	}

	DWORD Length = GetModuleFileNameW(Module, Path, Size);

	if (Length == 0 || Length >= Size)
	{
		return 0;
	}

	wchar_t* Separator = wcsrchr(Path, L'\\');

	if (Separator == nullptr)
	{
		return 0;
	}

	Separator[1] = 0;

	return wcsncat_s(Path, Size, L"Compitator_Ware_Resolver.bin", _TRUNCATE) == 0;
}

void Bruteforce_Memory_Save_File()
{
	Bruteforce_Memory_Store_All();

	if (Bruteforce_Memory_Count == 0)
	{
		return;
	}

	wchar_t Path[MAX_PATH];

	if (Bruteforce_Memory_Path(Path, MAX_PATH) == 0)
	{
		return;
	}

	Bruteforce_Memory_File_Header Header = { Bruteforce_Memory_Magic, 1, Bruteforce_Maximum_Angles, Bruteforce_Contexts, Bruteforce_Memory_Count };

	__builtin_memcpy(Header.Angles_Text, Bruteforce_Angles_Text, sizeof(Header.Angles_Text));

	if (!Write_Binary_Snapshot(Path, &Header, sizeof(Header), Bruteforce_Memory,
		sizeof(Bruteforce_Memory_Structure) * Bruteforce_Memory_Count))
	{
		Statistics_Log("RESOLVER MEMORY -> could not save snapshot");
	}
}

void Bruteforce_Memory_Load_File()
{
	wchar_t Path[MAX_PATH];

	if (Bruteforce_Memory_Path(Path, MAX_PATH) == 0)
	{
		return;
	}

	HANDLE File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

	if (File == INVALID_HANDLE_VALUE)
	{
		return;
	}

	Bruteforce_Memory_File_Header Header = { };

	DWORD Read = 0;

	if (ReadFile(File, &Header, sizeof(Header), &Read, nullptr) != 0 && Read == sizeof(Header))
	{
		Header.Angles_Text[sizeof(Header.Angles_Text) - 1] = 0;

		// Made by this build's layout and with the same angle list: the indices mean the same angles

		if (Header.Magic == Bruteforce_Memory_Magic && Header.Version == 1 && Header.Maximum_Angles == Bruteforce_Maximum_Angles && Header.Contexts == Bruteforce_Contexts && Header.Count > 0 && Header.Count <= Bruteforce_Memory_Size && __builtin_strcmp(Header.Angles_Text, Bruteforce_Angles_Text) == 0)
		{
			DWORD Wanted = sizeof(Bruteforce_Memory_Structure) * Header.Count;

			if (ReadFile(File, Bruteforce_Memory, Wanted, &Read, nullptr) != 0 && Read == Wanted)
			{
				Bruteforce_Memory_Count = Header.Count;

				for (__int32 Index = 0; Index != Bruteforce_Memory_Count; Index += 1)
				{
					Bruteforce_Memory[Index].Name[sizeof(Bruteforce_Memory[Index].Name) - 1] = 0;

					Bruteforce_Memory_Clock = max(Bruteforce_Memory_Clock, Bruteforce_Memory[Index].Last_Used);
				}

				wprintf(L"[ + ] Resolver memory -> %d players from Compitator_Ware_Resolver.bin\n", Bruteforce_Memory_Count);
			}
		}
	}

	CloseHandle(File);
}

// ---------------------------------------------------------------------------------------------------------------
// r10 (Pitch_Memory): an enemy's fake-pitch arm by name (Update_Animation.hpp pitch arms). wd40 and Kaise send 179.91
// and their head was not where pitch 90 puts it; the learned arm was gone at every new game (and before r9 at every
// round). Kept: the slot of a network value no real pitch has (90-270) that switched arm or has hits, stored whenever
// the learner counts a hit and written to Compitator_Ware_Pitch.bin next to the resolver memory.
// ---------------------------------------------------------------------------------------------------------------

struct Pitch_Memory_Structure
{
	char Name[32];

	unsigned __int32 Last_Used;

	float Key;

	__int32 Arm;

	float Heads;

	float Bodies;
};

constexpr __int32 Pitch_Memory_Size = 64;

Pitch_Memory_Structure Pitch_Memory[Pitch_Memory_Size];

__int32 Pitch_Memory_Count;

unsigned __int32 Pitch_Memory_Clock;

__int8 Pitch_Memory_Loaded;

float Pitch_Arm_Candidate(float Network_Pitch, __int32 Arm);

void Pitch_Memory_Load_File();

void Pitch_Memory_Ensure_Loaded()
{
	if (Pitch_Memory_Loaded == 0)
	{
		Pitch_Memory_Loaded = 1;

		Pitch_Memory_Load_File();
	}
}

Pitch_Memory_Structure* Pitch_Memory_Find(const char* Name, __int8 Create)
{
	for (__int32 Index = 0; Index != Pitch_Memory_Count; Index += 1)
	{
		if (__builtin_strncmp(Pitch_Memory[Index].Name, Name, sizeof(Pitch_Memory[Index].Name)) == 0)
		{
			return &Pitch_Memory[Index];
		}
	}

	if (Create == 0)
	{
		return nullptr;
	}

	Pitch_Memory_Structure* Entry = &Pitch_Memory[0];

	if (Pitch_Memory_Count != Pitch_Memory_Size)
	{
		Entry = &Pitch_Memory[Pitch_Memory_Count];

		Pitch_Memory_Count += 1;
	}
	else
	{
		for (__int32 Index = 1; Index != Pitch_Memory_Size; Index += 1)
		{
			if (Pitch_Memory[Index].Last_Used < Entry->Last_Used)
			{
				Entry = &Pitch_Memory[Index];
			}
		}
	}

	__builtin_memset(Entry, 0, sizeof(Pitch_Memory_Structure));

	__builtin_strncpy(Entry->Name, Name, sizeof(Entry->Name) - 1);

	return Entry;
}

// His slots -> memory, under the name the slot belongs to (Pitch_Arm_Learn, after every counted hit)

void Pitch_Memory_Store(__int32 Player_Number)
{
	if (Interface_Pitch_Memory.Integer != 1 || Player_Number <= 0 || Player_Number >= 65 || Bruteforce_Slot_Name[Player_Number][0] == 0)
	{
		return;
	}

	Player_Data_Structure* Player_Data = &Players_Data[Player_Number];

	__int32 Best = -1;

	for (__int32 Index = 0; Index != 4; Index += 1)
	{
		const float Key = Player_Data->Pitch_Slot_Key[Index];

		const float Evidence = Player_Data->Pitch_Slot_Heads[Index] + Player_Data->Pitch_Slot_Bodies[Index];

		const __int8 Switched = Player_Data->Pitch_Slot_Arm[Index] != 0;

		const bool Fake_Range = Key > 90.f && Key < 270.f;
		const bool Save_Allowed = Interface_Pitch_Arm_Decay.Integer == 1 ? (Switched != 0 || (Fake_Range && Evidence > 0.f) || Evidence >= 2.f) : (Fake_Range && (Switched != 0 || Evidence > 0.f));

		if (Player_Data->Pitch_Slot_Seen[Index] == 0 || !Save_Allowed)
		{
			continue;
		}

		if (Best != -1)
		{
			const __int8 Best_Switched = Player_Data->Pitch_Slot_Arm[Best] != 0;

			const float Best_Evidence = Player_Data->Pitch_Slot_Heads[Best] + Player_Data->Pitch_Slot_Bodies[Best];

			if (Switched < Best_Switched || (Switched == Best_Switched && Evidence <= Best_Evidence))
			{
				continue;
			}
		}

		Best = Index;
	}

	if (Best == -1)
	{
		return;
	}

	Pitch_Memory_Ensure_Loaded();

	Pitch_Memory_Structure* Entry = Pitch_Memory_Find(Bruteforce_Slot_Name[Player_Number], 1);

	Entry->Key = Player_Data->Pitch_Slot_Key[Best];

	Entry->Arm = Player_Data->Pitch_Slot_Arm[Best];

	Entry->Heads = Player_Data->Pitch_Slot_Heads[Best];

	Entry->Bodies = Player_Data->Pitch_Slot_Bodies[Best];

	Pitch_Memory_Clock += 1;

	Entry->Last_Used = Pitch_Memory_Clock;
}

// Memory -> his slots, when a slot gets a name (Bruteforce_Bind_Name)

void Pitch_Memory_Restore(__int32 Player_Number, const char* Name)
{
	if (Interface_Pitch_Memory.Integer != 1 || Player_Number <= 0 || Player_Number >= 65 || Name[0] == 0)
	{
		return;
	}

	Pitch_Memory_Ensure_Loaded();

	Pitch_Memory_Structure* Entry = Pitch_Memory_Find(Name, 0);

	if (Entry == nullptr)
	{
		return;
	}

	Player_Data_Structure* Player_Data = &Players_Data[Player_Number];

	__int32 Slot = -1;

	for (__int32 Index = 0; Index != 4; Index += 1)
	{
		if (Player_Data->Pitch_Slot_Seen[Index] != 0 && Pitch_Family_Matches(Player_Data->Pitch_Slot_Key[Index], Entry->Key))
		{
			Slot = Index;
		}
	}

	if (Slot == -1)
	{
		Slot = Pitch_Slot_Replace(Player_Data->Pitch_Slot_Seen, Player_Data->Pitch_Slot_Arm, Player_Data->Pitch_Slot_Heads, Player_Data->Pitch_Slot_Bodies, 4, true);
	}

	Player_Data->Pitch_Slot_Clock += 1;

	Player_Data->Pitch_Slot_Key[Slot] = Entry->Key;

	Player_Data->Pitch_Slot_Arm[Slot] = Entry->Arm;

	float Restored_Heads = Entry->Heads;
	float Restored_Bodies = Entry->Bodies;
	if (Pitch_Evidence_Bound(Restored_Heads, Restored_Bodies))
	{
        Statistics_Log("PITCH PRIOR -> #%d | stored %.2f head / %.2f body | effective %.2f head / %.2f body | eight-result budget, remembered arm retained",
            Player_Number, Entry->Heads, Entry->Bodies, Restored_Heads, Restored_Bodies);
	}

	Player_Data->Pitch_Slot_Heads[Slot] = Restored_Heads;

	Player_Data->Pitch_Slot_Bodies[Slot] = Restored_Bodies;

	Player_Data->Pitch_Slot_Seen[Slot] = Player_Data->Pitch_Slot_Clock;

	Pitch_Memory_Clock += 1;

	Entry->Last_Used = Pitch_Memory_Clock;

	Statistics_Log("PITCH MEMORY -> #%d %s: network pitch %.2f starts at %.0f (%.0f head / %.0f chest-stomach hits remembered)", Player_Number, Name, Entry->Key, Pitch_Arm_Candidate(Entry->Key, Entry->Arm), Entry->Heads, Entry->Bodies);
}

struct Pitch_Memory_File_Header
{
	unsigned __int32 Magic;

	__int32 Version;

	__int32 Count;
};

constexpr unsigned __int32 Pitch_Memory_Magic = 0x314D5057;

__int8 Pitch_Memory_Path(wchar_t* Path, DWORD Size)
{
	if (Bruteforce_Memory_Path(Path, Size) == 0)
	{
		return 0;
	}

	wchar_t* Separator = wcsrchr(Path, L'\\');

	if (Separator == nullptr)
	{
		return 0;
	}

	Separator[1] = 0;

	return wcsncat_s(Path, Size, L"Compitator_Ware_Pitch.bin", _TRUNCATE) == 0;
}

void Pitch_Memory_Save_File()
{
	if (Pitch_Memory_Count == 0)
	{
		return;
	}

	wchar_t Path[MAX_PATH];

	if (Pitch_Memory_Path(Path, MAX_PATH) == 0)
	{
		return;
	}

	Pitch_Memory_File_Header Header = { Pitch_Memory_Magic, 1, Pitch_Memory_Count };
	if (!Write_Binary_Snapshot(Path, &Header, sizeof(Header), Pitch_Memory,
		sizeof(Pitch_Memory_Structure) * Pitch_Memory_Count))
	{
		Statistics_Log("PITCH MEMORY -> could not save snapshot");
	}
}

void Pitch_Memory_Load_File()
{
	wchar_t Path[MAX_PATH];

	if (Pitch_Memory_Path(Path, MAX_PATH) == 0)
	{
		return;
	}

	HANDLE File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

	if (File == INVALID_HANDLE_VALUE)
	{
		return;
	}

	Pitch_Memory_File_Header Header = { };

	DWORD Read = 0;

	if (ReadFile(File, &Header, sizeof(Header), &Read, nullptr) != 0 && Read == sizeof(Header)
		&& Header.Magic == Pitch_Memory_Magic && Header.Version == 1 && Header.Count > 0 && Header.Count <= Pitch_Memory_Size)
	{
		DWORD Wanted = sizeof(Pitch_Memory_Structure) * Header.Count;

		if (ReadFile(File, Pitch_Memory, Wanted, &Read, nullptr) != 0 && Read == Wanted)
		{
			Pitch_Memory_Count = Header.Count;

			for (__int32 Index = 0; Index != Pitch_Memory_Count; Index += 1)
			{
				Pitch_Memory[Index].Name[sizeof(Pitch_Memory[Index].Name) - 1] = 0;

				if (Pitch_Memory[Index].Arm < 0 || Pitch_Memory[Index].Arm > 2)
				{
					Pitch_Memory[Index].Arm = 0;
				}

				Pitch_Memory_Clock = max(Pitch_Memory_Clock, Pitch_Memory[Index].Last_Used);
			}

			wprintf(L"[ + ] Pitch memory -> %d players from Compitator_Ware_Pitch.bin\n", Pitch_Memory_Count);
		}
	}

	CloseHandle(File);
}
