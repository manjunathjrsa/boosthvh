#pragma once
#include "Defense_Sampling.hpp"

struct Defense_Runtime_Threat
{
    void* Entity = nullptr;
    void* Weapon = nullptr;
    int Number = 0;
    unsigned Generation = 0;
    float Origin[3]{}, Velocity[3]{}, Eye[3]{}, Score = 0.f, Height = 72.f;
    bool Air = false;
};
struct Defense_Runtime_Scene
{
    Defense_Runtime_Threat Threats[3]{};
    int Count = 0;
    float Head_Z = 64.f, Radius = 12.f;
    unsigned Model = 0, Set = 0;
};

inline bool Defense_Read_Eye(void* player, const float* origin, float* eye)
{
    using Eye_Type = void(__thiscall*)(void*, float*);
    Eye_Type(604058320)(player, eye);
    if (!Defense_Vector_Valid(eye)) return false;
    const float z = eye[2] - origin[2];
    return z >= 20.f && z <= 85.f;
}

inline Defense_Runtime_Scene Defense_Collect(void* local, const float* origin, int primary)
{
    Defense_Runtime_Scene scene;
    auto* globals = *(Global_Variables_Structure**)607726732;
    if (!local || !globals || !Defense_Vector_Valid(origin)) return scene;
    float eye[3]{};
    const bool duck = (*reinterpret_cast<int*>(reinterpret_cast<unsigned>(local) + 0x2B4) & 2) != 0;
    scene.Head_Z = duck ? 46.f : 64.f;
    if (Defense_Read_Eye(local, origin, eye)) scene.Head_Z = eye[2] - origin[2];
    // Use fresh cached native head geometry, never rebuild or mutate the rig.
    const unsigned address = reinterpret_cast<unsigned>(local);
    const int bones = *reinterpret_cast<int*>(address + 0x67c);
    const unsigned matrices = *reinterpret_cast<unsigned*>(address + 0x670);
    Studio_Model_View model;
    if (model.Read(local))
    {
        scene.Model = model.Header; scene.Set = model.Set;
        if (model.Head >= 0 && model.Head_Bone >= 0 && model.Head_Bone < bones && bones <= 128 && matrices
            && *reinterpret_cast<int*>(address + 0x498) == *reinterpret_cast<int*>(0x243b0a50)
            && (*reinterpret_cast<unsigned*>(address + 0x4ac) & 0x100u)
            && Opponent_Readable(reinterpret_cast<void*>(matrices), bones * 48))
        {
            const auto* matrix = reinterpret_cast<const float (*)[4]>(matrices + model.Head_Bone * 48);
            const auto* low = model.Minimum(model.Head); const auto* high = model.Maximum(model.Head);
            float center[3]{};
            if (Diagnostic_Bone_Matrix_Valid(matrix) && Defense_Vector_Valid(low, 100.f) && Defense_Vector_Valid(high, 100.f))
            {
                for (int axis = 0; axis < 3; ++axis)
                {
                    center[axis] = matrix[axis][3];
                    for (int j = 0; j < 3; ++j) center[axis] += matrix[axis][j] * (low[j] + high[j]) * .5f;
                }
                if (Defense_Vector_Valid(center) && center[2] - origin[2] >= 25.f && center[2] - origin[2] <= 85.f)
                {
                    scene.Head_Z = center[2] - origin[2];
                    scene.Radius = std::clamp(std::hypot(center[0] - origin[0], center[1] - origin[1]) + 4.f, 6.f, 20.f);
                }
            }
        }
    }
    const int team = *reinterpret_cast<int*>(address + 144);
    for (int number = 1; number <= globals->Maximum_Clients && number < 65; ++number)
    {
        if (Players_Data[number].Priority == -1) continue;
        void* enemy = *(void**)((unsigned)607973860 + ((number - 4097) << 4));
        const unsigned e = reinterpret_cast<unsigned>(enemy);
        if (!enemy || enemy == local || *reinterpret_cast<char*>(e + 135) || *reinterpret_cast<char*>(e + 320)
            || *reinterpret_cast<int*>(e + 144) == team) continue;
        Defense_Runtime_Threat threat;
        threat.Entity = enemy; threat.Number = number; threat.Generation = V7_Combat_Generation[number];
        for (int axis = 0; axis < 3; ++axis)
        { threat.Origin[axis] = reinterpret_cast<float*>(e + 668)[axis]; threat.Velocity[axis] = reinterpret_cast<float*>(e + 224)[axis]; }
        if (!Defense_Vector_Valid(threat.Origin) || !Defense_Vector_Valid(threat.Velocity, 4000.f)
            || !Defense_Read_Eye(enemy, threat.Origin, threat.Eye)) continue;
        using Weapon_Type = void*(__thiscall*)(void*);
        threat.Weapon = Weapon_Type(604036352)(enemy);
        threat.Height = (*reinterpret_cast<int*>(e + 0x2B4) & 2) ? 54.f : 72.f;
        threat.Air = *reinterpret_cast<void**>(e + 456) == INVALID_HANDLE_VALUE;
        const float distance = std::hypot(origin[0] - threat.Origin[0], origin[1] - threat.Origin[1]);
        const bool recent = number == Anti_Aim_Threat && globals->Real_Time >= Anti_Aim_Threat_Time
            && globals->Real_Time - Anti_Aim_Threat_Time < 3.f;
        threat.Score = (number == primary ? 100000.f : 0.f) + (recent ? 10000.f : 0.f)
            + 100.f * std::clamp(Players_Data[number].Priority, 0, 10) + 1000.f / (1.f + distance);
        int slot = scene.Count;
        for (int i = 0; i < scene.Count; ++i) if (threat.Score > scene.Threats[i].Score) { slot = i; break; }
        if (slot >= 3) continue;
        for (int i = (std::min)(scene.Count, 2); i > slot; --i) scene.Threats[i] = scene.Threats[i - 1];
        scene.Threats[slot] = threat; scene.Count = (std::min)(3, scene.Count + 1);
    }
    return scene;
}

inline bool Defense_Project_Player(void* entity, const float* origin, const float* velocity,
    float interval, int ticks, bool air, float height, float* out)
{
    return Defense_Project(origin, velocity, interval, ticks, air,
        [&](const float* from, const float* to, float& fraction)
        {
            float begin[3] = {from[0], from[1], from[2] + .03125f}, end[3] = {to[0], to[1], to[2] + .03125f};
            Autowall_Trace_Structure hit{};
            Strafe_Trace_Hull(begin, end, entity, height, &hit);
            fraction = hit.Fraction;
            return !hit.Start_Solid && !hit.All_Solid;
        }, out);
}

inline int Defense_Runtime_Cover(void* local, const float* origin, int primary)
{
    const auto scene = Defense_Collect(local, origin, primary);
    auto* globals = *(Global_Variables_Structure**)607726732;
    if (!globals || scene.Count == 0 || primary <= 0) return 0;
    const Defense_Runtime_Threat* faced = nullptr;
    for (int i = 0; i < scene.Count; ++i) if (scene.Threats[i].Number == primary) faced = &scene.Threats[i];
    if (!faced) return 0;
    const float dx = faced->Origin[0] - origin[0], dy = faced->Origin[1] - origin[1];
    const float length = std::hypot(dx, dy);
    if (length < 16.f) return 0;
    struct Cache
    {
        Defense_Runtime_Scene Scene{}; float Origin[3]{}, Time = -1.f, Interval = 0.f; int Primary = 0, Side = 0; unsigned Session = 0;
    };
    static Cache cache;
    bool match = cache.Interval == globals->Interval_Per_Tick && cache.Session == V7_Session && cache.Primary == primary && cache.Scene.Count == scene.Count
        && cache.Scene.Model == scene.Model && cache.Scene.Set == scene.Set
        && globals->Real_Time >= cache.Time && globals->Real_Time - cache.Time <= .05f
        && std::fabs(cache.Scene.Head_Z - scene.Head_Z) < 1.f && std::fabs(cache.Scene.Radius - scene.Radius) < 1.f;
    for (int axis = 0; axis < 3; ++axis) match &= std::fabs(origin[axis] - cache.Origin[axis]) <= 2.f;
    for (int i = 0; i < scene.Count; ++i)
    {
        const auto& a = scene.Threats[i]; const auto& b = cache.Scene.Threats[i];
        match &= a.Entity == b.Entity && a.Weapon == b.Weapon && a.Generation == b.Generation && a.Air == b.Air && a.Height == b.Height;
        for (int axis = 0; axis < 3; ++axis)
            match &= std::fabs(a.Origin[axis] - b.Origin[axis]) <= 2.f && std::fabs(a.Eye[axis] - b.Eye[axis]) <= 2.f
                && std::fabs(a.Velocity[axis] - b.Velocity[axis]) <= 10.f;
    }
    if (match) return cache.Side;
    Defense_Cover_Risk risk;
    const double start = V7_Now_Ms();
    for (int i = 0; i < scene.Count && risk.Known; ++i)
    {
        const auto& threat = scene.Threats[i];
        float projected[3];
        if (!Defense_Project_Player(threat.Entity, threat.Origin, threat.Velocity, globals->Interval_Per_Tick, 3,
            threat.Air, threat.Height, projected)) { risk.Known = false; break; }
        for (int future = 0; future < 2 && risk.Known; ++future)
        {
            float eye[3]; for (int axis = 0; axis < 3; ++axis)
                eye[axis] = threat.Eye[axis] + (future ? projected[axis] - threat.Origin[axis] : 0.f);
            float damage[2]{};
            for (int side = 0; side < 2; ++side)
            {
                if (V7_Now_Ms() - start > 1.0) { risk.Known = false; break; }
                const float sign = side == 0 ? 1.f : -1.f;
                float point[3] = {origin[0] - sign * dy / length * scene.Radius,
                    origin[1] + sign * dx / length * scene.Radius, origin[2] + scene.Head_Z};
                if (threat.Weapon)
                {
                    float direction[3]; float distance = 0.f;
                    for (int axis = 0; axis < 3; ++axis) { direction[axis] = point[axis] - eye[axis]; distance += direction[axis] * direction[axis]; }
                    distance = std::sqrt(distance);
                    if (distance < 1.f) { risk.Known = false; break; }
                    for (float& component : direction) component /= distance;
                    int group = 0; __int8 penetrated = 0;
                    damage[side] = Autowall_Damage(eye, direction, threat.Entity, threat.Weapon, local, &group, &penetrated, distance);
                }
                else
                {
                    // A missing weapon cannot certify that cover stops its bullets.
                    risk.Known = false; break;
                }
            }
            if (risk.Known) risk.Add(damage[0], damage[1]);
        }
    }
    const int previous = cache.Session == V7_Session && cache.Primary == primary && globals->Real_Time >= cache.Time
        && globals->Real_Time - cache.Time <= .15f ? cache.Side : 0;
    const int side = risk.Side(previous);
    cache.Interval = globals->Interval_Per_Tick; cache.Scene = scene; cache.Primary = primary; cache.Side = side; cache.Time = globals->Real_Time; cache.Session = V7_Session;
    for (int axis = 0; axis < 3; ++axis) cache.Origin[axis] = origin[axis];
    return side;
}

inline Defense_Peek_State Defense_Runtime_Peek(void* local, const float* origin, const float* networked, const float* velocity, float interval)
{
    Defense_Peek_State result;
    const auto scene = Defense_Collect(local, origin, Anti_Aim_Primary);
    if (scene.Count == 0 || !Defense_Vector_Valid(networked)) return result;
    const unsigned address = reinterpret_cast<unsigned>(local);
    float ahead[3];
    if (!Defense_Project_Player(local, origin, velocity, interval, 3,
        *reinterpret_cast<void**>(address + 456) == INVALID_HANDLE_VALUE,
        (*reinterpret_cast<int*>(address + 0x2B4) & 2) ? 54.f : 72.f, ahead)) return result;
    float predicted[3][3];
    for (int i = 0; i < scene.Count; ++i)
    {
        const auto& threat = scene.Threats[i];
        if (!Defense_Project_Player(threat.Entity, threat.Origin, threat.Velocity, interval, 3,
            threat.Air, threat.Height, predicted[i])) return {};
    }
    const double start = V7_Now_Ms();
    return Defense_Sample_Peek(scene.Count, [&](int enemy, int sample, int height, bool& visible)
    {
        if (V7_Now_Ms() - start > .75) return false;
        const auto& threat = scene.Threats[enemy];
        const float* position = sample == 0 ? origin : sample == 1 ? networked : ahead;
        float eye[3]; for (int axis = 0; axis < 3; ++axis)
            eye[axis] = threat.Eye[axis] + (sample == 2 ? predicted[enemy][axis] - threat.Origin[axis] : 0.f);
        const float offset = height == 0 ? scene.Head_Z : height == 1 ? scene.Head_Z * .55f : 10.f;
        float point[3] = {position[0], position[1], position[2] + offset};
        Autowall_Trace_Structure hit{};
        Autowall_Trace_Line_World(eye, point, &hit);
        if (!Prediction_Time_Finite(hit.Fraction) || hit.Fraction < 0.f || hit.Fraction > 1.f || hit.Start_Solid || hit.All_Solid) return false;
        visible = hit.Fraction >= .98f;
        return true;
    });
}
