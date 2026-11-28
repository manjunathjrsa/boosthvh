void Redirected_Send_Move()
{
	struct Message_Structure
	{
		__int8 Message[76];

		void Construct(__int8* Data, unsigned __int32 Size)
		{
			Byte_Manager::Set_Bytes(1, Message, sizeof(Message), 0);

			*(void**)Message = (void*)539887964;

			*(void**)((unsigned __int32)Message + 52) = Data;

			*(__int32*)((unsigned __int32)Message + 56) = Size;

			*(__int32*)((unsigned __int32)Message + 60) = Size * 8;
		}
	};

	Message_Structure Message;

	__int8 Data[4000];

	Message.Construct(Data, sizeof(Data));

	__int32 Choked_Commands = *(__int32*)540627872;

	__int32 Commands_Queue = min(Choked_Commands + 1, 15);

	*(__int32*)((unsigned __int32)&Message + 20) = Commands_Queue;

	__int32 Extra_Commands_Queue = Choked_Commands + 1 - Commands_Queue;

	__int32 Backup_Commands = min(Extra_Commands_Queue, 7);

	// Forty-fifth round: past 15 new + 7 backup commands the rest never reaches the server, and the client corrects
	// to where the server has me (rubber-banding). The cheat's own groups stay at Maximum_Choked_Commands (14 by
	// default), so this only shows if the cap was raised or the engine choked on top (rate).

	if (Extra_Commands_Queue > Backup_Commands)
	{
		static float Last_Lost_Real_Time;

		float Real_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

		if (Real_Time - Last_Lost_Real_Time > 1.f || Real_Time < Last_Lost_Real_Time)
		{
			Last_Lost_Real_Time = Real_Time;

			Statistics_Log("COMMANDS LOST -> %d choked: %d of %d commands did not fit in the packet (15 new + 7 backup) and were never sent", Choked_Commands, Extra_Commands_Queue - Backup_Commands, Choked_Commands + 1);
		}
	}

	*(__int32*)((unsigned __int32)&Message + 16) = Backup_Commands;

	__int32 From_Command_Number = -1;

	__int32 Next_Command_Number = *(__int32*)540627868 + Choked_Commands + 2;

	__int32 To_Command_Number = Next_Command_Number - Commands_Queue - Backup_Commands;
	const __int32 First_Command_Number = To_Command_Number;

	Write_Command_Label:
	{
		using Write_Command_Type = __int8(__thiscall*)(void* Client, void* Data, __int32 From, __int32 To, void* Unknown_Parameter);

		if (Write_Command_Type(604533440)(*(void**)540494868, (void*)((unsigned __int32)&Message + 52), From_Command_Number, To_Command_Number, nullptr) == 0)
		{
			Statistics_Log("SHOT DELIVERY -> command serialization failed at %d; packet not submitted", To_Command_Number);
            if (V7_Shift.In_Burst) V7_Shift.Fail("command serialization failed");
			return;
		}

		From_Command_Number = To_Command_Number;

		To_Command_Number += 1;

		if (To_Command_Number != Next_Command_Number)
		{
			goto Write_Command_Label;
		}
	}

	void* Network_Channel = *(void**)540608912;

	*(__int32*)((unsigned __int32)Network_Channel + 8) += Extra_Commands_Queue;

	*(__int32*)((unsigned __int32)Network_Channel + 28) = 0;

	using Send_Message_Type = void(__thiscall*)(void* Network_Channel, void* Message, void* Unknown_Parameter);

	Send_Message_Type(537917776)(Network_Channel, &Message, nullptr);
    Defense_Packets.Reset(); // A new plan begins only after actual message submission.
    const float Submitted_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;
    Defense_Context Submitted_Context;
    float Submitted_Origin[3];
    const bool Defense_Known = Defense_Submissions.Submit(
        static_cast<unsigned int>(First_Command_Number), static_cast<unsigned int>(Next_Command_Number),
        Submitted_Time, Submitted_Context, Submitted_Origin);
    Submitted_Context.Choked = Choked_Commands;
    if (Defense_Known)
    {
        Statistics_On_Send(Submitted_Origin, Choked_Commands);
        Submitted_Context.Send_Distance = Statistics_Last_Send_Distance;
        ++Defense_Submitted_Known;
    }
    else ++Defense_Submitted_Unknown;
    // Unknown final commands explicitly end the previous known interval.
    // Never extend old anti-aim evidence across an unobserved submission.
    Defense_Packet_History.Record_Context(Submitted_Context);
    static float Next_Defense_Delivery_Log = 0.f;
    if (Submitted_Time >= Next_Defense_Delivery_Log || Submitted_Time < Next_Defense_Delivery_Log - 10.f)
    {
        Statistics_Log("DEFENSE DELIVERY -> known %u unknown %u | final input %d context %s | actual choked %d | serialized/submitted, not server acknowledgement",
            Defense_Submitted_Known, Defense_Submitted_Unknown, Next_Command_Number - 1,
            Defense_Known ? "matched" : "unknown", Choked_Commands);
        if (Defense_Known && Submitted_Context.Packet_Controlled)
            Statistics_Log("DEFENSE RESULT -> planned choke %d actual %d | displacement %.1f units | crossed 64 %d | desired %.1f modeled %.1f | animation estimate valid %d",
                Submitted_Context.Planned_Choke, Choked_Commands, Submitted_Context.Send_Distance,
                Submitted_Context.Send_Distance > 64.f, Submitted_Context.Desired_Desync,
                Submitted_Context.Modeled_Desync, Submitted_Context.Animation_Valid);
        Next_Defense_Delivery_Log = Submitted_Time + 10.f;
    }
    V7_Shift.Serialized(First_Command_Number, Next_Command_Number - 1,
        (*(Global_Variables_Structure**)607726732)->Real_Time);
	for (int Index = 0; Index < Statistics_Pending_Count(); ++Index)
	{
		auto* Shot = Statistics_Pending_At(Index);
		if (!Shot->Serialized && Combat_Command_In_Packet(Shot->Input_Command, First_Command_Number, Next_Command_Number))
		{
			Shot->Serialized = 1;
            if (V7_Peek.Anchored) V7_Peek.Returning = true;
			float Delay = max(0.f, (*(Global_Variables_Structure**)607726732)->Real_Time - Shot->Fire_Real_Time);
			Statistics_Log("SHOT DELIVERY -> serial %d | input %d | serialized and packet submitted (not server acknowledgement) | command delay %.0f ms", Shot->Serial, Shot->Input_Command, Delay * 1000.f);
            if (Shot->Shift_Id) Statistics_Log("SHIFT SHOT -> session %u shift %d | serial %d | ordinal %d | input %d | serialized; weapon result pending",
                V7_Session, Shot->Shift_Id, Shot->Serial, Shot->Shift_Ordinal, Shot->Input_Command);
		}
	}
}
