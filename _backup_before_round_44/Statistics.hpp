// Shot / anti-aim statistics.
// Every event is written to Whitemagic_Log.txt next to Whitemagic.cpl (if Statistics_Log is 1).
// "Get_Statistics" prints the summary to the console and the log, "Reset_Statistics" clears it.

// Defined later in Extended_Interface.hpp (logged with my state)

extern Interface_Structure Interface_Angle_X;

extern Interface_Structure Interface_Angle_Y;

struct Statistics_Resolver_Structure
{
	float Angle;

	__int8 Has_Angle;

	__int32 Shots;

	__int32 Unregistered;

	__int32 Misses;

	__int32 Head_Hits;

	__int32 Body_Hits;

	__int32 Kills;
};

struct Statistics_Anti_Aim_Structure
{
	float Angle;

	__int8 Has_Angle;

	__int8 State;

	__int32 Enemy_Shots;

	__int32 Hurts;

	__int32 Head_Hurts;

	__int32 Deaths;
};

struct Statistics_Shot_Structure
{
	__int8 Pending;

	__int32 Target;

	__int8 Body;

	__int8 Wall;

	float Predicted_Damage;

	float Angle;

	__int8 Has_Angle;

	__int8 Memorized;

	float Time;

	__int8 Impact;

	__int32 Hitgroup;

	__int8 Head;

	__int32 Damage;

	__int8 Killed;

	float Latency;

	float Interpolation;

	__int32 Backtrack;

	float Distance;

	__int8 Lethal;

	float Lethal_Damage;

	__int32 Target_Health;

	float Target_Pitch;

	__int8 Target_Pitch_Resolved;

	// Pitch arm in use when I fired (Update_Animation.hpp): 0 none, else the pitch written for him

	__int32 Target_Pitch_Arm;

	float Target_Pitch_Used;

	// Target's last simulation update when I fired (Post_Data_Update): choked commands and distance moved

	__int32 Target_Choked_Ticks;

	float Target_Update_Distance;

	__int32 Target_Movement_Context;

	// Target_On_Simulation 3: fired at his last record, between updates (0 = on a fresh update)

	__int8 Stale;

	// Extrapolate: fired at where he should be when the shot arrives (he broke lag compensation), Lead seconds ahead

	__int8 Extrapolated;

	float Lead;

	float Extrapolation_Similarity;

	// My own movement when I fired (log: at an average speed over 600 u/s only 2 of 41 shots hit)

	float My_Speed;

	__int8 My_Air;

	// A manual shot was fired while this shot's result was unknown: its bullet_impact / player_hurt events can't be
	// told apart from this one's, so the shot is logged as UNKNOWN and left out of every counter
	__int8 Ambiguous;

	// Bruteforce index of the resolver angle this shot used (-1: none). When its head hit arrives the resolver goes
	// back to this angle; with several shots in flight (Wait_For_Impact 0) the last shot's index would be the wrong one.

	__int32 Angle_Index;

	// Real_Time when it was fired, and when its first event (impact, hurt) arrived

	float Fire_Real_Time;

	float Event_Real_Time;

	// Lag records (Lag_Records.hpp): chosen by the record scan, how many of his updates older than the newest one,
	// whether he fired in that update, and how many resolver angles the aim point hits the head for (of how many)

	__int8 Record_Path;

	__int32 Record_Age;

	__int8 Shot_Record;

	__int8 Safe_Covered;

	__int8 Safe_Total;

	// The resolver angle came from a hint instead of the bruteforce: 1 = he doesn't choke, so his feet follow his eyes

	__int8 Override;

	// The bullet's ray (my eye, normalized real bullet direction): each bullet_impact is given to the shot whose ray it
	// lies on. Log 23:42 / 23:51: two of my bullets' events often arrive in the same frame (AK hits of 52-61 and
	// 129-139 damage are two bullets summed), and crediting a whole frame to the oldest shot left the other one
	// "unregistered" although the server had run it.

	float Eye[3];

	float Direction[3];

	__int8 Has_Ray;

	// Distance along the ray of this shot's farthest impact so far (a bullet's impacts go away from the eye: each
	// penetration starts where the last one ended, so a nearer one on the same ray is the next bullet)

	float Last_Along;

	// Unique number, so an event can name its shot while the queue moves

	__int32 Serial;

	// Fire gate (Statistics_Fire_Ready): ticks between the moment the weapon was ready (plus the learned margin) and
	// this shot. 0 = fired on the first tick allowed.

	__int32 Fire_Slack_Ticks;
};

// Wait_For_Impact 0: shots fired while an earlier one still waits for its result. Statistics_Shot is the oldest one,
// the one the next events belong to; these follow in the order they were fired.

constexpr __int32 Statistics_Queue_Size = 8;

Statistics_Shot_Structure Statistics_Shot_Queue[Statistics_Queue_Size];

__int32 Statistics_Queue_Count;

// Time from firing to the shot's first event, averaged over registered shots (one ping plus the choke before the
// shot went out), and its average deviation. A shot with no event is declared unregistered only once it is overdue
// (Statistics_Overdue_Delay) or a later shot's events have arrived. 0 = nothing measured yet.

float Statistics_Event_Delay;

float Statistics_Event_Delay_Deviation;

// Shot serials, the shot the last event of this frame went to (a player_hurt follows its bullet's bullet_impact,
// a player_death its player_hurt), and impacts that lay on no pending shot's ray (not credited to anything)

__int32 Statistics_Next_Serial;

__int32 Statistics_Last_Event_Serial;

float Statistics_Last_Event_Real_Time;

__int32 Statistics_Unmatched_Impacts;

// Self-check of the ray matching: if most of my impacts lie on no pending shot's ray (my eye or direction is wrong),
// it turns off for the session and every shot takes any impact again (Statistics_On_Ray), logged SHOT EVENTS

__int32 Statistics_Matched_Impacts;

__int8 Statistics_Ray_Off;

// Fire gate (Copy_Command.hpp, Statistics_Fire_Ready). The server fires a shot only if the weapon's next-attack time
// is <= its clock for that command, which is my tickbase (m_nTickBase, +0xE08) times the tick interval, not the
// client's curtime. Statistics_Server_Time is that clock for the command being built.

float Statistics_Server_Time;

// 1: m_nTickBase looked wrong (over 2 s from curtime), the gate uses curtime as before

__int8 Statistics_Server_Time_Fallback;

// Tickbase time of my last shot: until prediction has run it, the weapon still shows the next-attack time from
// before it, and a second shot would go out too early (several commands in one frame, e.g. the 60-118 ms frames of
// the 23:46-23:50 log)

float Statistics_Last_Shot_Server_Time;

// Ticks added to the weapon's next-attack time before firing, learned (Statistics_Fire_Learn), 1-3.
//
// Twenty-seventh round: it starts at 1 and never goes under Statistics_Fire_Margin_Floor. Log 23:05: with margin 0
// every shot fired on the first tick allowed went unregistered (30 of 30, measured twice), 37% and 40% of all shots
// in those two periods (44 of 120, 38 of 94); with margin 1 it was 6% and 7% (7 of 115, 4 of 54), with 2 4% (2 of
// 51). The learner found that both times, and both times stepped back to 0 once the first-tick shots at margin 1
// were "no worse" than the late ones, which they are exactly because of the margin. The tickbase read here is one
// tick ahead of what the server has for the command (FIRE CLOCK: 10 ms ahead of curtime in every session).

__int32 Statistics_Fire_Margin_Ticks = 1;

// The lowest margin the learner may go back to: 1, and above any margin that lost more than half of its first-tick
// shots this session

__int32 Statistics_Fire_Margin_Floor = 1;

// Slack of the shot being fired (set by Statistics_Fire_Ready, copied by Statistics_Record_Shot)

__int32 Statistics_Fire_Slack_Ticks;

// Commands held back because prediction hadn't run my last shot yet, and the tickbase-curtime offset, for the log

__int32 Statistics_Fire_Held;

double Statistics_Clock_Offset_Sum;

__int32 Statistics_Clock_Offset_Count;

// Unregistered shots fired on the first tick allowed [0] against those fired 5+ ticks after the weapon was ready [1]
// (a server timing problem can't touch those): shots and unregistered

float Statistics_Fire_Shots[2];

float Statistics_Fire_Unregistered[2];

Statistics_Resolver_Structure Statistics_Resolver[128];

__int32 Statistics_Resolver_Count;

Statistics_Anti_Aim_Structure Statistics_Anti_Aim[128];

__int32 Statistics_Anti_Aim_Count;

Statistics_Shot_Structure Statistics_Shot;

// My registered shots by how many commands the target choked before his last update, head [0] and body [1] apart

struct Statistics_Choke_Structure
{
	__int32 Shots[2];

	__int32 Hits[2];
};

const char* Statistics_Choke_Names[5] = { "0", "1-3", "4-9", "10-15", "16+" };

Statistics_Choke_Structure Statistics_Choke[5];

// Registered shots on a fresh update [0] or on his last record between updates [1] (Target_On_Simulation 3)

// [2]: extrapolated shots (Extrapolate)

__int32 Statistics_Record_Shots[3];

__int32 Statistics_Record_Hits[3];

// Record scan (Lag_Records.hpp), registered shots and head hits: [0] his newest update, [1] an older one, [2] an update
// he fired in; safe point [0] the point misses the head for some resolver angles, [1] it hits it for all of them

__int32 Statistics_Lag_Shots[3];

__int32 Statistics_Lag_Head_Hits[3];

__int32 Statistics_Safe_Shots[2];

__int32 Statistics_Safe_Head_Hits[2];

__int32 Statistics_Override_Shots;

__int32 Statistics_Override_Head_Hits;

__int32 Statistics_Miss_Reasons[5];

// My hitbox test (Lag_Records.hpp) against the game's own trace, on his newest update with the angle the game shows:
// both should name the same hitgroup. A low share means the record math is off and Backtrack / Safe_Point should go.

__int32 Statistics_Hitbox_Checks;

__int32 Statistics_Hitbox_Agree;

__int32 Statistics_Choke_Bucket(__int32 Choked_Ticks)
{
	if (Choked_Ticks <= 0)
	{
		return 0;
	}

	if (Choked_Ticks <= 3)
	{
		return 1;
	}

	if (Choked_Ticks <= 9)
	{
		return 2;
	}

	if (Choked_Ticks <= 15)
	{
		return 3;
	}

	return 4;
}

__int8 Statistics_Last_Hurt_Has_Angle;

__int8 Statistics_Last_Hurt_State;

float Statistics_Last_Hurt_Angle;

FILE* Statistics_File;

__int8 Statistics_File_Failed;

const char* Statistics_Hitgroup_Name(__int32 Hitgroup)
{
	switch (Hitgroup)
	{
		case 1: return "head";

		case 2: return "chest";

		case 3: return "stomach";

		case 4: return "left arm";

		case 5: return "right arm";

		case 6: return "left leg";

		case 7: return "right leg";

		default: return "generic";
	}
}

void Statistics_Get_Name(__int32 Number, char* Name)
{
	Name[0] = 0;

	if (Number > 0)
	{
		if (Number < 65)
		{
			using Get_Name_Type = void(__thiscall*)(void* Engine, __int32 Number, char* Name);

			Get_Name_Type(537018208)((void*)540435380, Number, Name);
		}
	}
}

void Statistics_Format_Angle(char* Text, __int32 Size, __int8 Has_Angle, float Angle)
{
	if (Has_Angle == 1)
	{
		snprintf(Text, Size, "%.1f", Angle);
	}
	else
	{
		snprintf(Text, Size, "none");
	}
}

FILE* Statistics_Get_File()
{
	if (Statistics_File == nullptr)
	{
		if (Statistics_File_Failed == 0)
		{
			HMODULE Module;

			GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (wchar_t*)&Statistics_Get_File, &Module);

			wchar_t Path[MAX_PATH];

			GetModuleFileNameW(Module, Path, MAX_PATH);

			wchar_t* Separator = wcsrchr(Path, L'\\');

			if (Separator != nullptr)
			{
				Separator[1] = 0;
			}

			wcsncat(Path, L"Whitemagic_Log.txt", MAX_PATH - wcslen(Path) - 1);

			Statistics_File = _wfopen(Path, L"a");

			if (Statistics_File == nullptr)
			{
				Statistics_File_Failed = 1;

				wprintf(L"[ - ] Statistics -> cannot open %ls\n", Path);
			}
			else
			{
				wprintf(L"[ + ] Statistics -> %ls\n", Path);

				SYSTEMTIME Clock;

				GetLocalTime(&Clock);

				fprintf(Statistics_File, "\n==================== Session %04d-%02d-%02d %02d:%02d:%02d ====================\n", Clock.wYear, Clock.wMonth, Clock.wDay, Clock.wHour, Clock.wMinute, Clock.wSecond);

				fflush(Statistics_File);
			}
		}
	}

	return Statistics_File;
}

// One timestamped line in the log file

void Statistics_Log(const char* Format, ...)
{
	if (Interface_Statistics_Log.Integer == 0)
	{
		return;
	}

	FILE* File = Statistics_Get_File();

	if (File == nullptr)
	{
		return;
	}

	SYSTEMTIME Clock;

	GetLocalTime(&Clock);

	char Text[512];

	va_list Arguments;

	va_start(Arguments, Format);

	vsnprintf(Text, sizeof(Text), Format, Arguments);

	va_end(Arguments);

	fprintf(File, "[%02d:%02d:%02d] %s\n", Clock.wHour, Clock.wMinute, Clock.wSecond, Text);

	// Flushed at most once a second: a flush per line was a write to disk on the game thread for every PERF, PREDICT
	// and shot line. A game crash loses at most the last second; disconnect and unload flush (Statistics_Flush).

	static ULONGLONG Last_Flush;

	ULONGLONG Now = GetTickCount64();

	if (Now - Last_Flush >= 1000)
	{
		Last_Flush = Now;

		fflush(File);
	}
}

// Writes out what Statistics_Log still holds: on disconnect (Shutdown.hpp) and on unload (Entry_Point.cpp)

void Statistics_Flush()
{
	if (Statistics_File != nullptr)
	{
		// _nolock: on unload another thread may have been killed while holding the stream lock

		_fflush_nolock(Statistics_File);
	}
}

// One line in both the console and the log file (used for the summary)

void Statistics_Print(const char* Format, ...)
{
	char Text[512];

	va_list Arguments;

	va_start(Arguments, Format);

	vsnprintf(Text, sizeof(Text), Format, Arguments);

	va_end(Arguments);

	wprintf(L"[ ? ] %hs\n", Text);

	if (Interface_Statistics_Log.Integer == 1)
	{
		FILE* File = Statistics_Get_File();

		if (File != nullptr)
		{
			fprintf(File, "%s\n", Text);

			fflush(File);
		}
	}
}

Statistics_Resolver_Structure* Statistics_Find_Resolver(__int8 Has_Angle, float Angle)
{
	__int32 Number = 0;

	Traverse_Label:
	{
		if (Number != Statistics_Resolver_Count)
		{
			Statistics_Resolver_Structure* Entry = &Statistics_Resolver[Number];

			if (Entry->Has_Angle == Has_Angle)
			{
				if (Has_Angle == 0 || Entry->Angle == Angle)
				{
					return Entry;
				}
			}

			Number += 1;

			goto Traverse_Label;
		}
	}

	if (Statistics_Resolver_Count == sizeof(Statistics_Resolver) / sizeof(Statistics_Resolver_Structure))
	{
		return &Statistics_Resolver[Statistics_Resolver_Count - 1];
	}

	Statistics_Resolver_Structure* Entry = &Statistics_Resolver[Statistics_Resolver_Count];

	__builtin_memset(Entry, 0, sizeof(Statistics_Resolver_Structure));

	Entry->Has_Angle = Has_Angle;

	Entry->Angle = Angle;

	Statistics_Resolver_Count += 1;

	return Entry;
}

Statistics_Anti_Aim_Structure* Statistics_Find_Anti_Aim(__int8 Has_Angle, float Angle, __int8 State)
{
	__int32 Number = 0;

	Traverse_Label:
	{
		if (Number != Statistics_Anti_Aim_Count)
		{
			Statistics_Anti_Aim_Structure* Entry = &Statistics_Anti_Aim[Number];

			if (Entry->Has_Angle == Has_Angle)
			{
				if (Entry->State == State)
				{
					if (Has_Angle == 0 || Entry->Angle == Angle)
					{
						return Entry;
					}
				}
			}

			Number += 1;

			goto Traverse_Label;
		}
	}

	if (Statistics_Anti_Aim_Count == sizeof(Statistics_Anti_Aim) / sizeof(Statistics_Anti_Aim_Structure))
	{
		return &Statistics_Anti_Aim[Statistics_Anti_Aim_Count - 1];
	}

	Statistics_Anti_Aim_Structure* Entry = &Statistics_Anti_Aim[Statistics_Anti_Aim_Count];

	__builtin_memset(Entry, 0, sizeof(Statistics_Anti_Aim_Structure));

	Entry->Has_Angle = Has_Angle;

	Entry->Angle = Angle;

	Entry->State = State;

	Statistics_Anti_Aim_Count += 1;

	return Entry;
}

// Anti-aim angle currently in use ("off" when Anti_Bruteforce is 0)

__int8 Statistics_Anti_Aim_Has_Angle()
{
	return Interface_Anti_Bruteforce.Integer != 0;
}

// My last sent packet: if I moved more than 64 units since the previous one, the server cannot
// lag-compensate me (teleport condition), so enemies have to hit my current position instead of the one they saw

float Statistics_Last_Send_Distance;

__int32 Statistics_Last_Send_Choked;

__int32 Statistics_Sends;

__int32 Statistics_Sends_Broken;

void Statistics_On_Send(float* Origin, __int32 Choked)
{
	static float Previous_Origin[3];

	Statistics_Last_Send_Distance = __builtin_sqrtf(__builtin_powf(Origin[0] - Previous_Origin[0], 2.f) + __builtin_powf(Origin[1] - Previous_Origin[1], 2.f) + __builtin_powf(Origin[2] - Previous_Origin[2], 2.f));

	Statistics_Last_Send_Choked = Choked;

	Byte_Manager::Copy_Bytes(1, Previous_Origin, sizeof(Previous_Origin), Origin);

	Statistics_Sends += 1;

	Statistics_Sends_Broken += Statistics_Last_Send_Distance > 64.f;
}

// Enemy events about me (SHOT AT ME, HURT BY, KILLED BY) arrive about one round trip after he fired: they are
// logged and booked on the anti-aim state I had then (Anti_Aim_State_At, Statistics_Anti_Aim_Lag), not the state
// when the event arrived, which was often the next one.

float Statistics_Anti_Aim_Lag();

__int32 Statistics_Anti_Aim_Fired_State()
{
	return Anti_Aim_State_At(Statistics_Anti_Aim_Lag());
}

// 0 standing (on ground, under 5 u/s, so Micro_Move counts as standing), 1 moving on ground, 2 in air;
// plus 3 while Fake_Pitch had the real pitch up when he fired (so the anti-aim table shows pitch down and up apart)

__int8 Statistics_My_Move_State()
{
	void* Local_Player = *(void**)607867332;

	float* Velocity = (float*)((unsigned __int32)Local_Player + 224);

	__int8 Pitch_Up = 0;

	if (Interface_Angle_X.Floating_Point == 180.f)
	{
		Pitch_Up = Anti_Aim_Pitches() == 2 && Statistics_Anti_Aim_Fired_State() % 2 == 1;
	}

	if (*(void**)((unsigned __int32)Local_Player + 456) == INVALID_HANDLE_VALUE)
	{
		return 2 + 3 * Pitch_Up;
	}

	return (__builtin_hypotf(Velocity[0], Velocity[1]) >= 5.f) + 3 * Pitch_Up;
}

const char* Statistics_Move_State_Name(__int8 State)
{
	switch (State)
	{
		case 0: return "standing";

		case 1: return "moving";

		case 2: return "air";

		case 3: return "standing, pitch up";

		case 4: return "moving, pitch up";

		default: return "air, pitch up";
	}
}

void Pitch_Arm_Learn(__int32 Target, float Network_Pitch, __int32 Hitgroup);

__int32 Pitch_Arm_Current(Player_Data_Structure* Player_Data);

void Statistics_Format_My_State(char* Text, __int32 Size)
{
	void* Local_Player = *(void**)607867332;

	float* Velocity = (float*)((unsigned __int32)Local_Player + 224);

	__int8 On_Ground = *(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE;

	char Pose_Text[40] = "";

	if (Pose_Break_Active() == 1)
	{
		snprintf(Pose_Text, sizeof(Pose_Text), ", pose break %s", Pose_Break_Arm_Name(Pose_Break_Arm_At(Statistics_Anti_Aim_Lag())));
	}

	snprintf(Text, Size, "me: %s, speed %.0f, %s, last packet choked %d and moved %.0f units (lagcomp %s), aa pitch %.0f yaw %.0f%s%s%s", Statistics_Move_State_Name(Statistics_My_Move_State()), __builtin_hypotf(Velocity[0], Velocity[1]), On_Ground == 1 ? "on ground" : "in air", Statistics_Last_Send_Choked, Statistics_Last_Send_Distance, Statistics_Last_Send_Distance > 64.f ? "BROKEN" : "intact", Interface_Angle_X.Floating_Point, Interface_Angle_Y.Floating_Point, Anti_Aim_Freestand_Side == 0 ? "" : Anti_Aim_Freestand_Side == 1 ? ", freestanding left" : ", freestanding right", Pose_Text, Fake_Duck_Tag_At(Statistics_Anti_Aim_Lag()));
}

float Statistics_Anti_Aim_Angle()
{
	return Anti_Bruteforce_Angles[min(Statistics_Anti_Aim_Fired_State() / Anti_Aim_Pitches(), Anti_Bruteforce_Angles_Count - 1)];
}

// My shots: recorded when the aimbot fires, finalized on the next shot or after 1 second

// The result of my last aimbot shot, for the HUD (Menu.hpp)

char Statistics_Last_Result[96] = "none yet";

// Fire gate, called once per command (Copy_Command.hpp): my tickbase time for this command. Prediction runs once per
// frame, so a command built in the same frame as the one before finds the same tickbase: one tick is added per such
// command.

void Statistics_Fire_Clock_Update(void* Local_Player, Global_Variables_Structure* Global_Variables)
{
	static __int32 Last_Read;

	static __int32 Same_Frame_Commands;

	__int32 Read = *(__int32*)((unsigned __int32)Local_Player + 3592);

	if (Read == Last_Read)
	{
		Same_Frame_Commands = min(Same_Frame_Commands + 1, 64);
	}
	else
	{
		Same_Frame_Commands = 0;
	}

	Last_Read = Read;

	float Server_Time = (Read + Same_Frame_Commands) * Global_Variables->Interval_Per_Tick;

	float Offset = Server_Time - Global_Variables->Time;

	__int8 Fallback = Read <= 0 || __builtin_fabsf(Offset) > 2.f;

	if (Fallback != Statistics_Server_Time_Fallback)
	{
		Statistics_Server_Time_Fallback = Fallback;

		Statistics_Log("FIRE CLOCK -> %s (tickbase %d, %.0f ms from curtime)", Fallback == 1 ? "tickbase looks wrong, the fire gate uses curtime" : "the fire gate uses the tickbase again", Read, Offset * 1000.f);
	}

	if (Fallback == 1)
	{
		Statistics_Server_Time = Global_Variables->Time;

		return;
	}

	Statistics_Server_Time = Server_Time;

	Statistics_Clock_Offset_Sum += Offset;

	Statistics_Clock_Offset_Count += 1;

	if (Statistics_Clock_Offset_Count == 1000)
	{
		Statistics_Log("FIRE CLOCK -> tickbase time is %.0f ms %s curtime (1000 commands); the fire gate uses the tickbase, margin %d ticks", __builtin_fabsf((float)(Statistics_Clock_Offset_Sum / 1000.0)) * 1000.f, Statistics_Clock_Offset_Sum >= 0.0 ? "ahead of" : "behind", Statistics_Fire_Margin_Ticks);
	}
}

// 1 if the server will run a shot in this command: the player's and the weapon's next-attack times (both on the
// server's clock) plus the learned margin are reached, and prediction has run my last shot.

__int8 Statistics_Fire_Ready(void* Local_Player, void* Weapon, Global_Variables_Structure* Global_Variables)
{
	float Next_Player = *(float*)((unsigned __int32)Local_Player + 2544);

	float Next_Weapon = *(float*)((unsigned __int32)Weapon + 1720);

	float Ready_At = max(Next_Player, Next_Weapon) + Statistics_Fire_Margin_Ticks * Global_Variables->Interval_Per_Tick;

	if (Ready_At > Statistics_Server_Time)
	{
		return 0;
	}

	// The weapon still shows a next-attack time from before my last shot: prediction hasn't run that shot yet. Waits at
	// most 0.5 s (the server may never have run it, then nothing moves the time on).

	if (Statistics_Last_Shot_Server_Time != 0.f)
	{
		float Since = Statistics_Server_Time - Statistics_Last_Shot_Server_Time;

		if (Next_Weapon <= Statistics_Last_Shot_Server_Time && Since >= 0.f && Since < 0.5f)
		{
			Statistics_Fire_Held += 1;

			return 0;
		}
	}

	Statistics_Fire_Slack_Ticks = std::clamp((__int32)((Statistics_Server_Time - Ready_At) / Global_Variables->Interval_Per_Tick + 0.5f), 0, 1000);

	return 1;
}

// Self-correcting margin. If shots fired on the first allowed tick go unregistered clearly more often than shots fired
// when the weapon had long been ready, the server's clock is behind mine for some commands (its tickbase correction
// when my packets bunch up): fire one tick later. If they are no worse, try one tick less. 30 + 15 shots per decision.

void Statistics_Fire_Learn(__int32 Slack, __int8 Unregistered)
{
	__int32 Kind;

	if (Slack <= 0)
	{
		Kind = 0;
	}
	else if (Slack >= 5)
	{
		Kind = 1;
	}
	else
	{
		return;
	}

	Statistics_Fire_Shots[Kind] += 1.f;

	Statistics_Fire_Unregistered[Kind] += Unregistered;

	if (Statistics_Fire_Shots[0] < 30.f || Statistics_Fire_Shots[1] < 15.f)
	{
		return;
	}

	float Tight = Statistics_Fire_Unregistered[0] / Statistics_Fire_Shots[0];

	float Loose = Statistics_Fire_Unregistered[1] / Statistics_Fire_Shots[1];

	__int32 Margin = Statistics_Fire_Margin_Ticks;

	if (Tight > Loose * 1.5f + 0.08f && Margin < 3)
	{
		// A margin that loses most of its first-tick shots is wrong, not unlucky: never come back to it

		if (Tight > 0.5f)
		{
			Statistics_Fire_Margin_Floor = max(Statistics_Fire_Margin_Floor, Margin + 1);
		}

		Margin += 1;
	}
	else if (Tight <= Loose && Margin > Statistics_Fire_Margin_Floor)
	{
		Margin -= 1;
	}

	if (Margin != Statistics_Fire_Margin_Ticks)
	{
		Statistics_Log("FIRE GATE  -> margin %d -> %d ticks by itself: unregistered %.0f%% of %.0f shots fired on the first tick allowed, %.0f%% of %.0f fired 5+ ticks after the weapon was ready", Statistics_Fire_Margin_Ticks, Margin, Tight * 100.f, Statistics_Fire_Shots[0], Loose * 100.f, Statistics_Fire_Shots[1]);

		Statistics_Fire_Margin_Ticks = Margin;

		__builtin_memset(Statistics_Fire_Shots, 0, sizeof(Statistics_Fire_Shots));

		__builtin_memset(Statistics_Fire_Unregistered, 0, sizeof(Statistics_Fire_Unregistered));

		return;
	}

	if (Statistics_Fire_Shots[0] + Statistics_Fire_Shots[1] > 120.f)
	{
		for (__int32 Index = 0; Index != 2; Index += 1)
		{
			Statistics_Fire_Shots[Index] *= 0.5f;

			Statistics_Fire_Unregistered[Index] *= 0.5f;
		}
	}
}

const char* Statistics_Miss_Reason_Name(Boost_Combat_Policy::Miss_Reason Reason)
{
	switch (Reason)
	{
		case Boost_Combat_Policy::Miss_Prediction: return "prediction";
		case Boost_Combat_Policy::Miss_Record_Timing: return "record timing";
		case Boost_Combat_Policy::Miss_Penetration: return "penetration";
		case Boost_Combat_Policy::Miss_Resolver: return "resolver";
		default: return "geometry/spread";
	}
}

void Statistics_Finalize_Shot()
{
	if (Statistics_Shot.Pending == 0)
	{
		return;
	}

	Statistics_Shot.Pending = 0;

	if (Statistics_Shot.Ambiguous == 1)
	{
		char Ambiguous_Name[132];

		Statistics_Get_Name(Statistics_Shot.Target, Ambiguous_Name);

		Statistics_Log("MY SHOT    -> %s (#%d) | aim %s | UNKNOWN (manual shot fired before the result arrived, not counted)", Ambiguous_Name, Statistics_Shot.Target, Statistics_Shot.Body == 1 ? "BODY" : "head");

		return;
	}

	Statistics_Fire_Learn(Statistics_Shot.Fire_Slack_Ticks, Statistics_Shot.Impact == 0 && Statistics_Shot.Damage == 0);

	Statistics_Resolver_Structure* Entry = Statistics_Find_Resolver(Statistics_Shot.Has_Angle, Statistics_Shot.Angle);

	Entry->Shots += 1;

	Boost_Combat_Policy::Miss_Reason Miss_Reason = Boost_Combat_Policy::Classify_Miss(Statistics_Shot.Extrapolated,
		Statistics_Shot.Stale, Statistics_Shot.Record_Age, Statistics_Shot.Wall, Statistics_Shot.Record_Path,
		Statistics_Shot.Safe_Covered, Statistics_Shot.Safe_Total);

	// Bruteforce_Adaptive learns from every head-aim shot the server registered

	if (Statistics_Shot.Has_Angle == 1)
	{
		if (Statistics_Shot.Impact == 1 || Statistics_Shot.Damage != 0)
		{
			__int8 Head_Hit = Statistics_Shot.Damage != 0 && Statistics_Shot.Head == 1;

			// Prediction, stale-record and penetration failures say nothing about his real feet yaw. Previously these
			// poisoned the resolver table and made a good angle look bad.
			__int8 Resolver_Relevant = Head_Hit == 1 || Miss_Reason == Boost_Combat_Policy::Miss_Resolver || Miss_Reason == Boost_Combat_Policy::Miss_Unknown;

			if (Resolver_Relevant == 1)
			{
				Bruteforce_Learn(Statistics_Shot.Target, Statistics_Shot.Angle, Head_Hit, Statistics_Shot.Target_Choked_Ticks,
					Statistics_Shot.Target_Pitch, Statistics_Shot.Target_Movement_Context);

				Bruteforce_On_Result(Statistics_Shot.Target, Head_Hit);
			}
		}
	}

	char Result[96];

	if (Statistics_Shot.Damage != 0)
	{
		if (Statistics_Shot.Head == 1)
		{
			Entry->Head_Hits += 1;
		}
		else
		{
			Entry->Body_Hits += 1;
		}

		snprintf(Result, sizeof(Result), "HIT %s, %d dmg%s", Statistics_Shot.Head == 1 ? "head" : Statistics_Hitgroup_Name(Statistics_Shot.Hitgroup), Statistics_Shot.Damage, Statistics_Shot.Killed == 1 ? ", KILL" : "");
	}
	else
	{
		if (Statistics_Shot.Impact == 1)
		{
			Entry->Misses += 1;

			Statistics_Miss_Reasons[Miss_Reason] += 1;

			snprintf(Result, sizeof(Result), "MISS (%s)", Statistics_Miss_Reason_Name(Miss_Reason));
		}
		else
		{
			Entry->Unregistered += 1;

			snprintf(Result, sizeof(Result), "UNREGISTERED (no bullet impact from server)");

			// The server never ran it, so its bruteforce step tried nothing: give that angle another go. Only if no later
			// shot at him moved on from it (his last shot's angle is still this one) and nothing is memorized. Shots on
			// the no-choke hint never advanced the bruteforce.

			if (Interface_Wait_For_Impact.Integer == 0 && Statistics_Shot.Angle_Index >= 0 && Statistics_Shot.Override == 0)
			{
				if (Statistics_Shot.Target > 0 && Statistics_Shot.Target < 65 && Bruteforce_Angles_Count > 0)
				{
					Player_Data_Structure* Rollback_Data = &Players_Data[Statistics_Shot.Target];

					if (Rollback_Data->Memory_Tolerance == 0 && Bruteforce_Shot_Index[Statistics_Shot.Target] == Statistics_Shot.Angle_Index)
					{
						Rollback_Data->Shots_Fired = Statistics_Shot.Angle_Index % Bruteforce_Angles_Count;
					}
				}
			}
		}
	}

	Entry->Kills += Statistics_Shot.Killed;

	snprintf(Statistics_Last_Result, sizeof(Statistics_Last_Result), "%s", Result);

	// Body_Aim 2 switches to the body after Body_Aim_Misses head misses on this target

	if (Statistics_Shot.Target > 0)
	{
		if (Statistics_Shot.Target < 65)
		{
			Player_Data_Structure* Player_Data = &Players_Data[Statistics_Shot.Target];

			// Body_Aim 3 learns from shots the server registered at a record

			if (Statistics_Shot.Extrapolated == 0)
			{
				if (Statistics_Shot.Impact == 1 || Statistics_Shot.Damage != 0)
				{
					float Taken = (float)min(Statistics_Shot.Damage, Statistics_Shot.Target_Health <= 0 ? 100 : Statistics_Shot.Target_Health);

					if (Statistics_Shot.Body == 1)
					{
						Player_Data->Aim_Body_Shots += 1.f;

						Player_Data->Aim_Body_Damage += Taken;
					}
					else
					{
						Player_Data->Aim_Head_Shots += 1.f;

						Player_Data->Aim_Head_Damage += Taken;
					}

					// He changes settings too: old results fade once 30 shots are on record

					if (Player_Data->Aim_Head_Shots + Player_Data->Aim_Body_Shots > 30.f)
					{
						Player_Data->Aim_Head_Shots *= 0.5f;

						Player_Data->Aim_Head_Damage *= 0.5f;

						Player_Data->Aim_Body_Shots *= 0.5f;

						Player_Data->Aim_Body_Damage *= 0.5f;
					}
				}
			}

			// Pitch arms (Update_Animation.hpp): where a head-aimed hit landed tells whether his head is at the pitch I used

			if (Statistics_Shot.Body == 0 && Statistics_Shot.Damage != 0)
			{
				Pitch_Arm_Learn(Statistics_Shot.Target, Statistics_Shot.Target_Pitch, Statistics_Shot.Hitgroup);
			}

			// Any hit (head or body) gives the head another try: body shots only did ~20 damage and never killed

			if (Statistics_Shot.Damage != 0)
			{
				Player_Data->Head_Misses = 0;
			}
			else
			{
				if (Statistics_Shot.Body == 0)
				{
					Player_Data->Head_Misses += Statistics_Shot.Impact;
				}
			}
		}
	}

	char Name[132];

	Statistics_Get_Name(Statistics_Shot.Target, Name);

	char Angle_Text[32];

	Statistics_Format_Angle(Angle_Text, sizeof(Angle_Text), Statistics_Shot.Has_Angle, Statistics_Shot.Angle);

	char Wall_Text[64] = "";

	if (Statistics_Shot.Wall == 1)
	{
		snprintf(Wall_Text, sizeof(Wall_Text), " THROUGH WALL (predicted %.0f dmg after armor)", Statistics_Shot.Predicted_Damage);
	}

	char Lethal_Text[64] = "";

	if (Statistics_Shot.Lethal == 1)
	{
		snprintf(Lethal_Text, sizeof(Lethal_Text), " LETHAL (%.0f dmg vs %d hp)", Statistics_Shot.Lethal_Damage, Statistics_Shot.Target_Health);
	}

	char Record_Text[48];

	if (Statistics_Shot.Extrapolated == 1)
	{
		snprintf(Record_Text, sizeof(Record_Text), "EXTRAPOLATED %.0f ms (velocity %.2f), no", Statistics_Shot.Lead * 1000.f, Statistics_Shot.Extrapolation_Similarity);
	}
	else
	{
		snprintf(Record_Text, sizeof(Record_Text), "%s", Statistics_Shot.Stale == 1 ? "stale" : "fresh");
	}

	// Lag records: which of his updates, whether he fired in it, and how many resolver angles the point covers

	char Lag_Text[128] = "";

	if (Statistics_Shot.Record_Path == 1)
	{
		snprintf(Lag_Text, sizeof(Lag_Text), " | lag record %d back%s, safe point %d/%d%s", Statistics_Shot.Record_Age, Statistics_Shot.Shot_Record == 1 ? " (he fired in it)" : "", Statistics_Shot.Safe_Covered, Statistics_Shot.Safe_Total, Statistics_Shot.Override == 1 ? ", resolver: he doesn't choke" : "");
	}

	char Pitch_Arm_Text[40];

	snprintf(Pitch_Arm_Text, sizeof(Pitch_Arm_Text), " (pitch arm: aimed as %.0f)", Statistics_Shot.Target_Pitch_Used);

	Statistics_Log("MY SHOT    -> %s (#%d) | aim %s%s%s | resolver angle %s%s | %s | his pitch %.2f%s | his choke %d, moved %.0f units%s, %s record | ping %.0f ms | interp %.0f ms | tick delta %d | distance %.0f | me: speed %.0f, %s%s", Name, Statistics_Shot.Target, Statistics_Shot.Body == 1 ? "BODY" : "head", Lethal_Text, Wall_Text, Angle_Text, Statistics_Shot.Memorized == 1 ? " (memorized)" : "", Result, Statistics_Shot.Target_Pitch, Statistics_Shot.Target_Pitch_Arm != 0 ? Pitch_Arm_Text : (Statistics_Shot.Target_Pitch_Resolved == 1 ? " (fake, resolved to 90)" : ""), Statistics_Shot.Target_Choked_Ticks, Statistics_Shot.Target_Update_Distance, Statistics_Shot.Target_Update_Distance > 64.f ? " (his lagcomp BROKEN)" : "", Record_Text, Statistics_Shot.Latency * 1000.f, Statistics_Shot.Interpolation * 1000.f, Statistics_Shot.Backtrack, Statistics_Shot.Distance, Statistics_Shot.My_Speed, Statistics_Shot.My_Air == 1 ? "in air" : "on ground", Lag_Text);

	// Record scan shots (registered only): newest update / an older one / one he fired in, and safe point partial / full

	if (Statistics_Shot.Record_Path == 1)
	{
		if (Statistics_Shot.Impact == 1 || Statistics_Shot.Damage != 0)
		{
			__int32 Kind = Statistics_Shot.Shot_Record == 1 ? 2 : Statistics_Shot.Record_Age > 0;

			Statistics_Lag_Shots[Kind] += 1;

			Statistics_Lag_Head_Hits[Kind] += Statistics_Shot.Damage != 0 && Statistics_Shot.Head == 1;

			__int32 Full = Statistics_Shot.Safe_Covered == Statistics_Shot.Safe_Total;

			Statistics_Safe_Shots[Full] += 1;

			Statistics_Safe_Head_Hits[Full] += Statistics_Shot.Damage != 0 && Statistics_Shot.Head == 1;

			if (Statistics_Shot.Override == 1)
			{
				Statistics_Override_Shots += 1;

				Statistics_Override_Head_Hits += Statistics_Shot.Damage != 0 && Statistics_Shot.Head == 1;
			}
		}
	}

	// Per choke bucket (registered shots only: an unregistered shot never reached the server)

	if (Statistics_Shot.Impact == 1 || Statistics_Shot.Damage != 0)
	{
		__int32 Record = Statistics_Shot.Stale;

		if (Statistics_Shot.Extrapolated == 1)
		{
			Record = 2;
		}
		else
		{
			// The choke table is about shots at records

			Statistics_Choke_Structure* Choke = &Statistics_Choke[Statistics_Choke_Bucket(Statistics_Shot.Target_Choked_Ticks)];

			Choke->Shots[Statistics_Shot.Body] += 1;

			Choke->Hits[Statistics_Shot.Body] += Statistics_Shot.Damage != 0;
		}

		Statistics_Record_Shots[Record] += 1;

		Statistics_Record_Hits[Record] += Statistics_Shot.Damage != 0;
	}
}

// Time of my last manual shot (attack held with no aimbot target)

float Statistics_Manual_Shot_Time;

void Statistics_On_Manual_Shot(float Time)
{
	Statistics_Manual_Shot_Time = Time;

	// Its events would be credited to the pending aimbot shot

	Statistics_Shot.Ambiguous |= Statistics_Shot.Pending;
}

// Extrapolated shots with a known result (for the summary). Thirty-ninth round: the per-opponent cooldown that used
// to pause Extrapolate for 2 s after fewer than 15% of 12 predictions hit is gone (Prediction_Recovery.hpp is no longer
// used). It was already off on headshot-only servers, where it turned into a fixed 12-on / 2-s-off cycle and 12 of 74
// deaths came within 3 s of a pause; on normal servers led body shots hit 10 of 20 in the 18-19 Nov sessions, so a
// pause only ever cost shots.

__int32 Statistics_Extrapolate_Shots;

__int32 Statistics_Extrapolate_Hits;

void Statistics_Extrapolate_Result(Statistics_Shot_Structure* Shot)
{
	if (Shot->Extrapolated == 0 || Shot->Ambiguous == 1 || Shot->Target <= 0 || Shot->Target >= 65)
	{
		return;
	}

	if (Shot->Impact == 0 && Shot->Damage == 0)
	{
		return;
	}

	Statistics_Extrapolate_Shots += 1;

	Statistics_Extrapolate_Hits += Shot->Damage != 0 && (Shot->Body == 1 || Shot->Head == 1);
}

// Finalize the oldest shot and move the next one in the queue up

void Statistics_Finalize_And_Advance()
{
	if (Statistics_Shot.Pending == 1)
	{
		if (Statistics_Shot.Impact == 1 || Statistics_Shot.Damage != 0)
		{
			float Delay = Statistics_Shot.Event_Real_Time - Statistics_Shot.Fire_Real_Time;

			if (Delay > 0.f && Delay < 1.f)
			{
				if (Statistics_Event_Delay == 0.f)
				{
					Statistics_Event_Delay = Delay;

					Statistics_Event_Delay_Deviation = 0.05f;
				}
				else
				{
					Statistics_Event_Delay_Deviation = Statistics_Event_Delay_Deviation * 0.8f + __builtin_fabsf(Delay - Statistics_Event_Delay) * 0.2f;

					Statistics_Event_Delay = Statistics_Event_Delay * 0.8f + Delay * 0.2f;
				}
			}
		}
	}

	if (Statistics_Shot.Pending == 1)
	{
		Statistics_Extrapolate_Result(&Statistics_Shot);
	}

	Statistics_Finalize_Shot();

	if (Statistics_Queue_Count > 0)
	{
		Statistics_Shot = Statistics_Shot_Queue[0];

		for (__int32 Index = 1; Index < Statistics_Queue_Count; Index += 1)
		{
			Statistics_Shot_Queue[Index - 1] = Statistics_Shot_Queue[Index];
		}

		Statistics_Queue_Count -= 1;
	}
}

// Returns the shot just recorded (Statistics_Shot, or its place in the queue), for the fields the caller fills in

Statistics_Shot_Structure* Statistics_Record_Shot(__int32 Target, __int8 Body, __int8 Wall, float Predicted_Damage, __int8 Has_Angle, float Angle, __int8 Memorized, float Time, float Latency, float Interpolation, __int32 Backtrack, float Distance, __int8 Lethal, float Lethal_Damage, __int32 Target_Health)
{
	// Wait_For_Impact 0: the previous shot's events haven't arrived yet. It keeps waiting at the front, this one goes in
	// the queue behind it, and each event is credited by the shot's ray (Statistics_On_Local_Impact).
	// With Wait_For_Impact 1 a shot still pending here timed out without an impact and is unregistered, as before.

	Statistics_Shot_Structure* Shot = &Statistics_Shot;

	if (Interface_Wait_For_Impact.Integer == 0 && Statistics_Shot.Pending == 1)
	{
		if (Statistics_Queue_Count == Statistics_Queue_Size)
		{
			Statistics_Finalize_And_Advance();
		}

		if (Statistics_Shot.Pending == 1)
		{
			Shot = &Statistics_Shot_Queue[Statistics_Queue_Count];

			Statistics_Queue_Count += 1;
		}
	}
	else
	{
		while (Statistics_Shot.Pending == 1 || Statistics_Queue_Count > 0)
		{
			Statistics_Finalize_And_Advance();
		}
	}

	__builtin_memset(Shot, 0, sizeof(Statistics_Shot_Structure));

	Shot->Pending = 1;

	Shot->Angle_Index = -1;

	Statistics_Next_Serial += 1;

	Shot->Serial = Statistics_Next_Serial;

	Shot->Fire_Slack_Ticks = Statistics_Fire_Slack_Ticks;

	Shot->Fire_Real_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

	// A manual shot from the last second may still have its events on the way (same 1 s limit as Statistics_Update)

	if (Statistics_Manual_Shot_Time != 0.f)
	{
		if (Time - Statistics_Manual_Shot_Time >= 0.f)
		{
			Shot->Ambiguous |= Time - Statistics_Manual_Shot_Time <= 1.f;
		}
	}

	Shot->Target = Target;

	Shot->Body = Body;

	Shot->Wall = Wall;

	Shot->Predicted_Damage = Predicted_Damage;

	Shot->Has_Angle = Has_Angle;

	Shot->Angle = Angle;

	Shot->Memorized = Memorized;

	Shot->Time = Time;

	Shot->Latency = Latency;

	Shot->Interpolation = Interpolation;

	Shot->Backtrack = Backtrack;

	Shot->Distance = Distance;

	Shot->Lethal = Lethal;

	Shot->Lethal_Damage = Lethal_Damage;

	Shot->Target_Health = Target_Health;

	{
		void* Local_Player = *(void**)607867332;

		float* Velocity = (float*)((unsigned __int32)Local_Player + 224);

		Shot->My_Speed = __builtin_hypotf(Velocity[0], Velocity[1]);

		Shot->My_Air = *(void**)((unsigned __int32)Local_Player + 456) == INVALID_HANDLE_VALUE;
	}

	if (Target > 0)
	{
		if (Target < 65)
		{
			Shot->Target_Pitch = Players_Data[Target].Network_Pitch;

			Shot->Target_Pitch_Resolved = Players_Data[Target].Pitch_Resolved;

			Shot->Target_Pitch_Arm = Pitch_Arm_Current(&Players_Data[Target]);

			Shot->Target_Pitch_Used = Players_Data[Target].Pitch_Applied;

			Shot->Target_Choked_Ticks = Players_Data[Target].Choked_Ticks;

			Shot->Target_Update_Distance = Players_Data[Target].Update_Distance;

			Shot->Target_Movement_Context = Players_Data[Target].Movement_Context;
		}
	}

	return Shot;
}

// Pending shots in the order they were fired: 0 is Statistics_Shot, then the queue

__int32 Statistics_Pending_Count()
{
	return Statistics_Shot.Pending == 1 ? 1 + Statistics_Queue_Count : 0;
}

Statistics_Shot_Structure* Statistics_Pending_At(__int32 Index)
{
	return Index == 0 ? &Statistics_Shot : &Statistics_Shot_Queue[Index - 1];
}

__int8 Statistics_Has_Events(Statistics_Shot_Structure* Shot)
{
	return Shot->Impact == 1 || Shot->Damage != 0;
}

// Bruteforce_Next_Angle (Bruteforce.hpp): my head-aim shots at this enemy with this resolver angle whose result isn't
// known yet. Each counts as a miss until it is (a shot that already has its head hit doesn't; at most a second old,
// so a shot the server never ran stops counting on its own).

float Bruteforce_Pending_Misses(__int32 Player_Number, __int32 Index)
{
	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	float Misses = 0.f;

	for (__int32 Pending = 0; Pending < Statistics_Pending_Count(); Pending += 1)
	{
		Statistics_Shot_Structure* Shot = Statistics_Pending_At(Pending);

		if (Shot->Target != Player_Number || Shot->Angle_Index != Index || Shot->Override == 1)
		{
			continue;
		}

		if (Shot->Damage != 0 && Shot->Head == 1)
		{
			continue;
		}

		float Age = Now - Shot->Fire_Real_Time;

		if (Age < 0.f || Age > 1.f)
		{
			continue;
		}

		Misses += 1.f;
	}

	return Misses;
}

Statistics_Shot_Structure* Statistics_Find_Serial(__int32 Serial)
{
	if (Serial != 0)
	{
		for (__int32 Index = 0; Index < Statistics_Pending_Count(); Index += 1)
		{
			if (Statistics_Pending_At(Index)->Serial == Serial)
			{
				return Statistics_Pending_At(Index);
			}
		}
	}

	return nullptr;
}

// The shot's ray, from Copy_Command.hpp right after Statistics_Record_Shot: my eye and the real bullet direction

void Statistics_Set_Shot_Ray(Statistics_Shot_Structure* Shot, float* Eye, float* Direction)
{
	float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

	if (Length < 0.001f)
	{
		return;
	}

	for (__int32 Axis = 0; Axis != 3; Axis += 1)
	{
		Shot->Eye[Axis] = Eye[Axis];

		Shot->Direction[Axis] = Direction[Axis] / Length;
	}

	Shot->Has_Ray = 1;
}

// Does the point lie on the shot's ray? The server's eye is where this command's movement ends (up to 13 units on at
// 1300 u/s) and the event's coordinates are whole units, so 32 units across plus 3% of the distance are allowed.
// A shot without a ray takes anything.

__int8 Statistics_On_Ray(Statistics_Shot_Structure* Shot, float* Point, float* Along)
{
	if (Shot->Has_Ray == 0 || Statistics_Ray_Off == 1)
	{
		*Along = Shot->Last_Along + 2.f;

		return 1;
	}

	float Offset[3] =
	{
		Point[0] - Shot->Eye[0],

		Point[1] - Shot->Eye[1],

		Point[2] - Shot->Eye[2]
	};

	float Projection = Offset[0] * Shot->Direction[0] + Offset[1] * Shot->Direction[1] + Offset[2] * Shot->Direction[2];

	*Along = Projection;

	if (Projection < -16.f)
	{
		return 0;
	}

	float Across_Squared = Offset[0] * Offset[0] + Offset[1] * Offset[1] + Offset[2] * Offset[2] - Projection * Projection;

	float Limit = 32.f + 0.03f * max(Projection, 0.f);

	return Across_Squared <= Limit * Limit;
}

// How long a shot may wait for its first event before it is unregistered (when no later shot's event says so first):
// the measured delay plus 4 average deviations (at least 0.15 s), 0.4 to 1 s. 1 s before anything is measured.

float Statistics_Overdue_Delay()
{
	if (Statistics_Event_Delay == 0.f)
	{
		return 1.f;
	}

	return std::clamp(Statistics_Event_Delay + max(0.15f, Statistics_Event_Delay_Deviation * 4.f), 0.4f, 1.f);
}

void Statistics_Update(float Time)
{
	// bullet_impact, player_hurt and player_death of one shot arrive in the same packet, and all events are processed
	// before this runs, so once a shot has an event its result is known. The server runs my commands in order and its
	// events come back in order: a shot with no event while a later shot has some was not run (or hit nothing, e.g.
	// the sky), it is unregistered. So is one that is overdue (Statistics_Overdue_Delay).

	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	while (Statistics_Shot.Pending == 1)
	{
		__int8 Done = Statistics_Has_Events(&Statistics_Shot);

		if (Done == 0)
		{
			Done = Now - Statistics_Shot.Fire_Real_Time > Statistics_Overdue_Delay() || Now < Statistics_Shot.Fire_Real_Time || Time < Statistics_Shot.Time;
		}

		for (__int32 Index = 1; Done == 0 && Index < Statistics_Pending_Count(); Index += 1)
		{
			Done = Statistics_Has_Events(Statistics_Pending_At(Index));
		}

		if (Done == 1)
		{
			Statistics_Finalize_And_Advance();

			continue;
		}

		break;
	}
}

// Which pending shot an event belongs to. Before this round an event went to the oldest shot unless its arrival time
// fitted the next shot's fire time better, and every event of a frame went to one shot. With shots 100 ms apart and
// more choke and jitter than that on the way, a registered shot was often logged UNREGISTERED and its partner got
// both bullets (23:51: 30% unregistered; 6 of 96 right after another unregistered shot, 90 of 223 after a registered
// one; 5 of the 7 two-bullet hits were followed by an "unregistered" shot).
//
// Now an impact goes to the oldest shot still open in this frame whose ray it lies on: a shot with events from an
// earlier frame is complete, and an impact nearer than the shot's last one on the same ray is the next bullet
// (penetration only goes on). An impact on no shot's ray is left alone (a manual shot, a stray bullet...).

void Statistics_On_Local_Impact(float* Point)
{
	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	for (__int32 Index = 0; Index < Statistics_Pending_Count(); Index += 1)
	{
		Statistics_Shot_Structure* Shot = Statistics_Pending_At(Index);

		__int8 Has_Events = Statistics_Has_Events(Shot);

		if (Has_Events == 1 && Shot->Event_Real_Time != Now)
		{
			continue;
		}

		float Along;

		if (Statistics_On_Ray(Shot, Point, &Along) == 0)
		{
			continue;
		}

		if (Has_Events == 1 && Along <= Shot->Last_Along + 1.f)
		{
			continue;
		}

		if (Has_Events == 0)
		{
			Shot->Event_Real_Time = Now;
		}

		Shot->Impact = 1;

		Shot->Last_Along = max(Shot->Last_Along, Along);

		Statistics_Last_Event_Serial = Shot->Serial;

		Statistics_Last_Event_Real_Time = Now;

		Statistics_Matched_Impacts += 1;

		return;
	}

	if (Statistics_Pending_Count() != 0)
	{
		Statistics_Unmatched_Impacts += 1;

		if (Statistics_Ray_Off == 0 && Statistics_Unmatched_Impacts >= 20 && Statistics_Unmatched_Impacts > Statistics_Matched_Impacts)
		{
			Statistics_Ray_Off = 1;

			Statistics_Log("SHOT EVENTS -> ray matching off by itself: %d of %d impacts lay on no pending shot's ray; events go to the oldest open shot", Statistics_Unmatched_Impacts, Statistics_Unmatched_Impacts + Statistics_Matched_Impacts);
		}
	}
}

// A hurt follows its bullet's impact: it goes to the shot that took the last impact of this frame, if that was at the
// victim and hasn't hurt anyone yet; else to the oldest open shot at him with no damage. Returns the shot (or nullptr).

Statistics_Shot_Structure* Statistics_On_Local_Hurt(__int32 Victim, __int32 Hitgroup, __int32 Damage)
{
	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	Statistics_Shot_Structure* Shot = nullptr;

	if (Statistics_Last_Event_Real_Time == Now)
	{
		Shot = Statistics_Find_Serial(Statistics_Last_Event_Serial);

		if (Shot != nullptr)
		{
			if (Shot->Target != Victim || Shot->Damage != 0)
			{
				Shot = nullptr;
			}
		}
	}

	for (__int32 Index = 0; Shot == nullptr && Index < Statistics_Pending_Count(); Index += 1)
	{
		Statistics_Shot_Structure* Candidate = Statistics_Pending_At(Index);

		if (Statistics_Has_Events(Candidate) == 1 && Candidate->Event_Real_Time != Now)
		{
			continue;
		}

		if (Candidate->Target == Victim && Candidate->Damage == 0)
		{
			Shot = Candidate;
		}
	}

	if (Shot == nullptr)
	{
		return nullptr;
	}

	if (Statistics_Has_Events(Shot) == 0)
	{
		Shot->Event_Real_Time = Now;
	}

	Shot->Hitgroup = Hitgroup;

	Shot->Head |= Hitgroup == 1;

	Shot->Damage += Damage;

	Shot->Impact = 1;

	Statistics_Last_Event_Serial = Shot->Serial;

	Statistics_Last_Event_Real_Time = Now;

	return Shot;
}

// A death follows the hurt that caused it

Statistics_Shot_Structure* Statistics_On_Local_Kill(__int32 Victim)
{
	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	Statistics_Shot_Structure* Shot = nullptr;

	if (Statistics_Last_Event_Real_Time == Now)
	{
		Shot = Statistics_Find_Serial(Statistics_Last_Event_Serial);
	}

	if (Shot == nullptr || Shot->Target != Victim || Shot->Damage == 0)
	{
		Shot = nullptr;

		for (__int32 Index = Statistics_Pending_Count() - 1; Shot == nullptr && Index >= 0; Index -= 1)
		{
			Statistics_Shot_Structure* Candidate = Statistics_Pending_At(Index);

			if (Candidate->Target == Victim && Candidate->Damage != 0 && Candidate->Event_Real_Time == Now)
			{
				Shot = Candidate;
			}
		}
	}

	if (Shot != nullptr)
	{
		Shot->Killed = 1;
	}

	return Shot;
}

// Enemy shots at me (tracked per Anti_Bruteforce angle): only bullets that passed near my head or hurt me,
// so "hurt%" is his hit rate on shots actually aimed at me (knife, grenades and shots at teammates are left out)

// Freestanding, judged by the one thing it is for: head hits per enemy shot at me, while it holds a side [1] against
// while it doesn't [0]. With 40 shots in both, a rate over 1.3 times the other (plus 2 points) means it hurts:
// first the sides are swapped, then, if that is no better, it goes off. Counts are halved past 150 shots, so it keeps
// up with the friends' settings changing. No setting needed.

float Statistics_Freestand_Shots[2];

float Statistics_Freestand_Head_Hits[2];

void Statistics_Freestand_Evaluate()
{
	if (Anti_Aim_Freestand_Mode == 2)
	{
		return;
	}

	if (Statistics_Freestand_Shots[0] < 40.f || Statistics_Freestand_Shots[1] < 40.f)
	{
		return;
	}

	float With = Statistics_Freestand_Head_Hits[1] / Statistics_Freestand_Shots[1];

	float Without = Statistics_Freestand_Head_Hits[0] / Statistics_Freestand_Shots[0];

	// And the gap has to be real: over 2.5 standard errors of the difference (log 23:45:56: it swapped on about 5 head
	// hits against 1, which is noise)

	float Pooled = (Statistics_Freestand_Head_Hits[0] + Statistics_Freestand_Head_Hits[1]) / (Statistics_Freestand_Shots[0] + Statistics_Freestand_Shots[1]);

	float Error = __builtin_sqrtf(max(Pooled * (1.f - Pooled), 0.0001f) * (1.f / Statistics_Freestand_Shots[0] + 1.f / Statistics_Freestand_Shots[1]));

	if (With > Without * 1.3f + 0.02f && With - Without > 2.5f * Error)
	{
		Anti_Aim_Freestand_Mode += 1;

		Statistics_Log("FREESTANDING -> %s by itself: head hits per enemy shot %.0f%% while freestanding, %.0f%% without", Anti_Aim_Freestand_Mode == 1 ? "sides swapped" : "off", With * 100.f, Without * 100.f);

		__builtin_memset(Statistics_Freestand_Shots, 0, sizeof(Statistics_Freestand_Shots));

		__builtin_memset(Statistics_Freestand_Head_Hits, 0, sizeof(Statistics_Freestand_Head_Hits));

		return;
	}

	if (Statistics_Freestand_Shots[0] + Statistics_Freestand_Shots[1] > 150.f)
	{
		for (__int32 Index = 0; Index != 2; Index += 1)
		{
			Statistics_Freestand_Shots[Index] *= 0.5f;

			Statistics_Freestand_Head_Hits[Index] *= 0.5f;
		}
	}
}

// Anti_Aim_Learn: when he fired, as my Real_Time: one round trip (measured on my own shots) plus half my last choke
// before the event arrived

float Statistics_Anti_Aim_Lag()
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	float Round_Trip = Statistics_Event_Delay > 0.f ? Statistics_Event_Delay : 0.25f;

	return Global_Variables->Real_Time - Round_Trip - Statistics_Last_Send_Choked * Global_Variables->Interval_Per_Tick * 0.5f;
}

float Statistics_My_Speed()
{
	void* Local_Player = *(void**)607867332;

	if (Local_Player == nullptr)
	{
		return 0.f;
	}

	float* Velocity = (float*)((unsigned __int32)Local_Player + 224);

	return __builtin_hypotf(Velocity[0], Velocity[1]);
}

void Statistics_On_Shot_At_Me(__int32 Enemy, __int8 Hurt, float Distance)
{
	Anti_Aim_Learn(Enemy, Statistics_Anti_Aim_Lag(), 1.f, 0.f);

	Break_Lag_Learn(Statistics_Anti_Aim_Lag(), Statistics_My_Speed(), 1.f, 0.f);

	// Pose_Break only acts on shots at a record: learn from those (my last packet left lag compensation intact)

	if (Statistics_Last_Send_Distance <= 64.f)
	{
		Pose_Break_Learn(Statistics_Anti_Aim_Lag(), 1.f, 0.f);
	}

	Statistics_Freestand_Shots[Anti_Aim_Freestand_Side != 0] += 1.f;

	Statistics_Freestand_Evaluate();

	Statistics_Find_Anti_Aim(Statistics_Anti_Aim_Has_Angle(), Statistics_Anti_Aim_Angle(), Statistics_My_Move_State())->Enemy_Shots += 1;

	char Name[132];

	Statistics_Get_Name(Enemy, Name);

	char Angle_Text[32];

	Statistics_Format_Angle(Angle_Text, sizeof(Angle_Text), Statistics_Anti_Aim_Has_Angle(), Statistics_Anti_Aim_Angle());

	char Result_Text[48];

	if (Hurt == 1)
	{
		snprintf(Result_Text, sizeof(Result_Text), "hit me");
	}
	else
	{
		snprintf(Result_Text, sizeof(Result_Text), "missed by %.0f units", Distance);
	}

	char State_Text[256];

	Statistics_Format_My_State(State_Text, sizeof(State_Text));

	Statistics_Log("SHOT AT ME -> %s (#%d) | %s | my anti-aim angle when he fired %s | %s", Name, Enemy, Result_Text, Angle_Text, State_Text);
}

void Statistics_On_Hurt_By(__int32 Enemy, __int32 Hitgroup, __int32 Damage)
{
	// Remember the angle that got hit: Anti_Bruteforce switches right after this, before player_death arrives

	Statistics_Last_Hurt_Has_Angle = Statistics_Anti_Aim_Has_Angle();

	Statistics_Last_Hurt_State = Statistics_My_Move_State();

	Statistics_Last_Hurt_Angle = Statistics_Anti_Aim_Angle();

	Statistics_Anti_Aim_Structure* Entry = Statistics_Find_Anti_Aim(Statistics_Last_Hurt_Has_Angle, Statistics_Last_Hurt_Angle, Statistics_Last_Hurt_State);

	Entry->Hurts += 1;

	Entry->Head_Hurts += Hitgroup == 1;

	if (Hitgroup == 1 || Headshot_Only_Active() == 0)
	{
		Break_Lag_Learn(Statistics_Anti_Aim_Lag(), Statistics_My_Speed(), 0.f, 1.f);
	}

	if (Hitgroup == 1)
	{
		Statistics_Freestand_Head_Hits[Anti_Aim_Freestand_Side != 0] += 1.f;

		Anti_Aim_Learn(Enemy, Statistics_Anti_Aim_Lag(), 0.f, 1.f);

		if (Statistics_Last_Send_Distance <= 64.f)
		{
			Pose_Break_Learn(Statistics_Anti_Aim_Lag(), 0.f, 1.f);
		}
	}

	char Name[132];

	Statistics_Get_Name(Enemy, Name);

	char Angle_Text[32];

	Statistics_Format_Angle(Angle_Text, sizeof(Angle_Text), Statistics_Last_Hurt_Has_Angle, Statistics_Last_Hurt_Angle);

	char State_Text[256];

	Statistics_Format_My_State(State_Text, sizeof(State_Text));

	Statistics_Log("HURT BY    -> %s (#%d) | my anti-aim angle when he fired %s | %s, %d dmg | %s", Name, Enemy, Angle_Text, Statistics_Hitgroup_Name(Hitgroup), Damage, State_Text);
}

void Statistics_On_Killed_By(__int32 Enemy, __int8 Headshot)
{
	Statistics_Find_Anti_Aim(Statistics_Last_Hurt_Has_Angle, Statistics_Last_Hurt_Angle, Statistics_Last_Hurt_State)->Deaths += 1;

	char Name[132];

	Statistics_Get_Name(Enemy, Name);

	char Angle_Text[32];

	Statistics_Format_Angle(Angle_Text, sizeof(Angle_Text), Statistics_Last_Hurt_Has_Angle, Statistics_Last_Hurt_Angle);

	Statistics_Log("KILLED BY  -> %s (#%d) | my anti-aim angle when he fired %s | %s", Name, Enemy, Angle_Text, Headshot == 1 ? "headshot" : "body");
}

// Performance: how long the cheat's own work takes, and the game's frame rate.
// Writes a PERF line every 10 seconds and a SPIKE line for any frame over 50 ms (at most one per second).

enum Statistics_Perf_Section
{
	Statistics_Perf_Copy_Command,

	Statistics_Perf_Move,

	Statistics_Perf_Visuals,

	// The aimbot's target scan inside Copy_Command (bones, hitscan and penetration traces)

	Statistics_Perf_Scan,

	Statistics_Perf_Count
};

// Movement per PERF window, counted per command while alive: speed, time in the air, time circle strafing (Strafe.hpp)

double Statistics_Move_Speed_Sum;

__int32 Statistics_Move_Ticks;

__int32 Statistics_Move_Air_Ticks;

__int32 Statistics_Move_Circle_Ticks;

void Statistics_On_Move_Tick(float Speed, __int8 In_Air, __int8 Circle)
{
	Statistics_Move_Speed_Sum += Speed;

	Statistics_Move_Ticks += 1;

	Statistics_Move_Air_Ticks += In_Air;

	Statistics_Move_Circle_Ticks += Circle;
}

double Statistics_Perf_Total[Statistics_Perf_Count];

double Statistics_Perf_Maximum[Statistics_Perf_Count];

double Statistics_Perf_Last[Statistics_Perf_Count];

__int32 Statistics_Perf_Calls[Statistics_Perf_Count];

float Statistics_Perf_Window_Real_Time;

__int32 Statistics_Perf_Window_Frame_Count;

float Statistics_Perf_Worst_Frame;

float Statistics_Perf_Last_Spike_Real_Time;

double Statistics_Perf_Now()
{
	static LARGE_INTEGER Frequency;

	if (Frequency.QuadPart == 0)
	{
		QueryPerformanceFrequency(&Frequency);
	}

	LARGE_INTEGER Counter;

	QueryPerformanceCounter(&Counter);

	return (double)Counter.QuadPart * 1000.0 / (double)Frequency.QuadPart;
}

void Statistics_Perf_Add(__int32 Section, double Start)
{
	double Elapsed = Statistics_Perf_Now() - Start;

	Statistics_Perf_Total[Section] += Elapsed;

	Statistics_Perf_Last[Section] = Elapsed;

	if (Elapsed > Statistics_Perf_Maximum[Section])
	{
		Statistics_Perf_Maximum[Section] = Elapsed;
	}

	Statistics_Perf_Calls[Section] += 1;
}

void Statistics_Perf_Tick()
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	float Frame_Time = Global_Variables->Absolute_Frame_Time;

	if (Frame_Time > Statistics_Perf_Worst_Frame)
	{
		Statistics_Perf_Worst_Frame = Frame_Time;
	}

	if (Frame_Time > 0.05f)
	{
		if (Global_Variables->Real_Time - Statistics_Perf_Last_Spike_Real_Time > 1.f || Global_Variables->Real_Time < Statistics_Perf_Last_Spike_Real_Time)
		{
			Statistics_Perf_Last_Spike_Real_Time = Global_Variables->Real_Time;

			Statistics_Log("SPIKE      -> frame took %.0f ms | cheat this tick: Copy_Command %.2f ms (aim scan %.2f ms), Move %.2f ms, ESP %.2f ms", Frame_Time * 1000.f, Statistics_Perf_Last[Statistics_Perf_Copy_Command], Statistics_Perf_Last[Statistics_Perf_Scan], Statistics_Perf_Last[Statistics_Perf_Move], Statistics_Perf_Last[Statistics_Perf_Visuals]);
		}
	}

	if (Statistics_Perf_Window_Real_Time == 0.f || Global_Variables->Real_Time < Statistics_Perf_Window_Real_Time)
	{
		Statistics_Perf_Window_Real_Time = Global_Variables->Real_Time;

		Statistics_Perf_Window_Frame_Count = Global_Variables->Frame_Count;

		return;
	}

	float Elapsed = Global_Variables->Real_Time - Statistics_Perf_Window_Real_Time;

	if (Elapsed >= 10.f)
	{
		auto Average = [](__int32 Section) -> double
		{
			return Statistics_Perf_Calls[Section] == 0 ? 0.0 : Statistics_Perf_Total[Section] / Statistics_Perf_Calls[Section];
		};

		Statistics_Log("PERF       -> avg fps %.0f | worst frame %.0f ms | cheat avg/max: Copy_Command %.2f/%.2f ms (%d calls), of which aim scan %.2f/%.2f ms (%d calls), Move %.2f/%.2f ms (%d calls), ESP %.2f/%.2f ms (%d calls) | tickrate %.0f | lagcomp broken on %d of %d packets | move: avg speed %.0f, in air %.0f%%, circle strafe %.0f%%",(Global_Variables->Frame_Count - Statistics_Perf_Window_Frame_Count) / Elapsed, Statistics_Perf_Worst_Frame * 1000.f, Average(Statistics_Perf_Copy_Command), Statistics_Perf_Maximum[Statistics_Perf_Copy_Command], Statistics_Perf_Calls[Statistics_Perf_Copy_Command], Average(Statistics_Perf_Scan), Statistics_Perf_Maximum[Statistics_Perf_Scan], Statistics_Perf_Calls[Statistics_Perf_Scan], Average(Statistics_Perf_Move), Statistics_Perf_Maximum[Statistics_Perf_Move], Statistics_Perf_Calls[Statistics_Perf_Move], Average(Statistics_Perf_Visuals), Statistics_Perf_Maximum[Statistics_Perf_Visuals], Statistics_Perf_Calls[Statistics_Perf_Visuals],1.f / Global_Variables->Interval_Per_Tick, Statistics_Sends_Broken, Statistics_Sends, Statistics_Move_Ticks == 0 ? 0.0 : Statistics_Move_Speed_Sum / Statistics_Move_Ticks, Statistics_Move_Ticks == 0 ? 0.f : Statistics_Move_Air_Ticks * 100.f / Statistics_Move_Ticks, Statistics_Move_Ticks == 0 ? 0.f : Statistics_Move_Circle_Ticks * 100.f / Statistics_Move_Ticks);

		Statistics_Move_Speed_Sum = 0.0;

		Statistics_Move_Ticks = 0;

		Statistics_Move_Air_Ticks = 0;

		Statistics_Move_Circle_Ticks = 0;

		Statistics_Sends = 0;

		Statistics_Sends_Broken = 0;

		__builtin_memset(Statistics_Perf_Total, 0, sizeof(Statistics_Perf_Total));

		__builtin_memset(Statistics_Perf_Maximum, 0, sizeof(Statistics_Perf_Maximum));

		__builtin_memset(Statistics_Perf_Calls, 0, sizeof(Statistics_Perf_Calls));

		Statistics_Perf_Worst_Frame = 0.f;

		Statistics_Perf_Window_Real_Time = Global_Variables->Real_Time;

		Statistics_Perf_Window_Frame_Count = Global_Variables->Frame_Count;
	}
}

// Console commands

void Get_Statistics()
{
	Statistics_Finalize_Shot();

	Statistics_Print("---------------- Statistics ----------------");

	if (Pose_Break_Active() == 1)
	{
		Statistics_Print("Pose break (enemy shots at me with my lag compensation intact): random %.0f shots, %.0f head (%.1f%%) | alternating %.0f shots, %.0f head (%.1f%%) | now %s", Pose_Break_Shots[0], Pose_Break_Heads[0], Pose_Break_Shots[0] > 0.f ? Pose_Break_Heads[0] * 100.f / Pose_Break_Shots[0] : 0.f, Pose_Break_Shots[1], Pose_Break_Heads[1], Pose_Break_Shots[1] > 0.f ? Pose_Break_Heads[1] * 100.f / Pose_Break_Shots[1] : 0.f, Pose_Break_Arm_Name(Pose_Break_Arm));
	}

	Statistics_Print("Resolver (my shots, per Bruteforce angle)");

	Statistics_Print(" angle  shots  unreg   miss   head   body  kills  head%%");

	__int32 Number = 0;

	Print_Resolver_Label:
	{
		if (Number != Statistics_Resolver_Count)
		{
			Statistics_Resolver_Structure* Entry = &Statistics_Resolver[Number];

			__int32 Registered = Entry->Shots - Entry->Unregistered;

			char Angle_Text[32];

			Statistics_Format_Angle(Angle_Text, sizeof(Angle_Text), Entry->Has_Angle, Entry->Angle);

			Statistics_Print("%6s %6d %6d %6d %6d %6d %6d %5.0f%%", Angle_Text, Entry->Shots, Entry->Unregistered, Entry->Misses, Entry->Head_Hits, Entry->Body_Hits, Entry->Kills, Registered == 0 ? 0.f : Entry->Head_Hits * 100.f / Registered);

			Number += 1;

			goto Print_Resolver_Label;
		}
	}

	Statistics_Print("Anti-aim (enemy shots that passed near me or hit me, per Anti_Bruteforce angle)");

	Statistics_Print("              state  angle  fired   hurt   head deaths  hurt%%  head%%");

	Number = 0;

	Print_Anti_Aim_Label:
	{
		if (Number != Statistics_Anti_Aim_Count)
		{
			Statistics_Anti_Aim_Structure* Entry = &Statistics_Anti_Aim[Number];

			char Angle_Text[32];

			Statistics_Format_Angle(Angle_Text, sizeof(Angle_Text), Entry->Has_Angle, Entry->Angle);

			Statistics_Print("%19s %6s %6d %6d %6d %6d %5.0f%% %5.0f%%", Statistics_Move_State_Name(Entry->State), Angle_Text, Entry->Enemy_Shots, Entry->Hurts, Entry->Head_Hurts, Entry->Deaths, Entry->Enemy_Shots == 0 ? 0.f : Entry->Hurts * 100.f / Entry->Enemy_Shots, Entry->Hurts == 0 ? 0.f : Entry->Head_Hurts * 100.f / Entry->Hurts);

			Number += 1;

			goto Print_Anti_Aim_Label;
		}
	}

	Statistics_Print("My shots by target choke (registered shots only)");

	Statistics_Print(" choke  head shots  head hit%%  body shots  body hit%%");

	Number = 0;

	Print_Choke_Label:
	{
		if (Number != sizeof(Statistics_Choke) / sizeof(Statistics_Choke[0]))
		{
			Statistics_Choke_Structure* Entry = &Statistics_Choke[Number];

			Statistics_Print("%6s %11d %9.0f%% %11d %9.0f%%", Statistics_Choke_Names[Number], Entry->Shots[0], Entry->Shots[0] == 0 ? 0.f : Entry->Hits[0] * 100.f / Entry->Shots[0], Entry->Shots[1], Entry->Shots[1] == 0 ? 0.f : Entry->Hits[1] * 100.f / Entry->Shots[1]);

			Number += 1;

			goto Print_Choke_Label;
		}
	}

	Statistics_Print("My shots by record (registered shots only; stale = between his updates, Target_On_Simulation 3; extrapolated = Extrapolate)");

	Statistics_Print("   fresh: %d shots, %.0f%% hit | stale: %d shots, %.0f%% hit | extrapolated: %d shots, %.0f%% hit", Statistics_Record_Shots[0], Statistics_Record_Shots[0] == 0 ? 0.f : Statistics_Record_Hits[0] * 100.f / Statistics_Record_Shots[0], Statistics_Record_Shots[1], Statistics_Record_Shots[1] == 0 ? 0.f : Statistics_Record_Hits[1] * 100.f / Statistics_Record_Shots[1], Statistics_Record_Shots[2], Statistics_Record_Shots[2] == 0 ? 0.f : Statistics_Record_Hits[2] * 100.f / Statistics_Record_Shots[2]);

	auto Rate = [](__int32 Hits, __int32 Shots) -> float
	{
		return Shots == 0 ? 0.f : Hits * 100.f / Shots;
	};

	Statistics_Print("Lag records (record scan shots, registered only, head hit rate)");

	Statistics_Print("   newest update: %d shots, %.0f%% | older update: %d shots, %.0f%% | update he fired in: %d shots, %.0f%%", Statistics_Lag_Shots[0], Rate(Statistics_Lag_Head_Hits[0], Statistics_Lag_Shots[0]), Statistics_Lag_Shots[1], Rate(Statistics_Lag_Head_Hits[1], Statistics_Lag_Shots[1]), Statistics_Lag_Shots[2], Rate(Statistics_Lag_Head_Hits[2], Statistics_Lag_Shots[2]));

	Statistics_Print("   safe point for some angles: %d shots, %.0f%% | for all angles: %d shots, %.0f%% | no-choke resolver: %d shots, %.0f%%", Statistics_Safe_Shots[0], Rate(Statistics_Safe_Head_Hits[0], Statistics_Safe_Shots[0]), Statistics_Safe_Shots[1], Rate(Statistics_Safe_Head_Hits[1], Statistics_Safe_Shots[1]), Statistics_Override_Shots, Rate(Statistics_Override_Head_Hits, Statistics_Override_Shots));

	Statistics_Print("   hitbox check against the game's trace: %d of %d agree", Statistics_Hitbox_Agree, Statistics_Hitbox_Checks);

	Statistics_Print("Miss classifier: geometry/spread %d | prediction %d | record timing %d | penetration %d | resolver %d",
		Statistics_Miss_Reasons[Boost_Combat_Policy::Miss_Unknown], Statistics_Miss_Reasons[Boost_Combat_Policy::Miss_Prediction],
		Statistics_Miss_Reasons[Boost_Combat_Policy::Miss_Record_Timing], Statistics_Miss_Reasons[Boost_Combat_Policy::Miss_Penetration],
		Statistics_Miss_Reasons[Boost_Combat_Policy::Miss_Resolver]);

	Statistics_Print("Fire gate: %s clock, tickbase %.0f ms from curtime on average, margin %d ticks, %d commands held until prediction ran my last shot | event delay %.0f ms (deviation %.0f ms), overdue after %.0f ms | %d impacts on no pending shot's ray", Statistics_Server_Time_Fallback == 1 ? "curtime" : "tickbase", Statistics_Clock_Offset_Count == 0 ? 0.f : (float)(Statistics_Clock_Offset_Sum / Statistics_Clock_Offset_Count) * 1000.f, Statistics_Fire_Margin_Ticks, Statistics_Fire_Held, Statistics_Event_Delay * 1000.f, Statistics_Event_Delay_Deviation * 1000.f, Statistics_Overdue_Delay() * 1000.f, Statistics_Unmatched_Impacts);

	Statistics_Print("Anti-aim learning (everyone; shots at me / head hits, booked on the state I had when he fired)");

	for (__int32 State = 0; State < Anti_Aim_States(); State += 1)
	{
		__int32 Pitches = Anti_Aim_Pitches();

		Statistics_Print("   angle %6.1f%s: %.0f shots, %.0f head, %.1f%%", Anti_Bruteforce_Angles[State / Pitches], Pitches == 2 && State % 2 == 1 ? " pitch up  " : " pitch down", Anti_Aim_State_Shots[0][State], Anti_Aim_State_Heads[0][State], Anti_Aim_State_Shots[0][State] == 0.f ? 0.f : Anti_Aim_State_Heads[0][State] * 100.f / Anti_Aim_State_Shots[0][State]);
	}

	Statistics_Print("---------------------------------------------");
}

void Reset_Statistics()
{
	Get_Statistics();

	Statistics_Resolver_Count = 0;

	Statistics_Anti_Aim_Count = 0;

	__builtin_memset(Statistics_Choke, 0, sizeof(Statistics_Choke));

	__builtin_memset(Statistics_Record_Shots, 0, sizeof(Statistics_Record_Shots));

	__builtin_memset(Statistics_Record_Hits, 0, sizeof(Statistics_Record_Hits));

	__builtin_memset(Statistics_Lag_Shots, 0, sizeof(Statistics_Lag_Shots));

	__builtin_memset(Statistics_Lag_Head_Hits, 0, sizeof(Statistics_Lag_Head_Hits));

	__builtin_memset(Statistics_Safe_Shots, 0, sizeof(Statistics_Safe_Shots));

	__builtin_memset(Statistics_Safe_Head_Hits, 0, sizeof(Statistics_Safe_Head_Hits));

	Statistics_Override_Shots = 0;

	Statistics_Override_Head_Hits = 0;

	Statistics_Hitbox_Checks = 0;

	Statistics_Hitbox_Agree = 0;

	__builtin_memset(Statistics_Miss_Reasons, 0, sizeof(Statistics_Miss_Reasons));

	Statistics_Shot.Pending = 0;

	Statistics_Queue_Count = 0;

	Statistics_Log("Statistics reset");

	_putws(L"[ + ] Statistics reset");
}
