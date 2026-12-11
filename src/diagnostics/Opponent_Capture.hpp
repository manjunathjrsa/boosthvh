#pragma once
#include "Opponent_Capture_State.hpp"

Opponent_Capture_State Opponent_Capture;
inline unsigned long long Opponent_Capture_Run()
{
    static unsigned long long id = 0;
    if (!id) { FILETIME time; GetSystemTimeAsFileTime(&time); id = (static_cast<unsigned long long>(time.dwHighDateTime) << 32) | time.dwLowDateTime; }
    return id;
}
inline bool Opponent_Readable(const void* pointer, size_t bytes)
{
    MEMORY_BASIC_INFORMATION info{};
    if (!pointer || !VirtualQuery(pointer, &info, sizeof(info)) || info.State != MEM_COMMIT
        || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    const auto begin = reinterpret_cast<std::uintptr_t>(pointer);
    return begin + bytes >= begin && begin + bytes <= reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
}
inline bool Opponent_Capture_Match(int number)
{
    if (Interface_Opponent_Capture.Integer != 1 || Interface_Statistics_Log.Integer == 0 || number < 1 || number > 64) return false;
    const char* focus = Interface_Opponent_Capture_Name.String;
    if (!focus) return false;
    char bounded[64]{};
    for (unsigned i = 0; i < 63; ++i)
    {
        if (!Opponent_Readable(focus + i, 1)) return false;
        bounded[i] = focus[i]; if (!bounded[i]) break;
    }
    Opponent_Capture.Configure(V7_Session, bounded);
    auto& slot = Opponent_Capture.Slots[number];
    const float now = (*(Global_Variables_Structure**)607726732)->Real_Time;
    if (!AA_Finite(now)) return false;
    if (now >= slot.Name_Time && now - slot.Name_Time < .5f) return slot.Bound;
    char info[132]{}; Statistics_Get_Name(number, info); info[31] = 0;
    slot.Name_Time = now;
    const bool was_bound = slot.Bound;
    if (!slot.Match(info, Opponent_Capture.Focus)) return false;
    if (!was_bound) Statistics_Log("OPP CAP BIND -> run %016llX session %u slot %d generation %u name %s | received angles and event observations only; opponent resolver internals unavailable",
        Opponent_Capture_Run(), V7_Session, number, slot.Generation, slot.Name);
    return true;
}
inline void Opponent_Capture_Reset(int number)
{
    if (number > 0 && number < 65) Opponent_Capture.Slots[number].Reset();
}
inline void Opponent_Capture_Snapshot(int number, void* entity)
{
    if (!Opponent_Capture_Match(number) || !Opponent_Readable(entity, 4132)) return;
    const auto player = reinterpret_cast<unsigned>(entity);
    if (*reinterpret_cast<void**>(player) != reinterpret_cast<void*>(607350148)) return;
    auto& slot = Opponent_Capture.Slots[number]; auto& data = Players_Data[number];
    Opponent_Capture_Sample sample;
    sample.Simulation = *reinterpret_cast<float*>(player + 104);
    const float pitch_field = *reinterpret_cast<float*>(player + 4124);
    const bool rewritten = data.Pitch_Written != 0 && pitch_field == data.Pitch_Applied;
    sample.Pitch = rewritten ? data.Network_Pitch : pitch_field;
    sample.Yaw = *reinterpret_cast<float*>(player + 4128);
    sample.Flags = *reinterpret_cast<unsigned*>(player + 692);
    std::memcpy(sample.Origin, reinterpret_cast<void*>(player + 668), sizeof(sample.Origin));
    const auto* velocity = reinterpret_cast<float*>(player + 224);
    if (!AA_Finite(sample.Simulation) || std::fabs(sample.Simulation) > 1e8f
        || !AA_Finite(sample.Pitch) || std::fabs(sample.Pitch) > 4096.f
        || !AA_Finite(sample.Yaw) || std::fabs(sample.Yaw) > 4096.f) return;
    for (int i = 0; i < 3; ++i) if (!AA_Finite(sample.Origin[i]) || std::fabs(sample.Origin[i]) > 1e7f
        || !AA_Finite(velocity[i]) || std::fabs(velocity[i]) > 10000.f) return;
    const float previous_sim = slot.Has_Sample ? slot.Last.Simulation : sample.Simulation;
    if (!slot.Observe(sample)) return;
    const auto* globals = *(Global_Variables_Structure**)607726732;
    if (!Opponent_Capture.Allow(globals->Real_Time)) return;
    float feet = 0.f, goal = 0.f, render = 0.f;
    const auto stored = *reinterpret_cast<unsigned*>(player + 3968);
    const auto state = stored >= 148 ? stored - 148 : 0u;
    const bool animation = state && Opponent_Readable(reinterpret_cast<void*>(state), 72)
        && *reinterpret_cast<void**>(state + 20) == entity;
    if (animation)
    { goal = *reinterpret_cast<float*>(state + 32); feet = *reinterpret_cast<float*>(state + 36); render = *reinterpret_cast<float*>(state + 64); }
    const bool animation_valid = animation && AA_Finite(goal) && AA_Finite(feet) && AA_Finite(render)
        && std::fabs(goal) <= 4096.f && std::fabs(feet) <= 4096.f && std::fabs(render) <= 4096.f;
    if (!animation_valid) goal = feet = render = 0.f;
    const float dt = globals->Interval_Per_Tick;
    const float ticks = AA_Finite(dt) && dt >= .001f && dt <= .05f ? (sample.Simulation - previous_sim) / dt : 0.f;
    float relative_yaw = 0.f;
    const auto mine = *reinterpret_cast<unsigned*>(607867332);
    bool bearing = mine && Opponent_Readable(reinterpret_cast<void*>(mine + 668), 12);
    if (bearing)
    {
        const float x = *reinterpret_cast<float*>(mine + 668), y = *reinterpret_cast<float*>(mine + 672);
        bearing = AA_Finite(x) && AA_Finite(y);
        if (bearing) relative_yaw = AA_Wrap(sample.Yaw - std::atan2(y - sample.Origin[1], x - sample.Origin[0]) * 57.2957795f);
    }
    Statistics_Log("OPP CAP JSON -> {\"kind\":\"snapshot\",\"run\":\"%016llX\",\"session\":%u,\"slot\":%d,\"generation\":%u,\"name\":\"%s\",\"seq\":%u,\"real\":%.6f,\"sim\":%.6f,\"sim_gap_ticks\":%.3f,\"pitch\":%.4f,\"yaw\":%.4f,\"pitch_preserved\":%d,\"to_me_valid\":%d,\"yaw_to_me\":%.4f,\"origin\":[%.3f,%.3f,%.3f],\"velocity\":[%.3f,%.3f,%.3f],\"flags\":%u,\"local_anim_valid\":%d,\"local_goal\":%.4f,\"local_feet\":%.4f,\"local_render\":%.4f,\"dropped\":%u}",
        Opponent_Capture_Run(), V7_Session, number, slot.Generation, slot.Name, slot.Samples, globals->Real_Time, sample.Simulation, ticks,
        sample.Pitch, sample.Yaw, rewritten, bearing, relative_yaw, sample.Origin[0], sample.Origin[1], sample.Origin[2], velocity[0], velocity[1], velocity[2],
        sample.Flags, animation_valid, goal, feet, render, Opponent_Capture.Dropped);
}
inline void Opponent_Capture_Event(void* event, const char* type, int local)
{
    const bool fire = !std::strcmp(type, "weapon_fire"), impact = !std::strcmp(type, "bullet_impact");
    const bool hurt = !std::strcmp(type, "player_hurt"), death = !std::strcmp(type, "player_death");
    if (Interface_Opponent_Capture.Integer != 1 || !(fire || impact || hurt || death)) return;
    if (!Opponent_Readable(event, 4)) return;
    const auto* methods = *reinterpret_cast<const unsigned* const*>(event);
    if (!Opponent_Readable(methods, 9 * 4)) return;
    if (methods[1] != 0x200acf10 || methods[6] != 0x200ace80) return;
    using Integer = int(__thiscall*)(void*, const char*, int);
    using Index = int(__thiscall*)(void*, int);
    const auto integer = reinterpret_cast<Integer>(0x200ace80);
    const auto index = reinterpret_cast<Index>(537020000);
    const int userid = integer(event, "userid", 0), victim = index(reinterpret_cast<void*>(540435380), userid);
    const int attacker_id = hurt || death ? integer(event, "attacker", 0) : userid;
    const int attacker = hurt || death ? index(reinterpret_cast<void*>(540435380), attacker_id) : victim;
    const int opponent = (hurt || death) && attacker == local ? victim : attacker;
    if (opponent == local || !Opponent_Capture_Match(opponent)) return;
    auto& slot = Opponent_Capture.Slots[opponent];
    const float now = (*(Global_Variables_Structure**)607726732)->Real_Time;
    if (fire) { ++slot.Fires; slot.Fire_Time = now; }
    if (!Opponent_Capture.Allow(now, true)) return;
    char weapon[65]{}; char bounded_weapon[25] = "unknown";
    if (methods[8] == 0x200acea0)
    {
        using String = const char*(__thiscall*)(void*, const char*, const char*);
        const auto text = reinterpret_cast<String>(0x200acea0)(event, "weapon", "unknown");
        if (text) for (unsigned i = 0; i < 24; ++i)
        {
            if (!Opponent_Readable(text + i, 1)) break;
            bounded_weapon[i] = text[i]; bounded_weapon[i + 1] = 0; if (!text[i]) break;
        }
    }
    Opponent_JSON_Name(bounded_weapon, weapon);
    float point[3]{}; bool exact_impact = impact && methods[7] == 0x200ace90;
    if (exact_impact)
    {
        using Float = float(__thiscall*)(void*, const char*, float);
        auto get = reinterpret_cast<Float>(0x200ace90);
        point[0] = get(event, "x", 0.f); point[1] = get(event, "y", 0.f); point[2] = get(event, "z", 0.f);
        for (float coordinate : point) if (!AA_Finite(coordinate)) exact_impact = false;
    }
    if (!exact_impact) point[0] = point[1] = point[2] = 0.f;
    float eye[3]{};
    const auto shooter = attacker > 0 && attacker < 65
        ? *reinterpret_cast<void**>(607973860u + ((static_cast<unsigned>(attacker) - 4097u) << 4)) : nullptr;
    bool eye_known = (fire || impact) && shooter && Opponent_Readable(shooter, 4132)
        && *reinterpret_cast<void**>(shooter) == reinterpret_cast<void*>(607350148);
    if (eye_known)
    {
        using Eye = void(__thiscall*)(void*, float*);
        reinterpret_cast<Eye>(604058320)(shooter, eye);
        for (float coordinate : eye) if (!AA_Finite(coordinate) || std::fabs(coordinate) > 1e7f) eye_known = false;
    }
    if (!eye_known) eye[0] = eye[1] = eye[2] = 0.f;
    Defense_Context mine;
    const float history_time = Statistics_Anti_Aim_Lag();
    const bool historical = Defense_Packet_History.Find(history_time, mine, .25f) && mine.Eye_Angles_Known;
    Statistics_Log("OPP CAP JSON -> {\"kind\":\"%s\",\"run\":\"%016llX\",\"session\":%u,\"slot\":%d,\"generation\":%u,\"name\":\"%s\",\"seq\":%u,\"real\":%.6f,\"userid\":%d,\"attacker\":%d,\"victim\":%d,\"local\":%d,\"latest_fire\":%u,\"fire_age\":%.4f,\"weapon\":\"%s\",\"damage\":%d,\"hitgroup\":%d,\"headshot\":%d,\"impact_valid\":%d,\"impact\":[%.4f,%.4f,%.4f],\"eye_valid\":%d,\"eye_estimate\":[%.3f,%.3f,%.3f],\"my_history\":%d,\"my_pitch\":%.3f,\"my_yaw\":%.3f,\"my_choked\":%d,\"my_movement\":%d,\"my_firing\":%d,\"my_model\":%d,\"my_guided\":%d,\"my_configured\":%d,\"my_mixed\":%d,\"my_input\":%u,\"my_configuration\":%u,\"my_history_age\":%.4f,\"my_speed\":%.3f,\"dropped\":%u}",
        type, Opponent_Capture_Run(), V7_Session, opponent, slot.Generation, slot.Name, ++Opponent_Capture.Events, now,
        opponent == attacker ? attacker_id : userid, attacker, (hurt || death) ? victim : 0, local,
        slot.Fires, now - slot.Fire_Time, weapon, hurt ? integer(event, "dmg_health", 0) : 0,
        hurt ? integer(event, "hitgroup", 0) : 0, death ? integer(event, "headshot", 0) : 0,
        exact_impact, point[0], point[1], point[2], eye_known, eye[0], eye[1], eye[2], historical, mine.Eye_Angles[0], mine.Eye_Angles[1],
        mine.Choked, mine.Movement, mine.Firing, mine.AA_Model_Mode, mine.AA_Model_Guided, mine.AA_Model_Configured, mine.AA_Model_Mode_Mixed,
        historical ? mine.Input_Command : 0u, historical ? mine.Configuration : 0u,
        historical ? history_time - mine.Time : -1.f, historical ? mine.Speed : -1.f, Opponent_Capture.Dropped);
}
