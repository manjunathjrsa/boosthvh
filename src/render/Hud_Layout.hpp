#pragma once
#include <algorithm>
#include <string>
#include <vector>

struct Hud_Telemetry_Layout
{
    int X = 0, Y = 12, Width = 0, Height = 0;
    std::vector<std::wstring> Rows;
};

template <typename Measure>
Hud_Telemetry_Layout Hud_Layout_Top(const wchar_t (*lines)[160], int count, int screen_width, Measure measure, int minimum_width = 480)
{
    Hud_Telemetry_Layout layout;
    if (screen_width <= 48) return layout;
    int widest = 0;
    for (int row = 0; row < count; ++row) widest = (std::max)(widest, measure(lines[row]));
    layout.Width = (std::min)(screen_width - 24, (std::max)(minimum_width, widest + 32));
    layout.X = (screen_width - layout.Width) / 2;
    const int text_width = layout.Width - 24;
    for (int row = 0; row < count; ++row)
    {
        std::wstring text = lines[row];
        while (!text.empty() && measure(text.c_str()) > text_width)
        {
            size_t low = 0, high = text.size();
            while (low < high)
            {
                const size_t middle = (low + high + 1) / 2;
                if (measure(text.substr(0, middle).c_str()) <= text_width) low = middle;
                else high = middle - 1;
            }
            size_t split = text.find_last_of(L' ', low);
            if (split == std::wstring::npos || split == 0) split = (std::max)(size_t(1), low);
            layout.Rows.push_back(text.substr(0, split));
            text.erase(0, split);
            const size_t next = text.find_first_not_of(L' ');
            text.erase(0, next == std::wstring::npos ? text.size() : next);
        }
        layout.Rows.push_back(text);
    }
    layout.Height = 14 + static_cast<int>(layout.Rows.size()) * 17;
    return layout;
}

template <typename Measure>
Hud_Telemetry_Layout Hud_Layout_Card(const wchar_t (*lines)[160], int count, int screen_width, int y, Measure measure)
{
    auto result = Hud_Layout_Top(lines, count, (std::min)(screen_width, 304), measure, 240);
    result.X = (std::max)(12, screen_width - result.Width - 12);
    result.Y = y;
    return result;
}
