// Hit marker and damage numbers next to the crosshair (drawn from Redirected_Draw_Crosshair).
// Hit_Marker 1: an X on my hits (white body, yellow head, red kill) and "-damage hitgroup (health left / KILL)"
// to the right of the crosshair, newest at the bottom, older ones stacked above. Hit_Marker 2: also the damage I take, in red, below it.
// Several events of one shot (shotgun pellets) are merged into one number.
// Surface methods (vgui ISurface, v34): +0x2C DrawSetColor(r, g, b, a), +0x3C DrawLine, +0x4C DrawSetTextColor(r, g, b, a),
// +0x44 DrawSetTextFont, +0x50 DrawSetTextPos, +0x58 DrawPrintText, +0x100 CreateFont, +0x104 SetFontGlyphSet, +0x120 GetTextSize.

// Verdana bold 13, antialiased (0x10), shared with the ESP (Visuals.hpp); shadows are drawn by hand

unsigned __int32 Surface_Font()
{
	static unsigned __int32 Font;

	if (Font == 0)
	{
		void* Surface = *(void**)608279384;

		using Create_Font_Type = unsigned __int32(__thiscall**)(void* Surface);

		using Set_Font_Glyph_Set_Type = __int8(__thiscall**)(void* Surface, unsigned __int32 Font, const char* Name, __int32 Tall, __int32 Weight, __int32 Blur, __int32 Scanlines, __int32 Flags);

		Font = (*Create_Font_Type(*(unsigned __int32*)Surface + 0x100))(Surface);

		(*Set_Font_Glyph_Set_Type(*(unsigned __int32*)Surface + 0x104))(Surface, Font, "Verdana", 13, 700, 0, 0, 0x10);
	}

	return Font;
}

struct Hit_Marker_Structure
{
	float Time;

	__int8 Taken;

	__int32 Player;

	__int32 Damage;

	__int32 Hitgroup;

	__int32 Health;

	__int8 Killed;
};

Hit_Marker_Structure Hit_Markers[8];

__int32 Hit_Marker_Number;

float Hit_Marker_Cross_Time;

void Hit_Marker_Add(__int8 Taken, __int32 Player, __int32 Damage, __int32 Hitgroup, __int32 Health)
{
	// The event log has its own switch and merges pellets itself
	Visuals_Log_Hit(Taken, Player, Damage, Hitgroup, Health);

	if (Interface_Hit_Marker.Integer == 0)
	{
		return;
	}

	float Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

	constexpr __int32 Count = sizeof(Hit_Markers) / sizeof(Hit_Markers[0]);

	// Same shot: the newest entry for the same player, same direction, arrived in the last 50 ms

	if (Hit_Marker_Number != 0)
	{
		Hit_Marker_Structure* Newest = &Hit_Markers[(Hit_Marker_Number - 1) % Count];

		if (Newest->Taken == Taken && Newest->Player == Player && Time - Newest->Time >= 0.f && Time - Newest->Time < 0.05f)
		{
			Newest->Damage += Damage;

			if (Hitgroup == 1)
			{
				Newest->Hitgroup = 1;
			}

			Newest->Health = Health;

			if (Taken == 0)
			{
				Hit_Marker_Cross_Time = Time;
			}

			return;
		}
	}

	Hit_Marker_Structure* Entry = &Hit_Markers[Hit_Marker_Number % Count];

	Entry->Time = Time;

	Entry->Taken = Taken;

	Entry->Player = Player;

	Entry->Damage = Damage;

	Entry->Hitgroup = Hitgroup;

	Entry->Health = Health;

	Entry->Killed = 0;

	Hit_Marker_Number += 1;

	if (Taken == 0)
	{
		Hit_Marker_Cross_Time = Time;
	}
}

void Hit_Marker_Kill(__int32 Player)
{
	Visuals_Log_Kill(Player);

	float Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

	constexpr __int32 Count = sizeof(Hit_Markers) / sizeof(Hit_Markers[0]);

	__int32 Number = 0;

	Traverse_Label:
	{
		if (Number != Count)
		{
			Hit_Marker_Structure* Entry = &Hit_Markers[Number];

			if (Entry->Taken == 0 && Entry->Player == Player && Time - Entry->Time >= 0.f && Time - Entry->Time < 0.1f)
			{
				Entry->Killed = 1;

				Entry->Health = 0;
			}

			Number += 1;

			goto Traverse_Label;
		}
	}
}

const wchar_t* Hit_Marker_Hitgroup_Name(__int32 Hitgroup)
{
	switch (Hitgroup)
	{
		case 1: return L"head";

		case 2: return L"chest";

		case 3: return L"stomach";

		case 4:

		case 5: return L"arm";

		case 6:

		case 7: return L"leg";

		default: return L"";
	}
}

void Hit_Marker_Draw(__int32 Center_X, __int32 Center_Y)
{
	if (Interface_Hit_Marker.Integer == 0)
	{
		return;
	}

	void* Surface = *(void**)608279384;

	using Set_Color_Type = void(__thiscall**)(void* Surface, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha);

	using Draw_Line_Type = void(__thiscall**)(void* Surface, __int32 From_X, __int32 From_Y, __int32 To_X, __int32 To_Y);

	using Set_Text_Font_Type = void(__thiscall**)(void* Surface, unsigned __int32 Font);

	using Set_Text_Color_Type = void(__thiscall**)(void* Surface, __int32 Red, __int32 Green, __int32 Blue, __int32 Alpha);

	using Set_Text_Position_Type = void(__thiscall**)(void* Surface, __int32 X, __int32 Y);

	using Print_Text_Type = void(__thiscall**)(void* Surface, const wchar_t* Text, __int32 Length, __int32 Draw_Type);

	auto Method = [&](unsigned __int32 Offset) -> unsigned __int32
	{
		return *(unsigned __int32*)Surface + Offset;
	};

	unsigned __int32 Font = Surface_Font();

	float Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

	float Duration = max(0.1f, Interface_Hit_Marker_Time.Floating_Point);

	constexpr __int32 Count = sizeof(Hit_Markers) / sizeof(Hit_Markers[0]);

	// The X: the newest of my hits, fading over half the duration

	float Cross_Age = Time - Hit_Marker_Cross_Time;

	if (Hit_Marker_Number != 0 && Cross_Age >= 0.f && Cross_Age < Duration / 2.f)
	{
		Hit_Marker_Structure* Newest = nullptr;

		__int32 Search = Hit_Marker_Number - 1;

		Find_Newest_Label:
		{
			if (Search >= 0 && Search > Hit_Marker_Number - 1 - Count)
			{
				Hit_Marker_Structure* Entry = &Hit_Markers[Search % Count];

				if (Entry->Taken == 0)
				{
					Newest = Entry;
				}
				else
				{
					Search -= 1;

					goto Find_Newest_Label;
				}
			}
		}

		if (Newest != nullptr)
		{
			__int32 Alpha = (__int32)(255.f * (1.f - Cross_Age / (Duration / 2.f)));

			__int32 Red = 255, Green = 255, Blue = 255;

			if (Newest->Hitgroup == 1)
			{
				Blue = 0;
			}

			if (Newest->Killed == 1)
			{
				Green = 40;

				Blue = 40;
			}

			// A kill draws a larger X

			__int32 Inner = 5;

			__int32 Outer = Newest->Killed == 1 ? 14 : 10;

			auto Draw_Cross = [&](__int32 Offset_X, __int32 Offset_Y) -> void
			{
				(*Draw_Line_Type(Method(0x3C)))(Surface, Center_X - Inner + Offset_X, Center_Y - Inner + Offset_Y, Center_X - Outer + Offset_X, Center_Y - Outer + Offset_Y);

				(*Draw_Line_Type(Method(0x3C)))(Surface, Center_X + Inner + Offset_X, Center_Y - Inner + Offset_Y, Center_X + Outer + Offset_X, Center_Y - Outer + Offset_Y);

				(*Draw_Line_Type(Method(0x3C)))(Surface, Center_X - Inner + Offset_X, Center_Y + Inner + Offset_Y, Center_X - Outer + Offset_X, Center_Y + Outer + Offset_Y);

				(*Draw_Line_Type(Method(0x3C)))(Surface, Center_X + Inner + Offset_X, Center_Y + Inner + Offset_Y, Center_X + Outer + Offset_X, Center_Y + Outer + Offset_Y);
			};

			(*Set_Color_Type(Method(0x2C)))(Surface, 0, 0, 0, Alpha);

			Draw_Cross(1, 1);

			(*Set_Color_Type(Method(0x2C)))(Surface, Red, Green, Blue, Alpha);

			Draw_Cross(0, 0);

			Draw_Cross(1, 0);
		}
	}

	// Damage numbers: mine rise to the right of the crosshair, the damage I take sinks below it

	(*Set_Text_Font_Type(Method(0x44)))(Surface, Font);

	__int32 Number = 0;

	Traverse_Label:
	{
		if (Number != Count)
		{
			Hit_Marker_Structure* Entry = &Hit_Markers[Number];

			float Age = Time - Entry->Time;

			if (Entry->Time != 0.f && Age >= 0.f && Age < Duration)
			{
				if (Entry->Taken == 0 || Interface_Hit_Marker.Integer == 2)
				{
					float Progress = Age / Duration;

					__int32 Alpha = (__int32)(255.f * (1.f - Progress * Progress));

					wchar_t Text[64];

					__int32 Red, Green, Blue, X, Y;

					// Stack: one line (14 px) per newer visible entry of the same kind, plus a slight drift

					__int32 Rank = 0;

					__int32 Other = 0;

					Rank_Label:
					{
						if (Other != Count)
						{
							Hit_Marker_Structure* Other_Entry = &Hit_Markers[Other];

							float Other_Age = Time - Other_Entry->Time;

							if (Other_Entry->Taken == Entry->Taken && Other_Entry->Time > Entry->Time && Other_Age >= 0.f && Other_Age < Duration)
							{
								Rank += 1;
							}

							Other += 1;

							goto Rank_Label;
						}
					}

					__int32 Shift = Rank * 14 + (__int32)(Progress * 8.f);

					if (Entry->Taken == 0)
					{
						if (Entry->Killed == 1)
						{
							swprintf(Text, 64, L"-%d %ls  KILL", Entry->Damage, Hit_Marker_Hitgroup_Name(Entry->Hitgroup));

							Red = 255, Green = 60, Blue = 60;
						}
						else
						{
							swprintf(Text, 64, L"-%d %ls  %d hp", Entry->Damage, Hit_Marker_Hitgroup_Name(Entry->Hitgroup), Entry->Health);

							Red = 255, Green = Entry->Hitgroup == 1 ? 220 : 255, Blue = Entry->Hitgroup == 1 ? 0 : 255;
						}

						X = Center_X + 20;

						Y = Center_Y - 22 - Shift;
					}
					else
					{
						swprintf(Text, 64, L"-%d %ls", Entry->Damage, Hit_Marker_Hitgroup_Name(Entry->Hitgroup));

						Red = 255, Green = 70, Blue = 70;

						X = Center_X + 20;

						Y = Center_Y + 10 + Shift;
					}

					__int32 Length = (__int32)wcslen(Text);

					(*Set_Text_Color_Type(Method(0x4C)))(Surface, 0, 0, 0, Alpha);

					(*Set_Text_Position_Type(Method(0x50)))(Surface, X + 1, Y + 1);

					(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);

					(*Set_Text_Color_Type(Method(0x4C)))(Surface, Red, Green, Blue, Alpha);

					(*Set_Text_Position_Type(Method(0x50)))(Surface, X, Y);

					(*Print_Text_Type(Method(0x58)))(Surface, Text, Length, 0);
				}
			}

			Number += 1;

			goto Traverse_Label;
		}
	}
}
