#pragma once

bool V7_Profile_Path(wchar_t* path, size_t capacity)
{
    const size_t length = strlen(V7_Profile_Name);
    if (!length || length > 32) return false;
    for (const char* at = V7_Profile_Name; *at; ++at)
        if (!((*at >= 'a' && *at <= 'z') || (*at >= 'A' && *at <= 'Z') || (*at >= '0' && *at <= '9') || *at == '_' || *at == '-')) return false;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&V7_Profile_Path), &module)) return false;
    wchar_t directory[MAX_PATH]{};
    const DWORD path_length = GetModuleFileNameW(module, directory, MAX_PATH);
    if (!path_length || path_length >= MAX_PATH) return false;
    auto* separator = wcsrchr(directory, L'\\'); if (!separator) return false; *separator = 0;
    wchar_t profiles[MAX_PATH]{};
    if (swprintf_s(profiles, L"%ls\\Profiles", directory) < 0) return false;
    if (!CreateDirectoryW(profiles, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    return swprintf_s(path, capacity, L"%ls\\%hs.ini", profiles, V7_Profile_Name) >= 0;
}

void Menu_Update_Bindings();

void V7_Save_Profile()
{
    Menu_Update_Bindings();
    wchar_t path[MAX_PATH];
    if (!V7_Profile_Path(path, MAX_PATH)) { strcpy_s(V7_Profile_Status, "Invalid profile name or folder"); return; }

    wchar_t directory[MAX_PATH];
    const wchar_t* separator = wcsrchr(path, L'\\');
    wchar_t pending[MAX_PATH];
    // Each save reserves its own file on the same volume as the destination.
    if (!separator || wcsncpy_s(directory, path, separator - path + 1) != 0
        || !GetTempFileNameW(directory, L"cwp", 0, pending))
    {
        strcpy_s(V7_Profile_Status, "Could not create profile snapshot");
        return;
    }

    bool ok = WritePrivateProfileStringW(L"Metadata", L"Version", L"1", pending) != 0;
    for (int i = 0; ok && i < V7_Setting_Count; ++i)
    {
        const auto& entry = V7_Settings[i];
        if (!entry.Included || !entry.Numeric) continue;
        wchar_t key[96], value[48];
        ok = _snwprintf_s(key, _TRUNCATE, L"%hs", entry.Name) >= 0
            && _snwprintf_s(value, _TRUNCATE, L"%.8g", entry.Value->Floating_Point) >= 0
            && WritePrivateProfileStringW(L"Settings", key, value, pending) != 0;
    }
    for (int i = 1; ok && i < V7_Weapon_Count; ++i)
    {
        wchar_t key[16], value[48];
        ok = _snwprintf_s(key, _TRUNCATE, L"%d", i) >= 0
            && _snwprintf_s(value, _TRUNCATE, L"%hs", V7_Weapons[i].Class) >= 0
            && WritePrivateProfileStringW(L"Weapons", key, value, pending) != 0;
    }
    if (ok && Interface_Wall_Tint.String)
    {
        wchar_t tint[96];
        ok = _snwprintf_s(tint, _TRUNCATE, L"%hs", Interface_Wall_Tint.String) >= 0
            && WritePrivateProfileStringW(L"Appearance", L"WallTint", tint, pending) != 0;
    }
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, pending);
    if (ok) ok = MoveFileExW(pending, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(pending);
    snprintf(V7_Profile_Status, sizeof(V7_Profile_Status), ok ? "Saved %s" : "Could not fully save %s", V7_Profile_Name);
    Statistics_Log("PROFILE -> %s", V7_Profile_Status);
}

void V7_Load_Profile()
{
    Menu_Update_Bindings();
    wchar_t path[MAX_PATH];
    if (!V7_Profile_Path(path, MAX_PATH) || GetPrivateProfileIntW(L"Metadata", L"Version", 0, path) != 1)
    { strcpy_s(V7_Profile_Status, "Profile missing or unsupported version"); return; }
    int slots[32]{};
    for (int stored = 1; stored < 32; ++stored)
    {
        wchar_t key[16], value[48]; swprintf_s(key, L"%d", stored);
        GetPrivateProfileStringW(L"Weapons", key, L"", value, 48, path);
        char name[48]{}; bool valid = value[0] != 0;
        for (int i = 0; i < 47 && value[i]; ++i)
        {
            const wchar_t c = value[i];
            if (!((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'_')) { valid = false; break; }
            name[i] = static_cast<char>(c);
        }
        if (!valid) continue;
        int runtime = 1;
        for (; runtime < V7_Weapon_Count; ++runtime) if (!strcmp(name, V7_Weapons[runtime].Class)) break;
        if (runtime == V7_Weapon_Count)
        {
            if (V7_Weapon_Count >= 32) continue;
            ++V7_Weapon_Count; strcpy_s(V7_Weapons[runtime].Class, name);
        }
        slots[runtime] = stored;
    }
    int applied = 0, rejected = 0;
    for (int i = 0; i < V7_Setting_Count; ++i)
    {
        const auto& entry = V7_Settings[i];
        if (!entry.Included || !entry.Numeric) continue;
        char name[96]; strcpy_s(name, entry.Name);
        if (!strncmp(name, "V7_Weapon_", 10))
        {
            int slot = -1; char field[32]{};
            if (sscanf_s(name, "V7_Weapon_%d_%31s", &slot, field, static_cast<unsigned int>(sizeof(field))) != 2
                || slot <= 0 || slot >= 32 || !slots[slot]) continue;
            snprintf(name, sizeof(name), "V7_Weapon_%02d_%s", slots[slot], field);
        }
        wchar_t key[96], value[64]; swprintf_s(key, L"%hs", name);
        GetPrivateProfileStringW(L"Settings", key, L"", value, 64, path);
        if (!value[0]) continue;
        wchar_t* end = nullptr; const float parsed = wcstof(value, &end);
        if (!Prediction_Time_Finite(parsed) || !end || *end) { ++rejected; continue; }
        const float clamped = std::clamp(parsed, entry.Minimum, entry.Maximum);
        if (entry.Value->Floating_Point == clamped) continue;
        char command[160]; snprintf(command, sizeof(command), "%s %.8g", entry.Name, clamped);
        Client_Command(command); ++applied;
    }
    wchar_t tint[96]; GetPrivateProfileStringW(L"Appearance", L"WallTint", L"", tint, 96, path);
    if (tint[0])
    {
        float r, g, b; wchar_t extra;
        if (swscanf_s(tint, L"%f %f %f %lc", &r, &g, &b, &extra, 1u) == 3
            && Prediction_Time_Finite(r) && Prediction_Time_Finite(g) && Prediction_Time_Finite(b))
        {
            char command[128]; snprintf(command, sizeof(command), "Wall_Tint \"%.3f %.3f %.3f\"",
                std::clamp(r, 0.f, 1.f), std::clamp(g, 0.f, 1.f), std::clamp(b, 0.f, 1.f));
            Client_Command(command);
        }
    }
    snprintf(V7_Profile_Status, sizeof(V7_Profile_Status), "Loaded %s: %d changes queued, %d invalid", V7_Profile_Name, applied, rejected);
    Statistics_Log("PROFILE -> %s | changes apply through native console setters", V7_Profile_Status);
}

void V7_Print_Network()
{
    Statistics_Log("NETWORK HEALTH -> session %u | raw outgoing %.0f ms incoming %.0f ms | median outgoing %.0f ms | jitter MAD %.0f ms | p95 %.0f ms | observed event RTT %.0f ms | samples %u",
        V7_Session, V7_Network.Raw_Outgoing * 1000.f, V7_Network.Raw_Incoming * 1000.f,
        V7_Network.Median * 1000.f, V7_Network.Jitter * 1000.f, V7_Network.P95 * 1000.f,
        Statistics_Event_Delay * 1000.f, V7_Network.Count);
    snprintf(V7_Profile_Status, sizeof(V7_Profile_Status), "Network: %.0f ms raw, %.0f ms jitter; details logged",
        V7_Network.Raw_Outgoing * 1000.f, V7_Network.Jitter * 1000.f);
}

void V7_Print_Shift()
{
    Statistics_Log("SHIFT STATUS -> session %u | %s | %s | local signatures %d | stage %d | clean %d | charge %d | observed cap %d",
        V7_Session, V7_Shift.Status(), V7_Shift.Reason, V7_Shift.Local_Ready, V7_Shift.Target(), V7_Shift.Clean, V7_Shift.Charge, V7_Shift.Verified);
    snprintf(V7_Profile_Status, sizeof(V7_Profile_Status), "Shift: %s; %s", V7_Shift.Status(), V7_Shift.Reason);
}

void V7_Print_Resolver()
{
    const int number = V7_Last_Target;
    if (number <= 0 || number >= 65)
    { strcpy_s(V7_Profile_Status, "Resolver: no current target"); return; }
    const auto& player = Players_Data[number];
    const int context = Boost_Combat_Policy::Resolver_Context(player.Choked_Ticks, player.Network_Pitch, player.Movement_Context);
    float pending[Bruteforce_Maximum_Angles]{}, contextual[Bruteforce_Maximum_Angles]{};
    const int count = (std::min)(Bruteforce_Angles_Count, Bruteforce_Maximum_Angles);
    Bruteforce_Pending_Counts(number, context, pending, contextual, count);
    Statistics_Log("RESOLVER EVIDENCE -> session %u opponent #%d | context %d yaw state %d | model epoch %u | revision %u | records %d | selected age %d | gate %s",
        V7_Session, number, context, player.Yaw_State, V7_Model_Epoch[number], Bruteforce_Angles_Revision,
        Lag_Records_Count[number], Combat_Selected_Record_Age, Combat_Block_Reason);
    for (int i = 0; i < count; ++i)
        Statistics_Log("RESOLVER CANDIDATE -> #%d angle %.1f | contextual mean %.3f | context heads %.1f / attempts %.1f | pending %.0f (context %.0f) | learned score, not a live hit probability",
            number, Bruteforce_Angles[i], Bruteforce_Resolver_Mean(number, context, player.Yaw_State, i),
            Bruteforce_Context_Head_Hits[number][context][i], Bruteforce_Context_Shots[number][context][i], pending[i], contextual[i]);
    snprintf(V7_Profile_Status, sizeof(V7_Profile_Status), "Resolver #%d: %d candidates and reservations logged", number, count);
}
