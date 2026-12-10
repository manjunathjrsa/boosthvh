#include "../src/aim/Combat_Delivery.hpp"
#include "../src/aim/Backtrack_Window.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    Combat_Command_Timing timing;
    timing.Valid = true; timing.Server_Clock = true; timing.Interval = .01f;
    timing.Outgoing = .19f; timing.Interpolation = .004f; timing.Execution_Time = 100.2f;
    assert(timing.Record_Tick(100.004f) == 10000);
    const int old_joint_round = static_cast<int>(.5f + (100.004f + timing.Interpolation) / timing.Interval);
    assert(old_joint_round == 10001 && timing.Record_Valid(100.004f));
    assert(!timing.Record_Valid(98.f) && !timing.Record_Valid(101.f));
    for (float interval : {.01f, 1.f / 64.f})
        for (int sim_part = 0; sim_part < 20; ++sim_part)
            for (int interp_part = 0; interp_part < 20; ++interp_part)
            {
                timing.Interval = interval; timing.Interpolation = interp_part * interval / 10.f;
                const float sim = (10000.f + sim_part / 20.f) * interval;
                const int native_sim = static_cast<int>(.5f + sim / interval);
                const int native_lerp = static_cast<int>(.5f + timing.Interpolation / interval);
                assert(timing.Record_Tick(sim) - native_lerp == native_sim);
            }
    timing.Interval = 0.f; assert(!timing.Record_Valid(100.f) && timing.Record_Tick(100.f) == INT_MIN);
    timing.Interval = .01f; assert(timing.Record_Tick(1e30f) == INT_MIN);
    volatile unsigned incoming = 0x7fc00000u; const unsigned bits = incoming;
    std::memcpy(&timing.Execution_Time, &bits, sizeof(bits)); assert(!timing.Record_Valid(100.f));

    float times[12]; bool compatible[12], breaks[12]{};
    for (int i = 0; i < 12; ++i) { times[i] = 10.f - i * .02f; compatible[i] = true; }
    auto valid = [](float time) { return time >= 9.7f && time <= 10.f; };
    Backtrack_Record_Window window;
    window.Build(times, compatible, breaks, 12, false, times[6], valid);
    assert(window.Count == 4 && window.Ages[0] == 0 && window.Ages[1] == 1 && window.Ages[2] == 6);
    for (int i = 0; i < window.Count; ++i)
        for (int j = 0; j < i; ++j) assert(window.Ages[i] != window.Ages[j]);

    // Before the fix, age-zero points consumed all eight world probes.
    int sorted_ages[64];
    for (int i = 0; i < 64; ++i) sorted_ages[i] = window.Ages[i / 16];
    Backtrack_Probe_Order probes;
    probes.Build(sorted_ages, 64, window);
    assert(probes.Count == 8 && probes.Indices[0] == 0 && probes.Indices[1] == 16);
    assert(probes.Indices[2] == 32 && probes.Indices[3] == 48);
    bool old_clear = false, new_clear = false;
    for (int i = 0; i < 8; ++i)
    { old_clear |= sorted_ages[i] != 0; new_clear |= sorted_ages[probes.Indices[i]] != 0; }
    assert(!old_clear && new_clear);

    breaks[3] = true;
    window.Build(times, compatible, breaks, 12, false, times[6], valid);
    for (int i = 0; i < window.Count; ++i) assert(window.Ages[i] <= 3);
    window.Build(times, compatible, breaks, 12, true, times[6], valid);
    assert(window.Count == 1 && window.Ages[0] == 0);
    compatible[0] = false;
    window.Build(times, compatible, breaks, 12, true, times[6], valid);
    assert(window.Count == 0); // Newest-only recovery cannot silently use an older pose.
    breaks[0] = true;
    window.Build(times, compatible, breaks, 12, false, times[6], valid);
    assert(window.Count == 0);
    // Option order is a strict weak ordering over ties (std::sort requirement). Equal score and clearance, ages 0-2,
    // points 0-3: irreflexive, asymmetric, transitive, and "neither before the other" is transitive.
    struct Option { float Score, Clearance; int Age, Point; };
    Option options[24];
    int option_count = 0;
    for (int age = 0; age < 3; ++age)
        for (int point = 0; point < 4; ++point)
            for (float clearance : {.5f, 1.f})
                options[option_count++] = {1.f, clearance, age, point};
    auto before = [](const Option& x, const Option& y)
    { return Backtrack_Option_Before(x.Score, x.Clearance, x.Age, x.Point, y.Score, y.Clearance, y.Age, y.Point, true); };
    auto equivalent = [&](const Option& x, const Option& y) { return !before(x, y) && !before(y, x); };
    for (const Option& a : options)
    {
        assert(!before(a, a));
        for (const Option& b : options)
        {
            assert(!(before(a, b) && before(b, a)));
            for (const Option& c : options)
            {
                if (before(a, b) && before(b, c)) assert(before(a, c));
                if (equivalent(a, b) && equivalent(b, c)) assert(equivalent(a, c));
            }
        }
    }
    // Before the fix: point order only within one record, every cross-record tie "equal". A(age 0, point 0) and
    // C(age 0, point 3) were ordered, yet both equal to B(age 1, point 5).
    auto old_before = [](const Option& x, const Option& y)
    {
        if (x.Score != y.Score) return x.Score > y.Score;
        if (x.Clearance != y.Clearance) return x.Clearance > y.Clearance;
        if (x.Age == y.Age) return x.Point < y.Point;
        return false;
    };
    const Option a{1.f, 1.f, 0, 0}, b{1.f, 1.f, 1, 5}, c{1.f, 1.f, 0, 3};
    assert(!old_before(a, b) && !old_before(b, a) && !old_before(b, c) && !old_before(c, b) && old_before(a, c));
    assert(before(a, c) && before(a, b) && before(c, b));
    // Without the head point search only the score orders, as before
    assert(!Backtrack_Option_Before(1.f, 1.f, 0, 0, 1.f, .5f, 1, 3, false));
    assert(Backtrack_Option_Before(2.f, 0.f, 3, 3, 1.f, 1.f, 0, 0, false));

    std::puts("Backtrack passed: server tick subtraction, high-ping shortlist, break barriers, fair bounded probes and strict option order");
}
