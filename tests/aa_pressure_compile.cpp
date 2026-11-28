#include "../src/anti_aim/Defense_Side.hpp"

constexpr bool Exposure_Bounds()
{
    for (int configured = 1; configured <= 21; ++configured)
        for (int current = 1; current <= configured; ++current)
            for (float speed : {0.f, 299.f, 300.f, 939.f, 940.f, 1300.f})
                for (unsigned int draw = 0; draw < 4; ++draw)
                {
                    const int cap = Defense_Exposure_Limit(current, configured, speed, .19f, true, false, true, draw);
                    if (cap < 1 || cap > configured) return false;
                    if (speed < 300.f && cap > current) return false;
                    if (Defense_Exposure_Limit(current, configured, speed, .19f, false, false, true, draw) != current) return false;
                    if (Defense_Exposure_Limit(current, configured, speed, .19f, true, true, true, draw) != current) return false;
                    if (Defense_Exposure_Limit(current, configured, speed, .05f, true, false, true, draw) != current) return false;
                }
    return true;
}
static_assert(Exposure_Bounds(), "Respect explicit caps, active fake duck, low latency and quiet periods.");
static_assert(Defense_Exposure_Limit(7, 14, 2.f, .19f, true, false, true, 0) == 4);
static_assert(Defense_Exposure_Limit(7, 14, 2.f, .19f, true, false, true, 1) == 5);
static_assert(Defense_Exposure_Limit(4, 14, 1155.f, .19f, true, false, true, 1) == 5);
static_assert(Defense_Exposure_Limit(4, 14, 1155.f, .19f, true, false, false, 1) == 4);
static_assert(Defense_Exposure_Limit(9, 14, 1155.f, .19f, true, false, true, 1) == 9);

constexpr bool Configuration_Isolation()
{
    Defense_Configuration config;
    float settings[8] = {180.f, 180.f, 25.f, 65.f, 90.f, 1.f, 3.f, 10.f};
    if (config.Update(settings) || config.Epoch != 1 || config.Update(settings)) return false;
    settings[0] = 91.f;
    if (!config.Update(settings) || config.Epoch != 2 || config.Update(settings)) return false;
    settings[1] = -135.f;
    return config.Update(settings) && config.Epoch == 3;
}
static_assert(Configuration_Isolation(), "Pitch/yaw changes invalidate old feedback; unchanged settings preserve learning.");

constexpr bool Old_Context_Is_Excluded()
{
    Defense_History history;
    Defense_Context old, fresh;
    old.Time = 1.f; old.Anti_Aim = true; old.Condition = 3; old.Desync_Side = 1; old.Configuration = 1;
    fresh = old; fresh.Time = 1.125f; fresh.Configuration = 2;
    history.Record_Context(old); history.Record_Context(fresh);
    Defense_Side_Feedback feedback;
    feedback.Capture(history, 1.15f, 2);
    return feedback.Configuration == 2 && feedback.Known > 0.f && feedback.Known < .5f
        && feedback.Weight[3][1] == feedback.Known;
}
static_assert(Old_Context_Is_Excluded(), "Delayed old-configuration packets keep their mass unknown.");

constexpr bool Body_Risk_Does_Not_Change_Aim_Policy()
{
    Defense_Side_Learner side;
    Defense_Side_Feedback feedback;
    feedback.Weight[3][1] = 1.f;
    side.Observe(1, feedback, false, false, 27);
    return side.Results[1][3][1].Risk > 0.f && side.Results[1][3][1].Risk < 1.f
        && side.Results[1][3][1].Heads == 0.f;
}
static_assert(Body_Risk_Does_Not_Change_Aim_Policy(), "Body contact contributes bounded defensive cost without becoming a head hit.");
