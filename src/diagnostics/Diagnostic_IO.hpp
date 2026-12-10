#pragma once
#include <Windows.h>
#include <cstdio>

inline bool Diagnostic_Write_And_Flush(FILE* file, const void* data, size_t size)
{
    if (!file || (size && !data)) return false;
    const bool written = !size || std::fwrite(data, 1, size, file) == size;
    const bool flushed = std::fflush(file) == 0;
    return written && flushed && !std::ferror(file);
}

// Both the producer and the reporting thread use interlocked accesses. A reset
// racing with publication cannot overwrite a newer, larger value with a smaller one.
inline void Diagnostic_Publish_Max(volatile LONG& value, LONG sample)
{
    LONG previous = InterlockedCompareExchange(&value, 0, 0);
    while (sample > previous)
    {
        const LONG seen = InterlockedCompareExchange(&value, sample, previous);
        if (seen == previous) break;
        previous = seen;
    }
}
