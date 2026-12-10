"""Generates src/render/Menu_Icons.hpp: the menu's icon set as 4-bit alpha bitmaps.

The icons follow lucide (the set shadcn/ui uses): a 24 unit grid, 2 unit stroke, round caps and joins. The small
interface glyphs (close, plus, chevron...) use a 16 unit grid with a 1.5 unit stroke. Everything is rasterised here
with 6x6 supersampling, so the game only draws rectangles: no textures and no font glyphs are needed in the DLL.

Usage: python tools/generate_menu_icons.py            (rewrites src/render/Menu_Icons.hpp)
"""
import math
import os
import numpy as np

SUPER = 6


def bez(p0, p1, p2, p3, n=24):
    return [tuple((1 - t) ** 3 * np.array(p0) + 3 * (1 - t) ** 2 * t * np.array(p1) + 3 * (1 - t) * t * t * np.array(p2) + t ** 3 * np.array(p3))
            for t in np.linspace(0, 1, n)]


def arc(cx, cy, r, a0, a1, n=32):
    return [(cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a))) for a in np.linspace(a0, a1, n)]


def circle(cx, cy, r):
    return arc(cx, cy, r, 0, 360, 96)


class Shape:
    def __init__(self):
        self.lines = []   # polylines
        self.dots = []    # (x, y, r) filled discs

    def line(self, *points, closed=False):
        pts = list(points)
        if closed:
            pts.append(pts[0])
        self.lines.append(pts)
        return self

    def path(self, pts, closed=False):
        pts = list(pts)
        if closed:
            pts.append(pts[0])
        self.lines.append(pts)
        return self

    def dot(self, x, y, r):
        self.dots.append((x, y, r))
        return self


def rasterise(shape, size, stroke):
    n = size * SUPER
    ys, xs = np.mgrid[0:n, 0:n]
    px = (xs + 0.5) / SUPER
    py = (ys + 0.5) / SUPER
    hit = np.zeros((n, n), bool)
    half = stroke / 2.0
    for pts in shape.lines:
        for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]):
            dx, dy = x1 - x0, y1 - y0
            length2 = dx * dx + dy * dy
            if length2 == 0:
                t = np.zeros_like(px)
            else:
                t = np.clip(((px - x0) * dx + (py - y0) * dy) / length2, 0, 1)
            cx = x0 + t * dx
            cy = y0 + t * dy
            hit |= (px - cx) ** 2 + (py - cy) ** 2 <= half * half
    for x, y, r in shape.dots:
        hit |= (px - x) ** 2 + (py - y) ** 2 <= r * r
    cov = hit.reshape(size, SUPER, size, SUPER).mean(axis=(1, 3))
    return np.rint(cov * 15).astype(int)


# ---- 24 unit icons (lucide style, stroke 2) ------------------------------------------------------------------------
def aimbot():       # crosshair
    return Shape().path(circle(12, 12, 10)).line((22, 12), (18, 12)).line((6, 12), (2, 12)).line((12, 6), (12, 2)).line((12, 22), (12, 18))


def resolver():     # scan
    s = Shape()
    s.path(arc(5, 5, 2, 180, 270)[:0] + [(3, 7), (3, 5)] + arc(5, 5, 2, 180, 270) + [(5, 3), (7, 3)])
    s.path([(17, 3), (19, 3)] + arc(19, 5, 2, 270, 360) + [(21, 5), (21, 7)])
    s.path([(21, 17), (21, 19)] + arc(19, 19, 2, 0, 90) + [(19, 21), (17, 21)])
    s.path([(7, 21), (5, 21)] + arc(5, 19, 2, 90, 180) + [(3, 19), (3, 17)])
    s.path(circle(12, 12, 3.2))
    return s


def anti_aim():     # shield
    pts = [(12, 2.8)] + bez((12, 2.8), (14.5, 4.8), (17, 5.6), (19.5, 5.6)) + [(19.5, 12.8)] \
        + bez((19.5, 12.8), (19.5, 17.5), (16, 20), (12, 21.6)) + bez((12, 21.6), (8, 20), (4.5, 17.5), (4.5, 12.8)) \
        + [(4.5, 5.6)] + bez((4.5, 5.6), (7, 5.6), (9.5, 4.8), (12, 2.8))
    return Shape().path(pts)


def network():      # wifi
    s = Shape()
    for r in (15, 10, 5):
        half = math.degrees(math.asin(min(1.0, (10 if r == 15 else 7 if r == 10 else 3.5) / r)))
        s.path(arc(12, 20, r, -90 - half, -90 + half))
    s.dot(12, 20, 1.4)
    return s


def exploits():     # zap
    return Shape().line((13, 2), (3, 14), (12, 14), (11, 22), (21, 10), (12, 10), closed=True)


def visuals():      # eye
    pts = bez((2, 12), (6, 5.5), (18, 5.5), (22, 12)) + bez((22, 12), (18, 18.5), (6, 18.5), (2, 12))
    return Shape().path(pts).path(circle(12, 12, 3))


def profiles():     # user
    s = Shape()
    s.path([(19, 21), (19, 19)] + arc(15, 19, 4, 0, -90) + [(9, 15)] + arc(9, 19, 4, -90, -180) + [(5, 21)])
    s.path(circle(12, 7, 4))
    return s


def settings():     # sliders-horizontal
    return (Shape().line((21, 4), (14, 4)).line((10, 4), (3, 4)).line((21, 12), (12, 12)).line((8, 12), (3, 12))
            .line((21, 20), (16, 20)).line((12, 20), (3, 20)).line((14, 2), (14, 6)).line((8, 10), (8, 14)).line((16, 18), (16, 22)))


def logo():
    return Shape().path(arc(12, 12, 8.2, 38, 322)).dot(12, 12, 2.4)


# ---- 16 unit glyphs (stroke 1.5) -----------------------------------------------------------------------------------
def g_close():   return Shape().line((4, 4), (12, 12)).line((12, 4), (4, 12))
def g_plus():    return Shape().line((3.5, 8), (12.5, 8)).line((8, 3.5), (8, 12.5))
def g_minus():   return Shape().line((3.5, 8), (12.5, 8))
def g_chevron(): return Shape().line((4, 6), (8, 10), (12, 6))
def g_check():   return Shape().line((3, 8.5), (6.5, 12), (13, 4.5))


def g_save():
    return (Shape().line((3, 3), (10.5, 3), (13, 5.5), (13, 13), (3, 13), closed=True)
            .line((5.5, 13), (5.5, 9.5), (10.5, 9.5), (10.5, 13)).line((5.5, 3), (5.5, 6), (9, 6)))


def g_info():    return Shape().path(circle(8, 8, 6.3)).line((8, 11.5), (8, 8)).dot(8, 5.3, 0.85)


def g_user():
    return Shape().path(circle(8, 5, 2.6)).path(bez((3, 14), (3, 9.6), (13, 9.6), (13, 14)))


LARGE = [("Aimbot", aimbot), ("Resolver", resolver), ("Anti_Aim", anti_aim), ("Network", network), ("Exploits", exploits),
         ("Visuals", visuals), ("Profiles", profiles), ("Settings", settings), ("Logo", logo)]
SMALL = [("Close", g_close), ("Plus", g_plus), ("Minus", g_minus), ("Chevron", g_chevron), ("Check", g_check),
         ("Save", g_save), ("Info", g_info), ("User", g_user)]


def rows(shape, size, stroke):
    cov = rasterise(shape, size, stroke)
    return ["".join("0123456789abcdef"[v] for v in row) for row in cov]


def main():
    out = ["#pragma once", "",
           "// Generated by tools/generate_menu_icons.py: do not edit by hand.",
           "// Icon set of the menu: lucide-style outlines (shadcn/ui's icon family) as 4-bit alpha bitmaps, one hex digit",
           "// per pixel. The big icons sit on a 24 px grid with a 2 px stroke, the interface glyphs on a 16 px grid with",
           "// a 1.5 px stroke. Canvas::Glyph (Menu_Theme.hpp) draws them as rectangles.",
           "namespace Menu_Icons", "{", "    enum Id", "    {"]
    names = [n for n, _ in LARGE] + [n for n, _ in SMALL]
    for i, n in enumerate(names):
        out.append(f"        {n}{' = 0' if i == 0 else ''},")
    out += ["        Count", "    };", "    // Page icons: Aimbot..Settings follow the menu's page order", "    struct Bitmap { int Size; const char* Row[24]; };",
            "    inline constexpr Bitmap Bitmaps[Count] =", "    {"]
    for group, size, stroke in ((LARGE, 24, 2.0), (SMALL, 16, 1.5)):
        for name, fn in group:
            r = rows(fn(), size, stroke)
            out.append(f"        {{{size}, {{ // {name}")
            for line in r:
                out.append(f'            "{line}",')
            out.append("        }},")
    out += ["    };", "}", ""]
    path = os.path.join(os.path.dirname(__file__), "..", "src", "render", "Menu_Icons.hpp")
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(out))
    print("wrote", os.path.normpath(path))


def preview():
    # ASCII preview to eyeball the shapes
    shades = " .:-=+*#%@"
    for group, size, stroke in ((LARGE, 24, 2.0), (SMALL, 16, 1.5)):
        for name, fn in group:
            print(name)
            for row in rasterise(fn(), size, stroke):
                print("".join(shades[min(9, v * 10 // 16)] * 2 for v in row))


if __name__ == "__main__":
    import sys
    if "--preview" in sys.argv:
        preview()
    else:
        main()
