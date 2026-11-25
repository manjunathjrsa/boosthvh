#pragma once

namespace Midnight
{
    struct Color { int R, G, B, A = 255; };
    constexpr Color Text{234, 237, 245}, Muted{147, 154, 173}, Dim{102, 111, 133};
    constexpr Color Accent{151, 163, 255}, Surface{12, 15, 23, 238};
    constexpr Color Card{24, 28, 41, 220}, Border{49, 56, 77, 210};

    struct Canvas
    {
        void* Surface;
        Canvas() : Surface(*(void**)608279384) {}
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
        void Rect(int x, int y, int right, int bottom, Color c) const
        {
            if (right <= x || bottom <= y) return;
            Set_Fill_Color(c);
            Draw_Fill(x, y, right, bottom);
        }
        void Round(int x, int y, int right, int bottom, int radius, Color c) const
        {
            if (right <= x || bottom <= y) return;
            radius = std::clamp(radius, 0, min((right - x) / 2, (bottom - y) / 2));
            Set_Fill_Color(c);

            // Group consecutive scanlines with the same inset and mirror each strip.
            int first_row = 0;
            int inset = radius;
            const int diameter_squared = 4 * radius * radius;
            for (int row = 0; row < radius; ++row)
            {
                const int dy = 2 * (radius - row) - 1;
                int next_inset = inset;
                int dx = 2 * (radius - next_inset + 1);
                while (dx * dx + dy * dy <= diameter_squared)
                {
                    --next_inset;
                    dx += 2;
                }
                if (next_inset == inset) continue;
                if (row > first_row)
                {
                    Draw_Fill(x + inset, y + first_row, right - inset, y + row);
                    Draw_Fill(x + inset, bottom - row, right - inset, bottom - first_row);
                }
                first_row = row;
                inset = next_inset;
            }
            if (first_row < radius)
            {
                Draw_Fill(x + inset, y + first_row, right - inset, y + radius);
                Draw_Fill(x + inset, bottom - radius, right - inset, bottom - first_row);
            }
            if (bottom - y > 2 * radius)
            {
                Draw_Fill(x, y + radius, right, bottom - radius);
            }
        }
        void Glass(int x, int y, int right, int bottom, int radius = 12) const
        {
            Round(x - 7, y + 3, right + 7, bottom + 10, radius + 7, {0, 0, 0, 22});
            Round(x - 3, y + 2, right + 3, bottom + 5, radius + 3, {0, 0, 0, 48});
            Round(x, y, right, bottom, radius, Border);
            Round(x + 1, y + 1, right - 1, bottom - 1, radius - 1, Midnight::Surface);
            Rect(x + radius, y + 1, right - radius, y + 2, {147, 163, 219, 45});
        }
        unsigned int Font(int role = 0) const
        {
            static unsigned int fonts[4]{};
            role = std::clamp(role, 0, 3);
            if (!fonts[role])
            {
                using Create = unsigned int(__thiscall**)(void*);
                using Setup = __int8(__thiscall**)(void*, unsigned int, const char*, int, int, int, int, int);
                const int sizes[4] = {14, 12, 24, 16};
                const int weights[4] = {400, 400, 600, 600};
                fonts[role] = (*Create(Method(0x100)))(Surface);
                if (!(*Setup(Method(0x104)))(Surface, fonts[role], "Segoe UI", sizes[role], weights[role], 0, 0, 0x10))
                    fonts[role] = Surface_Font();
            }
            return fonts[role];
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
    };
}
