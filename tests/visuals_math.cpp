#include "../src/render/Visuals_Math.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <limits>

void Check(bool Ok, const char* Reason)
{
    if (!Ok)
    {
        std::printf("FAIL: %s\n", Reason);
        std::exit(1);
    }
}

int main()
{
    // Origin validity checks
    const float Zero[3] = { 0.f, 0.f, 0.f };
    const float Valid[3] = { 120.f, -340.f, 64.f };
    const float Infinite[3] = { 120.f, -std::numeric_limits<float>::infinity(), 64.f };
    const float Not_Number[3] = { 120.f, -340.f, std::numeric_limits<float>::quiet_NaN() };
    Check(!Visuals_Origin_Valid(nullptr), "null origin invalid");
    Check(!Visuals_Origin_Valid(Zero), "zero origin invalid");
    Check(Visuals_Origin_Valid(Valid), "non-zero finite origin valid");
    Check(!Visuals_Origin_Valid(Infinite), "infinite origin invalid");
    Check(!Visuals_Origin_Valid(Not_Number), "NaN origin invalid");

    // Weapon display name formatting
    wchar_t Weapon[16]{};
    auto Weapon_Kind = Visuals_Format_Weapon_Name("CWeaponAK47", Weapon, 16);
    Check(std::wcscmp(Weapon, L"AK47") == 0 && Weapon_Kind == Visuals_Weapon_Kind::Rifle, "AK47 rifle badge");
    Weapon_Kind = Visuals_Format_Weapon_Name("CWeaponAWP", Weapon, 16);
    Check(std::wcscmp(Weapon, L"AWP") == 0 && Weapon_Kind == Visuals_Weapon_Kind::Sniper, "AWP sniper badge");
    Weapon_Kind = Visuals_Format_Weapon_Name("CDEagle", Weapon, 16);
    Check(std::wcscmp(Weapon, L"DEAGLE") == 0 && Weapon_Kind == Visuals_Weapon_Kind::Pistol, "Deagle pistol badge");
    Weapon_Kind = Visuals_Format_Weapon_Name("CWeaponMP5Navy", Weapon, 16);
    Check(std::wcscmp(Weapon, L"MP5") == 0 && Weapon_Kind == Visuals_Weapon_Kind::SMG, "MP5 SMG badge");
    Visuals_Format_Weapon_Name("CKnife", Weapon, 16);
    Check(std::wcscmp(Weapon, L"KNIFE") == 0, "Knife format");
    Visuals_Format_Weapon_Name("CHEGrenade", Weapon, 16);
    Check(std::wcscmp(Weapon, L"HE") == 0, "HE format");
    Weapon_Kind = Visuals_Format_Weapon_Name("CWeaponCustomGun", Weapon, 16);
    Check(std::wcscmp(Weapon, L"CUSTOMGUN") == 0 && Weapon_Kind == Visuals_Weapon_Kind::Unknown, "Fallback label without a guessed weapon class");
    Weapon_Kind = Visuals_Format_Weapon_Name(nullptr, Weapon, 16);
    Check(Weapon[0] == 0 && Weapon_Kind == Visuals_Weapon_Kind::Unknown, "Missing weapon clears the label and category");

    // Grenade model matching
    Check(Visuals_Grenade_Kind_From_Model("models/Weapons/w_eq_fraggrenade_thrown.mdl") == 1, "HE model");
    Check(Visuals_Grenade_Kind_From_Model("models/Weapons/w_eq_flashbang_thrown.mdl") == 2, "Flash model");
    Check(Visuals_Grenade_Kind_From_Model("models/Weapons/w_eq_smokegrenade_thrown.mdl") == 3, "Smoke model");
    Check(Visuals_Grenade_Kind_From_Model("models/weapons/w_rif_ak47.mdl") == 0, "Non-grenade model");

    // World-to-screen and off-screen directional projection
    // Simple view-projection matrix where +X = right, +Z = up, +Y = forward (W = Y)
    const float Matrix[16] =
    {
        1.f, 0.f, 0.f, 0.f,
        0.f, 0.f, 1.f, 0.f,
        0.f, 1.f, 0.f, 0.f,
        0.f, 1.f, 0.f, 0.f
    };
    float Screen[2]{};
    const float Ahead[3] = { 0.f, 100.f, 0.f };
    Check(Visuals_World_To_Screen(Matrix, Ahead, 1920, 1080, Screen) == 1, "Point ahead projects");
    Check(std::fabs(Screen[0] - 960.f) < 1.f && std::fabs(Screen[1] - 540.f) < 1.f, "Ahead projects to center");

    const float Behind_Right[3] = { 50.f, -100.f, 0.f };
    Check(Visuals_World_To_Screen(Matrix, Behind_Right, 1920, 1080, Screen) == 0, "Behind camera rejected from W2S");
    float Dir_X = 0.f, Dir_Y = 0.f;
    bool On_Screen = true;
    Visuals_Screen_Direction(Matrix, Behind_Right, 1920, 1080, &Dir_X, &Dir_Y, &On_Screen);
    Check(!On_Screen && Dir_X > 0.9f && std::fabs(Dir_Y) < 0.1f, "Behind-right points right on ring");

    // Grenade threat assessment
    const float Local[3] = { 0.f, 0.f, 36.f };
    const float Gre_Approaching[3] = { 500.f, 0.f, 36.f };
    const float Vel_Toward[3] = { -400.f, 0.f, 0.f };
    const float Vel_Away[3] = { 400.f, 0.f, 0.f };

    const auto Incoming_HE = Visuals_Evaluate_Grenade(1, Gre_Approaching, Vel_Toward, Local);
    Check(Incoming_HE.Approaching && Incoming_HE.Incoming && Incoming_HE.Show_Offscreen, "Approaching HE triggers incoming alert");

    const auto Away_HE = Visuals_Evaluate_Grenade(1, Gre_Approaching, Vel_Away, Local);
    Check(!Away_HE.Approaching && !Away_HE.Incoming && Away_HE.Show_Offscreen, "Receding mid-range HE not incoming alert");
    const auto Invalid_Velocity = Visuals_Evaluate_Grenade(1, Gre_Approaching, Infinite, Local);
    Check(Invalid_Velocity.Speed == 0.f && !Invalid_Velocity.Approaching, "Infinite velocity treated as unavailable");

    const auto Close_Flash = Visuals_Evaluate_Grenade(2, Zero, Zero, Local);
    Check(Close_Flash.Incoming && Close_Flash.Show_Offscreen, "Close flashbank triggers alert");

    const auto Smoke = Visuals_Evaluate_Grenade(3, Gre_Approaching, Vel_Toward, Local);
    Check(!Smoke.Incoming && !Smoke.Show_Offscreen, "Smoke does not trigger danger alert");

    // Bullet tracer segment near-plane clipping (start behind near plane, end ahead)
    const float Tracer_Start[3] = { 0.f, -10.f, 0.f };
    const float Tracer_End[3] = { 20.f, 100.f, 0.f };
    float Clip_S0[2]{}, Clip_S1[2]{};
    Check(Visuals_Clip_Segment_Screen(Matrix, Tracer_Start, Tracer_End, 1920, 1080, Clip_S0, Clip_S1), "Near-plane crossing tracer clips cleanly");
    Check(std::fabs(Clip_S0[0] - 36044.f) < 10.f && std::fabs(Clip_S0[1] - 540.f) < 1.f,
        "Clipped endpoint projects at the near plane");
    Check(std::fabs(Clip_S1[0] - 1152.f) < 1.f && std::fabs(Clip_S1[1] - 540.f) < 1.f,
        "Unclipped endpoint retains its projection");
    const float Tracer_Behind_A[3] = { 0.f, -10.f, 0.f };
    const float Tracer_Behind_B[3] = { 10.f, -50.f, 0.f };
    Check(!Visuals_Clip_Segment_Screen(Matrix, Tracer_Behind_A, Tracer_Behind_B, 1920, 1080, Clip_S0, Clip_S1), "Fully behind-camera tracer skipped");

    std::printf("visuals_math: all checks passed\n");
    return 0;
}
