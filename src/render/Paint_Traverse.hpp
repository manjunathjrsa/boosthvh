// Global VGUI paint hook (from the "Seg legend GPT" copy, whose log shows it running: "top panel 0.65 ms").
// The crosshair hook only runs while alive with a weapon; MatSystemTopPanel is painted always (main menu, dead,
// spectating), so the menu and the HUD are drawn from here. If the hook can't be installed, Menu_Paint_Hooked stays 0
// and Redirected_Draw_Crosshair keeps drawing them as before.
// vgui2.dll "VGUI_Panel009": index 35 GetName, index 40 PaintTraverse.

void* Original_Paint_Traverse;

void __fastcall Redirected_Paint_Traverse(void* Panel_Interface, void* Unknown_Parameter, unsigned __int32 Panel, __int8 Force_Repaint, __int8 Allow_Force)
{
	using Paint_Traverse_Type = void(__thiscall*)(void* Panel_Interface, unsigned __int32 Panel, __int8 Force_Repaint, __int8 Allow_Force);

	((Paint_Traverse_Type)Original_Paint_Traverse)(Panel_Interface, Panel, Force_Repaint, Allow_Force);

	// The hook runs for every panel painted, a few hundred a frame. Once MatSystemTopPanel is found, only that panel's
	// name is read (still checked each frame, so a reused handle can't draw on the wrong panel). If it hasn't been
	// painted for 2 frames (the panel was rebuilt under a new handle), every panel's name is read again until found.

	static unsigned __int32 Top_Panel;

	static __int32 Top_Panel_Frame;

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	__int32 Frame_Count = Global_Variables == nullptr ? 0 : Global_Variables->Frame_Count;

	if (Top_Panel != 0)
	{
		if (Frame_Count - Top_Panel_Frame > 2 || Frame_Count < Top_Panel_Frame)
		{
			Top_Panel = 0;
		}
	}

	if (Top_Panel != 0 && Panel != Top_Panel)
	{
		return;
	}

	using Get_Name_Type = const char*(__thiscall**)(void* Panel_Interface, unsigned __int32 Panel);

	const char* Name = (*Get_Name_Type(*(unsigned __int32*)Panel_Interface + 35 * 4))(Panel_Interface, Panel);

	if (Name != nullptr && strcmp(Name, "MatSystemTopPanel") == 0)
	{
		Top_Panel = Panel;

		Top_Panel_Frame = Frame_Count;

		double Perf_Start = Statistics_Perf_Now();

		Visuals_Draw_ESP();

		Visuals_Draw_Overlays();

		Menu_Draw_Hud();

		Menu_Draw();

		Perf_Parts_Add(Perf_Parts_Paint, Perf_Start);
	}
	else
	{
		if (Panel == Top_Panel)
		{
			Top_Panel = 0;
		}
	}
}

__int8 Implement_Paint_Traverse()
{
	HMODULE Module = GetModuleHandleW(L"vgui2.dll");

	if (Module == nullptr)
	{
		return 0;
	}

	using Create_Interface_Type = void*(__cdecl*)(const char* Name, __int32* Return_Code);

	Create_Interface_Type Create_Interface = (Create_Interface_Type)GetProcAddress(Module, "CreateInterface");

	if (Create_Interface == nullptr)
	{
		return 0;
	}

	void* Panel_Interface = Create_Interface("VGUI_Panel009", nullptr);

	if (Panel_Interface == nullptr)
	{
		return 0;
	}

	void** Table = *(void***)Panel_Interface;

	Original_Paint_Traverse = Table[40];

	Menu_Paint_Hooked = 1;

	void* Redirected = (void*)Redirected_Paint_Traverse;

	Byte_Manager::Copy_Bytes(0, &Table[40], sizeof(void*), &Redirected);

	return 1;
}
