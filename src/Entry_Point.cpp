#include <Windows.h>

#include <TlHelp32.h>

#include "../third_party/Byte_Manager/Byte_Manager.hpp"

#include "../third_party/Redirection_Manager/Redirection_Manager.hpp"

#include "core/Build_Check.hpp"

#include "core/Extended_Interface.hpp"

#include "prediction/Post_Network_Data_Received.hpp"

#include "core/Sounds.hpp"

#include "render/Hit_Marker.hpp"

#include "network/Event_Processor.hpp"

#include "network/Write_Events.hpp"

#include "render/Precache.hpp"

#include "core/Shutdown.hpp"

#include "prediction/Post_Data_Update.hpp"

#include "prediction/Interpolate.hpp"

#include "prediction/Update_Animation.hpp"

#include "prediction/Compute_Torso_Rotation.hpp"

#include "movement/Setup_Move.hpp"

#include "movement/Fall_Damage.hpp"

#include "movement/Finish_Move.hpp"

#include "movement/Item_Post_Frame.hpp"

#include "aim/Weapon_Spread.hpp"

#include "network/Read_Packets.hpp"

#include "network/Move.hpp"

#include "network/Send_Move.hpp"

#include "network/Send_Datagram.hpp"

#include "network/Packet_Start.hpp"

#include "aim/Autowall.hpp"

#include "movement/Strafe.hpp"
#include "render/Studio_Model.hpp"

#include "aim/Lag_Records.hpp"

#include "anti_aim/Anti_Aim.hpp"

#include "network/Copy_Command.hpp"

#include "render/Visuals.hpp"

#include "render/Menu.hpp"

#include "render/Paint_Traverse.hpp"

#include "render/Draw_Crosshair.hpp"

__int32 __stdcall DllMain(HMODULE This_Module, unsigned __int32 Call_Reason, void* Reserved)
{
	if (Call_Reason == DLL_PROCESS_DETACH)
	{
		if (Reserved != nullptr)
		{
			Statistics_Flush_At_Exit();
		}
	}
	else
	{
		if (Call_Reason == DLL_PROCESS_ATTACH)
		{
			if (GetModuleHandleW(L"hl2.exe") == nullptr)
			{
				// Forty-fifth round: every failure says why instead of returning silently. The process list is read
				// from its first entry (Process32FirstW; the old loop started with Process32NextW and skipped it), and
				// of the hl2.exe processes (every Source game is one) only Counter-Strike: Source is taken.

				auto Fail = [](const wchar_t* Text) -> __int32
				{
					MessageBoxW(nullptr, Text, L"COMPITATOR WARE", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);

					return 1;
				};

				void* Snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

				if (Snapshot == INVALID_HANDLE_VALUE)
				{
					return Fail(L"Could not list the running processes.");
				}

				PROCESSENTRY32W Snapshot_Entry;

				Snapshot_Entry.dwSize = sizeof(Snapshot_Entry);

				void* Process = nullptr;

				__int8 Found_Other_Game = 0;

				__int8 Found_No_Access = 0;

				if (Process32FirstW(Snapshot, &Snapshot_Entry) != 0)
				{
					do
					{
						if (_wcsicmp(Snapshot_Entry.szExeFile, L"hl2.exe") == 0)
						{
							void* Candidate = OpenProcess(PROCESS_ALL_ACCESS, 0, Snapshot_Entry.th32ProcessID);

							// No access (the game runs as administrator and this doesn't, for example)

							if (Candidate == nullptr)
							{
								Found_No_Access = 1;
							}
							else
							{
								if (Build_Check_Is_Counter_Strike_Source(Candidate) == 1)
								{
									Process = Candidate;

									break;
								}

								Found_Other_Game = 1;

								CloseHandle(Candidate);
							}
						}
					}
					while (Process32NextW(Snapshot, &Snapshot_Entry) != 0);
				}

				CloseHandle(Snapshot);

				if (Process == nullptr)
				{
					if (Found_No_Access == 1)
					{
						return Fail(L"hl2.exe is running but can't be opened. If the game runs as administrator, open Compitator_Ware.cpl as administrator too.");
					}

					if (Found_Other_Game == 1)
					{
						return Fail(L"hl2.exe is running, but it isn't Counter-Strike: Source (no cstrike\\bin\\client.dll next to it).");
					}

					return Fail(L"Counter-Strike: Source (hl2.exe) is not running. Start the game first.");
				}

				wchar_t Local_Path[MAX_PATH] = { };

				__int8 Loaded = 0;

				void* Remote_Path = VirtualAllocEx(Process, nullptr, sizeof(Local_Path), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

				if (Remote_Path != nullptr)
				{
					GetModuleFileNameW(This_Module, Local_Path, sizeof(Local_Path) / sizeof(Local_Path[0]));

					WriteProcessMemory(Process, Remote_Path, Local_Path, sizeof(Local_Path), nullptr);

					void* Thread = CreateRemoteThread(Process, nullptr, 0, (LPTHREAD_START_ROUTINE)LoadLibraryW, Remote_Path, 0, nullptr);

					if (Thread != nullptr)
					{
						WaitForSingleObject(Thread, INFINITE);

						// The thread's exit code is LoadLibraryW's result in the game (a 32-bit module handle)

						DWORD Exit_Code = 0;

						Loaded = GetExitCodeThread(Thread, &Exit_Code) != 0 && Exit_Code != 0;

						CloseHandle(Thread);
					}

					VirtualFreeEx(Process, Remote_Path, 0, MEM_RELEASE);
				}

				CloseHandle(Process);

				if (Loaded == 0)
				{
					return Fail(L"The game did not load Compitator_Ware.cpl.");
				}
			}
			else
			{
				AllocConsole();

				SetConsoleTitleW(L"COMPITATOR WARE");

				_wfreopen(L"CONOUT$", L"w", stdout);

				SetConsoleOutputCP(65001);

				HANDLE Standard_Output_Handle = GetStdHandle(STD_OUTPUT_HANDLE);

				CONSOLE_FONT_INFOEX Console_Font_Information = { sizeof(CONSOLE_FONT_INFOEX), 0, { 0, 12 }, FF_DONTCARE, FW_NORMAL, { L"Terminal" } };

				SetCurrentConsoleFontEx(Standard_Output_Handle, 0, &Console_Font_Information);

				CONSOLE_CURSOR_INFO Console_Cursor_Information = { sizeof(Console_Cursor_Information) };

				SetConsoleTextAttribute(Standard_Output_Handle, FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_RED | FOREGROUND_INTENSITY | BACKGROUND_RED);

				SetConsoleCursorInfo(Standard_Output_Handle, &Console_Cursor_Information);

				CONSOLE_SCREEN_BUFFER_INFO Console_Screen_Buffer_Information;

				GetConsoleScreenBufferInfo(Standard_Output_Handle, &Console_Screen_Buffer_Information);

				COORD Top_Left = { };

				DWORD Characters_Written;

				FillConsoleOutputAttribute(Standard_Output_Handle, FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_RED | FOREGROUND_INTENSITY | BACKGROUND_RED, Console_Screen_Buffer_Information.dwSize.X * Console_Screen_Buffer_Information.dwSize.Y, Top_Left, &Characters_Written);

				// Validate the game build before changing any game code.

				_putws(L"[ + ] Build Check");
				{
					wchar_t Problem[512];

					if (Build_Check(Problem, sizeof(Problem) / sizeof(Problem[0])) == 0)
					{
						wprintf(L"[ - ] Build Check -> %ls\n[ - ] Nothing was patched.\n", Problem);

						MessageBoxW(nullptr, Problem, L"COMPITATOR WARE: nothing was patched", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);

						return 1;
					}
				}

				// The game hooks retain pointers into this module for the lifetime of the process.
				HMODULE Pinned_Module;
				if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
					reinterpret_cast<LPCWSTR>(This_Module), &Pinned_Module) == 0)
				{
					MessageBoxW(nullptr, L"Could not keep the module loaded for the lifetime of the game.",
						L"COMPITATOR WARE", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
					return 0;
				}

				Byte_Manager::Set_Bytes(0, (void*)((unsigned __int32)LoadLibraryW(L"vaudio_speex.dll") + 9360), 1, 195);

				_putws(L"[ + ] Delimit Interface");
				{
					unsigned __int8 Cheat_Flag_Bytes[4] = { 254, 65, 44, 195 };

					Byte_Manager::Copy_Bytes(0, (void*)538391351, sizeof(Cheat_Flag_Bytes), Cheat_Flag_Bytes);

					*(__int8*)542242676 = 1;

					Byte_Manager::Set_Bytes(0, (void*)537349277, 1, 235);
				}

				_putws(L"[ + ] Extend Interface");
				{
					Implement_Extended_Interface();
					Menu_Update_Bindings();
				}

				_putws(L"[ + ] Events");
				{
					Byte_Manager::Set_Bytes(0, (void*)604255733, 1, 0);

					Original_Post_Network_Data_Received_Caller = Redirection_Manager::Redirect_Function(0, (void*)605205024, (void*)Redirected_Post_Network_Data_Received);

					Byte_Manager::Set_Bytes(0, (void*)537149578, 1, 235);

					using Add_Listener_Type = __int8(__thiscall*)(void* Event_Manager, void* Listener, char* Event, void* Unknown_Parameter);

					static void* Event_Listener_Table[2] = { nullptr, (void*)Event_Processor };

					static void* Event_Listener = Event_Listener_Table;

					Add_Listener_Type(537586416)((void*)540812808, &Event_Listener, (char*)"player_hurt", nullptr);

					Add_Listener_Type(537586416)((void*)540812808, &Event_Listener, (char*)"player_death", nullptr);

					Add_Listener_Type(537586416)((void*)540812808, &Event_Listener, (char*)"bullet_impact", nullptr);

					Add_Listener_Type(537586416)((void*)540812808, &Event_Listener, (char*)"weapon_fire", nullptr);

					Add_Listener_Type(537586416)((void*)540812808, &Event_Listener, (char*)"player_spawn", nullptr);
					Add_Listener_Type(537586416)((void*)540812808, &Event_Listener, (char*)"player_connect", nullptr);

					// Event_Processor_Handle has a player_disconnect branch (opponent capture reset); it never ran unregistered
					Add_Listener_Type(537586416)((void*)540812808, &Event_Listener, (char*)"player_disconnect", nullptr);

					Original_Write_Events_Caller = Redirection_Manager::Redirect_Function(2, (void*)537582208, (void*)Redirected_Write_Events);

					Original_Shutdown_Caller = Redirection_Manager::Redirect_Function(0, (void*)537926128, (void*)Redirected_Shutdown);

					Original_Post_Data_Update_Caller = Redirection_Manager::Redirect_Function(1, (void*)605796576, (void*)Redirected_Post_Data_Update);
				}

				_putws(L"[ + ] Interpolation");
				{
					Original_Interpolate_Caller = Redirection_Manager::Redirect_Function(0, (void*)604201536, (void*)Redirected_Interpolate);
				}

				_putws(L"[ + ] Animations");
				{
					Original_Update_Animation_Caller = Redirection_Manager::Redirect_Function(4, (void*)605800256, (void*)Redirected_Update_Animation);

					Byte_Manager::Set_Bytes(0, (void*)605800287, 1, 235);

					Byte_Manager::Set_Bytes(0, (void*)604287917, 2, 144);

					Original_Compute_Torso_Rotation_Caller = Redirection_Manager::Redirect_Function(1, (void*)604022496, (void*)Redirected_Compute_Torso_Rotation);

					unsigned __int8 Maintain_Sequence_Transitions_Bytes[3] = { 194, 24 };

					Byte_Manager::Copy_Bytes(0, (void*)604206416, sizeof(Maintain_Sequence_Transitions_Bytes), Maintain_Sequence_Transitions_Bytes);

					Byte_Manager::Set_Bytes(0, (void*)604199650, 14, 144);
				}

				_putws(L"[ + ] Prediction");
				{
					auto Add_Prediction_Fields = [](Prediction_Descriptor_Structure* Descriptor, Prediction_Field_Structure* Fields, __int32 Size) -> void
					{
						Prediction_Descriptor_Structure* Original_Descriptor = (Prediction_Descriptor_Structure*)__builtin_malloc(sizeof(Prediction_Descriptor_Structure));

						Byte_Manager::Copy_Bytes(1, Original_Descriptor, sizeof(Prediction_Descriptor_Structure), Descriptor);

						Descriptor->Fields = Fields;

						Descriptor->Size = Size;

						Descriptor->Parent = Original_Descriptor;
					};

					static Prediction_Field_Structure Player_Fields = { 1, (char*)"m_surfaceFriction", { 3936 }, 1, { }, nullptr, sizeof(float) };

					Add_Prediction_Fields((Prediction_Descriptor_Structure*)607768164, &Player_Fields, sizeof(Player_Fields) / sizeof(Prediction_Field_Structure));

					static Prediction_Field_Structure Weapon_Fields[4] = 
					{ 
						{ 1, (char*)"m_bDelayFire", { 1884 }, 1, { }, nullptr, sizeof(__int8) },

						{ 1, (char*)"m_flAccuracy", { 1888 }, 1, { }, nullptr, sizeof(float) },

						{ 1, (char*)"m_flDecreaseShotsFired", { 1892 }, 1, { }, nullptr, sizeof(float) },

						{ 1, (char*)"m_flLastFire", { 1912 }, 1, { }, nullptr, sizeof(float) }
					};

					Add_Prediction_Fields((Prediction_Descriptor_Structure*)607772016, Weapon_Fields, sizeof(Weapon_Fields) / sizeof(Prediction_Field_Structure));

					Byte_Manager::Set_Bytes(0, (void*)537128048, 13, 144);

					Byte_Manager::Set_Bytes(0, (void*)537158868, 5, 144);

					Byte_Manager::Set_Bytes(0, (void*)605209595, 1, 235);

					Original_Setup_Move_Caller = Redirection_Manager::Redirect_Function(0, (void*)605206752, (void*)Redirected_Setup_Move);

					Redirection_Manager::Redirect_Function((void*)605024544, (void*)Redirected_Fall_Damage);

					Original_Finish_Move_Caller = Redirection_Manager::Redirect_Function(1, (void*)605207376, (void*)Redirected_Finish_Move);

					Original_Item_Post_Frame_Caller = Redirection_Manager::Redirect_Function(0, (void*)604081184, (void*)Redirected_Item_Post_Frame);

					Byte_Manager::Set_Bytes(0, (void*)605954536, 9, 144);

					Original_Weapon_Spread_Caller = Redirection_Manager::Redirect_Function(1, (void*)605949248, (void*)Redirected_Weapon_Spread);
				}

				_putws(L"[ + ] Network");
				{
                    V7_Shift.Local_Ready = Build_Check_Shift_Compatible();
                    Statistics_Log("SHIFT CLIENT -> local signatures %s | automatic trials %s | server capability remains unconfirmed",
                        V7_Shift.Local_Ready ? "verified" : "mismatch", V7_Shift.Local_Ready ? "available" : "disabled");
					Original_Read_Packets_Caller = Redirection_Manager::Redirect_Function(1, (void*)537132304, (void*)Redirected_Read_Packets);

					Original_Move_Caller = Redirection_Manager::Redirect_Function(0, (void*)537142544, (void*)Redirected_Move);

					Redirection_Manager::Redirect_Function((void*)537142224, (void*)Redirected_Send_Move);

					Original_Send_Datagram_Caller = Redirection_Manager::Redirect_Function(4, (void*)537933616, (void*)Redirected_Send_Datagram);

					*(__int32*)((unsigned __int32)Original_Send_Datagram_Caller + 6) = (__int32)539639430 - (__int32)Original_Send_Datagram_Caller;

					Original_Packet_Start_Caller = Redirection_Manager::Redirect_Function(2, (void*)538164112, (void*)Redirected_Packet_Start);
				}

				_putws(L"[ + ] Input");
				{
					Byte_Manager::Set_Bytes(0, (void*)604993824, 3, 144);

					Original_Copy_Command_Caller = Redirection_Manager::Redirect_Function(0, (void*)604850464, (void*)Redirected_Copy_Command);
				}

				_putws(L"[ + ] View Effects");
				{
					Byte_Manager::Set_Bytes(0, (void*)604082898, 34, 144);
				}

				_putws(L"[ + ] Crosshair");
				{
					Redirection_Manager::Redirect_Function((void*)605951488, (void*)Redirected_Draw_Crosshair);
				}

				_putws(L"[ + ] Menu");
				{
					wprintf(L"[ + ] Paint hook -> %ls\n", Implement_Paint_Traverse() == 1 ? L"installed" : L"failed, the menu is drawn with the crosshair (only while alive)");
				}

				_putws(L"[ + ] Materials");
				{
					Original_Precache_Caller = Redirection_Manager::Redirect_Function(0, (void*)((unsigned __int32)GetModuleHandleW(L"MaterialSystem.dll") + 26832), (void*)Redirected_Precache);

					Byte_Manager::Set_Bytes(0, (void*)605462216, 2, 144);

					Byte_Manager::Set_Bytes(0, (void*)605515289, 1, 235);

					unsigned __int8 Smoke_Bytes[3] = { 194, 8 };

					Byte_Manager::Copy_Bytes(0, (void*)605610608, sizeof(Smoke_Bytes), Smoke_Bytes);

					Byte_Manager::Set_Bytes(0, (void*)605809168, 1, 195);
				}
			}
		}
	}

	return 1;
}
