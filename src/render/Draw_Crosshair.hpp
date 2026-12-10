void Redirected_Draw_Crosshair()
{
	*(__int32*)608051340 = 0;

	// Crosshair: four arms with a gap and a center dot, each with a 1 pixel dark outline so it reads on any background.
	// When the aimbot fires (Crosshair_Shot_Time, set in Copy_Command) it flashes the menu's blue and the gap kicks open,
	// then settles back over 0.2 s.

	using Get_Screen_Size_Type = __int32(__cdecl*)(__int32* Width, __int32* Height);

	__int32 Screen_Width;

	__int32 Screen_Height;

	Get_Screen_Size_Type(605442480)(&Screen_Width, &Screen_Height);

	Screen_Width /= 2;

	Screen_Height /= 2;

	{
		void* Surface = *(void**)608279384;

		using Set_Color_Type = void(__thiscall**)(void* Surface, unsigned __int8 Red, unsigned __int8 Green, unsigned __int8 Blue, unsigned __int8 Alpha);

		using Fill_Type = void(__thiscall**)(void* Surface, __int32 X0, __int32 Y0, __int32 X1, __int32 Y1);

		float Shot_Age = (*(Global_Variables_Structure**)607726732)->Real_Time - Crosshair_Shot_Time;

		float Kick = Crosshair_Shot_Time != 0.f && Shot_Age >= 0.f && Shot_Age < 0.2f ? 1.f - Shot_Age / 0.2f : 0.f;

		__int32 Gap = 4 + (__int32)(Kick * 5.f);

		constexpr __int32 Length = 7;

		constexpr __int32 Thickness = 2;

		unsigned __int8 Red = (unsigned __int8)(235 + (91 - 235) * Kick);

		unsigned __int8 Green = (unsigned __int8)(240 + (124 - 240) * Kick);

		unsigned __int8 Blue = (unsigned __int8)(255 + (240 - 255) * Kick);

		auto Box = [&](__int32 X0, __int32 Y0, __int32 X1, __int32 Y1) -> void
		{
			(*Set_Color_Type(*(unsigned __int32*)Surface + 44))(Surface, 10, 12, 18, 200);

			(*Fill_Type(*(unsigned __int32*)Surface + 48))(Surface, X0 - 1, Y0 - 1, X1 + 1, Y1 + 1);

			(*Set_Color_Type(*(unsigned __int32*)Surface + 44))(Surface, Red, Green, Blue, 255);

			(*Fill_Type(*(unsigned __int32*)Surface + 48))(Surface, X0, Y0, X1, Y1);
		};

		__int32 X = Screen_Width;

		__int32 Y = Screen_Height;

		__int32 Half = Thickness / 2;

		Box(X - Gap - Length, Y - Half, X - Gap, Y - Half + Thickness);

		Box(X + Gap + 1, Y - Half, X + Gap + 1 + Length, Y - Half + Thickness);

		Box(X - Half, Y - Gap - Length, X - Half + Thickness, Y - Gap);

		Box(X - Half, Y + Gap + 1, X - Half + Thickness, Y + Gap + 1 + Length);

		Box(X - Half, Y - Half, X - Half + Thickness, Y - Half + Thickness);
	}

	Hit_Marker_Draw(Screen_Width, Screen_Height);

	// Only when the global paint hook could not be installed (Paint_Traverse.hpp draws them otherwise)

	if (Menu_Paint_Hooked == 0)
	{
		Visuals_Draw_ESP();

		Visuals_Draw_Overlays();

		Menu_Draw_Hud();

		Menu_Draw();
	}
}
