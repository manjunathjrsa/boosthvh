#pragma once
#include <cstdint>

inline float Weapon_Aim_Credit(float damage, bool head_hit, bool head_only)
{ return head_only && !head_hit ? 0.f : damage; }
inline bool Weapon_Aim_Resolver_Success(bool head_only, bool intersection, bool head_hit)
{ return head_hit || (!head_only && intersection); }

struct Weapon_Aim_Result
{
    float Head_Shots = 0.f, Head_Damage = 0.f;
    float Body_Shots = 0.f, Body_Damage = 0.f;
    int Head_Misses = 0;
    void Observe(bool body, float damage, bool head_hit, bool killed, bool head_only = false)
    {
        if (head_only && body) return;
        damage = Weapon_Aim_Credit(damage, head_hit, head_only);
        if (head_only && !head_hit) killed = false;
        if (killed || head_hit) Head_Misses = 0;
        else if (!body && Head_Misses < 1000) ++Head_Misses;
        if (body) { Body_Shots += 1.f; Body_Damage += damage; }
        else { Head_Shots += 1.f; Head_Damage += damage; }
        if (Head_Shots + Body_Shots > 30.f)
        {
            Head_Shots *= .5f; Head_Damage *= .5f;
            Body_Shots *= .5f; Body_Damage *= .5f;
        }
    }
};

inline bool Weapon_Aim_Body(bool head_only, int mode, int misses, int threshold, const Weapon_Aim_Result& result)
{
    if (head_only) return false;
    if (mode == 1) return true;
    if (mode == 2) return misses >= threshold;
    if (mode == 3)
        return (result.Body_Damage + 30.f) / (result.Body_Shots + 2.f)
             > (result.Head_Damage + 40.f) / (result.Head_Shots + 2.f);
    return false;
}

// Engine weapon-data identity, not guessed weapon offsets or weapon-name IDs.
// One bucket per weapon definition and opponent; no allocation in the scan.
struct Weapon_Aim_Cache
{
    struct Bucket { std::uintptr_t Key = 0; Weapon_Aim_Result Players[65]{}; };
    Bucket Entries[32]{};
    void Reset() { for (auto& entry : Entries) entry = {}; }
    void Reset_Player(int player)
    {
        if (player <= 0 || player >= 65) return;
        for (auto& entry : Entries) entry.Players[player] = {};
    }
    Weapon_Aim_Result* Find(std::uintptr_t key, int player)
    {
        if (!key || player <= 0 || player >= 65) return nullptr;
        for (auto& entry : Entries) if (entry.Key == key) return &entry.Players[player];
        for (auto& entry : Entries) if (!entry.Key)
        { entry.Key = key; return &entry.Players[player]; }
        return nullptr; // Do not evict data still referenced by pending shots.
    }
};
