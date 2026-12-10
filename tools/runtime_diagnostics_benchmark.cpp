// Standalone synthetic overhead probe; it neither loads nor calls the game.
#include "../src/diagnostics/Runtime_Diagnostics.hpp"
#include <Windows.h>
#include <cstdio>

static volatile double Sink;
__declspec(noinline) double Run(unsigned int count, bool enabled)
{
    Runtime_Diagnostic_State state;
    Diagnostic_Frames frames;
    LARGE_INTEGER frequency, start, end, stamp{};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    double checksum = 0.;
    for (unsigned int n = 0; n < count; ++n)
    {
        const double now = 1000. + n * 10.;
        const int slot = n % 32 + 1;
        float origin[3] = {static_cast<float>(n), 0.f, 0.f};
        float velocity[3] = {100.f, 0.f, 0.f};
        checksum += origin[0] * .000001 + slot;
        if (enabled)
        {
            // Account for timestamp queries at snapshot, send, latency and entity hooks.
            QueryPerformanceCounter(&stamp);
            state.Snapshots.Observe(now);
            QueryPerformanceCounter(&stamp);
            state.Send_Calls.Observe(now);
            QueryPerformanceCounter(&stamp);
            state.Sample_Latency(now, .18 + (n % 5) * .001, .04);
            QueryPerformanceCounter(&stamp);
            state.Observe_Player(slot, slot, now, now / 1000., origin, velocity, true, n < 32);
            frames.Observe(n / 2, now / 1000., 8., true);
        }
    }
    QueryPerformanceCounter(&end);
    Sink = checksum + state.Velocity_Residual.Mean + frames.Times.Mean + stamp.QuadPart * 0.;
    return (end.QuadPart - start.QuadPart) * 1e9 / frequency.QuadPart / count;
}

int main()
{
    constexpr unsigned int count = 1000000;
    double baseline = 0., measured = 0.;
    Run(10000, true);
    for (int round = 0; round < 5; ++round)
    {
        baseline += Run(count, false);
        measured += Run(count, true);
    }
    Diagnostic_Frames frames;
    for (unsigned int n = 0; n < frames.Capacity; ++n) frames.Observe(n, n, 5. + n % 30, true);
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency); QueryPerformanceCounter(&start);
    for (int n = 0; n < 1000; ++n) Sink = frames.Tail().P95;
    QueryPerformanceCounter(&end);
    std::printf("{\"synthetic\":true,\"iterations_per_round\":%u,\"rounds\":5,\"baseline_ns_per_combined_sample\":%.3f,\"diagnostic_ns_per_combined_sample\":%.3f,\"added_ns\":%.3f,\"percentile_report_us\":%.3f,\"runtime_state_bytes\":%zu,\"frame_state_bytes\":%zu}\n",
        count, baseline / 5., measured / 5., (measured - baseline) / 5.,
        (end.QuadPart - start.QuadPart) * 1000. / frequency.QuadPart,
        sizeof(Runtime_Diagnostic_State), sizeof(Diagnostic_Frames));
}
