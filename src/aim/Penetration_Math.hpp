#pragma once
#include <cmath>
#include <cstring>
namespace Penetration_Math {
inline void Material(unsigned short material, float& penetration, float& damage) {
    penetration = 1.f; damage = .5f;
    switch (material) {
        case 'C': penetration = .4f; damage = .25f; break;
        case 'D': penetration = .5f; damage = .3f; break;
        case 'G': damage = .99f; break;
        case 'M': penetration = .5f; damage = .3f; break;
        case 'P': penetration = .4f; damage = .45f; break;
        case 'T': penetration = .65f; damage = .3f; break;
        case 'V': penetration = .5f; damage = .45f; break;
        case 'W': damage = .6f; break;
    }
}
inline bool Known(unsigned short material) {
    return material == 'C' || material == 'D' || material == 'G' || material == 'M'
        || material == 'P' || material == 'T' || material == 'V' || material == 'W';
}
inline bool Material_Trusted(unsigned short material, bool target_contact, bool grate) {
    return target_contact || grate || Known(material);
}
template <typename Trace, int Capacity = 64> struct Command_Trace_Cache {
    struct Entry { float Start[3], End[3]; const void* Skip; Trace Result; } Entries[Capacity];
    int Count = 0;
    void Reset() { Count = 0; }
    bool Find(const float* start, const float* end, const void* skip, Trace& result) const {
        for (int i = 0; i < Count; ++i) {
            const auto& e = Entries[i];
            if (e.Skip == skip && !std::memcmp(e.Start, start, sizeof(e.Start)) && !std::memcmp(e.End, end, sizeof(e.End))) {
                result = e.Result; return true;
            }
        }
        return false;
    }
    void Store(const float* start, const float* end, const void* skip, const Trace& result) {
        if (Count == Capacity) return;
        auto& e = Entries[Count++];
        std::memcpy(e.Start, start, sizeof(e.Start)); std::memcpy(e.End, end, sizeof(e.End));
        e.Skip = skip; e.Result = result;
    }
};
// v34 applies falloff using the accumulated distance on EACH penetration segment.
// Preserve that legacy behavior; this is not CS:GO/CS2's penetration formula.
inline float Falloff(float damage, float range_modifier, float accumulated_distance) {
    return damage * std::pow(range_modifier, accumulated_distance / 500.f);
}
inline float Armor(float damage, float ratio, int armor, bool armored) {
    if (!armored || armor <= 0) return std::floor(damage);
    if (ratio <= 0.f || ratio > 3.f) ratio = 1.5f;
    float health = damage * ratio * .5f;
    if ((damage - health) * .5f > armor) health = damage - armor * 2.f;
    return std::floor(health);
}
inline bool Trusted(float damage, float distance, bool verified) {
    return damage > 0.f && distance > 0.f && verified;
}
}
