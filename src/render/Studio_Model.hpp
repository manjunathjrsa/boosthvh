#pragma once

constexpr int Studio_Bones_Hitbox = 0x100;

// Layout shared by the existing v34 studio readers. Cache definitions, never
// eye-dependent visibility or bone transforms. A changed set gets its own key.
struct Studio_Model_View
{
    unsigned int Header = 0, Set = 0, Hitboxes = 0;
    int Set_Index = 0, Count = 0, Head = -1, Head_Bone = -1;
    bool Read(void* entity)
    {
        *this = {};
        Head = Head_Bone = -1;
        using Get_Header = void*(__thiscall*)(void*);
        auto** pointer = static_cast<void**>(Get_Header(604188448)(entity));
        if (!pointer || !*pointer) return false;
        Header = reinterpret_cast<unsigned int>(*pointer);
        const int sets = *reinterpret_cast<int*>(Header + 172);
        if (sets <= 0 || sets > 32) return false;
        // Recovered DT_BaseAnimating::m_nHitboxSet for the build-gated client.
        Set_Index = *reinterpret_cast<int*>(reinterpret_cast<unsigned int>(entity) + 0x46c);
        if (Set_Index < 0 || Set_Index >= sets) return false;
        Set = Header + *reinterpret_cast<int*>(Header + 176) + Set_Index * 12;
        Count = *reinterpret_cast<int*>(Set + 4);
        if (Count <= 0 || Count > 64) return false;
        Hitboxes = Set + *reinterpret_cast<int*>(Set + 8);
        const int number = *reinterpret_cast<int*>(reinterpret_cast<unsigned int>(entity) + 80);
        if (number > 0 && number < 65
            && (V7_Model_Headers[number] != Header || V7_Model_Sets[number] != Set))
        {
            if (V7_Model_Headers[number]) Players_Data[number].Memory_Tolerance = 0;
            ++V7_Model_Epoch[number];
            V7_Model_Headers[number] = Header; V7_Model_Sets[number] = Set;
        }
        struct Definition { unsigned int Header = 0, Set = 0, Boxes = 0; int Count = 0, Head = -1, Bone = -1; };
        static Definition cache[32];
        static unsigned int next = 0;
        for (const auto& entry : cache)
            if (entry.Header == Header && entry.Set == Set && entry.Boxes == Hitboxes && entry.Count == Count)
            {
                if (entry.Head < 0) return true;
                const auto at = Hitboxes + entry.Head * 68;
                if (*reinterpret_cast<int*>(at) == entry.Bone && *reinterpret_cast<int*>(at + 4) == 1)
                { Head = entry.Head; Head_Bone = entry.Bone; return true; }
            }
        for (int box = 0; box < Count; ++box)
        {
            const auto at = Hitboxes + box * 68;
            const int bone = *reinterpret_cast<int*>(at);
            if (*reinterpret_cast<int*>(at + 4) == 1 && bone >= 0 && bone < 128)
            { Head = box; Head_Bone = bone; break; }
        }
        cache[next++ % 32] = {Header, Set, Hitboxes, Count, Head, Head_Bone};
        return true;
    }
    float* Minimum(int box) const { return reinterpret_cast<float*>(Hitboxes + box * 68 + 8); }
    float* Maximum(int box) const { return reinterpret_cast<float*>(Hitboxes + box * 68 + 20); }
};
