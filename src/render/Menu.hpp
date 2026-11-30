#include "../core/V7_Utility_Keys.hpp"
#include "../core/V7_Profiles.hpp"
// Menu: the console settings as a panel on screen, drawn from the global paint hook (Paint_Traverse.hpp), so also in
// the main menu and while dead. Mouse: click a page or a row, drag a slider, click the halves of a value box.
// The keyboard works as well:
//   Home                   open / close
//   Up / Down              select a row
//   Left / Right           change the value (hold to repeat), Enter runs an action row
//   Page Up / Page Down    previous / next page
// Numeric changes go through the engine's native console setter and callback.

struct Menu_Item_Structure
{
	__int32 Page;

	const wchar_t* Label;

	Interface_Structure* Interface;

	// 0 switch, 1 number, 2 action, 3 tint, 4 named enum, 5 key, 6 profile name.

	__int8 Kind;

	float Minimum;

	float Maximum;

	float Step;

	void (*Handler)();
    int Condition_Field = 0;
    int Weapon_Field = 0;
};

const wchar_t* Menu_Pages[] = {L"Aimbot", L"Resolver", L"Anti-aim", L"Network", L"Exploits", L"Visuals", L"Profiles", L"Settings"};

Menu_Item_Structure Menu_Items[] =
{
    {0,L"Minimum wall damage",&Interface_Autowall_Minimum_Damage,1,0,200,1,nullptr},
    {0,L"Point scale",&Interface_Hitscan_Point_Scale,1,0,1,.05f,nullptr},
    {0,L"Lethal body fallback",&Interface_Body_Aim_Lethal,0,0,1,1,nullptr},
    {0,L"Grounded auto-stop",&Interface_V7_Auto_Stop,0,0,1,1,nullptr},
    {0,L"Auto-scope",&Interface_V7_Auto_Scope,0,0,1,1,nullptr},
    {0,L"Auto-peek key",&Interface_V7_Auto_Peek_Key,5,0,255,1,nullptr},
    {0,L"Damage override key",&Interface_V7_Damage_Key,5,0,255,1,nullptr},
    {0,L"Override damage",&Interface_V7_Override_Damage,1,0,200,1,nullptr},
    {0,L"Body override key",&Interface_V7_Body_Key,5,0,255,1,nullptr},
    {0,L"Spread sampling minimum",&Interface_V7_Spread_Minimum,1,0,1,.05f,nullptr},
    {0,L"Weapon editor",&Interface_V7_Weapon_Edit,4,0,31,1,nullptr},
    {0,L"Enable weapon overrides",&V7_Weapons[0].Enabled,0,0,1,1,nullptr,0,1},
    {0,L"Weapon wall damage",&V7_Weapons[0].Damage,1,-1,200,1,nullptr,0,2},
    {0,L"Weapon point scale",&V7_Weapons[0].Scale,1,-1,1,.05f,nullptr,0,3},
    {0,L"Weapon coverage",&V7_Weapons[0].Coverage,1,-1,2,1,nullptr,0,4},
    {0,L"Weapon spread minimum",&V7_Weapons[0].Spread,1,-1,1,.05f,nullptr,0,5},
    {0,L"Weapon auto-stop",&V7_Weapons[0].Stop,1,-1,1,1,nullptr,0,6},
    {0,L"Weapon auto-scope",&V7_Weapons[0].Scope,1,-1,1,1,nullptr,0,7},
    {1,L"Adaptive resolver",&Interface_Bruteforce_Adaptive,0,0,1,1,nullptr},
    {1,L"Server damage policy",&Interface_Headshot_Only,4,0,2,1,nullptr},
    {1,L"Backtracking",&Interface_Backtrack,0,0,1,1,nullptr},
    {1,L"Safe point coverage",&Interface_Safe_Point,4,0,2,1,nullptr},
    {1,L"Resolve pitch",&Interface_Resolve_Pitch,0,0,1,1,nullptr},
    {1,L"Keep learned pitch through round starts",&Interface_Pitch_Arm_Keep,0,0,1,1,nullptr},
    {1,L"Pitch evidence from close extrapolated passes",&Interface_Pitch_Close_Pass,0,0,1,1,nullptr},
    {1,L"Remember fake pitch per player",&Interface_Pitch_Memory,0,0,1,1,nullptr},
    {1,L"Pitch evidence through walls",&Interface_Pitch_Wall_Feedback,0,0,1,1,nullptr},
    {1,L"No-choke hint",&Interface_Resolver_No_Choke,0,0,1,1,nullptr},
    {1,L"On-shot hint",&Interface_Resolver_On_Shot,0,0,1,1,nullptr},
    {1,L"Pose-aware prediction",&Interface_Prediction_Poses,0,0,1,1,nullptr},
    {1,L"Resolver learns from extrapolated shots",&Interface_Resolver_Extrapolated,0,0,1,1,nullptr},
    {1,L"Packet-phase confidence",&Interface_Extrapolate_Minimum_Confidence,1,0,1,.01f,nullptr},
    {1,L"Predicted head score",&Interface_Extrapolate_Minimum_Hit,1,0,1,.01f,nullptr},
    {1,L"View resolver statistics",nullptr,2,0,0,0,Get_Statistics},
    {1,L"Log current resolver evidence",nullptr,2,0,0,0,V7_Print_Resolver},
    {2,L"Classic AA (old Segregation)",&Interface_Anti_Aim_Classic,0,0,1,1,nullptr},
    {2,L"Classic: fake-up pitch (-180)",&Interface_Classic_Fake_Up,0,0,1,1,nullptr},
    {2,L"Classic: learn pitch per enemy (up/down)",&Interface_Classic_Pitch_Learner,0,0,1,1,nullptr},
    {2,L"Classic side (0 fixed, 1 flip, 2 learn)",&Interface_Anti_Aim_Classic_Flip,1,0,2,1,nullptr},
    {2,L"AA with no enemy sent (last seen, then view)",&Interface_Anti_Aim_Always,0,0,1,1,nullptr},
    {2,L"Pitch",&Interface_Angle_X,1,-180,180,1,nullptr},
    {2,L"Choked yaw, even commands",&Interface_First_Choked_Angle_Y,1,-180,180,1,nullptr},
    {2,L"Choked yaw, odd commands",&Interface_Second_Choked_Angle_Y,1,-180,180,1,nullptr},
    {2,L"Sent yaw",&Interface_Angle_Y,1,-180,180,1,nullptr},
    {2,L"Yaw pattern",&Interface_Yaw_Pattern,4,0,10,1,nullptr},
    {2,L"Desync pattern",&Interface_Desync_Pattern,4,0,5,1,nullptr},
    {2,L"Learn desync side",&Interface_Anti_Aim_Side_Learn,0,0,1,1,nullptr},
    {2,L"Predictive defense",&Interface_Defense_Controller,0,0,1,1,nullptr},
    {2,L"Global yaw range",&Interface_Yaw_Range,1,0,180,1,nullptr},
    {2,L"Global desync minimum",&Interface_Desync_Minimum,1,0,90,1,nullptr},
    {2,L"Global desync maximum",&Interface_Desync_Maximum,1,0,90,1,nullptr},
    {2,L"Freestanding",&Interface_Freestanding,0,0,1,1,nullptr},
    {2,L"Pose break",&Interface_Pose_Break,4,0,3,1,nullptr},
    {2,L"Fake duck",&Interface_Fake_Duck,4,0,2,1,nullptr},
    {2,L"Manual left key",&Interface_V7_Left_Key,5,0,255,1,nullptr},
    {2,L"Manual right key",&Interface_V7_Right_Key,5,0,255,1,nullptr},
    {2,L"Manual back key",&Interface_V7_Back_Key,5,0,255,1,nullptr},
    {2,L"Invert group side key",&Interface_V7_Invert_Key,5,0,255,1,nullptr},
    {2,L"Movement condition",&Interface_Anti_Aim_Edit_Condition,4,0,3,1,nullptr},
    {2,L"Condition yaw range",&Interface_Condition_Yaw_Range[0],1,-1,180,1,nullptr,1},
    {2,L"Condition desync minimum",&Interface_Condition_Desync_Minimum[0],1,-1,90,1,nullptr,2},
    {2,L"Condition desync maximum",&Interface_Condition_Desync_Maximum[0],1,-1,90,1,nullptr,3},
    {3,L"Adaptive timing uncertainty",&Interface_V7_Network_Auto,0,0,1,1,nullptr},
    {3,L"Prediction wait ticks",&Interface_Extrapolate_Wait_Ticks,1,0,6,1,nullptr},
    {3,L"Hide shots (send with next AA command)",&Interface_Hide_Shot,0,0,1,1,nullptr},
    {3,L"Minimum choked commands",&Interface_Minimum_Choked_Commands,1,0,21,1,nullptr},
    {3,L"Classic: extra choke past 64 units (0-N)",&Interface_Anti_Aim_Classic_Jitter,1,0,6,1,nullptr},
    {3,L"Maximum choked commands",&Interface_Maximum_Choked_Commands,1,1,21,1,nullptr},
    {3,L"Log network snapshot",nullptr,2,0,0,0,V7_Print_Network},
    {4,L"Experimental shift mode",&Interface_V7_Shift_Mode,4,0,3,1,nullptr},
    {4,L"Maximum extra commands",&Interface_V7_Shift_Maximum,1,0,14,1,nullptr},
    {4,L"Lag exploit",&Interface_Lag_Exploit,0,0,1,1,nullptr},
    {4,L"Log capability status",nullptr,2,0,0,0,V7_Print_Shift},
    {5,L"ESP",&Interface_ESP,0,0,1,1,nullptr},
    {5,L"Watermark and telemetry",&Interface_Hud,0,0,1,1,nullptr},
    {5,L"Player chams",&Interface_Player_Chams,0,0,1,1,Precache_Apply_All},
    {5,L"Wall opacity",&Interface_Wall_Alpha,1,0,1,.05f,Precache_Apply_All},
    {5,L"World tint",&Interface_Wall_Tint,3,0,0,0,Precache_Apply_All},
    {5,L"Hit markers",&Interface_Hit_Marker,4,0,2,1,nullptr},
    {6,L"Profile name",nullptr,6,0,0,0,nullptr},
    {6,L"Save profile",nullptr,2,0,0,0,V7_Save_Profile},
    {6,L"Load profile",nullptr,2,0,0,0,V7_Load_Profile},
    {7,L"Commentator sounds",&Interface_Commentator,0,0,1,1,nullptr},
    {7,L"Write log file",&Interface_Statistics_Log,0,0,1,1,nullptr},
    {7,L"Takeoff guard (0 off, 1 <100 u/s, 2 <290 u/s)",&Interface_Takeoff_Guard,1,0,2,1,nullptr},
    {7,L"Circle strafe",&Interface_Circle_Strafe,0,0,1,1,nullptr},
    {7,L"Circle strafe key",&Interface_Circle_Strafe_Key,5,0,254,1,nullptr},
    {7,L"Bind behavior",&Interface_V7_Bind_Toggle,4,0,1,1,nullptr},
    {7,L"View statistics",nullptr,2,0,0,0,Get_Statistics},
    {7,L"Reset statistics",nullptr,2,0,0,0,Reset_Statistics}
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
    if (!Item->Interface || (Item->Weapon_Field && Interface_V7_Weapon_Edit.Integer == 0)) return;
    Value = Menu_Snap(Item, Value);
    for (int i = 0; i < V7_Setting_Count; ++i)
        if (V7_Settings[i].Value == Item->Interface)
        {
            char command[160]; snprintf(command, sizeof(command), "%s %.8g", V7_Settings[i].Name, Value);
            Client_Command(command);
            return;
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

	if (Item->Kind == 1 || Item->Kind == 4)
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
DWORD V7_UI_Suppress_Until;

void Menu_Capture_Key(int key)
{
    if (!V7_Bind_Capture) return;
    for (int i = 0; i < V7_Setting_Count; ++i)
        if (V7_Settings[i].Value == V7_Bind_Capture)
        {
            char command[128]; snprintf(command, sizeof(command), "%s %d", V7_Settings[i].Name, key == VK_ESCAPE ? 0 : key);
            Client_Command(command); break;
        }
    V7_Bind_Capture = nullptr; V7_UI_Suppress_Until = GetTickCount() + 200;
}

LRESULT CALLBACK Menu_Window_Procedure(HWND Window, UINT Message, WPARAM W_Parameter, LPARAM L_Parameter)
{
    static WPARAM Captured_Circle_Key = 0;
    static unsigned int Captured_Utility_Keys = 0;
    if (Message == WM_ACTIVATEAPP && W_Parameter == FALSE)
    { Captured_Circle_Key = 0; Captured_Utility_Keys = 0; Circle_Strafe_Was_Down = 0; V7_Utility_Release('V'); V7_Utility_Release('P'); }
    if (W_Parameter == 'V' || W_Parameter == 'P')
    {
        const unsigned int bit = W_Parameter == 'V' ? 1u : 2u;
        if (Message == WM_KEYUP || Message == WM_SYSKEYUP)
        {
            V7_Utility_Release(static_cast<int>(W_Parameter));
            if (Captured_Utility_Keys & bit) { Captured_Utility_Keys &= ~bit; return 0; }
        }
        if ((Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN) && V7_Utility_Input_Allowed())
        { V7_Utility_Press(static_cast<int>(W_Parameter)); Captured_Utility_Keys |= bit; return 0; }
    }
    if ((Message == WM_KEYUP || Message == WM_SYSKEYUP) && Captured_Circle_Key && W_Parameter == Captured_Circle_Key)
    { Captured_Circle_Key = 0; return 0; }
    if ((Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN) && !Menu_Open
        && Interface_Circle_Strafe.Integer && W_Parameter == static_cast<WPARAM>(Interface_Circle_Strafe_Key.Integer)
        && Circle_Strafe_Input_Allowed())
    { Captured_Circle_Key = W_Parameter; return 0; }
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
        if ((Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN) && V7_Bind_Capture)
        { Menu_Capture_Key(static_cast<int>(W_Parameter)); return 0; }
        if (V7_Bind_Capture && (Message == WM_LBUTTONDOWN || Message == WM_RBUTTONDOWN || Message == WM_MBUTTONDOWN))
        { Menu_Capture_Key(Message == WM_LBUTTONDOWN ? VK_LBUTTON : Message == WM_RBUTTONDOWN ? VK_RBUTTON : VK_MBUTTON); return 0; }
        if (V7_Profile_Editing)
        {
            if (Message == WM_KEYDOWN || Message == WM_SYSKEYDOWN)
            { if (W_Parameter == VK_ESCAPE || W_Parameter == VK_RETURN) { V7_Profile_Editing = false; V7_UI_Suppress_Until = GetTickCount() + 200; } return 0; }
            if (Message == WM_CHAR)
            {
                const char c = static_cast<char>(W_Parameter); const size_t length = strlen(V7_Profile_Name);
                if (c == '\b' && length) V7_Profile_Name[length - 1] = 0;
                else if (length < 32 && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
                { V7_Profile_Name[length] = c; V7_Profile_Name[length + 1] = 0; }
                return 0;
            }
        }
        if (Message == WM_CHAR && static_cast<LONG>(V7_UI_Suppress_Until - GetTickCount()) > 0) return 0;
        if (Message == WM_MOUSEWHEEL)
        { V7_Mouse_Wheel += static_cast<short>(HIWORD(W_Parameter)) / WHEEL_DELTA; return 0; }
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

extern int Menu_Dropdown;
void Menu_Set_Open(__int8 Open)
{
	Menu_Open = Open; V7_Menu_Open = Open != 0;
    V7_Bind_Capture = nullptr; V7_Profile_Editing = false;
    Menu_Dropdown = -1; V7_Mouse_Wheel = 0;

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

int Menu_Height = 620;
int Menu_Scroll[8]{};
int Menu_Visible_Rows = 9;
int Menu_Dropdown = -1, Menu_Drop_Scroll = 0;
int Menu_Drop_X = 0, Menu_Drop_Y = 0, Menu_Drop_W = 0, Menu_Drop_Count = 0;
int Menu_Nav_Height = 44;
__int32 Menu_Get_Height() { return Menu_Height; }
int Menu_Side = 184;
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

void Menu_Update_Bindings()
{
    static bool Registered_Condition_Bounds = false;
    if (!Registered_Condition_Bounds)
    {
        for (int condition = 0; condition < 4; ++condition)
            for (int i = 0; i < V7_Setting_Count; ++i)
            {
                auto& setting = V7_Settings[i];
                if (setting.Value == &Interface_Condition_Yaw_Range[condition]
                    || setting.Value == &Interface_Condition_Desync_Minimum[condition]
                    || setting.Value == &Interface_Condition_Desync_Maximum[condition])
                { setting.Included = true; setting.Minimum = -1.f; setting.Maximum = setting.Value == &Interface_Condition_Yaw_Range[condition] ? 180.f : 90.f; }
            }
        Registered_Condition_Bounds = true;
    }
    static int Previous_Weapon = -1, Previous_Count = -1;
    int Weapon = std::clamp(Interface_V7_Weapon_Edit.Integer, 0, V7_Weapon_Count - 1);
    int Condition = std::clamp(Interface_Anti_Aim_Edit_Condition.Integer, 0, 3);
    static int Previous_Condition = -1;
    if (Condition == Previous_Condition && Weapon == Previous_Weapon && V7_Weapon_Count == Previous_Count) return;
    Menu_Active_Slider = -1;
    Previous_Weapon = Weapon; Previous_Count = V7_Weapon_Count;
    Previous_Condition = Condition;
    for (auto& Item : Menu_Items)
    {
        if (Item.Condition_Field == 1) Item.Interface = &Interface_Condition_Yaw_Range[Condition];
        if (Item.Condition_Field == 2) Item.Interface = &Interface_Condition_Desync_Minimum[Condition];
        if (Item.Condition_Field == 3) Item.Interface = &Interface_Condition_Desync_Maximum[Condition];
        if (Item.Interface == &Interface_V7_Weapon_Edit) Item.Maximum = static_cast<float>(V7_Weapon_Count - 1);
        if (Item.Weapon_Field)
        {
            auto& row = V7_Weapons[std::clamp(Interface_V7_Weapon_Edit.Integer, 0, V7_Weapon_Count - 1)];
            Interface_Structure* fields[7] = {&row.Enabled, &row.Damage, &row.Scale, &row.Coverage, &row.Spread, &row.Stop, &row.Scope};
            Item.Interface = fields[Item.Weapon_Field - 1];
        }
        if (Item.Interface && Item.Kind != 2 && Item.Kind != 3)
            for (int i = 0; i < V7_Setting_Count; ++i)
                if (V7_Settings[i].Value == Item.Interface)
                { V7_Settings[i].Included = true; V7_Settings[i].Minimum = Item.Minimum; V7_Settings[i].Maximum = Item.Maximum; break; }
    }

}

void Menu_Draw()
{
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
        if (V7_Profile_Editing || V7_Bind_Capture || static_cast<LONG>(V7_UI_Suppress_Until - Now) > 0)
        { Key->Down = Down; return 0; }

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

    V7_Utility_Update();

	if (Menu_Open == 0)
	{
		return;
	}

    Menu_Update_Bindings();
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

	Menu_Width = min(1000, max(420, Mouse_Screen_Width - 24));
    Menu_Height = min(680, max(260, Mouse_Screen_Height - 24));
    Menu_Side = Mouse_Screen_Width < 700 ? 146 : 184;
    Menu_Nav_Height = std::clamp((Menu_Height - 200) / 8, 20, 44);
    Menu_Visible_Rows = max(1, (Menu_Height - 154) / Menu_Row_Height);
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
    if (static_cast<LONG>(V7_UI_Suppress_Until - Now) > 0) Mouse_Pressed = 0;

	if (Mouse_Down == 0)
	{
		Menu_Active_Slider = -1;
	}

	auto Mouse_Inside = [&](__int32 X0, __int32 Y0, __int32 X1, __int32 Y1) -> __int8
	{
		return Cursor.x >= X0 && Cursor.x < X1 && Cursor.y >= Y0 && Cursor.y < Y1;
	};
    if (Menu_Dropdown >= 0 && Mouse_Pressed)
    {
        if (Mouse_Inside(Menu_Drop_X, Menu_Drop_Y, Menu_Drop_X + Menu_Drop_W, Menu_Drop_Y + Menu_Drop_Count * 25))
        {
            auto& item = Menu_Items[Menu_Dropdown];
            Menu_Set(&item, item.Minimum + Menu_Drop_Scroll + (Cursor.y - Menu_Drop_Y) / 25);
        }
        Menu_Dropdown = -1; Mouse_Pressed = 0;
    }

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
			if (Mouse_Inside(Menu_X + 8, Menu_Y + 88 + Index * Menu_Nav_Height, Menu_X + Menu_Side - 8, Menu_Y + 88 + Index * Menu_Nav_Height + Menu_Nav_Height - 4) == 1)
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
    static int Previous_Page = -1;
    if (Page != Previous_Page)
    { Menu_Dropdown = -1; Menu_Active_Slider = -1; V7_Profile_Editing = false; V7_Bind_Capture = nullptr; Previous_Page = Page; }
    const bool Up = Pressed(1, 1), Down = Pressed(2, 1);

	if (Up)
	{
		Rows[Page] = (Rows[Page] + Page_Item_Count - 1) % Page_Item_Count;
	}

	if (Down)
	{
		Rows[Page] = (Rows[Page] + 1) % Page_Item_Count;
	}
    if (Up || Down)
    {
        if (Rows[Page] < Menu_Scroll[Page]) Menu_Scroll[Page] = Rows[Page];
        if (Rows[Page] >= Menu_Scroll[Page] + Menu_Visible_Rows) Menu_Scroll[Page] = Rows[Page] - Menu_Visible_Rows + 1;
    }
    if (V7_Mouse_Wheel)
    {
        if (Menu_Dropdown >= 0)
        {
            auto& item = Menu_Items[Menu_Dropdown];
            Menu_Drop_Scroll = std::clamp(Menu_Drop_Scroll - V7_Mouse_Wheel,
                0, max(0, static_cast<int>(item.Maximum - item.Minimum + 1) - Menu_Drop_Count));
        }
        else Menu_Scroll[Page] -= V7_Mouse_Wheel * 3;
        V7_Mouse_Wheel = 0; Menu_Active_Slider = -1;
    }
    Menu_Scroll[Page] = std::clamp(Menu_Scroll[Page], 0, max(0, Page_Item_Count - Menu_Visible_Rows));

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
			for (__int32 Index = Menu_Scroll[Page]; Index < min(Page_Item_Count, Menu_Scroll[Page] + Menu_Visible_Rows); Index += 1)
			{
				__int32 Row_Y = Menu_Y + 96 + (Index - Menu_Scroll[Page]) * Menu_Row_Height;

				if (Mouse_Inside(Panel_X0, Row_Y, Panel_X1, Row_Y + Menu_Row_Height) == 1)
				{
					if (Mouse_Moved == 1 || Mouse_Pressed == 1)
					{
						Rows[Page] = Index;
					}

					if (Mouse_Pressed == 1)
					{
						Menu_Item_Structure* Item = &Menu_Items[Page_Items[Index]];
                        V7_Profile_Editing = false;

						if (Item->Kind == 2)
						{
							Item->Handler();
						}
						else if (Item->Kind == 4)
                        {
                            Menu_Dropdown = Menu_Dropdown == Page_Items[Index] ? -1 : Page_Items[Index];
                            Menu_Drop_Scroll = 0;
                        }
                        else if (Item->Kind == 5)
                        { V7_Bind_Capture = Item->Interface; V7_Profile_Editing = false; }
                        else if (Item->Kind == 6)
                        { V7_Profile_Editing = true; V7_Bind_Capture = nullptr; }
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

	Rows[Page] = std::clamp(Rows[Page], 0, Page_Item_Count - 1);
    Menu_Item_Structure* Selected = &Menu_Items[Page_Items[Rows[Page]]];

	if (Selected->Kind == 2)
	{
		if (Pressed(7, 0) == 1)
		{
			Selected->Handler();
		}
	}
	else if (Selected->Kind == 5)
    { if (Pressed(7, 0)) V7_Bind_Capture = Selected->Interface; }
    else if (Selected->Kind == 6)
    { if (Pressed(7, 0)) V7_Profile_Editing = true; }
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
        // HUD panels redraw every frame; keep glass/shadows on the open menu.
        Hud_Theme.Rect(X0, Y0, X1, Y1, Midnight::Border);
        Hud_Theme.Rect(X0 + 1, Y0 + 1, X1 - 1, Y1 - 1, Midnight::Surface);
        Hud_Theme.Rect(X0 + 1, Y0 + 1, X1 - 1, Y0 + 2, {147, 163, 219, 60});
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

    static wchar_t Line[160]{};
    static int Wide = 0;
    static float Next_Watermark = -100.f;
    if (Global_Variables->Real_Time >= Next_Watermark || Global_Variables->Real_Time < Next_Watermark - .1f)
    {
        swprintf_s(Line, L"COMPITATOR V7.6.1 |   %.0f fps   |   %.0f ms   |   %.0f tick", Frame_Time > 0.f ? 1.f / Frame_Time : 0.f, Latency * 1000.f, 1.f / Global_Variables->Interval_Per_Tick);
        Wide = Text_Width(Line);
        Next_Watermark = Global_Variables->Real_Time + .05f;
    }

	Panel(Screen_Width - Wide - 34, 12, Screen_Width - 12, 36);

	Text(Line, Screen_Width - Wide - 23, 17, 234, 237, 245);

	// Telemetry

    constexpr int Hud_Lines = 9;
    static wchar_t Lines[Hud_Lines][160]{};
    static char Cached_Result[96]{};
    static int Panel_Width = 0, Last_Serial = -1;
    static unsigned int Last_Session = 0;
    static float Next_Telemetry = -100.f;
    const float Now = Global_Variables->Real_Time;
    if (Now >= Next_Telemetry || Now < Next_Telemetry - .2f || Last_Serial != Statistics_Next_Serial
        || Last_Session != V7_Session || strcmp(Cached_Result, Statistics_Last_Result))
    {
        Next_Telemetry = Now + .1f; Last_Serial = Statistics_Next_Serial; Last_Session = V7_Session;
        strcpy_s(Cached_Result, Statistics_Last_Result);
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


    swprintf(Lines[0], 160, L"Resolver & Telemetry  |  V7.6.1");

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
    swprintf(Lines[7], 160, L"Timing: jitter %.0f ms | event delay %.0f ms | samples %u", V7_Network.Jitter * 1000.f,
        Statistics_Event_Delay * 1000.f, V7_Network.Count);
    swprintf(Lines[8], 160, L"Shift: %hs | charge %d | observed cap %d", V7_Shift.Status(), V7_Shift.Charge, V7_Shift.Verified);
    Panel_Width = 0;

	for (__int32 Index = 0; Index != Hud_Lines; Index += 1)
	{
		Panel_Width = max(Panel_Width, Text_Width(Lines[Index]));
	}

    }

	__int32 X = 16;

	__int32 Y = Screen_Height / 3;

	Panel(X, Y, X + Panel_Width + 24, Y + 12 + Hud_Lines * 17);

	for (__int32 Index = 0; Index != Hud_Lines; Index += 1)
	{
		Text(Lines[Index], X + 12, Y + 7 + Index * 17, Index == 0 ? 151 : 147, Index == 0 ? 163 : 154, Index == 0 ? 255 : 173);
	}
}
