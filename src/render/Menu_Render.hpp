#pragma once
#include "Menu_Theme.hpp"

const wchar_t* Menu_Description(const Menu_Item_Structure& item)
{
    if (item.Weapon_Field) return L"Choose a weapon; -1 inherits its global setting.";
    if (item.Condition_Field) return L"-1 inherits the global setting.";
    if (item.Kind == 5) return L"Click and press a key. Escape clears the binding.";
    if (item.Kind == 6) return L"Letters, numbers, underscore and dash; up to 32 characters.";
    if (item.Interface == &Interface_V7_Weapon_Edit) return L"Profiles use verified weapon class names.";
    if (item.Interface == &Interface_V7_Auto_Stop) return L"Optional braking on ground; jumping keeps movement.";
    if (item.Interface == &Interface_V7_Auto_Scope) return L"Optional sniper scope before aiming.";
    if (item.Interface == &Interface_V7_Spread_Minimum) return L"64 private spread seeds; conditional on the selected pose.";
    if (item.Interface == &Interface_V7_Shift_Mode) return L"Automatic idle trials, bounded commands, failure rollback.";
    if (item.Interface == &Interface_V7_Shift_Maximum) return L"Extra commands share the 15-new-command packet budget.";
    if (item.Interface == &Interface_V7_Network_Auto) return L"Use measured jitter in confirmation and prediction uncertainty.";
    if (item.Interface == &Interface_Autowall_Minimum_Damage) return L"Required armor-adjusted damage through walls.";
    if (item.Interface == &Interface_Safe_Point) return L"Coverage across the record's resolver hypotheses.";
    if (item.Interface == &Interface_Backtrack) return L"Evaluate the two newest compatible records.";
    if (item.Interface == &Interface_Extrapolate_Minimum_Confidence) return L"Packet-phase confidence in prediction mode 1.";
    if (item.Interface == &Interface_Extrapolate_Minimum_Hit) return L"Modeled head score in prediction mode 2.";
    if (item.Interface == &Interface_Body_Aim_Lethal) return L"Lethal body fallback after the head scan fails.";
    if (item.Interface == &Interface_Prediction_Poses) return L"Experimental translated head/body geometry scoring.";
    if (item.Interface == &Interface_Anti_Aim_Side_Learn) return L"Learn matched final sides; each keeps at least a 25% chance.";
    if (item.Interface == &Interface_Extrapolate_Wait_Ticks) return L"Optional hold. Zero keeps immediate valid shots.";
    if (item.Interface == &Interface_Hide_Shot) return L"Legacy one-command hold; separate from shifted hide-shots.";
    if (item.Interface == &Interface_Anti_Aim_Classic_Flip) return L"2: after a head hit, switch only if his record on the other side is no worse.";
    if (item.Interface == &Interface_Anti_Aim_Classic_Jitter) return L"Random 0-N extra commands per group after the break; 0 = old source.";
    if (item.Interface == &Interface_Pitch_Close_Pass) return L"Chest hits where the bullet crossed his real spot at head height move his pitch.";
    if (item.Interface == &Interface_Pitch_Wall_Feedback) return L"Head-aimed chest hits through a wall on a record move his pitch too.";
    if (item.Interface == &Interface_Pitch_Memory) return L"Start each game at the pitch learned for that player name.";
    if (item.Interface == &Interface_Classic_Pitch_Learner) return L"Starts head up; switches up/down behind 179.91 against pitch learners.";
    if (item.Interface == &Interface_Classic_Pitch_Defense) return L"After a head hit, varies hidden pitch per packet. Learns air and ground separately.";
    if (item.Interface == &Interface_Classic_Pitch_Mix) return L"Mixes up/down per packet group behind 179.91 once a shooter lands a headshot.";
    if (item.Interface == &Interface_Classic_Ground_Jitter) return L"Adds per-group yaw jitter, continuous desync convergence, and micro-move in classic AA.";
    if (item.Interface == &Interface_Lethal_Chest) return L"Chest only, only when the hit kills (known health). Never arms, legs or stomach.";
    if (item.Interface == &Interface_Resolver_Angle_Prior) return L"Untried angles start at their logged head rate: 0/45 first, 135 last. 0 = flat 50%.";
    if (item.Interface == &Interface_Shot_Break_Hold) return L"Waits up to N ticks so the shot's packet breaks lag comp. 0 = fire at once (r12.3).";
    if (item.Interface == &Interface_Classic_Mid_Choke) return L"Uses 4-7 tick fakelag when 64 units cannot be reached instead of freezing 21 ticks.";
    if (item.Interface == &Interface_Pitch_Arm_Decay) return L"Decays pitch-arm history and saves 88.99/all switched fake pitches by player name.";
    if (item.Interface == &Interface_Classic_Fake_Up) return L"Server sees the head up, enemies see 179.91 (down). 0 = Angle_X.";
    if (item.Interface == &Interface_Takeoff_Guard) return L"Hold a jump from a slow start while an enemy sees you. Bhop chains unaffected.";
    if (item.Interface == &Interface_Pitch_Arm_Keep) return L"A fake pitch's learned head height survives freeze time; 0 = r8.";
    if (item.Interface == &Interface_Resolver_Extrapolated) return L"1: shared table. 2: separate extrapolated yaw table with Aim_Height targeting.";
    if (item.Interface == &Interface_Anti_Aim_Always) return L"Off: no anti-aim while no enemy is sent (old source).";
    if (item.Interface == &Interface_Circle_Strafe) return L"Insomnia steering: accumulated movement yaw and fixed sidemove.";
    if (item.Interface == &Interface_Fake_Duck) return L"Active while the key is held, including during bhop. Defaults to Left Ctrl.";
    if (item.Interface == &Interface_Lag_Exploit) return L"Longer randomized packet groups; default off.";
    if (item.Interface == &Interface_Freestanding) return L"Threat-aware cover selection with cached checks.";
    if (item.Interface == &Interface_V7_Bind_Toggle) return L"Auto-peek always uses hold behavior.";
    if (item.Kind == 2) return L"Run this action; feedback appears below and in the log.";
    return L"Changes apply through the native console settings.";
}

void Menu_Value_Name(const Menu_Item_Structure& item, int value, wchar_t* text, size_t size)
{
    const wchar_t* name = nullptr;
    if (item.Interface == &Interface_Yaw_Pattern)
    {
        const wchar_t* names[] = {L"Inherited",L"Centered jitter",L"Three-way",L"Random",L"Spin",L"Quarter cycle",L"Random quarters",L"Eight-way",L"Mirrored random",L"Shuffled eight",L"Adaptive families"};
        if (value >= 0 && value < 11) name = names[value];
    }
    if (item.Interface == &Interface_Desync_Pattern)
    {
        const wchar_t* names[] = {L"Inherited",L"Alternate",L"Three-way",L"Random magnitude",L"Four-way",L"Pulse"};
        if (value >= 0 && value < 6) name = names[value];
    }
    if (item.Interface == &Interface_V7_Shift_Mode)
    {
        const wchar_t* names[] = {L"Off",L"Double tap",L"Shifted hide-shots",L"Auto / trial"};
        if (value >= 0 && value < 4) name = names[value];
    }
    if (item.Interface == &Interface_Pose_Break)
    {
        const wchar_t* names[] = {L"Off",L"Random",L"Alternate",L"Learn"};
        if (value >= 0 && value < 4) name = names[value];
    }
    if (item.Interface == &Interface_Fake_Duck)
    { const wchar_t* names[] = {L"Off",L"Hold key"}; if (value >= 0 && value < 2) name = names[value]; else if (value == 2) name = L"Hold key"; }
    if (item.Interface == &Interface_Safe_Point)
    { const wchar_t* names[] = {L"Selected yaw",L"Weighted",L"All yaws"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Anti_Aim_Edit_Condition)
    { const wchar_t* names[] = {L"Standing",L"Moving",L"Ducking",L"Air"}; if (value >= 0 && value < 4) name = names[value]; }
    if (item.Interface == &Interface_Hit_Marker)
    { const wchar_t* names[] = {L"Off",L"Your hits",L"All hits"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_V7_Bind_Toggle) name = value ? L"Toggle" : L"Hold";
    if (item.Interface == &Interface_Headshot_Only)
    { const wchar_t* names[] = {L"Body damage counts",L"Force headshot only",L"Detect automatically"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Resolver_Extrapolated)
    { const wchar_t* names[] = {L"Off",L"Shared",L"Separate"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_V7_Weapon_Edit)
    {
        if (!value) swprintf_s(text,size,L"Global / select weapon");
        else if (value > 0 && value < V7_Weapon_Count) swprintf_s(text,size,L"%hs",V7_Weapons[value].Class);
        else swprintf_s(text,size,L"Unassigned");
        return;
    }
    if (name) swprintf_s(text,size,L"%ls",name); else swprintf_s(text,size,L"%d",value);
}

void Menu_Key_Name(int key, wchar_t (&text)[64])
{
    const wchar_t* name = nullptr;
    switch (key)
    {
        case VK_LBUTTON: name = L"Mouse 1"; break;
        case VK_RBUTTON: name = L"Mouse 2"; break;
        case VK_MBUTTON: name = L"Mouse 3"; break;
        case VK_XBUTTON1: name = L"Mouse 4"; break;
        case VK_XBUTTON2: name = L"Mouse 5"; break;
        case VK_LSHIFT: name = L"Left Shift"; break;
        case VK_RSHIFT: name = L"Right Shift"; break;
        case VK_LCONTROL: name = L"Left Ctrl"; break;
        case VK_RCONTROL: name = L"Right Ctrl"; break;
        case VK_LMENU: name = L"Left Alt"; break;
        case VK_RMENU: name = L"Right Alt"; break;
    }
    if (name || key <= 0 || key > 255)
    {
        wcscpy_s(text, name ? name : L"Unbound");
        return;
    }

    const UINT scan = MapVirtualKeyW(static_cast<UINT>(key), MAPVK_VK_TO_VSC_EX);
    const LONG code = static_cast<LONG>(((scan & 0xff) << 16) | (scan & 0xff00 ? 1u << 24 : 0u));
    if (!scan || !GetKeyNameTextW(code, text, _countof(text))) swprintf_s(text, L"Key %d", key);
}

void Menu_Render(int page, const int* items, int count, int selected, int x, int y, POINT cursor)
{
    Midnight::Canvas ui;
    const int right=x+Menu_Width, bottom=y+Menu_Get_Height();
    const int left=x+Menu_Side+14, panel_right=right-14;
    ui.Glass(x,y,right,bottom,14);
    ui.Round(x+8,y+8,x+Menu_Side-1,bottom-8,10,{13,17,27,220});
    ui.Label(L"COMPITATOR",x+20,y+20,Midnight::Text,3);
    ui.Label(L"V7.6.1  /  MIDNIGHT",x+20,y+47,Midnight::Muted,1);
    for (int i=0;i<8;++i)
    {
        const int top=y+88+i*Menu_Nav_Height;
        if (i==page) ui.Round(x+8,top,x+Menu_Side-8,top+Menu_Nav_Height-4,6,{37,43,68});
        ui.Label(Menu_Pages[i],x+20,top+max(3,(Menu_Nav_Height-20)/2),i==page?Midnight::Text:Midnight::Muted,0,Menu_Side-32);
    }
    ui.Label(L"Home  /  close",x+20,bottom-44,Midnight::Muted,1);
    ui.Label(L"Wheel / arrows",x+20,bottom-24,Midnight::Dim,1);
    ui.Label(Menu_Pages[page],left+8,y+20,Midnight::Text,2);
    wchar_t status[180];
    if (page==3) swprintf_s(status,L"Raw %.0f ms  |  jitter %.0f ms  |  event delay %.0f ms",V7_Network.Raw_Outgoing*1000.f,V7_Network.Jitter*1000.f,Statistics_Event_Delay*1000.f);
    else if (page==4) swprintf_s(status,L"%hs  |  observed %d ticks  |  %hs",V7_Shift.Status(),V7_Shift.Verified,V7_Shift.Reason);
    else if (page==1) swprintf_s(status,L"Record age %d  |  context %d  |  %hs",Combat_Selected_Record_Age,Combat_Selected_Context,Combat_Block_Reason);
    else if (page==2) swprintf_s(status,L"Condition %d  |  held target %.1f  |  phase %d",Anti_Aim_Pattern_State.Condition,Anti_Aim_Pattern_State.Held_Desync,Anti_Aim_Pattern_State.Desync_Commands);
    else swprintf_s(status,L"Weapon %hs  |  %hs",V7_Current_Weapon?V7_Weapons[V7_Current_Weapon].Class:"global",Combat_Block_Reason);
    ui.Label(status,left+8,y+54,Midnight::Muted,1,panel_right-left-16);
    const int start=Menu_Scroll[page], end=min(count,start+Menu_Visible_Rows);
    for (int i=start;i<end;++i)
    {
        auto& item=Menu_Items[items[i]];
        const int top=y+96+(i-start)*Menu_Row_Height, r=panel_right-14;
        const bool disabled=item.Weapon_Field && Interface_V7_Weapon_Edit.Integer==0;
        const auto color=disabled?Midnight::Dim:Midnight::Text;
        ui.Round(left,top,panel_right,top+45,7,i==selected?Midnight::Color{30,36,55,238}:Midnight::Card);
        const int label_width=max(24,panel_right-left-238);
        ui.Label(item.Label,left+12,top+6,color,0,label_width);
        ui.Label(Menu_Description(item),left+12,top+26,Midnight::Muted,1,label_width);
        if (item.Kind==0)
        {
            const bool on=item.Interface->Integer!=0;
            ui.Round(r-36,top+12,r,top+32,10,on?Midnight::Accent:Midnight::Color{61,69,89});
            const int knob=on?r-17:r-33; ui.Round(knob,top+15,knob+14,top+29,7,Midnight::Text);
        }
        else if (item.Kind==1)
        {
            wchar_t value[32]; swprintf_s(value,item.Step>=1?L"%.0f":L"%.2f",item.Interface->Floating_Point);
            ui.Label(value,r-52,top+14,color,0,52);
            const float range=item.Maximum-item.Minimum;
            const float fraction=range>0?std::clamp((item.Interface->Floating_Point-item.Minimum)/range,0.f,1.f):0.f;
            const int knob=r-196+static_cast<int>(128*fraction);
            ui.Round(r-196,top+21,r-68,top+25,2,{59,66,87});
            ui.Round(r-196,top+21,knob,top+25,2,Midnight::Accent);
            ui.Round(knob-3,top+17,knob+3,top+29,3,color);
        }
        else if (item.Kind==2) ui.Label(L"Run",r-40,top+14,Midnight::Accent);
        else if (item.Kind==3) ui.Label(L"Change tint",r-104,top+14,Midnight::Accent);
        else if (item.Kind==4)
        {
            wchar_t value[64]; Menu_Value_Name(item,item.Interface->Integer,value,64);
            ui.Round(r-208,top+8,r,top+37,5,{12,16,26});
            ui.Label(value,r-198,top+14,color,0,190);
        }
        else if (item.Kind==5)
        {
            wchar_t key[64];
            if (V7_Bind_Capture==item.Interface) wcscpy_s(key,L"Press key / Esc clears");
            else Menu_Key_Name(item.Interface->Integer,key);
            ui.Label(key,r-208,top+14,Midnight::Accent,0,208);
        }
        else if (item.Kind==6)
        {
            wchar_t value[64]; swprintf_s(value,L"%hs%ls",V7_Profile_Name,V7_Profile_Editing?L"_":L"");
            ui.Round(r-208,top+8,r,top+37,5,{12,16,26}); ui.Label(value,r-198,top+14,Midnight::Accent,0,190);
        }
    }
    if (count>Menu_Visible_Rows)
    {
        const int track=Menu_Visible_Rows*Menu_Row_Height-6, thumb=max(20,track*Menu_Visible_Rows/count);
        const int top=y+96+(track-thumb)*start/max(1,count-Menu_Visible_Rows);
        ui.Round(panel_right+3,y+96,panel_right+6,y+96+track,1,Midnight::Border);
        ui.Round(panel_right+3,top,panel_right+6,top+thumb,1,Midnight::Accent);
    }
    wchar_t footer[180];
    swprintf_s(footer,L"%hs  |  rows %d-%d / %d",page==0 && V7_Effective.Spread>0.f ? V7_Spread.Status : V7_Profile_Status,start+1,end,count);
    ui.Label(footer,left+8,bottom-32,Midnight::Dim,1,panel_right-left-16);
    ui.Label(L"x",right-24,y+12,Midnight::Text);
    if (Menu_Dropdown>=0)
    {
        auto& item=Menu_Items[Menu_Dropdown];
        Menu_Drop_Count=min(max(1,(Menu_Height-140)/25),min(10,static_cast<int>(item.Maximum-item.Minimum+1)));
        Menu_Drop_X=panel_right-222; Menu_Drop_W=208;
        Menu_Drop_Y=std::clamp(y+110,y+78,bottom-45-Menu_Drop_Count*25);
        ui.Round(Menu_Drop_X,Menu_Drop_Y,Menu_Drop_X+Menu_Drop_W,Menu_Drop_Y+Menu_Drop_Count*25,6,{18,23,37,255});
        for (int row=0;row<Menu_Drop_Count;++row)
        {
            const int value=static_cast<int>(item.Minimum)+Menu_Drop_Scroll+row;
            wchar_t label[64]; Menu_Value_Name(item,value,label,64);
            ui.Label(label,Menu_Drop_X+8,Menu_Drop_Y+row*25+5,value==item.Interface->Integer?Midnight::Accent:Midnight::Text,0,192);
        }
    }
    if (cursor.x>=0)
        for (int row=0;row<10;++row) ui.Rect(cursor.x,cursor.y+row,cursor.x+row/2+2,cursor.y+row+1,Midnight::Text);
}
