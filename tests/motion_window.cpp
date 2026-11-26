#include "../src/prediction/Motion_Window.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    Motion_Window window = {};
    float velocity[2];
    assert(!window.Estimate(velocity));
    for (int tick = 0; tick < 50; ++tick)
    {
        float time = tick * 0.01f;
        float position[3] = {time * 200.f, time * -50.f, 0.f};
        window.Add(position, time);
    }
    assert(window.Estimate(velocity));
    assert(std::fabs(velocity[0] - 200.f) < 0.01f);
    assert(std::fabs(velocity[1] + 50.f) < 0.01f);
    float position[3] = {};
    window.Add(position, 0.1f);
    assert(!window.Estimate(velocity)); // Rewound clock cannot reuse old samples.
    window.Add(position, 1.f);
    assert(!window.Estimate(velocity)); // Missing updates start a fresh window.
    window.Reset();
    assert(!window.Estimate(velocity));
    std::puts("Motion window regression passed");
}
