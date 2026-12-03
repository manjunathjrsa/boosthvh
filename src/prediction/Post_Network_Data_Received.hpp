#include "Prediction_Timing.hpp"

struct Prediction_Field_Structure
{
	__int32 Type;

	char* Name;

	__int32 Offset[2];

	unsigned __int16 Size;

	__int8 Additional_Bytes_1[12];

	struct Prediction_Descriptor_Structure* Descriptor;

	__int32 Bytes;

	__int8 Additional_Bytes_2[12];
};

struct Prediction_Descriptor_Structure
{
	Prediction_Field_Structure* Fields;

	__int32 Size;

	__int8 Additional_Bytes_1[4];

	Prediction_Descriptor_Structure* Parent;

	__int8 Additional_Bytes_2[6];
};

struct Prediction_Copy_Structure
{
	__int8 Additional_Bytes_1[8];

	void* Source;

	__int8 Additional_Bytes_2[11];

	Prediction_Field_Structure* Field;

	__int8 Additional_Bytes_3[4];

	Prediction_Descriptor_Structure* Descriptor;

	__int8 Additional_Bytes_4[24];

	void Construct(void* Destination, void* Source, void* Handler)
	{
		using Construct_Type = void(__thiscall*)(void* Prediction_Copy, __int32 Type, void* Destination, __int8 Destination_Packed, void* Source, __int8 Source_Packed, __int8 Count_Errors, void* Unknown_Parameter_1, void* Unknown_Parameter_2, __int8 Report_Errors, void* Handler);

		Construct_Type(605209952)(this, 2, Destination, 0, Source, 1, 1, nullptr, nullptr, 1, Handler);
	}
};

Prediction_Copy_Structure Predicton_Copy;

bool Prediction_Compare_Acknowledged = false;

__int32 Compute_Flat_Offset(__int32* Offset, Prediction_Descriptor_Structure* Descriptor, void* Search_Field, __int32 Base_Offset)
{
	if (*Offset == 0)
	{
		if (Descriptor->Parent != nullptr)
		{
			Compute_Flat_Offset(Offset, Descriptor->Parent, Search_Field, Base_Offset);
		}

		// Fields 0 .. Size - 1 (the original also read Fields[Size], one past the end: for the cheat's own one-entry
		// m_surfaceFriction table that is whatever static data follows it, and a Type 10 there would recurse into garbage)

		__int32 Field_Number = 0;

		Traverse_Fields_Label:
		{
			if (Field_Number < Descriptor->Size)
			{
				Prediction_Field_Structure* Field = &Descriptor->Fields[Field_Number];

				if (Field == Search_Field)
				{
					*Offset = Base_Offset + Field->Offset[0];
				}
				else
				{
					if (Field->Type == 10)
					{
						Compute_Flat_Offset(Offset, Field->Descriptor, Search_Field, Base_Offset + Field->Offset[0]);
					}

					Field_Number += 1;

					goto Traverse_Fields_Label;
				}
			}
		}
	}

	return *Offset;
}

// ---------------------------------------------------------------------------------------------------------------
// Prediction errors (forty-fifth round, rubber-banding). Every snapshot the copy below compares the server's values
// for my player with what the client predicted for the same acknowledged command (FN_FIELD_COMPARE: class, field,
// type, networked, no error check, differs, within tolerance, value). A field that differs by more than its tolerance
// is a prediction error: the client snaps to the server's value, which is what rubber-banding is. Up to now they were
// not counted anywhere. Now each one is: a PREDICTION ERROR line (at most one a second) with the fields and my
// state, and a PREDICTION line every 10 s with the totals per field. Logging only, no behaviour change.
// ---------------------------------------------------------------------------------------------------------------

struct Prediction_Error_Field_Structure
{
	const char* Name;

	__int32 Count;
};

Prediction_Error_Field_Structure Prediction_Error_Fields[24];

__int32 Prediction_Error_Field_Count;

// This 10 s window: snapshots compared, snapshots with at least one error

__int32 Prediction_Error_Checked;

__int32 Prediction_Error_Snapshots;

float Prediction_Error_Window_Real_Time;

float Prediction_Error_Last_Line_Real_Time;

// The fields of the snapshot being compared

char Prediction_Error_Names[192];

__int32 Prediction_Error_Names_Size;

void Prediction_Error_Note(const char* Name)
{
	if (Name == nullptr)
	{
		Name = "?";
	}

	if (Prediction_Error_Names_Size < (__int32)sizeof(Prediction_Error_Names) - 40)
	{
		Prediction_Error_Names_Size += snprintf(Prediction_Error_Names + Prediction_Error_Names_Size, sizeof(Prediction_Error_Names) - Prediction_Error_Names_Size, Prediction_Error_Names_Size == 0 ? "%s" : ", %s", Name);
	}

	for (__int32 Index = 0; Index != Prediction_Error_Field_Count; Index += 1)
	{
		if (__builtin_strcmp(Prediction_Error_Fields[Index].Name, Name) == 0)
		{
			Prediction_Error_Fields[Index].Count += 1;

			return;
		}
	}

	if (Prediction_Error_Field_Count != sizeof(Prediction_Error_Fields) / sizeof(Prediction_Error_Fields[0]))
	{
		Prediction_Error_Fields[Prediction_Error_Field_Count] = { Name, 1 };

		Prediction_Error_Field_Count += 1;
	}
}

// After each snapshot's compare (Redirected_Post_Network_Data_Received)

void Prediction_Error_Snapshot_Done(__int32 Commands_Acknowledged, __int32 Packet_Acknowledged, __int32 Pending_Acknowledged)
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	float Real_Time = Global_Variables->Real_Time;

	Prediction_Error_Checked += 1;

	if (Prediction_Error_Names_Size != 0)
	{
		Prediction_Error_Snapshots += 1;

		if (Real_Time - Prediction_Error_Last_Line_Real_Time > 1.f || Real_Time < Prediction_Error_Last_Line_Real_Time)
		{
			Prediction_Error_Last_Line_Real_Time = Real_Time;

			char My_State[256];

			Statistics_Format_My_State(My_State, sizeof(My_State));

			Statistics_Log("PREDICTION ERROR -> %s | command %d | packet acks %d pending %d | me: %s",
                Prediction_Error_Names, Commands_Acknowledged, Packet_Acknowledged, Pending_Acknowledged, My_State);
		}

		Prediction_Error_Names_Size = 0;

		Prediction_Error_Names[0] = 0;
	}

	if (Prediction_Error_Window_Real_Time == 0.f || Real_Time < Prediction_Error_Window_Real_Time)
	{
		Prediction_Error_Window_Real_Time = Real_Time;
	}

	if (Real_Time - Prediction_Error_Window_Real_Time >= 10.f)
	{
		char Fields[512] = "none";

		__int32 Size = 0;

		for (__int32 Index = 0; Index != Prediction_Error_Field_Count && Size < (__int32)sizeof(Fields) - 48; Index += 1)
		{
			Size += snprintf(Fields + Size, sizeof(Fields) - Size, Index == 0 ? "%s %d" : ", %s %d", Prediction_Error_Fields[Index].Name, Prediction_Error_Fields[Index].Count);
		}

		Statistics_Log("PREDICTION -> %d of %d snapshots in 10 s had prediction errors (rubber-banding) | fields: %s | acknowledged history comparisons",
            Prediction_Error_Snapshots, Prediction_Error_Checked, Fields);

		Prediction_Error_Checked = 0;

		Prediction_Error_Snapshots = 0;

		Prediction_Error_Field_Count = 0;

		Prediction_Error_Window_Real_Time = Real_Time;
	}
}

void Predicton_Copy_Compare(const char* Class_Name, const char* Field_Name, const char* Field_Type, __int8 Networked, __int8 No_Error_Check, __int8 Differs, __int8 Within_Tolerance, const char* Value)
{
	if (Prediction_Compare_Acknowledged && Differs == 1 && Within_Tolerance == 0 && No_Error_Check == 0)
	{
		Prediction_Error_Note(Field_Name);
        if (V7_Shift.Checking_Prediction && Field_Name
            && (strstr(Field_Name, "m_vecOrigin") || strstr(Field_Name, "m_vecVelocity")))
            V7_Shift.Fail("acknowledged shift had a movement prediction correction");
	}

	if (Within_Tolerance == 1)
	{
		Prediction_Field_Structure* Field = Predicton_Copy.Field;

		static std::unordered_map<void*, __int32> Flat_Offsets;

		Byte_Manager::Copy_Bytes(1, (void*)(*(unsigned __int32*)607867332 + Compute_Flat_Offset(&Flat_Offsets[Field], Predicton_Copy.Descriptor, Field, 0)), Field->Bytes, (void*)((unsigned __int32)Predicton_Copy.Source + Field->Offset[1]));
	}
}

void* Original_Post_Network_Data_Received_Caller;

void __thiscall Redirected_Post_Network_Data_Received(void* Unknown_Parameter, __int32 Commands_Acknowledged)
{
	double Hook_Start = Packet_Read_Hook_Start();

	void* Local_Player = *(void**)607867332;
    if (!Local_Player)
    {
        Packet_Read_Hook_End(Hook_Start, &Packet_Read_Snapshots);
        (decltype(&Redirected_Post_Network_Data_Received)(Original_Post_Network_Data_Received_Caller))(Unknown_Parameter, Commands_Acknowledged);
        return;
    }
    const int Raw_Tickbase = *reinterpret_cast<int*>(reinterpret_cast<unsigned int>(Local_Player) + 3592);
	Commands_Acknowledged = max(0, Commands_Acknowledged);

    // Verified in client.dll: CPrediction::PostNetworkDataReceived at
    // 0x2412B220 adds packet acks to this+0x14, then passes that total to
    // C_BaseEntity::PostNetworkDataReceived (0x24043640). The latter reads
    // history at entity+0x2BC and requires original data at entity+0x424.
    const int Pending_Acknowledged = *reinterpret_cast<const int*>(reinterpret_cast<unsigned int>(Unknown_Parameter) + 0x14);
    const auto Frame_Choice = Prediction_Select_Frame(Pending_Acknowledged, Commands_Acknowledged);
    void* Prediction_Frame = nullptr;
    const auto Frames = reinterpret_cast<void* const*>(reinterpret_cast<unsigned int>(Local_Player) + 700);
    if (Frame_Choice.Valid && Frames[90]) Prediction_Frame = Frames[Frame_Choice.Index];
    V7_Shift.Checking_Prediction = Frame_Choice.Comparable && V7_Shift.Waiting
        && V7_Shift.Ack_Command >= V7_Shift.Last && V7_Shift.Ack_Command - V7_Shift.Last <= 90;

	if (Prediction_Frame != nullptr)
	{
        // The original-network slot is still copied for tolerance handling.
        // It has no acknowledged command prediction to grade for errors.
        Prediction_Compare_Acknowledged = Frame_Choice.Comparable;
		Predicton_Copy.Construct(Local_Player, Prediction_Frame, (void*)Predicton_Copy_Compare);

		using Transfer_Data_Type = __int32(__thiscall*)(Prediction_Copy_Structure* Prediction_Copy, void* Unknown_Parameter, __int32 Entity_Number, Prediction_Descriptor_Structure* Descriptor);

		Transfer_Data_Type(605218912)(&Predicton_Copy, nullptr, -1, (Prediction_Descriptor_Structure*)607768164);
        Prediction_Compare_Acknowledged = false;

		if (Interface_Statistics_Log.Integer == 1 && Frame_Choice.Comparable)
		{
			Prediction_Error_Snapshot_Done(Frame_Choice.Commands, Commands_Acknowledged, Pending_Acknowledged);
		}
		else
		{
			Prediction_Error_Names_Size = 0;
		}
	}

    if (!Prediction_Frame && V7_Shift.Checking_Prediction) V7_Shift.Fail("acknowledged shift has no prediction frame");
    V7_Shift.Checking_Prediction = false;
    V7_Shift.Observe_Prediction(Raw_Tickbase, (*(Global_Variables_Structure**)607726732)->Real_Time);

	// One snapshot read (Statistics.hpp, packet reading split); my part is the copy above, not the original below

	Packet_Read_Hook_End(Hook_Start, &Packet_Read_Snapshots);

	(decltype(&Redirected_Post_Network_Data_Received)(Original_Post_Network_Data_Received_Caller))(Unknown_Parameter, Commands_Acknowledged);
}
