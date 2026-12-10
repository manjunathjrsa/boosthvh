#pragma once

// These signatures and the camera vtable were checked in the build-gated local
// client/engine binaries. The ordinary ClientCmd path can add restriction
// markers around text; this helper uses its native unrestricted counterpart.
bool V7_Utility_Compatible()
{
    static const bool ready = []
    {
        const unsigned char command[] = {0x8b,0x44,0x24,0x04,0x50};
        const unsigned char camera_read[] = {0x0f,0xb6,0x81,0x8d,0x00,0x00,0x00,0xc3};
        const unsigned char camera_on[] = {0x8b,0x0d,0x08,0xd4,0x39,0x24,0x8b,0x01,0xff,0x60,0x70};
        const unsigned char camera_off[] = {0x8b,0x0d,0x08,0xd4,0x39,0x24,0x8b,0x01,0xff,0x60,0x74};
        return !memcmp(reinterpret_cast<const void*>(0x20023f00), command, sizeof(command))
            && !memcmp(reinterpret_cast<const void*>(0x240f4da0), camera_read, sizeof(camera_read))
            && !memcmp(reinterpret_cast<const void*>(0x240f4a20), camera_on, sizeof(camera_on))
            && !memcmp(reinterpret_cast<const void*>(0x240f4a30), camera_off, sizeof(camera_off));
    }();
    return ready;
}

bool V7_Utility_Client_Command(const char* text)
{
    if (!V7_Utility_Compatible()) return false;
    using Command = void(__thiscall*)(void*, const char*);
    Command(0x20023f00)(reinterpret_cast<void*>(540435380), text);
    return true;
}

bool V7_Utility_Camera_State(bool& third)
{
    if (!V7_Utility_Compatible()) return false;
    auto* input = *reinterpret_cast<void**>(0x2439d408);
    if (!V7_Readable(input, 0x99) || *reinterpret_cast<const unsigned int*>(input) != 0x2433ccec) return false;
    using Read = bool(__thiscall*)(void*);
    third = Read(0x240f4da0)(input);
    return true;
}

bool V7_Utility_Command_Rate(float& value)
{
    // Engine CCmdRate constructor at 0x200276a0; singleton initialized by
    // 0x202d0190. Follow the ConVar parent, as the existing ConVar readers do.
    const auto* variable = reinterpret_cast<const unsigned char*>(0x20374cb0);
    if (!V7_Readable(variable, 44) || *reinterpret_cast<const unsigned int*>(variable + 12) != 0x202e69d0) return false;
    const auto* parent = *reinterpret_cast<const unsigned char* const*>(variable + 24);
    if (!V7_Readable(parent, 44)) return false;
    value = *reinterpret_cast<const float*>(parent + 40);
    return Prediction_Time_Finite(value);
}

struct V7_Utility_State
{
    bool Held[2]{};
    bool Initialized = false, Rate_Pending = false, Camera_Pending = false, Camera_Expected = false;
    int Rate_Frame = 0, Camera_Frame = 0;
    float Rate_Deadline = 0.f;
};
V7_Utility_State V7_Utility;

bool V7_Utility_Input_Allowed()
{
    DWORD foreground = 0; GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    return foreground == GetCurrentProcessId() && V7_Gameplay_Key_Input_Allowed();
}

void V7_Utility_Release(int key)
{
    if (key == 'V' || key == 'P') V7_Utility.Held[key == 'V' ? 0 : 1] = false;
}

void V7_Utility_Press(int key)
{
    if (key != 'V' && key != 'P') return;
    auto& held = V7_Utility.Held[key == 'V' ? 0 : 1];
    if (held) return;
    held = true; // shared by window events, frame polling and native bindings
    if (!V7_Utility_Input_Allowed()) return;
    if (!V7_Utility_Compatible())
    { Statistics_Log("HOTKEY %c -> native signatures unavailable; action skipped", key); return; }
    auto* globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
    if (key == 'V')
    {
        bool before = false, after = false;
        if (!V7_Utility_Camera_State(before))
        { Statistics_Log("HOTKEY V -> native camera input is unavailable"); return; }
        using Camera_Command = void(__cdecl*)();
        Camera_Command(before ? 0x240f4a30 : 0x240f4a20)();
        const bool readable = V7_Utility_Camera_State(after);
        Statistics_Log("HOTKEY V -> requested %s | native camera before %d after %d | state readable %d",
            before ? "firstperson" : "thirdperson", before, after, readable);
        V7_Utility.Camera_Pending = readable;
        V7_Utility.Camera_Expected = !before;
        V7_Utility.Camera_Frame = globals->Frame_Count + 2;
    }
    else
    {
        const bool queued = V7_Utility_Client_Command("cl_cmdrate 100");
        Statistics_Log("HOTKEY P -> cl_cmdrate 100 | unrestricted command queued %d; client value will be read back", queued);
        V7_Utility.Rate_Pending = queued; V7_Utility.Rate_Frame = globals->Frame_Count + 2;
        V7_Utility.Rate_Deadline = globals->Real_Time + .25f;
    }
}

void V7_Utility_Camera_Command() { V7_Utility_Press('V'); }
void V7_Utility_Rate_Command() { V7_Utility_Press('P'); }

void V7_Utility_Update()
{
    auto* globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
    if (!globals) return;
    if (!V7_Utility.Initialized)
    {
        V7_Utility.Initialized = true;
        V7_Utility.Held[0] = (GetAsyncKeyState('V') & 0x8000) != 0;
        V7_Utility.Held[1] = (GetAsyncKeyState('P') & 0x8000) != 0;
        // V and P are handled by the window hook (Menu.hpp) and the polling below. Earlier builds also ran
        // "bind v ...; bind p ..." here, which replaced the player's own V/P bindings and was saved to config.cfg.
        // The commands stay registered (cw_thirdperson_toggle, cw_cmdrate_one) for anyone who binds them by hand.
        Statistics_Log("UTILITY INPUT -> game-thread V/P handlers active | saved key bindings left unchanged | signature check %d",
            V7_Utility_Compatible());
    }
    for (int key : {'V', 'P'})
    {
        if (GetAsyncKeyState(key) & 0x8000) V7_Utility_Press(key);
        else V7_Utility_Release(key);
    }
    if (V7_Utility.Camera_Pending && globals->Frame_Count >= V7_Utility.Camera_Frame)
    {
        bool actual = false;
        const bool readable = V7_Utility_Camera_State(actual);
        Statistics_Log("HOTKEY V RESULT -> expected thirdperson %d | native camera %d | readable %d",
            V7_Utility.Camera_Expected, actual, readable);
        V7_Utility.Camera_Pending = false;
    }
    if (V7_Utility.Rate_Pending && globals->Frame_Count >= V7_Utility.Rate_Frame)
    {
        float actual = 0.f;
        const bool readable = V7_Utility_Command_Rate(actual);
        if ((readable && actual == 100.f) || globals->Real_Time >= V7_Utility.Rate_Deadline)
        {
            Statistics_Log("HOTKEY P RESULT -> requested cl_cmdrate 100 | client stored value %.3f | readable %d | native bounds/server policy may clamp the request",
                actual, readable);
            V7_Utility.Rate_Pending = false;
        }
    }
}
