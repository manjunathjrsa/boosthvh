// Worldwide ESP (live + dormant + sound + offscreen arrows), enemy weapon names, and incoming grenade indicators.
// World to screen: IVEngineClient::WorldToScreenMatrix, vtable index 38 of engine client (0x203663B4).
// Surface (vgui ISurface, v34): +0x2C DrawSetColor, +0x30 DrawFilledRect, +0x38 DrawOutlinedRect, +0x3C DrawLine,
// text +0x44..+0x58, +0x120 GetTextSize.

#include "Visuals_Math.hpp"
#include "Menu_Theme.hpp"

bool V7_Utility_Camera_State(bool& third);

struct Visuals_Sound_Info_Structure
{
	__int32 Guid;
	const char* Name;
	__int32 Sound_Source;
	__int32 Channel;
	__int32 Speaker_Entity;
	float Volume;
	float Last_Spatialized_Volume;
	float Radius;
	__int32 Pitch;
	const float* Origin;
	const float* Direction;
	unsigned __int8 Flags[8];
};
static_assert(sizeof(Visuals_Sound_Info_Structure) == 52);

struct Visuals_Sound_Vector_Structure
{
	Visuals_Sound_Info_Structure* Memory;
	__int32 Allocation_Count;
	__int32 Grow_Size;
	__int32 Size;
	Visuals_Sound_Info_Structure* Elements;
};

struct Visuals_Player_Cache_Structure
{
	unsigned __int32 Epoch;
	float Origin[3];
	float Last_Update_Time;
	float Last_Sound_Time;
	float Last_Trace_Time;
	__int8 Ducking;
	__int8 Visible;
	__int8 Has_Position;
	Visuals_Weapon_Display Weapon;
};

struct Visuals_Sound_Stamp_Structure
{
	float Origin[3];
	float Time;
};

inline bool Visuals_Get_Active_Sounds(Visuals_Sound_Stamp_Structure* Sound_Stamps, float Real_Time)
{
	void* Engine_Sound = (void*)0x2036E89C;
	// Verify expected IEngineSoundClient vtable in engine.dll (verified for this v34 build).
	if (*(void**)Engine_Sound != (void*)0x2031696C)
	{
		return false;
	}

	static Visuals_Sound_Info_Structure Buffer[512];
	Visuals_Sound_Vector_Structure List{ Buffer, 512, 0, 0, Buffer };

	using Get_Active_Sounds_Type = void(__thiscall**)(void* Sound, Visuals_Sound_Vector_Structure* Output);
	(*Get_Active_Sounds_Type(*(unsigned __int32*)Engine_Sound + 17 * 4))(Engine_Sound, &List);

	const __int32 Count = List.Size > 512 ? 512 : List.Size;
	for (__int32 Index = 0; Index < Count; ++Index)
	{
		const __int32 Source = Buffer[Index].Sound_Source;
		if (Source <= 0 || Source >= 65)
		{
			continue;
		}
		if (!Visuals_Origin_Valid(Buffer[Index].Origin))
		{
			continue;
		}
		Sound_Stamps[Source].Origin[0] = Buffer[Index].Origin[0];
		Sound_Stamps[Source].Origin[1] = Buffer[Index].Origin[1];
		Sound_Stamps[Source].Origin[2] = Buffer[Index].Origin[2];
		Sound_Stamps[Source].Time = Real_Time;
	}
	return true;
}

inline Visuals_Weapon_Display Visuals_Weapon_Label(void* Weapon)
{
	if (!Weapon)
	{
		return {};
	}

	using Get_Data_Type = void*(__thiscall*)(void*);
	const std::uintptr_t Data = reinterpret_cast<std::uintptr_t>(Get_Data_Type(604037872)(Weapon));
	if (!Data)
	{
		return {};
	}

	struct Weapon_Cache_Entry
	{
		std::uintptr_t Data;
		Visuals_Weapon_Display Label;
	};
	static Weapon_Cache_Entry Cache[40]{};
	static __int32 Cache_Count = 0;

	for (__int32 Index = 0; Index < Cache_Count; ++Index)
	{
		if (Cache[Index].Data == Data)
		{
			return Cache[Index].Label;
		}
	}

	const unsigned __int32 Networkable = reinterpret_cast<unsigned __int32>(Weapon) + 8;
	if (!V7_Readable(reinterpret_cast<void*>(Networkable), 4))
	{
		return {};
	}
	const unsigned __int32* Table = *reinterpret_cast<unsigned __int32**>(Networkable);
	if (!V7_Readable(Table, 12) || Table[2] < 0x24001000 || Table[2] >= 0x242F2000)
	{
		return {};
	}
	using Get_Class_Type = void*(__thiscall*)(void*);
	void* Client_Class = Get_Class_Type(Table[2])(reinterpret_cast<void*>(Networkable));
	if (!V7_Readable(Client_Class, 12))
	{
		return {};
	}
	const char* Name = *reinterpret_cast<const char**>(reinterpret_cast<unsigned __int32>(Client_Class) + 8);
	if (!V7_Readable(Name, 48))
	{
		return {};
	}

	Visuals_Weapon_Display Display;
	Display.Kind = Visuals_Format_Weapon_Name(Name, Display.Name, _countof(Display.Name));

	if (Display.Name[0] != 0 && Cache_Count < _countof(Cache))
	{
		Cache[Cache_Count++] = { Data, Display };
	}
	return Display;
}

void Visuals_Draw_Weapon_Badge(const Midnight::Canvas& Ui, const Visuals_Weapon_Display& Weapon,
	int Center, int Y, int Screen_Width, int Alpha)
{
	using Kind = Visuals_Weapon_Kind;
	struct Category { const wchar_t* Label; Midnight::Color Color; };
	static constexpr Category Categories[] = {
		{ L"", Midnight::Muted }, { L"Rifle", {115, 201, 255} }, { L"Sniper", {200, 172, 255} },
		{ L"Pistol", {236, 199, 141} }, { L"SMG", {145, 222, 193} }, { L"Shotgun", {255, 158, 139} },
		{ L"Heavy", {255, 179, 137} }, { L"Utility", {171, 198, 224} }
	};
	const auto& Category = Categories[static_cast<int>(Weapon.Kind)];
	const int Name_Width = Ui.Width(Weapon.Name, 0);
	const int Category_Width = Weapon.Kind == Kind::Unknown ? 0 : Ui.Width(Category.Label, 1) + 9;
	const int Width = Name_Width + Category_Width + 18;
	if (Width > Screen_Width - 8) return;

	const int X = std::clamp(Center - Width / 2, 4, Screen_Width - Width - 4);
	const auto Accent = Midnight::Color{Category.Color.R, Category.Color.G, Category.Color.B, Alpha};
	Ui.Round(X, Y, X + Width, Y + 20, 5, {13, 17, 26, Alpha * 230 / 255});
	Ui.Rect(X + 4, Y + 5, X + 6, Y + 15, Accent);
	Ui.Label(Weapon.Name, X + 10, Y + 2, {244, 247, 255, Alpha});
	if (Category_Width > 0) Ui.Label(Category.Label, X + 19 + Name_Width, Y + 3, Accent, 1);
}

void Visuals_Draw_Player_Corners(const Midnight::Canvas& Ui, int Left, int Top, int Right, int Bottom,
	Midnight::Color Accent)
{
	const int Horizontal = std::clamp((Right - Left) / 3, 1, 14);
	const int Vertical = std::clamp((Bottom - Top) / 4, 2, 18);
	Midnight::Canvas::Int_Rect Corners[] = {
		{Left, Top, Left + Horizontal, Top + 1}, {Right - Horizontal, Top, Right, Top + 1},
		{Left, Bottom - 1, Left + Horizontal, Bottom}, {Right - Horizontal, Bottom - 1, Right, Bottom},
		{Left, Top + 1, Left + 1, Top + Vertical}, {Right - 1, Top + 1, Right, Top + Vertical},
		{Left, Bottom - Vertical, Left + 1, Bottom - 1}, {Right - 1, Bottom - Vertical, Right, Bottom - 1}
	};
	Midnight::Canvas::Int_Rect Shadows[_countof(Corners)];
	for (int Index = 0; Index < _countof(Corners); ++Index)
	{
		const auto& Corner = Corners[Index];
		Shadows[Index] = {Corner.X0 - 1, Corner.Y0 - 1, Corner.X1 + 1, Corner.Y1 + 1};
	}
	Ui.Set_Fill_Color({9, 12, 18, Accent.A * 180 / 255});
	Ui.Draw_Fills(Shadows, _countof(Shadows));
	Ui.Set_Fill_Color(Accent);
	Ui.Draw_Fills(Corners, _countof(Corners));
}

// Full outlined box (ESP_Box 2): one accent pixel with a dark halo either side, in one batched fill.
void Visuals_Draw_Player_Box(const Midnight::Canvas& Ui, int Left, int Top, int Right, int Bottom, Midnight::Color Accent)
{
	if (Right - Left < 4 || Bottom - Top < 4) return;
	Midnight::Canvas::Int_Rect Shadows[] = {
		{Left - 1, Top - 1, Right + 1, Top + 2}, {Left - 1, Bottom - 2, Right + 1, Bottom + 1},
		{Left - 1, Top + 2, Left + 2, Bottom - 2}, {Right - 2, Top + 2, Right + 1, Bottom - 2}
	};
	Midnight::Canvas::Int_Rect Lines[] = {
		{Left, Top, Right, Top + 1}, {Left, Bottom - 1, Right, Bottom},
		{Left, Top + 1, Left + 1, Bottom - 1}, {Right - 1, Top + 1, Right, Bottom - 1}
	};
	Ui.Set_Fill_Color({9, 12, 18, Accent.A * 180 / 255});
	Ui.Draw_Fills(Shadows, _countof(Shadows));
	Ui.Set_Fill_Color(Accent);
	Ui.Draw_Fills(Lines, _countof(Lines));
}

// UTF-8 player name to wide text, cut to what fits (a name longer than the buffer would otherwise fail whole).
void Visuals_Log_Name(__int32 Player, wchar_t (&Out)[40])
{
	Out[0] = 0;
	if (Player <= 0 || Player >= 65) return;
	char Name[132]{};
	Statistics_Get_Name(Player, Name);
	Name[131] = 0;
	int Bytes = static_cast<int>(strlen(Name));
	while (Bytes > 0)
	{
		const int Written = MultiByteToWideChar(CP_UTF8, 0, Name, Bytes, Out, 39);
		if (Written > 0) { Out[Written] = 0; return; }
		--Bytes;
	}
	Out[0] = 0;
}

// Feeders for the on-screen event log (declared in Extended_Interface.hpp). Each one is a no-op with Event_Log 0, and
// none of them touches the game: they only copy what the event handlers already read.
static float Visuals_Log_Now()
{
	Global_Variables_Structure* Globals = *(Global_Variables_Structure**)607726732;
	return Globals ? Globals->Real_Time : 0.f;
}

void Visuals_Log_Hit(__int8 Taken, __int32 Player, __int32 Damage, __int32 Hitgroup, __int32 Health)
{
	if (Interface_Event_Log.Integer == 0) return;
	wchar_t Name[40];
	Visuals_Log_Name(Player, Name);
	Visuals_Log.Hit(Taken != 0, Player, Name, Damage, Hitgroup, Health, Visuals_Log_Now());
}

void Visuals_Log_Kill(__int32 Player)
{
	if (Interface_Event_Log.Integer == 0) return;
	wchar_t Name[40];
	Visuals_Log_Name(Player, Name);
	Visuals_Log.Kill_By_Me(Player, Name, Visuals_Log_Now());
}

void Visuals_Log_Death(__int32 Player, __int8 Headshot)
{
	if (Interface_Event_Log.Integer == 0) return;
	wchar_t Name[40];
	Visuals_Log_Name(Player, Name);
	Visuals_Log.Death(Player, Name, Headshot != 0, Visuals_Log_Now());
}

// Only misses are logged from the shot result: a hit is already on screen from its own player_hurt event, and an
// UNKNOWN result (no feedback, or I died first) says nothing the player could act on.
void Visuals_Log_Shot_Result(__int32 Target, const char* Result)
{
	if (Interface_Event_Log.Integer == 0) return;
	char Reason[32];
	if (!Visuals_Parse_Miss(Result, Reason)) return;
	wchar_t Name[40];
	Visuals_Log_Name(Target, Name);
	Visuals_Log.Miss(Target, Name, Reason, Visuals_Log_Now());
}

inline __int32 Visuals_Highest_Entity(__int32 Fallback_Minimum)
{
	static void* Entity_List = nullptr;
	static __int8 Looked_Up = 0;
	if (Looked_Up == 0)
	{
		Looked_Up = 1;
		HMODULE Client = GetModuleHandleW(L"client.dll");
		if (Client != nullptr)
		{
			using Create_Interface_Type = void*(__cdecl*)(const char* Name, __int32* Return_Code);
			Create_Interface_Type Create_Interface = (Create_Interface_Type)GetProcAddress(Client, "CreateInterface");
			if (Create_Interface != nullptr)
			{
				Entity_List = Create_Interface("VClientEntityList003", nullptr);
			}
		}
	}

	__int32 Highest = 1024;
	if (Entity_List != nullptr)
	{
		using Get_Highest_Type = __int32(__thiscall*)(void* List);
		void** Table = *(void***)Entity_List;
		Highest = Get_Highest_Type(Table[6])(Entity_List);
	}
	if (Highest < Fallback_Minimum) Highest = Fallback_Minimum;
	if (Highest > 2048) Highest = 2048;
	return Highest;
}

// Cached lookups and player state epoch: incremented on disconnect/map change so stale
// positions and model indices never carry over across maps or server sessions.
unsigned __int32 Visuals_Global_Epoch = 1;

struct Visuals_Bullet_Tracer_Structure
{
	float Start[3];
	float End[3];
	float Time;
	__int8 Is_Local;
	__int8 Valid;
};

constexpr __int32 Visuals_Bullet_Tracer_Capacity = 24;
Visuals_Bullet_Tracer_Structure Visuals_Bullet_Tracers[Visuals_Bullet_Tracer_Capacity]{};
__int32 Visuals_Bullet_Tracer_Next = 0;

void Visuals_Add_Bullet_Tracer(const float* Start, const float* End, __int8 Is_Local)
{
	if (!Visuals_Origin_Valid(Start) || !Visuals_Origin_Valid(End))
	{
		return;
	}
	Global_Variables_Structure* Globals = *(Global_Variables_Structure**)607726732;
	if (Globals == nullptr)
	{
		return;
	}
	Visuals_Bullet_Tracer_Structure& Slot = Visuals_Bullet_Tracers[Visuals_Bullet_Tracer_Next % Visuals_Bullet_Tracer_Capacity];
	++Visuals_Bullet_Tracer_Next;
	for (int Axis = 0; Axis < 3; ++Axis)
	{
		Slot.Start[Axis] = Start[Axis];
		Slot.End[Axis] = End[Axis];
	}
	Slot.Time = Globals->Real_Time;
	Slot.Is_Local = Is_Local;
	Slot.Valid = 1;
}

void Visuals_Reset_All()
{
	++Visuals_Global_Epoch;
	__builtin_memset(Visuals_Bullet_Tracers, 0, sizeof(Visuals_Bullet_Tracers));
	Visuals_Bullet_Tracer_Next = 0;
	Visuals_Log.Reset();
}

inline __int32 Visuals_Grenade_Kind(__int32 Model_Index)
{
	if (Model_Index <= 0)
	{
		return 0;
	}

	struct Model_Cache_Entry
	{
		__int32 Index;
		__int32 Kind;
	};
	static Model_Cache_Entry Cache[16]{};
	static __int32 Cache_Count = 0;
	static unsigned __int32 Cache_Epoch = 0;
	if (Cache_Epoch != Visuals_Global_Epoch)
	{
		Cache_Count = 0;
		Cache_Epoch = Visuals_Global_Epoch;
	}

	for (__int32 I = 0; I < Cache_Count; ++I)
	{
		if (Cache[I].Index == Model_Index)
		{
			return Cache[I].Kind;
		}
	}

	static void* Model_Info = nullptr;
	static __int8 Looked_Up = 0;
	if (Looked_Up == 0)
	{
		Looked_Up = 1;
		HMODULE Engine_Module = GetModuleHandleW(L"engine.dll");
		if (Engine_Module != nullptr)
		{
			using Create_Interface_Type = void*(__cdecl*)(const char* Name, __int32* Return_Code);
			Create_Interface_Type Create_Interface = (Create_Interface_Type)GetProcAddress(Engine_Module, "CreateInterface");
			if (Create_Interface != nullptr)
			{
				Model_Info = Create_Interface("VModelInfoClient003", nullptr);
			}
		}
	}

	__int32 Kind = 0;
	if (Model_Info != nullptr)
	{
		void** Table = *(void***)Model_Info;
		using Get_Model_Type = const void*(__thiscall*)(void* Info, __int32 Index);
		using Get_Model_Name_Type = const char*(__thiscall*)(void* Info, const void* Model);
		const void* Model = Get_Model_Type(Table[1])(Model_Info, Model_Index);
		if (Model != nullptr)
		{
			const char* Model_Name = Get_Model_Name_Type(Table[3])(Model_Info, Model);
			Kind = Visuals_Grenade_Kind_From_Model(Model_Name);
		}
	}

	if (Cache_Count < 16)
	{
		Cache[Cache_Count].Index = Model_Index;
		Cache[Cache_Count].Kind = Kind;
		++Cache_Count;
	}
	return Kind;
}

void Visuals_Draw_ESP_All();

void Visuals_Draw_ESP()
{
	if (Interface_ESP.Integer == 0)
	{
		return;
	}

	double Perf_Start = Statistics_Perf_Now();

	Visuals_Draw_ESP_All();

	Statistics_Perf_Add(Statistics_Perf_Visuals, Perf_Start);
}

void Visuals_Draw_ESP_All()
{
	void* Local_Player = *(void**)607867332;

	if (Local_Player == nullptr)
	{
		return;
	}

	void* Engine = (void*)540435380;

	using World_To_Screen_Matrix_Type = float*(__thiscall**)(void* Engine);

	float* Matrix = (*World_To_Screen_Matrix_Type(*(unsigned __int32*)Engine + 38 * 4))(Engine);

	if (Matrix == nullptr)
	{
		return;
	}

	using Get_Screen_Size_Type = __int32(__cdecl*)(__int32* Width, __int32* Height);

	__int32 Width = 0;

	__int32 Height = 0;

	Get_Screen_Size_Type(605442480)(&Width, &Height);

	if (Width <= 0 || Height <= 0)
	{
		return;
	}

	const Midnight::Canvas Ui;
	void* Surface = Ui.Surface;
	if (!Surface) return;

	auto Method = [&](unsigned __int32 Offset) -> unsigned __int32
	{
		return *(unsigned __int32*)Surface + Offset;
	};

	using Set_Color_Type = void(__thiscall**)(void* Surface, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha);

	using Rectangle_Type = void(__thiscall**)(void* Surface, __int32 X0, __int32 Y0, __int32 X1, __int32 Y1);

	using Draw_Line_Type = void(__thiscall**)(void* Surface, __int32 X0, __int32 Y0, __int32 X1, __int32 Y1);

	using Set_Text_Font_Type = void(__thiscall**)(void* Surface, unsigned __int32 Font);

	using Set_Text_Color_Type = void(__thiscall**)(void* Surface, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha);

	using Set_Text_Position_Type = void(__thiscall**)(void* Surface, __int32 X, __int32 Y);

	using Print_Text_Type = void(__thiscall**)(void* Surface, const wchar_t* Text, __int32 Length, __int32 Draw_Type);

	using Get_Text_Size_Type = void(__thiscall**)(void* Surface, unsigned __int32 Font, const wchar_t* Text, __int32* Wide, __int32* Tall);

	unsigned __int32 Font = Surface_Font();

	auto Draw_Text = [&](const wchar_t* Text, __int32 Center_X, __int32 Y, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha = 255) -> void
	{
		__int32 Wide = 0;

		__int32 Tall = 0;

		(*Get_Text_Size_Type(Method(0x120)))(Surface, Font, Text, &Wide, &Tall);

		__int32 Length = (__int32)wcslen(Text);

		(*Set_Text_Font_Type(Method(0x44)))(Surface, Font);

		(*Set_Text_Color_Type(Method(0x4C)))(Surface, 0, 0, 0, Alpha);

		(*Set_Text_Position_Type(Method(0x50)))(Surface, Center_X - Wide / 2 + 1, Y + 1);

		(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);

		(*Set_Text_Color_Type(Method(0x4C)))(Surface, Red, Green, Blue, Alpha);

		(*Set_Text_Position_Type(Method(0x50)))(Surface, Center_X - Wide / 2, Y);

		(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);
	};

	auto Draw_Text_Left = [&](const wchar_t* Text, __int32 X, __int32 Y, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha = 255) -> void
	{
		const __int32 Length = (__int32)wcslen(Text);
		(*Set_Text_Font_Type(Method(0x44)))(Surface, Font);
		(*Set_Text_Color_Type(Method(0x4C)))(Surface, 0, 0, 0, Alpha);
		(*Set_Text_Position_Type(Method(0x50)))(Surface, X + 1, Y + 1);
		(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);
		(*Set_Text_Color_Type(Method(0x4C)))(Surface, Red, Green, Blue, Alpha);
		(*Set_Text_Position_Type(Method(0x50)))(Surface, X, Y);
		(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);
	};

	auto Draw_Arrow = [&](float Dir_X, float Dir_Y, float Radius, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha, const wchar_t* Label) -> void
	{
		const float Cx = Width * 0.5f;
		const float Cy = Height * 0.5f;
		const float Px = -Dir_Y;
		const float Py = Dir_X;

		const __int32 Tip_X = (__int32)(Cx + Dir_X * (Radius + 10.f));
		const __int32 Tip_Y = (__int32)(Cy + Dir_Y * (Radius + 10.f));
		const __int32 Left_X = (__int32)(Cx + Dir_X * (Radius - 5.f) + Px * 7.f);
		const __int32 Left_Y = (__int32)(Cy + Dir_Y * (Radius - 5.f) + Py * 7.f);
		const __int32 Right_X = (__int32)(Cx + Dir_X * (Radius - 5.f) - Px * 7.f);
		const __int32 Right_Y = (__int32)(Cy + Dir_Y * (Radius - 5.f) - Py * 7.f);
		const __int32 Mid_X = (__int32)(Cx + Dir_X * (Radius - 1.f));
		const __int32 Mid_Y = (__int32)(Cy + Dir_Y * (Radius - 1.f));

		(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, Alpha);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Tip_X + 1, Tip_Y + 1, Left_X + 1, Left_Y + 1);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Left_X + 1, Left_Y + 1, Mid_X + 1, Mid_Y + 1);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Mid_X + 1, Mid_Y + 1, Right_X + 1, Right_Y + 1);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Right_X + 1, Right_Y + 1, Tip_X + 1, Tip_Y + 1);

		(*Set_Color_Type(Method(0x2C)))(Surface, Red, Green, Blue, Alpha);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Tip_X, Tip_Y, Left_X, Left_Y);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Left_X, Left_Y, Mid_X, Mid_Y);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Mid_X, Mid_Y, Right_X, Right_Y);
		(*Draw_Line_Type(Method(0x3C)))(Surface, Right_X, Right_Y, Tip_X, Tip_Y);

		if (Label && Label[0])
		{
			const __int32 Text_X = (__int32)(Cx + Dir_X * (Radius - 22.f));
			const __int32 Text_Y = (__int32)(Cy + Dir_Y * (Radius - 22.f)) - 6;
			Draw_Text(Label, Text_X, Text_Y, Red, Green, Blue, Alpha);
		}
	};

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;
	if (Global_Variables == nullptr)
	{
		return;
	}
	const float Real_Time = Global_Variables->Real_Time;

	using Get_Eye_Position_Type = void(__thiscall*)(void* Entity, float* Eye_Position);
	float Eye_Position[3]{};
	Get_Eye_Position_Type(604058320)(Local_Player, Eye_Position);

	float* Local_Origin = (float*)((unsigned __int32)Local_Player + 668);
	const float Local_Center[3] = { Local_Origin[0], Local_Origin[1], Local_Origin[2] + 36.f };
	const __int32 Local_Team = *(__int32*)((unsigned __int32)Local_Player + 144);
	const __int8 Local_Alive = *(__int8*)((unsigned __int32)Local_Player + 135) == 0;

	static Visuals_Player_Cache_Structure Player_Cache[65]{};
	static unsigned __int32 Cache_Global_Epoch = 0;
	if (Cache_Global_Epoch != Visuals_Global_Epoch)
	{
		__builtin_memset(Player_Cache, 0, sizeof(Player_Cache));
		Cache_Global_Epoch = Visuals_Global_Epoch;
	}
	Visuals_Sound_Stamp_Structure Sound_Stamps[65]{};
	Visuals_Get_Active_Sounds(Sound_Stamps, Real_Time);

	const float Player_Ring_Radius = (float)(Width < Height ? Width : Height) * 0.25f;
	const float Grenade_Ring_Radius = (float)(Width < Height ? Width : Height) * 0.17f;
	__int32 Traces_This_Frame = 0;

	const __int32 Max_Clients = Global_Variables->Maximum_Clients > 64 ? 64 : Global_Variables->Maximum_Clients;
	for (__int32 Number = 1; Number <= Max_Clients; ++Number)
	{
		void* Entity = *(void**)((unsigned __int32)607973860 + ((Number - 4097) << 4));
		if (Entity == nullptr || Entity == Local_Player)
		{
			continue;
		}

		const __int32 Entity_Team = *(__int32*)((unsigned __int32)Entity + 144);
		if (Local_Team == 2 || Local_Team == 3)
		{
			if (Entity_Team != (Local_Team == 2 ? 3 : 2))
			{
				continue;
			}
		}
		else if (Entity_Team != 2 && Entity_Team != 3)
		{
			continue;
		}

		Player_Data_Structure* Player_Data = &Players_Data[Number];
		Visuals_Player_Cache_Structure* Cache = &Player_Cache[Number];
		if (Cache->Epoch != Player_Data->Visuals_Epoch)
		{
			*Cache = {};
			Cache->Epoch = Player_Data->Visuals_Epoch;
			Cache->Last_Trace_Time = -100.f;
		}

		const __int8 Dormant = *(__int8*)((unsigned __int32)Entity + 320) != 0;
		const __int8 Entity_Dead = *(__int8*)((unsigned __int32)Entity + 135) != 0;

		if (!Dormant)
		{
			if (Entity_Dead)
			{
				Cache->Has_Position = 0;
				Cache->Weapon = {};
				Player_Data->Dead = 1;
				continue;
			}
			Player_Data->Dead = 0;
		}
		else if (Entity_Dead || Player_Data->Dead != 0)
		{
			continue;
		}

		if (!Dormant || Cache->Weapon.Name[0] == 0)
		{
			using Get_Weapon_Type = void*(__thiscall*)(void* Player);
			Cache->Weapon = Visuals_Weapon_Label(Get_Weapon_Type(604036352)(Entity));
		}

		float* Ent_Origin = (float*)((unsigned __int32)Entity + 668);
		if (!Dormant)
		{
			if (Visuals_Origin_Valid(Ent_Origin))
			{
				Cache->Origin[0] = Ent_Origin[0];
				Cache->Origin[1] = Ent_Origin[1];
				Cache->Origin[2] = Ent_Origin[2];
				Cache->Ducking = (*(__int32*)((unsigned __int32)Entity + 692) & 2) != 0;
				Cache->Last_Update_Time = Real_Time;
				Cache->Has_Position = 1;
			}
		}
		else
		{
			if (Sound_Stamps[Number].Time > Cache->Last_Sound_Time && Sound_Stamps[Number].Time >= Cache->Last_Update_Time)
			{
				Cache->Origin[0] = Sound_Stamps[Number].Origin[0];
				Cache->Origin[1] = Sound_Stamps[Number].Origin[1];
				Cache->Origin[2] = Sound_Stamps[Number].Origin[2];
				Cache->Last_Sound_Time = Sound_Stamps[Number].Time;
				Cache->Has_Position = 1;
			}
			else if (Player_Data->Updated == 1 && Player_Data->Update_Real_Time > Cache->Last_Update_Time
				&& Player_Data->Update_Real_Time > Cache->Last_Sound_Time && Visuals_Origin_Valid(Player_Data->Update_Origin))
			{
				Cache->Origin[0] = Player_Data->Update_Origin[0];
				Cache->Origin[1] = Player_Data->Update_Origin[1];
				Cache->Origin[2] = Player_Data->Update_Origin[2];
				Cache->Last_Update_Time = Player_Data->Update_Real_Time;
				Cache->Has_Position = 1;
			}
			else if (Cache->Has_Position == 0 && Visuals_Origin_Valid(Ent_Origin))
			{
				Cache->Origin[0] = Ent_Origin[0];
				Cache->Origin[1] = Ent_Origin[1];
				Cache->Origin[2] = Ent_Origin[2];
				Cache->Last_Update_Time = Real_Time;
				Cache->Has_Position = 1;
			}
		}

		if (Cache->Has_Position == 0)
		{
			continue;
		}

		const float Dx = Cache->Origin[0] - Local_Origin[0];
		const float Dy = Cache->Origin[1] - Local_Origin[1];
		const float Dz = Cache->Origin[2] - Local_Origin[2];
		const float Dist_Sq = Dx * Dx + Dy * Dy + Dz * Dz;
		const float Distance_Meters = __builtin_sqrtf(Dist_Sq) * 0.0254f;

		float Head[3] = { Cache->Origin[0], Cache->Origin[1], Cache->Origin[2] + (Cache->Ducking ? 46.f : 64.f) };
		const float Center[3] = { Cache->Origin[0], Cache->Origin[1], Cache->Origin[2] + 36.f };

		float Dir_X = 0.f;
		float Dir_Y = 0.f;
		bool Center_On_Screen = false;
		Visuals_Screen_Direction(Matrix, Center, Width, Height, &Dir_X, &Dir_Y, &Center_On_Screen);

		float Origin_Screen[2]{};
		float Top_Screen[2]{};
		__int8 Has_Head = 0;
		static float Bones[128][3][4];
		Studio_Model_View Model;

		if (!Dormant && Dist_Sq <= 1400.f * 1400.f && Center_On_Screen)
		{
			using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);
			Has_Head = Model.Read(Entity) && Model.Head >= 0
				&& Setup_Bones_Type(604209888)((void*)((unsigned __int32)Entity + 4), Bones, 128, 524032, Global_Variables->Time) == 1;
			if (Has_Head == 1)
			{
				float Hitbox_Center[3];
				for (int Axis = 0; Axis < 3; ++Axis)
				{
					Hitbox_Center[Axis] = (Model.Minimum(Model.Head)[Axis] + Model.Maximum(Model.Head)[Axis]) * .5f;
				}
				for (int Axis = 0; Axis < 3; ++Axis)
				{
					Head[Axis] = Bones[Model.Head_Bone][Axis][0] * Hitbox_Center[0] + Bones[Model.Head_Bone][Axis][1] * Hitbox_Center[1]
						+ Bones[Model.Head_Bone][Axis][2] * Hitbox_Center[2] + Bones[Model.Head_Bone][Axis][3];
				}
			}
		}

		const float Top[3] = { Cache->Origin[0], Cache->Origin[1], Head[2] + 9.f };
		const __int8 Top_Ok = Visuals_World_To_Screen(Matrix, Top, Width, Height, Top_Screen);
		const __int8 Bottom_Ok = Visuals_World_To_Screen(Matrix, Cache->Origin, Width, Height, Origin_Screen);

		__int32 Red = 155, Green = 170, Blue = 195, Alpha = 190;
		const float Sound_Age = Real_Time - Cache->Last_Sound_Time;
		const __int8 Recent_Sound = Dormant && Cache->Last_Sound_Time > 0.f && Sound_Age >= 0.f && Sound_Age < 2.5f;

		if (!Dormant)
		{
			if (Local_Alive && Traces_This_Frame < 2 && (Real_Time - Cache->Last_Trace_Time >= 0.05f || Real_Time < Cache->Last_Trace_Time))
			{
				Autowall_Trace_Structure Trace;
				Autowall_Trace_Line(Eye_Position, Head, Local_Player, &Trace);
				Cache->Visible = Trace.Fraction > 0.97f || Trace.Entity == Entity;
				Cache->Last_Trace_Time = Real_Time;
				++Traces_This_Frame;
			}
			const auto Team_Color = Midnight::Player_Team(Entity_Team);
			Red = Cache->Visible ? Team_Color.R : (Team_Color.R + 137) / 2;
			Green = Cache->Visible ? Team_Color.G : (Team_Color.G + 143) / 2;
			Blue = Cache->Visible ? Team_Color.B : (Team_Color.B + 173) / 2;
			Alpha = Cache->Visible ? 255 : 225;
		}
		else if (Recent_Sound)
		{
			Red = 110;
			Green = 200;
			Blue = 255;
			Alpha = 230;
		}
		else
		{
			const float Last_Time = Cache->Last_Sound_Time > Cache->Last_Update_Time ? Cache->Last_Sound_Time : Cache->Last_Update_Time;
			const float Age = Real_Time - Last_Time;
			Alpha = Age < 6.f ? 190 : 140;
		}

		if (Top_Ok == 1 || Bottom_Ok == 1)
		{
			__int32 Y0 = 0;
			__int32 Y1 = 0;
			__int32 Center_X = 0;
			if (Top_Ok == 1 && Bottom_Ok == 1)
			{
				Y0 = (__int32)Top_Screen[1];
				Y1 = (__int32)Origin_Screen[1];
				Center_X = (__int32)Origin_Screen[0];
			}
			else if (Bottom_Ok == 1)
			{
				const float Dist_Units = __builtin_sqrtf(Dist_Sq);
				const __int32 Est_H = (__int32)((72.f * (float)Height) / (Dist_Units > 24.f ? Dist_Units : 24.f));
				Y1 = (__int32)Origin_Screen[1];
				Y0 = Y1 - (Est_H > 8 ? Est_H : 8);
				Center_X = (__int32)Origin_Screen[0];
			}
			else
			{
				const float Dist_Units = __builtin_sqrtf(Dist_Sq);
				const __int32 Est_H = (__int32)((72.f * (float)Height) / (Dist_Units > 24.f ? Dist_Units : 24.f));
				Y0 = (__int32)Top_Screen[1];
				Y1 = Y0 + (Est_H > 8 ? Est_H : 8);
				Center_X = (__int32)Top_Screen[0];
			}

			__int32 Box_Height = Y1 - Y0;
			if (Box_Height < 6) Box_Height = 6;
			if (Box_Height > Height * 2) Box_Height = Height * 2;
			const __int32 Box_Width = Box_Height / 2;
			const __int32 X0 = Center_X - Box_Width / 2;
			const __int32 X1 = X0 + Box_Width;
			Y1 = Y0 + Box_Height;

			const bool Box_On_Screen = X1 >= 0 && X0 <= Width && Y1 >= 0 && Y0 <= Height;
			if (Box_On_Screen)
			{
				const Midnight::Color Accent{Red, Green, Blue, Alpha};
				const int Box_Style = Visuals_Choice(Interface_ESP_Box.Integer, 2);
				if (Box_Style == 1) Visuals_Draw_Player_Corners(Ui, X0, Y0, X1, Y1, Accent);
				else if (Box_Style == 2) Visuals_Draw_Player_Box(Ui, X0, Y0, X1, Y1, Accent);

				if (Interface_ESP_Snaplines.Integer != 0 && Bottom_Ok == 1)
				{
					// From the bottom centre of the screen to the player's feet
					const __int32 From_X = Width / 2, From_Y = Height - 1;
					(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, Alpha * 150 / 255);
					(*Draw_Line_Type(Method(0x3C)))(Surface, From_X + 1, From_Y + 1, Center_X + 1, Y1 + 1);
					(*Set_Color_Type(Method(0x2C)))(Surface, Red, Green, Blue, Alpha * 170 / 255);
					(*Draw_Line_Type(Method(0x3C)))(Surface, From_X, From_Y, Center_X, Y1);
				}

				const int Health = std::clamp(Player_Data->Health, 0, 100);
				const int Health_Style = Visuals_Choice(Interface_ESP_Health.Integer, 2);
				if (Health > 0 && Health_Style != 0)
				{
					const int Bar_Height = (std::max)(1, Box_Height * Health / 100);
					const Visuals_Rgb Tone = Visuals_Health_Color(Health);
					const Midnight::Color Health_Color{Tone.R, Tone.G, Tone.B, Alpha};
					Ui.Rect(X0 - 6, Y0 - 1, X0 - 1, Y1 + 1, {10, 14, 22, Alpha * 210 / 255});
					Ui.Rect(X0 - 5, Y1 - Bar_Height, X0 - 2, Y1, Health_Color);

					// The number rides the top of the bar, as in most CS:GO cheats, once the box is tall enough to hold it
					if (Health_Style == 2 && Box_Height >= 22)
					{
						wchar_t Number_Text[8];
						swprintf_s(Number_Text, L"%d", Health);
						const int Number_Width = Ui.Width(Number_Text, 1);
						const int Number_Y = std::clamp(Y1 - Bar_Height - 6, Y0, Y1 - 12);
						Ui.Label(Number_Text, X0 - 9 - Number_Width, Number_Y + 1, {10, 14, 22, Alpha}, 1);
						Ui.Label(Number_Text, X0 - 10 - Number_Width, Number_Y, {Tone.R, Tone.G, Tone.B, Alpha}, 1);
					}
				}

				if (Has_Head == 1)
				{
					// Distance-gated Skeleton ESP reusing the already-computed Bones matrix (0 extra Setup_Bones).
					if (Model.Header != 0 && Interface_ESP_Skeleton.Integer != 0)
					{
						const __int32 Num_Bones = *reinterpret_cast<const __int32*>(Model.Header + 0x9C);
						const __int32 Bone_Offset = *reinterpret_cast<const __int32*>(Model.Header + 0xA0);
						if (Num_Bones > 0 && Num_Bones <= 128 && Bone_Offset > 0)
						{
							(*Set_Color_Type(Method(0x2C)))(Surface, Red, Green, Blue, Alpha * 120 / 255);
							for (__int32 Bone_Idx = 0; Bone_Idx < Num_Bones; ++Bone_Idx)
							{
								const unsigned __int32 Bone_Ptr = Model.Header + static_cast<unsigned __int32>(Bone_Offset) + static_cast<unsigned __int32>(Bone_Idx) * 216u;
								const __int32 Bone_Flags = *reinterpret_cast<const __int32*>(Bone_Ptr + 0xA0);
								if ((Bone_Flags & 0x100) == 0) continue;
								const __int32 Parent_Idx = *reinterpret_cast<const __int32*>(Bone_Ptr + 0x04);
								if (Parent_Idx < 0 || Parent_Idx >= Num_Bones) continue;

								const float Child_World[3] = { Bones[Bone_Idx][0][3], Bones[Bone_Idx][1][3], Bones[Bone_Idx][2][3] };
								const float Parent_World[3] = { Bones[Parent_Idx][0][3], Bones[Parent_Idx][1][3], Bones[Parent_Idx][2][3] };
								float Child_Screen[2]{}, Parent_Screen[2]{};
								if (Visuals_World_To_Screen(Matrix, Child_World, Width, Height, Child_Screen) == 1
									&& Visuals_World_To_Screen(Matrix, Parent_World, Width, Height, Parent_Screen) == 1)
								{
									(*Draw_Line_Type(Method(0x3C)))(Surface, (__int32)Child_Screen[0], (__int32)Child_Screen[1],
										(__int32)Parent_Screen[0], (__int32)Parent_Screen[1]);
								}
							}
						}
					}

					float Head_Screen[2]{};
					if (Interface_ESP_Head_Dot.Integer != 0 && Visuals_World_To_Screen(Matrix, Head, Width, Height, Head_Screen) == 1)
					{
						(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, 255);
						(*Rectangle_Type(Method(0x30)))(Surface, (__int32)Head_Screen[0] - 2, (__int32)Head_Screen[1] - 2, (__int32)Head_Screen[0] + 3, (__int32)Head_Screen[1] + 3);
						(*Set_Color_Type(Method(0x2C)))(Surface, 255, 255, 255, 255);
						(*Rectangle_Type(Method(0x30)))(Surface, (__int32)Head_Screen[0] - 1, (__int32)Head_Screen[1] - 1, (__int32)Head_Screen[0] + 2, (__int32)Head_Screen[1] + 2);
					}
				}

				// Enemy Status Flags (right of box)
				if (Box_Height >= 18 && Interface_ESP_Flags.Integer != 0)
				{
					__int32 Flag_Y = Y0;
					const __int32 Flag_X = X1 + 4;
					if (Player_Data->Will_Break != 0)
					{
						Draw_Text_Left(L"LC", Flag_X, Flag_Y, 255, 165, 65, Alpha);
						Flag_Y += 12;
					}
					if (Player_Data->Choked_Ticks >= 3)
					{
						Draw_Text_Left(L"CHK", Flag_X, Flag_Y, 120, 205, 255, Alpha);
						Flag_Y += 12;
					}
					if (Cache->Ducking)
					{
						Draw_Text_Left(L"DUCK", Flag_X, Flag_Y, 240, 230, 165, Alpha);
						Flag_Y += 12;
					}
					if (Player_Data->Memory_Tolerance > 0)
					{
						Draw_Text_Left(L"LOCK", Flag_X, Flag_Y, 115, 240, 145, Alpha);
					}
					else if (Player_Data->Pitch_Written != 0 || Player_Data->Pitch_Resolved != 0)
					{
						Draw_Text_Left(L"PITCH", Flag_X, Flag_Y, 225, 155, 255, Alpha);
					}
				}

				char Name[132];
				Statistics_Get_Name(Number, Name);
				wchar_t Wide_Name[64]{};
				if (MultiByteToWideChar(CP_UTF8, 0, Name, -1, Wide_Name, 64) == 0)
				{
					Wide_Name[0] = 0;
				}
				Wide_Name[63] = 0;

				const int Label_Center = std::clamp(Center_X, 0, Width);
				if (Interface_ESP_Name.Integer != 0 && Wide_Name[0] && Width >= 50 && Height >= 24 && Box_Height >= 12)
				{
					const int Name_Width = (std::min)({Ui.Width(Wide_Name), 146, Width - 24});
					const int Name_X = std::clamp(Label_Center - (Name_Width + 16) / 2, 4, Width - Name_Width - 20);
					const int Name_Y = std::clamp(Y0 - 23, 4, Height - 20);
					Ui.Round(Name_X, Name_Y, Name_X + Name_Width + 16, Name_Y + 18, 4, {13, 17, 26, Alpha * 232 / 255});
					Ui.Rect(Name_X + 4, Name_Y + 5, Name_X + 6, Name_Y + 13, Accent);
					Ui.Label(Wide_Name, Name_X + 10, Name_Y + 1, {244, 247, 255, Alpha}, 0, Name_Width);
				}

				const bool Has_Weapon = Interface_ESP_Weapon.Integer != 0 && Cache->Weapon.Name[0] != 0 && Box_Height >= 12;
				const int Label_Y = std::clamp(Y1 + 4, 4, (std::max)(4, Height - (Has_Weapon ? 40 : 18)));
				if (Has_Weapon) Visuals_Draw_Weapon_Badge(Ui, Cache->Weapon, Label_Center, Label_Y, Width, Alpha);

				wchar_t Info[48];
				const wchar_t* Status = Recent_Sound ? L"  ·  Sound" : Dormant ? L"  ·  Last seen" : L"";
				if (Health > 0) swprintf_s(Info, L"%d HP  ·  %.0f m%ls", Health, Distance_Meters, Status);
				else swprintf_s(Info, L"%.0f m%ls", Distance_Meters, Status);
				const int Info_Width = (std::min)(Ui.Width(Info, 1), (std::max)(1, Width - 8));
				if (Interface_ESP_Info.Integer != 0 && Width >= 32 && Box_Height >= 10)
				{
					const int Info_X = std::clamp(Label_Center - Info_Width / 2, 4, Width - Info_Width - 4);
					Ui.Label(Info, Info_X + 1, Label_Y + (Has_Weapon ? 22 : 1), {10, 14, 22, Alpha}, 1, Info_Width);
					Ui.Label(Info, Info_X, Label_Y + (Has_Weapon ? 21 : 0), {214, 224, 240, Alpha}, 1, Info_Width);
				}
			}
			else
			{
				Center_On_Screen = false;
			}
		}

		if (!Center_On_Screen && Interface_ESP_Offscreen.Integer != 0)
		{
			wchar_t Arrow_Label[24];
			swprintf_s(Arrow_Label, L"%.0fm", Distance_Meters);
			Draw_Arrow(Dir_X, Dir_Y, Player_Ring_Radius, Red, Green, Blue, Alpha, Arrow_Label);
		}
	}

	// Incoming Grenade ESP & Planted C4 Countdown ESP
	const __int32 Highest_Entity = Visuals_Highest_Entity(Max_Clients);
	bool Has_Incoming_Alert = false;
	__int32 Incoming_Kind = 0;
	float Incoming_Best_Dist = 1e30f;
	bool Has_Planted_C4 = false;
	float Planted_C4_Remaining = 0.f;

	for (__int32 Index = Max_Clients + 1; Index <= Highest_Entity; ++Index)
	{
		void* Entity = *(void**)((unsigned __int32)607973860 + ((Index - 4097) << 4));
		if (Entity == nullptr)
		{
			continue;
		}
		const unsigned __int32 Entity_VTable = *(unsigned __int32*)Entity;

		// Primary vtable of C_PlantedC4 in CS:S v34 client.dll
		if (Entity_VTable == 0x2433806Cu)
		{
			const __int8 Bomb_Ticking = *(__int8*)((unsigned __int32)Entity + 0x6B0);
			if (Bomb_Ticking != 0 && *(__int8*)((unsigned __int32)Entity + 320) == 0)
			{
				const float Blow_Time = *(float*)((unsigned __int32)Entity + 0x6BC);
				float Remaining = Blow_Time - Global_Variables->Time;
				if (Remaining < 0.f) Remaining = 0.f;
				if (Remaining <= 60.f)
				{
					Has_Planted_C4 = true;
					Planted_C4_Remaining = Remaining;
					const float* C4_Origin = (const float*)((unsigned __int32)Entity + 668);
					float C4_Screen[2]{};
					if (Visuals_Origin_Valid(C4_Origin) && Visuals_World_To_Screen(Matrix, C4_Origin, Width, Height, C4_Screen) == 1)
					{
						const __int32 Cr = Remaining < 5.f ? 255 : (Remaining < 10.f ? 255 : 130);
						const __int32 Cg = Remaining < 5.f ? 65 : (Remaining < 10.f ? 190 : 235);
						const __int32 Cb = Remaining < 5.f ? 65 : (Remaining < 10.f ? 45 : 135);
						wchar_t C4_Text[24];
						swprintf_s(C4_Text, L"C4  %.1fs", Remaining);
						Draw_Text(C4_Text, (__int32)C4_Screen[0], (__int32)C4_Screen[1], Cr, Cg, Cb, 255);
					}
				}
			}
			continue;
		}

		// Primary vtable of C_BaseCSGrenadeProjectile in CS:S v34 client.dll
		if (Entity_VTable != 0x24334D74u)
		{
			continue;
		}
		if (*(__int8*)((unsigned __int32)Entity + 320) != 0)
		{
			continue;
		}
		if ((*(__int32*)((unsigned __int32)Entity + 0x70) & 0x20) != 0)
		{
			continue;
		}

		const __int32 Model_Index = *(__int32*)((unsigned __int32)Entity + 0x84);
		const __int32 Kind = Visuals_Grenade_Kind(Model_Index);
		if (Kind == 0)
		{
			continue;
		}

		const float* Grenade_Origin = (const float*)((unsigned __int32)Entity + 668);
		if (!Visuals_Origin_Valid(Grenade_Origin))
		{
			continue;
		}
		const float* Grenade_Velocity = (const float*)((unsigned __int32)Entity + 0xE0);
		const unsigned __int32 Thrower_Handle = *reinterpret_cast<unsigned __int32*>((unsigned __int32)Entity + 0xB58);
		const __int32 Thrower_Index = Thrower_Handle != 0xFFFFFFFFu ? static_cast<__int32>(Thrower_Handle & 0xFFFu) : 0;
		void* Thrower = (Thrower_Index > 0 && Thrower_Index <= Max_Clients)
			? *(void**)((unsigned __int32)607973860 + ((Thrower_Index - 4097) << 4))
			: nullptr;
		const bool Own_Grenade = Thrower == Local_Player;
		Visuals_Grenade_Assessment Assessment = Visuals_Evaluate_Grenade(Kind, Grenade_Origin, Grenade_Velocity, Local_Center);
		if (Own_Grenade && !Assessment.Approaching)
		{
			Assessment.Incoming = false;
			Assessment.Show_Offscreen = false;
		}

		__int32 Red = 165, Green = 215, Blue = 235;
		const wchar_t* Tag = L"SMOKE";
		if (Kind == 1)
		{
			Tag = L"HE";
			Red = Assessment.Incoming ? 255 : 255;
			Green = Assessment.Incoming ? 55 : 135;
			Blue = Assessment.Incoming ? 55 : 65;
		}
		else if (Kind == 2)
		{
			Tag = L"FLASH";
			Red = 255;
			Green = Assessment.Incoming ? 215 : 230;
			Blue = Assessment.Incoming ? 45 : 110;
		}

		if (Local_Alive && Assessment.Incoming && Assessment.Distance_Meters < Incoming_Best_Dist)
		{
			Has_Incoming_Alert = true;
			Incoming_Kind = Kind;
			Incoming_Best_Dist = Assessment.Distance_Meters;
		}

		float Grenade_Screen[2]{};
		const __int8 Projected = Visuals_World_To_Screen(Matrix, Grenade_Origin, Width, Height, Grenade_Screen);
		const bool In_View = Projected == 1
			&& Grenade_Screen[0] >= 0.f && Grenade_Screen[0] <= (float)Width
			&& Grenade_Screen[1] >= 0.f && Grenade_Screen[1] <= (float)Height;

		if (In_View)
		{
			const __int32 Gx = (__int32)Grenade_Screen[0];
			const __int32 Gy = (__int32)Grenade_Screen[1];
			(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, 220);
			(*Rectangle_Type(Method(0x30)))(Surface, Gx - 4, Gy - 4, Gx + 5, Gy + 5);
			(*Set_Color_Type(Method(0x2C)))(Surface, Red, Green, Blue, 255);
			(*Rectangle_Type(Method(0x30)))(Surface, Gx - 3, Gy - 3, Gx + 4, Gy + 4);

			wchar_t Grenade_Text[32];
			if (Kind == 3 && Assessment.Speed < 5.f)
			{
				swprintf_s(Grenade_Text, L"%ls  %.0fm", Tag, Assessment.Distance_Meters);
			}
			else
			{
				swprintf_s(Grenade_Text, Assessment.Incoming ? L"! %ls  %.0fm" : L"%ls  %.0fm", Tag, Assessment.Distance_Meters);
			}
			Draw_Text(Grenade_Text, Gx, Gy + 7, Red, Green, Blue, 255);
		}
		else if (Local_Alive && Assessment.Show_Offscreen)
		{
			float G_Dir_X = 0.f, G_Dir_Y = 0.f;
			bool Dummy_On = false;
			Visuals_Screen_Direction(Matrix, Grenade_Origin, Width, Height, &G_Dir_X, &G_Dir_Y, &Dummy_On);
			wchar_t Grenade_Arrow_Text[24];
			swprintf_s(Grenade_Arrow_Text, L"! %ls %.0fm", Tag, Assessment.Distance_Meters);
			Draw_Arrow(G_Dir_X, G_Dir_Y, Grenade_Ring_Radius, Red, Green, Blue, 255, Grenade_Arrow_Text);
		}
	}

	if (Has_Incoming_Alert)
	{
		wchar_t Alert[48];
		swprintf_s(Alert, L"! INCOMING %ls  (%.0fm) !", Incoming_Kind == 1 ? L"HE GRENADE" : L"FLASHBANG", Incoming_Best_Dist);
		__int32 Alert_W = 0, Alert_H = 0;
		(*Get_Text_Size_Type(Method(0x120)))(Surface, Font, Alert, &Alert_W, &Alert_H);
		const __int32 Box_X0 = Width / 2 - Alert_W / 2 - 12;
		const __int32 Box_X1 = Width / 2 + Alert_W / 2 + 12;
		const __int32 Box_Y0 = Height / 2 + 44;
		const __int32 Box_Y1 = Box_Y0 + Alert_H + 10;
		const __int32 Ar = 255;
		const __int32 Ag = Incoming_Kind == 1 ? 60 : 215;
		const __int32 Ab = Incoming_Kind == 1 ? 60 : 50;

		(*Set_Color_Type(Method(0x2C)))(Surface, 12, 14, 20, 215);
		(*Rectangle_Type(Method(0x30)))(Surface, Box_X0, Box_Y0, Box_X1, Box_Y1);
		(*Set_Color_Type(Method(0x2C)))(Surface, Ar, Ag, Ab, 255);
		(*Rectangle_Type(Method(0x38)))(Surface, Box_X0, Box_Y0, Box_X1, Box_Y1);
		Draw_Text(Alert, Width / 2, Box_Y0 + 5, Ar, Ag, Ab, 255);
	}

	if (Has_Planted_C4)
	{
		wchar_t Bomb_Hud[32];
		swprintf_s(Bomb_Hud, L"C4 PLANTED: %.1fs", Planted_C4_Remaining);
		const __int32 Br = Planted_C4_Remaining < 5.f ? 255 : (Planted_C4_Remaining < 10.f ? 255 : 135);
		const __int32 Bg = Planted_C4_Remaining < 5.f ? 70 : (Planted_C4_Remaining < 10.f ? 195 : 235);
		const __int32 Bb = Planted_C4_Remaining < 5.f ? 70 : (Planted_C4_Remaining < 10.f ? 50 : 140);
		Draw_Text(Bomb_Hud, Width / 2, 48, Br, Bg, Bb, 255);
	}

	// Bullet Tracers (2D DrawLine, clipped cleanly near eye)
	for (const auto& Tracer : Visuals_Bullet_Tracers)
	{
		if (Tracer.Valid == 0 || Interface_Bullet_Tracers.Integer == 0) continue;
		const float Age = Real_Time - Tracer.Time;
		if (Age < 0.f || Age >= 1.1f) continue;
		float S0[2]{}, S1[2]{};
		if (!Visuals_Clip_Segment_Screen(Matrix, Tracer.Start, Tracer.End, Width, Height, S0, S1)) continue;
		const __int32 Alpha = (__int32)((1.f - Age / 1.1f) * 230.f);
		if (Alpha <= 10) continue;
		if (Tracer.Is_Local) (*Set_Color_Type(Method(0x2C)))(Surface, 100, 195, 255, Alpha);
		else (*Set_Color_Type(Method(0x2C)))(Surface, 255, 85, 85, Alpha);
		(*Draw_Line_Type(Method(0x3C)))(Surface, (__int32)S0[0], (__int32)S0[1], (__int32)S1[0], (__int32)S1[1]);
	}

	// Auto-Peek World Ring
	if (Local_Alive && V7_Peek.Anchored)
	{
		constexpr __int32 Ring_Segments = 16;
		constexpr float Ring_Radius = 22.f;
		const __int32 Rr = V7_Peek.Returning ? 90 : 95;
		const __int32 Rg = V7_Peek.Returning ? 240 : 195;
		const __int32 Rb = V7_Peek.Returning ? 145 : 255;
		(*Set_Color_Type(Method(0x2C)))(Surface, Rr, Rg, Rb, 235);
		float Prev_Screen[2]{};
		bool Prev_Ok = false;
		for (__int32 Seg = 0; Seg <= Ring_Segments; ++Seg)
		{
			const float Angle = (float)Seg * (6.2831853f / (float)Ring_Segments);
			const float Pt[3] = {
				V7_Peek.Origin[0] + __builtin_cosf(Angle) * Ring_Radius,
				V7_Peek.Origin[1] + __builtin_sinf(Angle) * Ring_Radius,
				V7_Peek.Origin[2] + 1.f
			};
			float Cur_Screen[2]{};
			const bool Cur_Ok = Visuals_World_To_Screen(Matrix, Pt, Width, Height, Cur_Screen) == 1;
			if (Seg > 0 && Prev_Ok && Cur_Ok)
			{
				(*Draw_Line_Type(Method(0x3C)))(Surface, (__int32)Prev_Screen[0], (__int32)Prev_Screen[1],
					(__int32)Cur_Screen[0], (__int32)Cur_Screen[1]);
			}
			Prev_Screen[0] = Cur_Screen[0];
			Prev_Screen[1] = Cur_Screen[1];
			Prev_Ok = Cur_Ok;
		}
	}

	// Local Crosshair / Bind & AA Status Indicators
	if (Local_Alive)
	{
		if (V7_Manual_Direction == 1)
			Draw_Arrow(-1.f, 0.f, 26.f, 110, 200, 255, 240, nullptr);
		else if (V7_Manual_Direction == 2)
			Draw_Arrow(1.f, 0.f, 26.f, 110, 200, 255, 240, nullptr);
		else if (V7_Manual_Direction == 3)
			Draw_Arrow(0.f, 1.f, 26.f, 110, 200, 255, 240, nullptr);

		__int32 Ind_Y = (Height * 2) / 3 - 20;
		const __int32 Ind_X = 20;
		if (Interface_Indicators.Integer == 0 && Fake_Duck_Last <= Real_Time && Real_Time - Fake_Duck_Last <= 2.f * Global_Variables->Interval_Per_Tick)
		{
			Draw_Text_Left(L"FD", Ind_X, Ind_Y, 235, 165, 255, 255);
			Ind_Y += 15;
		}
		if (Interface_Indicators.Integer == 0 && V7_Shift.Mode > 0 && V7_Shift.Local_Ready)
		{
			wchar_t Shift_Buf[24];
			if (V7_Shift.Armed) swprintf_s(Shift_Buf, L"DT %d", V7_Shift.Charge);
			else swprintf_s(Shift_Buf, L"DT %d/%d", V7_Shift.Charge, V7_Shift.Target());
			Draw_Text_Left(Shift_Buf, Ind_X, Ind_Y, V7_Shift.Armed ? 115 : 200, V7_Shift.Armed ? 245 : 210, V7_Shift.Armed ? 145 : 225, 255);
		}
	}
}

// ---- r12.8 overlays: the event log (top left) and the local indicators (left, below centre) ----------------------------
// Both are drawn from Paint_Traverse with their own switches, so they work with ESP off, while dead (the log) and in the
// main menu. Everything they show comes from Visuals_Overlay.hpp, which the offline tests cover.

static void Visuals_Draw_Event_Log(const Midnight::Canvas& Ui, int Width, float Real_Time)
{
	if (Width < 240) return;
	const float Duration = std::clamp(Interface_Event_Log_Time.Floating_Point, 1.f, 20.f);
	const Visuals_Log_Entry* Shown[Visuals_Event_Log::Capacity];
	const int Count = Visuals_Log.Collect(Real_Time, Duration, 8, Shown);
	int Y = 14;
	for (int Index = 0; Index < Count; ++Index)
	{
		const Visuals_Log_Entry& Entry = *Shown[Index];
		const float Age = Real_Time - Entry.Time;
		const int Alpha = Visuals_Event_Log::Alpha(Age, Duration);
		if (Alpha <= 0) continue;
		const int Slide = Age < .18f ? static_cast<int>((1.f - Age / .18f) * 28.f) : 0;
		const Visuals_Rgb Tone = Visuals_Log_Color(Entry.Kind);
		const int Text_Width = (std::min)(Ui.Width(Entry.Text, 0), Width / 2);
		const int X = 12 - Slide;
		Ui.Round(X, Y, X + Text_Width + 26, Y + 22, 5, {13, 17, 26, Alpha * 226 / 255});
		Ui.Rect(X + 5, Y + 5, X + 7, Y + 17, {Tone.R, Tone.G, Tone.B, Alpha});
		Ui.Label(Entry.Text, X + 14, Y + 3, {244, 247, 255, Alpha}, 0, Text_Width);
		Y += 26;
	}
}

static void Visuals_Draw_Indicators(const Midnight::Canvas& Ui, int Width, int Height, void* Local_Player,
	const Global_Variables_Structure& Globals)
{
	if (Width < 240 || Height < 240) return;
	const unsigned __int32 Base = reinterpret_cast<unsigned __int32>(Local_Player);

	Visuals_Indicator_Input Input;
	Input.Alive = *reinterpret_cast<const __int8*>(Base + 135) == 0;
	if (!Input.Alive) return;

	const float* Velocity = reinterpret_cast<const float*>(Base + 224);
	Input.Speed = __builtin_hypotf(Velocity[0], Velocity[1]);
	Input.Choked = Statistics_Last_Send_Choked;
	Input.Maximum_Choke = Interface_Maximum_Choked_Commands.Integer;
	Input.Send_Distance = Statistics_Last_Send_Distance;

	void* Network_Channel = *(void**)540608912;
	if (Network_Channel != nullptr)
	{
		using Get_Latency_Type = float(__thiscall*)(void* Network_Channel, __int32 Type);
		Input.Ping_Milliseconds = Get_Latency_Type(537919008)(Network_Channel, 0) * 1000.f;
	}

	Input.Fake_Duck = Fake_Duck_Last <= Globals.Real_Time && Globals.Real_Time - Fake_Duck_Last <= 2.f * Globals.Interval_Per_Tick;
	Input.Shift_Active = V7_Shift.Mode > 0 && V7_Shift.Local_Ready;
	Input.Shift_Charge = V7_Shift.Charge;
	Input.Shift_Target = V7_Shift.Armed ? V7_Shift.Charge : V7_Shift.Target();
	Input.Clone_Active = Interface_Fake_Clone.Integer != 0 && Fake_Clone_Visual.Valid;
	Input.Clone_Desync_Gap = Fake_Clone_Visual.Desync_Gap;
	Input.Clone_Origin_Separation = Fake_Clone_Visual.Origin_Separation;
	Input.Clone_Pitch_Up = Fake_Clone_Visual.Real_Pitch < -45.f;

	const Visuals_Indicator_List List = Visuals_Build_Indicators(Input);
	constexpr int Row_Width = 132, Row_Height = 24, Row_Gap = 4;
	const int X = 16;
	int Y = Height / 2 + Height / 10;
	for (int Index = 0; Index < List.Count; ++Index)
	{
		const Visuals_Indicator_Row& Row = List.Rows[Index];
		const Visuals_Rgb Tone = Visuals_Tone_Color(Row.Tone);
		Ui.Round(X, Y, X + Row_Width, Y + Row_Height, 5, {13, 17, 26, 224});
		Ui.Rect(X + 5, Y + 5, X + 7, Y + Row_Height - 5, {Tone.R, Tone.G, Tone.B, 255});
		Ui.Label(Row.Label, X + 13, Y + 5, Midnight::Muted, 1);
		const int Value_Width = (std::min)(Ui.Width(Row.Value, 0), Row_Width - 60);
		Ui.Label(Row.Value, X + Row_Width - 9 - Value_Width, Y + 3, {Tone.R, Tone.G, Tone.B, 255}, 0, Value_Width);
		if (Row.Fraction >= 0.f)
		{
			const int Fill = static_cast<int>((Row_Width - 16) * std::clamp(Row.Fraction, 0.f, 1.f));
			Ui.Rect(X + 8, Y + Row_Height - 4, X + Row_Width - 8, Y + Row_Height - 2, {49, 56, 77, 200});
			if (Fill > 0) Ui.Rect(X + 8, Y + Row_Height - 4, X + 8 + Fill, Y + Row_Height - 2, {Tone.R, Tone.G, Tone.B, 255});
		}
		Y += Row_Height + Row_Gap;
	}
}

static void Visuals_Draw_Fake_Clone(const Midnight::Canvas& Ui, int Width, int Height, void* Local_Player)
{
	if (Interface_Fake_Clone_Visual.Integer == 0 || !Local_Player || !Fake_Clone_Visual.Valid) return;
	if (*reinterpret_cast<const __int8*>(reinterpret_cast<unsigned __int32>(Local_Player) + 135) != 0) return;

	bool Third_Person = false;
	if (!V7_Utility_Camera_State(Third_Person) || !Third_Person) return;

	void* Engine = (void*)540435380;
	using World_To_Screen_Matrix_Type = float*(__thiscall**)(void* Engine);
	float* Matrix = (*World_To_Screen_Matrix_Type(*(unsigned __int32*)Engine + 38 * 4))(Engine);
	if (Matrix == nullptr) return;

	void* Surface = Ui.Surface;
	auto Method = [&](unsigned __int32 Offset) -> unsigned __int32 { return *(unsigned __int32*)Surface + Offset; };
	using Set_Color_Type = void(__thiscall**)(void* Surface, __int32 R, __int32 G, __int32 B, __int32 A);
	using Draw_Line_Type = void(__thiscall**)(void* Surface, __int32 X0, __int32 Y0, __int32 X1, __int32 Y1);

	auto Draw_Segment_3D = [&](const float* A, const float* B, __int32 R, __int32 G, __int32 B_Col, __int32 Alpha)
	{
		float S0[2]{}, S1[2]{};
		if (!Visuals_Clip_Segment_Screen(Matrix, A, B, Width, Height, S0, S1)) return;
		(*Set_Color_Type(Method(0x2C)))(Surface, 8, 12, 20, Alpha * 170 / 255);
		(*Draw_Line_Type(Method(0x3C)))(Surface, (__int32)S0[0] + 1, (__int32)S0[1] + 1, (__int32)S1[0] + 1, (__int32)S1[1] + 1);
		(*Set_Color_Type(Method(0x2C)))(Surface, R, G, B_Col, Alpha);
		(*Draw_Line_Type(Method(0x3C)))(Surface, (__int32)S0[0], (__int32)S0[1], (__int32)S1[0], (__int32)S1[1]);
	};

	Fake_Clone_Skeleton_3D Clone_Skel;
	Fake_Clone_Skeleton_3D::Build(Fake_Clone_Visual.Clone_Origin, Fake_Clone_Visual.Clone_Feet_Yaw,
		Fake_Clone_Visual.Clone_Eye_Yaw, Fake_Clone_Visual.Clone_Pitch, Fake_Clone_Visual.Clone_Duck, Clone_Skel);

	for (const auto& Seg : Fake_Clone_Segments)
		Draw_Segment_3D(Clone_Skel.Joints[Seg[0]], Clone_Skel.Joints[Seg[1]], 85, 215, 255, 230);
	for (const auto& Edge : Fake_Clone_Box_Edges)
		Draw_Segment_3D(Clone_Skel.Head_Box[Edge[0]], Clone_Skel.Head_Box[Edge[1]], 195, 130, 255, 245);

	if (Fake_Clone_Visual.Origin_Separation >= 4.f)
	{
		const float Clone_Center[3] = { Fake_Clone_Visual.Clone_Origin[0], Fake_Clone_Visual.Clone_Origin[1], Fake_Clone_Visual.Clone_Origin[2] + 32.f };
		const float Real_Center[3] = { Fake_Clone_Visual.Real_Origin[0], Fake_Clone_Visual.Real_Origin[1], Fake_Clone_Visual.Real_Origin[2] + 32.f };
		Draw_Segment_3D(Clone_Center, Real_Center, 90, 215, 255, 145);
	}

	float Clone_Head_Screen[2]{};
	const float Clone_Tag_World[3] = { Clone_Skel.Joints[3][0], Clone_Skel.Joints[3][1], Clone_Skel.Joints[3][2] + 10.f };
	if (Visuals_World_To_Screen(Matrix, Clone_Tag_World, Width, Height, Clone_Head_Screen) == 1)
	{
		wchar_t Clone_Tag[32];
		if (Fake_Clone_Visual.Origin_Separation > 64.f)
			swprintf_s(Clone_Tag, L"CLONE +%.0fu", Fake_Clone_Visual.Origin_Separation);
		else
			swprintf_s(Clone_Tag, L"CLONE %.0f\u00B0", Fake_Clone_Visual.Desync_Gap);
		const int Tag_W = Ui.Width(Clone_Tag, 1);
		const int Tx = std::clamp(static_cast<int>(Clone_Head_Screen[0]) - Tag_W / 2, 4, Width - Tag_W - 12);
		const int Ty = std::clamp(static_cast<int>(Clone_Head_Screen[1]) - 14, 4, Height - 20);
		Ui.Round(Tx - 4, Ty - 1, Tx + Tag_W + 4, Ty + 15, 4, {13, 17, 26, 220});
		Ui.Label(Clone_Tag, Tx, Ty, {115, 225, 255, 255}, 1);
	}

	if (Interface_Fake_Clone_Visual.Integer >= 2)
	{
		Fake_Clone_Skeleton_3D Real_Skel;
		Fake_Clone_Skeleton_3D::Build(Fake_Clone_Visual.Real_Origin, Fake_Clone_Visual.Real_Feet_Yaw,
			Fake_Clone_Visual.Real_Eye_Yaw, Fake_Clone_Visual.Real_Pitch, Fake_Clone_Visual.Real_Duck, Real_Skel);
		Draw_Segment_3D(Real_Skel.Joints[2], Real_Skel.Joints[3], 120, 245, 155, 235);
		for (const auto& Edge : Fake_Clone_Box_Edges)
			Draw_Segment_3D(Real_Skel.Head_Box[Edge[0]], Real_Skel.Head_Box[Edge[1]], 120, 245, 155, 250);

		float Real_Head_Screen[2]{};
		const float Real_Tag_World[3] = { Real_Skel.Joints[3][0], Real_Skel.Joints[3][1], Real_Skel.Joints[3][2] + 9.f };
		if (Visuals_World_To_Screen(Matrix, Real_Tag_World, Width, Height, Real_Head_Screen) == 1)
		{
			const wchar_t* Real_Tag = Fake_Clone_Visual.Real_Pitch < -45.f ? L"REAL UP" : (Fake_Clone_Visual.Real_Pitch > 45.f ? L"REAL DN" : L"REAL");
			const int Tag_W = Ui.Width(Real_Tag, 1);
			const int Tx = std::clamp(static_cast<int>(Real_Head_Screen[0]) - Tag_W / 2, 4, Width - Tag_W - 12);
			const int Ty = std::clamp(static_cast<int>(Real_Head_Screen[1]) - 14, 4, Height - 20);
			Ui.Label(Real_Tag, Tx + 1, Ty + 1, {8, 12, 20, 220}, 1);
			Ui.Label(Real_Tag, Tx, Ty, {120, 245, 155, 255}, 1);
		}
	}
}

void Visuals_Draw_Overlays()
{
	if (Interface_Event_Log.Integer == 0 && Interface_Indicators.Integer == 0 && Interface_Fake_Clone_Visual.Integer == 0)
	{
		return;
	}

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;
	if (Global_Variables == nullptr)
	{
		return;
	}

	using Get_Screen_Size_Type = __int32(__cdecl*)(__int32* Width, __int32* Height);
	__int32 Width = 0;
	__int32 Height = 0;
	Get_Screen_Size_Type(605442480)(&Width, &Height);
	if (Width <= 0 || Height <= 0)
	{
		return;
	}

	const Midnight::Canvas Ui;
	if (!Ui.Surface)
	{
		return;
	}

	if (Interface_Event_Log.Integer != 0)
	{
		Visuals_Draw_Event_Log(Ui, Width, Global_Variables->Real_Time);
	}

	void* Local_Player = *(void**)607867332;
	if (Interface_Fake_Clone_Visual.Integer != 0 && Local_Player != nullptr)
	{
		Visuals_Draw_Fake_Clone(Ui, Width, Height, Local_Player);
	}
	if (Interface_Indicators.Integer != 0 && Local_Player != nullptr)
	{
		Visuals_Draw_Indicators(Ui, Width, Height, Local_Player, *Global_Variables);
	}
}
