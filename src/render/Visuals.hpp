// ESP on enemies, drawn from Redirected_Draw_Crosshair (so while alive with a weapon):
// box (red when visible, yellow behind a wall), health bar (health from player_hurt), name, distance in meters,
// and a dot on the head as the resolver currently places it.
// World to screen: IVEngineClient::WorldToScreenMatrix, vtable index 38 of the engine client object the cheat already
// uses (engine.dll 0x203663B4, vtable 0x202E62B4; index 9 there is GetPlayerForUserID 0x20024660, called elsewhere).
// Surface (vgui ISurface, v34): +0x2C DrawSetColor, +0x30 DrawFilledRect, +0x38 DrawOutlinedRect, text +0x44..+0x58,
// +0x120 GetTextSize.

__int8 Visuals_World_To_Screen(float* Matrix, float* Point, __int32 Width, __int32 Height, float* Screen)
{
	float W = Matrix[12] * Point[0] + Matrix[13] * Point[1] + Matrix[14] * Point[2] + Matrix[15];

	if (W < 0.001f)
	{
		return 0;
	}

	Screen[0] = Width / 2.f + 0.5f * ((Matrix[0] * Point[0] + Matrix[1] * Point[1] + Matrix[2] * Point[2] + Matrix[3]) / W) * Width;

	Screen[1] = Height / 2.f - 0.5f * ((Matrix[4] * Point[0] + Matrix[5] * Point[1] + Matrix[6] * Point[2] + Matrix[7]) / W) * Height;

	return 1;
}

#include "../core/Frame_Work.hpp"
struct Visuals_Player_Sample {
    void* Entity = nullptr;
    unsigned int Session = 0, Epoch = 0;
    float Last_Seen = -1.f, Head_Time = -1.f, Visibility_Time = -1.f, Name_Time = -1.f;
    float Offset[3]{}, Visibility_Eye[3]{}, Visibility_Head[3]{};
    bool Have_Head = false, Visible = false;
    wchar_t Name[64]{};
};
Visuals_Player_Sample Visuals_Samples[65];
Visual_Work_Limiter Visuals_Work;
unsigned int Visuals_Bone_Builds = 0, Visuals_Head_Reused = 0, Visuals_Deferred = 0, Visuals_Culled = 0;

void Visuals_Draw_ESP_Players();

void Visuals_Draw_ESP()
{
	if (Interface_ESP.Integer == 0)
	{
		return;
	}

	double Perf_Start = Statistics_Perf_Now();

	Visuals_Draw_ESP_Players();

	Statistics_Perf_Add(Statistics_Perf_Visuals, Perf_Start);
}

void Visuals_Draw_ESP_Players()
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

	__int32 Width;

	__int32 Height;

	Get_Screen_Size_Type(605442480)(&Width, &Height);

	void* Surface = *(void**)608279384;

	auto Method = [&](unsigned __int32 Offset) -> unsigned __int32
	{
		return *(unsigned __int32*)Surface + Offset;
	};

	using Set_Color_Type = void(__thiscall**)(void* Surface, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha);

	using Rectangle_Type = void(__thiscall**)(void* Surface, __int32 X0, __int32 Y0, __int32 X1, __int32 Y1);

	using Set_Text_Font_Type = void(__thiscall**)(void* Surface, unsigned __int32 Font);

	using Set_Text_Color_Type = void(__thiscall**)(void* Surface, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha);

	using Set_Text_Position_Type = void(__thiscall**)(void* Surface, __int32 X, __int32 Y);

	using Print_Text_Type = void(__thiscall**)(void* Surface, const wchar_t* Text, __int32 Length, __int32 Draw_Type);

	using Get_Text_Size_Type = void(__thiscall**)(void* Surface, unsigned __int32 Font, const wchar_t* Text, __int32* Wide, __int32* Tall);

	unsigned __int32 Font = Surface_Font();

	auto Draw_Text = [&](const wchar_t* Text, __int32 Center_X, __int32 Y, __int32 Red, __int32 Green, __int32 Blue) -> void
	{
		__int32 Wide = 0;

		__int32 Tall = 0;

		(*Get_Text_Size_Type(Method(0x120)))(Surface, Font, Text, &Wide, &Tall);

		__int32 Length = (__int32)wcslen(Text);

		(*Set_Text_Font_Type(Method(0x44)))(Surface, Font);

		(*Set_Text_Color_Type(Method(0x4C)))(Surface, 0, 0, 0, 255);

		(*Set_Text_Position_Type(Method(0x50)))(Surface, Center_X - Wide / 2 + 1, Y + 1);

		(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);

		(*Set_Text_Color_Type(Method(0x4C)))(Surface, Red, Green, Blue, 255);

		(*Set_Text_Position_Type(Method(0x50)))(Surface, Center_X - Wide / 2, Y);

		(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);
	};

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	using Get_Eye_Position_Type = void(__thiscall*)(void* Entity, float* Eye_Position);

	float Eye_Position[3];

	Get_Eye_Position_Type(604058320)(Local_Player, Eye_Position);

	float* Local_Origin = (float*)((unsigned __int32)Local_Player + 668);

    const int Client_Count = std::clamp(Global_Variables->Maximum_Clients, 0, 64);
    static Visual_Player_Order Order;
    Order.Begin(Client_Count);
    const float Now = Global_Variables->Real_Time;
    Visuals_Work.Begin(Global_Variables->Frame_Count, V7_Session, Statistics_Perf_Now());
    for (int Visit = 0; Visit < Client_Count; ++Visit) {
        const int Number = Order.At(Visit, Client_Count);
		void* Entity = *(void**)((unsigned __int32)607973860 + ((Number - 4097) << 4));

		if (Entity != nullptr && Entity != Local_Player)
		{
			// Alive (+135), not dormant (+320), enemy (team +144): the same checks as the aimbot's target list

			if (*(__int8*)((unsigned __int32)Entity + 135) == 0 && *(__int8*)((unsigned __int32)Entity + 320) == 0)
			{
				if (*(__int32*)((unsigned __int32)Entity + 144) != *(__int32*)((unsigned __int32)Local_Player + 144))
				{
					float* Origin = (float*)((unsigned __int32)Entity + 668);

					float Head[3] = { Origin[0], Origin[1], Origin[2] + 64.f };

					// Players behind the camera are never drawn: skip them before SetupBones, which is the expensive part
					// (the engine has no cached bones for models it did not render this frame)

                    float Origin_Screen[2]{}, Head_Guess_Screen[2]{};
                    const bool Origin_In_Front = Visuals_World_To_Screen(Matrix, Origin, Width, Height, Origin_Screen) != 0;
                    const bool Head_In_Front = Visuals_World_To_Screen(Matrix, Head, Width, Height, Head_Guess_Screen) != 0;
                    if ((!Origin_In_Front && !Head_In_Front) || (Origin_In_Front && Head_In_Front
                        && !Visual_On_Screen(Origin_Screen[0], Origin_Screen[1], Head_Guess_Screen[0], Head_Guess_Screen[1], Width, Height))) {
                        ++Visuals_Culled; goto Next_Player_Label;
                    }
                    auto& Sample = Visuals_Samples[Number];
                    if (Sample.Entity != Entity || Sample.Session != V7_Session || Sample.Epoch != V7_Model_Epoch[Number]
                        || Now < Sample.Last_Seen || Now - Sample.Last_Seen > .25f) {
                        Sample = {}; Sample.Entity = Entity; Sample.Session = V7_Session;
                        Sample.Epoch = V7_Model_Epoch[Number];
                    }
                    Sample.Last_Seen = Now;
                    // Limit cosmetic refreshes to 30 Hz per player and one cold
                    // bone evaluation per frame; rotate traversal for fairness.
                    if (!Sample.Have_Head || Now - Sample.Head_Time >= 1.f / 30.f) {
                        if (Visuals_Work.Take(Statistics_Perf_Now())) {
                            Order.Served(Number, Client_Count);
                            Studio_Model_View Model;
                            using Setup_Type = __int8(__thiscall*)(void*, void*, int, int, float);
                            static float Bones[128][3][4];
                            ++Visuals_Bone_Builds;
                            if (Model.Read(Entity) && Model.Head >= 0 && Setup_Type(604209888)((void*)((unsigned int)Entity + 4),
                                Bones, 128, Studio_Bones_Hitbox, Global_Variables->Time)) {
                                float center[3];
                                for (int a = 0; a < 3; ++a) center[a] = (Model.Minimum(Model.Head)[a] + Model.Maximum(Model.Head)[a]) * .5f;
                                for (int a = 0; a < 3; ++a) {
                                    Sample.Offset[a] = Bones[Model.Head_Bone][a][3] - Origin[a];
                                    for (int k = 0; k < 3; ++k) Sample.Offset[a] += Bones[Model.Head_Bone][a][k] * center[k];
                                }
                                Sample.Have_Head = true;
                                Sample.Head_Time = Now; Sample.Epoch = V7_Model_Epoch[Number];
                            }
                        } else ++Visuals_Deferred;
                    }
                    const bool Has_Head = Sample.Have_Head && Now >= Sample.Head_Time && Now - Sample.Head_Time <= .15f;
                    if (Has_Head) {
                        for (int a = 0; a < 3; ++a) Head[a] = Origin[a] + Sample.Offset[a];
                        ++Visuals_Head_Reused;
                    }

					float Top[3] = { Origin[0], Origin[1], Head[2] + 9.f };

					float Top_Screen[2];

					float Bottom_Screen[2];

					if (Visuals_World_To_Screen(Matrix, Top, Width, Height, Top_Screen) == 1 && Visuals_World_To_Screen(Matrix, Origin, Width, Height, Bottom_Screen) == 1)
					{
						// Visible: nothing solid between my eyes and his head

                        float View_Delta = 0.f, Head_Delta = 0.f;
                        for (int a = 0; a < 3; ++a) {
                            View_Delta += (Eye_Position[a]-Sample.Visibility_Eye[a])*(Eye_Position[a]-Sample.Visibility_Eye[a]);
                            Head_Delta += (Head[a]-Sample.Visibility_Head[a])*(Head[a]-Sample.Visibility_Head[a]);
                        }
                        const bool Refresh_Visibility = Sample.Visibility_Time < 0.f || Now < Sample.Visibility_Time
                            || Now - Sample.Visibility_Time >= .05f || View_Delta > 16.f || Head_Delta > 16.f;
                        if (Refresh_Visibility && Visuals_Work.Take_Trace(Statistics_Perf_Now())) {
                            Autowall_Trace_Structure Trace;
                            Autowall_Trace_Line(Eye_Position, Head, Local_Player, &Trace);
                            Sample.Visible = Trace.Fraction > .97f || Trace.Entity == Entity;
                            Sample.Visibility_Time = Now;
                            __builtin_memcpy(Sample.Visibility_Eye, Eye_Position, sizeof(Sample.Visibility_Eye));
                            __builtin_memcpy(Sample.Visibility_Head, Head, sizeof(Sample.Visibility_Head));
                        }
                        const bool Visible = Sample.Visible && Now >= Sample.Visibility_Time && Now - Sample.Visibility_Time < .15f;

						__int32 Red = 255, Green = Visible == 1 ? 40 : 210, Blue = Visible == 1 ? 40 : 0;

						__int32 Box_Height = (__int32)(Bottom_Screen[1] - Top_Screen[1]);

						if (Box_Height < 4)
						{
							Box_Height = 4;
						}

						__int32 Box_Width = Box_Height / 2;

						__int32 X0 = (__int32)Bottom_Screen[0] - Box_Width / 2;

						__int32 Y0 = (__int32)Top_Screen[1];

						__int32 X1 = X0 + Box_Width;

						__int32 Y1 = Y0 + Box_Height;

						// Box with a black outline on both sides

						(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, 200);

						(*Rectangle_Type(Method(0x38)))(Surface, X0 - 1, Y0 - 1, X1 + 1, Y1 + 1);

						(*Rectangle_Type(Method(0x38)))(Surface, X0 + 1, Y0 + 1, X1 - 1, Y1 - 1);

						(*Set_Color_Type(Method(0x2C)))(Surface, Red, Green, Blue, 255);

						(*Rectangle_Type(Method(0x38)))(Surface, X0, Y0, X1, Y1);

						// Health bar on the left, green to red

						__int32 Health = Players_Data[Number].Health <= 0 ? 100 : min(Players_Data[Number].Health, 100);

						__int32 Bar_Height = Box_Height * Health / 100;

						(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, 200);

						(*Rectangle_Type(Method(0x30)))(Surface, X0 - 6, Y0 - 1, X0 - 2, Y1 + 1);

						(*Set_Color_Type(Method(0x2C)))(Surface, 255 - Health * 255 / 100, Health * 255 / 100, 0, 255);

						(*Rectangle_Type(Method(0x30)))(Surface, X0 - 5, Y1 - Bar_Height, X0 - 3, Y1);

						// Head dot (where the resolver puts the head)

						if (Has_Head == 1)
						{
							float Head_Screen[2];

							if (Visuals_World_To_Screen(Matrix, Head, Width, Height, Head_Screen) == 1)
							{
								(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, 255);

								(*Rectangle_Type(Method(0x30)))(Surface, (__int32)Head_Screen[0] - 2, (__int32)Head_Screen[1] - 2, (__int32)Head_Screen[0] + 3, (__int32)Head_Screen[1] + 3);

								(*Set_Color_Type(Method(0x2C)))(Surface, 255, 255, 255, 255);

								(*Rectangle_Type(Method(0x30)))(Surface, (__int32)Head_Screen[0] - 1, (__int32)Head_Screen[1] - 1, (__int32)Head_Screen[0] + 2, (__int32)Head_Screen[1] + 2);
							}
						}

						// Name above, health and distance below

                        if (Sample.Name_Time < 0.f || Now < Sample.Name_Time || Now - Sample.Name_Time >= .5f) {
                            char Name[132]; Statistics_Get_Name(Number, Name);
                            if (!MultiByteToWideChar(CP_UTF8, 0, Name, -1, Sample.Name, 64)) Sample.Name[0] = 0;
                            Sample.Name[63] = 0; Sample.Name_Time = Now;
                        }
                        Draw_Text(Sample.Name, (X0 + X1) / 2, Y0 - 16, 255, 255, 255);

						float Distance = __builtin_sqrtf(__builtin_powf(Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Origin[2] - Local_Origin[2], 2.f)) * 0.0254f;

						wchar_t Info[32];

						swprintf(Info, 32, L"%d hp  %.0fm", Health, Distance);

						Draw_Text(Info, (X0 + X1) / 2, Y1 + 3, 220, 220, 220);
					}
				}
			}
		}

        Next_Player_Label:;
    }
    Order.End();
    static float Next_Log = -100.f;
    if (Now >= Next_Log || Now < Next_Log - 11.f) {
        Statistics_Log("RENDER WORK -> ESP head builds %u cached draws %u | refreshes deferred %u offscreen players skipped %u | max 1 hitbox-bone refresh and 4 visibility traces per frame, .30 ms cooperative budget | cosmetic offsets only",
            Visuals_Bone_Builds, Visuals_Head_Reused, Visuals_Deferred, Visuals_Culled);
        Visuals_Bone_Builds = Visuals_Head_Reused = Visuals_Deferred = Visuals_Culled = 0;
        Next_Log = Now + 10.f;
    }
}
