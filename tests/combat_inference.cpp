#include "../src/aim/Combat_Inference.hpp"
#include "../src/aim/Penetration_Math.hpp"
#include "../src/prediction/Animation_Snapshot.hpp"
#include <cassert>
#include <cstdio>
#include <array>
using namespace Combat_Inference;

int main() {
    // A forecast translates the saved pose, not the current render pose.
    float eye[3]{0,5,64},source[3]{100,0,0},feet[3]{200,5,0},translated[3];
    assert(Forecast_Eye(eye,source,feet,translated));
    assert(translated[0]==-100&&translated[1]==0&&translated[2]==64);
    float first=0.f;
    const int group[2]{1,2};
    // The +X ray hits the saved head at x=98 (distance 198), but a torso
    // at x=90 wins. The same head-first primitive is mandatory in Try_Forecast.
    auto enter=[&](int box){return (box?90.f:98.f)-translated[0];};
    assert(!Combat_Head_First(2,[&](int box){return group[box];},enter,first));
    assert(Combat_Head_First(2,[&](int box){return group[box];},
        [&](int box){return box?-1.f:enter(box);},first)&&first==198.f);
    feet[1]=0;assert(Forecast_Eye(eye,source,feet,translated)&&translated[1]==5);
    float captured[3] = {100.f, 200.f, 50.f}, current[3] = {100.02f, 200.f, 50.f};
    assert(Prepared_View_Valid(captured,current,10.f,10.01f)); // stationary AA micro movement
    current[0] = 102.5f; assert(Prepared_View_Valid(captured,current,10.f,10.01f)); // walking 250 u/s
    current[0] = 107.5f; assert(Prepared_View_Valid(captured,current,10.f,10.03f));
    current[0] = 108.01f; assert(!Prepared_View_Valid(captured,current,10.f,10.03f));
    current[0]=106.f; current[1]=206.f; assert(!Prepared_View_Valid(captured,current,10.f,10.01f));
    current[1]=200.f;
    current[0] = 100.f;
    assert(!Prepared_View_Valid(captured,current,10.f,10.06f));
    assert(!Prepared_View_Valid(captured,current,10.f,9.99f));
    int old_reuses=0,new_reuses=0;
    for(int step=1;step<=3;++step) { current[0]=100.f+2.5f*step;
        old_reuses+=std::fabs(current[0]-captured[0])<=1.f;
        new_reuses+=Prepared_View_Valid(captured,current,10.f,10.f+.01f*step); }
    assert(old_reuses==0 && new_reuses==3);
    assert(Prepared_Utility(100,100,.7f,1,1,1,1,0,false)==Shot_Utility(100,100,.7f,1,0,false));
    const float refreshed=Prepared_Utility(5,80,1,1,1,2,1,2,true);
    assert(refreshed<0 && refreshed<Shot_Utility(40,80,1,1,0,false));
    assert(Prepared_Utility(100,10,1,1,.5f,1,1,0,false)==5.f); // current health and learned quality
    const float configured_min=Configured_Forecast_Minimum(.04f);
    for(float chance : {.056f,.101f,.065f,.116f,.146f}) assert(chance>=configured_min);
    assert(.036f<configured_min); // The user's explicit requirement remains.
    assert(Configured_Forecast_Minimum(.8f)==.8f && .745f<Configured_Forecast_Minimum(.8f));
    assert(Configured_Forecast_Minimum(-1.f)==0.f && Configured_Forecast_Minimum(2.f)==1.f);
    float range_eye[3]{0,0,0},range_point[3]{2500,0,0};
    assert(Forecast_Within_Weapon_Range(range_eye,range_point,8192.f)); // No old 1000-unit cutoff.
    range_point[0]=9000;assert(!Forecast_Within_Weapon_Range(range_eye,range_point,8192.f));
    range_point[0]=3;range_point[1]=4;assert(Forecast_Within_Weapon_Range(range_eye,range_point,5.f));
    assert(!Forecast_Within_Weapon_Range(range_eye,range_point,4.99f)&&!Forecast_Within_Weapon_Range(range_eye,range_point,0.f));
    // Saved record moves from newest to two-back, then is made unreachable by
    // a teleport or reset. The cache must not keep claiming it is current.
    int saved = 7, newest = 7, count = 1, break_at = -1;
    auto matches = [&](int age) { return (newest - age + 12) % 12 == saved; };
    auto breaks = [&](int age) { return age == break_at; };
    assert(History_Age(count,matches,breaks) == 0);
    newest = 9; count = 3; assert(History_Age(count,matches,breaks) == 2);
    break_at = 1; assert(History_Age(count,matches,breaks) == -1);
    break_at = 2; assert(History_Age(count,matches,breaks) == 2); // record at boundary is valid
    count = 0; assert(History_Age(count,matches,breaks) == -1);
    count = 12; newest = 6; saved = 11; break_at = -1; assert(History_Age(count,matches,breaks) == 7);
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
    assert(Resolver_Quality(.2f,.2f) == 1.f);
    assert(Resolver_Quality(.01f,.2f) == .25f);
    assert(Resolver_Quality(.9f,.2f) == 1.5f);
    assert(Resolver_Quality(.2f,.2f,1.f) < Resolver_Quality(.2f,.2f,0.f));
    assert(Resolver_Quality(.2f,.2f,0.f) == 1.f); // reservation expires without adding a learned failure
    // A geometrically attractive pose cannot keep winning after relevant
    // misses reduce its own contact-quality evidence.
    const float better_geometry = Shot_Utility(100,100,.6f,1,0,false);
    const float ordinary_geometry = Shot_Utility(100,100,.4f,.8f,0,false);
    assert(better_geometry > ordinary_geometry);
    assert(better_geometry * Resolver_Quality(.04f,.2f) < ordinary_geometry * Resolver_Quality(.2f,.2f));
    const float no_history = Defense_Evidence_Loss(15,0,0,0,.25f);
    assert(no_history == 15.f); // unknown empirical outcomes do not fabricate failures
    const float modeled_favorite = Defense_Evidence_Loss(5,40,20,64,.25f);
    const float observed_safer = Defense_Evidence_Loss(65,20,1,64,.25f);
    assert(observed_safer < modeled_favorite); // measured failures can overrule favorable approximate geometry
    // Independent adversaries favor opposing arms. Pure best-average selection
    // would take a catastrophic 100-damage risk; minimax takes the balanced arm.
    float risk[4][5] = {{0,0,0,0,100}, {30,30,30,30,30}, {90,90,90,90,90}, {31,31,31,31,31}};
    int choices[4]{}; unsigned rng = 12345;
    for (int i = 0; i < 4096; ++i) { rng = rng * 1664525u + 1013904223u; ++choices[Robust_Action(risk,rng,0)]; }
    assert(!choices[0] && !choices[2] && choices[1] > 500 && choices[3] > 500);
    for (int learned = 0; learned < 4; ++learned) {
        float flat[4][5] = {};
        for (int a = 0; a < 4; ++a) for (int m = 0; m < 5; ++m) flat[a][m] = 20.f + a * .1f;
        for (unsigned i = 0; i < 64; ++i) assert(Robust_Action(flat,i,learned) == learned);
    }
    assert(Robust_Action(risk,1,1) == 1); // learned action is already best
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
    // v7.6.33: the per-command world-trace cache was removed (it never repeated a ray); nothing to check here.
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
