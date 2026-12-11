// Map survey for the circle strafe (r12.9.32). Decodes each .bsp with the DLL's own Map_Field and reports, per map:
// the decoded collision, the playable floor (flood-filled from the spawns), the ledges a bhop can take (step, jump,
// crouch-jump), the headroom over the floor, and where a held circle strafe fits at each speed.
//
//   clang-cl --target=i686-pc-windows-msvc -fuse-ld=lld /std:c++latest /O2 /fp:fast /EHsc tools\map_survey.cpp /Febuild\map_survey.exe
//   build\map_survey.exe "C:\Program Files (x86)\Counter-Strike Source\cstrike\maps\de_dust2.bsp" [...]
#include "../src/movement/Circle_Field.hpp"
#include <chrono>
#include <cstdio>
#include <deque>

static bool Load(const char* path, Map_Field_Geometry& geometry)
{
    FILE* file = std::fopen(path, "rb");
    if (file == nullptr) return false;
    auto read = [&](uint32_t offset, uint32_t size, void* out)
    {
        return _fseeki64(file, offset, SEEK_SET) == 0 && std::fread(out, 1, size, file) == size;
    };
    const bool good = Map_Field_Parse(read, geometry);
    std::fclose(file);
    return good;
}

int main(int count, char** arguments)
{
    std::printf("map | brushes tris | grid cell spans MB build_ms | spawns_on_floor | floor_m2 step/jump/crouch_only_m2 | low_headroom%% "
        "| circle_fit%% at 300/600/900/1200 u/s (strength<=2, 1.5 s) | bleed_fit%% 1200 | climbs%%\n");
    for (int argument = 1; argument < count; ++argument)
    {
        const char* path = arguments[argument];
        const char* name = path;
        for (const char* at = path; *at; ++at) if (*at == '/' || *at == '\\') name = at + 1;
        Map_Field_Geometry geometry;
        const auto start = std::chrono::steady_clock::now();
        if (!Load(path, geometry)) { std::printf("%s | unreadable (compressed or not VBSP 19-21)\n", name); continue; }
        Map_Field field;
        if (!Map_Field_Build(geometry, field)) { std::printf("%s | no grid\n", name); continue; }
        const double build_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        const double megabytes = (field.First.size() * 4.0 + field.Spans.size() * sizeof(Map_Field_Span)) / 1048576.0;

        // Floor nodes: (column, span) with a walkable top and room above it for the hull
        const size_t columns = static_cast<size_t>(field.Columns) * field.Rows;
        auto walkable = [&](uint32_t span, size_t column)
        {
            return field.Spans[span].Top_Normal_Z >= .7f && (span + 1 >= field.First[column + 1]
                || field.Spans[span + 1].Bottom - field.Spans[span].Top > 1.f);
        };
        // Spawns sit on a floor: the decoder's check (a spawn's origin is on or a little above its floor)
        int on_floor = 0;
        std::vector<uint32_t> seeds;
        for (size_t spawn = 0; spawn + 2 < geometry.Spawns.size(); spawn += 3)
        {
            const float* point = &geometry.Spawns[spawn];
            float top, normal, headroom;
            if (field.Hit(point[0], point[1], point[2] + 1.f) == nullptr
                && field.Floor(point[0], point[1], point[2] + 1.f, top, normal, headroom) && point[2] - top < 128.f)
            {
                ++on_floor;
                uint32_t first, last;
                field.Column(point[0], point[1], first, last);
                for (uint32_t span = first; span < last; ++span) if (field.Spans[span].Top == top) seeds.push_back(span);
            }
        }
        // Column of each span, for the flood fill
        std::vector<uint32_t> owner(field.Spans.size());
        for (size_t column = 0; column < columns; ++column)
            for (uint32_t span = field.First[column]; span < field.First[column + 1]; ++span) owner[span] = static_cast<uint32_t>(column);
        // Pass 0 walks (steps up to 18) and drops, pass 1 adds jumps (up to 57), pass 2 crouch-jumps (up to 57 + 18)
        const float rises[3] = {18.f, 57.f, 75.f};
        std::vector<unsigned char> reach(field.Spans.size(), 0); // 1 + the first pass that reached it
        for (int pass = 0; pass < 3; ++pass)
        {
            std::deque<uint32_t> queue;
            for (uint32_t span = 0; span < reach.size(); ++span) if (reach[span]) queue.push_back(span);
            for (uint32_t seed : seeds) if (!reach[seed]) { reach[seed] = static_cast<unsigned char>(pass + 1); queue.push_back(seed); }
            while (!queue.empty())
            {
                const uint32_t span = queue.front(); queue.pop_front();
                const size_t column = owner[span];
                const int x = static_cast<int>(column % field.Columns), y = static_cast<int>(column / field.Columns);
                const float top = field.Spans[span].Top;
                const float headroom = span + 1 < field.First[column + 1] ? field.Spans[span + 1].Bottom - top : 1e9f;
                const int offsets[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (const auto& offset : offsets)
                {
                    const int nx = x + offset[0], ny = y + offset[1];
                    if (nx < 0 || ny < 0 || nx >= field.Columns || ny >= field.Rows) continue;
                    const size_t next = static_cast<size_t>(ny) * field.Columns + nx;
                    for (uint32_t other = field.First[next]; other < field.First[next + 1]; ++other)
                    {
                        if (reach[other] || !walkable(other, next)) continue;
                        const float rise = field.Spans[other].Top - top;
                        if (rise > rises[pass] || rise > headroom - 1.f) continue;
                        // Dropping: the step out over the edge must be free at my height
                        const float cx = field.Origin[0] + (nx + .5f) * field.Cell, cy = field.Origin[1] + (ny + .5f) * field.Cell;
                        if (rise < -1.f && field.Hit(cx, cy, top + 1.f) != nullptr) continue;
                        reach[other] = static_cast<unsigned char>(pass + 1);
                        queue.push_back(other);
                    }
                }
            }
        }
        double area[3]{}; size_t low_headroom = 0, floor_nodes = 0;
        std::vector<uint32_t> floors;
        for (uint32_t span = 0; span < reach.size(); ++span)
        {
            if (!reach[span]) continue;
            area[reach[span] - 1] += field.Cell * field.Cell;
            ++floor_nodes; floors.push_back(span);
            const size_t column = owner[span];
            if (span + 1 < field.First[column + 1] && field.Spans[span + 1].Bottom - field.Spans[span].Top < 57.f) ++low_headroom;
        }
        // Circle fit: from sampled floor points, 8 headings and both sides, does a constant curve of strength <= 2 (or
        // <= 4, bleeding) stay clear for 1.5 s at 66 tick and airaccelerate 1000?
        const float speeds[4] = {300.f, 600.f, 900.f, 1200.f};
        int fit[4]{}, bleed_fit = 0, samples = 0, climbs = 0;
        const size_t stride = (std::max<size_t>)(1, floors.size() / 600);
        for (size_t index = 0; index < floors.size(); index += stride)
        {
            const uint32_t span = floors[index];
            const size_t column = owner[span];
            Adaptive_Circle_Input in;
            in.Origin[0] = field.Origin[0] + (column % field.Columns + .5f) * field.Cell;
            in.Origin[1] = field.Origin[1] + (column / field.Columns + .5f) * field.Cell;
            in.Origin[2] = field.Spans[span].Top + .03125f;
            in.Grounded = true; in.Air_Accelerate = 1000.f; in.Interval = .015f; in.Wish_Speed = 250.f;
            ++samples;
            for (int speed = 0; speed < 4; ++speed)
            {
                bool any = false, any_bleed = false;
                for (int heading = 0; heading < 8 && !any; ++heading)
                {
                    in.Velocity[0] = speeds[speed] * std::cos(heading * .785398f);
                    in.Velocity[1] = speeds[speed] * std::sin(heading * .785398f);
                    for (int side : {1, -1})
                        for (float strength : {1.f, 1.5f, 2.f, 3.f, 4.f})
                        {
                            const auto result = Circle_Field_Curve(field, in, 100, side, strength, 18.f);
                            if (!result.Complete) continue;
                            if (strength <= 2.f) any = true; else any_bleed = true;
                            if (speed == 1 && result.Climb > 18.f) ++climbs;
                        }
                }
                fit[speed] += any;
                if (speed == 3) bleed_fit += any || any_bleed;
            }
        }
        auto percent = [&](int value) { return samples ? 100.0 * value / samples : 0.0; };
        std::printf("%s | %zu %zu | %dx%d %.0f %zu %.1f %.0f | %d/%zu | %.0f %.0f/%.0f/%.0f | %.1f | %.0f/%.0f/%.0f/%.0f | %.0f | %.1f\n",
            name, geometry.Brushes.size(), geometry.Triangles.size(), field.Columns, field.Rows, field.Cell,
            field.Spans.size(), megabytes, build_ms, on_floor, geometry.Spawns.size() / 3,
            (area[0] + area[1] + area[2]) / 1550.0 /* 1 m2 ~ 1550 unit2 at 1 unit = 1 inch */, area[0] / 1550.0, area[1] / 1550.0, area[2] / 1550.0,
            floor_nodes ? 100.0 * low_headroom / floor_nodes : 0.0,
            percent(fit[0]), percent(fit[1]), percent(fit[2]), percent(fit[3]), percent(bleed_fit),
            samples ? 100.0 * climbs / (samples * 16.0) : 0.0);
        std::fflush(stdout);
    }
    return 0;
}
