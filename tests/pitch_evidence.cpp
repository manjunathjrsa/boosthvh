#include "../src/aim/Combat_Angles.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>

int main()
{
    // Latest log: remembered 68 heads / 86 bodies prevented any pitch switch.
    float heads = 68.f, bodies = 86.f;
    assert(Pitch_Evidence_Bound(heads,bodies));
    assert(std::fabs(heads+bodies-8.f)<.00001f);
    assert(std::fabs(heads/bodies-68.f/86.f)<.00001f);
    int legacy = 0;
    while (86.f+legacy <= 3.f*68.f) ++legacy;
    int bounded = 0;
    do { ++bounded; } while (!Pitch_Evidence_Observe(heads,bodies,2,false) && bounded<200);
    assert(legacy==119 && bounded==5);
    std::printf("stored 68/86 fixture: legacy %d vs bounded %d consecutive qualified body results\n",legacy,bounded);

    // Ordinary cold starts retain the existing three-body evidence floor.
    heads=bodies=0.f;
    assert(!Pitch_Evidence_Observe(heads,bodies,2,false));
    assert(!Pitch_Evidence_Observe(heads,bodies,3,false));
    assert(Pitch_Evidence_Observe(heads,bodies,2,false));
    heads=bodies=0.f;
    for (int i=0;i<10000;++i)
    {
        assert(!Pitch_Evidence_Observe(heads,bodies,1,false));
        assert(heads+bodies<=8.00001f);
    }
    int failures=0;
    do { ++failures; } while (!Pitch_Evidence_Observe(heads,bodies,3,false) && failures<200);
    assert(failures==12); // A long successful session cannot veto adaptation forever.

    // Healthy alternating contacts and isolated failures must not force an arm change.
    heads=bodies=0.f;
    for(int i=0;i<500;++i)
    {
        assert(!Pitch_Evidence_Observe(heads,bodies,1,false));
        assert(!Pitch_Evidence_Observe(heads,bodies,2,false));
    }
    const float h=heads,b=bodies;
    for(int invalid: {0,4,7}) assert(!Pitch_Evidence_Observe(heads,bodies,invalid,true));
    assert(heads==h && bodies==b);

    // The optional legacy decay path remains usable without changing its thresholds.
    heads=bodies=0.f;
    assert(!Pitch_Evidence_Observe(heads,bodies,2,true));
    assert(!Pitch_Evidence_Observe(heads,bodies,2,true));
    assert(Pitch_Evidence_Observe(heads,bodies,2,true));

    heads=std::numeric_limits<float>::max();bodies=heads;
    assert(Pitch_Evidence_Bound(heads,bodies));
    assert(std::fabs(heads-4.f)<.00001f && std::fabs(bodies-4.f)<.00001f);
    volatile unsigned bits=0x7fc00000u;unsigned copy=bits;std::memcpy(&heads,&copy,sizeof(heads));bodies=3.f;
    assert(Pitch_Evidence_Bound(heads,bodies) && heads==0.f && bodies==0.f);
    heads=-1.f;bodies=1.f;
    assert(Pitch_Evidence_Bound(heads,bodies) && heads==0.f && bodies==0.f);
    std::puts("pitch_evidence: all checks passed");
}
