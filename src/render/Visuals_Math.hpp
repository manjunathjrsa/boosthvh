#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>

inline __int8 Visuals_World_To_Screen(const float* Matrix, const float* Point, __int32 Width, __int32 Height, float* Screen)
{
    const float W = Matrix[12] * Point[0] + Matrix[13] * Point[1] + Matrix[14] * Point[2] + Matrix[15];

    if (W < 0.001f)
    {
        return 0;
    }

    Screen[0] = Width / 2.f + 0.5f * ((Matrix[0] * Point[0] + Matrix[1] * Point[1] + Matrix[2] * Point[2] + Matrix[3]) / W) * Width;

    Screen[1] = Height / 2.f - 0.5f * ((Matrix[4] * Point[0] + Matrix[5] * Point[1] + Matrix[6] * Point[2] + Matrix[7]) / W) * Height;

    return 1;
}

// Projects a 3D world segment onto 2D screen coordinates, clipping an endpoint behind the near plane (W < 0.05f)
// along the segment so bullet tracers / beams starting near the eye render cleanly without inverting.
inline bool Visuals_Clip_Segment_Screen(const float* Matrix, const float* Start, const float* End,
    __int32 Width, __int32 Height, float* Out_S0, float* Out_S1)
{
    if (!Matrix || !Start || !End || !Out_S0 || !Out_S1 || Width <= 0 || Height <= 0) return false;

    const float W0 = Matrix[12] * Start[0] + Matrix[13] * Start[1] + Matrix[14] * Start[2] + Matrix[15];
    const float W1 = Matrix[12] * End[0] + Matrix[13] * End[1] + Matrix[14] * End[2] + Matrix[15];
    constexpr float Near_W = 0.05f;
    if (W0 < Near_W && W1 < Near_W) return false;

    float P0[3] = { Start[0], Start[1], Start[2] };
    float P1[3] = { End[0], End[1], End[2] };

    if (W0 < Near_W)
    {
        const float T = (Near_W - W0) / (W1 - W0);
        for (int Axis = 0; Axis < 3; ++Axis) P0[Axis] = Start[Axis] + (End[Axis] - Start[Axis]) * T;
    }
    else if (W1 < Near_W)
    {
        const float T = (Near_W - W1) / (W0 - W1);
        for (int Axis = 0; Axis < 3; ++Axis) P1[Axis] = End[Axis] + (Start[Axis] - End[Axis]) * T;
    }

    return Visuals_World_To_Screen(Matrix, P0, Width, Height, Out_S0) == 1
        && Visuals_World_To_Screen(Matrix, P1, Width, Height, Out_S1) == 1;
}

inline bool Visuals_Vector_Finite(const float* Vector)
{
    if (!Vector) return false;

    for (int Axis = 0; Axis < 3; ++Axis)
    {
        std::uint32_t Bits;
        std::memcpy(&Bits, &Vector[Axis], sizeof(Bits));
        // Inspect the exponent even when /fp:fast assumes finite inputs.
        volatile std::uint32_t Observed = Bits;
        if ((Observed & 0x7f800000u) == 0x7f800000u) return false;
    }
    return true;
}

inline bool Visuals_Origin_Valid(const float* Origin)
{
    if (!Visuals_Vector_Finite(Origin)) return false;
    return std::fabs(Origin[0]) + std::fabs(Origin[1]) + std::fabs(Origin[2]) > 1.f;
}

// Projects any 3D point into a normalized 2D screen direction (from screen center),
// handling points behind the camera (W < 0.001f) so off-screen indicators still point accurately.
inline void Visuals_Screen_Direction(const float* Matrix, const float* Point, __int32 Width, __int32 Height,
    float* Out_Dir_X, float* Out_Dir_Y, bool* Out_On_Screen)
{
    const float Clip_X = Matrix[0] * Point[0] + Matrix[1] * Point[1] + Matrix[2] * Point[2] + Matrix[3];
    const float Clip_Y = Matrix[4] * Point[0] + Matrix[5] * Point[1] + Matrix[6] * Point[2] + Matrix[7];
    const float W = Matrix[12] * Point[0] + Matrix[13] * Point[1] + Matrix[14] * Point[2] + Matrix[15];

    const float Half_W = Width * 0.5f;
    const float Half_H = Height * 0.5f;
    float Dx = 0.f;
    float Dy = 0.f;

    if (W >= 0.001f)
    {
        const float Inv_W = 1.f / W;
        const float Sx = Half_W + 0.5f * (Clip_X * Inv_W) * Width;
        const float Sy = Half_H - 0.5f * (Clip_Y * Inv_W) * Height;
        if (Out_On_Screen)
        {
            *Out_On_Screen = Sx >= 0.f && Sx <= static_cast<float>(Width)
                && Sy >= 0.f && Sy <= static_cast<float>(Height);
        }
        Dx = Sx - Half_W;
        Dy = Sy - Half_H;
    }
    else
    {
        if (Out_On_Screen) *Out_On_Screen = false;
        const float Abs_W = std::fabs(W) < 0.001f ? 0.001f : std::fabs(W);
        Dx = 0.5f * (Clip_X / Abs_W) * Width;
        Dy = -0.5f * (Clip_Y / Abs_W) * Height;
        if (std::hypot(Dx, Dy) < 0.001f)
        {
            Dx = 0.f;
            Dy = 1.f;
        }
    }

    const float Length = std::hypot(Dx, Dy);
    if (Length > 0.0001f)
    {
        *Out_Dir_X = Dx / Length;
        *Out_Dir_Y = Dy / Length;
    }
    else
    {
        *Out_Dir_X = 0.f;
        *Out_Dir_Y = 1.f;
    }
}

enum class Visuals_Weapon_Kind { Unknown, Rifle, Sniper, Pistol, SMG, Shotgun, Heavy, Utility };

struct Visuals_Weapon_Display
{
    wchar_t Name[16]{};
    Visuals_Weapon_Kind Kind = Visuals_Weapon_Kind::Unknown;
};

inline Visuals_Weapon_Kind Visuals_Format_Weapon_Name(const char* Class_Name, wchar_t* Out, int Capacity)
{
    using Kind = Visuals_Weapon_Kind;
    if (!Out || Capacity <= 0) return Kind::Unknown;
    Out[0] = 0;
    if (!Class_Name || !Class_Name[0]) return Kind::Unknown;

    struct Weapon_Alias { const char* Network_Name; const wchar_t* Display; Kind Category; };
    static constexpr Weapon_Alias Aliases[] =
    {
        { "CWeaponAK47", L"AK47", Kind::Rifle },
        { "CWeaponM4A1", L"M4A1", Kind::Rifle },
        { "CWeaponAWP", L"AWP", Kind::Sniper },
        { "CWeaponScout", L"SCOUT", Kind::Sniper },
        { "CDEagle", L"DEAGLE", Kind::Pistol },
        { "CWeaponUSP", L"USP", Kind::Pistol },
        { "CWeaponGlock", L"GLOCK", Kind::Pistol },
        { "CWeaponElite", L"ELITE", Kind::Pistol },
        { "CWeaponFiveSeven", L"5-7", Kind::Pistol },
        { "CWeaponP228", L"P228", Kind::Pistol },
        { "CWeaponFamas", L"FAMAS", Kind::Rifle },
        { "CWeaponGalil", L"GALIL", Kind::Rifle },
        { "CWeaponAug", L"AUG", Kind::Rifle },
        { "CWeaponSG552", L"SG552", Kind::Rifle },
        { "CWeaponG3SG1", L"G3SG1", Kind::Sniper },
        { "CWeaponSG550", L"SG550", Kind::Sniper },
        { "CWeaponMP5Navy", L"MP5", Kind::SMG },
        { "CWeaponP90", L"P90", Kind::SMG },
        { "CWeaponUMP45", L"UMP45", Kind::SMG },
        { "CWeaponTMP", L"TMP", Kind::SMG },
        { "CWeaponMAC10", L"MAC10", Kind::SMG },
        { "CWeaponM3", L"M3", Kind::Shotgun },
        { "CWeaponXM1014", L"XM1014", Kind::Shotgun },
        { "CWeaponM249", L"M249", Kind::Heavy },
        { "CKnife", L"KNIFE", Kind::Utility },
        { "CC4", L"C4", Kind::Utility },
        { "CHEGrenade", L"HE", Kind::Utility },
        { "CFlashbang", L"FLASH", Kind::Utility },
        { "CSmokeGrenade", L"SMOKE", Kind::Utility }
    };

    for (const auto& Alias : Aliases)
    {
        if (std::strcmp(Class_Name, Alias.Network_Name) == 0)
        {
            std::wcsncpy(Out, Alias.Display, Capacity - 1);
            Out[Capacity - 1] = 0;
            return Alias.Category;
        }
    }

    const char* Start = Class_Name;
    if (std::strncmp(Start, "CWeapon", 7) == 0) Start += 7;
    else if (Start[0] == 'C' && Start[1] != 0) Start += 1;

    int Index = 0;
    for (; Start[Index] != 0 && Index < Capacity - 1; ++Index)
    {
        char C = Start[Index];
        if (C >= 'a' && C <= 'z') C = static_cast<char>(C - 'a' + 'A');
        Out[Index] = static_cast<wchar_t>(static_cast<unsigned char>(C));
    }
    Out[Index] = 0;
    return Kind::Unknown;
}

// 1 = HE, 2 = FLASH, 3 = SMOKE, 0 = other
inline int Visuals_Grenade_Kind_From_Model(const char* Model_Name)
{
    if (!Model_Name || !Model_Name[0]) return 0;
    if (std::strstr(Model_Name, "fraggrenade") != nullptr) return 1;
    if (std::strstr(Model_Name, "flashbang") != nullptr) return 2;
    if (std::strstr(Model_Name, "smokegrenade") != nullptr) return 3;
    return 0;
}

struct Visuals_Grenade_Assessment
{
    float Distance_Units = 0.f;
    float Distance_Meters = 0.f;
    float Speed = 0.f;
    float Closest_Distance = 0.f;
    bool Approaching = false;
    bool Incoming = false;
    bool Show_Offscreen = false;
};

inline Visuals_Grenade_Assessment Visuals_Evaluate_Grenade(int Kind, const float* Grenade_Origin,
    const float* Grenade_Velocity, const float* Local_Center)
{
    Visuals_Grenade_Assessment Result{};
    if (!Grenade_Origin || !Local_Center) return Result;

    const float Rel[3] =
    {
        Local_Center[0] - Grenade_Origin[0],
        Local_Center[1] - Grenade_Origin[1],
        Local_Center[2] - Grenade_Origin[2]
    };
    const float Dist_Sq = Rel[0] * Rel[0] + Rel[1] * Rel[1] + Rel[2] * Rel[2];
    Result.Distance_Units = std::sqrt(Dist_Sq);
    Result.Distance_Meters = Result.Distance_Units * 0.0254f;

    float Vel[3] = { 0.f, 0.f, 0.f };
    if (Visuals_Vector_Finite(Grenade_Velocity))
    {
        Vel[0] = Grenade_Velocity[0];
        Vel[1] = Grenade_Velocity[1];
        Vel[2] = Grenade_Velocity[2];
    }

    const float Speed_Sq = Vel[0] * Vel[0] + Vel[1] * Vel[1] + Vel[2] * Vel[2];
    Result.Speed = std::sqrt(Speed_Sq);
    Result.Closest_Distance = Result.Distance_Units;

    if (Speed_Sq > 100.f)
    {
        const float Dot = Rel[0] * Vel[0] + Rel[1] * Vel[1] + Rel[2] * Vel[2];
        Result.Approaching = Dot > 0.f;
        float Time = Dot / Speed_Sq;
        if (Time < 0.f) Time = 0.f;
        if (Time > 2.f) Time = 2.f;
        const float Cx = Rel[0] - Vel[0] * Time;
        const float Cy = Rel[1] - Vel[1] * Time;
        const float Cz = Rel[2] - Vel[2] * Time;
        Result.Closest_Distance = std::sqrt(Cx * Cx + Cy * Cy + Cz * Cz);
    }

    if (Kind == 1 || Kind == 2)
    {
        Result.Incoming = Result.Distance_Units <= 380.f
            || (Result.Approaching && Result.Closest_Distance <= 320.f && Result.Distance_Units <= 950.f);
        Result.Show_Offscreen = Result.Incoming || Result.Distance_Units <= 750.f;
    }

    return Result;
}
