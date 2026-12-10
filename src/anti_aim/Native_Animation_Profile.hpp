#pragma once
#include <cstdint>
inline std::uint32_t AA_Code_Hash(const void* bytes, unsigned count)
{
    auto p = static_cast<const unsigned char*>(bytes);
    std::uint32_t hash = 2166136261u;
    for (unsigned i = 0; i < count; ++i) hash = (hash ^ p[i]) * 16777619u;
    return hash;
}
// Redirection_Manager writes PUSH imm32; RET (six bytes). Its BodyYaw
// trampoline copies seven bytes so it ends on the original MOV boundary.
// Exclude all six patched bytes, then verify every remaining byte as before.
inline constexpr unsigned AA_Body_Profile_Address = 0x2400a6e6;
inline constexpr unsigned AA_Body_Profile_Length = 485;
inline constexpr unsigned AA_Converge_Profile_Address = 0x24009ce0;
inline constexpr unsigned AA_Converge_Profile_Length = 241;
inline bool AA_Client_Profile(const void* body_interior, const void* converge)
{
    return AA_Code_Hash(body_interior, AA_Body_Profile_Length) == 0x687492b3u
        && AA_Code_Hash(converge, AA_Converge_Profile_Length) == 0xf3e25c20u;
}
