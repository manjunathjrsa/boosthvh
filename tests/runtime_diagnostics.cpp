#include "../src/diagnostics/Runtime_Diagnostics.hpp"
#include <cassert>
#include <limits>
#include <cstdio>

int main()
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    assert(!Diagnostic_Finite(nan) && !Diagnostic_Finite(inf) && Diagnostic_Finite(0.));
    assert(Diagnostic_Prediction_Field("m_vecNetworkOrigin") == 1);
    assert(Diagnostic_Prediction_Field("m_vecVelocity") == 2);
    assert(Diagnostic_Prediction_Field("m_nTickBase") == 4);
    assert(Diagnostic_Prediction_Field("m_nMuzzleFlashParity") == 8);
    assert(Diagnostic_Prediction_Field("m_iHideHUD") == 8 && Diagnostic_Prediction_Field(nullptr) == 8);
    Diagnostic_CPU cpu;
    assert(!cpu.Observe(1000., 1000000, 500000, 1));
    assert(cpu.Observe(2000., 6000000, 3000000, 1));
    assert(cpu.Process_Percent == 50. && cpu.Thread_Percent == 25.);
    assert(!cpu.Observe(3000., 7000000, 500, 2)); // Another callback thread needs a new baseline.
    assert(!cpu.Observe(2000., 7000000, 500, 2)); // Clock rewind is not negative CPU usage.
    Diagnostic_Cadence arrival;
    for (double time : {1000., 1010., 1010., 1420.}) arrival.Observe(time);
    assert(arrival.Events == 4 && arrival.Intervals.Count == 3);
    assert(arrival.Bunched == 1 && arrival.Gaps_250ms == 1 && arrival.Intervals.Maximum == 410.);
    assert(arrival.Age(1500.) == 80. && arrival.Age(500.) == -1.);
    arrival.Observe(500.); arrival.Observe(nan);
    assert(arrival.Rewinds == 1 && arrival.Invalid == 1 && arrival.Intervals.Count == 3);

    Diagnostic_Frames frames;
    for (int tick = 0; tick < 6; ++tick) frames.Observe(100, 1., 60., true);
    assert(frames.Times.Count == 1 && frames.Spikes[1] == 1); // One slow render, six simulation ticks.
    assert(!frames.Observe(101, 1.1, nan, true));
    frames.Observe(101, 1.1, 10., true);
    frames.Observe(102, 1.2, 100., false);
    assert(frames.Times.Count == 3 && frames.Spikes[0] == 1 && frames.Invalid == 1);
    assert(frames.Tail().P95 == 100. && frames.Tail().P99 == 100.);
    frames.Clear_Window();
    assert(!frames.Observe(102, 1.2, 100., false)); // Window rollover must not resample the boundary frame.
    assert(frames.Observe(103, 1.3, 5., true));
    assert(frames.Observe(0, 0., 10., true) && frames.Discontinuity);
    assert(frames.Times.Count == 1 && frames.Spikes[0] == 0);
    for (int n = 1; n <= 3000; ++n) frames.Observe(n, n * .01, n <= 952 ? 500. : 5., true);
    assert(frames.Stored == Diagnostic_Frames::Capacity && frames.Tail().P99 == 5.);
    assert(frames.Times.Count == 3001 && frames.Times.Maximum == 500.); // Full-window max, tail percentile.

    Runtime_Diagnostic_State state;
    state.Sample_Latency(1000., .2, .05);
    state.Sample_Latency(1001., 1., 1.); // Command bursts must not overweight latency samples.
    state.Sample_Latency(1100., .25, .1);
    assert(state.Outgoing.Count == 2 && std::fabs(state.Outgoing.Mean - 225.) < 1e-8);
    assert(std::fabs(state.Incoming.Mean - 75.) < 1e-8 && std::fabs(state.Latency_Change.Mean - 50.) < 1e-8);
    state.Sample_Latency(1200., nan, .1); state.Sample_Latency(inf, .1, .1);
    assert(state.Invalid_Latency == 2 && state.Outgoing.Count == 2);

    float origin[3]{}, velocity[3] = {100.f, 0.f, 0.f};
    state.Observe_Player(1, 123, 1000., 1., origin, velocity, true, true);
    origin[0] = 10.f;
    state.Observe_Player(1, 123, 1100., 1.1, origin, velocity, true, false);
    assert(state.Velocity_Residual.Count == 1 && state.Velocity_Residual.Mean < 1e-8);
    origin[0] = 11.f;
    state.Observe_Player(1, 123, 1110., 1.1, origin, velocity, false, false);
    assert(state.Same_Time_Moves == 1 && state.Ground_Transitions == 1);
    state.Observe_Player(1, 123, 1120., .5, origin, velocity, false, false);
    assert(state.Simulation_Rewinds == 1 && state.Velocity_Residual.Count == 1);
    state.Observe_Player(1, 124, 1130., 2., origin, velocity, false, false);
    assert(state.Velocity_Residual.Count == 1); // Slot identity changed.
    state.Observe_Player(1, 124, 1140., 2.1, origin, velocity, false, true);
    assert(state.Velocity_Residual.Count == 1); // Respawn/fresh state.
    assert(state.Stale_Recent_Players(1500.) == 1 && state.Stale_Recent_Players(3000.) == 0);
    state.Observe_Player(65, 123, 1200., 1., origin, velocity, false, false);
    origin[0] = static_cast<float>(nan);
    state.Observe_Player(1, 124, 1200., 2.2, origin, velocity, false, false);
    assert(state.Invalid_Observations == 2 && state.Players[1].Received == 1140.);
    state.Snapshots.Observe(1000.);
    state.Clear_Window(); state.Snapshots.Observe(1400.);
    assert(state.Snapshots.Gaps_250ms == 1 && state.Snapshots.Events == 1);
    assert(state.Outgoing.Count == 0 && state.Invalid_Observations == 0 && state.Players[1].Known);
    state.Reset();
    assert(!state.Players[1].Known && !state.Snapshots.Known && !state.Latency_Known);
    std::puts("Passive diagnostics: duplicate frames, gaps, invalid clocks and slot lifetimes passed");
}
