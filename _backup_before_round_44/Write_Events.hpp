__int32 Sequences[90];

void Lag_Records_Clear();

void* Original_Write_Events_Caller;

void __thiscall Redirected_Write_Events(void* Unknown_Parameter_1, void* Unknown_Parameter_2)
{
	Byte_Manager::Set_Bytes(1, Players_Data, sizeof(Players_Data), 0);

	Bruteforce_Reset_Tolerance();

	// What was learned on the last map stays, by player name (Bruteforce_Bind_Name brings it back)

	Bruteforce_Memory_Store_All();

	Bruteforce_Forget();

	Recent_Player_Data_Number = 0;

	// A new server may count body damage: Headshot_Only 2 detects it again

	Headshot_Only_Detected = 0;

	Lag_Records_Clear();

	Byte_Manager::Set_Bytes(1, Sequences, sizeof(Sequences), 0);

	(decltype(&Redirected_Write_Events)(Original_Write_Events_Caller))(Unknown_Parameter_1, Unknown_Parameter_2);
}
