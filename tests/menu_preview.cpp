// Offline check of the menu: the real Menu_Render / Menu_Layout run against a stand-in for the game's ISurface that
// draws into a bitmap (rectangles blended by hand, text through GDI). It asserts the layout invariants the in-game
// input relies on, and writes menu_<screen>_<page>.png next to the executable (build\tests) so the result can be looked at without the game.
//
// Checked: every item of a page is placed exactly once inside its card, cards never overlap and stay inside the
// content area, the normal window shows each page without scrolling, and small screens still lay out (with scrolling).
// The game chain is compiled unoptimized here: this test checks geometry and drawing, not speed.
#pragma clang optimize off
#pragma clang diagnostic ignored "-Wmicrosoft-goto"
#pragma clang diagnostic ignored "-Wchar-subscripts"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "advapi32.lib")
#include <__msvc_all_public_headers.hpp>
#include <Windows.h>
#include <TlHelp32.h>
#include "../third_party/Byte_Manager/Byte_Manager.hpp"
#include "../third_party/Redirection_Manager/Redirection_Manager.hpp"
#include "../src/core/Build_Check.hpp"
#include "../src/core/Extended_Interface.hpp"
#include "../src/prediction/Post_Network_Data_Received.hpp"
#include "../src/core/Sounds.hpp"
#include "../src/render/Hit_Marker.hpp"
#include "../src/network/Event_Processor.hpp"
#include "../src/network/Write_Events.hpp"
#include "../src/render/Precache.hpp"
#include "../src/core/Shutdown.hpp"
#include "../src/prediction/Post_Data_Update.hpp"
#include "../src/prediction/Interpolate.hpp"
#include "../src/prediction/Update_Animation.hpp"
#include "../src/prediction/Compute_Torso_Rotation.hpp"
#include "../src/movement/Setup_Move.hpp"
#include "../src/movement/Fall_Damage.hpp"
#include "../src/movement/Finish_Move.hpp"
#include "../src/movement/Item_Post_Frame.hpp"
#include "../src/aim/Weapon_Spread.hpp"
#include "../src/network/Read_Packets.hpp"
#include "../src/network/Move.hpp"
#include "../src/network/Send_Move.hpp"
#include "../src/network/Send_Datagram.hpp"
#include "../src/network/Packet_Start.hpp"
#include "../src/aim/Autowall.hpp"
#include "../src/movement/Strafe.hpp"
#include "../src/render/Studio_Model.hpp"
#include "../src/aim/Lag_Records.hpp"
#include "../src/anti_aim/Anti_Aim.hpp"
#include "../src/network/Copy_Command.hpp"
#include "../src/render/Visuals.hpp"
#include "../src/render/Menu.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static void Check(bool Ok, const char* Reason)
{
    if (!Ok)
    {
        std::printf("FAIL: %s\n", Reason);
        std::exit(1);
    }
}

// ---- stand-in ISurface -------------------------------------------------------------------------------------------

namespace Fake
{
    static unsigned* Pixels = nullptr;
    static int Width = 0, Height = 0;
    static HDC Dc = nullptr;
    static HBITMAP Bitmap = nullptr;
    static HFONT Fonts[64] = {};
    static unsigned Font_Count = 0, Current_Font = 0;
    static int Fill[4] = {}, Ink[4] = {}, Text_X = 0, Text_Y = 0;

    static void Blend(int x, int y, const int* c)
    {
        if (x < 0 || y < 0 || x >= Width || y >= Height) return;
        unsigned& p = Pixels[y * Width + x];
        const int a = c[3];
        const int r = ((p >> 16) & 255), g = ((p >> 8) & 255), b = (p & 255);
        p = 0xff000000u | ((r + (c[0] - r) * a / 255) << 16) | ((g + (c[1] - g) * a / 255) << 8) | (b + (c[2] - b) * a / 255);
    }

    static void __fastcall Set_Color(void*, void*, int r, int g, int b, int a) { Fill[0] = r; Fill[1] = g; Fill[2] = b; Fill[3] = a; }
    static void __fastcall Draw_Rect(void*, void*, int x0, int y0, int x1, int y1)
    {
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) Blend(x, y, Fill);
    }
    static void __fastcall Set_Text_Font(void*, void*, unsigned font) { Current_Font = font; }
    static void __fastcall Set_Text_Color(void*, void*, int r, int g, int b, int a) { Ink[0] = r; Ink[1] = g; Ink[2] = b; Ink[3] = a; }
    static void __fastcall Set_Text_Pos(void*, void*, int x, int y) { Text_X = x; Text_Y = y; }
    static void __fastcall Print_Text(void*, void*, const wchar_t* text, int length, int)
    {
        SelectObject(Dc, Fonts[Current_Font]);
        SetBkMode(Dc, TRANSPARENT);
        // GDI draws opaque text; the colour is premixed with what is already under the start of the line
        const unsigned under = (Text_X >= 0 && Text_Y >= 0 && Text_X < Width && Text_Y < Height) ? Pixels[Text_Y * Width + Text_X] : 0;
        const int a = Ink[3];
        const int r = Ink[0], g = Ink[1], b = Ink[2];
        const int mr = ((under >> 16) & 255) + (r - ((under >> 16) & 255)) * a / 255;
        const int mg = ((under >> 8) & 255) + (g - ((under >> 8) & 255)) * a / 255;
        const int mb = (under & 255) + (b - (under & 255)) * a / 255;
        SetTextColor(Dc, RGB(mr, mg, mb));
        TextOutW(Dc, Text_X, Text_Y, text, length);
    }
    static unsigned __fastcall Create_Font(void*, void*) { return ++Font_Count; }
    static __int8 __fastcall Set_Glyphs(void*, void*, unsigned font, const char* name, int tall, int weight, int, int, int)
    {
        wchar_t wide[64];
        swprintf_s(wide, L"%hs", name);
        // As VGUI (Win32Font): a positive height asks for the cell (ascent + descent), not the em
        Fonts[font] = CreateFontW(tall, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
            ANTIALIASED_QUALITY, DEFAULT_PITCH, wide);
        return 1;
    }
    static void __fastcall Get_Text_Size(void*, void*, unsigned font, const wchar_t* text, int* width, int* height)
    {
        SelectObject(Dc, Fonts[font]);
        SIZE size{};
        GetTextExtentPoint32W(Dc, text, static_cast<int>(wcslen(text)), &size);
        *width = size.cx; *height = size.cy;
    }

    static void* Table[128] = {};
    static void* Object = Table;

    static void Begin(int width, int height)
    {
        Width = width; Height = height;
        if (!Dc)
        {
            Dc = CreateCompatibleDC(nullptr);
            Table[11] = (void*)Set_Color; Table[12] = (void*)Draw_Rect; Table[17] = (void*)Set_Text_Font;
            Table[19] = (void*)Set_Text_Color; Table[20] = (void*)Set_Text_Pos; Table[22] = (void*)Print_Text;
            Table[64] = (void*)Create_Font; Table[65] = (void*)Set_Glyphs; Table[72] = (void*)Get_Text_Size;
            Midnight::Canvas_Test_Surface = &Object;
        }
        if (Bitmap) DeleteObject(Bitmap);
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = width; info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32; info.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        Bitmap = CreateDIBSection(Dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        SelectObject(Dc, Bitmap);
        Pixels = static_cast<unsigned*>(bits);
        // A stand-in for the game's main menu behind the overlay: a lit scene with big white lettering
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
            {
                const int v = 70 + (x * 60 / width) + (y * 40 / height) + (((x / 64) + (y / 64)) & 1) * 10;
                Pixels[y * width + x] = 0xff000000u | (v << 16) | ((v - 6) << 8) | (v + 4);
            }
        HFONT big = CreateFontW(-height / 7, 0, 0, 0, FW_BLACK, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        SelectObject(Dc, big);
        SetBkMode(Dc, TRANSPARENT);
        SetTextColor(Dc, RGB(240, 240, 240));
        TextOutW(Dc, width / 24, height / 2 - height / 12, L"COUNTER-STRIKE", 14);
        HFONT small_font = CreateFontW(-height / 45, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        SelectObject(Dc, small_font);
        SetTextColor(Dc, RGB(235, 235, 235));
        for (int i = 0; i < 5; ++i)
        {
            const wchar_t* items[] = {L"FIND SERVERS", L"CREATE SERVER", L"VIDEO STRESS TEST", L"OPTIONS", L"QUIT"};
            TextOutW(Dc, width / 24, height * 6 / 10 + i * (height / 36), items[i], static_cast<int>(wcslen(items[i])));
        }
        DeleteObject(big); DeleteObject(small_font);
    }

    static unsigned Crc_Table[256];
    static unsigned Crc(const unsigned char* data, size_t length, unsigned crc = 0xffffffffu)
    {
        if (!Crc_Table[1])
            for (unsigned n = 0; n < 256; ++n)
            {
                unsigned c = n;
                for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
                Crc_Table[n] = c;
            }
        for (size_t i = 0; i < length; ++i) crc = Crc_Table[(crc ^ data[i]) & 255] ^ (crc >> 8);
        return crc;
    }
    static void Chunk(FILE* file, const char* type, const unsigned char* data, unsigned length)
    {
        unsigned char head[8] = {(unsigned char)(length >> 24), (unsigned char)(length >> 16), (unsigned char)(length >> 8), (unsigned char)(length)};
        std::memcpy(head + 4, type, 4);
        std::fwrite(head, 1, 8, file);
        if (length) std::fwrite(data, 1, length, file);
        unsigned crc = Crc(head + 4, 4);
        if (length) crc = Crc(data, length, crc);
        crc = ~crc;
        const unsigned char tail[4] = {(unsigned char)(crc >> 24), (unsigned char)(crc >> 16), (unsigned char)(crc >> 8), (unsigned char)(crc)};
        std::fwrite(tail, 1, 4, file);
    }
    // Uncompressed (stored) deflate: large files, no dependency
    static void Save_Png(const char* path)
    {
        const size_t row = 1 + static_cast<size_t>(Width) * 3, raw_size = row * Height;
        unsigned char* raw = static_cast<unsigned char*>(std::malloc(raw_size));
        for (int y = 0; y < Height; ++y)
        {
            raw[y * row] = 0;
            for (int x = 0; x < Width; ++x)
            {
                const unsigned p = Pixels[y * Width + x];
                raw[y * row + 1 + x * 3] = (p >> 16) & 255; raw[y * row + 2 + x * 3] = (p >> 8) & 255; raw[y * row + 3 + x * 3] = p & 255;
            }
        }
        const size_t blocks = (raw_size + 65534) / 65535;
        unsigned char* z = static_cast<unsigned char*>(std::malloc(raw_size + blocks * 5 + 6));
        size_t n = 0;
        z[n++] = 0x78; z[n++] = 0x01;
        unsigned a = 1, b = 0;
        for (size_t i = 0; i < raw_size; ++i) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
        for (size_t offset = 0; offset < raw_size; offset += 65535)
        {
            const unsigned len = static_cast<unsigned>((std::min<size_t>)(65535, raw_size - offset));
            z[n++] = offset + len >= raw_size ? 1 : 0;
            z[n++] = len & 255; z[n++] = len >> 8; z[n++] = ~len & 255; z[n++] = (~len >> 8) & 255;
            std::memcpy(z + n, raw + offset, len); n += len;
        }
        const unsigned adler = (b << 16) | a;
        z[n++] = adler >> 24; z[n++] = adler >> 16; z[n++] = adler >> 8; z[n++] = adler;
        FILE* file = std::fopen(path, "wb");
        Check(file != nullptr, "png file can be created");
        const unsigned char signature[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
        std::fwrite(signature, 1, 8, file);
        const unsigned char header[13] = {(unsigned char)(Width >> 24), (unsigned char)(Width >> 16), (unsigned char)(Width >> 8), (unsigned char)(Width),
            (unsigned char)(Height >> 24), (unsigned char)(Height >> 16), (unsigned char)(Height >> 8), (unsigned char)(Height), 8, 2, 0, 0, 0};
        Chunk(file, "IHDR", header, 13);
        Chunk(file, "IDAT", z, static_cast<unsigned>(n));
        Chunk(file, "IEND", nullptr, 0);
        std::fclose(file);
        std::free(raw); std::free(z);
    }
}

// ---- scene state -------------------------------------------------------------------------------------------------

static char Tint_Text[32] = "0.70 0.35 0.80";

static void Populate_Settings()
{
    Interface_Wall_Tint.String = Tint_Text;
    int n = 0;
    for (auto& item : Menu_Items)
    {
        if (!item.Interface || item.Kind == Menu_Layout::Kind_Header) continue;
        ++n;
        switch (item.Kind)
        {
        case 0: item.Interface->Integer = (n % 3) != 0; item.Interface->Floating_Point = float(item.Interface->Integer); break;
        case 1:
        {
            const float value = item.Minimum + (item.Maximum - item.Minimum) * (0.15f + 0.1f * (n % 7));
            item.Interface->Floating_Point = value; item.Interface->Integer = static_cast<int>(value);
            break;
        }
        case 4: item.Interface->Integer = static_cast<int>(item.Minimum) + (n % 2); item.Interface->Floating_Point = float(item.Interface->Integer); break;
        case 5: item.Interface->Integer = n % 3 ? 'A' + n % 20 : 0; break;
        }
    }
    Interface_V7_Weapon_Edit.Integer = 3; // weapon fields enabled
    std::snprintf(V7_Profile_Name, sizeof(V7_Profile_Name), "hvh_main");
}

struct Frame
{
    int Items[Menu_Layout::Maximum_Cells];
    unsigned char Kinds[Menu_Layout::Maximum_Cells];
    int Count = 0;
};

static Frame Prepare(int page, int screen_width, int screen_height)
{
    Frame frame;
    Menu_Geometry = Menu_Layout::Make_Window(screen_width, screen_height);
    for (int i = 0; i < static_cast<int>(sizeof(Menu_Items) / sizeof(Menu_Items[0])); ++i)
        if (Menu_Items[i].Page == page)
        {
            Check(frame.Count < Menu_Layout::Maximum_Cells, "a page fits the layout's cell capacity");
            frame.Items[frame.Count] = i;
            frame.Kinds[frame.Count++] = static_cast<unsigned char>(Menu_Items[i].Kind);
        }
    Menu_Layout::Build_Page(Menu_Page_Layout, frame.Kinds, frame.Count, Menu_Geometry.Content.Width(), Menu_Geometry.Columns);
    return frame;
}

static int Cut_Labels = 0; // reported at the end so one run lists them all

static void Check_Layout(int page, const Frame& frame, const char* name, bool must_fit)
{
    const auto& g = Menu_Geometry;
    const auto& layout = Menu_Page_Layout;
    char reason[200];
    int seen[Menu_Layout::Maximum_Cells] = {};
    Check(layout.Cell_Count == frame.Count, "every item of the page has a cell");
    for (int i = 0; i < layout.Cell_Count; ++i)
    {
        const auto& cell = layout.Cells[i];
        Check(cell.Item >= 0 && cell.Item < frame.Count && ++seen[cell.Item] == 1, "each item is placed exactly once");
        const auto& card = layout.Cards[cell.Card].Area;
        std::snprintf(reason, sizeof reason, "%s page %d: cell %d inside its card", name, page, i);
        Check(cell.Area.X0 >= card.X0 && cell.Area.X1 <= card.X1 && cell.Area.Y0 >= card.Y0 && cell.Area.Y1 <= card.Y1, reason);
        std::snprintf(reason, sizeof reason, "%s page %d: cell %d inside the content width", name, page, i);
        Check(cell.Area.X0 >= 0 && cell.Area.X1 <= g.Content.Width(), reason);
        Check(cell.Area.Height() == Menu_Layout::Cell_Height(cell.Kind), "cell height follows its kind");
    }
    for (int a = 0; a < layout.Card_Count; ++a)
    {
        Check(layout.Cards[a].Area.Y1 <= layout.Height, "cards end within the page height");
        for (int b = 0; b < a; ++b)
        {
            const auto& p = layout.Cards[a].Area; const auto& q = layout.Cards[b].Area;
            std::snprintf(reason, sizeof reason, "%s page %d: cards %d and %d do not overlap", name, page, a, b);
            Check(p.X1 <= q.X0 || q.X1 <= p.X0 || p.Y1 <= q.Y0 || q.Y1 <= p.Y0, reason);
        }
    }
    // No label is cut short ("..."): each fits the room its row leaves next to the control
    {
        const Midnight::Canvas ui;
        int cut = 0;
        for (int i = 0; i < layout.Cell_Count; ++i)
        {
            const auto& cell = layout.Cells[i];
            if (cell.Kind == Menu_Layout::Kind_Header) continue;
            const wchar_t* label = Menu_Items[frame.Items[cell.Item]].Label;
            const int space = Menu_Layout::Label_Space(cell.Kind, cell.Area), width = ui.Width(label, Midnight::Type::Body);
            if (width > space)
            {
                std::printf("  label too long on %s: \"%ls\" needs %d px, has %d\n", name, label, width, space);
                ++cut;
            }
        }
        Cut_Labels += cut;
    }
    if (must_fit)
    {
        std::snprintf(reason, sizeof reason, "%s page %d (%s) fits without scrolling: %d > %d", name, page, "", layout.Height, g.Content.Height());
        Check(layout.Height <= g.Content.Height(), reason);
    }
    std::printf("  %-10s page %d %-9ls  %d cards, height %4d / %4d%s\n", name, page, Menu_Pages[page], layout.Card_Count, layout.Height,
        g.Content.Height(), layout.Height > g.Content.Height() ? "  (scrolls)" : "");
}

static void Render(int page, int screen_width, int screen_height, int cursor_x, int cursor_y, int selected_row, const char* png)
{
    Fake::Begin(screen_width, screen_height);
    const Frame frame = Prepare(page, screen_width, screen_height);
    Menu_Render(page, frame.Items, frame.Count, selected_row, POINT{cursor_x, cursor_y});
    if (png) Fake::Save_Png(png);
}

int main()
{
    Populate_Settings();
    // Images go next to the executable (build\tests when run by run_tests.ps1)
    char folder[MAX_PATH], path[MAX_PATH + 64];
    GetModuleFileNameA(nullptr, folder, MAX_PATH);
    *std::strrchr(folder, '\\') = 0;

    struct Screen { const char* Name; int Width, Height; bool Fits; };
    const Screen screens[] = {{"1920x1080", 1920, 1080, true}, {"1600x900", 1600, 900, false}, {"1366x768", 1366, 768, false},
        {"1024x768", 1024, 768, false}, {"800x600", 800, 600, false}};
    for (const Screen& screen : screens)
        for (int page = 0; page < 8; ++page)
        {
            // Every kind of row is drawn at least once without crashing; images for the big screens only
            std::snprintf(path, sizeof path, "%s\\menu_%s_%d.png", folder, screen.Name, page);
            const bool image = screen.Width >= 1366 || page == 2;
            Render(page, screen.Width, screen.Height, screen.Width / 2, screen.Height / 3, 2, image ? path : nullptr);
            // 1600x900: Anti-aim (the one 43-setting page) may scroll a little; every other page must fit
            Check_Layout(page, Prepare(page, screen.Width, screen.Height), screen.Name, screen.Fits || (screen.Height >= 900 && page != 2));
        }

    // An open list, a key being captured and a tint row, on the pages that have them
    Menu_Dropdown = -1;
    for (int i = 0; i < static_cast<int>(sizeof(Menu_Items) / sizeof(Menu_Items[0])); ++i)
        if (Menu_Items[i].Kind == 4 && Menu_Items[i].Page == 2 && Menu_Items[i].Interface == &Interface_Yaw_Pattern) Menu_Dropdown = i;
    Check(Menu_Dropdown >= 0, "the yaw pattern row exists");
    V7_Bind_Capture = &Interface_Fake_Duck_Key;
    std::snprintf(path, sizeof path, "%s\\menu_1920x1080_open_list.png", folder);
    Render(2, 1920, 1080, 700, 400, 18, path);
    Check(Menu_Drop_Count > 0 && Menu_Drop_W > 0, "the open list has a position for the mouse");
    Menu_Dropdown = -1; V7_Bind_Capture = nullptr;

    Check(Cut_Labels == 0, "labels fit their rows");

    // Settings persistence coverage: verify active Phase 1-4 controls bind into V7_Settings
    {
        const int prev_count = V7_Setting_Count;
        Interface_Structure* expected[] = {
            &Interface_Extrapolate_Recent_Curve, &Interface_Anti_Aim_Roll,
            &Interface_AA_Model_Mode, &Interface_AA_Model_Air_Mode,
            &Interface_AA_Model_Prefix_Mode, &Interface_Circle_Strafe_Variation
        };
        const char* names[] = {
            "Extrapolate_Recent_Curve", "Anti_Aim_Roll",
            "AA_Model_Mode", "AA_Model_Air_Mode",
            "AA_Model_Prefix_Mode", "Circle_Strafe_Variation"
        };
        for (int k = 0; k < 6; ++k)
            V7_Register_Setting(expected[k], names[k], "0", nullptr);
        Menu_Update_Bindings();
        for (int k = 0; k < 6; ++k)
            Check(V7_Settings[prev_count + k].Included, "menu setting must be Included for profiles");
        V7_Setting_Count = prev_count;
    }

    // Fakelag_Decide during V7_Shift burst must preserve Local_Networked_Origin and report remaining shift horizon
    {
        const auto saved_shift = V7_Shift;
        float saved_net[3];
        std::memcpy(saved_net, Local_Networked_Origin, sizeof(saved_net));
        Local_Networked_Origin[0] = 10.f; Local_Networked_Origin[1] = 20.f; Local_Networked_Origin[2] = 0.f;
        float origin[3] = {500.f, 600.f, 0.f}, prev[3] = {490.f, 590.f, 0.f}, vel[3] = {300.f, 0.f, 0.f};
        __int8 send_pkt = 1, force_send = 1;
        Fakelag_Structure fl{};
        V7_Shift.In_Burst = true; V7_Shift.Extra = 6; V7_Shift.Ordinal = 2;
        Fakelag_Decide(nullptr, origin, prev, vel, 4, send_pkt, force_send, &fl);
        Check(send_pkt == 0 && force_send == 0, "Fakelag_Decide clears send flags during shift burst");
        Check(fl.Planned_Choke == 8 && fl.Predicted_Send_Packet == 0 && fl.Hide_Shot_Active == 0, "Fakelag_Decide reports burst horizon");
        Check(Local_Networked_Origin[0] == 10.f && Local_Networked_Origin[1] == 20.f, "Fakelag_Decide preserves networked origin during shift burst");
        std::memcpy(Local_Networked_Origin, saved_net, sizeof(saved_net));
        V7_Shift = saved_shift;
    }

    // Layout rules on their own
    {
        unsigned char kinds[] = {7, 0, 0, 7, 1, 7, 4};
        Menu_Layout::Page page;
        Menu_Layout::Build_Page(page, kinds, 7, 700, 2);
        Check(page.Card_Count == 3 && page.Cell_Count == 7, "headers start cards");
        Check(page.Cards[1].Area.X0 > page.Cards[0].Area.X0, "the second card goes to the second column");
        Check(page.Cards[2].Area.Y0 == page.Cards[0].Area.Y1 + Menu_Layout::Gap || page.Cards[2].Area.Y0 == page.Cards[1].Area.Y1 + Menu_Layout::Gap,
            "the third card goes under the shorter column");
        Menu_Layout::Build_Page(page, kinds, 0, 700, 3);
        Check(page.Card_Count == 0 && page.Height == 0, "an empty page has no height");
        unsigned char plain[] = {0, 0, 1};
        Menu_Layout::Build_Page(page, plain, 3, 400, 1);
        Check(page.Card_Count == 1 && page.Cells[0].Area.Y0 > 0, "rows before any title share one card");
    }

    std::puts("Menu preview passed: layout invariants on 5 screen sizes, every row kind drawn, PNGs next to the test executable");
    return 0;
}
