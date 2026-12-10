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
bool Perf_Parts_Window_Ready = false;

// Packet reading split (Statistics.hpp) per PERF PARTS window: snapshots per read, reads with 2+ snapshots (they
// came bunched), and the time in my hooks inside the reads
__int32 Perf_Parts_Snapshots_Total;

__int32 Perf_Parts_Snapshots_Maximum;

__int32 Perf_Parts_Bunched_Reads;

double Perf_Parts_Hook_Total;

double Perf_Parts_Hook_Maximum;

void Perf_Parts_Note_Packet_Read()
{
	Perf_Parts_Snapshots_Total += Packet_Read_Snapshots;

	Perf_Parts_Snapshots_Maximum = max(Perf_Parts_Snapshots_Maximum, Packet_Read_Snapshots);

	Perf_Parts_Bunched_Reads += Packet_Read_Snapshots >= 2;

	Perf_Parts_Hook_Total += Packet_Read_Hook_Time;

	Perf_Parts_Hook_Maximum = max(Perf_Parts_Hook_Maximum, Packet_Read_Hook_Time);
}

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

void Perf_Parts_Reset_Window()
{
    std::fill(std::begin(Perf_Parts_Total), std::end(Perf_Parts_Total), 0.);
    std::fill(std::begin(Perf_Parts_Maximum), std::end(Perf_Parts_Maximum), 0.);
    std::fill(std::begin(Perf_Parts_Last), std::end(Perf_Parts_Last), 0.);
    std::fill(std::begin(Perf_Parts_Calls), std::end(Perf_Parts_Calls), 0);
    Perf_Parts_Focused_Ticks = Perf_Parts_Snapshots_Total = Perf_Parts_Snapshots_Maximum = Perf_Parts_Bunched_Reads = 0;
    Perf_Parts_Hook_Total = Perf_Parts_Hook_Maximum = 0.;
    Perf_Parts_Window_Real_Time = Perf_Parts_Last_Slow_Real_Time = 0.f;
    Perf_Parts_Window_Frame_Count = 0;
    Perf_Parts_Window_Ready = false;
}

void Perf_Parts_Tick(double Move_Time, __int8 In_Front)
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;
    if (Perf_Parts_Window_Ready && (Global_Variables->Real_Time < Perf_Parts_Window_Real_Time
        || Global_Variables->Frame_Count < Perf_Parts_Window_Frame_Count)) Perf_Parts_Reset_Window();

	Perf_Parts_Focused_Ticks += In_Front;

	// Forty-fifth round: only in front (3887 of the 4799 SLOW MOVE lines up to 22.11 were alt-tabbed, throttled ticks)

	if (Move_Time > 10.0 && In_Front == 1)
	{
		if (Global_Variables->Real_Time - Perf_Parts_Last_Slow_Real_Time > 1.f || Global_Variables->Real_Time < Perf_Parts_Last_Slow_Real_Time)
		{
			Perf_Parts_Last_Slow_Real_Time = Global_Variables->Real_Time;

			Statistics_Log("SLOW MOVE  -> %.2f ms: packets %.2f (%d snapshots, %d entity updates, %d game events; my hooks %.2f, the game %.2f), prediction %.2f, animations %.2f, events %.2f, animations (one tick) %.2f, chams %.2f | last frame took %.0f ms | game window in front: %s", Move_Time, Perf_Parts_Last[Perf_Parts_Packets], Packet_Read_Snapshots, Packet_Read_Entity_Updates, Packet_Read_Events, Packet_Read_Hook_Time, Perf_Parts_Last[Perf_Parts_Packets] - Packet_Read_Hook_Time, Perf_Parts_Last[Perf_Parts_Prediction], Perf_Parts_Last[Perf_Parts_Animations], Perf_Parts_Last[Perf_Parts_Events], Perf_Parts_Last[Perf_Parts_Animations_Tick], Perf_Parts_Last[Perf_Parts_Chams], Global_Variables->Absolute_Frame_Time * 1000.f, In_Front == 1 ? "yes" : "no");
		}
	}

	if (!Perf_Parts_Window_Ready)
	{
        Perf_Parts_Window_Ready = true;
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

		Statistics_Log("PERF PARTS -> Move avg/max ms: packets %.2f/%.2f, prediction %.2f/%.2f, animations %.2f/%.2f, events %.2f/%.2f, animations (one tick) %.2f/%.2f, chams %.2f/%.2f | command and send %.2f/%.2f | HUD and menu paint %.2f/%.2f (%d calls) | %.2f ticks per frame | game window in front %.0f%% of ticks | packet-read polls: %d snapshots in %d polls, at most %d in one, %d polls with 2+, my hooks inside avg/max %.2f/%.2f ms | own threads: log write max %.2f ms, commentator sound max %.2f ms", Average(Perf_Parts_Packets), Perf_Parts_Maximum[Perf_Parts_Packets], Average(Perf_Parts_Prediction), Perf_Parts_Maximum[Perf_Parts_Prediction], Average(Perf_Parts_Animations), Perf_Parts_Maximum[Perf_Parts_Animations], Average(Perf_Parts_Events), Perf_Parts_Maximum[Perf_Parts_Events], Average(Perf_Parts_Animations_Tick), Perf_Parts_Maximum[Perf_Parts_Animations_Tick], Average(Perf_Parts_Chams), Perf_Parts_Maximum[Perf_Parts_Chams], Average(Perf_Parts_Command), Perf_Parts_Maximum[Perf_Parts_Command], Average(Perf_Parts_Paint), Perf_Parts_Maximum[Perf_Parts_Paint], Perf_Parts_Calls[Perf_Parts_Paint], Frames <= 0 ? 0.f : (float)Ticks / Frames, Ticks == 0 ? 0.f : Perf_Parts_Focused_Ticks * 100.f / Ticks, Perf_Parts_Snapshots_Total, Ticks, Perf_Parts_Snapshots_Maximum, Perf_Parts_Bunched_Reads, Ticks == 0 ? 0.0 : Perf_Parts_Hook_Total / Ticks, Perf_Parts_Hook_Maximum, InterlockedExchange(&Statistics_Log_Write_Maximum_Us, 0) / 1000.0, InterlockedExchange(&Commentator_Sound_Maximum_Us, 0) / 1000.0);

		Perf_Parts_Snapshots_Total = 0;

		Perf_Parts_Snapshots_Maximum = 0;

		Perf_Parts_Bunched_Reads = 0;

		Perf_Parts_Hook_Total = 0.0;

		Perf_Parts_Hook_Maximum = 0.0;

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

		// Packet reading split (Statistics.hpp): the hooks inside count and time themselves while Active is set

		Packet_Read_Snapshots = 0;

		Packet_Read_Entity_Updates = 0;

		Packet_Read_Events = 0;

		Packet_Read_Hook_Time = 0.0;

		Packet_Read_Active = 1;

		Redirected_Read_Packets(Final);

		Packet_Read_Active = 0;

		Part_Start = Perf_Parts_Add(Perf_Parts_Packets, Part_Start);

		Perf_Parts_Note_Packet_Read();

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

		__int8 In_Front = Perf_Parts_Game_In_Front();

		Statistics_Perf_Tick(In_Front);

		Perf_Parts_Tick(Statistics_Perf_Last[Statistics_Perf_Move], In_Front);
	}

	double Command_Start = Statistics_Perf_Now();
    auto* V7_Player = *reinterpret_cast<void**>(607867332);
    auto* V7_Globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
    V7_Shift.Mode = std::clamp(Interface_V7_Shift_Mode.Integer, 0, 3);
    V7_Shift.Maximum = std::clamp(Interface_V7_Shift_Maximum.Integer, 0, 14);
    if (V7_Shift.Clean >= 3 && V7_Shift.Target() < V7_Shift.Maximum && V7_Shift.Stage < 3)
    { ++V7_Shift.Stage; V7_Shift.Clean = 0; V7_Shift.Charge = 0; V7_Shift.Armed = false; }
    V7_Shift.Interval = V7_Globals->Interval_Per_Tick;
    V7_Shift.Tick(V7_Globals->Real_Time);
    V7_Shift.Trial = V7_Shift.Waiting ? V7_Shift.Trial : false;
    V7_Shift.Charge = (std::min)(V7_Shift.Charge, V7_Shift.Maximum);
    bool Skip_Command = false;
    if (V7_Player && V7_Shift.Local_Ready && V7_Shift.Mode && !V7_Shift.Faulted && !V7_Shift.Waiting
        && V7_Shift.Target() > 0 && *reinterpret_cast<int*>(540627872) == 0)
    {
        const bool safe = V7_Can_Charge();
        if (!V7_Shift.Armed && safe && V7_Globals->Real_Time >= V7_Shift.Trial_After)
        {
            if (V7_Shift.Charge < V7_Shift.Target())
            {
                ++V7_Shift.Charge; Skip_Command = true; V7_Shift.Reason = "charging in cover";
            }
            else if (V7_Shift.Clean >= 3 && V7_Shift.Verified >= V7_Shift.Target())
            {
                V7_Shift.Armed = true; V7_Shift.Reason = "observed processing window ready";
            }
            else
                V7_Shift.Begin(V7_Shift.Charge, *reinterpret_cast<int*>(reinterpret_cast<unsigned int>(V7_Player) + 3592), true);
        }
        else if (!safe && !V7_Shift.Armed) { V7_Shift.Charge = 0; V7_Shift.Reason = "combat or movement has priority"; }
    }
    if (!V7_Shift.Mode || !V7_Shift.Maximum) { V7_Shift.Charge = 0; V7_Shift.Armed = false; }
    if (!Skip_Command)
    {
        (decltype(&Redirected_Move)(Original_Move_Caller))(Unknown_Parameter, Final);
        if (V7_Shift.In_Burst)
        {
            if (!V7_Shift.Emitted) V7_Shift.Fail("CL_Move did not produce the base command");
            const int extra = V7_Shift.Extra;
            for (int index = 1; index <= extra && V7_Shift.In_Burst && !V7_Shift.Faulted; ++index)
            {
                V7_Shift.Ordinal = index;
                const int before = V7_Shift.Emitted;
                (decltype(&Redirected_Move)(Original_Move_Caller))(0.f, index == extra ? 1 : 0);
                if (V7_Shift.In_Burst && V7_Shift.Emitted == before) V7_Shift.Fail("CL_Move did not produce a generated command");
            }
            if (V7_Shift.In_Burst && !V7_Shift.Waiting) V7_Shift.Fail("burst was not serialized within this move");
            if (!V7_Shift.Trial && !V7_Shift.Faulted)
                Statistics_Log("SHIFT OUTCOME -> shift %d | attacks created %d | %s | authoritative weapon feedback still required",
                    V7_Shift.Id, V7_Shift.Burst_Shots, V7_Shift.Burst_Shots >= 2 ? "two cooldown-eligible attempts"
                    : V7_Shift.Mode == 1 ? "weapon cooldown limited the second attempt" : "one shot with trailing commands");
            V7_Shift.In_Burst = false;
        }
    }

	if (Timed == 1)
	{
		Perf_Parts_Add(Perf_Parts_Command, Command_Start);
	}
    Runtime_Diagnostics_Report();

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
