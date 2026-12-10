__int32 Sequences[90];

void Lag_Records_Clear();
void Bhop_Strafe_Reset();
void Snapshot_Clock_Reset();
void Anti_Aim_Classic_Reset_Last_Target();
void Perf_Parts_Reset_Window();

void* Original_Write_Events_Caller;

void __thiscall Redirected_Write_Events(void* Unknown_Parameter_1, void* Unknown_Parameter_2)
{
	for (auto& Wait : Combat_Waits) Wait.Reset();
	Bhop_Strafe_Reset();
	// A new server/map needs its own 20-sample clock calibration.
	Snapshot_Clock_Reset();
	Anti_Aim_Classic_Reset_Last_Target();
    ++V7_Session;
    Runtime_Diagnostics_Reset();
    Statistics_Perf_Reset_Window();
    Prediction_Error_Reset_Window();
    Perf_Parts_Reset_Window();
    V7_Shift.Reset(); V7_Network.Reset(); V7_Sequences.Reset(); V7_Peek.Reset();
    V7_Command = {}; V7_Last_Incoming = V7_Last_Shot = -100.f;
    V7_Last_Target = 0;
    V7_Damage_Bind = {}; V7_Body_Bind = {}; V7_Peek_Bind = {};
    V7_Left_Bind = {}; V7_Right_Bind = {}; V7_Back_Bind = {}; V7_Invert_Bind = {};
    V7_Manual_Direction = 0; V7_Invert = V7_Damage_Active = V7_Body_Active = false;
    for (auto& weapon : V7_Weapons) weapon.Observed_Cycle = 0.f;
    Statistics_Log("V7 SESSION -> %u | raw network samples, pending shots, model epochs and shift observations reset", V7_Session);
    __builtin_memset(V7_Model_Epoch, 0, sizeof(V7_Model_Epoch));
    __builtin_memset(V7_Model_Headers, 0, sizeof(V7_Model_Headers));
    __builtin_memset(V7_Model_Sets, 0, sizeof(V7_Model_Sets));
	// Pending commands and feedback cannot cross a server/map boundary.
	Statistics_Shot.Pending = 0;
	Statistics_Queue_Count = 0;
	Statistics_Last_Shot_Server_Time = 0.f;
	Statistics_Manual_Shot_Time = 0.f;
	Statistics_Last_Event_Serial = 0;
	Statistics_Event_Delay = 0.f;
	Statistics_Event_Delay_Deviation = 0.f;
	Combat_Local_Fire_Events = Combat_Local_Impact_Events = 0;
	Byte_Manager::Set_Bytes(1, Players_Data, sizeof(Players_Data), 0);

	Bruteforce_Reset_Tolerance();

	// What was learned on the last map stays, by player name (Bruteforce_Bind_Name brings it back)

	Bruteforce_Memory_Store_All();

	Bruteforce_Forget();

	Recent_Player_Data_Number = 0;

	// A new server may count body damage: Headshot_Only 2 detects it again

	Headshot_Only_Detected = 0;

	// Body kills are counted per server too (Headshot_Only_Active)

	Headshot_Only_Body_Kills = 0;

	// Path_Log.hpp: player slots belong to one server

	Path_Log_Reset_All();
	Weapon_Aim_Results.Reset();
	Current_Weapon_Aim_Key = 0;
	Anti_Aim_Reset_Patterns();
    Adaptive_Pattern_Learner.Reset();
    Defense_Packet_History.Reset();
    Defense_Submissions.Reset();
    Defense_Animation.Reset(); Defense_Packets.Reset(); AA_Model.Reset();
    Fake_Clone_State.Reset_All(); Fake_Clone_Visual.Reset();
    Defense_Control_Calls = 0; Defense_Control_Time = Defense_Control_Max = 0.;
    Defense_Submitted_Known = Defense_Submitted_Unknown = 0;
    Defense_Side_Results.Reset();
    Defense_Configuration_State = {};
    Classic_Defense_Results.Reset();
    Anti_Aim_Classic_Pitch_Defense.Reset();
    Anti_Aim_Global_Defense.Reset();
    Anti_Aim_Hybrid.Reset(); Classic_Active_Enemies=0; Classic_Hybrid_Weight=0.f;
    for(auto& generation:V7_Combat_Generation) ++generation;
    Classic_Input_Packet.Reset(); Classic_Planned_Packet = 0;
    Classic_Group_Pitch_Defended = false;
    __builtin_memset(Shots_At_Me, 0, sizeof(Shots_At_Me));
    Circle_Strafe_Was_Down = 0;
	for (int Number = 1; Number < 65; ++Number) Prediction_Check_Reset(Number);

	Lag_Records_Clear();

	// Per-opponent break-lag arms: slot numbers belong to one server (Pose_Break.hpp)

	Break_Lag_Forget_Enemies();

	Byte_Manager::Set_Bytes(1, Sequences, sizeof(Sequences), 0);

	(decltype(&Redirected_Write_Events)(Original_Write_Events_Caller))(Unknown_Parameter_1, Unknown_Parameter_2);
}
