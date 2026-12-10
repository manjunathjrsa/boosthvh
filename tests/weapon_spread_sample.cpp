#include "../src/aim/Weapon_Spread.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    Weapon_Spread_Sample command;
    int reads=0;
    auto read=[&] {++reads;return .125f;};
    for(int point=0;point<100;++point) assert(command.Get(true,read)==.125f);
    assert(reads==1);
    Weapon_Spread_Sample next_command;
    assert(next_command.Get(true,read)==.125f && reads==2);
    for(int point=0;point<5;++point) command.Get(false,read);
    assert(reads==7); // Rollback preserves per-call sampling.
    Weapon_Spread_Sample recovering;
    int attempts=0;
    auto retry=[&] {return ++attempts==1 ? -1.f : 0.f;};
    assert(recovering.Get(true,retry)==-1.f && !recovering.Known);
    assert(recovering.Get(true,retry)==0.f && recovering.Known);
    assert(recovering.Get(true,retry)==0.f && attempts==2); // Zero is valid spread.
    std::puts("Spread sampling: one read per aim command, invalid retry, zero spread and legacy mode passed");
}
