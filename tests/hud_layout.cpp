#include "../src/render/Hud_Layout.hpp"
#include <cstdio>
#include <cstdlib>
#include <cwctype>

void Check(bool ok, const char* message)
{
    if (!ok) { std::printf("FAIL %s\n", message); std::exit(1); }
}

std::wstring Content(const std::wstring& text)
{
    std::wstring result;
    for (wchar_t character : text) if (!std::iswspace(character)) result += character;
    return result;
}

int main()
{
    const wchar_t lines[][160] = {
        L"Resolver & Telemetry | V7.6.22",
        L"Timing: jitter 12 ms | event delay 336 ms | samples 123456789",
        L"Last shot: UNKNOWN (manual shot fired before the result arrived; command serialized 1)",
        L"ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ"
    };
    auto measure = [](const wchar_t* text) { return static_cast<int>(std::wcslen(text)) * 8; };
    for (int width : {640, 800, 1280, 1920, 3840})
    {
        auto layout = Hud_Layout_Top(lines, 4, width, measure);
        Check(layout.Y == 12 && layout.X >= 12 && layout.X + layout.Width <= width - 12, "top panel stays inside screen");
        Check(layout.X == (width - layout.Width) / 2, "panel centered at top");
        std::wstring original, wrapped;
        for (const auto& line : lines) original += line;
        for (const auto& row : layout.Rows)
        {
            Check(measure(row.c_str()) <= layout.Width - 24, "every wrapped row fits");
            wrapped += row;
        }
        Check(Content(original) == Content(wrapped), "all telemetry content survives wrapping");
        Check(layout.Y + layout.Height < 480, "sample fits minimum game resolution");
    }
    Check(Hud_Layout_Top(lines, 4, 0, measure).Rows.empty(), "unavailable screen dimensions skipped");
    for (int width : {320, 640, 800, 1280, 1920, 3840}) {
        int y = 42;
        for (int card = 0; card < 3; ++card) {
            const wchar_t rows[][160] = {L"COMBAT / HEAD ONLY", L"UNKNOWN (manual shot fired before the result arrived)"};
            auto layout = Hud_Layout_Card(rows, 2, width, y, measure);
            Check(layout.X >= 12 && layout.X + layout.Width == width - 12, "card aligned to right edge");
            Check(layout.Y >= 42, "card below watermark");
            for (const auto& row : layout.Rows) Check(measure(row.c_str()) <= layout.Width - 24, "card text fits");
            y = layout.Y + layout.Height + 6;
        }
        Check(y <= 480, "three cards fit at minimum screen height");
    }
    std::puts("PASS HUD top placement, long-word wrapping, complete content and five screen widths");
}
