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
// is a prediction error. Movement-field differences may indicate corrections, while spectator movement, tickbase,
// weapon and lifecycle differences need their own context. Up to now they were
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
int Prediction_Error_Inactive_Checked;
int Prediction_Error_Inactive_Snapshots;
int Prediction_Error_Movement_Snapshots;
int Prediction_Error_Tickbase_Without_Movement;
bool Prediction_Error_Current_Movement;
bool Prediction_Error_Current_Tickbase;
unsigned int Prediction_Error_Session;
bool Prediction_Error_Logging;

float Prediction_Error_Window_Real_Time;

float Prediction_Error_Last_Line_Real_Time;

// The fields of the snapshot being compared

char Prediction_Error_Names[192];

__int32 Prediction_Error_Names_Size;

// v7.6.33: how large the position/velocity corrections are. 73 of the v7.6.32 session's 160 PREDICTION ERROR lines
// were m_vecVelocity + m_vecNetworkOrigin in the air at 450-1250 u/s, acknowledging 5-8 commands each (2.7% of all
// snapshots), but nothing recorded their size, so precision-level noise could not be told from a real rubber-band
// (collision, a lost command, a server-side push). Per snapshot the largest difference between the networked and
// the predicted value (units, u/s); per 10 s window a size histogram.

float Prediction_Error_Current_Origin = -1.f, Prediction_Error_Current_Velocity = -1.f;

float Prediction_Error_Origin_Max, Prediction_Error_Velocity_Max;

int Prediction_Error_Origin_Sizes[4], Prediction_Error_Velocity_Sizes[4];

int Prediction_Error_Size_Bucket(float Value, float Small, float Medium, float Large)
{
	return Value < Small ? 0 : Value < Medium ? 1 : Value < Large ? 2 : 3;
}

void Prediction_Error_Reset_Sizes()
{
	Prediction_Error_Origin_Max = Prediction_Error_Velocity_Max = 0.f;
	__builtin_memset(Prediction_Error_Origin_Sizes, 0, sizeof(Prediction_Error_Origin_Sizes));
	__builtin_memset(Prediction_Error_Velocity_Sizes, 0, sizeof(Prediction_Error_Velocity_Sizes));
}

void Prediction_Error_Begin()
{
	const float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;
	const bool Logging = Interface_Statistics_Log.Integer == 1;
	if (Prediction_Error_Session != V7_Session || Prediction_Error_Logging != Logging
		|| Now < Prediction_Error_Window_Real_Time)
	{
		Prediction_Error_Checked = Prediction_Error_Snapshots = Prediction_Error_Field_Count = 0;
		Prediction_Error_Inactive_Checked = Prediction_Error_Inactive_Snapshots = 0;
		Prediction_Error_Movement_Snapshots = Prediction_Error_Tickbase_Without_Movement = 0;
		Prediction_Error_Window_Real_Time = Now;
		Prediction_Error_Last_Line_Real_Time = 0.f;
		Prediction_Error_Reset_Sizes();
	}
	Prediction_Error_Current_Origin = Prediction_Error_Current_Velocity = -1.f;
	Prediction_Error_Session = V7_Session;
	Prediction_Error_Logging = Logging;
	Prediction_Error_Current_Movement = Prediction_Error_Current_Tickbase = false;
	Prediction_Error_Names_Size = 0;
	Prediction_Error_Names[0] = 0;
}

void Prediction_Error_Note(const char* Name)
{
	if (Name == nullptr)
	{
		Name = "?";
	}
	Prediction_Error_Current_Movement |= strstr(Name, "m_vecVelocity") != nullptr
		|| strstr(Name, "m_vecNetworkOrigin") != nullptr || strcmp(Name, "m_vecOrigin") == 0;
	Prediction_Error_Current_Tickbase |= strcmp(Name, "m_nTickBase") == 0;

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

void Prediction_Error_Snapshot_Done(__int32 Commands_Acknowledged)
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	float Real_Time = Global_Variables->Real_Time;
	const auto Local_Player = (unsigned __int32)*(void**)607867332;
	const int Life_State = Local_Player ? *(unsigned char*)(Local_Player + 135) : -1;
	const int Move_Type = Local_Player ? *(unsigned char*)(Local_Player + 308) : -1;
	const bool Inactive = Life_State != 0 || Move_Type == 10;

	Prediction_Error_Checked += 1;
	Prediction_Error_Inactive_Checked += Inactive;

	if (Prediction_Error_Names_Size != 0)
	{
		Prediction_Error_Snapshots += 1;
		Prediction_Error_Inactive_Snapshots += Inactive;
		Prediction_Error_Movement_Snapshots += Prediction_Error_Current_Movement;

		if (Prediction_Error_Current_Origin >= 0.f)
		{
			Prediction_Error_Origin_Sizes[Prediction_Error_Size_Bucket(Prediction_Error_Current_Origin, 1.f, 8.f, 32.f)] += 1;
			Prediction_Error_Origin_Max = (std::max)(Prediction_Error_Origin_Max, Prediction_Error_Current_Origin);
		}

		if (Prediction_Error_Current_Velocity >= 0.f)
		{
			Prediction_Error_Velocity_Sizes[Prediction_Error_Size_Bucket(Prediction_Error_Current_Velocity, 10.f, 50.f, 200.f)] += 1;
			Prediction_Error_Velocity_Max = (std::max)(Prediction_Error_Velocity_Max, Prediction_Error_Current_Velocity);
		}
		Prediction_Error_Tickbase_Without_Movement += Prediction_Error_Current_Tickbase && !Prediction_Error_Current_Movement;

		if (Real_Time - Prediction_Error_Last_Line_Real_Time > 1.f || Real_Time < Prediction_Error_Last_Line_Real_Time)
		{
			Prediction_Error_Last_Line_Real_Time = Real_Time;

			char My_State[256];

			Statistics_Format_My_State(My_State, sizeof(My_State));

			char Size_Text[96] = "";

			if (Prediction_Error_Current_Origin >= 0.f || Prediction_Error_Current_Velocity >= 0.f)
			{
				snprintf(Size_Text, sizeof(Size_Text), " | corrected by: origin %.2f units, velocity %.1f u/s",
					(std::max)(Prediction_Error_Current_Origin, 0.f), (std::max)(Prediction_Error_Current_Velocity, 0.f));
			}

			Statistics_Log("PREDICTION ERROR -> %s | command %d | %s | local life state %d (0 alive), move type %d%s", Prediction_Error_Names, Commands_Acknowledged, My_State, Life_State, Move_Type, Size_Text);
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

		// Tickbase, ammo and spawn-field differences do not by themselves
		// establish a positional correction. Report trajectory fields separately.
		Statistics_Log("PREDICTION -> %d of %d acknowledged snapshots in 10 s differed beyond tolerance | position/velocity mismatch snapshots %d | tickbase mismatch without position/velocity %d | dead/observer snapshots %d compared, %d differed | fields: %s | correction sizes: origin <1 %d, 1-8 %d, 8-32 %d, 32+ %d units (max %.1f); velocity <10 %d, 10-50 %d, 50-200 %d, 200+ %d u/s (max %.0f)",
			Prediction_Error_Snapshots, Prediction_Error_Checked, Prediction_Error_Movement_Snapshots,
			Prediction_Error_Tickbase_Without_Movement, Prediction_Error_Inactive_Checked, Prediction_Error_Inactive_Snapshots, Fields,
			Prediction_Error_Origin_Sizes[0], Prediction_Error_Origin_Sizes[1], Prediction_Error_Origin_Sizes[2], Prediction_Error_Origin_Sizes[3], Prediction_Error_Origin_Max,
			Prediction_Error_Velocity_Sizes[0], Prediction_Error_Velocity_Sizes[1], Prediction_Error_Velocity_Sizes[2], Prediction_Error_Velocity_Sizes[3], Prediction_Error_Velocity_Max);
		Prediction_Error_Reset_Sizes();

		Prediction_Error_Checked = 0;

		Prediction_Error_Snapshots = 0;
		Prediction_Error_Inactive_Checked = Prediction_Error_Inactive_Snapshots = 0;

		Prediction_Error_Field_Count = 0;
		Prediction_Error_Movement_Snapshots = Prediction_Error_Tickbase_Without_Movement = 0;

		Prediction_Error_Window_Real_Time = Real_Time;
	}
}

void Predicton_Copy_Compare(const char* Class_Name, const char* Field_Name, const char* Field_Type, __int8 Networked, __int8 No_Error_Check, __int8 Differs, __int8 Within_Tolerance, const char* Value)
{
	if (Differs == 1 && Within_Tolerance == 0 && No_Error_Check == 0)
	{
        if (Field_Name && (strstr(Field_Name, "m_vecOrigin") || strstr(Field_Name, "m_vecNetworkOrigin")
            || strstr(Field_Name, "m_vecVelocity")))
            Anti_Aim_Animation.Reset();
		if (Interface_Statistics_Log.Integer == 1) Prediction_Error_Note(Field_Name);

		// v7.6.33: the size of a position/velocity correction (networked value against the predicted frame, read at
		// the addresses the tolerated-field copy below uses)
		const bool Origin_Field = Field_Name && (strcmp(Field_Name, "m_vecOrigin") == 0 || strstr(Field_Name, "m_vecNetworkOrigin"));
		const bool Velocity_Field = Field_Name && strstr(Field_Name, "m_vecVelocity");
		Prediction_Field_Structure* Size_Field = Predicton_Copy.Field;
		if (Interface_Statistics_Log.Integer == 1 && (Origin_Field || Velocity_Field) && Size_Field != nullptr
			&& Size_Field->Bytes == 12 && Predicton_Copy.Source != nullptr && *(void**)607867332 != nullptr)
		{
			static std::unordered_map<void*, __int32> Size_Offsets;
			const __int32 Offset = Compute_Flat_Offset(&Size_Offsets[Size_Field], Predicton_Copy.Descriptor, Size_Field, 0);
			if (Offset > 0)
			{
				const float* Networked = (const float*)(*(unsigned __int32*)607867332 + Offset);
				const float* Predicted = (const float*)((unsigned __int32)Predicton_Copy.Source + Size_Field->Offset[1]);
				const float Difference = __builtin_sqrtf((Networked[0] - Predicted[0]) * (Networked[0] - Predicted[0])
					+ (Networked[1] - Predicted[1]) * (Networked[1] - Predicted[1]) + (Networked[2] - Predicted[2]) * (Networked[2] - Predicted[2]));
				if (Difference == Difference)
				{
					float& Current = Origin_Field ? Prediction_Error_Current_Origin : Prediction_Error_Current_Velocity;
					Current = (std::max)(Current, Difference);
				}
			}
		}
        // v7.6.33: a strike for the shift being acknowledged, graded in V7_Shift.Observe_Prediction (2.7% of all
        // snapshots correct position/velocity with or without a shift; one correction no longer disables shifting)
        if (V7_Shift.Checking_Prediction && Field_Name
            && (strstr(Field_Name, "m_vecOrigin") || strstr(Field_Name, "m_vecVelocity")))
            V7_Shift.Movement_Corrected = true;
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
    V7_Shift.Checking_Prediction = V7_Shift.Waiting && V7_Shift.Ack_Command >= V7_Shift.Last
        && V7_Shift.Ack_Command - V7_Shift.Last <= 90;
    V7_Shift.Movement_Corrected = false;

	Commands_Acknowledged = max(0, Commands_Acknowledged);

	// v7.6.12: only a snapshot that acknowledges commands has a predicted frame to compare (frame acks - 1), as in the
	// engine's own PostNetworkDataReceived. With 0 acks the index came out as 90, one past the 90 frames: the entity's
	// previous network data. That compared two server snapshots (1,417 logged "prediction errors", 10%: weapon switches,
	// spawns, deaths) and copied the older snapshot's value back over small changes.

	const int Frame_Index = Prediction_Frame_Index(Commands_Acknowledged);
	void* Prediction_Frame = Frame_Index >= 0 ? *(void**)((unsigned __int32)Local_Player + 700 + Frame_Index * 4) : nullptr;

	if (Prediction_Frame != nullptr)
	{
		Prediction_Error_Begin();
		Predicton_Copy.Construct(Local_Player, Prediction_Frame, (void*)Predicton_Copy_Compare);

		using Transfer_Data_Type = __int32(__thiscall*)(Prediction_Copy_Structure* Prediction_Copy, void* Unknown_Parameter, __int32 Entity_Number, Prediction_Descriptor_Structure* Descriptor);

		Transfer_Data_Type(605218912)(&Predicton_Copy, nullptr, -1, (Prediction_Descriptor_Structure*)607768164);

		if (Interface_Statistics_Log.Integer == 1)
		{
			Prediction_Error_Snapshot_Done(Commands_Acknowledged);
		}
		else
		{
			Prediction_Error_Names_Size = 0;
		}
	}

    if (!Prediction_Frame && Commands_Acknowledged > 0 && V7_Shift.Checking_Prediction) V7_Shift.Fail("acknowledged shift has no prediction frame");
    V7_Shift.Checking_Prediction = false;
    V7_Shift.Observe_Prediction(Raw_Tickbase, (*(Global_Variables_Structure**)607726732)->Real_Time);

	// One snapshot read (Statistics.hpp, packet reading split); my part is the copy above, not the original below

	Packet_Read_Hook_End(Hook_Start, &Packet_Read_Snapshots);

	(decltype(&Redirected_Post_Network_Data_Received)(Original_Post_Network_Data_Received_Caller))(Unknown_Parameter, Commands_Acknowledged);
}
