#pragma once
#include "Menu_Theme.hpp"

const wchar_t* Menu_Description(const Menu_Item_Structure& item)
{
    if (item.Condition_Field) return L"-1 inherits the global setting.";
    if (item.Interface == &Interface_Anti_Aim_Edit_Condition) return L"0 Stand / 1 Move / 2 Duck / 3 Air";
    if (item.Interface == &Interface_Autowall_Minimum_Damage) return L"Required armor-adjusted damage through walls.";
    if (item.Interface == &Interface_Safe_Point) return L"0 Selected yaw / 1 Weighted / 2 All yaws";
    if (item.Interface == &Interface_Backtrack) return L"Evaluate the two newest compatible records.";
    if (item.Interface == &Interface_Extrapolate_Minimum_Confidence) return L"Minimum packet-phase confidence in mode 1.";
    if (item.Interface == &Interface_Extrapolate_Minimum_Hit) return L"Minimum modeled head score in mode 2.";
    if (item.Interface == &Interface_Body_Aim_Lethal) return L"Use lethal body damage after the head scan fails.";

    if (item.Interface == &Interface_Prediction_Poses) return L"Score translated head and body hitboxes across yaw choices.";
    if (item.Interface == &Interface_Yaw_Pattern) return L"9 Shuffled angles / 10 Adaptive selection";
    if (item.Interface == &Interface_Desync_Pattern) return L"4 Four-way magnitude / 5 Pulse magnitude";
    if (item.Interface == &Interface_Anti_Aim_Side_Learn) return L"Learn final sides in random pose mode, retaining both choices.";
    if (item.Interface == &Interface_Extrapolate_Wait_Ticks) return L"Optional prediction hold. Zero fires when valid.";
    if (item.Interface == &Interface_Hide_Shot) return L"Hold the shot for the next command's packet.";
    if (item.Interface == &Interface_Circle_Strafe) return L"Hold C to activate circular movement.";
    if (item.Interface == &Interface_Pose_Break) return L"0 Off   /   1 Random   /   2 Alternate   /   3 Learn";
    if (item.Interface == &Interface_Fake_Duck) return L"0 Off   /   1 Hold Ctrl   /   2 Also airborne";
    if (item.Interface == &Interface_Lag_Exploit) return L"Use longer, randomized packet groups.";
    if (item.Interface == &Interface_ESP) return L"Player information in the game world.";
    if (item.Interface == &Interface_Hud) return L"Compact session metrics and shot feedback.";
    if (item.Interface == &Interface_Player_Chams) return L"Highlight player models.";
    if (item.Interface == &Interface_Wall_Alpha) return L"Adjust the opacity of world surfaces.";
    if (item.Interface == &Interface_Wall_Tint) return L"Choose a world color palette.";
    if (item.Interface == &Interface_Hit_Marker) return L"0 Off   /   1 Your hits   /   2 All hits";
    if (item.Interface == &Interface_Commentator) return L"Audio feedback for match events.";
    if (item.Interface == &Interface_Statistics_Log) return L"Save session events for later review.";
    return L"Run this action and view its output in the console.";
}

void Menu_Render(int page, const int* items, int count, int selected, int x, int y, POINT cursor)
{
    Midnight::Canvas ui;
    const int right = x + Menu_Width, bottom = y + Menu_Get_Height();
    const int left = x + Menu_Side + 14, panel_right = right - 14;
    ui.Glass(x, y, right, bottom, 14);
    ui.Round(x + 8, y + 8, x + Menu_Side - 1, bottom - 8, 10, {13, 17, 27, 220});
    ui.Rect(x + Menu_Side, y + 22, x + Menu_Side + 1, bottom - 22, {50, 57, 79, 150});
    ui.Round(x + 20, y + 23, x + 46, y + 49, 7, {53, 61, 101});
    ui.Label(L"C", x + 28, y + 27, Midnight::Accent, 3);
    ui.Label(L"COMPITATOR", x + 55, y + 20, Midnight::Text, 3);
    ui.Label(L"WARE  /  MIDNIGHT", x + 55, y + 41, Midnight::Muted, 1);
    ui.Label(L"WORKSPACE", x + 22, y + 69, Midnight::Dim, 1);
    const wchar_t* icons[] = {L"01", L"02", L"03", L"04", L"05"};
    for (int i = 0; i < (int)(sizeof(Menu_Pages) / sizeof(Menu_Pages[0])); ++i)
    {
        int top = y + 88 + i * 44;
        bool active = i == page;
        bool hover = cursor.x >= x + 8 && cursor.x < x + Menu_Side - 8 && cursor.y >= top && cursor.y < top + 36;
        if (active || hover) ui.Round(x + 8, top, x + Menu_Side - 8, top + 36, 7, active ? Midnight::Color{37, 43, 68} : Midnight::Color{24, 29, 43});
        if (active) ui.Round(x + 8, top + 10, x + 11, top + 26, 1, Midnight::Accent);
        ui.Label(icons[i], x + 23, top + 11, active ? Midnight::Accent : Midnight::Dim, 1);
        ui.Label(Menu_Pages[i], x + 53, top + 9, active ? Midnight::Text : Midnight::Muted);
    }
    ui.Rect(x + 22, bottom - 91, x + Menu_Side - 22, bottom - 90, Midnight::Border);
    ui.Round(x + 22, bottom - 71, x + 60, bottom - 49, 5, Midnight::Card);
    ui.Label(L"HOME", x + 28, bottom - 66, Midnight::Muted, 1);
    ui.Label(L"Toggle menu", x + 69, bottom - 66, Midnight::Muted, 1);
    ui.Label(L"Arrows to navigate", x + 22, bottom - 30, Midnight::Dim, 1);

    const wchar_t* titles[] = {L"Combat settings", L"Shape your view", L"Make it yours", L"Aiming settings", L"Anti-aim settings"};
    const wchar_t* subtitles[] = {L"Shot timing, movement and packet settings.", L"World styling and on-screen information.", L"Preferences, feedback and session tools.", L"Head priority and shot acceptance.", L"Movement-specific yaw and desync."};
    ui.Label(titles[page], left + 8, y + 22, Midnight::Text, 2, Menu_Width - Menu_Side - 90);
    ui.Label(subtitles[page], left + 9, y + 55, Midnight::Muted, 0, Menu_Width - Menu_Side - 65);
    ui.Label(L"CONFIGURATION", left + 9, y + 79, Midnight::Dim, 1);
    for (int i = 0; i < count; ++i)
    {
        auto& item = Menu_Items[items[i]];
        int top = y + 96 + i * Menu_Row_Height;
        bool active = i == selected;
        ui.Round(left, top, panel_right, top + Menu_Row_Height - 5, 8, active ? Midnight::Border : Midnight::Color{36, 42, 59, 160});
        ui.Round(left + 1, top + 1, panel_right - 1, top + Menu_Row_Height - 6, 7, active ? Midnight::Color{30, 36, 55, 238} : Midnight::Card);
        int r = panel_right - 14;
        int control_width = item.Kind == 1 ? 212 : item.Kind == 3 ? 100 : 72;
        int label_width = max(16, panel_right - left - control_width - 26);
        ui.Label(item.Label, left + 14, top + 7, Midnight::Text, 0, label_width);
        ui.Label(Menu_Description(item), left + 14, top + 26, Midnight::Muted, 1, label_width);
        if (item.Kind == 0)
        {
            bool on = item.Interface->Integer != 0;
            ui.Round(r - 36, top + 13, r, top + 33, 10, on ? Midnight::Accent : Midnight::Color{61, 69, 89});
            int knob = on ? r - 17 : r - 33;
            ui.Round(knob, top + 16, knob + 14, top + 30, 7, on ? Midnight::Color{248, 249, 255} : Midnight::Muted);
        }
        if (item.Kind == 1)
        {
            wchar_t value[32];
            if (item.Step >= 1.f) swprintf(value, 32, L"%d", (int)item.Interface->Floating_Point);
            else swprintf(value, 32, L"%.2f", item.Interface->Floating_Point);
            ui.Round(r - 56, top + 9, r, top + 37, 6, {12, 16, 26});
            ui.Label(value, r - 28 - ui.Width(value) / 2, top + 15);
            int start = r - 196, end = r - 68;
            float fraction = std::clamp((item.Interface->Floating_Point - item.Minimum) / (item.Maximum - item.Minimum), 0.f, 1.f);
            int knob = start + (int)((end - start) * fraction);
            ui.Round(start, top + 22, end, top + 26, 2, {59, 66, 87});
            ui.Round(start, top + 22, knob, top + 26, 2, Midnight::Accent);
            ui.Round(knob - 4, top + 18, knob + 4, top + 30, 4, Midnight::Text);
        }
        if (item.Kind == 2)
        {
            int width = 60;
            ui.Round(r - width, top + 9, r, top + 37, 6, {47, 55, 86});
            const wchar_t* label = L"Run";
            ui.Label(label, r - width / 2 - ui.Width(label) / 2, top + 15, Midnight::Accent);
        }
        if (item.Kind == 3)
        {
            int tint = Menu_Tint_Index();
            const wchar_t* label = tint < 0 ? L"Custom" : Menu_Tints[tint].Name;
            ui.Label(label, r - 30 - ui.Width(label), top + 15);
            Midnight::Color color = tint < 0 ? Midnight::Muted : Midnight::Color{Menu_Tints[tint].Color[0], Menu_Tints[tint].Color[1], Menu_Tints[tint].Color[2]};
            ui.Round(r - 20, top + 14, r, top + 34, 5, color);
        }
    }
    ui.Label(L"Changes apply immediately", left + 8, bottom - 25, Midnight::Dim, 1);
    ui.Label(L"MIDNIGHT", panel_right - 67, bottom - 25, Midnight::Dim, 1);
    bool close_hover = cursor.x >= right - 30 && cursor.x < right - 8 && cursor.y >= y + 8 && cursor.y < y + 30;
    ui.Round(right - 30, y + 8, right - 8, y + 30, 6, close_hover ? Midnight::Color{80, 45, 62} : Midnight::Card);
    ui.Label(L"x", right - 23, y + 11, close_hover ? Midnight::Text : Midnight::Muted);
    if (cursor.x >= 0)
    {
        for (int row = 0; row < 13; ++row)
        {
            ui.Rect(cursor.x, cursor.y + row, cursor.x + row / 2 + 2, cursor.y + row + 1, {5, 8, 14});
            if (row < 10) ui.Rect(cursor.x + 1, cursor.y + row + 1, cursor.x + row / 2 + 2, cursor.y + row + 2, Midnight::Text);
        }
    }
}
