#include "../src/anti_aim/Fake_Clone.hpp"
#include "../src/render/Visuals_Overlay.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <set>

static void Check(bool Ok, const char* Reason)
{
    if (!Ok)
    {
        std::printf("FAIL: %s\n", Reason);
        std::exit(1);
    }
}

static float From_Bits(unsigned Value)
{
    volatile unsigned Bits = Value;
    unsigned Copy = Bits;
    float Result;
    std::memcpy(&Result, &Copy, sizeof(Result));
    return Result;
}

int main()
{
    // 1. 179.91 Dual-Pitch Mask: Up and Down look identical (+90 visible) to enemies while server flips 180 deg.
    const float Wire_Up = Fake_Clone_Wire_Pitch_Command(false);
    const float Wire_Down = Fake_Clone_Wire_Pitch_Command(true);
    Check(Wire_Up < 0.f && Compress_Angle_Signed(Wire_Up) < 0.f, "signed pitch keeps negative sign on Up");
    Check(std::fabs(Fake_Clone_Server_Pitch(Wire_Up) - (-90.f)) < 0.1f, "server resolves Wire_Up to -90 UP");
    Check(std::fabs(Fake_Clone_Server_Pitch(Wire_Down) - 90.f) < 0.1f, "server resolves Wire_Down to +90 DN");
    Check(std::fabs(Fake_Clone_Enemy_Visible_Pitch(Wire_Up) - 90.f) < 0.2f, "enemy client models Wire_Up as +90 clone");
    Check(std::fabs(Fake_Clone_Enemy_Visible_Pitch(Wire_Down) - 90.f) < 0.2f, "enemy client models Wire_Down as +90 clone");

    // 2. Hostile non-finite checks.
    const float Nan = From_Bits(0x7fc00000u);
    const float Inf = From_Bits(0x7f800000u);
    Check(Fake_Clone_Wrap_Yaw(Nan) == 0.f && Fake_Clone_Wrap_Yaw(Inf) == 0.f, "wrap rejects nonfinite yaw");
    Check(Fake_Clone_Server_Pitch(Nan) == 0.f && Fake_Clone_Enemy_Visible_Pitch(Inf) == 0.f, "pitch rejects nonfinite");

    // 3. Fakelag cap: slow speeds get short 3-6 cycles; fast speeds span randomized [7..14]; inverted limits stay safe.
    for (float Slow : { 0.f, 150.f, 350.f })
    {
        for (unsigned Rng = 0; Rng < 64; ++Rng)
        {
            const int Cap = Fake_Clone_Extrap_Fakelag_Cap(Slow, 2, 14, 7, true, true, Rng * 2654435761u);
            Check(Cap >= 3 && Cap <= 6, "slow clone uses short cycles so Pose_Break refreshes rapidly");
        }
    }
    int Min_Fast = 99, Max_Fast = -1;
    for (unsigned Rng = 0; Rng < 128; ++Rng)
    {
        const int Cap = Fake_Clone_Extrap_Fakelag_Cap(950.f, 2, 14, 7, true, true, Rng * 1664525u + 1013904223u);
        Check(Cap >= 7 && Cap <= 14, "fast clone stays inside [Lag_Min..Maximum]");
        if (Cap < Min_Fast) Min_Fast = Cap;
        if (Cap > Max_Fast) Max_Fast = Cap;
    }
    Check(Min_Fast == 7 && Max_Fast == 14, "fast clone spans full [7..14] randomization band");
    Check(Fake_Clone_Extrap_Fakelag_Cap(1000.f, 21, 1, 14, true, true, 123u) == 1, "hostile inverted min/max bounds remain clamped");

    // 4. Pitch/decoy defense learner adapts on any headshot regardless of speed and avoids static decoy angles.
    Fake_Clone_Defense_State Defense;
    Check(!Defense.Pitch_Down[2], "initially Up pitch before headshot");
    const bool Switched = Defense.Observe_Shot(2, false, -1.f, true, 2);
    Check(Switched && Defense.Pitch_Down[2] && Defense.Decoy_Side[2] == 1.f, "headshot flips decoy side and default pitch arm");
    int Down_Count = 0;
    for (unsigned i = 0; i < 400; ++i)
        Down_Count += Defense.Choose_Group_Pitch(2, 2, true, i * 0x9e3779b9u) ? 1 : 0;
    Check(Down_Count > 120 && Down_Count < 350, "aggressive pitch mode mixes both arms behind 179.91 mask");

    std::set<int> Distinct_Offsets;
    for (int g = 0; g < 16; ++g)
    {
        const float Offset = Defense.Choose_Decoy_Offset(2, 2, 135.f, true, static_cast<unsigned>(g * 17 + 3));
        Check(std::fabs(Offset) >= 60.f && std::fabs(Offset) <= 165.f, "decoy offset bounded");
        Distinct_Offsets.insert(static_cast<int>(Offset));
    }
    Check(Distinct_Offsets.size() >= 3, "decoy bearing uses diagonal exploration instead of static yaw");

    // 5. Third-person visual snapshot + 3D articulated clone skeleton geometry.
    Fake_Clone_Visual_State Vis;
    const float Sent_Origin[3] = { 0.f, 0.f, 0.f };
    const float Real_Origin[3] = { 96.f, 12.f, 0.f };
    Vis.Commit_Sent_Clone(Sent_Origin, -135.f, -135.f, Fake_Clone_Enemy_Visible_Pitch(Wire_Up), false);
    Vis.Update_Real(Real_Origin, 45.f, -45.f, Fake_Clone_Server_Pitch(Wire_Up), true, 9);
    Check(Vis.Valid && Vis.Clone_Origin_Valid, "visual state valid");
    Check(std::fabs(Vis.Desync_Gap - 180.f) < 0.01f, "feet desync gap captures 180 deg inversion");
    Check(Vis.Origin_Separation > 90.f, "origin separation reflects fakelag clone distance");

    Fake_Clone_Skeleton_3D Clone_Skel{}, Real_Skel{};
    Fake_Clone_Skeleton_3D::Build(Vis.Clone_Origin, Vis.Clone_Feet_Yaw, Vis.Clone_Eye_Yaw, Vis.Clone_Pitch, Vis.Clone_Duck, Clone_Skel);
    Fake_Clone_Skeleton_3D::Build(Vis.Real_Origin, Vis.Real_Feet_Yaw, Vis.Real_Eye_Yaw, Vis.Clone_Pitch, Vis.Real_Duck, Real_Skel);
    const float Dx = Real_Skel.Joints[3][0] - Clone_Skel.Joints[3][0];
    const float Dy = Real_Skel.Joints[3][1] - Clone_Skel.Joints[3][1];
    Check(std::sqrt(Dx * Dx + Dy * Dy) > 85.f, "3D clone and real heads cleanly separated");
    for (int j = 0; j < Fake_Clone_Skeleton_3D::Joint_Count; ++j)
        for (int a = 0; a < 3; ++a)
            Check(Combat_Angle_Finite(Clone_Skel.Joints[j][a]) && Combat_Angle_Finite(Real_Skel.Joints[j][a]), "joints finite");

    // 6. CLONE indicator appears when Clone_Active is true, preserves existing counts otherwise.
    Visuals_Indicator_Input Ind;
    Ind.Alive = true; Ind.Speed = 1000.f; Ind.Send_Distance = 88.f; Ind.Choked = 10; Ind.Ping_Milliseconds = 190.f;
    Check(Visuals_Build_Indicators(Ind).Count == 4, "default indicators unchanged without Clone_Active");
    Ind.Clone_Active = true; Ind.Clone_Desync_Gap = 90.f; Ind.Clone_Origin_Separation = 88.f; Ind.Clone_Pitch_Up = true;
    const auto With_Clone = Visuals_Build_Indicators(Ind);
    Check(With_Clone.Count == 5 && std::wcscmp(With_Clone.Rows[4].Label, L"CLONE") == 0
        && std::wcsstr(With_Clone.Rows[4].Value, L"UP") != nullptr, "CLONE indicator populated cleanly");

    std::puts("fake_clone: all checks passed");
    return 0;
}
