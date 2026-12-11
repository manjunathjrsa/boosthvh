#include "../core/V7_Utility_Keys.hpp"
#include "../core/V7_Profiles.hpp"
#include "Menu_Layout.hpp"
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

	// 0 switch, 1 number, 2 action, 3 tint, 4 named enum, 5 key, 6 profile name, 7 card title (starts a card; not an item).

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
    {0,L"Targeting",nullptr,7,0,0,0,nullptr},
    {0,L"Minimum wall damage",&Interface_Autowall_Minimum_Damage,1,0,200,1,nullptr},
    {0,L"Point scale",&Interface_Hitscan_Point_Scale,1,0,1,.05f,nullptr},
    {0,L"Spread sampling minimum",&Interface_V7_Spread_Minimum,1,0,1,.05f,nullptr},
    {0,L"Movement assist",nullptr,7,0,0,0,nullptr},
    {0,L"Grounded auto-stop",&Interface_V7_Auto_Stop,0,0,1,1,nullptr},
    {0,L"Auto-scope",&Interface_V7_Auto_Scope,0,0,1,1,nullptr},
    {0,L"Auto-peek key",&Interface_V7_Auto_Peek_Key,5,0,255,1,nullptr},
    {0,L"Damage override",nullptr,7,0,0,0,nullptr},
    {0,L"Damage override key",&Interface_V7_Damage_Key,5,0,255,1,nullptr},
    {0,L"Override damage",&Interface_V7_Override_Damage,1,0,200,1,nullptr},
    {0,L"Weapon overrides",nullptr,7,0,0,0,nullptr},
    {0,L"Weapon editor",&Interface_V7_Weapon_Edit,4,0,31,1,nullptr},
    {0,L"Enable weapon overrides",&V7_Weapons[0].Enabled,0,0,1,1,nullptr,0,1},
    {0,L"Weapon wall damage",&V7_Weapons[0].Damage,1,-1,200,1,nullptr,0,2},
    {0,L"Weapon point scale",&V7_Weapons[0].Scale,1,-1,1,.05f,nullptr,0,3},
    {0,L"Weapon coverage",&V7_Weapons[0].Coverage,1,-1,2,1,nullptr,0,4},
    {0,L"Weapon spread minimum",&V7_Weapons[0].Spread,1,-1,1,.05f,nullptr,0,5},
    {0,L"Weapon auto-stop",&V7_Weapons[0].Stop,1,-1,1,1,nullptr,0,6},
    {0,L"Weapon auto-scope",&V7_Weapons[0].Scope,1,-1,1,1,nullptr,0,7},
    {1,L"Resolver",nullptr,7,0,0,0,nullptr},
    {1,L"Adaptive resolver",&Interface_Bruteforce_Adaptive,0,0,1,1,nullptr},
    {1,L"Backtracking",&Interface_Backtrack,0,0,1,1,nullptr},
    {1,L"Safe point coverage",&Interface_Safe_Point,4,0,2,1,nullptr},
    {1,L"Resolver angle prior from logs",&Interface_Resolver_Angle_Prior,0,0,1,1,nullptr},
    {1,L"No-choke hint",&Interface_Resolver_No_Choke,0,0,1,1,nullptr},
    {1,L"On-shot hint",&Interface_Resolver_On_Shot,0,0,1,1,nullptr},
    {1,L"Learn from extrapolated shots",&Interface_Resolver_Extrapolated,4,0,2,1,nullptr},
    {1,L"Pitch",nullptr,7,0,0,0,nullptr},
    {1,L"Resolve pitch",&Interface_Resolve_Pitch,0,0,1,1,nullptr},
    {1,L"Keep learned pitch through round starts",&Interface_Pitch_Arm_Keep,0,0,1,1,nullptr},
    {1,L"Pitch evidence from close extrapolated passes",&Interface_Pitch_Close_Pass,0,0,1,1,nullptr},
    {1,L"Remember fake pitch per player",&Interface_Pitch_Memory,0,0,1,1,nullptr},
    {1,L"Pitch-arm decay & 88.99 memory",&Interface_Pitch_Arm_Decay,0,0,1,1,nullptr},
    {1,L"Pitch evidence through walls",&Interface_Pitch_Wall_Feedback,0,0,1,1,nullptr},
    {1,L"Targeting and prediction",nullptr,7,0,0,0,nullptr},
    {1,L"Forecast model",&Interface_Prediction_Model_Mode,1,0,2,1,nullptr},
    {1,L"Pose-aware prediction",&Interface_Prediction_Poses,0,0,1,1,nullptr},
    {1,L"Recent curve forecast",&Interface_Extrapolate_Recent_Curve,0,0,1,1,nullptr},
    {1,L"Learn head aim height per enemy",&Interface_Aim_Height_Adaptive,0,0,1,1,nullptr},
    {1,L"Search verified interior head points",&Interface_Head_Point_Search,0,0,1,1,nullptr},
    {1,L"Shoot enemies with a frozen sim time",&Interface_Sim_Stall,0,0,1,1,nullptr},
    {1,L"Hold shot until lag comp breaks (ticks)",&Interface_Shot_Break_Hold,1,0,8,1,nullptr},
    {1,L"Packet-phase confidence",&Interface_Extrapolate_Minimum_Confidence,1,0,1,.01f,nullptr},
    {1,L"Predicted head score",&Interface_Extrapolate_Minimum_Hit,1,0,1,.01f,nullptr},
    {1,L"Diagnostics",nullptr,7,0,0,0,nullptr},
    {1,L"View resolver statistics",nullptr,2,0,0,0,Get_Statistics},
    {1,L"Log current resolver evidence",nullptr,2,0,0,0,V7_Print_Resolver},
    {2,L"Classic AA",nullptr,7,0,0,0,nullptr},
    {2,L"Classic AA (old Segregation)",&Interface_Anti_Aim_Classic,0,0,1,1,nullptr},
    {2,L"Classic pitch mode",&Interface_Classic_Fake_Up,4,0,2,1,nullptr},
    {2,L"Classic side (0 fixed, 1 flip, 2 learn)",&Interface_Anti_Aim_Classic_Flip,1,0,2,1,nullptr},
    {2,L"Adaptive yaw & cover tuck",&Interface_Classic_Adaptive_Yaw,0,0,1,1,nullptr},
    {2,L"Send early before a peek",&Interface_Classic_Peek_Send,0,0,1,1,nullptr},
    {2,L"AA with no enemy sent (last seen, then view)",&Interface_Anti_Aim_Always,0,0,1,1,nullptr},
    {2,L"Classic defense learning",nullptr,7,0,0,0,nullptr},
    {2,L"Learn pitch per enemy (up/down)",&Interface_Classic_Pitch_Learner,0,0,1,1,nullptr},
    {2,L"Per-group pitch mix (179.91)",&Interface_Classic_Pitch_Mix,0,0,1,1,nullptr},
    {2,L"Angles",nullptr,7,0,0,0,nullptr},
    {2,L"Pitch",&Interface_Angle_X,1,-180,180,1,nullptr},
    {2,L"Choked yaw, even commands",&Interface_First_Choked_Angle_Y,1,-180,180,1,nullptr},
    {2,L"Choked yaw, odd commands",&Interface_Second_Choked_Angle_Y,1,-180,180,1,nullptr},
    {2,L"Sent yaw",&Interface_Angle_Y,1,-180,180,1,nullptr},
    {2,L"Yaw pattern",&Interface_Yaw_Pattern,4,0,10,1,nullptr},
    {2,L"Desync pattern",&Interface_Desync_Pattern,4,0,5,1,nullptr},
    {2,L"Learn desync side",&Interface_Anti_Aim_Side_Learn,0,0,1,1,nullptr},
    {2,L"Freestanding",&Interface_Freestanding,0,0,1,1,nullptr},
    {2,L"Pose break",&Interface_Pose_Break,4,0,3,1,nullptr},
    {2,L"Roll lean",&Interface_Anti_Aim_Roll,1,-45,45,5,nullptr},
    {2,L"Models",nullptr,7,0,0,0,nullptr},
    {2,L"Predictive defense",&Interface_Defense_Controller,0,0,1,1,nullptr},
    {2,L"AA anim model",&Interface_AA_Model_Mode,4,0,2,1,nullptr},
    {2,L"AA air model",&Interface_AA_Model_Air_Mode,4,0,2,1,nullptr},
    {2,L"AA prefix search",&Interface_AA_Model_Prefix_Mode,4,0,2,1,nullptr},
    {2,L"Opponent telemetry (Maxpro/Kaise)",&Interface_Opponent_Capture,0,0,1,1,nullptr},
    {2,L"Global ranges",nullptr,7,0,0,0,nullptr},
    {2,L"Global yaw range",&Interface_Yaw_Range,1,0,180,1,nullptr},
    {2,L"Global desync minimum",&Interface_Desync_Minimum,1,0,90,1,nullptr},
    {2,L"Global desync maximum",&Interface_Desync_Maximum,1,0,90,1,nullptr},
    {2,L"Per movement condition",nullptr,7,0,0,0,nullptr},
    {2,L"Movement condition",&Interface_Anti_Aim_Edit_Condition,4,0,3,1,nullptr},
    {2,L"Condition yaw range",&Interface_Condition_Yaw_Range[0],1,-1,180,1,nullptr,1},
    {2,L"Condition desync minimum",&Interface_Condition_Desync_Minimum[0],1,-1,90,1,nullptr,2},
    {2,L"Condition desync maximum",&Interface_Condition_Desync_Maximum[0],1,-1,90,1,nullptr,3},
    {2,L"Keys and fake duck",nullptr,7,0,0,0,nullptr},
    {2,L"Fake duck",&Interface_Fake_Duck,4,0,1,1,nullptr},
    {2,L"Fake duck key",&Interface_Fake_Duck_Key,5,0,254,1,nullptr},
    {2,L"Air crouch desync",&Interface_Air_Crouch_Desync,0,0,1,1,nullptr},
    {2,L"Manual left key",&Interface_V7_Left_Key,5,0,255,1,nullptr},
    {2,L"Manual right key",&Interface_V7_Right_Key,5,0,255,1,nullptr},
    {2,L"Manual back key",&Interface_V7_Back_Key,5,0,255,1,nullptr},
    {2,L"Invert group side key",&Interface_V7_Invert_Key,5,0,255,1,nullptr},
    {2,L"Fake clone",nullptr,7,0,0,0,nullptr},
    {2,L"Fake clone mode",&Interface_Fake_Clone,4,0,2,1,nullptr},
    {2,L"Clone decoy yaw",&Interface_Fake_Clone_Yaw,1,45,180,5,nullptr},
    {3,L"Timing",nullptr,7,0,0,0,nullptr},
    {3,L"Adaptive timing uncertainty",&Interface_V7_Network_Auto,0,0,1,1,nullptr},
    {3,L"Prediction wait ticks",&Interface_Extrapolate_Wait_Ticks,1,0,6,1,nullptr},
    {3,L"Hide shots (send with next AA command)",&Interface_Hide_Shot,0,0,1,1,nullptr},
    {3,L"Choke",nullptr,7,0,0,0,nullptr},
    {3,L"Minimum choked commands",&Interface_Minimum_Choked_Commands,1,0,21,1,nullptr},
    {3,L"Maximum choked commands",&Interface_Maximum_Choked_Commands,1,1,21,1,nullptr},
    {3,L"Full choke (0 off, 1 always, 2 slow only)",&Interface_Classic_Full_Choke,1,0,2,1,nullptr},
    {3,L"Short choke when slow (<64u)",&Interface_Classic_Mid_Choke,0,0,1,1,nullptr},
    {3,L"Max extra choke past 64 (per shooter)",&Interface_Anti_Aim_Classic_Jitter,1,0,6,1,nullptr},
    {3,L"Diagnostics",nullptr,7,0,0,0,nullptr},
    {3,L"Log network snapshot",nullptr,2,0,0,0,V7_Print_Network},
    {4,L"Command shifting",nullptr,7,0,0,0,nullptr},
    {4,L"Experimental shift mode",&Interface_V7_Shift_Mode,4,0,3,1,nullptr},
    {4,L"Maximum extra commands",&Interface_V7_Shift_Maximum,1,0,14,1,nullptr},
    {4,L"Log capability status",nullptr,2,0,0,0,V7_Print_Shift},
    {4,L"Lag",nullptr,7,0,0,0,nullptr},
    {4,L"Lag exploit",&Interface_Lag_Exploit,0,0,1,1,nullptr},
    {4,L"Lag exploit minimum",&Interface_Lag_Exploit_Minimum,1,1,14,1,nullptr},
    {4,L"Lag exploit desync",&Interface_Lag_Exploit_Desync,1,0,8,1,nullptr},
    {5,L"Player ESP",nullptr,7,0,0,0,nullptr},
    {5,L"ESP",&Interface_ESP,0,0,1,1,nullptr},
    {5,L"ESP box",&Interface_ESP_Box,4,0,2,1,nullptr},
    {5,L"ESP health bar",&Interface_ESP_Health,4,0,2,1,nullptr},
    {5,L"ESP name",&Interface_ESP_Name,0,0,1,1,nullptr},
    {5,L"ESP weapon",&Interface_ESP_Weapon,0,0,1,1,nullptr},
    {5,L"ESP health and distance line",&Interface_ESP_Info,0,0,1,1,nullptr},
    {5,L"ESP skeleton",&Interface_ESP_Skeleton,0,0,1,1,nullptr},
    {5,L"ESP head dot",&Interface_ESP_Head_Dot,0,0,1,1,nullptr},
    {5,L"ESP flags",&Interface_ESP_Flags,0,0,1,1,nullptr},
    {5,L"Off-screen arrows",&Interface_ESP_Offscreen,0,0,1,1,nullptr},
    {5,L"Snaplines",&Interface_ESP_Snaplines,0,0,1,1,nullptr},
    {5,L"World",nullptr,7,0,0,0,nullptr},
    {5,L"Player chams",&Interface_Player_Chams,0,0,1,1,Precache_Apply_All},
    {5,L"Local fake-head debug (V)",&Interface_Fake_Clone_Visual,4,0,2,1,nullptr},
    {5,L"Smooth player visuals",&Interface_Smooth_Visuals,0,0,1,1,nullptr},
    {5,L"Wall opacity",&Interface_Wall_Alpha,1,0,1,.05f,Precache_Apply_All},
    {5,L"World tint",&Interface_Wall_Tint,3,0,0,0,Precache_Apply_All},
    {5,L"Feedback",nullptr,7,0,0,0,nullptr},
    {5,L"Hit markers",&Interface_Hit_Marker,4,0,2,1,nullptr},
    {5,L"Hit sound",&Interface_Hit_Sound,0,0,1,1,nullptr},
    {5,L"Bullet tracers",&Interface_Bullet_Tracers,0,0,1,1,nullptr},
    {5,L"Event log (hits, misses, kills)",&Interface_Event_Log,0,0,1,1,nullptr},
    {5,L"Event log time (seconds)",&Interface_Event_Log_Time,1,1,20,1,nullptr},
    {5,L"HUD",nullptr,7,0,0,0,nullptr},
    {5,L"Watermark",&Interface_Hud,0,0,1,1,nullptr},
    {5,L"Local indicators",&Interface_Indicators,0,0,1,1,nullptr},
    {6,L"Profile",nullptr,7,0,0,0,nullptr},
    {6,L"Profile name",nullptr,6,0,0,0,nullptr},
    {6,L"Save profile",nullptr,2,0,0,0,V7_Save_Profile},
    {6,L"Load profile",nullptr,2,0,0,0,V7_Load_Profile},
    {7,L"General",nullptr,7,0,0,0,nullptr},
    {7,L"Commentator sounds",&Interface_Commentator,0,0,1,1,nullptr},
    {7,L"Write log file",&Interface_Statistics_Log,0,0,1,1,nullptr},
    {7,L"Bind behavior",&Interface_V7_Bind_Toggle,4,0,1,1,nullptr},
    {7,L"Movement",nullptr,7,0,0,0,nullptr},
    {7,L"Takeoff guard",&Interface_Takeoff_Guard,1,0,2,1,nullptr},
    {7,L"Adaptive circle strafe",&Interface_Circle_Strafe,0,0,1,1,nullptr},
    {7,L"Circle strafe key",&Interface_Circle_Strafe_Key,5,0,254,1,nullptr},
    {7,L"Circle turn variation",&Interface_Circle_Strafe_Variation,0,0,1,1,nullptr},
    {7,L"Circle side flip per packet",&Interface_Circle_Strafe_Group_Flip,0,0,1,1,nullptr},
    {7,L"Statistics",nullptr,7,0,0,0,nullptr},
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

// Window and page geometry of the current frame (Menu_Layout.hpp). Menu_Scroll is in pixels, one value per page.
Menu_Layout::Window Menu_Geometry;
Menu_Layout::Page Menu_Page_Layout;
int Menu_Scroll[8]{};
int Menu_Dropdown = -1, Menu_Drop_Scroll = 0;
int Menu_Drop_X = 0, Menu_Drop_Y = 0, Menu_Drop_W = 0, Menu_Drop_Count = 0;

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
    Menu_Update_Bindings();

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

	unsigned char Page_Kinds[Item_Count];

	__int32 Page_Item_Count = 0;

	// Mouse: the cursor in render coordinates (the window's client area can be a different size than the render
	// resolution), the left button, and its press this frame

	using Get_Screen_Size_Early_Type = __int32(__cdecl*)(__int32* Width, __int32* Height);

	__int32 Mouse_Screen_Width;

	__int32 Mouse_Screen_Height;

	Get_Screen_Size_Early_Type(605442480)(&Mouse_Screen_Width, &Mouse_Screen_Height);

	// The window and the page layout come from Menu_Layout.hpp, the same geometry the drawing uses
	Menu_Geometry = Menu_Layout::Make_Window(Mouse_Screen_Width, Mouse_Screen_Height);
	const Menu_Layout::Window& Geo = Menu_Geometry;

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
	auto Mouse_In = [&](const Menu_Layout::Rect& Area) -> __int8
	{
		return Mouse_Inside(Area.X0, Area.Y0, Area.X1, Area.Y1);
	};

    if (Menu_Dropdown >= 0 && Mouse_Pressed)
    {
        if (Mouse_Inside(Menu_Drop_X, Menu_Drop_Y, Menu_Drop_X + Menu_Drop_W, Menu_Drop_Y + Menu_Drop_Count * Menu_Layout::Dropdown::Entry_Height))
        {
            auto& item = Menu_Items[Menu_Dropdown];
            Menu_Set(&item, item.Minimum + Menu_Drop_Scroll + (Cursor.y - Menu_Drop_Y) / Menu_Layout::Dropdown::Entry_Height);
        }
        Menu_Dropdown = -1; Mouse_Pressed = 0;
    }

	// The close mark in the top right corner

	if (Mouse_Pressed == 1 && Mouse_In(Geo.Close) == 1)
	{
		Menu_Set_Open(0);

		return;
	}

	// Save the current profile (the button next to the profile name in the header)

	if (Mouse_Pressed == 1 && Mouse_In(Geo.Save) == 1)
	{
		V7_Save_Profile();

		Mouse_Pressed = 0;
	}

	// The profile name in the header opens the Profiles page

	if (Mouse_Pressed == 1 && Geo.Show_Chip && Mouse_In(Geo.Chip) == 1)
	{
		Page = 6;

		Mouse_Pressed = 0;
	}

	// A page in the side bar

	if (Mouse_Pressed == 1)
	{
		for (__int32 Index = 0; Index != Page_Count; Index += 1)
		{
			if (Mouse_In(Menu_Layout::Nav_Rect(Geo, Index)) == 1)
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

			Page_Kinds[Page_Item_Count] = static_cast<unsigned char>(Menu_Items[Index].Kind);

			Page_Item_Count += 1;
		}
	}
    static int Previous_Page = -1;
    if (Page != Previous_Page)
    { Menu_Dropdown = -1; Menu_Active_Slider = -1; V7_Profile_Editing = false; V7_Bind_Capture = nullptr; Previous_Page = Page; }

	Menu_Layout::Build_Page(Menu_Page_Layout, Page_Kinds, Page_Item_Count, Geo.Content.Width(), Geo.Columns);
	const Menu_Layout::Page& Layout = Menu_Page_Layout;
	const int View_Height = Geo.Content.Height();

	// The cell's rectangle on screen (the page can be scrolled), and whether all of it is inside the viewport
	auto Cell_Screen = [&](const Menu_Layout::Cell& Cell) -> Menu_Layout::Rect
	{
		return { Geo.Content.X0 + Cell.Area.X0, Geo.Content.Y0 + Cell.Area.Y0 - Menu_Scroll[Page],
			Geo.Content.X0 + Cell.Area.X1, Geo.Content.Y0 + Cell.Area.Y1 - Menu_Scroll[Page] };
	};
	auto Cell_Visible = [&](const Menu_Layout::Rect& Area) -> bool
	{
		return Area.Y0 >= Geo.Content.Y0 && Area.Y1 <= Geo.Content.Y1;
	};

	// Titles are not items: the selection skips them
	auto Selectable = [&](int Index) -> bool { return Menu_Items[Page_Items[Index]].Kind != Menu_Layout::Kind_Header; };
	Rows[Page] = std::clamp(Rows[Page], 0, max(0, Page_Item_Count - 1));
	for (int Guard = 0; Guard < Page_Item_Count && !Selectable(Rows[Page]); ++Guard) Rows[Page] = (Rows[Page] + 1) % Page_Item_Count;

    const bool Up = Pressed(1, 1), Down = Pressed(2, 1);

	if (Up || Down)
	{
		for (int Guard = 0; Guard < Page_Item_Count; ++Guard)
		{
			Rows[Page] = (Rows[Page] + (Up ? Page_Item_Count - 1 : 1)) % Page_Item_Count;

			if (Selectable(Rows[Page]))
			{
				break;
			}
		}

		// Bring the selected row (with its card title when it is the card's first row) into view
		if (const Menu_Layout::Cell* Cell = Layout.Find(Rows[Page]))
		{
			int Top = Cell->Area.Y0;

			const Menu_Layout::Card& Card = Layout.Cards[Cell->Card];

			if (&Layout.Cells[Card.First_Cell + 1] == Cell || &Layout.Cells[Card.First_Cell] == Cell)
			{
				Top = Card.Area.Y0;
			}

			if (Top < Menu_Scroll[Page]) Menu_Scroll[Page] = Top;
			if (Cell->Area.Y1 > Menu_Scroll[Page] + View_Height) Menu_Scroll[Page] = Cell->Area.Y1 - View_Height;
		}
	}
    if (V7_Mouse_Wheel)
    {
        if (Menu_Dropdown >= 0)
        {
            auto& item = Menu_Items[Menu_Dropdown];
            Menu_Drop_Scroll = std::clamp(Menu_Drop_Scroll - V7_Mouse_Wheel,
                0, max(0, static_cast<int>(item.Maximum - item.Minimum + 1) - Menu_Drop_Count));
        }
        else Menu_Scroll[Page] -= V7_Mouse_Wheel * 48;
        V7_Mouse_Wheel = 0; Menu_Active_Slider = -1;
    }
    Menu_Scroll[Page] = std::clamp(Menu_Scroll[Page], 0, max(0, Layout.Height - View_Height));

	// Mouse on the rows (same geometry as the drawing): hovering selects, a click flips a switch, runs an action or takes
	// the next tint; on a number, the track is dragged and the two ends of the value box step down / up

	{
		if (Menu_Active_Slider != -1)
		{
			Menu_Item_Structure* Item = &Menu_Items[Menu_Active_Slider];

			const Menu_Layout::Cell* Found = nullptr;

			for (int Index = 0; Index < Layout.Cell_Count; ++Index)
			{
				if (Page_Items[Layout.Cells[Index].Item] == Menu_Active_Slider)
				{
					Found = &Layout.Cells[Index];
				}
			}

			if (Found == nullptr)
			{
				Menu_Active_Slider = -1;
			}
			else
			{
				const Menu_Layout::Rect Track = Menu_Layout::Slider_Track(Cell_Screen(*Found));

				float Fraction = std::clamp((Cursor.x - Track.X0) / (float)(Track.X1 - Track.X0), 0.f, 1.f);

				float Value = Menu_Snap(Item, Item->Minimum + Fraction * (Item->Maximum - Item->Minimum));

				// Only on a change: some handlers are expensive (the wall settings touch every material)

				if (Value != Item->Interface->Floating_Point)
				{
					Menu_Set(Item, Value);
				}
			}
		}
		else
		{
			for (int Index = 0; Index < Layout.Cell_Count; ++Index)
			{
				const Menu_Layout::Cell& Cell = Layout.Cells[Index];

				if (Cell.Kind == Menu_Layout::Kind_Header)
				{
					continue;
				}

				const Menu_Layout::Rect Row = Cell_Screen(Cell);

				if (Cell_Visible(Row) && Mouse_In(Row) == 1 && Mouse_In(Geo.Content) == 1)
				{
					if (Mouse_Moved == 1 || Mouse_Pressed == 1)
					{
						Rows[Page] = Cell.Item;
					}

					if (Mouse_Pressed == 1)
					{
						Menu_Item_Structure* Item = &Menu_Items[Page_Items[Cell.Item]];
                        V7_Profile_Editing = false;

						if (Item->Kind == 2)
						{
							Item->Handler();
						}
						else if (Item->Kind == 4)
                        {
                            Menu_Dropdown = Menu_Dropdown == Page_Items[Cell.Item] ? -1 : Page_Items[Cell.Item];
                            Menu_Drop_Scroll = 0;
                        }
                        else if (Item->Kind == 5)
                        { V7_Bind_Capture = Item->Interface; V7_Profile_Editing = false; }
                        else if (Item->Kind == 6)
                        { V7_Profile_Editing = true; V7_Bind_Capture = nullptr; }
                        else if (Item->Kind == 1)
                        {
							const Menu_Layout::Rect Box = Menu_Layout::Slider_Value(Row);

							if (Mouse_In(Box) == 1)
							{
								if (Cursor.x < Box.X0 + Menu_Layout::Value_Step)
								{
									Menu_Change(Item, -1);
								}
								else if (Cursor.x >= Box.X1 - Menu_Layout::Value_Step)
								{
									Menu_Change(Item, 1);
								}
							}
							else if (Cursor.y >= Row.Y0 + Menu_Layout::Slider_Grab_Y)
							{
								Menu_Active_Slider = Page_Items[Cell.Item];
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

	if (Selected->Kind == Menu_Layout::Kind_Header)
	{
		// Nothing to change on a title (a page that starts with one and has no row to select)
	}
	else if (Selected->Kind == 2)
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

	Menu_Render(Page, Page_Items, Page_Item_Count, Rows[Page], Cursor);
}

void Menu_Draw_Active_Binds(const Midnight::Canvas& Ui, int Left, int Top, int Right, int Screen_Height,
	const Global_Variables_Structure& Globals)
{
	if (!V7_Utility_Input_Allowed()) return;

	const bool Toggle = Interface_V7_Bind_Toggle.Integer != 0;
	auto Matches = [Toggle](const V7_Bind& Bind, const Interface_Structure& Setting) {
		return Bind.Key == Setting.Integer && Bind.Toggle == Toggle;
	};
	bool Third_Person = false;
	V7_Utility_Camera_State(Third_Person);
	const bool Duck_Active = Interface_Fake_Duck.Integer != 0 && Fake_Duck_Last >= 0.f
		&& Globals.Real_Time >= Fake_Duck_Last && Globals.Real_Time - Fake_Duck_Last <= 0.1f && Fake_Duck_Key_Down();

	struct Bind_Row { const wchar_t* Name; int Key; bool Active; };
	const Bind_Row Rows[] = {
		{V7_Peek.Returning ? L"Auto-peek return" : L"Auto-peek", Interface_V7_Auto_Peek_Key.Integer,
			V7_Peek.Anchored && V7_Peek_Bind.Key == Interface_V7_Auto_Peek_Key.Integer},
		{L"Damage override", Interface_V7_Damage_Key.Integer, V7_Damage_Active && Matches(V7_Damage_Bind, Interface_V7_Damage_Key)},
		{L"Manual left", Interface_V7_Left_Key.Integer, V7_Manual_Direction == 1 && Matches(V7_Left_Bind, Interface_V7_Left_Key)},
		{L"Manual right", Interface_V7_Right_Key.Integer, V7_Manual_Direction == 2 && Matches(V7_Right_Bind, Interface_V7_Right_Key)},
		{L"Manual back", Interface_V7_Back_Key.Integer, V7_Manual_Direction == 3 && Matches(V7_Back_Bind, Interface_V7_Back_Key)},
		{L"Invert side", Interface_V7_Invert_Key.Integer, V7_Invert && Matches(V7_Invert_Bind, Interface_V7_Invert_Key)},
		{L"Circle strafe", Interface_Circle_Strafe_Key.Integer, Circle_Strafe_Was_Down && Interface_Circle_Strafe.Integer != 0},
		{L"Bhop strafe", -1, Bhop_Strafe.Active},
		{L"Fake duck", Interface_Fake_Duck_Key.Integer, Duck_Active},
		{L"Third person", 'V', Third_Person},
		{L"Cmdrate request", 'P', V7_Utility.Rate_Pending}
	};

	constexpr int Row_Height = 21;
	constexpr int Header_Height = 28;
	const int Available = Screen_Height - Top - Header_Height - 12;
	if (Available < Row_Height || Right - Left < 130) return;

	const auto Displayed = [](const Bind_Row& Row) {
		return Row.Active && (Row.Key == -1 || (Row.Key > 0 && Row.Key <= 255));
	};
	int Count = 0;
	for (const auto& Row : Rows) Count += Displayed(Row);
	Count = (std::min)(Count, Available / Row_Height);
	if (Count == 0) return;

	const int Bottom = Top + Header_Height + Count * Row_Height + 5;
	Ui.Round(Left, Top, Right, Bottom, 6, Midnight::Border);
	Ui.Round(Left + 1, Top + 1, Right - 1, Bottom - 1, 5, Midnight::Surface);
	Ui.Label(L"Active binds", Left + 11, Top + 6, Midnight::Text);
	Ui.Rect(Left + 10, Top + 24, Right - 10, Top + 25, Midnight::Border);

	int Y = Top + Header_Height;
	for (const auto& Row : Rows)
	{
		if (!Displayed(Row)) continue;
		wchar_t Key[64];
		if (Row.Key == -1) wcscpy_s(Key, L"Jump");
		else Menu_Key_Name(Row.Key, Key);
		const int Key_Width = (std::min)({Ui.Width(Key, 1), 82, Right - Left - 95});
		const int Key_Right = Right - 10;
		const int Key_Left = Key_Right - Key_Width - 14;
		Ui.Rect(Left + 11, Y + 8, Left + 14, Y + 11, Midnight::Accent);
		Ui.Label(Row.Name, Left + 21, Y + 2, Midnight::Text, 0, Key_Left - Left - 27);
		Ui.Round(Key_Left, Y, Key_Right, Y + 18, 4, Midnight::Card);
		Ui.Label(Key, Key_Left + 7, Y + 2, Midnight::Accent, 1, Key_Width);
		Y += Row_Height;
		if (--Count == 0) break;
	}
}

// Drawn from Paint_Traverse, with the crosshair as the fallback.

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

	const Midnight::Canvas Ui;
	if (!Ui.Surface) return;

	using Get_Screen_Size_Type = __int32(__cdecl*)(__int32* Width, __int32* Height);

	__int32 Screen_Width = 0;
	__int32 Screen_Height = 0;

	Get_Screen_Size_Type(605442480)(&Screen_Width, &Screen_Height);
	if (Screen_Width < 96 || Screen_Height < 46) return;

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;
	if (!Global_Variables) return;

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
        const float Tick_Rate = Global_Variables->Interval_Per_Tick > 0.f ? 1.f / Global_Variables->Interval_Per_Tick : 0.f;
        swprintf_s(Line, L"COMPITATOR WARE V7.6.1  |  %.0f fps  |  %.0f ms  |  %.0f tick", Frame_Time > 0.f ? 1.f / Frame_Time : 0.f, Latency * 1000.f, Tick_Rate);
        Wide = Ui.Width(Line);
        Next_Watermark = Global_Variables->Real_Time + .05f;
    }

	const int Right = Screen_Width - 12;
	const int Left = (std::max)(12, Right - (std::max)(Wide + 30, 220));
	Ui.Round(Left, 12, Right, 40, 6, Midnight::Border);
	Ui.Round(Left + 1, 13, Right - 1, 39, 5, Midnight::Surface);
	Ui.Rect(Left + 7, 20, Left + 9, 32, Midnight::Accent);
	Ui.Label(Line, Left + 15, 17, Midnight::Text, 0, Right - Left - 24);

	if (Network_Channel && !*reinterpret_cast<const unsigned char*>(reinterpret_cast<unsigned int>(Local_Player) + 135))
		Menu_Draw_Active_Binds(Ui, Left, 46, Right, Screen_Height, *Global_Variables);
}
