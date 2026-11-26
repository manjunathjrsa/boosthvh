#include "../src/aim/Weapon_Aim_Policy.hpp"
#include <cstdio>
#include <cstdlib>
void Check(bool value, const char* reason)
{
    if (!value) { std::printf("FAIL: %s\n", reason); std::exit(1); }
}
int main()
{
    static Weapon_Aim_Cache cache;
    auto* scout = cache.Find(1, 2);
    auto* deagle = cache.Find(2, 2);
    auto* ak = cache.Find(3, 2);
    Check(scout && deagle && ak && scout != deagle && ak != scout, "independent weapon learning");
    for (int mode = 0; mode <= 3; ++mode)
        Check(!Weapon_Aim_Body(true, mode, 100, 2, *scout), "head-only overrides every body policy");
    Check(!Weapon_Aim_Body(false, 0, 100, 2, *scout), "allowing body damage does not force body aim");
    Check(Weapon_Aim_Body(false, 1, 0, 2, *scout), "explicit body mode");
    Check(!Weapon_Aim_Body(false, 3, 0, 2, *scout), "adaptive starts with head prior");
    scout->Observe(false, 0.f, false, false);
    scout->Observe(false, 20.f, false, false);
    Check(scout->Head_Misses == 2, "head aimed body contact is not a head success");
    Check(Weapon_Aim_Body(false, 2, scout->Head_Misses, 2, *scout), "body fallback after head failures");
    scout->Observe(true, 60.f, false, false);
    Check(scout->Head_Misses == 2, "body contact does not oscillate back to failed head policy");
    Check(Weapon_Aim_Body(false, 3, 0, 2, *scout), "adaptive uses registered damage");
    Check(!Weapon_Aim_Body(false, 3, 0, 2, *deagle), "scout outcomes cannot change deagle preference");
    Check(ak->Head_Misses == 0, "scout failures cannot change AK fallback threshold");
    Check(cache.Find(1, 3)->Head_Shots == 0.f, "opponent isolation");
    scout->Observe(true, 80.f, false, true);
    Check(scout->Head_Misses == 0, "kill resets head retry");
    for (int i = 0; i < 100; ++i) ak->Observe(false, 100.f, true, false);
    Check(ak->Head_Shots <= 30.f, "history remains responsive");
    Check(!cache.Find(0, 2) && !cache.Find(1, 65), "invalid identity rejected");
    cache.Reset();
    Check(cache.Find(1, 2)->Body_Shots == 0.f, "server reset clears weapon learning");
    std::puts("Weapon/body aim policy regressions passed");
}
