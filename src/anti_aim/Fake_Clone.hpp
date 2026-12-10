#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../aim/Combat_Angles.hpp"

// Fake_Clone (CS:S v34 100-tick): CS:S clients cannot spawn a second server CBasePlayer entity,
// so making enemies shoot a "clone" instead of the real server head operates on four coupled axes:
//   1. Pitch 179.91 Mask: -180.0055 (server -90 up) and +179.9945 (server +90 down) quantize to the
//      identical 11-bit wire value (179.91), while enemy clients animate the visible clone down (+90).
//   2. FeetYaw / Spine Separation: sent decoy yaw places the visible observer feet/clone on one diagonal
//      while choked commands steer Server_Feet to the opposite side via AA_Animation_Step / Desync,
//      and Pose_Break flips intact lag-record spine yaw 180 deg across packet groups.
//   3. Origin / Lag-Exploit Clone: fast speeds (>= 360 u/s) hold randomized [min..14] tick choked groups
//      past the 64u lagcomp break so enemies see a frozen clone behind real origin, while slow/standing
//      speeds switch to short 3-6 tick cycles so intact lag records cannot be camped.
//   4. Air-Crouch Z Shift: per-group instantaneous air duck shifts real head height ~18u vertically.

constexpr float Fake_Clone_Up_Pitch = -180.0055f;
constexpr float Fake_Clone_Down_Pitch = 179.9945f;

inline float Fake_Clone_Wire_Pitch_Command(bool Down)
{
    return Down ? Fake_Clone_Down_Pitch : Fake_Clone_Up_Pitch;
}

inline float Fake_Clone_Server_Pitch(float Sent_Pitch)
{
    if (!Combat_Angle_Finite(Sent_Pitch)) return 0.f;
    // Matches CS:S v34 server rule: subtract 360 only above +180 before clamping [-90, 90].
    const float P = Sent_Pitch > 180.f ? Sent_Pitch - 360.f : Sent_Pitch;
    return std::clamp(P, -90.f, 90.f);
}

inline float Fake_Clone_Enemy_Visible_Pitch(float Sent_Pitch)
{
    if (!Combat_Angle_Finite(Sent_Pitch)) return 0.f;
    float P = std::fmod(Sent_Pitch, 360.f);
    if (P < 0.f) P += 360.f;
    if (P > 180.f) P -= 360.f;
    return std::clamp(P, -90.f, 90.f);
}

inline float Fake_Clone_Wrap_Yaw(float Angle)
{
    if (!Combat_Angle_Finite(Angle)) return 0.f;
    float Out = std::fmod(Angle, 360.f);
    if (Out > 180.f) Out -= 360.f;
    if (Out < -180.f) Out += 360.f;
    return Out;
}

inline int Fake_Clone_Extrap_Fakelag_Cap(float Speed, int Minimum, int Maximum, int Lag_Min,
    bool Lag_Exploit, bool Clone_Enabled, unsigned int Random_U32)
{
    const int Max_Cap = std::clamp(Maximum, 1, 21);
    const int Min_Cap = std::clamp(Minimum, 1, Max_Cap);
    if (!Lag_Exploit) return Max_Cap;

    // Standing or slow movement cannot clear 64 units even in 14 ticks: use short 3-6 tick cycles
    // so Pose_Break flips the real spine 180 deg frequently instead of freezing an intact hitbox.
    if (Clone_Enabled && Speed < 360.f)
    {
        const int Short_High = (std::min)(Max_Cap, (std::max)(Min_Cap, 6));
        const int Short_Low = (std::min)(Short_High, (std::max)(Min_Cap, 3));
        return Short_Low + static_cast<int>(Random_U32 % static_cast<unsigned int>(Short_High - Short_Low + 1));
    }

    const int Effective_Low = std::clamp(Lag_Min, Min_Cap, Max_Cap);
    return Effective_Low + static_cast<int>(Random_U32 % static_cast<unsigned int>(Max_Cap - Effective_Low + 1));
}

// Per-shooter decayed Up/Down pitch tracker & decoy-side state for the 179.91 clone mask.
// Unlike Classic_Pitch_Learner, fast headshots are never discarded so high-speed bhop deaths
// against resolvers like NIGHT1717 still trigger pitch adaptation immediately.
struct Fake_Clone_Defense_State
{
    static constexpr float Decay = 0.88f;

    float Pitch_Shots[65][2]{};
    float Pitch_Heads[65][2]{};
    bool Pitch_Down[65]{};
    bool Seen_Head[65]{};

    float Decoy_Side[65]{}; // 0 unset -> initialized -1 or +1
    int Classic_Keep_Heads[65]{};
    unsigned int Group_Count = 0;
    float Session_Any_Head = 0.f;

    // Last latched group choices for telemetry & outcome attribution
    bool Last_Pitch_Down = false;
    float Last_Decoy_Side = -1.f;
    int Last_Target = 0;

    void Reset_All() { *this = {}; }

    void Reset_Enemy(int Shooter)
    {
        if (Shooter <= 0 || Shooter >= 65) return;
        Pitch_Shots[Shooter][0] = Pitch_Shots[Shooter][1] = 0.f;
        Pitch_Heads[Shooter][0] = Pitch_Heads[Shooter][1] = 0.f;
        Pitch_Down[Shooter] = false;
        Seen_Head[Shooter] = false;
        Decoy_Side[Shooter] = 0.f;
        Classic_Keep_Heads[Shooter] = 0;
    }

    float Pitch_Rate(int Shooter, bool Down) const
    {
        if (Shooter <= 0 || Shooter >= 65) return 0.05f;
        const int Arm = Down ? 1 : 0;
        return (Pitch_Heads[Shooter][Arm] + 0.25f) / (Pitch_Shots[Shooter][Arm] + 4.f);
    }

    bool Choose_Group_Pitch(int Target, int Clone_Mode, bool Priority_Threat, unsigned int Random_U32)
    {
        if (Clone_Mode <= 0 || Target <= 0 || Target >= 65)
        {
            Last_Pitch_Down = Target > 0 && Target < 65 ? Pitch_Down[Target] : false;
            return Last_Pitch_Down;
        }
        const bool Aggressive = Clone_Mode >= 2;
        const bool Mixed_Trigger = Aggressive && (Seen_Head[Target] || Priority_Threat || Session_Any_Head > 0.f);
        if (!Mixed_Trigger)
        {
            Last_Pitch_Down = Pitch_Down[Target];
            return Last_Pitch_Down;
        }
        const float Up_Rate = Pitch_Rate(Target, false);
        const float Down_Rate = Pitch_Rate(Target, true);
        const float Prob_Down = std::clamp(0.5f + (Up_Rate - Down_Rate) * 3.f, 0.25f, 0.75f);
        const float Draw = static_cast<float>((Random_U32 >> 8) * (1.0 / 16777216.0));
        Last_Pitch_Down = Draw < Prob_Down;
        return Last_Pitch_Down;
    }

    float Choose_Decoy_Offset(int Target, int Clone_Mode, float Base_Decoy_Yaw, bool Intact, unsigned int Random_U32)
    {
        ++Group_Count;
        Last_Target = Target;
        const float Abs_Yaw = std::clamp(std::fabs(Base_Decoy_Yaw), 45.f, 180.f);
        float Side = -1.f;
        if (Target > 0 && Target < 65 && Decoy_Side[Target] != 0.f)
            Side = Decoy_Side[Target];
        else
            Side = (Group_Count & 1u) ? 1.f : -1.f;

        if (Clone_Mode >= 2 && (Group_Count % 4u) == 0u)
        {
            Side = -Side;
            if (Target > 0 && Target < 65) Decoy_Side[Target] = Side;
        }
        Last_Decoy_Side = Side;

        // Asymmetric diagonal shifts avoid static -135 / 180 angles that NIGHT1717 camps.
        static constexpr float Jitter_Band[4] = { -14.f, -5.f, 6.f, 15.f };
        const float Jitter = Jitter_Band[(Group_Count + (Random_U32 >> 4)) & 3u];
        const float Mag = Intact ? std::clamp(Abs_Yaw + Jitter, 60.f, 165.f)
                                 : std::clamp(Abs_Yaw + Jitter * 0.75f, 60.f, 165.f);
        return Side * Mag;
    }

    bool Observe_Shot(int Shooter, bool Was_Down, float Used_Side, bool Head, int Clone_Mode)
    {
        if (Shooter <= 0 || Shooter >= 65) return false;
        for (int Arm = 0; Arm != 2; ++Arm)
        {
            Pitch_Shots[Shooter][Arm] *= Decay;
            Pitch_Heads[Shooter][Arm] *= Decay;
        }
        const int Arm = Was_Down ? 1 : 0;
        Pitch_Shots[Shooter][Arm] += 1.f;
        if (Head)
        {
            Pitch_Heads[Shooter][Arm] += 1.f;
            Seen_Head[Shooter] = true;
            Session_Any_Head += 1.f;
            if (Clone_Mode >= 1)
            {
                if (Used_Side != 0.f)
                    Decoy_Side[Shooter] = Used_Side > 0.f ? -1.f : 1.f;
                if (Pitch_Down[Shooter] == Was_Down)
                {
                    Pitch_Down[Shooter] = !Was_Down;
                    return true;
                }
            }
        }
        return false;
    }
};

// Live snapshot of the Sent Clone (what enemies reconstruct & trace against) vs Real Server Pose.
struct Fake_Clone_Visual_State
{
    bool Valid = false;
    bool Clone_Origin_Valid = false;
    bool Real_Duck = false;
    bool Clone_Duck = false;
    float Real_Origin[3]{};
    float Clone_Origin[3]{};
    float Real_Feet_Yaw = 0.f;
    float Real_Eye_Yaw = 0.f;
    float Real_Pitch = 0.f;
    float Clone_Feet_Yaw = 0.f;
    float Clone_Eye_Yaw = 0.f;
    float Clone_Pitch = 90.f;
    float Desync_Gap = 0.f;
    float Origin_Separation = 0.f;
    int Choked = 0;

    void Reset() { *this = {}; }

    void Update_Real(const float* Origin, float Feet_Yaw, float Eye_Yaw, float Real_Clamped_Pitch, bool Duck, int Choked_Now)
    {
        if (!Origin) return;
        for (int i = 0; i < 3; ++i)
        {
            if (!Combat_Angle_Finite(Origin[i])) return;
            Real_Origin[i] = Origin[i];
        }
        Real_Feet_Yaw = Fake_Clone_Wrap_Yaw(Feet_Yaw);
        Real_Eye_Yaw = Fake_Clone_Wrap_Yaw(Eye_Yaw);
        Real_Pitch = std::clamp(Combat_Angle_Finite(Real_Clamped_Pitch) ? Real_Clamped_Pitch : 0.f, -90.f, 90.f);
        Real_Duck = Duck;
        Choked = Choked_Now;
        if (!Clone_Origin_Valid)
        {
            for (int i = 0; i < 3; ++i) Clone_Origin[i] = Real_Origin[i];
            Clone_Feet_Yaw = Real_Feet_Yaw;
            Clone_Eye_Yaw = Real_Eye_Yaw;
            Clone_Pitch = Real_Pitch;
            Clone_Duck = Real_Duck;
            Clone_Origin_Valid = true;
        }
        Update_Metrics();
        Valid = true;
    }

    void Commit_Sent_Clone(const float* Sent_Origin, float Observer_Feet, float Sent_Eye_Yaw,
        float Networked_Visible_Pitch, bool Duck)
    {
        if (!Sent_Origin) return;
        for (int i = 0; i < 3; ++i)
        {
            if (!Combat_Angle_Finite(Sent_Origin[i])) return;
            Clone_Origin[i] = Sent_Origin[i];
        }
        Clone_Feet_Yaw = Fake_Clone_Wrap_Yaw(Observer_Feet);
        Clone_Eye_Yaw = Fake_Clone_Wrap_Yaw(Sent_Eye_Yaw);
        Clone_Pitch = std::clamp(Combat_Angle_Finite(Networked_Visible_Pitch) ? Networked_Visible_Pitch : 90.f, -90.f, 90.f);
        Clone_Duck = Duck;
        Clone_Origin_Valid = true;
        Update_Metrics();
        Valid = true;
    }

    void Update_Metrics()
    {
        Desync_Gap = std::fabs(Fake_Clone_Wrap_Yaw(Real_Feet_Yaw - Clone_Feet_Yaw));
        const float Dx = Real_Origin[0] - Clone_Origin[0];
        const float Dy = Real_Origin[1] - Clone_Origin[1];
        const float Dz = Real_Origin[2] - Clone_Origin[2];
        Origin_Separation = std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz);
    }
};

// Parametric CS:S 3D humanoid skeleton + oriented head box for rendering the third-person clone
// without mutating local player bones or risking SetupBones state corruption.
struct Fake_Clone_Skeleton_3D
{
    static constexpr int Joint_Count = 14;
    static constexpr int Segment_Count = 13;

    // 0 Pelvis, 1 Spine, 2 Neck, 3 Head,
    // 4 L_Shoulder, 5 L_Elbow, 6 L_Hand,
    // 7 R_Shoulder, 8 R_Elbow, 9 R_Hand,
    // 10 L_Hip, 11 L_Knee, 12 L_Foot, (note: wait 14 total -> 0..13)
    // Wait: let's keep exact 14 joints:
    // 0 Pelvis, 1 Spine, 2 Neck, 3 Head,
    // 4 L_Shoulder, 5 L_Elbow, 6 L_Hand,
    // 7 R_Shoulder, 8 R_Elbow, 9 R_Hand,
    // 10 L_Hip, 11 L_Foot, 12 R_Hip, 13 R_Foot (compact clean 14-joint skeleton)
    float Joints[Joint_Count][3]{};
    float Head_Box[8][3]{};

    static void Build(const float* Origin, float Feet_Yaw, float Eye_Yaw, float Pitch_Clamped, bool Duck,
        Fake_Clone_Skeleton_3D& Out)
    {
        constexpr float Deg2Rad = 0.017453292519943295f;
        const float Feet_Rad = Feet_Yaw * Deg2Rad;
        const float Eye_Rad = Eye_Yaw * Deg2Rad;
        const float Body_Rad = Fake_Clone_Wrap_Yaw(Feet_Yaw + Fake_Clone_Wrap_Yaw(Eye_Yaw - Feet_Yaw) * 0.55f) * Deg2Rad;

        const float F_F[2] = { std::cos(Feet_Rad), std::sin(Feet_Rad) };
        const float F_R[2] = { std::sin(Feet_Rad), -std::cos(Feet_Rad) };
        const float B_F[2] = { std::cos(Body_Rad), std::sin(Body_Rad) };
        const float B_R[2] = { std::sin(Body_Rad), -std::cos(Body_Rad) };
        const float E_F[2] = { std::cos(Eye_Rad), std::sin(Eye_Rad) };
        const float E_R[2] = { std::sin(Eye_Rad), -std::cos(Eye_Rad) };

        const float Pelvis_Z = Duck ? 26.f : 37.f;
        const float Spine_Z = Duck ? 38.f : 51.f;
        const float Neck_Z = Duck ? 46.f : 61.f;
        const float Pitch_Rad = std::clamp(Pitch_Clamped, -90.f, 90.f) * Deg2Rad;
        // CS:S models pitch head/upper spine forward (+pitch) or backward (-pitch) relative to Eye_Yaw
        const float Head_Fwd = std::sin(Pitch_Rad) * 9.5f + 1.5f;
        const float Head_Z = Neck_Z + 4.5f + std::cos(Pitch_Rad) * 4.5f;

        auto Set = [&](int Index, float X, float Y, float Z)
        {
            Out.Joints[Index][0] = Origin[0] + X;
            Out.Joints[Index][1] = Origin[1] + Y;
            Out.Joints[Index][2] = Origin[2] + Z;
        };

        Set(0, 0.f, 0.f, Pelvis_Z);
        Set(1, B_F[0] * 1.5f, B_F[1] * 1.5f, Spine_Z);
        Set(2, E_F[0] * 3.0f, E_F[1] * 3.0f, Neck_Z);
        Set(3, E_F[0] * Head_Fwd, E_F[1] * Head_Fwd, Head_Z);

        // Shoulders & arms
        Set(4, -B_R[0] * 9.5f, -B_R[1] * 9.5f, Neck_Z - 2.f);
        Set(5, -B_R[0] * 12.f + B_F[0] * 6.f, -B_R[1] * 12.f + B_F[1] * 6.f, Spine_Z - 3.f);
        Set(6, -B_R[0] * 7.5f + B_F[0] * 13.f, -B_R[1] * 7.5f + B_F[1] * 13.f, Spine_Z + 1.f);

        Set(7, B_R[0] * 9.5f, B_R[1] * 9.5f, Neck_Z - 2.f);
        Set(8, B_R[0] * 12.f + B_F[0] * 6.f, B_R[1] * 12.f + B_F[1] * 6.f, Spine_Z - 3.f);
        Set(9, B_R[0] * 7.5f + B_F[0] * 13.f, B_R[1] * 7.5f + B_F[1] * 13.f, Spine_Z + 1.f);

        // Hips & legs (duck brings knees up/out)
        Set(10, -F_R[0] * 6.f, -F_R[1] * 6.f, Pelvis_Z - 2.f);
        Set(11, -F_R[0] * 7.f + (Duck ? F_F[0] * 8.f : -F_F[0] * 2.f), -F_R[1] * 7.f + (Duck ? F_F[1] * 8.f : -F_F[1] * 2.f), Duck ? 6.f : 1.f);
        Set(12, F_R[0] * 6.f, F_R[1] * 6.f, Pelvis_Z - 2.f);
        Set(13, F_R[0] * 7.f + (Duck ? F_F[0] * 8.f : F_F[0] * 2.f), F_R[1] * 7.f + (Duck ? F_F[1] * 8.f : F_F[1] * 2.f), Duck ? 6.f : 1.f);

        // Oriented 8-corner head hitbox (~9 x 9 x 10u CS:S head bounds)
        const float* H = Out.Joints[3];
        const float CosP = std::cos(Pitch_Rad), SinP = std::sin(Pitch_Rad);
        const float Axis_F[3] = { E_F[0] * CosP, E_F[1] * CosP, -SinP };
        const float Axis_R[3] = { E_R[0], E_R[1], 0.f };
        const float Axis_U[3] = { E_F[0] * SinP, E_F[1] * SinP, CosP };
        constexpr float Ext = 4.6f;
        for (int Corner = 0; Corner < 8; ++Corner)
        {
            const float Sf = (Corner & 1) ? Ext : -Ext;
            const float Sr = (Corner & 2) ? Ext : -Ext;
            const float Su = (Corner & 4) ? Ext : -Ext;
            for (int a = 0; a < 3; ++a)
                Out.Head_Box[Corner][a] = H[a] + Axis_F[a] * Sf + Axis_R[a] * Sr + Axis_U[a] * Su;
        }
    }
};

constexpr int Fake_Clone_Segments[Fake_Clone_Skeleton_3D::Segment_Count][2] = {
    {0, 1}, {1, 2}, {2, 3},
    {2, 4}, {4, 5}, {5, 6},
    {2, 7}, {7, 8}, {8, 9},
    {0, 10}, {10, 11},
    {0, 12}, {12, 13}
};

constexpr int Fake_Clone_Box_Edges[12][2] = {
    {0, 1}, {2, 3}, {4, 5}, {6, 7},
    {0, 2}, {1, 3}, {4, 6}, {5, 7},
    {0, 4}, {1, 5}, {2, 6}, {3, 7}
};

Fake_Clone_Defense_State Fake_Clone_State;
Fake_Clone_Visual_State Fake_Clone_Visual;

