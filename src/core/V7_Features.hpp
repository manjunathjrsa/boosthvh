#pragma once

inline bool V7_Readable(const void* pointer, size_t bytes)
{
    if (!pointer || !bytes) return false;
    MEMORY_BASIC_INFORMATION info{};
    if (!VirtualQuery(pointer, &info, sizeof(info)) || info.State != MEM_COMMIT
        || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    const auto start = reinterpret_cast<std::uintptr_t>(pointer);
    return start + bytes >= start && start + bytes <= reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
}

int V7_Weapon_Index(void* weapon)
{
    if (!weapon) return 0;
    using Get_Data = void*(__thiscall*)(void*);
    const auto data = reinterpret_cast<std::uintptr_t>(Get_Data(604037872)(weapon));
    if (!data) return 0;
    for (int i = 1; i < V7_Weapon_Count; ++i) if (V7_Weapons[i].Data == data) return i;
    // IClientNetworkable +8, GetClientClass slot 2. Both the call target and
    // class name must belong to readable/executable regions of this client.
    const auto networkable = reinterpret_cast<unsigned int>(weapon) + 8;
    if (!V7_Readable(reinterpret_cast<void*>(networkable), 4)) return 0;
    const auto table = *reinterpret_cast<unsigned int**>(networkable);
    if (!V7_Readable(table, 12) || table[2] < 0x24001000 || table[2] >= 0x242f2000) return 0;
    using Get_Class = void*(__thiscall*)(void*);
    auto* client_class = Get_Class(table[2])(reinterpret_cast<void*>(networkable));
    if (!V7_Readable(client_class, 12)) return 0;
    const char* name = *reinterpret_cast<const char**>(reinterpret_cast<unsigned int>(client_class) + 8);
    if (!V7_Readable(name, 48)) return 0;
    char stable[48]{}; int length = 0;
    for (; length < 47 && name[length]; ++length)
    {
        const char c = name[length];
        if (!(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '_') return 0;
        stable[length] = c;
    }
    if (!length || length >= 47) return 0;
    for (int i = 1; i < V7_Weapon_Count; ++i)
        if (!strcmp(stable, V7_Weapons[i].Class)) { V7_Weapons[i].Data = data; return i; }
    if (V7_Weapon_Count >= 32) return 0;
    const int index = V7_Weapon_Count++;
    strcpy_s(V7_Weapons[index].Class, stable); V7_Weapons[index].Data = data;
    Statistics_Log("WEAPON PROFILE -> slot %d | verified network class %s", index, stable);
    return index;
}

int V7_Model_First_Group(const Studio_Model_View& model, float (*bones)[3][4], float* eye, float* ray)
{
    float nearest = 1e30f; int group = -1;
    for (int box = 0; box < model.Count; ++box)
    {
        const unsigned int at = model.Hitboxes + box * 68;
        const int bone = *reinterpret_cast<int*>(at);
        if (bone < 0 || bone >= 128) continue;
        const float distance = Lag_Records_Ray_Box(eye, ray, bones[bone], model.Minimum(box), model.Maximum(box));
        if (distance >= 0.f && distance < nearest) { nearest = distance; group = *reinterpret_cast<int*>(at + 4); }
    }
    return group;
}

void V7_Update_Options(void* player)
{
    using Get_Weapon = void*(__thiscall*)(void*);
    V7_Current_Weapon = V7_Weapon_Index(Get_Weapon(604036352)(player));
    auto& row = V7_Weapons[V7_Current_Weapon];
    const bool active = V7_Current_Weapon && row.Enabled.Integer;
    auto number = [&](const Interface_Structure& field, float global) { return active && field.Floating_Point >= 0.f ? field.Floating_Point : global; };
    V7_Effective.Damage = number(row.Damage, Interface_Autowall_Minimum_Damage.Floating_Point);
    V7_Effective.Scale = std::clamp(number(row.Scale, Interface_Hitscan_Point_Scale.Floating_Point), 0.f, 1.f);
    V7_Effective.Coverage = std::clamp(static_cast<int>(number(row.Coverage, static_cast<float>(Interface_Safe_Point.Integer))), 0, 2);
    V7_Effective.Spread = std::clamp(number(row.Spread, Interface_V7_Spread_Minimum.Floating_Point), 0.f, 1.f);
    V7_Effective.Stop = number(row.Stop, static_cast<float>(Interface_V7_Auto_Stop.Integer)) > 0.f;
    V7_Effective.Scope = number(row.Scope, static_cast<float>(Interface_V7_Auto_Scope.Integer)) > 0.f;
    const bool toggle = Interface_V7_Bind_Toggle.Integer != 0;
    V7_Damage_Active = V7_Bind_Active(V7_Damage_Bind, Interface_V7_Damage_Key.Integer, toggle);
    V7_Body_Active = V7_Bind_Active(V7_Body_Bind, Interface_V7_Body_Key.Integer, toggle);
    const bool defense_input_allowed = (Interface_V7_Left_Key.Integer || Interface_V7_Right_Key.Integer
        || Interface_V7_Back_Key.Integer || Interface_V7_Invert_Key.Integer) && V7_Gameplay_Key_Input_Allowed();
    const bool left = V7_Bind_Active(V7_Left_Bind, Interface_V7_Left_Key.Integer, toggle, defense_input_allowed);
    const bool right = V7_Bind_Active(V7_Right_Bind, Interface_V7_Right_Key.Integer, toggle, defense_input_allowed);
    const bool back = V7_Bind_Active(V7_Back_Bind, Interface_V7_Back_Key.Integer, toggle, defense_input_allowed);
    V7_Manual_Direction = 0;
    unsigned int newest = 0;
    if (left) { newest = V7_Left_Bind.Stamp; V7_Manual_Direction = 1; }
    if (right && V7_Right_Bind.Stamp >= newest) { newest = V7_Right_Bind.Stamp; V7_Manual_Direction = 2; }
    if (back && V7_Back_Bind.Stamp >= newest) V7_Manual_Direction = 3;
    V7_Invert = V7_Bind_Active(V7_Invert_Bind, Interface_V7_Invert_Key.Integer, toggle, defense_input_allowed);
}

bool V7_Can_Charge()
{
    auto* player = *reinterpret_cast<void**>(607867332);
    if (!player || !*reinterpret_cast<void**>(540608912) || V7_Menu_Open || V7_Profile_Editing || V7_Peek.Anchored) return false;
    if (Circle_Strafe_Key_Down()) return false;
    DWORD foreground = 0; GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    if (foreground != GetCurrentProcessId()) return false;
    const auto base = reinterpret_cast<unsigned int>(player);
    if (*reinterpret_cast<unsigned char*>(base + 135) || *reinterpret_cast<unsigned char*>(base + 308) != 2
        || *reinterpret_cast<void**>(base + 456) == INVALID_HANDLE_VALUE) return false;
    auto* globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
    const float now = globals->Real_Time;
    const float* velocity = reinterpret_cast<float*>(base + 224);
    if (std::hypot(velocity[0], velocity[1]) >= 5.f || now - V7_Last_Incoming < .5f || now - V7_Last_Shot < .35f) return false;
    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) || (GetAsyncKeyState(VK_RBUTTON) & 0x8000)
        || (GetAsyncKeyState('E') & 0x8000) || (GetAsyncKeyState('R') & 0x8000)) return false;
    const int movement_keys[] = {'W', 'A', 'S', 'D', VK_SPACE, VK_CONTROL};
    for (const int key : movement_keys)
        if (GetAsyncKeyState(key) & 0x8000) return false;
    struct Charge_Enemy { float Distance; const float* Origin; bool Ducked; };
    Charge_Enemy nearest[8]{};
    int count = 0;
    const auto* origin = reinterpret_cast<float*>(base + 668);
    for (int number = 1; number <= globals->Maximum_Clients && number < 65; ++number)
    {
        auto* enemy = *reinterpret_cast<void**>(607973860u + ((number - 4097) << 4));
        if (!enemy || enemy == player) continue;
        const auto at = reinterpret_cast<unsigned int>(enemy);
        if (*reinterpret_cast<unsigned char*>(at + 135) || *reinterpret_cast<unsigned char*>(at + 320)
            || *reinterpret_cast<int*>(at + 144) == *reinterpret_cast<int*>(base + 144)) continue;
        const float* other = reinterpret_cast<float*>(at + 668);
        const float distance = std::hypot(other[0] - origin[0], other[1] - origin[1]);
        if (distance < 250.f) return false;
        const Charge_Enemy candidate{distance, other, (*reinterpret_cast<int*>(at + 692) & 2) != 0};
        if (count < 8) nearest[count++] = candidate;
        else if (distance < nearest[7].Distance) nearest[7] = candidate;
        else continue;
        for (int index = count - 1; index > 0 && nearest[index].Distance < nearest[index - 1].Distance; --index)
            std::swap(nearest[index], nearest[index - 1]);
    }
    float from[3] = {origin[0], origin[1], origin[2] + ((*reinterpret_cast<int*>(base + 692) & 2) ? 46.f : 64.f)};
    for (int index = 0; index < count; ++index)
    {
        float to[3] = {nearest[index].Origin[0], nearest[index].Origin[1],
            nearest[index].Origin[2] + (nearest[index].Ducked ? 46.f : 64.f)};
        Autowall_Trace_Structure trace;
        Autowall_Trace_Line_World(from, to, &trace);
        if (trace.Fraction >= .999f) return false;
    }
    return true;
}

// Grounded auto-stop: brake only when a shot is about to be possible. It used to brake whenever Sorted_Target_List
// was not empty, but that list is every alive enemy the server sends (seen or not), and at this point of the command
// it is still the previous command's: with auto-stop on, WASD was replaced by braking whenever anyone was in the PVS.
// Now: a gun with ammo that is ready within two ticks, and a clear line from my eyes to the head of one of the three
// nearest enemies. The entity list is read fresh (no pointers kept from the last command), at most three traces.
// r10: a clear line from my eyes to the head of one of the three nearest enemies (auto-stop, the takeoff guard). Who
// gets that enemy's number. The entity list is read fresh, at most three traces.
struct V7_Enemy_Candidate { void* Entity; float Distance; int Number; };

int V7_Collect_Nearest_Enemies(void* player, V7_Enemy_Candidate* nearest, int limit)
{
    auto* globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
    const auto base = reinterpret_cast<unsigned int>(player);
    int count = 0;
    const float* origin = reinterpret_cast<float*>(base + 668);
    for (int number = 1; number <= globals->Maximum_Clients && number < 65; ++number)
    {
        if (Players_Data[number].Priority == -1) continue;
        auto* enemy = *reinterpret_cast<void**>(607973860u + ((number - 4097) << 4));
        if (!enemy || enemy == player) continue;
        const auto at = reinterpret_cast<unsigned int>(enemy);
        if (*reinterpret_cast<unsigned char*>(at + 135) || *reinterpret_cast<unsigned char*>(at + 320)
            || *reinterpret_cast<int*>(at + 144) == *reinterpret_cast<int*>(base + 144)) continue;
        const float* other = reinterpret_cast<float*>(at + 668);
        const float distance = (other[0] - origin[0]) * (other[0] - origin[0])
            + (other[1] - origin[1]) * (other[1] - origin[1]) + (other[2] - origin[2]) * (other[2] - origin[2]);
        if (count < limit) nearest[count++] = {enemy, distance, number};
        else if (distance < nearest[limit - 1].Distance) nearest[limit - 1] = {enemy, distance, number};
        else continue;
        for (int index = count - 1; index > 0 && nearest[index].Distance < nearest[index - 1].Distance; --index)
            std::swap(nearest[index], nearest[index - 1]);
    }
    return count;
}

bool V7_Enemy_Sees_Me(void* player, int* who = nullptr)
{
    V7_Enemy_Candidate nearest[3]{};
    const int count = V7_Collect_Nearest_Enemies(player, nearest, 3);
    if (!count) return false;
    using Get_Eye_Position = void(__thiscall*)(void*, float*);
    float eye[3];
    Get_Eye_Position(604058320)(player, eye);
    for (int index = 0; index < count; ++index)
    {
        const auto at = reinterpret_cast<unsigned int>(nearest[index].Entity);
        const float* other = reinterpret_cast<float*>(at + 668);
        // m_fFlags (+0x2B4) FL_DUCKING: the head is about 18 units lower
        const float height = (*reinterpret_cast<int*>(at + 692) & 2) ? 46.f : 64.f;
        float head[3] = {other[0], other[1], other[2] + height};
        Autowall_Trace_Structure trace;
        Autowall_Trace_Line(eye, head, player, &trace);
        if (trace.Fraction >= .97f || trace.Entity == nearest[index].Entity)
        {
            if (who) *who = nearest[index].Number;
            return true;
        }
    }
    return false;
}

bool V7_Auto_Stop_Wanted(void* player)
{
    using Get_Weapon = void*(__thiscall*)(void*);
    void* weapon = Get_Weapon(604036352)(player);
    if (!weapon) return false;
    const auto gun = reinterpret_cast<unsigned int>(weapon);
    if (*reinterpret_cast<int*>(gun + 1780) == -1 || *reinterpret_cast<int*>(gun + 1788) <= 0) return false;
    auto* globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
    const auto base = reinterpret_cast<unsigned int>(player);
    const float ready = (std::max)(*reinterpret_cast<float*>(base + 2544), *reinterpret_cast<float*>(gun + 1720));
    if (!(ready <= Statistics_Server_Time + 2.f * globals->Interval_Per_Tick)) return false;
    if (V7_Enemy_Sees_Me(player)) return true;
    if (Interface_Autowall.Integer != 1) return false;
    V7_Enemy_Candidate nearest[2]{};
    const int count = V7_Collect_Nearest_Enemies(player, nearest, 2);
    if (!count) return false;
    using Get_Eye_Position = void(__thiscall*)(void*, float*);
    float eye[3];
    Get_Eye_Position(604058320)(player, eye);
    for (int index = 0; index < count; ++index)
    {
        void* enemy = nearest[index].Entity;
        const auto at = reinterpret_cast<unsigned int>(enemy);
        const float* other = reinterpret_cast<float*>(at + 668);
        const float height = (*reinterpret_cast<int*>(at + 692) & 2) ? 46.f : 64.f;
        float dir[3] = {other[0] - eye[0], other[1] - eye[1], other[2] + height - eye[2]};
        const float dist = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
        if (dist <= 1.f) continue;
        const float inv = 1.f / dist;
        dir[0] *= inv; dir[1] *= inv; dir[2] *= inv;
        __int32 unused_group = 0;
        __int8 penetrated = 0;
        float damage = Autowall_Damage(eye, dir, player, weapon, enemy, &unused_group, &penetrated, dist);
        if (damage <= 0.f) continue;
        damage = Autowall_Apply_Armor(damage * Autowall_Hitgroup_Multiplier(1), 1, weapon, enemy);
        if (damage >= Autowall_Required_Damage(enemy)) return true;
    }
    return false;
}

template <typename Command> void V7_Auto_Peek(Command* command, void* player, const float* origin, float move_yaw, bool manual_move)
{
    const bool key = V7_Bind_Active(V7_Peek_Bind, Interface_V7_Auto_Peek_Key.Integer, false);
    if (!key || *reinterpret_cast<void**>(reinterpret_cast<unsigned int>(player) + 456) == INVALID_HANDLE_VALUE)
    { V7_Peek.Reset(); return; }
    if (!V7_Peek.Anchored)
    {
        for (int axis = 0; axis < 3; ++axis) V7_Peek.Origin[axis] = origin[axis];
        V7_Peek.Anchored = true;
    }
    if (!V7_Peek.Returning) return;
    if (manual_move)
    { V7_Peek.Reset(); return; }
    const float dx = V7_Peek.Origin[0] - origin[0], dy = V7_Peek.Origin[1] - origin[1];
    const float distance = std::hypot(dx, dy);
    if (distance < 4.f) { V7_Peek.Returning = false; return; }
    if (distance > 256.f) { V7_Peek.Reset(); return; }
    float from[3] = {origin[0], origin[1], origin[2]}, to[3] = {V7_Peek.Origin[0], V7_Peek.Origin[1], origin[2]};
    Autowall_Trace_Structure trace;
    Strafe_Trace_Hull(from, to, player, (command->Buttons & 4) ? 54.f : 72.f, &trace);
    if (trace.Start_Solid || trace.Fraction < .95f) { V7_Peek.Reset(); return; }
    const float yaw = move_yaw * .0174532925f;
    const float speed = (std::min)(400.f, distance * 20.f);
    command->Move[0] = (std::cos(yaw) * dx + std::sin(yaw) * dy) / distance * speed;
    command->Move[1] = (std::sin(yaw) * dx - std::cos(yaw) * dy) / distance * speed;
}
