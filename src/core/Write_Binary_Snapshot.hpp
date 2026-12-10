#pragma once

#include <Windows.h>
#include <cwchar>

inline bool Write_Binary_Snapshot(const wchar_t* Path, const void* Header, DWORD Header_Size,
    const void* Data, DWORD Data_Size)
{
    // Reject unsupported input before calling CRT routines whose invalid-parameter
    // handler can terminate the process. Existing callers use MAX_PATH buffers.
    if (!Path || wcsnlen_s(Path, MAX_PATH) == MAX_PATH
        || (Header_Size && !Header) || (Data_Size && !Data)) return false;
    const wchar_t* Separator = std::wcsrchr(Path, L'\\');
    if (!Separator) return false;

    const size_t Directory_Length = static_cast<size_t>(Separator - Path) + 1;
    if (Directory_Length >= MAX_PATH) return false;

    wchar_t Directory[MAX_PATH];
    if (wcsncpy_s(Directory, Path, Directory_Length) != 0) return false;

    wchar_t Pending[MAX_PATH];
    if (!GetTempFileNameW(Directory, L"cwr", 0, Pending)) return false;

    HANDLE File = CreateFileW(Pending, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (File == INVALID_HANDLE_VALUE)
    {
        DeleteFileW(Pending);
        return false;
    }

    DWORD Written = 0;
    const bool Saved = WriteFile(File, Header, Header_Size, &Written, nullptr) && Written == Header_Size
        && WriteFile(File, Data, Data_Size, &Written, nullptr) && Written == Data_Size
        && FlushFileBuffers(File);
    const bool Closed = CloseHandle(File) != 0;

    // Keep the previous snapshot available until the complete new one is on disk.
    if (Saved && Closed && MoveFileExW(Pending, Path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        return true;
    }

    DeleteFileW(Pending);
    return false;
}
