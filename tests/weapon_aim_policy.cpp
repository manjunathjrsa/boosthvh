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
    Weapon_Aim_Result strict;
    Check(!Weapon_Aim_Resolver_Success(true,true,false) && !Weapon_Aim_Resolver_Success(true,false,false),
        "intersection cannot memorize a non-head result as head resolver success");
    Check(Weapon_Aim_Resolver_Success(true,true,true) && Weapon_Aim_Resolver_Success(true,false,true),
        "a confirmed head result remains resolver evidence");
    Check(Weapon_Aim_Resolver_Success(false,true,false),"legacy intersection behavior stays explicit outside head-only mode");
    strict.Observe(false,80.f,false,true,true);
    Check(strict.Head_Shots==1.f && strict.Head_Damage==0.f && strict.Head_Misses==1,
        "a non-head kill is not head success or head damage credit");
    strict.Observe(false,25.f,false,false,true);
    Check(strict.Head_Misses==2 && strict.Head_Damage==0.f,"a body contact retains head failure history");
    strict.Observe(false,100.f,true,true,true);
    Check(strict.Head_Damage==100.f && strict.Head_Misses==0,"confirmed head success receives credit");
    strict.Observe(true,100.f,false,true,true);
    Check(strict.Body_Shots==0.f && strict.Body_Damage==0.f,"head-only policy cannot train a body fallback");
    cache.Reset();
    Check(cache.Find(1, 2)->Body_Shots == 0.f, "server reset clears weapon learning");
    std::puts("Weapon/body aim policy regressions passed");
}
