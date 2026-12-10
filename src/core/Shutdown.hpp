void* Original_Shutdown_Caller;

void Menu_Release_Mouse();
void Visuals_Reset_All();

void __thiscall Redirected_Shutdown(void* Unknown_Parameter, char* Reason)
{
	// Disconnect (also on quit, before the config is written): never leave cl_mouseenable 0 behind

	Menu_Release_Mouse();

	Visuals_Reset_All();

	// Disconnect: the next map loads its own world materials (see Precache.hpp)

	Precache_World_Materials.clear();

	// Disconnect (also on quit): the log is flushed once a second, write out the rest

	Statistics_Flush();
    Runtime_Diagnostics_Reset();
    Statistics_Perf_Reset_Window();
    Prediction_Error_Reset_Window();

	// Resolver memory by player name, for the next session (Bruteforce.hpp)

	Bruteforce_Memory_Save_File();

	// r10: fake-pitch arms by player name (Pitch_Memory, Bruteforce.hpp)

	Pitch_Memory_Save_File();

	// The game's own disconnect reason goes to the server. It used to be replaced with "COMPITATOR WARE", which the
	// server shows to every player when I leave.

	(decltype(&Redirected_Shutdown)(Original_Shutdown_Caller))(Unknown_Parameter, Reason);
}
