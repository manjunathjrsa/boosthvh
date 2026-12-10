#include "../src/core/Write_Binary_Snapshot.hpp"
#include <cassert>
#include <cstdio>
#include <string>

void Check_Snapshot(const wchar_t* Path, int Expected_Header, int Expected_Data)
{
    HANDLE File = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(File != INVALID_HANDLE_VALUE);
    int Values[2]{};
    DWORD Read = 0;
    assert(GetFileSize(File, nullptr) == sizeof(Values));
    assert(ReadFile(File, Values, sizeof(Values), &Read, nullptr) && Read == sizeof(Values));
    assert(CloseHandle(File));
    assert(Values[0] == Expected_Header && Values[1] == Expected_Data);
}

int main()
{
    wchar_t Directory[MAX_PATH];
    DWORD Length = GetTempPathW(MAX_PATH, Directory);
    assert(Length > 0 && Length < MAX_PATH);
    wchar_t Path[MAX_PATH];
    assert(GetTempFileNameW(Directory, L"cwt", 0, Path));

    const int Header = 1;
    const int Old_Data = 42;
    const int New_Data = 43;
    assert(!Write_Binary_Snapshot(nullptr, &Header, sizeof(Header), &Old_Data, sizeof(Old_Data)));
    assert(!Write_Binary_Snapshot(L"", &Header, sizeof(Header), &Old_Data, sizeof(Old_Data)));
    assert(!Write_Binary_Snapshot(L"relative.bin", &Header, sizeof(Header), &Old_Data, sizeof(Old_Data)));
    const std::wstring long_path = L"C:\\" + std::wstring(MAX_PATH, L'a') + L"\\snapshot.bin";
    assert(!Write_Binary_Snapshot(long_path.c_str(), &Header, sizeof(Header), &Old_Data, sizeof(Old_Data)));
    assert(!Write_Binary_Snapshot(Path, nullptr, sizeof(Header), &Old_Data, sizeof(Old_Data)));
    assert(!Write_Binary_Snapshot(Path, &Header, sizeof(Header), nullptr, sizeof(Old_Data)));
    assert(Write_Binary_Snapshot(Path, &Header, sizeof(Header), &Old_Data, sizeof(Old_Data)));
    Check_Snapshot(Path, Header, Old_Data);

    HANDLE Lock = CreateFileW(Path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    assert(Lock != INVALID_HANDLE_VALUE);
    assert(!Write_Binary_Snapshot(Path, &Header, sizeof(Header), &New_Data, sizeof(New_Data)));
    Check_Snapshot(Path, Header, Old_Data);
    assert(CloseHandle(Lock));

    assert(Write_Binary_Snapshot(Path, &Header, sizeof(Header), &New_Data, sizeof(New_Data)));
    Check_Snapshot(Path, Header, New_Data);
    assert(DeleteFileW(Path));
    std::puts("binary_snapshot: replacement and failed-save recovery passed");
}
