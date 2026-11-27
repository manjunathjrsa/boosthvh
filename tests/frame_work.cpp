#include "../src/core/Frame_Work.hpp"
#include <cassert>
#include <cstdio>

int main() {
    Frame_Work_Budget frame;
    frame.Begin(1, 1, 100.);
    assert(!frame.Exhausted(101.9));
    frame.Begin(1, 1, 101.); assert(frame.Exhausted(102.)); // no End(): the open command stays charged
    frame.Begin(2, 1, 102.); assert(!frame.Exhausted(102.));
    frame.Begin(2, 2, 105.); assert(!frame.Exhausted(105.));
    frame.Begin(2, 2, 1.); assert(!frame.Exhausted(1.)); // rewind

    // v7.6.32: native engine time between catch-up commands is not charged.
    // 0.4 ms of hook work, 3 ms of native packets/prediction, then the second
    // command of the same frame still has 1.6 ms of optional budget.
    Frame_Work_Budget catch_up;
    catch_up.Begin(7, 1, 10.); catch_up.End(10.5);
    catch_up.Begin(7, 1, 13.5);
    assert(!catch_up.Exhausted(13.5) && !catch_up.Exhausted(14.9));
    assert(catch_up.Exhausted(15.1));
    catch_up.End(15.25);
    catch_up.Begin(7, 1, 20.); assert(catch_up.Exhausted(20.)); // a catch-up command cannot restart the budget
    catch_up.End(20.25);
    assert(catch_up.Exhausted(25.)); // outside a command the spent budget remains spent
    catch_up.Begin(8, 1, 21.); assert(!catch_up.Exhausted(22.75) && catch_up.Exhausted(23.25)); // next frame
    catch_up.End(21.5); catch_up.End(30.); // a second End() charges nothing
    catch_up.Begin(8, 1, 40.); assert(!catch_up.Exhausted(41.25) && catch_up.Exhausted(41.75));

    int order[8];
    for (unsigned mask = 1; mask < 256; ++mask) for (int primary = 0; primary < 8; ++primary) {
        if (!(mask & (1u << primary))) continue;
        const int count = Combat_Bone_Order(mask,8,primary,7,order);
        assert(order[0] == primary);
        unsigned seen = 0;
        for (int i = 0; i < count; ++i) { assert(!(seen & (1u << order[i]))); seen |= 1u << order[i]; }
        assert(seen == mask);
    }
    // A slow first native call consumes the frame. The required pose survives;
    // optional poses remain unknown. Strict coverage never claims partial data.
    double work = 0.; unsigned built = 0;
    const int selected[] = {4, 0, 7};
    for (int i = 0; i < 3; ++i) {
        if (!Combat_Bone_Build_Allowed(i,false,work >= 2.)) break;
        built |= 1u << selected[i]; work += 3.2;
    }
    assert(built == (1u << 4));
    for (int i = 0; i < 8; ++i) assert(Combat_Bone_Build_Allowed(i,true,true));

    static Combat_Bone_Cache<> cache;
    static float bones[128][3][4]{}, output[128][3][4]{};
    Combat_Bone_Key key; key.Entity = 123; key.State = 456; key.Generation = 1; key.Session = 1;
    key.Poses[0] = .4f; key.Eye[0] = 90.f; bones[0][0][3] = 42.f;
    assert(!cache.Find(key,output)); cache.Store(key,bones); bones[0][0][3] = 99.f;
    assert(cache.Find(key,output) && output[0][0][3] == 42.f); // owned copy, not native mutable cache
    auto changed = key; ++changed.Generation; assert(!cache.Find(changed,output));
    changed = key; ++changed.Session; assert(!cache.Find(changed,output));
    changed = key; ++changed.Epoch; assert(!cache.Find(changed,output));
    changed = key; ++changed.Revision; assert(!cache.Find(changed,output));
    changed = key; changed.Poses[0] += .01f; assert(!cache.Find(changed,output));
    changed = key; changed.Origin[1] += .01f; assert(!cache.Find(changed,output));
    changed = key; changed.Eye[0] = -90.f; assert(!cache.Find(changed,output));
    changed = key; changed.Feet = -45.f; assert(!cache.Find(changed,output));
    changed = key; changed.Simulation += .01f; assert(!cache.Find(changed,output));
    changed = key; ++changed.Sequence; assert(!cache.Find(changed,output));
    changed = key; changed.Time += .01f; assert(!cache.Find(changed,output));
    changed = key; changed.Frame_Time += .01f; assert(!cache.Find(changed,output));

    // Controlled command workload: maintenance builds 3 poses; the ready scan
    // requests those poses again. Cache reduces native-call requests 6 -> 3.
    unsigned old_calls = 0, native_calls = 0;
    for (unsigned command = 2; command < 1002; ++command) {
        key.Generation = command;
        for (int pass = 0; pass < 2; ++pass) for (int pose = 0; pose < 3; ++pose) {
            key.Feet = pose * 45.f; key.Poses[0] = pose * .1f;
            ++old_calls;
            if (!cache.Find(key,output)) { ++native_calls; cache.Store(key,bones); }
        }
    }
    assert(old_calls == 6000 && native_calls == 3000);

    Visual_Work_Limiter visual;
    visual.Begin(1,1,10.); assert(visual.Take(10.)); assert(!visual.Take(10.));
    visual.Begin(1,1,10.01); assert(!visual.Take(10.01)); // second paint in same frame
    for (int i = 0; i < 4; ++i) assert(visual.Take_Trace(10.02));
    assert(!visual.Take_Trace(10.02));
    visual.Begin(2,1,11.); assert(!visual.Take(11.31)); assert(!visual.Take_Trace(11.31));
    visual.Begin(3,1,12.); assert(visual.Take(12.));
    assert(Visual_On_Screen(300,200,300,150,640,480));
    assert(Visual_On_Screen(-50,200,-50,150,640,480)); // partially visible model margin
    assert(!Visual_On_Screen(900,200,900,150,640,480));
    assert(!Visual_On_Screen(300,-300,300,-200,640,480));
    assert(!Visual_On_Screen(300,900,300,800,640,480));
    Visual_Player_Order rotation;
    int previous = -1, served[65]{};
    for (int tick = 0; tick < 128; ++tick) {
        rotation.Begin(64);
        for (int visit = 0; visit < 64; ++visit) {
            const int n = rotation.At(visit,64);
            if (n != 2 && n != 3) continue;
            assert(n != previous); previous = n; ++served[n]; rotation.Served(n,64); break;
        }
        rotation.End();
    }
    assert(served[2] == 64 && served[3] == 64); // sparse slots cannot starve
    std::printf("PASS frame workload: 6000 -> 3000 explicit build requests in controlled duplicate-pose fixture; 1024 candidate-order cases, partial/strict coverage, cache invalidation, catch-up deadlines, ESP limits and fairness\n");
}
