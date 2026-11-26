#include "../src/prediction/Heading_Filter.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    Heading_Filter filter = {};
    filter.Update(179.f, 0.f);
    // Reference values from the Python filter, with variable sample intervals
    // and a crossing from +179 to -179.5 degrees.
    const float times[] = {0.016f, 0.037f, 0.052f, 0.075f};
    const float samples[] = {-179.5f, -178.f, -176.f, -174.f};
    const float angles[] = {179.730866f, -178.679565f, -176.912738f, -174.405648f};
    const float speeds[] = {7.557786f, 26.360189f, 46.967111f, 69.305825f};
    for (int index = 0; index < 4; ++index)
    {
        assert(filter.Update(samples[index], times[index]));
        assert(std::fabs(filter.Angle - angles[index]) < 0.002f);
        assert(std::fabs(filter.Speed - speeds[index]) < 0.01f);
    }
    float angle = filter.Angle;
    float speed = filter.Speed;
    filter.Update(-173.f, 0.075f);
    assert(filter.Angle == angle && filter.Speed == speed);
    filter.Update(20.f, 0.09f);
    assert(filter.Angle == 20.f && filter.Speed == 0.f);
    filter.Update(30.f, 1.f);
    assert(filter.Angle == 30.f && filter.Speed == 0.f);
    filter.Update(40.f, 0.1f);
    assert(filter.Angle == 40.f && filter.Speed == 0.f);
    filter.Reset();
    filter.Update(90.f, 0.11f);
    assert(filter.Angle == 90.f && filter.Samples == 1);
    assert(!filter.Update(std::nanf(""), 0.12f));
    assert(filter.Samples == 0);
    std::puts("Heading filter Python parity and lifecycle checks passed");
}
