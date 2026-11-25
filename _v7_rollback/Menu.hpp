// Menu: the console settings as a panel on screen, drawn from the global paint hook (Paint_Traverse.hpp), so also in
// the main menu and while dead. Mouse: click a page or a row, drag a slider, click the halves of a value box.
// The keyboard works as well:
//   Home                   open / close
//   Up / Down              select a row
//   Left / Right           change the value (hold to repeat), Enter runs an action row
//   Page Up / Page Down    previous / next page
// A change writes the variable's number (and its text when it fits the buffer the engine gave it) and then calls the
// same function the console would call for that variable.

struct Menu_Item_Structure
{
	__int32 Page;

	const wchar_t* Label;

	Interface_Structure* Interface;

	// 0 switch, 1 number, 2 action (Handler), 3 Wall_Tint preset, 4 unused (was Auto_Bhop),

	__int8 Kind;

	float Minimum;

	float Maximum;

	float Step;

	void (*Handler)();
    int Condition_Field = 0;
};

const wchar_t* Menu_Pages[] = { L"Combat", L"Visuals", L"Settings", L"Aiming", L"Anti-aim" };

Menu_Item_Structure Menu_Items[] =
{
	{ 0, L"Circle strafe", &Interface_Circle_Strafe, 0, 0, 1, 1, nullptr },

	{ 0, L"Pose break", &Interface_Pose_Break, 1, 0, 3, 1, nullptr },

	{ 0, L"Fake duck", &Interface_Fake_Duck, 1, 0, 2, 1, nullptr },

	{ 0, L"Lag exploit", &Interface_Lag_Exploit, 0, 0, 1, 1, nullptr },

	{ 0, L"Prediction wait ticks", &Interface_Extrapolate_Wait_Ticks, 1, 0, 6, 1, nullptr },

	{ 0, L"Hide shot", &Interface_Hide_Shot, 0, 0, 1, 1, nullptr },

	{ 1, L"ESP", &Interface_ESP, 0, 0, 1, 1, nullptr },

	{ 1, L"Watermark and telemetry", &Interface_Hud, 0, 0, 1, 1, nullptr },

	{ 1, L"Player chams", &Interface_Player_Chams, 0, 0, 1, 1, Precache_Apply_All },

	{ 1, L"Wall opacity", &Interface_Wall_Alpha, 1, 0, 1, 0.05f, Precache_Apply_All },

	{ 1, L"World tint", &Interface_Wall_Tint, 3, 0, 0, 0, Precache_Apply_All },

	{ 1, L"Hit markers", &Interface_Hit_Marker, 1, 0, 2, 1, nullptr },

	{ 2, L"Commentator sounds", &Interface_Commentator, 0, 0, 1, 1, nullptr },

	{ 2, L"Write the log file", &Interface_Statistics_Log, 0, 0, 1, 1, nullptr },
    { 2, L"Pose-aware prediction", &Interface_Prediction_Poses, 0, 0, 1, 1, nullptr },

	{ 4, L"Yaw pattern", &Interface_Yaw_Pattern, 1, 0, 10, 1, nullptr },

	{ 4, L"Desync pattern", &Interface_Desync_Pattern, 1, 0, 5, 1, nullptr },
    { 4, L"Learn desync side", &Interface_Anti_Aim_Side_Learn, 0, 0, 1, 1, nullptr },

	{ 2, L"View statistics", nullptr, 2, 0, 0, 0, Get_Statistics },

	{ 2, L"Reset statistics", nullptr, 2, 0, 0, 0, Reset_Statistics },
    { 3, L"Minimum wall damage", &Interface_Autowall_Minimum_Damage, 1, 0, 100, 1, nullptr },
    { 3, L"Safe point coverage", &Interface_Safe_Point, 1, 0, 2, 1, nullptr },
    { 3, L"Backtracking", &Interface_Backtrack, 0, 0, 1, 1, nullptr },
    { 3, L"Packet-phase confidence", &Interface_Extrapolate_Minimum_Confidence, 1, 0, 1, .01f, nullptr },
    { 3, L"Predicted head score", &Interface_Extrapolate_Minimum_Hit, 1, 0, 1, .01f, nullptr },
    { 3, L"Lethal body fallback", &Interface_Body_Aim_Lethal, 0, 0, 1, 1, nullptr },
    { 4, L"Movement condition", &Interface_Anti_Aim_Edit_Condition, 1, 0, 3, 1, nullptr },
    { 4, L"Condition yaw range", &Interface_Condition_Yaw_Range[0], 1, -1, 180, 1, nullptr, 1 },
    { 4, L"Condition desync minimum", &Interface_Condition_Desync_Minimum[0], 1, -1, 90, 1, nullptr, 2 },
    { 4, L"Condition desync maximum", &Interface_Condition_Desync_Maximum[0], 1, -1, 90, 1, nullptr, 3 }
};

struct Menu_Tint_Structure
{
	const wchar_t* Name;

	const char* Value;

	__int32 Color[3];
};

Menu_Tint_Structure Menu_Tints[] =
{
	{ L"Grey", "0.75 0.75 0.75", { 191, 191, 191 } },

	{ L"White", "1.00 1.00 1.00", { 255, 255, 255 } },

	{ L"Purple", "0.70 0.35 0.80", { 178, 89, 204 } },

	{ L"Blue", "0.35 0.50 0.90", { 89, 128, 230 } },

	{ L"Dark", "0.30 0.30 0.35", { 77, 77, 89 } }
};

// The text is only replaced when it fits the buffer the engine allocated for this variable (its size follows the pointer)

void Menu_Write_String(Interface_Structure* Interface, const char* Text)
{
	__int32 Size = *(__int32*)Interface->Additional_Bytes_2;

	if (Interface->String != nullptr)
	{
		if (Size > (__int32)strlen(Text) && Size <= 1024)
		{
			strcpy(Interface->String, Text);
		}
	}
}

// Clamped, and in whole steps from the minimum, so repeated presses don't drift

float Menu_Snap(Menu_Item_Structure* Item, float Value)
{
	Value = std::clamp(Value, Item->Minimum, Item->Maximum);

	return Item->Minimum + (float)(__int32)((Value - Item->Minimum) / Item->Step + 0.5f) * Item->Step;
}

void Menu_Set(Menu_Item_Structure* Item, float Value)
{
	Value = Menu_Snap(Item, Value);

	Item->Interface->Floating_Point = Value;

	Item->Interface->Integer = (__int32)Value;

	char Text[32];

	snprintf(Text, sizeof(Text), "%g", Value);

	Menu_Write_String(Item->Interface, Text);

	if (Item->Handler != nullptr)
	{
		Item->Handler();
	}
}

__int32 Menu_Tint_Index()
{
	for (__int32 Index = 0; Index != sizeof(Menu_Tints) / sizeof(Menu_Tints[0]); Index += 1)
	{
		if (strcmp(Interface_Wall_Tint.String, Menu_Tints[Index].Value) == 0)
		{
			return Index;
		}
	}

	return -1;
}

void Menu_Change(Menu_Item_Structure* Item, __int32 Direction)
{
	if (Item->Kind == 0)
	{
		Menu_Set(Item, Item->Interface->Integer == 0 ? 1.f : 0.f);
	}

	if (Item->Kind == 1)
	{
		Menu_Set(Item, Item->Interface->Floating_Point + Direction * Item->Step);
	}

	if (Item->Kind == 3)
	{
		__int32 Count = sizeof(Menu_Tints) / sizeof(Menu_Tints[0]);

		__int32 Index = ((Menu_Tint_Index() + Direction) % Count + Count) % Count;

		Menu_Write_String(Item->Interface, Menu_Tints[Index].Value);

		Item->Handler();
	}

}

__int8 Menu_Open;

// The menu reads keys with GetAsyncKeyState, which takes nothing away from the game, so the arrows also moved and turned
// the player while the menu was open. The game window's procedure is wrapped: while the menu is open, the key-down
// messages of the menu keys are dropped. Key-up always goes through, so a key held when the menu opens can't stick.

WNDPROC Menu_Original_Window_Procedure;

__int8 Menu_Window_Unicode;

__int8 Menu_Is_Menu_Key(WPARAM Key)
{
	return Key == VK_HOME || Key == VK_UP || Key == VK_DOWN || Key == VK_LEFT || Key == VK_RIGHT || Key == VK_PRIOR || Key == VK_NEXT || Key == VK_RETURN;
}

// When the menu was last drawn open (GetTickCount): it is only drawn while alive, so after dying with it open the keys
// go back to the game

DWORD Menu_Last_Drawn;

void Menu_Release_Mouse();

LRESULT CALLBACK Menu_Window_Procedure(HWND Window, UINT Message, WPARAM W_Parameter, LPARAM L_Parameter)
{
	if (Menu_Original_Window_Procedure == nullptr)
	{
		return DefWindowProcW(Window, Message, W_Parameter, L_Parameter);
	}

	// The game writes its config on exit: a menu left open would save cl_mouseenable 0 and the next launch couldn't
	// turn the view. Closing the window or leaving it (alt-tab) closes the menu first.

	if (Message == WM_CLOSE || Message == WM_QUIT || Message == WM_DESTROY || (Message == WM_ACTIVATEAPP && W_Parameter == FALSE))
	{
		Menu_Release_Mouse();
	}

	if (Menu_Open == 1 && GetTickCount() - Menu_Last_Drawn < 200)
	{
		if (Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN)
		{
			if (Menu_Is_Menu_Key(W_Parameter) == 1)
			{
				return 0;
			}
		}

		// Enter also produces a character (the chat / console line)

		if (Message == WM_CHAR)
		{
			if (W_Parameter == '\r')
			{
				return 0;
			}
		}

		// Clicks belong to the menu (it reads the buttons itself): no shot, no zoom, no weapon switch behind it.
		// Button-up goes through, like key-up.

		if (Message == WM_LBUTTONDOWN || Message == WM_LBUTTONDBLCLK || Message == WM_RBUTTONDOWN || Message == WM_RBUTTONDBLCLK || Message == WM_MOUSEWHEEL)
		{
			return 0;
		}
	}

	if (Menu_Window_Unicode == 1)
	{
		return CallWindowProcW(Menu_Original_Window_Procedure, Window, Message, W_Parameter, L_Parameter);
	}

	return CallWindowProcA(Menu_Original_Window_Procedure, Window, Message, W_Parameter, L_Parameter);
}

// Set by Implement_Paint_Traverse: the menu and HUD are drawn from the global paint hook (always), not from the
// crosshair hook (only alive with a weapon)

__int8 Menu_Paint_Hooked;

// The game's window, for the cursor position (set by Menu_Hook_Window)

HWND Menu_Game_Window;

// Mouse: the row whose slider is being dragged (index into Menu_Items, -1 none), and the left button last frame

__int32 Menu_Active_Slider = -1;

__int8 Menu_Mouse_Was_Down;

// Open / close. In game the client re-centers the cursor every frame and turns its movement into view angles;
// "cl_mouseenable 0" stops both, so the cursor is free for the menu and the view stays still. Closing gives it back.

void Menu_Set_Open(__int8 Open)
{
	Menu_Open = Open;

	Menu_Active_Slider = -1;

	Menu_Mouse_Was_Down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

	Client_Command(Open == 1 ? "cl_mouseenable 0" : "cl_mouseenable 1");

	if (Open == 1)
	{
		ClipCursor(nullptr);
	}
}

// Close the menu if it is open (window closed or left, disconnect / quit: Shutdown.hpp)

void Menu_Release_Mouse()
{
	if (Menu_Open == 1)
	{
		Menu_Set_Open(0);
	}
}

__int32 Menu_Width = 860;

// Shared input/render geometry: 96 px header, 50 px rows, 460 px minimum height.

__int32 Menu_Get_Height()
{
	static __int32 Height;

	if (Height == 0)
	{
		__int32 Rows[sizeof(Menu_Pages) / sizeof(Menu_Pages[0])] = { };

		for (Menu_Item_Structure& Item : Menu_Items)
		{
			Rows[Item.Page] += 1;
		}

		Height = 460;

		for (__int32 Count : Rows)
		{
			Height = max(Height, 96 + Count * 50 + 35);
		}
	}

	return Height;
}

constexpr __int32 Menu_Side = 184;

constexpr __int32 Menu_Row_Height = 50;

// The game's main window ("Valve001") of this process; done once, from the first menu frame (the window exists by then)

void Menu_Hook_Window()
{
	static __int8 Tried;

	if (Tried == 1)
	{
		return;
	}

	Tried = 1;

	HWND Window = nullptr;

	Find_Window_Label:
	{
		Window = FindWindowExW(nullptr, Window, L"Valve001", nullptr);

		if (Window != nullptr)
		{
			DWORD Process = 0;

			GetWindowThreadProcessId(Window, &Process);

			if (Process != GetCurrentProcessId())
			{
				goto Find_Window_Label;
			}
		}
	}

	if (Window == nullptr)
	{
		_putws(L"[ - ] Menu -> game window not found, menu keys also reach the game");

		return;
	}

	Menu_Game_Window = Window;

	Menu_Window_Unicode = IsWindowUnicode(Window) != 0;

	if (Menu_Window_Unicode == 1)
	{
		Menu_Original_Window_Procedure = (WNDPROC)SetWindowLongPtrW(Window, GWLP_WNDPROC, (LONG_PTR)Menu_Window_Procedure);
	}
	else
	{
		Menu_Original_Window_Procedure = (WNDPROC)SetWindowLongPtrA(Window, GWLP_WNDPROC, (LONG_PTR)Menu_Window_Procedure);
	}

	if (Menu_Original_Window_Procedure == nullptr)
	{
		_putws(L"[ - ] Menu -> could not wrap the game window, menu keys also reach the game");
	}
}

#include "Menu_Render.hpp"

void Menu_Draw()
{
    int Condition = std::clamp(Interface_Anti_Aim_Edit_Condition.Integer, 0, 3);
    static int Previous_Condition = -1;
    if (Condition != Previous_Condition) Menu_Active_Slider = -1;
    Previous_Condition = Condition;
    for (auto& Item : Menu_Items)
    {
        if (Item.Condition_Field == 1) Item.Interface = &Interface_Condition_Yaw_Range[Condition];
        if (Item.Condition_Field == 2) Item.Interface = &Interface_Condition_Desync_Minimum[Condition];
        if (Item.Condition_Field == 3) Item.Interface = &Interface_Condition_Desync_Maximum[Condition];
    }

	Menu_Hook_Window();

	// A game that quit with the menu open in an older build (or crashed) saved cl_mouseenable 0: give it back once on load

	static __int8 Mouse_Restored;

	if (Mouse_Restored == 0)
	{
		Mouse_Restored = 1;

		if (Menu_Open == 0)
		{
			Client_Command("cl_mouseenable 1");
		}
	}

	// Keys count only while the game is the window in front

	DWORD Foreground_Process = 0;

	GetWindowThreadProcessId(GetForegroundWindow(), &Foreground_Process);

	__int8 Focused = Foreground_Process == GetCurrentProcessId();

	struct Key_Structure
	{
		__int32 Code;

		__int8 Down;

		DWORD Repeat_Time;
	};

	static Key_Structure Keys[] = { { VK_HOME }, { VK_UP }, { VK_DOWN }, { VK_LEFT }, { VK_RIGHT }, { VK_PRIOR }, { VK_NEXT }, { VK_RETURN } };

	DWORD Now = GetTickCount();

	// 1 on the press, and again while held (after 350 ms, every 60 ms) for the keys that repeat

	auto Pressed = [&](__int32 Number, __int8 Repeat) -> __int8
	{
		Key_Structure* Key = &Keys[Number];

		__int8 Down = Focused == 1 && (GetAsyncKeyState(Key->Code) & 0x8000) != 0;

		__int8 Result = 0;

		if (Down == 1)
		{
			if (Key->Down == 0)
			{
				Result = 1;

				Key->Repeat_Time = Now + 350;
			}
			else
			{
				if (Repeat == 1)
				{
					if ((__int32)(Now - Key->Repeat_Time) >= 0)
					{
						Result = 1;

						Key->Repeat_Time = Now + 60;
					}
				}
			}
		}

		Key->Down = Down;

		return Result;
	};

	if (Pressed(0, 0) == 1)
	{
		Menu_Set_Open(Menu_Open ^ 1);
	}

	if (Menu_Open == 0)
	{
		return;
	}

	Menu_Last_Drawn = Now;

	constexpr __int32 Page_Count = sizeof(Menu_Pages) / sizeof(Menu_Pages[0]);

	constexpr __int32 Item_Count = sizeof(Menu_Items) / sizeof(Menu_Items[0]);

	static __int32 Page;

	static __int32 Rows[Page_Count];

	__int32 Page_Items[Item_Count];

	__int32 Page_Item_Count = 0;

	// Mouse: the cursor in render coordinates (the window's client area can be a different size than the render
	// resolution), the left button, and its press this frame

	using Get_Screen_Size_Early_Type = __int32(__cdecl*)(__int32* Width, __int32* Height);

	__int32 Mouse_Screen_Width;

	__int32 Mouse_Screen_Height;

	Get_Screen_Size_Early_Type(605442480)(&Mouse_Screen_Width, &Mouse_Screen_Height);

	Menu_Width = min(860, max(420, Mouse_Screen_Width - 24));
	__int32 Menu_X = (Mouse_Screen_Width - Menu_Width) / 2;

	__int32 Menu_Y = (Mouse_Screen_Height - Menu_Get_Height()) / 2;

	POINT Cursor = { -1, -1 };

	{
		HWND Window = Menu_Game_Window != nullptr ? Menu_Game_Window : GetForegroundWindow();

		RECT Client;

		if (GetCursorPos(&Cursor) != 0 && ScreenToClient(Window, &Cursor) != 0 && GetClientRect(Window, &Client) != 0 && Client.right > 0 && Client.bottom > 0)
		{
			Cursor.x = MulDiv(Cursor.x, Mouse_Screen_Width, Client.right);

			Cursor.y = MulDiv(Cursor.y, Mouse_Screen_Height, Client.bottom);
		}
		else
		{
			Cursor.x = -1;

			Cursor.y = -1;
		}
	}

	static POINT Previous_Cursor = { -1, -1 };

	__int8 Mouse_Moved = Cursor.x != Previous_Cursor.x || Cursor.y != Previous_Cursor.y;

	Previous_Cursor = Cursor;

	__int8 Mouse_Down = Focused == 1 && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

	__int8 Mouse_Pressed = Mouse_Down == 1 && Menu_Mouse_Was_Down == 0;

	Menu_Mouse_Was_Down = Mouse_Down;

	if (Mouse_Down == 0)
	{
		Menu_Active_Slider = -1;
	}

	auto Mouse_Inside = [&](__int32 X0, __int32 Y0, __int32 X1, __int32 Y1) -> __int8
	{
		return Cursor.x >= X0 && Cursor.x < X1 && Cursor.y >= Y0 && Cursor.y < Y1;
	};

	// The close mark in the top right corner

	if (Mouse_Pressed == 1 && Mouse_Inside(Menu_X + Menu_Width - 30, Menu_Y + 8, Menu_X + Menu_Width - 8, Menu_Y + 30) == 1)
	{
		Menu_Set_Open(0);

		return;
	}

	// A page in the side bar

	if (Mouse_Pressed == 1)
	{
		for (__int32 Index = 0; Index != Page_Count; Index += 1)
		{
			if (Mouse_Inside(Menu_X + 8, Menu_Y + 88 + Index * 44, Menu_X + Menu_Side - 8, Menu_Y + 88 + Index * 44 + 36) == 1)
			{
				Page = Index;

				Mouse_Pressed = 0;
			}
		}
	}

	if (Pressed(5, 0) == 1)
	{
		Page = (Page + Page_Count - 1) % Page_Count;
	}

	if (Pressed(6, 0) == 1)
	{
		Page = (Page + 1) % Page_Count;
	}

	for (__int32 Index = 0; Index != Item_Count; Index += 1)
	{
		if (Menu_Items[Index].Page == Page)
		{
			Page_Items[Page_Item_Count] = Index;

			Page_Item_Count += 1;
		}
	}

	if (Pressed(1, 1) == 1)
	{
		Rows[Page] = (Rows[Page] + Page_Item_Count - 1) % Page_Item_Count;
	}

	if (Pressed(2, 1) == 1)
	{
		Rows[Page] = (Rows[Page] + 1) % Page_Item_Count;
	}

	// Mouse on the rows (same geometry as the drawing below): hovering selects, a click flips a switch, runs an action
	// or takes the next tint; on a number, the track is dragged and the two halves of the value box step down / up

	{
		__int32 Panel_X0 = Menu_X + Menu_Side + 14;

		__int32 Panel_X1 = Menu_X + Menu_Width - 14;

		__int32 Right = Panel_X1 - 14;

		__int32 Track_X0 = Right - 196;

		__int32 Track_X1 = Right - 68;

		if (Menu_Active_Slider != -1)
		{
			Menu_Item_Structure* Item = &Menu_Items[Menu_Active_Slider];

			float Fraction = std::clamp((Cursor.x - Track_X0) / (float)(Track_X1 - Track_X0), 0.f, 1.f);

			float Value = Menu_Snap(Item, Item->Minimum + Fraction * (Item->Maximum - Item->Minimum));

			// Only on a change: some handlers are expensive (the wall settings touch every material)

			if (Value != Item->Interface->Floating_Point)
			{
				Menu_Set(Item, Value);
			}
		}
		else
		{
			for (__int32 Index = 0; Index != Page_Item_Count; Index += 1)
			{
				__int32 Row_Y = Menu_Y + 96 + Index * Menu_Row_Height;

				if (Mouse_Inside(Panel_X0, Row_Y, Panel_X1, Row_Y + Menu_Row_Height) == 1)
				{
					if (Mouse_Moved == 1 || Mouse_Pressed == 1)
					{
						Rows[Page] = Index;
					}

					if (Mouse_Pressed == 1)
					{
						Menu_Item_Structure* Item = &Menu_Items[Page_Items[Index]];

						if (Item->Kind == 2)
						{
							Item->Handler();
						}
						else if (Item->Kind == 1)
						{
							if (Cursor.x >= Right - 56)
							{
								Menu_Change(Item, Cursor.x < Right - 28 ? -1 : 1);
							}
							else if (Cursor.x >= Track_X0 - 6 && Cursor.x < Track_X1 + 6)
							{
								Menu_Active_Slider = Page_Items[Index];
							}
						}
						else
						{
							Menu_Change(Item, 1);
						}
					}
				}
			}
		}
	}

	Menu_Item_Structure* Selected = &Menu_Items[Page_Items[Rows[Page]]];

	if (Selected->Kind == 2)
	{
		if (Pressed(7, 0) == 1)
		{
			Selected->Handler();
		}
	}
	else
	{
		// A switch flips once per press, a number repeats while the key is held

		__int8 Repeat = Selected->Kind == 1;

		if (Pressed(3, Repeat) == 1)
		{
			Menu_Change(Selected, -1);
		}

		if (Pressed(4, Repeat) == 1)
		{
			Menu_Change(Selected, 1);
		}
	}

	Menu_Render(Page, Page_Items, Page_Item_Count, Rows[Page], Menu_X, Menu_Y, Cursor);
}

// Hud: a watermark in the top right corner (name, frames per second, latency, tick rate) and a telemetry panel on the
// left with what the aimbot is doing. Drawn with the menu, so while alive with a weapon.

void Menu_Draw_Hud()
{
	if (Interface_Hud.Integer == 0)
	{
		return;
	}

	void* Local_Player = *(void**)607867332;

	if (Local_Player == nullptr)
	{
		return;
	}

	void* Surface = *(void**)608279384;

	auto Method = [&](unsigned __int32 Offset) -> unsigned __int32
	{
		return *(unsigned __int32*)Surface + Offset;
	};

	using Set_Text_Font_Type = void(__thiscall**)(void* Surface, unsigned __int32 Font);

	using Set_Text_Color_Type = void(__thiscall**)(void* Surface, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha);

	using Set_Text_Position_Type = void(__thiscall**)(void* Surface, __int32 X, __int32 Y);

	using Print_Text_Type = void(__thiscall**)(void* Surface, const wchar_t* Text, __int32 Length, __int32 Draw_Type);

	Midnight::Canvas Hud_Theme;
	unsigned __int32 Font = Hud_Theme.Font();

	auto Panel = [&](__int32 X0, __int32 Y0, __int32 X1, __int32 Y1) -> void
	{
		Hud_Theme.Glass(X0, Y0, X1, Y1, 8);
	};

    auto Text_Width = [&](const wchar_t* Text) -> int
    {
        return Hud_Theme.Width(Text);
    };

	auto Text = [&](const wchar_t* Text, __int32 X, __int32 Y, __int32 Red, __int32 Green, __int32 Blue) -> void
	{
		(*Set_Text_Font_Type(Method(0x44)))(Surface, Font);

		(*Set_Text_Color_Type(Method(0x4C)))(Surface, Red, Green, Blue, 255);

		(*Set_Text_Position_Type(Method(0x50)))(Surface, X, Y);

		(*Print_Text_Type(Method(0x58)))(Surface, Text, (__int32)wcslen(Text), 0);
	};

	using Get_Screen_Size_Type = __int32(__cdecl*)(__int32* Width, __int32* Height);

	__int32 Screen_Width;

	__int32 Screen_Height;

	Get_Screen_Size_Type(605442480)(&Screen_Width, &Screen_Height);

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	// Frames per second, smoothed so the number can be read

	static float Frame_Time;

	Frame_Time += (Global_Variables->Absolute_Frame_Time - Frame_Time) * 0.05f;

	float Latency = 0.f;

	void* Network_Channel = *(void**)540608912;

	if (Network_Channel != nullptr)
	{
		using Get_Latency_Type = float(__thiscall*)(void* Network_Channel, __int32 Type);

		Latency = Get_Latency_Type(537919008)(Network_Channel, 0);
	}

	wchar_t Line[160];

	swprintf(Line, 160, L"COMPITATOR WARE   |   %.0f fps   |   %.0f ms   |   %.0f tick", Frame_Time > 0.f ? 1.f / Frame_Time : 0.f, Latency * 1000.f, 1.f / Global_Variables->Interval_Per_Tick);

	__int32 Wide = Text_Width(Line);

	Panel(Screen_Width - Wide - 34, 12, Screen_Width - 12, 36);

	Text(Line, Screen_Width - Wide - 23, 17, 234, 237, 245);

	// Telemetry

	__int32 Enemies = 0;

	for (__int32 Number = 1; Number <= Global_Variables->Maximum_Clients; Number += 1)
	{
		void* Entity = *(void**)((unsigned __int32)607973860 + ((Number - 4097) << 4));

		if (Entity != nullptr && Entity != Local_Player)
		{
			if (*(__int8*)((unsigned __int32)Entity + 135) == 0 && *(__int8*)((unsigned __int32)Entity + 320) == 0)
			{
				Enemies += *(__int32*)((unsigned __int32)Entity + 144) != *(__int32*)((unsigned __int32)Local_Player + 144);
			}
		}
	}

	__int32 Shots = 0;

	__int32 Hits = 0;

	__int32 Unregistered = 0;

	for (__int32 Index = 0; Index != Statistics_Resolver_Count; Index += 1)
	{
		Shots += Statistics_Resolver[Index].Shots;

		Hits += Statistics_Resolver[Index].Head_Hits + Statistics_Resolver[Index].Body_Hits;

		Unregistered += Statistics_Resolver[Index].Unregistered;
	}

	wchar_t Lines[7][160];

	swprintf(Lines[0], 160, L"Resolver & Telemetry");

	swprintf(Lines[1], 160, L"Enemies: %d   |   my choke: %d ticks   |   %ls", Enemies, Statistics_Last_Send_Choked, Headshot_Only_Active() == 1 ? L"headshot only" : L"body counts");

	swprintf(Lines[2], 160, L"Shots: %d   |   hit %d (%.0f%%)   |   unconfirmed %d", Shots, Hits, Shots == 0 ? 0.f : Hits * 100.f / Shots, Unregistered);

	swprintf(Lines[3], 160, L"Last shot: %hs", Statistics_Last_Result);

	__int32 Target = Statistics_Shot.Target;

	if (Target > 0 && Target < 65 && Bruteforce_Angles_Count != 0)
	{
		Player_Data_Structure* Player_Data = &Players_Data[Target];

		if (Player_Data->Memory_Tolerance != 0)
		{
			swprintf(Lines[4], 160, L"Target #%d: angle %.0f memorized (%d shots left)", Target, Player_Data->Memorized_Y, Player_Data->Memory_Tolerance);
		}
		else
		{
			swprintf(Lines[4], 160, L"Target #%d: next angle %.0f   |   his choke %d", Target, Bruteforce_Angles[Player_Data->Shots_Fired % Bruteforce_Angles_Count], Player_Data->Choked_Ticks);
		}
	}
	else
	{
		swprintf(Lines[4], 160, L"Target: none yet");
	}

    swprintf(Lines[5], 160, L"Record: %d back | context %d | clock %ls", Combat_Selected_Record_Age,
        Combat_Selected_Context, Combat_Current_Timing.Server_Clock ? L"tickbase" : L"fallback");
    swprintf(Lines[6], 160, L"Shot state: %hs | out %.0f / in %.0f ms", Combat_Block_Reason,
        Combat_Current_Timing.Outgoing * 1000.f, Combat_Current_Timing.Incoming * 1000.f);
    __int32 Panel_Width = 0;

	for (__int32 Index = 0; Index != 7; Index += 1)
	{
		Panel_Width = max(Panel_Width, Text_Width(Lines[Index]));
	}

	__int32 X = 16;

	__int32 Y = Screen_Height / 3;

	Panel(X, Y, X + Panel_Width + 24, Y + 12 + 7 * 17);

	for (__int32 Index = 0; Index != 7; Index += 1)
	{
		Text(Lines[Index], X + 12, Y + 7 + Index * 17, Index == 0 ? 151 : 147, Index == 0 ? 163 : 154, Index == 0 ? 255 : 173);
	}
}
