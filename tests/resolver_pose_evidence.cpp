#include "../src/aim/Resolver_Pose_Evidence.hpp"
#include <cstdio>
#include <cstdlib>

void Check(bool ok, const char* name)
{
    if (!ok) { std::printf("FAIL %s\n", name); std::exit(1); }
}

int main()
{
    Resolver_Pose_Evidence evidence;
    Check(Resolver_Pose_Evidence::Same_Pose(90.f, 45.f), "same-band results can update the live resolver");
    Check(!Resolver_Pose_Evidence::Same_Pose(-90.f, 90.f), "late opposite-pitch outcomes cannot promote a live angle");
    Check(!Resolver_Pose_Evidence::Same_Pose(20.f, 21.f) && !Resolver_Pose_Evidence::Same_Pose(-20.f, -21.f), "neutral and tilted bands stay separate");
    for (int shot = 0; shot < 6; ++shot) evidence.Observe(90.f, 0, 1, true);
    const float down = evidence.Mean(90.f, 0, 1, .25f);
    for (int shot = 0; shot < 6; ++shot) evidence.Observe(-90.f, 0, 1, false);
    Check(down == evidence.Mean(90.f, 0, 1, .25f), "failed up-pitch trial preserves down-pitch evidence");
    Check(evidence.Mean(-90.f, 0, 1, .25f) < .1f && down > .8f, "pose outcomes separate");
    Check(evidence.Mean(0.f, 0, 1, .25f) == .25f, "neutral pose starts from prior");
    Check(evidence.Mean(90.f, 1, 1, .25f) == .25f, "choke and movement contexts stay separate");
    Check(evidence.Mean(-90.f, 0, 7, .25f) == .25f, "new eighth yaw starts from prior");
    for (int shot = 0; shot < 40; ++shot) evidence.Observe(90.f, 0, 1, false);
    Check(evidence.Mean(90.f, 0, 1, .25f) < .15f, "recent failures outweigh old head outcomes");
    evidence.Reset();
    Check(evidence.Mean(90.f, 0, 1, .25f) == .25f, "opponent and angle-list resets clear pose data");
    Check(Resolver_Angles_Prefix_Compatible("0, 90, 45, -90, 135", "0, 90, 45, -90, 135, -45, -135, 180"), "five-angle memory survives extension to eight");
    Check(Resolver_Angles_Prefix_Compatible("0, 90", "0, 90"), "unchanged list compatible");
    Check(!Resolver_Angles_Prefix_Compatible("0, 90", "0, 900"), "partial angle token rejected");
    Check(!Resolver_Angles_Prefix_Compatible("0, 90", "90, 0"), "reordered list rejected");
    Check(!Resolver_Angles_Prefix_Compatible("0, 90, 45", "0, 90"), "shorter list rejected");
    Check(!Resolver_Angles_Prefix_Compatible("", "0, 90"), "empty list rejected");
    std::puts("PASS pitch-conditioned yaw feedback, recency, eight-angle coverage and memory compatibility");
}
