#include "../src/anti_aim/Anti_Aim_Patterns.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>

void Check(bool ok, const char* reason)
{
    if (!ok) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}
int main()
{
    Anti_Aim_Patterns quarters;
    Anti_Aim_Pattern_Config quarter_config;
    quarter_config.Yaw_Mode = 5;
    quarter_config.Yaw_Range = 90.f;
    const float expected_quarters[] = {-90.f, -30.f, 30.f, 90.f};
    for (unsigned int i = 0; i < 8; ++i)
    {
        quarters.Update(i, 0, true, 0, quarter_config, 0u, 0u);
        Check(quarters.Yaw_Shift == expected_quarters[i % 4], "four-position cycle");
    }
    quarter_config.Yaw_Mode = 6;
    for (unsigned int i = 0; i < 4; ++i)
    {
        quarters.Update(i + 8, 0, true, 0, quarter_config, i, 0u);
        Check(quarters.Yaw_Shift == expected_quarters[i], "random quarter selection");
    }
    Check(Anti_Aim_Condition(false, true, 100.f) == 3, "air overrides duck");
    Check(Anti_Aim_Condition(true, true, 100.f) == 2, "duck overrides moving");
    Check(Anti_Aim_Condition(true, false, 100.f) == 1, "moving");
    Check(Anti_Aim_Condition(true, false, 0.f) == 0, "standing");
    for (int mode = 0; mode <= 9; ++mode)
    for (int desync = 0; desync <= 5; ++desync)
    {
        Anti_Aim_Patterns state;
        Anti_Aim_Pattern_Config config;
        config.Yaw_Mode = mode;
        config.Desync_Mode = desync;
        unsigned int command = 0xfffffff0u;
        for (int group = 0; group < 100; ++group)
        {
            state.Update(command++, 0, false, group % 4, config, group * 39012345u, group * 7612345u);
            float yaw = state.Yaw_Shift;
            float body = state.Desync(-90.f);
            Check(std::fabs(yaw) <= (mode == 4 ? 180.f : config.Yaw_Range), "bounded yaw");
            Check(body <= 0.f && body >= -90.f, "inherited negative side preserved");
            Check(state.Desync(90.f) >= 0.f, "inherited positive side preserved");
            Anti_Aim_Pattern_Config changed;
            changed.Yaw_Mode = 3; changed.Yaw_Range = 180.f;
            changed.Desync_Mode = 3; changed.Minimum_Desync = 0.f;
            for (int choked = 1; choked <= 14; ++choked)
            {
                state.Update(command++, choked, choked == 14, 3, changed, ~0u, 0u);
                Check(state.Yaw_Shift == yaw && state.Desync(-90.f) == body,
                    "pattern held through send despite config/condition changes");
            }
        }
        state.Reset();
        Check(state.Begins(77, 5), "shot/use reset begins fresh group");
    }
    Anti_Aim_Patterns state;
    Anti_Aim_Pattern_Config invalid;
    invalid.Yaw_Mode = 3; invalid.Yaw_Range = std::numeric_limits<float>::quiet_NaN();
    invalid.Desync_Mode = 2; invalid.Minimum_Desync = 95.f; invalid.Maximum_Desync = -5.f;
    state.Update(1, 0, false, 0, invalid, ~0u, 0u);
    Check(Combat_Angle_Finite(state.Yaw_Shift) && std::fabs(state.Yaw_Shift) <= 25.f, "NaN rejected with fast math");
    Check(state.Desync(90.f) >= 0.f && state.Desync(90.f) <= 90.f, "invalid bounds corrected");
    state.Update(8, 5, true, 0, Anti_Aim_Pattern_Config{}, 0u, 0u);
    Check(state.Yaw_Shift == 0.f && state.Desync(-70.f) == -70.f, "interrupted sequence returns to inherited behavior");
    state.Last_Choke_Guided = true;
    state.Reset(); Check(!state.Last_Choke_Guided, "reset clears actual guidance attribution");
    state.Update(20,0,false,0,Anti_Aim_Pattern_Config{},0,0);
    state.Last_Choke_Guided = true;
    state.Update(21,1,true,0,Anti_Aim_Pattern_Config{},0,0);
    Check(state.Last_Choke_Guided, "send retains the last actual choked-command guidance");
    state.Update(22,0,false,0,Anti_Aim_Pattern_Config{},0,0);
    Check(!state.Last_Choke_Guided, "new group cannot inherit the previous guide flag");
    std::puts("PASS: 6000 packet groups, 60 pattern combinations, wrap, bounds, resets and fast-math invalid inputs");
}
