#include "../src/diagnostics/Diagnostic_IO.hpp"
#include <cassert>
#include <thread>
#include <vector>

int main()
{
    assert(!Diagnostic_Write_And_Flush(nullptr, "x", 1));
    FILE* good = std::tmpfile();
    assert(good);
    assert(!Diagnostic_Write_And_Flush(good, nullptr, 1));
    assert(Diagnostic_Write_And_Flush(good, "abc", 3));
    std::rewind(good);
    char value[4]{};
    assert(std::fread(value, 1, 3, good) == 3 && value[0] == 'a' && value[2] == 'c');
    std::fclose(good);
    FILE* readonly = std::fopen(__FILE__, "r");
    assert(readonly);
    assert(!Diagnostic_Write_And_Flush(readonly, "x", 1));
    assert(std::ferror(readonly));
    std::fclose(readonly);

    volatile LONG maximum = 0;
    std::vector<std::thread> writers;
    for (int i = 1; i <= 4; ++i)
        writers.emplace_back([&, i] { for (int n = 1; n <= 10000; ++n) Diagnostic_Publish_Max(maximum, n * i); });
    for (auto& writer : writers) writer.join();
    assert(InterlockedExchange(&maximum, 0) == 40000);
    Diagnostic_Publish_Max(maximum, 7);
    Diagnostic_Publish_Max(maximum, 2);
    assert(InterlockedExchange(&maximum, 0) == 7);
    std::puts("Diagnostic IO failure and concurrent maximum reporting passed");
}
