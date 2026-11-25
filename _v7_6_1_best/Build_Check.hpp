// Build check (forty-fifth round). Every address this project patches is hardcoded for one CS:S v34 client build:
// engine.dll at 0x20000000 and client.dll at 0x24000000, the rest by RVA. On any other build (or another Source game
// that also runs as hl2.exe) the patches would write into unrelated code and the game would crash at a random later
// point. Before patching, each module the patches touch is compared with the build they were made for (link
// timestamp and image size from its PE header, and the load address where the addresses are absolute). If anything
// differs nothing is patched and the reason is shown.
//
// The values come from C:\Program Files (x86)\Counter-Strike Source (see Game_Memory_Map.md, section 1).

struct Build_Check_Module_Structure
{
	const wchar_t* Name;

	// 0: may load anywhere (the code addresses it by GetModuleHandle + RVA)

	unsigned __int32 Base;

	unsigned __int32 Time_Stamp;

	unsigned __int32 Size;
};

constexpr Build_Check_Module_Structure Build_Check_Modules[] =
{
	{ L"engine.dll", 0x20000000, 0x4B1867FC, 0x5EF000 },

	{ L"client.dll", 0x24000000, 0x4A9590E7, 0x479000 },

	{ L"MaterialSystem.dll", 0, 0x473A5955, 0xB5000 },

	{ L"vaudio_speex.dll", 0, 0x4570D5C6, 0x27000 }
};

bool Build_Check_Shift_Compatible()
{
    struct Signature { unsigned int Address; unsigned char Bytes[6]; };
    const Signature signatures[] = {
        {537142544, {0x64,0xa1,0x00,0x00,0x00,0x00}},
        {537919008, {0x8b,0x54,0x24,0x04,0x8b,0xc2}},
        {538164112, {0x8b,0x44,0x24,0x04,0x8b,0x54}},
        {604533440, {0x8b,0x0d,0x08,0xd4,0x39,0x24}}
    };
    for (const auto& signature : signatures)
        if (memcmp(reinterpret_cast<const void*>(signature.Address), signature.Bytes, 6) != 0) return false;
    return true;
}

// 1: this is the build the addresses were made for. 0: Problem says why not.

__int8 Build_Check(wchar_t* Problem, unsigned __int32 Problem_Size)
{
	for (const Build_Check_Module_Structure& Module : Build_Check_Modules)
	{
		HMODULE Handle = GetModuleHandleW(Module.Name);

		// vaudio_speex.dll is loaded on demand (voice); Entry_Point.cpp loads it itself before patching it

		if (Handle == nullptr && wcscmp(Module.Name, L"vaudio_speex.dll") == 0)
		{
			Handle = LoadLibraryW(Module.Name);
		}

		if (Handle == nullptr)
		{
			swprintf(Problem, Problem_Size, L"%ls is not loaded. Load COMPITATOR WARE once the game has reached the main menu.", Module.Name);

			return 0;
		}

		IMAGE_DOS_HEADER* Dos_Header = (IMAGE_DOS_HEADER*)Handle;

		IMAGE_NT_HEADERS32* Headers = (IMAGE_NT_HEADERS32*)((unsigned __int32)Handle + Dos_Header->e_lfanew);

		if (Dos_Header->e_magic != IMAGE_DOS_SIGNATURE || Headers->Signature != IMAGE_NT_SIGNATURE)
		{
			swprintf(Problem, Problem_Size, L"%ls has no valid PE header.", Module.Name);

			return 0;
		}

		if (Headers->FileHeader.TimeDateStamp != Module.Time_Stamp || Headers->OptionalHeader.SizeOfImage != Module.Size)
		{
			swprintf(Problem, Problem_Size, L"%ls is a different build (timestamp 0x%08X, size 0x%X; expected 0x%08X, 0x%X). COMPITATOR WARE only works with the Counter-Strike: Source v34 client it was made for.", Module.Name, (unsigned __int32)Headers->FileHeader.TimeDateStamp, (unsigned __int32)Headers->OptionalHeader.SizeOfImage, Module.Time_Stamp, Module.Size);

			return 0;
		}

		if (Module.Base != 0 && (unsigned __int32)Handle != Module.Base)
		{
			swprintf(Problem, Problem_Size, L"%ls was loaded at 0x%08X instead of 0x%08X (relocated), so the hardcoded addresses don't apply.", Module.Name, (unsigned __int32)Handle, Module.Base);

			return 0;
		}
	}

	return 1;
}

// Injector side (Entry_Point.cpp, outside the game): hl2.exe is shared by every Source game, so a process only counts
// as Counter-Strike: Source if cstrike\bin\client.dll sits next to its hl2.exe

__int8 Build_Check_Is_Counter_Strike_Source(void* Process)
{
	wchar_t Path[MAX_PATH];

	DWORD Size = MAX_PATH;

	if (QueryFullProcessImageNameW(Process, 0, Path, &Size) == 0)
	{
		return 0;
	}

	wchar_t* Separator = wcsrchr(Path, L'\\');

	if (Separator == nullptr)
	{
		return 0;
	}

	Separator[1] = 0;

	if (wcsncat_s(Path, MAX_PATH, L"cstrike\\bin\\client.dll", _TRUNCATE) != 0)
	{
		return 0;
	}

	return GetFileAttributesW(Path) != INVALID_FILE_ATTRIBUTES;
}
