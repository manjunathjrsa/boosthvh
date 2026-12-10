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
    if (item.Interface == &Interface_Backtrack) return L"Search valid history near the delivery timing window with a bounded scan budget.";
    if (item.Interface == &Interface_Extrapolate_Minimum_Confidence) return L"Packet-phase confidence in prediction mode 1.";
    if (item.Interface == &Interface_Extrapolate_Minimum_Hit) return L"Modeled head score in prediction mode 2.";
    if (item.Interface == &Interface_Body_Aim_Lethal) return L"Lethal body fallback after the head scan fails.";
    if (item.Interface == &Interface_Prediction_Model_Mode) return L"0 current, 1 shadow, 2 control.";
    if (item.Interface == &Interface_Prediction_Poses) return L"Experimental translated head/body geometry scoring.";
    if (item.Interface == &Interface_Extrapolate_Recent_Curve) return L"Adds a recent curve extrapolation hypothesis to forecast selection.";
    if (item.Interface == &Interface_Anti_Aim_Roll) return L"Optional clamped roll lean (-45 to +45 deg). Zero keeps standard upright posture.";
    if (item.Interface == &Interface_AA_Model_Mode) return L"Animation-model guided anti-aim on choked commands: 0 off, 1 shadow, 2 active.";
    if (item.Interface == &Interface_AA_Model_Air_Mode) return L"Animation-model cap while airborne: 0 off, 1 shadow, 2 active.";
    if (item.Interface == &Interface_AA_Model_Prefix_Mode) return L"Checks choked prefixes against observer reconstruction: 0 off, 1 shadow, 2 enforce.";
    if (item.Interface == &Interface_Anti_Aim_Side_Learn) return L"Learn matched final sides; each keeps at least a 25% chance.";
    if (item.Interface == &Interface_Extrapolate_Wait_Ticks) return L"Optional hold. Zero keeps immediate valid shots.";
    if (item.Interface == &Interface_Hide_Shot) return L"Legacy one-command hold; separate from shifted hide-shots.";
    if (item.Interface == &Interface_Anti_Aim_Classic_Flip) return L"2: after a head hit, switch only if his record on the other side is no worse.";
    if (item.Interface == &Interface_Anti_Aim_Classic_Jitter) return L"Random 0-N extra commands per group after the break; 0 = old source.";
    if (item.Interface == &Interface_Pitch_Close_Pass) return L"Chest hits where the bullet crossed his real spot at head height move his pitch.";
    if (item.Interface == &Interface_Pitch_Wall_Feedback) return L"Head-aimed chest hits through a wall on a record move his pitch too.";
    if (item.Interface == &Interface_Pitch_Memory) return L"Start each game at the pitch learned for that player name.";
    if (item.Interface == &Interface_Classic_Pitch_Learner) return L"Off by default (zero Up/Down flip). When on, starts Fake-Up and switches a shooter only after 2 heads in 10 shots.";
    if (item.Interface == &Interface_Classic_Pitch_Mix) return L"Off by default. Experimental per-group Up/Down pitch mixing when Pitch Learner is enabled.";
    if (item.Interface == &Interface_Classic_Ground_Jitter) return L"Adds per-group yaw jitter, continuous desync convergence, and micro-move in classic AA.";
    if (item.Interface == &Interface_Classic_Adaptive_Yaw) return L"Asymmetric sent-yaw bearings, corner cover head-tucking, and intact Pose_Break reversals.";
    if (item.Interface == &Interface_Air_Crouch_Desync) return L"Toggles airborne duck state per packet group without affecting Left Ctrl bhopping.";
    if (item.Interface == &Interface_Classic_Mid_Choke) return L"Caps slow movement to 3-6 ticks instead of stalling up to 14 ticks when <64u.";
    if (item.Interface == &Interface_Smooth_Visuals) return L"Enables smooth entity render interpolation between network updates (opt-in visual smoothing).";
    if (item.Interface == &Interface_Resolver_Angle_Prior) return L"Untried angles start at their logged head rate: 0/45 first, 135 last. 0 = flat 50%.";
    if (item.Interface == &Interface_Shot_Break_Hold) return L"Legacy defensive shot delay. Global AA bypasses this setting and scans as soon as the weapon is ready.";
    if (item.Interface == &Interface_Pitch_Arm_Decay) return L"Decays pitch-arm history and saves 88.99/all switched fake pitches by player name.";
    if (item.Interface == &Interface_Classic_Fake_Up) return L"0: Angle_X. 1: Fake-Up (-180.0055 -> 179.91, recommended). 2: Fake-Down (+179.9945 -> 179.91).";
    if (item.Interface == &Interface_Takeoff_Guard) return L"0 off, 1 below 100 u/s, 2 below 290 u/s: hold a jump from a slow start while an enemy sees you. Bhop chains unaffected.";
    if (item.Interface == &Interface_Pitch_Arm_Keep) return L"A fake pitch's learned head height survives freeze time; 0 = r8.";
    if (item.Interface == &Interface_Resolver_Extrapolated) return L"1: shared table. 2: separate extrapolated yaw table with Aim_Height targeting.";
    if (item.Interface == &Interface_Anti_Aim_Always) return L"Off: no anti-aim while no enemy is sent (old source).";
    if (item.Interface == &Interface_Circle_Strafe) return L"Tighter speed-preserving turns, longer speed-based hull lookahead and refined obstacle checks while held.";
    if (item.Interface == &Interface_Circle_Strafe_Variation) return L"Modulates clear circle-strafe turns cleanly on boost servers so enemy curve predictors cannot lock on.";
    if (item.Interface == &Interface_Fake_Duck) return L"Active while the key is held, including during bhop. Defaults to Left Ctrl.";
    if (item.Interface == &Interface_Fake_Clone) return L"179.91 dual-pitch adaptation on all headshots (even fast) plus Classic/Desync decoy separation.";
    if (item.Interface == &Interface_Fake_Clone_Yaw) return L"Diagonal decoy angle used when Classic AA (Segregation) is turned off.";
    if (item.Interface == &Interface_Fake_Clone_Visual) return L"Local-only Third Person (V) debug wireframe showing your last-sent fake pose vs real server head (not visible to enemies).";
    if (item.Interface == &Interface_Lag_Exploit) return L"Longer randomized packet groups (minimum-cap ticks while moving fast); test per server.";
    if (item.Interface == &Interface_Lag_Exploit_Minimum) return L"Minimum choked commands per group when Lag exploit runs at high speed (randomized up to Max choke).";
    if (item.Interface == &Interface_Lag_Exploit_Desync) return L"NIGHT1717: jump the on-wire sequence forward N*150. 0 recommended unless server supports it (may rubber-band bhop).";
    if (item.Interface == &Interface_Freestanding) return L"Threat-aware cover selection with cached checks.";
    if (item.Interface == &Interface_Hit_Sound) return L"A short tone when your shot hurts someone: low for the body, high for the head. Off by default.";
    if (item.Interface == &Interface_Event_Log) return L"Top-left feed: your hits and kills, damage taken, and why a shot missed (prediction, resolver, spread...).";
    if (item.Interface == &Interface_Event_Log_Time) return L"How long each event line stays on screen.";
    if (item.Interface == &Interface_Indicators) return L"Left panel: lag compensation broken/intact, choke, ping, speed, fake duck and double-tap charge.";
    if (item.Interface == &Interface_ESP_Box) return L"Corner brackets, a full outlined box, or none. The master ESP switch must be on.";
    if (item.Interface == &Interface_ESP_Health) return L"Colour-graded health bar beside the box, optionally with the number on it.";
    if (item.Interface == &Interface_ESP_Flags) return L"Text beside the box: LC (broke lag compensation), CHK (choking), DUCK, LOCK / PITCH (resolver state).";
    if (item.Interface == &Interface_ESP_Snaplines) return L"A line from the bottom of the screen to each visible enemy's feet.";
    if (item.Interface == &Interface_ESP_Offscreen) return L"Arrows around the crosshair pointing at enemies who are off screen or behind you.";
    if (item.Interface == &Interface_Bullet_Tracers) return L"Lines for your shots and for enemy shots near you, fading after about a second.";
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
    if (item.Interface == &Interface_AA_Model_Mode)
    { const wchar_t* names[] = {L"Off",L"Shadow",L"Active"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_AA_Model_Air_Mode)
    { const wchar_t* names[] = {L"Off",L"Shadow",L"Active"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_AA_Model_Prefix_Mode)
    { const wchar_t* names[] = {L"Off",L"Shadow",L"Enforce"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Classic_Fake_Up)
    { const wchar_t* names[] = {L"Angle_X",L"Fake-Up",L"Fake-Down"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Fake_Duck)
    { const wchar_t* names[] = {L"Off",L"Hold key"}; if (value >= 0 && value < 2) name = names[value]; else if (value == 2) name = L"Hold key"; }
    if (item.Interface == &Interface_Safe_Point)
    { const wchar_t* names[] = {L"Selected yaw",L"Weighted",L"All yaws"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Anti_Aim_Edit_Condition)
    { const wchar_t* names[] = {L"Standing",L"Moving",L"Ducking",L"Air"}; if (value >= 0 && value < 4) name = names[value]; }
    if (item.Interface == &Interface_Hit_Marker)
    { const wchar_t* names[] = {L"Off",L"Your hits",L"All hits"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_ESP_Box)
    { const wchar_t* names[] = {L"Off",L"Corners",L"Full box"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_ESP_Health)
    { const wchar_t* names[] = {L"Off",L"Bar",L"Bar and number"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_V7_Bind_Toggle) name = value ? L"Toggle" : L"Hold";
    if (item.Interface == &Interface_Headshot_Only)
    { const wchar_t* names[] = {L"Body damage counts",L"Force headshot only",L"Detect automatically"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Resolver_Extrapolated)
    { const wchar_t* names[] = {L"Off",L"Shared",L"Separate"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Fake_Clone)
    { const wchar_t* names[] = {L"Off",L"Clone desync",L"Aggressive switch"}; if (value >= 0 && value < 3) name = names[value]; }
    if (item.Interface == &Interface_Fake_Clone_Visual)
    { const wchar_t* names[] = {L"Off",L"Clone ghost",L"Clone and real head"}; if (value >= 0 && value < 3) name = names[value]; }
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


namespace ML = Menu_Layout;

// ---- components ("Midnight glass", tokens in Menu_Theme.hpp) -------------------------------------------------------

// Field: input, select trigger, value box and key. Recessed dark glass with a light border; hover lifts the border, the
// active field gets a primary border and a focus ring.
static void Menu_Draw_Field(const Midnight::Canvas& ui, const ML::Rect& r, bool active, bool hot = false)
{
    namespace K = Midnight::Ui;
    if (active) ui.Ring(r.X0 - 3, r.Y0 - 3, r.X1 + 3, r.Y1 + 3, K::Radius_Md + 3, K::Ring, 2);
    ui.Panel(r.X0, r.Y0, r.X1, r.Y1, K::Radius_Md, hot || active ? K::Field_Hover : K::Field,
        active ? K::Primary : hot ? K::Field_Border_Hover : K::Field_Border);
}

// A glyph centred on a point
static void Menu_Draw_Glyph(const Midnight::Canvas& ui, int id, int cx, int cy, Midnight::Color c)
{
    const int size = Menu_Icons::Bitmaps[id].Size;
    ui.Glyph(id, cx - size / 2, cy - size / 2, c);
}

// Primary button: blue gradient, top highlight
static void Menu_Draw_Primary(const Midnight::Canvas& ui, const ML::Rect& r, bool hot)
{
    namespace K = Midnight::Ui;
    const float lift = hot ? .12f : 0.f;
    ui.Gradient(r.X0, r.Y0, r.X1, r.Y1, K::Radius_Md, Midnight::Mix(K::Primary_Light, {255, 255, 255, 255}, lift),
        Midnight::Mix(K::Primary, {255, 255, 255, 255}, lift), 6);
    ui.Rect(r.X0 + K::Radius_Md, r.Y0 + 1, r.X1 - K::Radius_Md, r.Y0 + 2, {255, 255, 255, 70});
}

// Secondary button: frosted, lighter on hover
static void Menu_Draw_Secondary(const Midnight::Canvas& ui, const ML::Rect& r, bool hot)
{
    namespace K = Midnight::Ui;
    ui.Panel(r.X0, r.Y0, r.X1, r.Y1, K::Radius_Md, hot ? K::Selected : Midnight::Color{168, 190, 255, 16},
        hot ? K::Selected_Border : K::Field_Border_Hover, K::Card_Highlight);
}

// Switch, 40 x 22: gradient track and white knob when on, recessed track when off
static void Menu_Draw_Switch(const Midnight::Canvas& ui, const ML::Rect& sw, bool on, bool disabled)
{
    namespace K = Midnight::Ui;
    const int knob_y0 = sw.Y0 + 3, knob_y1 = sw.Y1 - 3, knob = knob_y1 - knob_y0;
    if (on)
    {
        if (disabled) ui.Round(sw.X0, sw.Y0, sw.X1, sw.Y1, sw.Height() / 2, K::Faint);
        else
        {
            ui.Ring(sw.X0 - 2, sw.Y0 - 2, sw.X1 + 2, sw.Y1 + 2, sw.Height() / 2 + 2, Midnight::With_Alpha(K::Primary, 46), 2);
            ui.Gradient(sw.X0, sw.Y0, sw.X1, sw.Y1, sw.Height() / 2, K::Primary_Light, K::Primary, 4);
        }
        ui.Round(sw.X1 - 3 - knob, knob_y0, sw.X1 - 3, knob_y1, knob / 2, K::Primary_Foreground);
    }
    else
    {
        ui.Panel(sw.X0, sw.Y0, sw.X1, sw.Y1, sw.Height() / 2, K::Field, K::Field_Border_Hover);
        ui.Round(sw.X0 + 3, knob_y0, sw.X0 + 3 + knob, knob_y1, knob / 2, disabled ? K::Faint : K::Knob_Off);
    }
}

void Menu_Render(int page, const int* items, int count, int selected, POINT cursor)
{
    using namespace Midnight;
    namespace T = Midnight::Type;
    namespace K = Midnight::Ui;
    Canvas ui;
    const ML::Window& g = Menu_Geometry;
    const ML::Page& layout = Menu_Page_Layout;
    const int scroll = Menu_Scroll[page];
    const int x = g.X, y = g.Y, right = g.X + g.Width, bottom = g.Y + g.Height;
    const bool wide = g.Width >= 900, tall = g.Height >= 460;
    const auto inside = [&](const ML::Rect& r) { return cursor.x >= 0 && r.Contains(cursor.x, cursor.y); };
    const auto mid = [](const ML::Rect& r) { return (r.Y0 + r.Y1) / 2; };
    const auto centre = [](const ML::Rect& r) { return (r.X0 + r.X1) / 2; };

    // ---- backdrop: the game dimmed, darker at the top and bottom, with two soft blue lights behind the glass
    ui.Rect(0, 0, g.Screen_Width, g.Screen_Height, K::Backdrop);
    for (int band = 0; band < 16; ++band)
    {
        const int y0 = g.Screen_Height * band / 16, y1 = g.Screen_Height * (band + 1) / 16;
        const int distance = std::abs(band * 2 + 1 - 16);   // 1 in the middle .. 15 at the edges
        ui.Rect(0, y0, g.Screen_Width, y1, {2, 5, 14, distance * distance / 7});
    }
    const auto glow = [&](int cx, int cy, int rx, int ry, Color c)
    {
        for (int layer = 0; layer < 9; ++layer)
        {
            const int sx = rx * (9 - layer) / 9, sy = ry * (9 - layer) / 9;
            ui.Round(cx - sx, cy - sy, cx + sx, cy + sy, (std::min)(sx, sy), With_Alpha(c, 7));
        }
    };
    glow(x + g.Width / 4, y + g.Height / 5, g.Width * 2 / 5, g.Height * 2 / 5, K::Glow);
    glow(right - g.Width / 6, bottom - g.Height / 5, g.Width / 3, g.Height / 3, K::Glow_Alt);

    // ---- window: soft shadow, light ring, vertical glass gradient, highlight along the top edge
    const int R = K::Radius_Xl;
    ui.Shadow(x, y, right, bottom, R, 16, 70);
    ui.Ring(x, y, right, bottom, R, K::Window_Border);
    ui.Gradient(x + 1, y + 1, right - 1, bottom - 1, R - 1, K::Window_Top, K::Window_Bottom, 20);
    ui.Rect(x + R, y + 1, right - R, y + 2, K::Window_Highlight);

    // Sidebar: a darker strip under the header, following the window's bottom-left corner
    {
        const int top = y + g.Header + 1, low = bottom - 1, height = bottom - y - 2;
        for (int row = top - (y + 1); row < low - (y + 1);)
        {
            const int inset = Canvas::Inset(R - 1, row, height);
            int end = row + 1;
            while (end < low - (y + 1) && Canvas::Inset(R - 1, end, height) == inset) ++end;
            ui.Rect(x + 1 + inset, y + 1 + row, x + g.Side, y + 1 + end, K::Sidebar);
            row = end;
        }
    }

    // ---- header: logo and wordmark, page title with its live status, profile, Save, close
    const int logo = tall ? 36 : 30, logo_x = x + 20, logo_y = y + (g.Header - logo) / 2;
    ui.Round(logo_x - 4, logo_y - 2, logo_x + logo + 4, logo_y + logo + 6, K::Radius_Md + 6, With_Alpha(K::Primary, 34));
    ui.Gradient(logo_x, logo_y, logo_x + logo, logo_y + logo, K::Radius_Md + 2, K::Primary_Light, K::Primary, 6);
    ui.Rect(logo_x + K::Radius_Md, logo_y + 1, logo_x + logo - K::Radius_Md, logo_y + 2, {255, 255, 255, 80});
    Menu_Draw_Glyph(ui, Menu_Icons::Logo, logo_x + logo / 2, logo_y + logo / 2, K::Primary_Foreground);
    const int header_mid = y + g.Header / 2;
    if (wide)
    {
        ui.Text_At(L"COMPITATOR", logo_x + logo + 12, header_mid - (tall ? 8 : 0), K::Foreground, T::Brand);
        if (tall) ui.Text_At(L"WARE  \x00B7  r12.9.26", logo_x + logo + 12, header_mid + 11, K::Muted, T::Tiny);
    }
    const int title_x = wide ? x + 268 : logo_x + logo + 14;
    const int title_right = (g.Show_Chip ? g.Chip.X0 : g.Save.X0) - 16;
    if (wide) ui.Rect(title_x - 22, y + 18, title_x - 21, y + g.Header - 18, K::Divider);
    ui.Text_At(Menu_Pages[page], title_x, header_mid - (tall ? 10 : 0), K::Foreground, T::Title, 0, title_right - title_x);
    wchar_t status[180];
    if (page == 3) swprintf_s(status, L"Raw %.0f ms  \x00B7  jitter %.0f ms  \x00B7  event delay %.0f ms", V7_Network.Raw_Outgoing * 1000.f, V7_Network.Jitter * 1000.f, Statistics_Event_Delay * 1000.f);
    else if (page == 4) swprintf_s(status, L"%hs  \x00B7  observed %d ticks  \x00B7  %hs", V7_Shift.Status(), V7_Shift.Verified, V7_Shift.Reason);
    else if (page == 1) swprintf_s(status, L"Record age %d  \x00B7  context %d  \x00B7  %hs", Combat_Selected_Record_Age, Combat_Selected_Context, Combat_Block_Reason);
    else if (page == 2) swprintf_s(status, L"Condition %d  \x00B7  held target %.1f  \x00B7  phase %d", Anti_Aim_Pattern_State.Condition, Anti_Aim_Pattern_State.Held_Desync, Anti_Aim_Pattern_State.Desync_Commands);
    else swprintf_s(status, L"Weapon %hs  \x00B7  %hs", V7_Current_Weapon ? V7_Weapons[V7_Current_Weapon].Class : "global", Combat_Block_Reason);
    if (tall) ui.Text_At(status, title_x, header_mid + 13, K::Muted, T::Caption, 0, title_right - title_x);
    if (g.Show_Chip)    // profile: a field with the user glyph
    {
        Menu_Draw_Field(ui, g.Chip, false, inside(g.Chip));
        Menu_Draw_Glyph(ui, Menu_Icons::User, g.Chip.X0 + 18, mid(g.Chip), K::Secondary);
        wchar_t name[48];
        swprintf_s(name, L"%hs", V7_Profile_Name[0] ? V7_Profile_Name : "profile");
        ui.Text_At(name, g.Chip.X0 + 34, mid(g.Chip), K::Text, T::Label, 0, g.Chip.Width() - 44);
    }
    {
        Menu_Draw_Primary(ui, g.Save, inside(g.Save));
        Menu_Draw_Glyph(ui, Menu_Icons::Save, g.Save.X0 + 22, mid(g.Save), K::Primary_Foreground);
        ui.Text_At(L"Save", g.Save.X0 + 38, mid(g.Save), K::Primary_Foreground, T::Label);
        const bool close_hot = inside(g.Close);          // ghost icon button
        if (close_hot) ui.Round(g.Close.X0, g.Close.Y0, g.Close.X1, g.Close.Y1, K::Radius_Md, K::Selected);
        Menu_Draw_Glyph(ui, Menu_Icons::Close, centre(g.Close), mid(g.Close), close_hot ? K::Foreground : K::Muted);
    }
    ui.Rect(x + 1, y + g.Header, right - 1, y + g.Header + 1, K::Divider);

    // ---- sidebar: icon above the page name; the active page is a frosted tile with an accent bar
    ui.Rect(x + g.Side, y + g.Header + 1, x + g.Side + 1, bottom - 1, K::Divider);
    for (int i = 0; i < 8; ++i)
    {
        const ML::Rect tile = ML::Nav_Rect(g, i);
        const bool active = i == page, hot = !active && inside(tile);
        if (active)
        {
            ui.Panel(tile.X0, tile.Y0, tile.X1, tile.Y1, K::Radius_Lg, K::Selected, K::Selected_Border, K::Card_Highlight);
            ui.Gradient(tile.X0 - 8, mid(tile) - 10, tile.X0 - 5, mid(tile) + 10, 1, K::Cyan, K::Primary, 4);
        }
        else if (hot) ui.Round(tile.X0, tile.Y0, tile.X1, tile.Y1, K::Radius_Lg, K::Hover);
        const Color ink = active ? K::Foreground : hot ? K::Text : K::Muted;
        if (g.Nav_Height >= 52)
        {
            const int top = tile.Y0 + (tile.Height() - 44) / 2;
            Menu_Draw_Glyph(ui, i, centre(tile), top + 12, active ? K::Primary_Light : ink);
            ui.Text_At(Menu_Pages[i], centre(tile), top + 36, ink, T::Tiny, 1, tile.Width() - 6);
        }
        else ui.Text_At(Menu_Pages[i], centre(tile), mid(tile), ink, T::Tiny, 1, tile.Width() - 6);
    }
    if (tall && g.Nav_Top + 8 * g.Nav_Height + 40 < bottom - g.Footer - 40)
    {
        ui.Text_At(L"Home  close", x + g.Side / 2, bottom - g.Footer - 30, K::Faint, T::Tiny, 1, g.Side - 12);
        ui.Text_At(L"Wheel  scroll", x + g.Side / 2, bottom - g.Footer - 12, K::Faint, T::Tiny, 1, g.Side - 12);
    }

    // ---- cards: frosted panels, a title row with an accent pip and a divider
    const auto screen = [&](const ML::Rect& area) -> ML::Rect
    {
        return {g.Content.X0 + area.X0, g.Content.Y0 + area.Y0 - scroll, g.Content.X0 + area.X1, g.Content.Y0 + area.Y1 - scroll};
    };
    const auto visible = [&](const ML::Rect& r) { return r.Y0 >= g.Content.Y0 && r.Y1 <= g.Content.Y1; };

    for (int c = 0; c < layout.Card_Count; ++c)
    {
        const ML::Rect card = screen(layout.Cards[c].Area);
        const int top = (std::max)(card.Y0, g.Content.Y0), low = (std::min)(card.Y1, g.Content.Y1);
        if (low - top < ML::Header_Height + ML::Row_Height) continue;   // a title alone is not shown
        ui.Panel(card.X0, top, card.X1, low, K::Radius_Lg, K::Card, K::Card_Border, top == card.Y0 ? K::Card_Highlight : Color{0, 0, 0, 0});
    }

    int drop_row = -1;
    for (int n = 0; n < layout.Cell_Count; ++n)
    {
        const ML::Cell& cell = layout.Cells[n];
        const ML::Rect row = screen(cell.Area);
        if (!visible(row) || cell.Item >= count) continue;
        const auto& item = Menu_Items[items[cell.Item]];
        const ML::Rect inner = ML::Row_Inner(row);

        if (cell.Kind == ML::Kind_Header)
        {
            ui.Round(inner.X0, row.Y0 + 15, inner.X0 + 3, row.Y0 + 29, 1, K::Primary_Light);
            ui.Text_At(item.Label, inner.X0 + 12, row.Y0 + 22, K::Foreground, T::Heading, 0, inner.Width() - 12);
            ui.Rect(inner.X0, row.Y1 - 2, inner.X1, row.Y1 - 1, K::Divider);
            continue;
        }

        const bool disabled = item.Weapon_Field && Interface_V7_Weapon_Edit.Integer == 0;
        const Color ink = disabled ? K::Faint : K::Text;
        const bool is_selected = cell.Item == selected;
        if (is_selected) ui.Round(row.X0 + 8, row.Y0 + 1, row.X1 - 8, row.Y1 - 1, K::Radius_Md, K::Selected);
        else if (inside(row)) ui.Round(row.X0 + 8, row.Y0 + 1, row.X1 - 8, row.Y1 - 1, K::Radius_Md, K::Hover);
        const int label_y = row.Y0 + (cell.Kind == 1 ? 17 : row.Height() / 2);

        if (item.Kind == 0)             // Switch
        {
            ui.Text_At(item.Label, inner.X0, label_y, ink, T::Body, 0, ML::Label_Space(0, row));
            Menu_Draw_Switch(ui, ML::Toggle_Rect(row), item.Interface->Integer != 0, disabled);
        }
        else if (item.Kind == 1)        // Slider with a value box: minus | value | plus
        {
            const ML::Rect box = ML::Slider_Value(row), track = ML::Slider_Track(row);
            ui.Text_At(item.Label, inner.X0, label_y, ink, T::Body, 0, ML::Label_Space(1, row));
            Menu_Draw_Field(ui, box, false, inside(box));
            ui.Rect(box.X0 + ML::Value_Step, box.Y0 + 6, box.X0 + ML::Value_Step + 1, box.Y1 - 6, K::Divider);
            ui.Rect(box.X1 - ML::Value_Step - 1, box.Y0 + 6, box.X1 - ML::Value_Step, box.Y1 - 6, K::Divider);
            const ML::Rect minus{box.X0, box.Y0, box.X0 + ML::Value_Step, box.Y1}, plus{box.X1 - ML::Value_Step, box.Y0, box.X1, box.Y1};
            Menu_Draw_Glyph(ui, Menu_Icons::Minus, centre(minus), mid(box), inside(minus) ? K::Foreground : K::Muted);
            Menu_Draw_Glyph(ui, Menu_Icons::Plus, centre(plus), mid(box), inside(plus) ? K::Foreground : K::Muted);
            wchar_t value[32];
            float shown = item.Interface->Floating_Point;
            if (std::fabs(shown) < (item.Step >= 1 ? .5f : .005f)) shown = 0.f;     // never "-0"
            swprintf_s(value, item.Step >= 1 ? L"%.0f" : L"%.2f", shown);
            ui.Text_At(value, centre(box), mid(box), disabled ? K::Faint : K::Foreground, T::Label, 1, box.Width() - 2 * ML::Value_Step);
            const float range = item.Maximum - item.Minimum;
            const float fraction = range > 0 ? std::clamp((item.Interface->Floating_Point - item.Minimum) / range, 0.f, 1.f) : 0.f;
            const int knob = track.X0 + 8 + static_cast<int>((track.Width() - 16) * fraction), cy = mid(track);
            ui.Round(track.X0, cy - 2, track.X1, cy + 2, 2, K::Track);
            if (disabled) ui.Round(track.X0, cy - 2, knob, cy + 2, 2, K::Faint);
            else ui.Bar(track.X0, cy - 2, knob, cy + 2, K::Primary, K::Cyan);
            if (is_selected && !disabled) ui.Round(knob - 12, cy - 12, knob + 12, cy + 12, 12, With_Alpha(K::Primary, 54));
            ui.Round(knob - 8, cy - 8, knob + 8, cy + 8, 8, disabled ? K::Faint : K::Primary_Foreground);
            ui.Round(knob - 3, cy - 3, knob + 3, cy + 3, 3, disabled ? K::Muted : K::Primary);
        }
        else if (item.Kind == 2)        // Secondary button
        {
            const ML::Rect button = ML::Run_Rect(row);
            ui.Text_At(item.Label, inner.X0, label_y, ink, T::Body, 0, ML::Label_Space(2, row));
            Menu_Draw_Secondary(ui, button, inside(button));
            ui.Text_At(L"Run", centre(button), mid(button), K::Foreground, T::Label, 1);
        }
        else if (item.Kind == 3)        // Colour: swatch + name
        {
            const ML::Rect chip = ML::Chip_Rect(row, 136);
            ui.Text_At(item.Label, inner.X0, label_y, ink, T::Body, 0, ML::Label_Space(3, row));
            Menu_Draw_Field(ui, chip, false, inside(chip));
            const int index = Menu_Tint_Index();
            const auto tint = index >= 0 ? Menu_Tints[index].Color : Menu_Tints[0].Color;
            ui.Ring(chip.X0 + 9, mid(chip) - 8, chip.X0 + 25, mid(chip) + 8, K::Radius_Sm - 1, K::Field_Border_Hover);
            ui.Round(chip.X0 + 10, mid(chip) - 7, chip.X0 + 24, mid(chip) + 7, K::Radius_Sm - 2, {tint[0], tint[1], tint[2], 255});
            ui.Text_At(index >= 0 ? Menu_Tints[index].Name : L"Custom", chip.X0 + 34, mid(chip), ink, T::Label, 0, chip.Width() - 42);
        }
        else if (item.Kind == 4)        // Select: value + chevron, a popover when open
        {
            const ML::Rect chip = ML::Chip_Rect(row);
            ui.Text_At(item.Label, inner.X0, label_y, ink, T::Body, 0, ML::Label_Space(4, row));
            const bool open = Menu_Dropdown == items[cell.Item];
            Menu_Draw_Field(ui, chip, open, !open && inside(chip));
            wchar_t value[64];
            Menu_Value_Name(item, item.Interface->Integer, value, 64);
            ui.Text_At(value, chip.X0 + 12, mid(chip), disabled ? K::Faint : K::Foreground, T::Label, 0, chip.Width() - 40);
            Menu_Draw_Glyph(ui, Menu_Icons::Chevron, chip.X1 - 16, mid(chip), open ? K::Primary_Light : K::Muted);
            if (open) drop_row = n;
        }
        else if (item.Kind == 5)        // Key: keycap field
        {
            const ML::Rect chip = ML::Chip_Rect(row, 136);
            ui.Text_At(item.Label, inner.X0, label_y, ink, T::Body, 0, ML::Label_Space(5, row));
            const bool capturing = V7_Bind_Capture == item.Interface;
            Menu_Draw_Field(ui, chip, capturing, !capturing && inside(chip));
            wchar_t key[64];
            if (capturing) wcscpy_s(key, L"Press a key...");
            else Menu_Key_Name(item.Interface->Integer, key);
            const bool unbound = !capturing && item.Interface->Integer <= 0;
            ui.Text_At(key, centre(chip), mid(chip), unbound ? K::Muted : K::Cyan, T::Label, 1, chip.Width() - 16);
        }
        else if (item.Kind == 6)        // Input
        {
            const ML::Rect chip = ML::Chip_Rect(row, 200);
            ui.Text_At(item.Label, inner.X0, label_y, ink, T::Body, 0, ML::Label_Space(6, row));
            Menu_Draw_Field(ui, chip, V7_Profile_Editing, !V7_Profile_Editing && inside(chip));
            wchar_t value[64];
            swprintf_s(value, L"%hs%ls", V7_Profile_Name, V7_Profile_Editing ? L"_" : L"");
            ui.Text_At(value, chip.X0 + 12, mid(chip), K::Cyan, T::Label, 0, chip.Width() - 24);
        }
    }

    // ---- scroll thumb (only when a page does not fit)
    const int view = g.Content.Height();
    if (layout.Height > view)
    {
        const int thumb = (std::max)(32, view * view / layout.Height);
        const int top = g.Content.Y0 + (view - thumb) * scroll / (std::max)(1, layout.Height - view);
        ui.Round(right - 9, top, right - 5, top + thumb, 2, K::Thumb);
    }

    // ---- footer: what the selected row does, and the profile / spread status
    {
        const int fy = bottom - g.Footer, fm = fy + g.Footer / 2 + 1;
        ui.Rect(x + g.Side + 1, fy, right - 1, fy + 1, K::Divider);
        wchar_t footer[180];
        swprintf_s(footer, L"%hs", page == 0 && V7_Effective.Spread > 0.f ? V7_Spread.Status : V7_Profile_Status);
        const int status_w = (std::min)(ui.Width(footer, T::Caption), g.Content.Width() / 3);
        if (selected >= 0 && selected < count && Menu_Items[items[selected]].Kind != ML::Kind_Header)
        {
            Menu_Draw_Glyph(ui, Menu_Icons::Info, g.Content.X0 + 8, fm, K::Primary_Light);
            ui.Text_At(Menu_Description(Menu_Items[items[selected]]), g.Content.X0 + 24, fm, K::Secondary, T::Caption, 0, g.Content.Width() - status_w - 56);
        }
        ui.Text_At(footer, g.Content.X1, fm, K::Faint, T::Caption, 2, status_w);
    }

    // ---- the open list of a named-value row (popover), over everything
    if (Menu_Dropdown >= 0)
    {
        if (drop_row < 0) Menu_Dropdown = -1;
        else
        {
            auto& item = Menu_Items[Menu_Dropdown];
            const ML::Rect row = screen(layout.Cells[drop_row].Area);
            const ML::Dropdown list = ML::Make_Dropdown(row, static_cast<int>(item.Maximum - item.Minimum + 1), g);
            Menu_Drop_Count = list.Count;
            Menu_Drop_X = list.Area.X0; Menu_Drop_W = list.Area.Width(); Menu_Drop_Y = list.Area.Y0 + 4;
            Menu_Drop_Scroll = std::clamp(Menu_Drop_Scroll, 0, (std::max)(0, static_cast<int>(item.Maximum - item.Minimum + 1) - Menu_Drop_Count));
            ui.Shadow(list.Area.X0, list.Area.Y0, list.Area.X1, list.Area.Y1, K::Radius_Lg, 10, 90);
            ui.Panel(list.Area.X0, list.Area.Y0, list.Area.X1, list.Area.Y1, K::Radius_Lg, K::Popover, K::Popover_Border, K::Card_Highlight);
            for (int entry = 0; entry < Menu_Drop_Count; ++entry)
            {
                const int value = static_cast<int>(item.Minimum) + Menu_Drop_Scroll + entry;
                const int entry_y = Menu_Drop_Y + entry * ML::Dropdown::Entry_Height;
                const ML::Rect line = {Menu_Drop_X + 4, entry_y, Menu_Drop_X + Menu_Drop_W - 4, entry_y + ML::Dropdown::Entry_Height};
                const bool current = value == item.Interface->Integer;
                if (inside(line)) ui.Round(line.X0, line.Y0 + 1, line.X1, line.Y1 - 1, K::Radius_Md, K::Selected);
                wchar_t label[64]; Menu_Value_Name(item, value, label, 64);
                ui.Text_At(label, line.X0 + 10, mid(line), current ? K::Foreground : K::Secondary, current ? T::Label : T::Body, 0, line.Width() - 40);
                if (current) Menu_Draw_Glyph(ui, Menu_Icons::Check, line.X1 - 14, mid(line), K::Cyan);
            }
            // More values than rows: a thin thumb on the right edge shows where the window sits (the wheel scrolls it)
            const int values = static_cast<int>(item.Maximum - item.Minimum + 1);
            if (values > Menu_Drop_Count)
            {
                const int track = Menu_Drop_Count * ML::Dropdown::Entry_Height, thumb = (std::max)(14, track * Menu_Drop_Count / values);
                const int top = Menu_Drop_Y + (track - thumb) * Menu_Drop_Scroll / (std::max)(1, values - Menu_Drop_Count);
                ui.Round(list.Area.X1 - 6, top, list.Area.X1 - 3, top + thumb, 1, K::Thumb);
            }
        }
    }

    // ---- cursor: arrow with a dark edge so it reads on the glass
    if (cursor.x >= 0)
    {
        for (int row = 0; row < 12; ++row) ui.Rect(cursor.x - 1, cursor.y + row - 1, cursor.x + row / 2 + 4, cursor.y + row + 2, {0, 0, 0, 150});
        for (int row = 0; row < 11; ++row) ui.Rect(cursor.x, cursor.y + row, cursor.x + row / 2 + 2, cursor.y + row + 1, K::Foreground);
    }
}
