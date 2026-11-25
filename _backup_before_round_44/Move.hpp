void* Original_Move_Caller;

// Perf_Parts: where the time of one tick goes, for the PERF PARTS line (every 10 s) and the SLOW MOVE line (a tick
// whose Move section took over 10 ms, at most one a second). Timing only, no behaviour change.
// Move_Part_Command is the original CL_Move (the command with Copy_Command, the send), outside the "Move" section of
// the PERF line. The HUD and menu paint (Paint_Traverse.hpp) is added here too: it is in no PERF section.
// "Game window in front" tells a slow window that comes from the game itself running in the background (alt-tabbed,
// Windows throttles it and frames become multiples of the 15.6 ms timer) from one the cheat causes.

enum Perf_Parts_Section
{
	Perf_Parts_Chams,

	Perf_Parts_Packets,

	Perf_Parts_Prediction,

	Perf_Parts_Animations,

	Perf_Parts_Events,

	Perf_Parts_Animations_Tick,

	Perf_Parts_Command,

	Perf_Parts_Paint,

	Perf_Parts_Count
};

double Perf_Parts_Total[Perf_Parts_Count];

double Perf_Parts_Maximum[Perf_Parts_Count];

double Perf_Parts_Last[Perf_Parts_Count];

__int32 Perf_Parts_Calls[Perf_Parts_Count];

__int32 Perf_Parts_Focused_Ticks;

float Perf_Parts_Window_Real_Time;

__int32 Perf_Parts_Window_Frame_Count;

float Perf_Parts_Last_Slow_Real_Time;

// Time since Start into the section; returns now, the start of the next section

double Perf_Parts_Add(__int32 Section, double Start)
{
	double Now = Statistics_Perf_Now();

	double Elapsed = Now - Start;

	Perf_Parts_Total[Section] += Elapsed;

	Perf_Parts_Last[Section] = Elapsed;

	if (Elapsed > Perf_Parts_Maximum[Section])
	{
		Perf_Parts_Maximum[Section] = Elapsed;
	}

	Perf_Parts_Calls[Section] += 1;

	return Now;
}

__int8 Perf_Parts_Game_In_Front()
{
	DWORD Foreground_Process = 0;

	GetWindowThreadProcessId(GetForegroundWindow(), &Foreground_Process);

	return Foreground_Process == GetCurrentProcessId();
}

void Perf_Parts_Tick(double Move_Time, __int8 In_Front)
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	Perf_Parts_Focused_Ticks += In_Front;

	if (Move_Time > 10.0)
	{
		if (Global_Variables->Real_Time - Perf_Parts_Last_Slow_Real_Time > 1.f || Global_Variables->Real_Time < Perf_Parts_Last_Slow_Real_Time)
		{
			Perf_Parts_Last_Slow_Real_Time = Global_Variables->Real_Time;

			Statistics_Log("SLOW MOVE  -> %.2f ms: packets %.2f, prediction %.2f, animations %.2f, events %.2f, animations (one tick) %.2f, chams %.2f | last frame took %.0f ms | game window in front: %s", Move_Time, Perf_Parts_Last[Perf_Parts_Packets], Perf_Parts_Last[Perf_Parts_Prediction], Perf_Parts_Last[Perf_Parts_Animations], Perf_Parts_Last[Perf_Parts_Events], Perf_Parts_Last[Perf_Parts_Animations_Tick], Perf_Parts_Last[Perf_Parts_Chams], Global_Variables->Absolute_Frame_Time * 1000.f, In_Front == 1 ? "yes" : "no");
		}
	}

	if (Perf_Parts_Window_Real_Time == 0.f || Global_Variables->Real_Time < Perf_Parts_Window_Real_Time)
	{
		Perf_Parts_Window_Real_Time = Global_Variables->Real_Time;

		Perf_Parts_Window_Frame_Count = Global_Variables->Frame_Count;
	}

	if (Global_Variables->Real_Time - Perf_Parts_Window_Real_Time >= 10.f)
	{
		auto Average = [](__int32 Section) -> double
		{
			return Perf_Parts_Calls[Section] == 0 ? 0.0 : Perf_Parts_Total[Section] / Perf_Parts_Calls[Section];
		};

		__int32 Ticks = Perf_Parts_Calls[Perf_Parts_Packets];

		__int32 Frames = Global_Variables->Frame_Count - Perf_Parts_Window_Frame_Count;

		Statistics_Log("PERF PARTS -> Move avg/max ms: packets %.2f/%.2f, prediction %.2f/%.2f, animations %.2f/%.2f, events %.2f/%.2f, animations (one tick) %.2f/%.2f, chams %.2f/%.2f | command and send %.2f/%.2f | HUD and menu paint %.2f/%.2f (%d calls) | %.2f ticks per frame | game window in front %.0f%% of ticks", Average(Perf_Parts_Packets), Perf_Parts_Maximum[Perf_Parts_Packets], Average(Perf_Parts_Prediction), Perf_Parts_Maximum[Perf_Parts_Prediction], Average(Perf_Parts_Animations), Perf_Parts_Maximum[Perf_Parts_Animations], Average(Perf_Parts_Events), Perf_Parts_Maximum[Perf_Parts_Events], Average(Perf_Parts_Animations_Tick), Perf_Parts_Maximum[Perf_Parts_Animations_Tick], Average(Perf_Parts_Chams), Perf_Parts_Maximum[Perf_Parts_Chams], Average(Perf_Parts_Command), Perf_Parts_Maximum[Perf_Parts_Command], Average(Perf_Parts_Paint), Perf_Parts_Maximum[Perf_Parts_Paint], Perf_Parts_Calls[Perf_Parts_Paint], Frames <= 0 ? 0.f : (float)Ticks / Frames, Ticks == 0 ? 0.f : Perf_Parts_Focused_Ticks * 100.f / Ticks);

		__builtin_memset(Perf_Parts_Total, 0, sizeof(Perf_Parts_Total));

		__builtin_memset(Perf_Parts_Maximum, 0, sizeof(Perf_Parts_Maximum));

		__builtin_memset(Perf_Parts_Calls, 0, sizeof(Perf_Parts_Calls));

		Perf_Parts_Focused_Ticks = 0;

		Perf_Parts_Window_Real_Time = Global_Variables->Real_Time;

		Perf_Parts_Window_Frame_Count = Global_Variables->Frame_Count;
	}
}

void Redirected_Move(float Unknown_Parameter, __int8 Final)
{
	__int8 Timed = 0;

	if (*(void**)607867332 != nullptr)
	{
		Timed = 1;

		double Perf_Start = Statistics_Perf_Now();

		double Part_Start = Perf_Start;

		// Player_Chams for player materials the game has finished loading (see Precache.hpp)

		Precache_Apply_Pending();

		Part_Start = Perf_Parts_Add(Perf_Parts_Chams, Part_Start);

		Redirected_Read_Packets(Final);

		Part_Start = Perf_Parts_Add(Perf_Parts_Packets, Part_Start);

		using Run_Prediction_Type = void(__cdecl*)();

		Run_Prediction_Type(537158848)();

		Part_Start = Perf_Parts_Add(Perf_Parts_Prediction, Part_Start);

		using Update_Animations_Type = void(__cdecl*)();

		Update_Animations_Type(604212176)();

		Part_Start = Perf_Parts_Add(Perf_Parts_Animations, Part_Start);

		using Fire_Events_Type = void(__cdecl*)();

		Fire_Events_Type(537149456)();

		Part_Start = Perf_Parts_Add(Perf_Parts_Events, Part_Start);

		Update_Animation_Type = 1;

		Update_Animations_Type(604212176)();

		Update_Animation_Type = 0;

		Perf_Parts_Add(Perf_Parts_Animations_Tick, Part_Start);

		Statistics_Perf_Add(Statistics_Perf_Move, Perf_Start);

		Statistics_Perf_Tick();

		Perf_Parts_Tick(Statistics_Perf_Last[Statistics_Perf_Move], Perf_Parts_Game_In_Front());
	}

	double Command_Start = Statistics_Perf_Now();

	(decltype(&Redirected_Move)(Original_Move_Caller))(Unknown_Parameter, Final);

	if (Timed == 1)
	{
		Perf_Parts_Add(Perf_Parts_Command, Command_Start);
	}

	__int32 Player_Number = 0;

	Traverse_Players_Data_Label:
	{
		Players_Data[Player_Number].Simulated = 0;

		Player_Number += 1;

		if (Player_Number != sizeof(Players_Data) / sizeof(Player_Data_Structure))
		{
			goto Traverse_Players_Data_Label;
		}
	}
}
