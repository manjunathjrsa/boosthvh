#pragma once
#include "Native_Animation_Profile.hpp"

// Read-only adapter. No animation/netvar/pose/velocity writes in live control.
inline bool AA_Read_Native(void* native, const float* velocity, float dt,
    AA_Animation_State& state, AA_Animation_Input& input, void* expected_owner = nullptr, int* status = nullptr)
{
    auto fail = [status](int code) { if (status) *status = code; return false; };
    static const bool profile = V7_Readable(reinterpret_cast<void*>(AA_Body_Profile_Address), AA_Body_Profile_Length)
        && V7_Readable(reinterpret_cast<void*>(AA_Converge_Profile_Address), AA_Converge_Profile_Length)
        && AA_Client_Profile(reinterpret_cast<void*>(AA_Body_Profile_Address), reinterpret_cast<void*>(AA_Converge_Profile_Address));
    if (!profile) return fail(1);
    if (!native || !V7_Readable(native, 72)) return fail(2);
    const auto bytes = static_cast<const unsigned char*>(native);
    if (bytes[40] > 1) return fail(3);
    if (expected_owner && *reinterpret_cast<void* const*>(bytes + 20) != expected_owner) return fail(4);
    auto read = [bytes](unsigned offset) { float f; std::memcpy(&f, bytes + offset, 4); return f; };
    state.Max_Body = read(8); std::memcpy(&state.Leg_Mode, bytes + 12, 4);
    state.Eye = read(24); state.Pitch = read(28); state.Goal = read(32); state.Feet = read(36);
    state.Initialized = bytes[40] != 0; state.Last_Turn = read(52);
    if (!state.Valid()) return fail(5);
    auto cvar = [](unsigned cell, const char* name, float& value)
    {
        const auto parent = *reinterpret_cast<unsigned*>(cell);
        if (!parent || !V7_Readable(reinterpret_cast<void*>(parent), 44)) return false;
        const auto text = *reinterpret_cast<const char**>(parent + 12);
        if (!text || !V7_Readable(text, std::strlen(name) + 1) || std::strcmp(text, name)) return false;
        value = *reinterpret_cast<float*>(parent + 40); return true;
    };
    auto clock = *reinterpret_cast<unsigned*>(0x24392c8c);
    if (!clock || !V7_Readable(reinterpret_cast<void*>(clock), 20)) return fail(6);
    if (!cvar(0x243a2528, "mp_feetyawrate", input.Rate)) return fail(7);
    if (!cvar(0x243a2570, "mp_facefronttime", input.Face_Front)) return fail(8);
    input.Time = *reinterpret_cast<float*>(clock + 12); input.Dt = dt;
    input.Eye = state.Eye; input.Pitch = state.Pitch; input.X = velocity[0]; input.Y = velocity[1];
    if (!input.Valid()) return fail(9);
    if (status) *status = 0;
    return true;
}
