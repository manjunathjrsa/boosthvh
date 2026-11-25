float Update_Animation_Angles[2];

// ---------------------------------------------------------------------------------------------------------------
// Pitch arms (forty-second round). The client gets his pitch mod 360 (0-360), the server uses what his command sent:
// over 180 it subtracts 360 once, then clamps to [-90, 90] (player_command.cpp, see Resolve_Pitch below). A fake
// pitch such as -298.8 arrives here as 61.2, but the server clamps it to -90 (up), so the head the aimbot aims at is
// not where the server has it. noctorix (#1, 2026-11-20) held 61.20 for minutes: head-aimed shots that hit him
// landed on the head 1 time and on the chest 13 times (88.99: 33 head, 43 chest; pitch near 0: 20 head, 5 chest).
// For each network value the candidates are: as received (or Resolve_Pitch's 90), -90, +90. Only hits are counted
// (a hit tells the height, a miss mostly tells the position). The value moves to the next candidate after 3
// chest/stomach hits with under a quarter of the hits on the head. Real pitches change all the time and start
// over with every new value; four values per player are remembered (a fake pitch comes back after each shot of his,
// which sends his real pitch), so this only builds up on pitches he returns to. Sixteen values are now retained;
// serialized head shots protect their pitch entries until delayed feedback can arrive. Candidates within 20 degrees of the
// one tried are skipped.
// ---------------------------------------------------------------------------------------------------------------

// Resolve_Pitch's case: a networked value in (180, 180.5] is the server's +90

__int8 Pitch_Arm_Resolved(float Network_Pitch)
{
	return Interface_Resolve_Pitch.Integer == 1 && Network_Pitch > 180.f && Network_Pitch <= 180.5f;
}

float Pitch_Arm_Candidate(float Network_Pitch, __int32 Arm)
{
	if (Arm == 1)
	{
		return -90.f;
	}

	if (Arm == 2 || Pitch_Arm_Resolved(Network_Pitch) == 1)
	{
		return 90.f;
	}

	return std::clamp(Network_Pitch > 180.f ? Network_Pitch - 360.f : Network_Pitch, -90.f, 90.f);
}

// The slot of this network value, or -1 (Create 1: take the least recently seen one for it)

__int32 Pitch_Arm_Slot(Player_Data_Structure* Player_Data, float Network_Pitch, __int8 Create)
{
	if (!Combat_Angle_Finite(Network_Pitch)) return -1;

	for (__int32 Index = 0; Index != Pitch_Slot_Count; Index += 1)
	{
		if (Player_Data->Pitch_Slot_Seen[Index] != 0 && Pitch_Key_Matches(Player_Data->Pitch_Slot_Key[Index], Network_Pitch))
		{
			if (Create == 1)
			{
				Player_Data->Pitch_Slot_Clock += 1;

				Player_Data->Pitch_Slot_Seen[Index] = Player_Data->Pitch_Slot_Clock;
			}

			return Index;
		}
	}

	if (Create == 0)
	{
		return -1;
	}

	const float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;
	int Oldest = -1;
	bool Oldest_Has_Evidence = true;
	for (int Index = 0; Index < Pitch_Slot_Count; ++Index)
	{
		if (Player_Data->Pitch_Slot_Seen[Index] == 0) { Oldest = Index; break; }
		float Protected = Player_Data->Pitch_Slot_Protected_Until[Index];
		if (Protected > Now && Protected <= Now + 2.f) continue;
		bool Has_Evidence = Player_Data->Pitch_Slot_Heads[Index] + Player_Data->Pitch_Slot_Bodies[Index] > 0.f;
		if (Oldest < 0 || (Oldest_Has_Evidence && !Has_Evidence)
			|| (Has_Evidence == Oldest_Has_Evidence && Player_Data->Pitch_Slot_Seen[Index] < Player_Data->Pitch_Slot_Seen[Oldest]))
		{
			Oldest = Index;
			Oldest_Has_Evidence = Has_Evidence;
		}
	}
	if (Oldest < 0) return -1;

	Player_Data->Pitch_Slot_Clock += 1;

	Player_Data->Pitch_Slot_Key[Oldest] = Network_Pitch;

	Player_Data->Pitch_Slot_Arm[Oldest] = 0;

	Player_Data->Pitch_Slot_Heads[Oldest] = 0.f;

	Player_Data->Pitch_Slot_Bodies[Oldest] = 0.f;
	Player_Data->Pitch_Slot_Protected_Until[Oldest] = 0.f;

	Player_Data->Pitch_Slot_Seen[Oldest] = Player_Data->Pitch_Slot_Clock;

	return Oldest;
}

// Called after serialization, once the final record-owned pitch snapshot is
// known. Never replace an active arm with a delayed shot's obsolete choice.
void Pitch_Arm_Protect(int Target, unsigned int Epoch, float Network_Pitch, int Arm, float Used_Pitch, float Now)
{
	if (Target <= 0 || Target >= 65 || Epoch != V7_Model_Epoch[Target] || Arm < 0 || Arm > 2
		|| !Pitch_Feedback_Matches(Used_Pitch, Pitch_Arm_Candidate(Network_Pitch, Arm))) return;
	auto* Data = &Players_Data[Target];
	int Slot = Pitch_Arm_Slot(Data, Network_Pitch, 0);
	if (Slot < 0)
	{
		Slot = Pitch_Arm_Slot(Data, Network_Pitch, 1);
		if (Slot < 0) return;
		Data->Pitch_Slot_Arm[Slot] = Arm;
	}
	if (Pitch_Feedback_Matches(Used_Pitch, Pitch_Arm_Candidate(Network_Pitch, Data->Pitch_Slot_Arm[Slot])))
		Data->Pitch_Slot_Protected_Until[Slot] = Now + 1.5f;
}

void Pitch_Feedback_Audit(int Target, int Result)
{
	static unsigned int Session;
	static int Accepted, Missing, Changed;
	static float Last;
	if (Session != V7_Session) { Session = V7_Session; Accepted = Missing = Changed = 0; Last = 0.f; }
	if (Result == 0) ++Accepted;
	else if (Result == 1) ++Missing;
	else ++Changed;
	const float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;
	if (Now < Last || Now - Last >= 5.f)
	{
		Statistics_Log("PITCH FEEDBACK -> last target #%d | session accepted %d, missing key %d, changed arm %d | cache %d values, serialized shots protected 1.5 s",
			Target, Accepted, Missing, Changed, Pitch_Slot_Count);
		Last = Now;
	}
}

// The arm in use for his current network pitch (0 when none is kept)

__int32 Pitch_Arm_Current(Player_Data_Structure* Player_Data)
{
	__int32 Slot = Pitch_Arm_Slot(Player_Data, Player_Data->Network_Pitch, 0);

	return Slot == -1 ? 0 : Player_Data->Pitch_Slot_Arm[Slot];
}

// The pitch to write into his eye angles for the animation and bones (the network value itself when arm 0 and no
// Resolve_Pitch: nothing is written then)

float Pitch_Arm_Pitch(Player_Data_Structure* Player_Data, __int8 New_Value)
{
	__int32 Slot = New_Value == 1 ? Pitch_Arm_Slot(Player_Data, Player_Data->Network_Pitch, 1) : Pitch_Arm_Slot(Player_Data, Player_Data->Network_Pitch, 0);

	__int32 Arm = Slot == -1 ? 0 : Player_Data->Pitch_Slot_Arm[Slot];

	if (Arm == 0 && Pitch_Arm_Resolved(Player_Data->Network_Pitch) == 0)
	{
		return Player_Data->Network_Pitch;
	}

	return Pitch_Arm_Candidate(Player_Data->Network_Pitch, Arm);
}

void Statistics_Log(const char* Format, ...);

// A head-aimed shot of mine hit him (Statistics.hpp): Hitgroup 1 head, 2 chest, 3 stomach; Network_Pitch as when I fired

void Pitch_Arm_Learn(__int32 Target, float Network_Pitch, float Used_Pitch, __int32 Hitgroup)
{
	if (Target <= 0 || Target >= 65 || Hitgroup < 1 || Hitgroup > 3)
	{
		return;
	}

	Player_Data_Structure* Player_Data = &Players_Data[Target];

	__int32 Slot = Pitch_Arm_Slot(Player_Data, Network_Pitch, 0);

	if (Slot == -1)
	{
		Pitch_Feedback_Audit(Target, 1);
		return;
	}

	// A delayed result belongs to the pitch used when the shot was fired.
	float Current_Pitch = Pitch_Arm_Candidate(Network_Pitch, Player_Data->Pitch_Slot_Arm[Slot]);
	if (!Pitch_Feedback_Matches(Used_Pitch, Current_Pitch))
	{
		Pitch_Feedback_Audit(Target, 2);
		return;
	}
	Pitch_Feedback_Audit(Target, 0);

	if (Hitgroup == 1)
	{
		Player_Data->Pitch_Slot_Heads[Slot] += 1.f;
	}
	else
	{
		Player_Data->Pitch_Slot_Bodies[Slot] += 1.f;
	}

	if (Player_Data->Pitch_Slot_Bodies[Slot] < 3.f || Player_Data->Pitch_Slot_Heads[Slot] * 3.f >= Player_Data->Pitch_Slot_Bodies[Slot])
	{
		return;
	}

	float Tried = Pitch_Arm_Candidate(Network_Pitch, Player_Data->Pitch_Slot_Arm[Slot]);

	__int32 Arm = Player_Data->Pitch_Slot_Arm[Slot];

	for (__int32 Step = 0; Step != 2; Step += 1)
	{
		Arm = (Arm + 1) % 3;

		if (__builtin_fabsf(Pitch_Arm_Candidate(Network_Pitch, Arm) - Tried) >= 20.f)
		{
			break;
		}
	}

	Statistics_Log("PITCH ARM -> #%d | network pitch %.2f | %.0f head, %.0f chest/stomach hits at %.0f: now trying %.0f", Target, Network_Pitch, Player_Data->Pitch_Slot_Heads[Slot], Player_Data->Pitch_Slot_Bodies[Slot], Tried, Pitch_Arm_Candidate(Network_Pitch, Arm));

	Player_Data->Pitch_Slot_Arm[Slot] = Arm;

	Player_Data->Pitch_Slot_Heads[Slot] = 0.f;

	Player_Data->Pitch_Slot_Bodies[Slot] = 0.f;
}

__int8 Update_Animation_Type;

void* Original_Update_Animation_Caller;

void __thiscall Redirected_Update_Animation(void* Player)
{
	if (Player == *(void**)607867332)
	{
		Byte_Manager::Copy_Bytes(1, (void*)((unsigned __int32)Player + 4124), sizeof(Update_Animation_Angles), Update_Animation_Angles);
	}
	else
	{
		// Resolve_Pitch: the fake pitch this cheat uses itself (Angle_X 180). The server takes the user command's 180,
		// "if > 180 subtract 360" does not apply, and clamps to +90: looking down (player_command.cpp FinishMove).
		// The networked angle arrives quantized as ~180.09, so the client's animation subtracts 360 and clamps to -90:
		// looking up, and the aimbot aims at a head that is not there. A real pitch never arrives in (180, 180.5].
		// The value is only resent when it changes, so the replacement stays until he changes his pitch.

		Player_Data_Structure* Player_Data = &Players_Data[*(__int32*)((unsigned __int32)Player + 80)];

		float* Eye_Pitch = (float*)((unsigned __int32)Player + 4124);

		// A value other than the one written last is a new one from the server

		__int8 New_Value = 0;

		if (Player_Data->Pitch_Written == 0 || *Eye_Pitch != Player_Data->Pitch_Applied)
		{
			Player_Data->Network_Pitch = *Eye_Pitch;

			Player_Data->Pitch_Resolved = 0;

			Player_Data->Pitch_Written = 0;

			Player_Data->Pitch_Resolved = Pitch_Arm_Resolved(*Eye_Pitch);

			New_Value = 1;
		}

		// Every update: the arm can change between two network values (Pitch_Arm_Learn)

		float Wanted = Pitch_Arm_Pitch(Player_Data, New_Value);

		if (Wanted != *Eye_Pitch)
		{
			*Eye_Pitch = Wanted;

			Player_Data->Pitch_Applied = Wanted;

			Player_Data->Pitch_Written = 1;
		}
	}

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	float Previous_Frame_Time = Global_Variables->Frame_Time;

	Global_Variables->Frame_Time = Global_Variables->Interval_Per_Tick * Update_Animation_Type;

	*(float*)((unsigned __int32)Player + 96) = Global_Variables->Time - Global_Variables->Frame_Time;

	(decltype(&Redirected_Update_Animation)(Original_Update_Animation_Caller))(Player);

	Global_Variables->Frame_Time = Previous_Frame_Time;
}
