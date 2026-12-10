#pragma once
#include "Menu_Icons.hpp"
#include "Menu_Font_Data.hpp"

// Design system of the menu and the HUD panels: "Midnight glass".
//
// * Colour: one midnight-blue family. The window is translucent glass over a dimmed, softly lit backdrop; surfaces on
//   it are frosted layers (a blue-white tint at low alpha) with 1 px light borders and a top highlight. One accent, a
//   bright blue with a cyan end for gradients, values and key names. No purple.
// * Type: Montserrat (embedded, Menu_Font_Data.hpp), one face per weight, a six-step scale. Every menu role is
//   calibrated against the game's font renderer, so the sizes hold in game.
// * Shape: radius scale 6 / 8 / 12 / 16. Translucent layers never overlap themselves: a panel is a 1 px ring plus a
//   fill exactly inside it (Canvas::Ring / Canvas::Round), so borders do not darken or lighten the fill under them.
// * Components (Menu_Render.hpp) use only these tokens: glass panel, card, field (input / select / value box / key),
//   switch, slider, primary and secondary buttons, sidebar item, popover, scroll thumb, focus ring.
namespace Midnight
{
    struct Color { int R, G, B, A = 255; };

    namespace Ui
    {
        // ---- surfaces, back to front
        constexpr Color Backdrop{3, 6, 16, 172};             // over the game, behind the window
        constexpr Color Glow{48, 98, 226}, Glow_Alt{34, 150, 232};
        constexpr Color Window_Top{19, 30, 62, 236}, Window_Bottom{7, 12, 28, 244};
        constexpr Color Window_Border{168, 190, 255, 40}, Window_Highlight{205, 220, 255, 64};
        constexpr Color Sidebar{4, 8, 20, 96};
        constexpr Color Card{160, 184, 255, 13}, Card_Border{168, 190, 255, 28}, Card_Highlight{205, 220, 255, 40};
        constexpr Color Field{3, 7, 20, 150}, Field_Hover{12, 20, 44, 170};
        constexpr Color Field_Border{168, 190, 255, 36}, Field_Border_Hover{168, 190, 255, 66};
        constexpr Color Popover{12, 20, 42, 255}, Popover_Border{168, 190, 255, 46};
        constexpr Color Hover{168, 190, 255, 12}, Selected{120, 160, 255, 24}, Selected_Border{140, 175, 255, 56};
        constexpr Color Divider{168, 190, 255, 20}, Track{168, 190, 255, 34}, Thumb{168, 190, 255, 60};

        // ---- ink
        constexpr Color Foreground{238, 242, 255}, Text{214, 222, 245}, Secondary{168, 180, 214};
        constexpr Color Muted{122, 136, 176}, Faint{84, 97, 134};

        // ---- accent
        constexpr Color Primary{78, 134, 255}, Primary_Light{120, 168, 255}, Cyan{104, 208, 255};
        constexpr Color Primary_Foreground{255, 255, 255}, Ring{96, 150, 255, 90};
        constexpr Color Knob_Off{150, 164, 204}, Destructive{248, 96, 106};

        constexpr int Radius_Sm = 6, Radius_Md = 8, Radius_Lg = 12, Radius_Xl = 16;
    }

    // HUD panels (watermark, indicators, binds) use the same family under their older names
    constexpr Color Text = Ui::Foreground, Muted = Ui::Secondary, Dim = Ui::Muted;
    constexpr Color Accent = Ui::Primary_Light, Accent_Alt = Ui::Cyan, Surface{8, 13, 30, 236};
    constexpr Color Card{20, 31, 62, 238}, Border{52, 72, 120, 220};

    constexpr Color Mix(Color a, Color b, float t)
    {
        return {a.R + static_cast<int>((b.R - a.R) * t), a.G + static_cast<int>((b.G - a.G) * t),
            a.B + static_cast<int>((b.B - a.B) * t), a.A + static_cast<int>((b.A - a.A) * t)};
    }
    constexpr Color With_Alpha(Color c, int a) { c.A = a; return c; }

    // ---- type scale. Em is the size in pixels the text should really have. The game asks Windows for a font by cell
    // height (ascent + descent), so a menu role is created, measured on "Minimum wall damage" and created again until
    // its em is right. Reference: that string's advance per em in each face (GDI, measured at 200 px). Centre: where
    // the middle of the letters sits in the line, in percent of the line height (Montserrat has a tall ascent).
    // Roles 0 and 1 are the HUD's (Segoe UI, left as requested: its panels are laid out for it).
    //   Title 20 SemiBold page title    Heading 14 SemiBold card titles    Label 13 SemiBold values, buttons
    //   Body 13 Medium setting names    Caption 12 Medium descriptions     Tiny 11 SemiBold sidebar, hints
    //   Brand 15 Bold wordmark
    namespace Type
    {
        enum Role { Hud = 0, Hud_Small = 1, Title = 2, Heading = 3, Label = 4, Body = 5, Caption = 6, Tiny = 7, Brand = 8, Count = 9 };
        struct Spec { int Em; const char* Face; int Weight; float Reference; int Centre; bool Calibrate; };
        constexpr Spec Specs[Count] =
        {
            {14, "Segoe UI", 400, 10.08f, 55, false}, {12, "Segoe UI", 400, 10.08f, 55, false},
            {20, "Montserrat SemiBold", 400, 11.93f, 50, true}, {14, "Montserrat SemiBold", 400, 11.93f, 50, true},
            {13, "Montserrat SemiBold", 400, 11.93f, 50, true}, {13, "Montserrat Medium", 400, 11.815f, 50, true},
            {12, "Montserrat Medium", 400, 11.815f, 50, true}, {11, "Montserrat SemiBold", 400, 11.93f, 50, true},
            {15, "Montserrat Bold", 400, 12.05f, 50, true},
        };
        // Montserrat's cell height per em (OS/2 win ascent + descent): the first request, so calibration needs one pass
        constexpr float Cell_Ratio = 1.562f;
    }

    // The embedded Montserrat, registered privately in this process once (GDI then lists its named weights as faces)
    inline bool Register_Fonts()
    {
        static const bool registered = []
        {
            DWORD faces = 0;
            const HANDLE handle = AddFontMemResourceEx(const_cast<unsigned int*>(Menu_Font_Data::Montserrat),
                Menu_Font_Data::Montserrat_Size, nullptr, &faces);
            Statistics_Log("UI FONT -> embedded Montserrat %s, %lu faces", handle ? "registered" : "NOT registered (system fallback)", faces);
            return handle != nullptr;
        }();
        return registered;
    }

    constexpr Color Player_Team(int team) { return team == 2 ? Color{255, 151, 127} : Color{115, 201, 255}; }

    // Offline previews (tests/menu_preview.cpp) draw into a bitmap through a stand-in surface instead of the game's
    inline void* Canvas_Test_Surface = nullptr;

    struct Canvas
    {
        struct Int_Rect { int X0, Y0, X1, Y1; };
        using Fill_Array = void(__thiscall*)(void*, Int_Rect*, int);
        void* Surface;
        Fill_Array Batch = nullptr;
        Canvas() : Surface(Canvas_Test_Surface ? Canvas_Test_Surface : *(void**)608279384)
        {
            // ISurface::DrawFilledRectArray, slot 13, verified in this local
            // v34 surface binary. Use RVAs because the module is relocated.
            static const auto module = reinterpret_cast<const unsigned char*>(GetModuleHandleW(L"vguimatsurface.dll"));
            static const bool verified = []
            {
                if (!module) return false;
                const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
                if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
                const auto* pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(module + dos->e_lfanew);
                const unsigned char code[] = {0x83,0xec,0x40,0x56,0x8b,0xf1,0x80,0x7e,0x23,0x00};
                return pe->Signature == IMAGE_NT_SIGNATURE && pe->FileHeader.TimeDateStamp == 0x46709861
                    && pe->OptionalHeader.SizeOfImage == 0xd0000 && !memcmp(module + 0x109c0, code, sizeof(code));
            }();
            const auto target = Surface ? (*reinterpret_cast<const unsigned int* const*>(Surface))[13] : 0u;
            const auto base = reinterpret_cast<unsigned int>(module);
            if (verified && (target == base + 0x109c0 || target == base + 0x14190 || target == base + 0x13930))
                Batch = reinterpret_cast<Fill_Array>(target);
            static bool reported = false;
            if (!reported)
            {
                reported = true;
                Statistics_Log("UI BATCH -> rounded-strip arrays %s | surface build/signature %d | slot 13 RVA %08X",
                    Batch ? "enabled" : "legacy fallback", verified, target >= base ? target - base : 0u);
            }
        }
        unsigned int Method(unsigned int offset) const { return *(unsigned int*)Surface + offset; }
        void Set_Fill_Color(Color c) const
        {
            using Set = void(__thiscall**)(void*, int, int, int, int);
            (*Set(Method(0x2C)))(Surface, c.R, c.G, c.B, c.A);
        }
        void Draw_Fill(int x, int y, int right, int bottom) const
        {
            using Draw = void(__thiscall**)(void*, int, int, int, int);
            (*Draw(Method(0x30)))(Surface, x, y, right, bottom);
        }
        void Draw_Fills(Int_Rect* rectangles, int count) const
        {
            if (!count) return;
            if (Batch) Batch(Surface, rectangles, count);
            else for (int i = 0; i < count; ++i)
                Draw_Fill(rectangles[i].X0, rectangles[i].Y0, rectangles[i].X1, rectangles[i].Y1);
        }
        void Rect(int x, int y, int right, int bottom, Color c) const
        {
            if (right <= x || bottom <= y || c.A <= 0) return;
            Set_Fill_Color(c);
            Draw_Fill(x, y, right, bottom);
        }

        // Horizontal inset of row `row` (0 = top) of a rounded rectangle `height` rows tall with corner `radius`
        static int Inset(int radius, int row, int height)
        {
            if (radius <= 0) return 0;
            const int from_edge = row < radius ? row : height - 1 - row;
            if (from_edge < 0 || from_edge >= radius) return 0;
            const int dy = 2 * (radius - from_edge) - 1;
            const int room = 4 * radius * radius - dy * dy;
            if (room <= 0) return radius;
            int root = static_cast<int>(std::sqrt(static_cast<float>(room)));
            while (root * root > room) --root;
            while ((root + 1) * (root + 1) <= room) ++root;
            return radius - root / 2;
        }
        static int Clamp_Radius(int x, int y, int right, int bottom, int radius)
        {
            return std::clamp(radius, 0, (std::min)((right - x) / 2, (bottom - y) / 2));
        }

        // Batched strips: consecutive rows with the same insets become one rectangle per side
        struct Strips
        {
            const Canvas& Ui;
            Int_Rect Rects[64];
            int Count = 0;
            void Add(int x0, int y0, int x1, int y1)
            {
                if (x1 <= x0 || y1 <= y0) return;
                if (Count == 64) { Ui.Draw_Fills(Rects, Count); Count = 0; }
                Rects[Count++] = {x0, y0, x1, y1};
            }
            void Flush() { Ui.Draw_Fills(Rects, Count); Count = 0; }
        };

        // Filled rounded rectangle
        void Round(int x, int y, int right, int bottom, int radius, Color c) const
        {
            if (right <= x || bottom <= y || c.A <= 0) return;
            radius = Clamp_Radius(x, y, right, bottom, radius);
            Set_Fill_Color(c);
            Strips strips{*this};
            const int height = bottom - y;
            for (int row = 0; row < height;)
            {
                const int inset = Inset(radius, row, height);
                int end = row + 1;
                while (end < height && Inset(radius, end, height) == inset) ++end;
                strips.Add(x + inset, y + row, right - inset, y + end);
                row = end;
            }
            strips.Flush();
        }

        // The outline of a rounded rectangle, `thickness` px, exactly outside Round(x + t, y + t, right - t,
        // bottom - t, radius - t): ring and fill never overlap
        void Ring(int x, int y, int right, int bottom, int radius, Color c, int thickness = 1) const
        {
            if (right <= x || bottom <= y || c.A <= 0 || thickness <= 0) return;
            radius = Clamp_Radius(x, y, right, bottom, radius);
            const int t = thickness, height = bottom - y, inner_radius = (std::max)(0, radius - t);
            const int inner_height = height - 2 * t;
            const int inner_clamped = inner_height > 0 ? (std::min)(inner_radius, (std::min)((right - x - 2 * t) / 2, inner_height / 2)) : 0;
            Set_Fill_Color(c);
            Strips strips{*this};
            auto edges = [&](int row, int& outer, int& inner)
            {
                outer = Inset(radius, row, height);
                inner = row < t || row >= height - t ? -1 : t + Inset(inner_clamped, row - t, inner_height);
            };
            for (int row = 0; row < height;)
            {
                int outer, inner;
                edges(row, outer, inner);
                int end = row + 1;
                for (int o, i; end < height; ++end) { edges(end, o, i); if (o != outer || i != inner) break; }
                if (inner < 0) strips.Add(x + outer, y + row, right - outer, y + end);
                else
                {
                    strips.Add(x + outer, y + row, x + inner, y + end);
                    strips.Add(right - inner, y + row, right - outer, y + end);
                }
                row = end;
            }
            strips.Flush();
        }

        // Rounded rectangle with a vertical gradient (top to bottom colour, in `steps` bands)
        void Gradient(int x, int y, int right, int bottom, int radius, Color top, Color low, int steps = 12) const
        {
            if (right <= x || bottom <= y) return;
            radius = Clamp_Radius(x, y, right, bottom, radius);
            const int height = bottom - y;
            steps = std::clamp(steps, 1, height);
            for (int row = 0; row < height;)
            {
                const int inset = Inset(radius, row, height), band = row * steps / height;
                int end = row + 1;
                while (end < height && Inset(radius, end, height) == inset && end * steps / height == band) ++end;
                Rect(x + inset, y + row, right - inset, y + end, Mix(top, low, steps > 1 ? band / float(steps - 1) : 0.f));
                row = end;
            }
        }

        // Horizontal gradient bar (slider fills), square ends inside a rounded cap of the first and last colour
        void Bar(int x, int y, int right, int bottom, Color left, Color end_color) const
        {
            const int width = right - x;
            if (width <= 0 || bottom <= y) return;
            const int radius = (bottom - y) / 2, slices = std::clamp(width / 10, 1, 16);
            if (width <= 2 * radius) { Round(x, y, right, bottom, radius, left); return; }
            Round(x, y, x + 2 * radius, bottom, radius, left);
            Round(right - 2 * radius, y, right, bottom, radius, end_color);
            const int x0 = x + radius, x1 = right - radius;
            for (int s = 0; s < slices; ++s)
                Rect(x0 + (x1 - x0) * s / slices, y, x0 + (x1 - x0) * (s + 1) / slices, bottom,
                    Mix(left, end_color, slices > 1 ? s / float(slices - 1) : 0.f));
        }

        // A frosted surface: ring, fill exactly inside it, and a 1 px highlight along the top edge
        void Panel(int x, int y, int right, int bottom, int radius, Color fill, Color border, Color highlight = {0, 0, 0, 0}) const
        {
            Ring(x, y, right, bottom, radius, border);
            Round(x + 1, y + 1, right - 1, bottom - 1, (std::max)(0, radius - 1), fill);
            if (highlight.A > 0) Rect(x + radius, y + 1, right - radius, y + 2, highlight);
        }
        // Soft shadow outside a rounded rectangle (rings only, so a translucent surface above it stays clean)
        void Shadow(int x, int y, int right, int bottom, int radius, int spread, int alpha) const
        {
            for (int layer = 1; layer <= spread; layer += 2)
                Ring(x - layer - 1, y - layer - 1 + layer / 3, right + layer + 1, bottom + layer + 1 + layer / 3, radius + layer + 1,
                    {0, 0, 0, alpha * (spread + 1 - layer) / (spread + 1)}, 2);
        }
        // Legacy HUD panel (watermark, indicators, binds)
        void Glass(int x, int y, int right, int bottom, int radius = 12) const
        {
            Shadow(x, y, right, bottom, radius, 6, 46);
            Panel(x, y, right, bottom, radius, Midnight::Surface, With_Alpha(Ui::Window_Border, 70), Ui::Window_Highlight);
        }
        // A bordered surface; with a ring, a 2 px focus ring outside it first
        void Box(int x, int y, int right, int bottom, int radius, Color fill, Color border, bool ring = false) const
        {
            if (ring) Ring(x - 3, y - 3, right + 3, bottom + 3, radius + 3, Ui::Ring, 2);
            Panel(x, y, right, bottom, radius, fill, border);
        }
        // An interface glyph or icon (Menu_Icons.hpp), top left at x, y, drawn as one batch of rectangles per alpha level
        void Glyph(int id, int x, int y, Color c) const
        {
            if (id < 0 || id >= Menu_Icons::Count) return;
            const auto& bitmap = Menu_Icons::Bitmaps[id];
            for (int level = 15; level >= 1; --level)
            {
                Int_Rect batch[64];
                int count = 0;
                bool colored = false;
                for (int row = 0; row < bitmap.Size; ++row)
                {
                    const char* line = bitmap.Row[row];
                    for (int column = 0; column < bitmap.Size;)
                    {
                        const char digit = line[column];
                        const int value = digit <= '9' ? digit - '0' : digit - 'a' + 10;
                        if (value != level) { ++column; continue; }
                        int end = column + 1;
                        while (end < bitmap.Size && line[end] == digit) ++end;
                        if (!colored) { Set_Fill_Color(With_Alpha(c, c.A * level / 15)); colored = true; }
                        if (count == 64) { Draw_Fills(batch, count); count = 0; }
                        batch[count++] = {x + column, y + row, x + end, y + row + 1};
                        column = end;
                    }
                }
                Draw_Fills(batch, count);
            }
        }
        // Fonts: one per type role (see Midnight::Type). A menu role is created, measured, and created again at the
        // size whose measured width gives the intended em.
        unsigned int Font(int role = 0) const
        {
            static unsigned int fonts[Type::Count]{};
            role = std::clamp(role, 0, static_cast<int>(Type::Count) - 1);
            if (!fonts[role])
            {
                using Create = unsigned int(__thiscall**)(void*);
                using Setup = __int8(__thiscall**)(void*, unsigned int, const char*, int, int, int, int, int);
                using Measure = void(__thiscall**)(void*, unsigned int, const wchar_t*, int*, int*);
                const Type::Spec& spec = Type::Specs[role];
                if (spec.Calibrate) Register_Fonts();
                int request = spec.Calibrate ? static_cast<int>(spec.Em * Type::Cell_Ratio + 0.5f) : spec.Em;
                for (int pass = 0; pass < 4; ++pass)
                {
                    const unsigned int font = (*Create(Method(0x100)))(Surface);
                    if (!(*Setup(Method(0x104)))(Surface, font, spec.Face, request, spec.Weight, 0, 0, 0x10))
                    {
                        fonts[role] = Surface_Font();
                        break;
                    }
                    fonts[role] = font;
                    if (!spec.Calibrate) break;
                    int width = 0, height = 0;
                    (*Measure(Method(0x120)))(Surface, font, L"Minimum wall damage", &width, &height);
                    const float em = width / spec.Reference;
                    if (em <= 0.f || (em > spec.Em * 0.96f && em < spec.Em * 1.05f)) break;
                    const int next = (std::max)(6, static_cast<int>(request * spec.Em / em + 0.5f));
                    if (next == request) break;
                    request = next;
                }
            }
            return fonts[role];
        }
        // Line height of a role, and the y that puts the middle of its letters on centre_y
        int Height(int role) const
        {
            static int heights[Type::Count]{};
            role = std::clamp(role, 0, static_cast<int>(Type::Count) - 1);
            if (!heights[role])
            {
                using Measure = void(__thiscall**)(void*, unsigned int, const wchar_t*, int*, int*);
                int width = 0, height = 0;
                (*Measure(Method(0x120)))(Surface, Font(role), L"Ag", &width, &height);
                heights[role] = (std::max)(height, 8);
            }
            return heights[role];
        }
        int Text_Top(int role, int centre_y) const
        {
            role = std::clamp(role, 0, static_cast<int>(Type::Count) - 1);
            return centre_y - (Height(role) * Type::Specs[role].Centre + 50) / 100;
        }
        int Width(const wchar_t* text, int role = 0) const
        {
            struct Entry
            {
                void* Surface = nullptr;
                unsigned int Font = 0;
                unsigned int Hash = 0;
                wchar_t Text[160]{};
                int Width = 0;
            };
            static Entry cache[256];
            const unsigned int font = Font(role);
            const unsigned int length = (unsigned int)wcslen(text);
            unsigned int hash = 2166136261u;
            for (unsigned int i = 0; i < length; ++i) hash = (hash ^ text[i]) * 16777619u;
            auto& entry = cache[(hash ^ (font * 16777619u)) & 255];
            if (length < 160)
            {
                if (entry.Surface == Surface && entry.Font == font && entry.Hash == hash && wcscmp(entry.Text, text) == 0)
                    return entry.Width;
            }
            using Measure = void(__thiscall**)(void*, unsigned int, const wchar_t*, int*, int*);
            int width = 0, height = 0;
            (*Measure(Method(0x120)))(Surface, font, text, &width, &height);
            if (length < 160)
            {
                entry.Surface = Surface;
                entry.Font = font;
                entry.Hash = hash;
                wcscpy(entry.Text, text);
                entry.Width = width;
            }
            return width;
        }
        void Label(const wchar_t* text, int x, int y, Color c = Text, int role = 0, int max_width = 0) const
        {
            wchar_t shortened[256];
            if (max_width > 0 && Width(text, role) > max_width)
            {
                wcsncpy(shortened, text, 251); shortened[251] = 0;
                int low = 0, high = (int)wcslen(shortened);
                while (low < high)
                {
                    const int middle = (low + high + 1) / 2;
                    wcsncpy(shortened, text, middle); shortened[middle] = 0; wcscat(shortened, L"...");
                    if (Width(shortened, role) <= max_width) low = middle;
                    else high = middle - 1;
                }
                wcsncpy(shortened, text, low); shortened[low] = 0; wcscat(shortened, L"...");
                text = shortened;
            }
            using SetFont = void(__thiscall**)(void*, unsigned int);
            using SetColor = void(__thiscall**)(void*, int, int, int, int);
            using SetPos = void(__thiscall**)(void*, int, int);
            using Print = void(__thiscall**)(void*, const wchar_t*, int, int);
            (*SetFont(Method(0x44)))(Surface, Font(role));
            (*SetColor(Method(0x4C)))(Surface, c.R, c.G, c.B, c.A);
            (*SetPos(Method(0x50)))(Surface, x, y);
            (*Print(Method(0x58)))(Surface, text, (int)wcslen(text), 0);
        }
        // Text vertically centred on centre_y; align 0 left at x, 1 centred on x, 2 right edge at x
        void Text_At(const wchar_t* text, int x, int centre_y, Color c, int role, int align = 0, int max_width = 0) const
        {
            int width = Width(text, role);
            if (max_width > 0 && width > max_width) width = max_width;
            Label(text, align == 1 ? x - width / 2 : align == 2 ? x - width : x, Text_Top(role, centre_y), c, role, max_width);
        }
    };
}
