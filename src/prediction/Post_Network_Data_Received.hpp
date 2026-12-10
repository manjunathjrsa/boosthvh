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
// Acknowledged prediction-field comparisons. Differences outside field tolerance
// include position/velocity and also HUD, inventory, clock and gameplay transitions.
// They do not alone prove a visible movement correction. Classify snapshots and
// keep overlapping per-field totals without changing the native transfer behavior.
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
unsigned int Prediction_Error_Classes;
unsigned int Prediction_Error_Class_Snapshots[4]{};
bool Prediction_Error_Window_Ready = false;

void Prediction_Error_Reset_Window()
{
    Prediction_Error_Field_Count = Prediction_Error_Checked = Prediction_Error_Snapshots = 0;
    Prediction_Error_Names_Size = 0;
    Prediction_Error_Names[0] = 0;
    Prediction_Error_Classes = 0;
    std::fill(std::begin(Prediction_Error_Class_Snapshots), std::end(Prediction_Error_Class_Snapshots), 0u);
    Prediction_Error_Window_Ready = false;
    Prediction_Error_Window_Real_Time = Prediction_Error_Last_Line_Real_Time = 0.f;
}

void Prediction_Error_Note(const char* Name)
{
    Prediction_Error_Classes |= Diagnostic_Prediction_Field(Name);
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

float Prediction_Origin_Error_Real_Time = -1000.f;

// r12.9.18: how far the server put me from my prediction (units) at each origin correction, and the fakelag break
// margin from it (Fakelag.hpp). r12.9.17 used the old one-command margin for 1 s after any correction: corrections
// come about once a second (5-16 per 10 s, mostly mid-air), so that fallback made 96% of sends. The size decides:
// margin = 1.5 x the largest recent correction, halving every second, at least 0.5 and at most 16 units. A flagged
// correction whose size cannot be read counts as 16; over 32 units (respawn, teleport) is not movement and is skipped.
float Prediction_Origin_Error_Size;
float Prediction_Origin_Error_Snapshot_Size = -1.f;
unsigned int Prediction_Origin_Error_Measured, Prediction_Origin_Error_Unmeasured;
float Prediction_Origin_Error_Sum, Prediction_Origin_Error_Maximum;

// After each comparable snapshot compare, logging on or off: the server corrected my origin by this much
inline void Prediction_Origin_Note(float Real_Time, bool Corrected)
{
    if (Corrected)
    {
        float Size = Prediction_Origin_Error_Snapshot_Size;
        if (Size < 0.f) { Size = 16.f; Prediction_Origin_Error_Unmeasured += 1; }
        if (Size <= 32.f)
        {
            const float Age = Real_Time - Prediction_Origin_Error_Real_Time;
            const float Recent = Age >= 0.f && Age <= 8.f ? Prediction_Origin_Error_Size * __builtin_powf(.5f, Age) : 0.f;
            Prediction_Origin_Error_Size = (std::max)(Recent, Size);
            Prediction_Origin_Error_Real_Time = Real_Time;
        }
    }
    Prediction_Origin_Error_Snapshot_Size = -1.f;
}

inline float Prediction_Origin_Margin(float Now)
{
    const float Age = Now - Prediction_Origin_Error_Real_Time;
    if (!(Age >= 0.f) || Age > 8.f) return .5f;
    const float Recent = Prediction_Origin_Error_Size * __builtin_powf(.5f, Age);
    return std::clamp(Recent * 1.5f, .5f, 16.f);
}

void Prediction_Error_Snapshot_Done(__int32 Commands_Acknowledged, __int32 Packet_Acknowledged, __int32 Pending_Acknowledged)
{
	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	float Real_Time = Global_Variables->Real_Time;

	Prediction_Error_Checked += 1;
    for (unsigned int bit = 0; bit < 4; ++bit)
    {
        Prediction_Error_Class_Snapshots[bit] += (Prediction_Error_Classes & (1u << bit)) != 0;
    }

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
    Prediction_Error_Classes = 0;

	if (!Prediction_Error_Window_Ready)
	{
        Prediction_Error_Window_Ready = true;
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

		Statistics_Log("PREDICTION -> %d of %d snapshots in 10 s had acknowledged field differences | origin %u velocity %u tickbase %u other %u (overlapping snapshot counts) | origin correction size avg %.2f max %.2f units (%u measured, %u unreadable) | fields: %s | field differences do not alone establish visible rubber-banding",
            Prediction_Error_Snapshots, Prediction_Error_Checked,
            Prediction_Error_Class_Snapshots[0], Prediction_Error_Class_Snapshots[1],
            Prediction_Error_Class_Snapshots[2], Prediction_Error_Class_Snapshots[3],
            Prediction_Origin_Error_Measured ? Prediction_Origin_Error_Sum / Prediction_Origin_Error_Measured : 0.f,
            Prediction_Origin_Error_Maximum, Prediction_Origin_Error_Measured, Prediction_Origin_Error_Unmeasured, Fields);
        Prediction_Origin_Error_Measured = Prediction_Origin_Error_Unmeasured = 0;
        Prediction_Origin_Error_Sum = Prediction_Origin_Error_Maximum = 0.f;

		Prediction_Error_Checked = 0;

		Prediction_Error_Snapshots = 0;

		Prediction_Error_Field_Count = 0;
        std::fill(std::begin(Prediction_Error_Class_Snapshots), std::end(Prediction_Error_Class_Snapshots), 0u);

		Prediction_Error_Window_Real_Time = Real_Time;
	}
}

void Predicton_Copy_Compare(const char* Class_Name, const char* Field_Name, const char* Field_Type, __int8 Networked, __int8 No_Error_Check, __int8 Differs, __int8 Within_Tolerance, const char* Value)
{
	if (Prediction_Compare_Acknowledged && Differs == 1 && Within_Tolerance == 0 && No_Error_Check == 0)
	{
		Prediction_Error_Note(Field_Name);
        // r12.9.18: the size of an origin correction: the networked value now in the entity against the predicted
        // value in the frame (the same two the engine just compared)
        if (Field_Name && Diagnostic_Prediction_Field(Field_Name) == 1u && Predicton_Copy.Field && Predicton_Copy.Field->Bytes == 12)
        {
            Prediction_Field_Structure* Field = Predicton_Copy.Field;
            static std::unordered_map<void*, __int32> Origin_Offsets;
            const float* Networked = (const float*)(*(unsigned __int32*)607867332 + Compute_Flat_Offset(&Origin_Offsets[Field], Predicton_Copy.Descriptor, Field, 0));
            const float* Predicted = (const float*)((unsigned __int32)Predicton_Copy.Source + Field->Offset[1]);
            const float X = Networked[0] - Predicted[0], Y = Networked[1] - Predicted[1], Z = Networked[2] - Predicted[2];
            const float Size = __builtin_sqrtf(X * X + Y * Y + Z * Z);
            if (Prediction_Time_Finite(Size))
            {
                Prediction_Origin_Error_Snapshot_Size = (std::max)(Prediction_Origin_Error_Snapshot_Size, Size);
                Prediction_Origin_Error_Measured += 1;
                Prediction_Origin_Error_Sum += Size;
                Prediction_Origin_Error_Maximum = (std::max)(Prediction_Origin_Error_Maximum, Size);
            }
        }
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
    if (Interface_Runtime_Diagnostics.Integer != 0)
    {
        Runtime_Diagnostics.Snapshots.Observe(V7_Now_Ms());
    }
    const auto* Diagnostic_Globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
    if (Diagnostic_Globals && Prediction_Error_Window_Ready
        && Diagnostic_Globals->Real_Time < Prediction_Error_Window_Real_Time) Prediction_Error_Reset_Window();
    Prediction_Error_Classes = 0;
    Prediction_Origin_Error_Snapshot_Size = -1.f;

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
        if (Frame_Choice.Comparable)
            Prediction_Origin_Note((*(Global_Variables_Structure**)607726732)->Real_Time, (Prediction_Error_Classes & 1u) != 0);

		if (Interface_Statistics_Log.Integer == 1 && Frame_Choice.Comparable)
		{
			Prediction_Error_Snapshot_Done(Frame_Choice.Commands, Commands_Acknowledged, Pending_Acknowledged);
		}
		else
		{
			Prediction_Error_Names_Size = 0;
            Prediction_Error_Classes = 0;
		}
	}

    if (!Prediction_Frame && V7_Shift.Checking_Prediction) V7_Shift.Fail("acknowledged shift has no prediction frame");
    V7_Shift.Checking_Prediction = false;
    V7_Shift.Observe_Prediction(Raw_Tickbase, (*(Global_Variables_Structure**)607726732)->Real_Time);

	// One snapshot read (Statistics.hpp, packet reading split); my part is the copy above, not the original below

	Packet_Read_Hook_End(Hook_Start, &Packet_Read_Snapshots);

	(decltype(&Redirected_Post_Network_Data_Received)(Original_Post_Network_Data_Received_Caller))(Unknown_Parameter, Commands_Acknowledged);
}
