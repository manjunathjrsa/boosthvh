#pragma once
#include "Shot_Yield.hpp"
#include <cstdint>
#include <algorithm>

struct Weapon_Aim_Result
{
    float Head_Shots = 0.f, Head_Damage = 0.f;
    float Body_Shots = 0.f, Body_Damage = 0.f;
    int Head_Misses = 0;
    float Head_Contact_Damage = 0.f;
    Shot_Yield_Evidence Shot_Yield;
    constexpr void Observe(bool body, float damage, bool head_hit, bool killed)
    {
        if (killed || head_hit) Head_Misses = 0;
        else if (!body && Head_Misses < 1000) ++Head_Misses;
        if (body) { Body_Shots += 1.f; Body_Damage += damage; }
        else
        {
            Head_Shots += 1.f; Head_Damage += damage;
            if (head_hit) Head_Contact_Damage += damage;
        }
        if (Head_Shots + Body_Shots > 30.f)
        {
            Head_Shots *= .5f; Head_Damage *= .5f;
            Head_Contact_Damage *= .5f;
            Body_Shots *= .5f; Body_Damage *= .5f;
        }
    }
};

// Use this weapon's outcomes for ranking. A prior rifle head hit must not make
// a pistol target look lethal, and disabled body aiming must not affect its rank.
constexpr float Weapon_Aim_Target_Value(const Weapon_Aim_Result& result, bool head_only,
    int health, float distance)
{
    const float head = ((head_only ? result.Head_Contact_Damage : result.Head_Damage) + 40.f)
        / (result.Head_Shots + 2.f);
    const float body = (result.Body_Damage + 30.f) / (result.Body_Shots + 2.f);
    const float damage = head_only ? head : (head > body ? head : body);
    return damage + (damage >= (health > 0 ? health : 100) ? 75.f : 0.f)
        - (distance > 0.f ? distance : 0.f) / 5000.f;
}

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
