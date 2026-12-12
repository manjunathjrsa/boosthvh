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
    Classic_Send_Cause Classic_Cause = Classic_No_Send;
    float Classic_Break_Distance = 0.f;
    float Classic_Break_Margin = 0.f;
    int Classic_Maximum = 0;
    bool Classic_Fast_Send = false;
    bool Classic_Repeated = false;

	// Local_Networked_Origin before this command: Hide_Shot puts it back when it turns a send into a choke

	float Previous_Networked_Origin[3];
};

// Same visibility/forecast policy as the non-Classic cover path.
inline bool Fakelag_Peek_Trigger(void* local, const float* origin, const float* velocity, float interval)
{
    if (Interface_Cover_Lag.Integer == 0 || !Defense_Vector_Valid(velocity, 4000.f)
        || std::hypot(velocity[0], velocity[1]) < 130.f) return false;
    const auto peek = Defense_Runtime_Peek(local, origin, Local_Networked_Origin, velocity, interval);
    return peek.Send();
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

		// r12.9.35 (Anti_Aim_Classic.hpp Classic_Packet_Start): the one classic packet policy. A fast group ends at the
		// 64-unit break (one command more only to avoid repeating the last length); a slow group (standing, ground, slow air)
		// holds Maximum, alternating 20/21. The mid-choke caps, the latency budget (4-9 command groups at a 180-220 ms round
		// trip: 39% head hits standing), the per-shooter extra choke and the peek send are gone from this path.
		static Classic_Packet_State Classic_Packets;
		static Classic_Packet_Group Classic_Group;
		const auto* Classic_Clock = *(Global_Variables_Structure**)607726732;
		const float Classic_Speed = __builtin_hypotf(Velocity[0], Velocity[1]);
		const float Classic_Interval = Classic_Clock ? Classic_Clock->Interval_Per_Tick : 0.f;
		const float Classic_Now = Classic_Clock ? Classic_Clock->Real_Time : 0.f;
		// Tightened break-LC margin (max 5.5 u instead of 16 u) avoids extra frozen air ticks per packet.
		const float Classic_Margin = Classic_Break_Margin(Prediction_Origin_Margin(Classic_Now));
		// Hide_Shot keeps one command of headroom under the configured maximum
		const __int32 Classic_Maximum = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1 && Classic_Config_Max >= 3
			? (std::max)(Classic_Minimum, Classic_Config_Max - 1)
			: Classic_Config_Max;
		if (Choked_Commands == 0)
			Classic_Group = Classic_Packet_Start(Classic_Packets, Classic_Speed, Classic_Interval, Classic_Margin, Classic_Maximum, Classic_Minimum);
		const bool Classic_Full = !Classic_Group.Fast;
		const __int32 Classic_Target = std::clamp(Classic_Group.Target, Classic_Minimum, Classic_Maximum);
		const __int32 Hide_Room = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1 ? Classic_Maximum : 0;

		Byte_Manager::Copy_Bytes(1, Fakelag->Previous_Networked_Origin, sizeof(Fakelag->Previous_Networked_Origin), Local_Networked_Origin);

		Fakelag->Hide_Shot_Active = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1
			&& Choked_Commands < Hide_Room;

		Fakelag->Planned_Choke = Classic_Full ? Classic_Target
			: Classic_Packet_Fast_Planned(Classic_Speed, Classic_Interval, Classic_Margin, Classic_Group.Avoid_Length, Classic_Minimum, Classic_Maximum);

		Fakelag->Controlled = false;

		Fakelag->Predicted_Send_Packet = 0;

		// CLASSIC PACKETS log (every 10 s): what the policy sent, by group kind
		static unsigned __int32 Log_Fast, Log_Slow, Log_Shot, Log_Fast_Sum, Log_Slow_Sum, Log_Flips_Base;
		static __int32 Log_Fast_Min = 99, Log_Fast_Max, Log_Slow_Min = 99, Log_Slow_Max;
		static float Log_Time;
		if (Classic_Now >= Log_Time + 10.f || Classic_Now < Log_Time)
		{
			if (Log_Fast + Log_Slow + Log_Shot != 0)
				Statistics_Log("CLASSIC PACKETS -> fast groups %u (avg %.1f, %d-%d choked) | slow groups %u (avg %.1f, %d-%d choked) | shot sends %u | fast/slow switches %u | maximum %d",
					Log_Fast, Log_Fast ? (float)Log_Fast_Sum / Log_Fast : 0.f, Log_Fast ? Log_Fast_Min : 0, Log_Fast_Max,
					Log_Slow, Log_Slow ? (float)Log_Slow_Sum / Log_Slow : 0.f, Log_Slow ? Log_Slow_Min : 0, Log_Slow_Max,
					Log_Shot, Classic_Packets.Flips - Log_Flips_Base, Classic_Maximum);
			Log_Fast = Log_Slow = Log_Shot = Log_Fast_Sum = Log_Slow_Sum = 0;
			Log_Fast_Min = Log_Slow_Min = 99; Log_Fast_Max = Log_Slow_Max = 0;
			Log_Flips_Base = Classic_Packets.Flips;
			Log_Time = Classic_Now;
		}

		if (Interface_Alternative.Integer == 1 && Force_Send_Packet == 1)
		{
			Force_Send_Packet = 0;

			Byte_Manager::Copy_Bytes(1, Local_Networked_Origin, sizeof(Local_Networked_Origin), Local_Origin);

			Send_Packet = 1;

			Fakelag_Send_Reason = 2;

			Classic_Packets.Note_Send(Choked_Commands);

			Log_Shot += 1;

			return;
		}

		Force_Send_Packet = 0;

		// A slow group sends at its target, or earlier once it has itself moved past the break (a takeoff that sped up
		// mid-group): fast air never sits frozen 14-21 commands (33% head hits per shot in that bucket)
		const Classic_Choke_Result Classic = Classic_Full
			? Classic_Choke_Decide(Choked_Commands, Classic_Minimum, Classic_Target, Local_Previous_Origin, Local_Origin, Local_Networked_Origin,
				nullptr, Classic_Margin, -1)
			: Classic_Choke_Decide(Choked_Commands, Classic_Minimum, Classic_Maximum, Local_Previous_Origin, Local_Origin, Local_Networked_Origin,
				nullptr, Classic_Margin, Classic_Group.Avoid_Length);

		Fakelag->Classic_Cause = Classic_Classify_Send(Classic.Send, Classic_Full, Choked_Commands, Classic_Maximum);
		Fakelag->Classic_Maximum = Classic_Maximum;
		if (Fakelag->Classic_Cause == Classic_Distance_Break)
		{
			const float X = Local_Origin[0] - Fakelag->Previous_Networked_Origin[0], Y = Local_Origin[1] - Fakelag->Previous_Networked_Origin[1], Z = Local_Origin[2] - Fakelag->Previous_Networked_Origin[2];
			Fakelag->Classic_Break_Distance = __builtin_sqrtf(X * X + Y * Y + Z * Z);
			Fakelag->Classic_Break_Margin = Classic_Margin;
		}

		Send_Packet = Classic.Send ? 1 : 0;
		Fakelag_Send_Reason = Classic.Send ? 1 : 0;

		if (Send_Packet != 0)
		{
			if (Classic_Group.Fast)
			{
				Fakelag->Classic_Fast_Send = true;
				Fakelag->Classic_Repeated = Classic_Packets.Last_Length == Choked_Commands;
				Log_Fast += 1; Log_Fast_Sum += Choked_Commands;
				Log_Fast_Min = (std::min)(Log_Fast_Min, Choked_Commands); Log_Fast_Max = (std::max)(Log_Fast_Max, Choked_Commands);
			}
			else
			{
				Log_Slow += 1; Log_Slow_Sum += Choked_Commands;
				Log_Slow_Min = (std::min)(Log_Slow_Min, Choked_Commands); Log_Slow_Max = (std::max)(Log_Slow_Max, Choked_Commands);
			}
			Classic_Packets.Note_Send(Choked_Commands);
		}

		Fakelag->Predicted_Send_Packet = Classic.Predicted_Send ? 1 : 0;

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
        const auto peek = Defense_Runtime_Peek(Local_Player, Local_Origin, Local_Networked_Origin,
            Velocity, Defense_Globals->Interval_Per_Tick);
        if (peek.Known)
        {
            Cover_Hold = peek.Hold();
            Cover_Send = peek.Send();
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
