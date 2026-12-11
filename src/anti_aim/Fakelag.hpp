#include "Latency_Budget.hpp"

// Fakelag: whether this command is sent or choked (forty-fifth round). This was the middle of
// Redirected_Copy_Command (Copy_Command.hpp) and is moved here unchanged, one indent less: the choke cap
// (Boost_Combat_Policy::Choke_Target), Lag_Exploit, Hide_Shot, Cover_Lag and the send at 64 units.
// Send_Packet and Force_Send_Packet are Copy_Command's statics (Hide_Shot and the shot code there set them too); what
// the rest of Copy_Command reads afterwards comes back in Fakelag_Structure.

// Where the server has me: the origin of the last sent command (was a static in Copy_Command)

float Local_Networked_Origin[3];

// r12.9.33: why this command's packet goes out, for the FAKELAG SENDS log (Copy_Command.hpp): 0 unknown, 1 the group
// reached its length, 2 a shot (Alternative / Hide_Shot), 3 the jump fix, 4 a double-tap burst, 5 the peek send
__int32 Fakelag_Send_Reason;

struct Fakelag_Structure
{
	__int8 Predicted_Send_Packet;

	__int8 Hide_Shot_Active;
    int Planned_Choke = 0;
    bool Controlled = false;

	// Local_Networked_Origin before this command: Hide_Shot puts it back when it turns a send into a choke

	float Previous_Networked_Origin[3];
};

// Peek-aware budget reset: when moving fast behind wall cover and choked >= 4 ticks, check whether 3 ticks ahead
// enters the nearest threat's line of sight so we send once in cover and enter the peek with a fresh choke budget.
inline bool Fakelag_Peek_Trigger(void* Local_Player, const float* Local_Origin, const float* Velocity, float Interval)
{
	if (!Local_Player || !Local_Origin || !Velocity || Interval <= 0.f || Interface_Cover_Lag.Integer == 0) return false;
	if (__builtin_hypotf(Velocity[0], Velocity[1]) < 130.f) return false;
	auto* Globals = *(Global_Variables_Structure**)607726732;
	if (!Globals) return false;

	void* Nearest = nullptr;
	float Best_Dist_Sq = 1e30f;
	const __int32 Local_Team = *(__int32*)((unsigned __int32)Local_Player + 144);
	for (__int32 Num = 1; Num <= Globals->Maximum_Clients && Num < 65; ++Num)
	{
		if (Players_Data[Num].Priority == -1) continue;
		void* Enemy = *(void**)((unsigned __int32)607973860 + ((Num - 4097) << 4));
		if (!Enemy || Enemy == Local_Player || *(__int8*)((unsigned __int32)Enemy + 135) != 0
			|| *(__int8*)((unsigned __int32)Enemy + 320) != 0
			|| *(__int32*)((unsigned __int32)Enemy + 144) == Local_Team) continue;
		const float* E_Org = (const float*)((unsigned __int32)Enemy + 668);
		const float Dx = E_Org[0] - Local_Origin[0], Dy = E_Org[1] - Local_Origin[1], Dz = E_Org[2] - Local_Origin[2];
		const float D2 = Dx * Dx + Dy * Dy + Dz * Dz;
		if (D2 < Best_Dist_Sq) { Best_Dist_Sq = D2; Nearest = Enemy; }
	}
	if (!Nearest) return false;

	const float* Enemy_Org = (const float*)((unsigned __int32)Nearest + 668);
	float Enemy_Eye[3] = { Enemy_Org[0], Enemy_Org[1], Enemy_Org[2] + 64.f };
	const float Head_Z = (*(__int32*)((unsigned __int32)Local_Player + 692) & 2) ? 46.f : 64.f;
	float Now_Head[3] = { Local_Origin[0], Local_Origin[1], Local_Origin[2] + Head_Z };
	Autowall_Trace_Structure Trace_Now;
	Autowall_Trace_Line_World(Enemy_Eye, Now_Head, &Trace_Now);
	if (Trace_Now.Fraction >= 0.98f) return false;

	const float Ahead_Time = Interval * 3.f;
	float Ahead_Head[3] = {
		Local_Origin[0] + Velocity[0] * Ahead_Time,
		Local_Origin[1] + Velocity[1] * Ahead_Time,
		Local_Origin[2] + Velocity[2] * Ahead_Time + Head_Z
	};
	Autowall_Trace_Structure Trace_Ahead;
	Autowall_Trace_Line_World(Enemy_Eye, Ahead_Head, &Trace_Ahead);
	return Trace_Ahead.Fraction >= 0.98f;
}

void Fakelag_Decide(void* Local_Player, float* Local_Origin, float* Local_Previous_Origin, float* Velocity, __int32 Choked_Commands, __int8& Send_Packet, __int8& Force_Send_Packet, Fakelag_Structure* Fakelag)
{
	__int8 Predicted_Send_Packet = 0;

    if (V7_Shift.In_Burst)
    {
        Byte_Manager::Copy_Bytes(1, Fakelag->Previous_Networked_Origin, sizeof(Fakelag->Previous_Networked_Origin), Local_Networked_Origin);
        Force_Send_Packet = 0;
        Send_Packet = 0;
        Fakelag->Planned_Choke = (std::min)(Choked_Commands + (std::max)(0, V7_Shift.Extra - V7_Shift.Ordinal), 21);
        Fakelag->Controlled = false;
        Fakelag->Predicted_Send_Packet = 0;
        Fakelag->Hide_Shot_Active = 0;
        return;
    }

	// Anti_Aim_Classic 1 (Anti_Aim_Classic.hpp): the old Segregation choke rule and nothing else. The aimbot's own send
	// rules stay as they are: with Alternative 1 a shot goes out at once and the command after it too (Send_Packet 2),
	// and Hide_Shot sends the command after a choked shot (Force_Send_Packet).

	if (Interface_Anti_Aim_Classic.Integer == 1)
	{
		Defense_Packets.Reset();

		const __int32 Classic_Config_Max = std::clamp(Interface_Maximum_Choked_Commands.Integer, 0, 21);

		const __int32 Classic_Minimum = std::clamp(Interface_Minimum_Choked_Commands.Integer, 0, Classic_Config_Max);

		static __int32 Classic_Group_Cap = 14;
		// r12.9.28: the lengths of my last two packet groups (Anti_Aim_Classic.hpp Classic_Group_Rhythm), and for the log how
		// many fast groups repeated the one before
		static Classic_Group_Rhythm Classic_Rhythm;
		static unsigned __int32 Rhythm_Groups, Rhythm_Repeats;
		const auto* Classic_Clock = *(Global_Variables_Structure**)607726732;
		const float Classic_Speed = __builtin_hypotf(Velocity[0], Velocity[1]);
		// r12.9.33 (Anti_Aim_Classic.hpp Classic_Full_Choke_Target): long groups at every speed, no 64-unit send
		// r12.9.34 (Anti_Aim_Classic.hpp Classic_Adaptive_Fast_Group): mode 2 decides at each group's start whether this
		// group ends at the 64-unit break (fast) or is held near the maximum (slow, standing)
		static bool Classic_Group_Fast = false;
		const __int32 Classic_Full_Mode = Interface_Classic_Full_Choke.Integer;
		if (Classic_Full_Mode != 2) Classic_Group_Fast = false;
		else if (Choked_Commands == 0)
			Classic_Group_Fast = Classic_Clock && Classic_Adaptive_Fast_Group(Classic_Speed, Classic_Clock->Interval_Per_Tick,
				Classic_Break_Margin(Prediction_Origin_Margin(Classic_Clock->Real_Time)), Classic_Config_Max);
		const bool Classic_Full = Classic_Full_Mode == 1 || (Classic_Full_Mode == 2 && !Classic_Group_Fast);

		if (Classic_Full || Classic_Full_Mode == 2) Classic_Group_Cap = Classic_Config_Max;
		else if (Choked_Commands == 0 || Classic_Group_Cap > Classic_Config_Max || Classic_Group_Cap < Classic_Minimum
			|| (Interface_Classic_Mid_Choke.Integer == 1 && Classic_Speed >= 480.f && Classic_Group_Cap < (std::min)(14, Classic_Config_Max)))
		{
			if (Interface_Classic_Mid_Choke.Integer == 1 && Classic_Config_Max > 0)
			{
				const __int32 Learned_Limit = Interface_Break_Lag_Maximum.Integer > 0
					? Interface_Break_Lag_Maximum.Integer
					: (std::max)(Break_Lag_Current(Classic_Clock ? Classic_Clock->Real_Time : 0.f, Classic_Speed),
						Classic_Speed >= 480.f ? 14 : 7);
				Classic_Group_Cap = Classic_Adaptive_Group_Cap(Classic_Speed,
					Classic_Clock ? Classic_Clock->Interval_Per_Tick : 0.01f,
					Classic_Minimum, Classic_Config_Max, Learned_Limit, Choke_Random_U32());
			}
			else
			{
				Classic_Group_Cap = Classic_Config_Max;
			}
		}
		const __int32 Classic_Maximum = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1 && Classic_Group_Cap >= 3
			? (std::min)(Classic_Group_Cap, (std::max)(Classic_Minimum, Classic_Config_Max - 1))
			: Classic_Group_Cap;
		// Keep Hide_Shot headroom bounded strictly within the active Classic_Maximum ceiling.
		const __int32 Hide_Room = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1 ? Classic_Maximum : 0;

		Byte_Manager::Copy_Bytes(1, Fakelag->Previous_Networked_Origin, sizeof(Fakelag->Previous_Networked_Origin), Local_Networked_Origin);

		Fakelag->Hide_Shot_Active = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1
			&& Choked_Commands < Hide_Room;

		Fakelag->Planned_Choke = Classic_Maximum;

		Fakelag->Controlled = false;

		Fakelag->Predicted_Send_Packet = 0;

		if (Interface_Alternative.Integer == 1 && Force_Send_Packet == 1)
		{
			Force_Send_Packet = 0;

			Byte_Manager::Copy_Bytes(1, Local_Networked_Origin, sizeof(Local_Networked_Origin), Local_Origin);

			Send_Packet = 1;

			Fakelag_Send_Reason = 2;

			Classic_Rhythm.Note_Send(Choked_Commands);

			return;
		}

		Force_Send_Packet = 0;

		// r8: 0..Anti_Aim_Classic_Jitter extra commands once the group is past 64 units, drawn at each group's start
		// (Anti_Aim_Classic.hpp). 0 is the old source's send on the first command past 64 units.

		static __int32 Classic_Extra_Left;
		static __int32 Classic_Full_Target = -1;

		if (Classic_Full && (Choked_Commands == 0 || Classic_Full_Target < Classic_Minimum || Classic_Full_Target > Classic_Maximum))
			Classic_Full_Target = Classic_Full_Choke_Target(Classic_Minimum, Classic_Maximum, Classic_Rhythm.Last, Choke_Random_U32());

		if (Choked_Commands == 0 && !Classic_Full)
		{
			// r12.9.16: the faced shooter's learned level (Anti_Bruteforce.hpp), capped by Anti_Aim_Classic_Jitter.
			// When moving fast in air/bhop (>= 305 u/s), add occasional 0..1 extra tick cycle jitter when enabled so
			// fixed break lengths do not feed enemy Rhythm_Lead packet predictors.
			const __int32 Classic_Jitter = Anti_Aim_Classic_Jitter_For(Classic_Pitch_Target);
			const unsigned int Rng = Choke_Random_U32();
			// r12.9.28: fast, the extra commands also keep this group's length off the last one's (Classic_Group_Extra)
			Classic_Extra_Left = Classic_Group_Extra(Classic_Rhythm, Classic_Speed, Classic_Clock->Interval_Per_Tick,
				Classic_Break_Margin(Prediction_Origin_Margin(Classic_Clock->Real_Time)), Classic_Minimum, Classic_Maximum,
				Classic_Jitter, Interface_Anti_Aim_Classic_Jitter.Integer, Rng);
		}

		// Tightened break-LC margin (max 5.5 u instead of 16 u) avoids extra frozen air ticks per packet.
		const float Classic_Margin = Classic_Break_Margin(Prediction_Origin_Margin(Classic_Clock->Real_Time));
		// r12.9.29: fast, a group never repeats the length of the one before (Classic_Choke_Decide Avoid_Length), even
		// when the speed moved since Classic_Group_Extra drew this group's extra commands
		const __int32 Classic_Avoid_Length = Classic_Speed >= 305.f && Interface_Anti_Aim_Classic_Jitter.Integer >= 1
			&& Classic_Clock->Interval_Per_Tick > 0.f && Classic_Clock->Interval_Per_Tick <= 0.1f ? Classic_Rhythm.Last : -1;
		if (Classic_Full) Fakelag->Planned_Choke = Classic_Full_Target;
		else if (Classic_Speed >= 305.f && Classic_Clock->Interval_Per_Tick > 0.f)
		{
			const int Break_Ticks = static_cast<int>(std::ceil((64.f + Classic_Margin) / (Classic_Speed * Classic_Clock->Interval_Per_Tick)));
			int Planned = Break_Ticks + Classic_Extra_Left;
			if (Classic_Avoid_Length >= 0 && Planned - 1 == Classic_Avoid_Length) Planned += 1;
			Fakelag->Planned_Choke = std::clamp(Planned, Classic_Minimum, Classic_Maximum);
		}

		const Classic_Choke_Result Classic = Classic_Full
			? Classic_Full_Choke_Decide(Choked_Commands, Classic_Full_Target, Local_Origin, Local_Networked_Origin)
			: Classic_Choke_Decide(Choked_Commands, Classic_Minimum, Classic_Maximum, Local_Previous_Origin, Local_Origin, Local_Networked_Origin, &Classic_Extra_Left, Classic_Margin, Classic_Avoid_Length);

		{
			static unsigned __int32 Break_Sends, Cap_Sends;
			static float Break_Distance, Break_Margin_Sum, Break_Margin_Maximum, Break_Log_Time;
			if (Classic.Send)
			{
				const float X = Local_Origin[0] - Fakelag->Previous_Networked_Origin[0], Y = Local_Origin[1] - Fakelag->Previous_Networked_Origin[1], Z = Local_Origin[2] - Fakelag->Previous_Networked_Origin[2];
				if (Choked_Commands < Classic_Maximum)
				{
					Break_Sends += 1;
					Break_Distance += __builtin_sqrtf(X * X + Y * Y + Z * Z);
					Break_Margin_Sum += Classic_Margin;
					Break_Margin_Maximum = (std::max)(Break_Margin_Maximum, Classic_Margin);
				}
				else Cap_Sends += 1;
			}
			if (Classic_Clock->Real_Time >= Break_Log_Time + 10.f || Classic_Clock->Real_Time < Break_Log_Time)
			{
				if (Break_Sends + Cap_Sends != 0)
					Statistics_Log("FAKELAG BREAK -> sends past 64 units %u (avg %.1f units, margin avg %.2f max %.2f from origin corrections) | sends at the %d-command cap %u | fast groups %u, same length as the one before %u",
						Break_Sends, Break_Sends ? Break_Distance / Break_Sends : 0.f, Break_Sends ? Break_Margin_Sum / Break_Sends : 0.f, Break_Margin_Maximum, Classic_Maximum, Cap_Sends, Rhythm_Groups, Rhythm_Repeats);
				Break_Sends = Cap_Sends = 0;
				Rhythm_Groups = Rhythm_Repeats = 0;
				Break_Distance = Break_Margin_Sum = Break_Margin_Maximum = 0.f;
				Break_Log_Time = Classic_Clock->Real_Time;
			}
		}

		bool Peek_Reset = false;
		if (Interface_Classic_Peek_Send.Integer == 1 && !Classic.Send && Choked_Commands >= max(Classic_Minimum, 4) && Choked_Commands + 2 < Classic_Maximum)
		{
			const float Classic_Interval = (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick;
			Peek_Reset = Fakelag_Peek_Trigger(Local_Player, Local_Origin, Velocity, Classic_Interval);
			if (Peek_Reset)
			{
				Byte_Manager::Copy_Bytes(1, Local_Networked_Origin, sizeof(Local_Networked_Origin), Local_Origin);
			}
		}

		Send_Packet = (Classic.Send || Peek_Reset) ? 1 : 0;
		Fakelag_Send_Reason = Classic.Send ? 1 : Peek_Reset ? 5 : 0;

		if (Send_Packet != 0)
		{
			if (Classic_Speed >= 305.f)
			{
				Rhythm_Groups += 1;
				Rhythm_Repeats += Classic_Rhythm.Last == Choked_Commands ? 1u : 0u;
			}
			Classic_Rhythm.Note_Send(Choked_Commands);
		}

		Fakelag->Predicted_Send_Packet = (Classic.Predicted_Send || Peek_Reset) ? 1 : 0;

		return;
	}


	__int32 Maximum_Choked_Commands = Interface_Maximum_Choked_Commands.Integer;
    const auto* Defense_Globals = *(Global_Variables_Structure**)607726732;
    const float Defense_Now = Defense_Globals->Real_Time;
    const float Incoming_Age = Defense_Now - V7_Last_Incoming;
    const float Firing_Age = Defense_Now - V7_Last_Shot;
    const bool Pressure = (Incoming_Age >= 0.f && Incoming_Age < 1.f)
        || (Firing_Age >= 0.f && Firing_Age < .35f);
    const bool Duck_Active = Fake_Duck_Last <= Defense_Now
        && Defense_Now - Fake_Duck_Last <= 2.f * Defense_Globals->Interval_Per_Tick;
    const bool Reactive = Interface_Defense_Controller.Integer == 1 && Interface_Alternative.Integer == 1
        && Interface_Lag_Exploit.Integer == 0 && !Duck_Active && !V7_Shift.In_Burst
        && V7_Manual_Direction == 0 && !V7_Invert && Interface_Minimum_Choked_Commands.Integer <= 7
        && *(__int8*)((unsigned __int32)Local_Player + 308) == 2
        && Combat_Angle_Finite(Velocity[0]) && Combat_Angle_Finite(Velocity[1])
        && Combat_Angle_Finite(Defense_Globals->Interval_Per_Tick)
        && Defense_Globals->Interval_Per_Tick > 0.f && Defense_Globals->Interval_Per_Tick <= .05f;


	// BOOST-only fakelag: a stationary 21-command choke leaves a perfectly
	// usable old position for almost a quarter second.  While moving, send as
	// soon as projected displacement clears the 64-unit lag-compensation limit.
	//
	// Twenty-third round, against fakelag predictors: a friend's cheat times my packets after a round (the log:
	// head hits per shot of an enemy rise from 6% over his first 40 shots at me in a session to 10-16% after 120).
	// With a fixed rule (send at the first command past 64 units, or at a fixed cap) the moment of every packet
	// follows from my speed. Each packet group draws its own length: Choke_Jitter 0-3 more commands in the short
	// window (4-7).
	//
	// Twenty-seventh round: the wait after the break is gone, and a break that needs more than Break_Lag_Maximum
	// commands isn't tried (Boost_Combat_Policy::Choke_Target has the numbers). Every command the server keeps
	// me on one spot is a command an enemy can shoot that spot: broken groups of 4-7 commands took 45 head hits
	// in 1,191 enemy shots (3.8%), groups of 8 and more 43 in 345 (12.5%). The wait turned a 6-7 command break
	// into 8-9. Choke_Jitter still varies the short (unbroken) groups.

	static __int32 Choke_Jitter;

	// Break_Lag_Jitter: extra commands to choke once this group is past 64 units (drawn per group)
	static __int32 Break_Extra_Left;

	if (Choked_Commands == 0)
	{
		Choke_Jitter = Choke_Random_U32() % 4;

		__int32 Break_Jitter = std::clamp(Interface_Break_Lag_Jitter.Integer, 0, 6);

		Break_Extra_Left = Break_Jitter != 0 ? (__int32)(Choke_Random_U32() % (unsigned __int32)(Break_Jitter + 1)) : 0;
	}

	float* Choke_Velocity = (float*)((unsigned __int32)Local_Player + 224);
	float Choke_Speed = __builtin_hypotf(Choke_Velocity[0], Choke_Velocity[1]);
	// The arm selection below can change; store it after selecting this command.
    if (Reactive)
    {
        if (!Defense_Packets.Active)
        {
            Defense_Packets.Target = Defense_Packet_Controller::Choose(Interface_Maximum_Choked_Commands.Integer,
                Interface_Minimum_Choked_Commands.Integer, Choke_Speed, Defense_Globals->Interval_Per_Tick,
                Pressure, Choke_Random_U32());
            Defense_Packets.Active = true;
        }
        Maximum_Choked_Commands = std::clamp(Defense_Packets.Target, 1,
            std::clamp(Interface_Maximum_Choked_Commands.Integer, 1, 21));
        // A stopped path must not retain a planned moving-player break.
        if (Pressure && Choke_Speed < 300.f)
            Maximum_Choked_Commands = (std::max)(std::clamp(Interface_Minimum_Choked_Commands.Integer, 1,
                Maximum_Choked_Commands), (std::min)(Maximum_Choked_Commands, 4 + (Choke_Jitter & 1)));
    }
    else
    {
        Defense_Packets.Reset();
	Maximum_Choked_Commands = Boost_Combat_Policy::Choke_Target(Choke_Speed, (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick, Maximum_Choked_Commands, Choke_Jitter, Break_Lag_Current((*(Global_Variables_Structure**)607726732)->Real_Time, Choke_Speed));

	Break_Lag_History.Record((*(Global_Variables_Structure**)607726732)->Real_Time, Choke_Speed, Break_Lag_Arm, Break_Lag_Fast_Arm);
    }
	// Lag_Exploit (Alternative 1): every packet group as long as the engine can deliver. Send_Move.hpp puts at most
	// 15 new and 7 backup commands in one packet, so 21 choked is the ceiling; more would be lost (rubber-banding).
	// Between packets the server keeps me on the spot the last one left me, and moving I jump far past 64 units
	// at each packet, so the server can't move me back to an old record: an enemy has to predict where my next
	// packet puts me. The length is drawn per group from [Lag_Exploit_Minimum, Maximum_Choked_Commands], so a
	// predictor can't time my packets from a fixed cycle (his Packet_Phase-style confidence needs a steady
	// rhythm). There is no early send at 64 units and no Cover_Lag. A shot still goes out at once (the server
	// needs it): with Hide_Shot it is choked one command and sent with the next, which starts a new group.

	static __int32 Lag_Exploit_Target;

	__int8 Lag_Exploit_Active = Interface_Lag_Exploit.Integer == 1 && Interface_Alternative.Integer == 1;

	{
		static __int8 Lag_Exploit_Logged = -1;

		if (Lag_Exploit_Active != Lag_Exploit_Logged)
		{
			Lag_Exploit_Logged = Lag_Exploit_Active;

			Statistics_Log("LAG EXPLOIT -> %s", Lag_Exploit_Active == 1 ? "on: random packet groups, no early send at 64 units" : (Interface_Lag_Exploit.Integer == 1 ? "off: needs Alternative 1" : "off"));
		}
	}

	if (Lag_Exploit_Active == 1)
	{
		__int32 High = std::clamp(Interface_Maximum_Choked_Commands.Integer, 1, 21);

		__int32 Low = std::clamp(Interface_Lag_Exploit_Minimum.Integer, 1, High);

		if (Choked_Commands == 0 || Lag_Exploit_Target < Low || Lag_Exploit_Target > High)
		{
			Lag_Exploit_Target = Fake_Clone_Extrap_Fakelag_Cap(Choke_Speed,
				Interface_Minimum_Choked_Commands.Integer,
				Interface_Maximum_Choked_Commands.Integer,
				Interface_Lag_Exploit_Minimum.Integer,
				true,
				Interface_Fake_Clone.Integer != 0,
				Choke_Random_U32());
		}

		Maximum_Choked_Commands = Lag_Exploit_Target;
	}

	// Hide_Shot can turn this command's "send" back into a choke: the origin recorded as sent is then put back
    if (!Reactive && !Lag_Exploit_Active && V7_Network.Valid)
    {
        const int Before = Maximum_Choked_Commands;
        Maximum_Choked_Commands = Defense_Exposure_Limit(Before, Interface_Maximum_Choked_Commands.Integer,
            Choke_Speed, V7_Network.Raw_Outgoing, Pressure, Duck_Active,
            Interface_Break_Lag_Maximum.Integer == 0, static_cast<unsigned int>(Choke_Jitter));
        static float Next_Log = 0.f;
        if (Before != Maximum_Choked_Commands && (Defense_Now >= Next_Log || Defense_Now < Next_Log - 5.f))
        {
            Statistics_Log("FAKELAG PRESSURE -> cap %d -> %d | speed %.0f latency %.0f ms | recent exposure | active duck %d | firing send rules retained",
                Before, Maximum_Choked_Commands, Choke_Speed, V7_Network.Raw_Outgoing * 1000.f, Duck_Active);
            Next_Log = Defense_Now + 5.f;
        }
    }

	float Previous_Networked_Origin[3];

	Byte_Manager::Copy_Bytes(1, Previous_Networked_Origin, sizeof(Previous_Networked_Origin), Local_Networked_Origin);

	// Hide_Shot only chokes the shot if there is room left to choke one more command; otherwise the shot is sent
	// on its own and the server runs it one tick earlier, so the target tick must not be shifted either

	__int8 Hide_Shot_Active = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1 && Choked_Commands < Maximum_Choked_Commands;

	// Cover_Lag (with Alternative 1). Between two packets the server keeps me where the last one put me, and an enemy
	// with a low ping shoots that spot directly (log: hit rate on me 50% at 300-800 u/s, where that is 80-210 ms).
	// Breaking lag compensation can't shorten it: the next packet has to be 64 units further on. What can be chosen
	// is where that spot is:
	// - hidden from every enemy now but in sight two ticks ahead: send now, so the server leaves me behind the cover;
	// - in sight now while the spot the server has me at is hidden: keep choking (up to Maximum_Choked_Commands)
	//   instead of sending at 64 units, so I cross the open ground while the server still has me behind the cover.
	// In the open (the last sent spot is in sight too) nothing changes. A shot still sends as before.

	__int8 Cover_Hold = 0;

	__int8 Cover_Send = 0;

	// Seen() costs up to 3 traces per enemy, twice. Its results are only read in the Alternative 1 branch below,
	// past the forced sends and within [Minimum, Maximum) choked commands: elsewhere the traces were thrown away.

	__int8 Cover_Needed = Lag_Exploit_Active == 0 && Interface_Alternative.Integer == 1 && Send_Packet != 2 && Force_Send_Packet == 0 && Choked_Commands >= Interface_Minimum_Choked_Commands.Integer && Choked_Commands < Maximum_Choked_Commands;

	if (Interface_Cover_Lag.Integer == 1 && Cover_Needed == 1)
	{
		auto Seen = [&](float* Origin) -> __int8
		{
			__int32 Enemy_Number = 1;

			Traverse_Enemies_Label:
			{
				void* Enemy = *(void**)((unsigned __int32)607973860 + ((Enemy_Number - 4097) << 4));

				if (Enemy != nullptr)
				{
					if (Enemy != Local_Player)
					{
						if (*(__int8*)((unsigned __int32)Enemy + 135) == 0)
						{
							if (*(__int32*)((unsigned __int32)Enemy + 144) != *(__int32*)((unsigned __int32)Local_Player + 144))
							{
								if (*(__int8*)((unsigned __int32)Enemy + 320) == 0)
								{
									float* Enemy_Origin = (float*)((unsigned __int32)Enemy + 668);

									float Enemy_Eye[3] = { Enemy_Origin[0], Enemy_Origin[1], Enemy_Origin[2] + 64.f };

									// My head, chest and shins

									float Heights[3] = { 60.f, 36.f, 10.f };

									for (float Height : Heights)
									{
										float Point[3] = { Origin[0], Origin[1], Origin[2] + Height };

										Autowall_Trace_Structure Trace;

										Autowall_Trace_Line(Enemy_Eye, Point, Enemy, &Trace);

										if (Trace.Fraction == 1.f || Trace.Entity == Local_Player)
										{
											return 1;
										}
									}
								}
							}
						}
					}
				}

				if (Enemy_Number != (*(Global_Variables_Structure**)607726732)->Maximum_Clients)
				{
					Enemy_Number += 1;

					goto Traverse_Enemies_Label;
				}
			}

			return 0;
		};

		if (Seen(Local_Origin) == 1)
		{
			Cover_Hold = Seen(Local_Networked_Origin) == 0;
		}
		else
		{
			float Ahead = (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick * 2.f;

			float Next_Origin[3] = { Local_Origin[0] + Velocity[0] * Ahead, Local_Origin[1] + Velocity[1] * Ahead, Local_Origin[2] + Velocity[2] * Ahead };

			Cover_Send = Seen(Next_Origin);
		}
	}

	if (Interface_Alternative.Integer == 0)
	{
		Force_Send_Packet = 0;

		__int32 Predicted_Choked_Commands = Choked_Commands + 1;

		if (Choked_Commands < Interface_Minimum_Choked_Commands.Integer)
		{
			Send_Packet = 0;

			if (Predicted_Choked_Commands == Interface_Minimum_Choked_Commands.Integer)
			{
				Predicted_Send_Packet = 1;

				if (Predicted_Choked_Commands < Maximum_Choked_Commands)
				{
					Predicted_Send_Packet = __builtin_powf(Local_Networked_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Origin[2], 2.f) > 4096.f;
				}
			}
		}
		else
		{
			if (Choked_Commands >= Maximum_Choked_Commands)
			{
				goto Send_Packet_Label;
			}

			Send_Packet = __builtin_powf(Local_Networked_Origin[0] - Local_Previous_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Previous_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Previous_Origin[2], 2.f) > 4096.f;

			if (Send_Packet == 0)
			{
				Predicted_Send_Packet = __builtin_powf(Local_Networked_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Origin[2], 2.f) > 4096.f;

				if (Predicted_Choked_Commands == Maximum_Choked_Commands)
				{
					Predicted_Send_Packet = 1;
				}
			}
			else
			{
				Send_Packet_Label:
				{
					Byte_Manager::Copy_Bytes(1, Local_Networked_Origin, sizeof(Local_Networked_Origin), Local_Origin);

					Send_Packet = 1;
				}
			}
		}
	}
	else
	{
		if (Send_Packet == 2)
		{
			goto Send_Packet_Label;
		}

		if (Force_Send_Packet == 1)
		{
			Force_Send_Packet = 0;

			goto Send_Packet_Label;
		}

		// Reserve at least 1 choke slot for Hide_Shot in non-classic mode so ready shots never leak raw aim angles.
		const __int32 Group_Ceiling = ((Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1 && Maximum_Choked_Commands >= 2)
			? Maximum_Choked_Commands - 1 : Maximum_Choked_Commands;
		if (Choked_Commands >= Interface_Minimum_Choked_Commands.Integer)
		{
			if (Choked_Commands >= Group_Ceiling)
			{
				goto Send_Packet_Label;
			}

			if (Cover_Send == 1)
			{
				goto Send_Packet_Label;
			}

			// Lag_Exploit: no send at 64 units, the group runs to its drawn length

			if (Cover_Hold == 0 && Lag_Exploit_Active == 0 && !Reactive)
			{
				if (__builtin_powf(Local_Networked_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Origin[2], 2.f) > 4096.f)
				{
					// Past the break: send now, or after this group's Break_Lag_Jitter extra commands (never past the cap;
					// the check above already sends at Maximum_Choked_Commands)

					if (Break_Extra_Left > 0 && Choked_Commands + 1 < Maximum_Choked_Commands)
					{
						Break_Extra_Left -= 1;
					}
					else
					{
						goto Send_Packet_Label;
					}
				}
			}
		}

		Send_Packet = 0;
	}

    Fakelag->Planned_Choke = Maximum_Choked_Commands;
    Fakelag->Controlled = Reactive;
	Fakelag->Predicted_Send_Packet = Predicted_Send_Packet;

	Fakelag->Hide_Shot_Active = Hide_Shot_Active;

	Byte_Manager::Copy_Bytes(1, Fakelag->Previous_Networked_Origin, sizeof(Fakelag->Previous_Networked_Origin), Previous_Networked_Origin);
}
