#pragma once
#include <algorithm>

// Menu geometry. Pure arithmetic: no game state and no drawing calls. Menu.hpp (input) and Menu_Render.hpp (drawing)
// both read it, so what is drawn is what can be clicked, and tests/menu_preview.cpp checks it offline.
//
// A page is a list of items; an item of kind Kind_Header starts a card. Cards are placed side by side in columns
// (each goes under the shortest column), so the long pages fit on screen without scrolling at the normal window size.
// Scrolling is only the fallback for small screens.
namespace Menu_Layout
{
    constexpr int Kind_Header = 7;

    constexpr int Gap = 12;                 // between cards and around the content
    constexpr int Card_Padding = 16;        // inside a card, left and right
    constexpr int Header_Height = 42;       // a card's title
    constexpr int Row_Height = 34;          // switch, list, key, action, tint, name
    constexpr int Slider_Height = 50;       // label + value above, track below
    constexpr int Card_Bottom = 6;
    constexpr int Minimum_Column = 360;
    constexpr int Control_Height = 26;      // select, key, value box, button
    constexpr int Value_Step = 28;          // the minus and plus halves of a value box
    constexpr int Slider_Grab_Y = 30;       // a click this far below a number row's top starts dragging its track
    constexpr int Maximum_Cells = 96;
    constexpr int Maximum_Cards = 16;
    constexpr int Maximum_Columns = 3;

    struct Rect
    {
        int X0 = 0, Y0 = 0, X1 = 0, Y1 = 0;
        bool Contains(int x, int y) const { return x >= X0 && x < X1 && y >= Y0 && y < Y1; }
        int Width() const { return X1 - X0; }
        int Height() const { return Y1 - Y0; }
    };

    inline int Cell_Height(int kind)
    {
        if (kind == Kind_Header) return Header_Height;
        return kind == 1 ? Slider_Height : Row_Height;
    }

    // Positions are relative to the page's content area (before scrolling).
    struct Cell
    {
        int Item = 0;           // index into the page's item list
        int Kind = 0;
        int Card = 0;
        Rect Area;
    };

    struct Card
    {
        Rect Area;
        int First_Cell = 0, Cell_Count = 0;
    };

    struct Page
    {
        Cell Cells[Maximum_Cells];
        int Cell_Count = 0;
        Card Cards[Maximum_Cards];
        int Card_Count = 0;
        int Height = 0;
        int Column_Width = 0;

        const Cell* Find(int item) const
        {
            for (int i = 0; i < Cell_Count; ++i)
                if (Cells[i].Item == item) return &Cells[i];
            return nullptr;
        }
    };

    inline void Build_Page(Page& page, const unsigned char* kinds, int count, int content_width, int columns)
    {
        page = Page();
        columns = std::clamp(columns, 1, Maximum_Columns);
        count = std::clamp(count, 0, Maximum_Cells);
        const int column_width = (std::max)(120, (content_width - Gap * (columns - 1)) / columns);
        page.Column_Width = column_width;

        // Cards in page order, with their own heights
        int card_height[Maximum_Cards] = {};
        for (int i = 0; i < count; ++i)
        {
            const bool header = kinds[i] == Kind_Header;
            if (page.Card_Count == 0 || (header && page.Card_Count < Maximum_Cards))
            {
                Card& card = page.Cards[page.Card_Count++];
                card.First_Cell = page.Cell_Count;
                card_height[page.Card_Count - 1] = header ? 4 : 10; // a card without a title starts with a margin only
            }
            Card& card = page.Cards[page.Card_Count - 1];
            Cell& cell = page.Cells[page.Cell_Count++];
            cell.Item = i;
            cell.Kind = kinds[i];
            cell.Card = page.Card_Count - 1;
            cell.Area = {0, card_height[page.Card_Count - 1], column_width, card_height[page.Card_Count - 1] + Cell_Height(kinds[i])};
            card_height[page.Card_Count - 1] += Cell_Height(kinds[i]);
            ++card.Cell_Count;
        }
        for (int c = 0; c < page.Card_Count; ++c) card_height[c] += Card_Bottom;

        // Each card goes under the shortest column (the leftmost on a tie)
        int column_bottom[Maximum_Columns] = {};
        for (int c = 0; c < page.Card_Count; ++c)
        {
            int column = 0;
            for (int k = 1; k < columns; ++k)
                if (column_bottom[k] < column_bottom[column]) column = k;
            Card& card = page.Cards[c];
            const int x = column * (column_width + Gap), y = column_bottom[column];
            card.Area = {x, y, x + column_width, y + card_height[c]};
            for (int i = 0; i < card.Cell_Count; ++i)
            {
                Rect& area = page.Cells[card.First_Cell + i].Area;
                area = {x, y + area.Y0, x + column_width, y + area.Y1};
            }
            column_bottom[column] += card_height[c] + Gap;
        }
        for (int k = 0; k < columns; ++k) page.Height = (std::max)(page.Height, column_bottom[k] - Gap);
        page.Height = (std::max)(page.Height, 0);
    }

    // The window, for a screen of the given size
    struct Window
    {
        int X = 0, Y = 0, Width = 0, Height = 0;
        int Screen_Width = 0, Screen_Height = 0;
        int Side = 0, Header = 0, Footer = 0;
        int Nav_Top = 0, Nav_Height = 0;
        int Columns = 1;
        Rect Content;       // the scrolling area, absolute
        Rect Close, Save, Chip;
        bool Show_Chip = false;
    };

    inline Window Make_Window(int screen_width, int screen_height)
    {
        Window w;
        w.Screen_Width = screen_width; w.Screen_Height = screen_height;
        w.Width = std::clamp(screen_width - 24, 420, 1480);
        w.Height = std::clamp(screen_height - 20, 280, 960);
        w.X = (screen_width - w.Width) / 2;
        w.Y = (screen_height - w.Height) / 2;
        const bool compact = w.Height < 460;
        w.Side = w.Width < 760 ? 88 : 112;
        w.Header = compact ? 52 : 68;
        w.Footer = compact ? 32 : 40;
        w.Content = {w.X + w.Side + Gap, w.Y + w.Header + Gap, w.X + w.Width - Gap, w.Y + w.Height - w.Footer - 6};
        const int width = w.Content.Width();
        w.Columns = std::clamp((width + Gap) / (Minimum_Column + Gap), 1, Maximum_Columns);
        w.Nav_Top = w.Y + w.Header + 12;
        w.Nav_Height = std::clamp((w.Height - w.Header - w.Footer - 24) / 8, compact ? 32 : 44, 72);
        const int size = compact ? 28 : 32, top = w.Y + (w.Header - size) / 2, edge = w.X + w.Width - 20;
        w.Close = {edge - size, top, edge, top + size};
        w.Save = {w.Close.X0 - 8 - 92, top, w.Close.X0 - 8, top + size};
        w.Show_Chip = w.Width >= 760;
        w.Chip = {w.Save.X0 - 10 - 148, top, w.Save.X0 - 10, top + size};
        return w;
    }

    inline Rect Nav_Rect(const Window& w, int index)
    {
        return {w.X + 12, w.Nav_Top + index * w.Nav_Height, w.X + w.Side - 12, w.Nav_Top + (index + 1) * w.Nav_Height - 4};
    }

    // Parts of a row. Rows are drawn inside their card's padding.
    inline Rect Row_Inner(const Rect& row)
    {
        return {row.X0 + Card_Padding, row.Y0, row.X1 - Card_Padding, row.Y1};
    }

    // A number's track runs along the second line of its row; the value sits at the right of the first line
    inline Rect Slider_Track(const Rect& row)
    {
        const Rect inner = Row_Inner(row);
        return {inner.X0, row.Y0 + 37, inner.X1, row.Y0 + 43};
    }
    // The value box with its minus and plus halves
    inline Rect Slider_Value(const Rect& row)
    {
        const Rect inner = Row_Inner(row);
        return {inner.X1 - 100, row.Y0 + 3, inner.X1, row.Y0 + 3 + Control_Height};
    }
    // Value box of a list, key or name row (right-aligned, the label gets the rest). A list's box (width 0) takes 42%
    // of the row, 150-196 px: Montserrat labels keep their room in narrow columns, values get more in wide ones.
    inline Rect Chip_Rect(const Rect& row, int width = 0)
    {
        const Rect inner = Row_Inner(row);
        if (width <= 0) width = std::clamp(inner.Width() * 42 / 100, 150, 196);
        return {inner.X1 - width, row.Y0 + 4, inner.X1, row.Y0 + 4 + Control_Height};
    }
    inline Rect Toggle_Rect(const Rect& row)
    {
        const Rect inner = Row_Inner(row);
        return {inner.X1 - 40, row.Y0 + 6, inner.X1, row.Y0 + 28};
    }

    inline Rect Run_Rect(const Rect& row)
    {
        const Rect inner = Row_Inner(row);
        return {inner.X1 - 72, row.Y0 + 4, inner.X1, row.Y0 + 4 + Control_Height};
    }

    // Space left for a row's label: its control sits at the right (the kind widths mirror what Menu_Render draws)
    inline int Label_Space(int kind, const Rect& row)
    {
        const Rect inner = Row_Inner(row);
        int edge = inner.X1;
        switch (kind)
        {
        case 0: edge = Toggle_Rect(row).X0; break;
        case 1: edge = Slider_Value(row).X0; break;
        case 2: edge = Run_Rect(row).X0; break;
        case 3: edge = Chip_Rect(row, 136).X0; break;
        case 6: edge = Chip_Rect(row, 200).X0; break;
        default: edge = Chip_Rect(row).X0; break;
        }
        return edge - inner.X0 - 10;
    }

    // The open list of a named-value row: below the row (above it when there is no room), up to 10 entries
    struct Dropdown
    {
        Rect Area;
        int Count = 0;
        static constexpr int Entry_Height = 32;
    };
    inline Dropdown Make_Dropdown(const Rect& row, int values, const Window& w, int width = 208)
    {
        Dropdown d;
        const int room = w.Height - 60;
        d.Count = std::clamp((std::min)(values, 10), 1, (std::max)(1, room / Dropdown::Entry_Height));
        const int height = d.Count * Dropdown::Entry_Height + 8;
        const Rect inner = Row_Inner(row);
        int x = inner.X1 - width;
        x = std::clamp(x, w.X + 8, w.X + w.Width - width - 8);
        int y = row.Y1 - 2;
        if (y + height > w.Y + w.Height - 8) y = row.Y0 + 2 - height;
        y = std::clamp(y, w.Y + 8, (std::max)(w.Y + 8, w.Y + w.Height - 8 - height));
        d.Area = {x, y, x + width, y + height};
        return d;
    }
}
