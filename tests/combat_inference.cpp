#include "../src/aim/Combat_Inference.hpp"
#include "../src/aim/Penetration_Math.hpp"
#include "../src/prediction/Animation_Snapshot.hpp"
#include <cassert>
#include <cstdio>
#include <array>
using namespace Combat_Inference;

int main() {
    unsigned checks = 0;
    for (int count = 1; count <= 8; ++count) for (int primary = 0; primary < count; ++primary)
        for (int best = -1; best < count; ++best) for (int probe = 0; probe < count; ++probe) {
            unsigned mask = Candidate_Mask(count, primary, best, probe, false), bits = 0;
            for (int c = 0; c < count; ++c) bits += (mask >> c) & 1u;
            assert(mask & (1u << primary)); assert(bits <= 3); assert(!(mask >> count));
            assert(Candidate_Mask(count, primary, best, probe, true) == (1u << count) - 1u); ++checks;
        }
    Pose_Belief belief;
    signed char differential[8] = {1,2,0,-1,-1,-1,-1,-1};
    assert(!belief.Contact(90, 0, differential, 8, 0, 1));
    assert(!belief.Contact(90, 0, differential, 8, 7, 1));
    assert(belief.Factor(90, 0, 0, 1) == 1.f);
    assert(belief.Contact(90, 0, differential, 8, 2, 2));
    assert(belief.Factor(90, 0, 1, 2) > belief.Factor(90, 0, 0, 2));
    assert(belief.Factor(-90, 0, 1, 2) == 1.f); // pitch evidence must not leak
    assert(belief.Factor(90, 1, 1, 2) == 1.f); // nor between motion/choke contexts
    assert(belief.Factor(90, 0, 3, 2) == 1.f); // unknown candidate stays unknown
    assert(belief.Factor(90, 0, 1, 33) == 1.f); // stale belief becomes prior
    assert(belief.Factor(90, 0, 1, 0) == 1.f); // clock rewind also invalidates evidence
    signed char identical[3] = {1,1,1};
    assert(!belief.Contact(90, 0, identical, 3, 1, 3));
    for (int i = 0; i < 100; ++i) belief.Contact(90, 0, differential, 8, 2, 3.f+i*.1f);
    assert(belief.Factor(90, 0, 1, 13) < 2.02f); // bounded confidence
    Yaw_Track rotating, alternating;
    for (int i = 0; i < 24; ++i) { rotating.Observe(i*35.f, i*.05f); alternating.Observe(i%2 ? 60.f : 0.f, i*.05f); }
    assert(rotating.Error[2] < rotating.Error[1]);
    assert(alternating.Error[1] < alternating.Error[2]);
    rotating.Observe(20, 5); assert(rotating.Count == 1); // discontinuity reset
    assert(Record_Rank(0,false,0,0,16,.25f) > Record_Rank(3,true,1,1,0,.9f));
    assert(Record_Rank(3,true,1,1,0,.9f) > Record_Rank(1,false,0,0,10,.25f));
    assert(Record_Rank(2,true,1,1,0,.9f) > Record_Rank(2,true,.35f,1,0,.9f));
    assert(Shot_Utility(200,30,1,1,0,false) == Shot_Utility(30,30,1,1,0,false));
    assert(Shot_Utility(70,100,.9f,1,0,false) > Shot_Utility(120,100,.1f,.2f,2,true));
    // Independent adversaries favor opposing arms. Pure best-average selection
    // would take a catastrophic 100-damage risk; minimax takes the balanced arm.
    float risk[4][5] = {{0,0,0,0,100}, {30,30,30,30,30}, {90,90,90,90,90}, {31,31,31,31,31}};
    int choices[4]{}; unsigned rng = 12345;
    for (int i = 0; i < 4096; ++i) { rng = rng * 1664525u + 1013904223u; ++choices[Robust_Action(risk,rng,1)]; }
    assert(!choices[0] && !choices[2] && choices[1] > 500 && choices[3] > 500);
    // Hand-calculated legacy damage/armor reference values, including two walls.
    assert(Penetration_Math::Falloff(100,.5f,500) == 50.f);
    assert(Penetration_Math::Falloff(Penetration_Math::Falloff(100,.5f,500),.5f,1000) == 12.5f);
    assert(Penetration_Math::Armor(100,1.5f,100,true) == 75.f);
    assert(Penetration_Math::Armor(100,1.f,10,true) == 80.f);
    assert(Penetration_Math::Armor(100,1.f,100,false) == 100.f);
    float pen, damage; Penetration_Math::Material('W',pen,damage); assert(pen==1.f && damage==.6f);
    Penetration_Math::Material('C',pen,damage); assert(pen==.4f && damage==.25f);
    assert(Penetration_Math::Trusted(140,2500,true));
    assert(!Penetration_Math::Trusted(140,2500,false));
    assert(!Penetration_Math::Known(0));
    assert(Penetration_Math::Material_Trusted('F',true,false)); // flesh is the target, not an unknown wall
    assert(!Penetration_Math::Material_Trusted('F',false,false));
    assert(Penetration_Math::Material_Trusted(0,false,true));
    Penetration_Math::Command_Trace_Cache<int, 2> cache;
    float from[3] = {0,0,0}, to[3] = {100,0,0}; int result = -1, prop = 0;
    cache.Store(from,to,nullptr,10); assert(cache.Find(from,to,nullptr,result) && result == 10);
    assert(!cache.Find(from,to,&prop,result)); // reverse trace with a different excluded prop
    to[1] = .001f; assert(!cache.Find(from,to,nullptr,result)); to[1] = 0;
    cache.Reset(); assert(!cache.Find(from,to,nullptr,result)); // door state cannot cross a command
    cache.Store(from,to,&prop,20); assert(cache.Find(from,to,&prop,result) && result == 20);
    // Memory fixture exercises the same runtime snapshot guard, early return,
    // and order independence, with unrelated entity bytes kept intact.
    alignas(16) std::array<unsigned char, 4200> entity{};
    alignas(16) std::array<unsigned char, 128> state{};
    float* poses = (float*)(entity.data()+0x518);
    for (int i = 0; i < 24; ++i) poses[i] = i*.01f;
    *(float*)(state.data()+64) = 72.f; entity[0x700] = 123;
    const auto original = entity;
    auto run = [&]() {
        Animation_Pose_Snapshot snapshot(entity.data(),state.data());
        poses[0] += 2; *(float*)(state.data()+64) = -90;
        snapshot.Restore(); assert(poses[0] == 0 && *(float*)(state.data()+64)==72.f);
        poses[0] += 5; snapshot.Restore(); poses[0] += 2; assert(poses[0] == 2);
        *(int*)(entity.data()+0x634) = 99; *(float*)(entity.data()+4124) = -90;
        return; // destructor must undo the final candidate as well
    };
    run(); assert(entity == original); assert(*(float*)(state.data()+64)==72.f);
    printf("PASS combat inference: %u exhaustive candidate cases, 4096 adversarial draws, pose isolation, record/shot ranking, native damage fixtures, snapshot restoration\n", checks);
}
