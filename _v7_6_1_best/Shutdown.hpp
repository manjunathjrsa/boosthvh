void* Original_Shutdown_Caller;

void Menu_Release_Mouse();

void __thiscall Redirected_Shutdown(void* Unknown_Parameter, char* Reason)
{
	// Disconnect (also on quit, before the config is written): never leave cl_mouseenable 0 behind

	Menu_Release_Mouse();

	// Disconnect: the next map loads its own world materials (see Precache.hpp)

	Precache_World_Materials.clear();

	// Disconnect (also on quit): the log is flushed once a second, write out the rest

	Statistics_Flush();

	// Resolver memory by player name, for the next session (Bruteforce.hpp)

	Bruteforce_Memory_Save_File();

	(decltype(&Redirected_Shutdown)(Original_Shutdown_Caller))(Unknown_Parameter, (char*)"COMPITATOR WARE");
}