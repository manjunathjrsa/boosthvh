#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// Map field (r12.9.32): the current map's player collision, decoded from its own .bsp and turned into a 2.5D column grid
// the circle strafe can query without engine traces. Engine-free: the reader callback supplies the file's bytes.
//
// What collides with a player here: the world's brushes and the solid brush entities (func_wall, func_brush, doors,
// breakables, func_lod...) whose contents are player-solid (solid, window, grate, moveable, player clip), and the
// displacement surfaces. Static props are not in the brush lumps: the field cannot see them, which is why the near
// forecast keeps the engine's hull traces.
//
// Each grid column holds the z ranges where the player's origin (feet) cannot be: every brush plane is pushed out by the
// standing hull (16 units sideways, 72 up), the exact Minkowski sum for the axial and bevel planes vbsp writes. A span's
// top is a floor if its plane is walkable (normal z >= .7); the gap to the next span above is the headroom.

struct Map_Field_Plane { float N[3]; float D; };
struct Map_Field_Span { float Bottom, Top, Top_Normal_Z; };

struct Map_Field_Geometry
{
    struct Brush { int First = 0, Count = 0; float Mins[3]{}, Maxs[3]{}; };
    struct Triangle { float P[3][3]; };
    std::vector<Map_Field_Plane> Planes;
    std::vector<Brush> Brushes;
    std::vector<Triangle> Triangles;
    std::vector<float> Spawns; // x, y, z of every player spawn point
    float Mins[3]{}, Maxs[3]{};
    bool Bounded = false;

    // A convex brush as half-spaces n.x <= d, shifted by an entity origin
    void Add_Brush(const Map_Field_Plane* planes, int count, const float* offset = nullptr)
    {
        Brush brush;
        brush.First = static_cast<int>(Planes.size()); brush.Count = count;
        for (int axis = 0; axis < 3; ++axis) { brush.Mins[axis] = -16384.f; brush.Maxs[axis] = 16384.f; }
        for (int side = 0; side < count; ++side)
        {
            Map_Field_Plane plane = planes[side];
            if (offset != nullptr) plane.D += plane.N[0] * offset[0] + plane.N[1] * offset[1] + plane.N[2] * offset[2];
            Planes.push_back(plane);
            for (int axis = 0; axis < 3; ++axis)
            {
                if (plane.N[axis] > .9999f) brush.Maxs[axis] = (std::min)(brush.Maxs[axis], plane.D);
                else if (plane.N[axis] < -.9999f) brush.Mins[axis] = (std::max)(brush.Mins[axis], -plane.D);
            }
        }
        for (int axis = 0; axis < 3; ++axis) if (brush.Mins[axis] > brush.Maxs[axis]) { Planes.resize(brush.First); return; }
        Brushes.push_back(brush);
    }
};

// Decode a VBSP (version 19 or 20, the v34 formats) into collision geometry. read(offset, size, out) fills out with size
// bytes at offset and returns false past the end. Only the collision lumps are read, never the pak file.
template <typename Read>
inline bool Map_Field_Parse(Read read, Map_Field_Geometry& out)
{
    struct Lump { int32_t Offset, Length, Version; char Code[4]; };
    unsigned char header[8 + 64 * 16];
    if (!read(0u, static_cast<uint32_t>(sizeof(header)), header) || std::memcmp(header, "VBSP", 4) != 0) return false;
    int32_t version; std::memcpy(&version, header + 4, 4);
    if (version < 19 || version > 21) return false;
    Lump lumps[64];
    std::memcpy(lumps, header + 8, sizeof(lumps));
    auto load = [&](int index, size_t stride, std::vector<unsigned char>& data) -> bool
    {
        const Lump& lump = lumps[index];
        data.clear();
        if (lump.Length <= 0) return true;
        if (lump.Offset < 0 || stride == 0 || lump.Length % stride != 0 || lump.Length > (256 << 20)) return false;
        data.resize(static_cast<size_t>(lump.Length));
        if (!read(static_cast<uint32_t>(lump.Offset), static_cast<uint32_t>(lump.Length), data.data())) return false;
        return !(data.size() >= 4 && std::memcmp(data.data(), "LZMA", 4) == 0);
    };
    auto i32 = [](const std::vector<unsigned char>& d, size_t at) { int32_t v; std::memcpy(&v, d.data() + at, 4); return v; };
    auto u16 = [](const std::vector<unsigned char>& d, size_t at) { uint16_t v; std::memcpy(&v, d.data() + at, 2); return v; };
    auto f32 = [](const std::vector<unsigned char>& d, size_t at) { float v; std::memcpy(&v, d.data() + at, 4); return v; };

    const size_t leaf_stride = lumps[10].Version == 0 ? 56u : 32u;
    std::vector<unsigned char> entities, planes, nodes, leafs, leaf_brushes, brushes, sides, models;
    if (!load(0, 1, entities) || !load(1, 20, planes) || !load(5, 32, nodes) || !load(10, leaf_stride, leafs)
        || !load(17, 2, leaf_brushes) || !load(18, 12, brushes) || !load(19, 8, sides) || !load(14, 48, models)) return false;
    const size_t plane_count = planes.size() / 20, node_count = nodes.size() / 32, leaf_count = leafs.size() / leaf_stride;
    const size_t brush_count = brushes.size() / 12, side_count = sides.size() / 8, model_count = models.size() / 48;
    if (model_count == 0) return false;
    for (int axis = 0; axis < 3; ++axis) { out.Mins[axis] = f32(models, axis * 4); out.Maxs[axis] = f32(models, 12 + axis * 4); }
    out.Bounded = true;

    // Brushes reachable from a model's head node
    auto model_brushes = [&](int head, std::vector<int>& found, std::vector<unsigned char>& seen)
    {
        std::vector<int> stack{head};
        while (!stack.empty())
        {
            const int node = stack.back(); stack.pop_back();
            if (node < 0)
            {
                const size_t leaf = static_cast<size_t>(-1 - node);
                if (leaf >= leaf_count) continue;
                const size_t first = u16(leafs, leaf * leaf_stride + 24), count = u16(leafs, leaf * leaf_stride + 26);
                for (size_t index = first; index < first + count && index < leaf_brushes.size() / 2; ++index)
                {
                    const int brush = u16(leaf_brushes, index * 2);
                    if (static_cast<size_t>(brush) < brush_count && !seen[brush]) { seen[brush] = 1; found.push_back(brush); }
                }
                continue;
            }
            if (static_cast<size_t>(node) >= node_count) continue;
            stack.push_back(i32(nodes, node * 32 + 4)); stack.push_back(i32(nodes, node * 32 + 8));
        }
    };
    constexpr int32_t Player_Solid = 0x1 | 0x2 | 0x8 | 0x4000 | 0x10000;
    std::vector<unsigned char> seen(brush_count, 0);
    std::vector<Map_Field_Plane> scratch;
    auto add_brushes = [&](int head, const float* offset)
    {
        std::vector<int> found;
        model_brushes(head, found, seen);
        for (int brush : found)
        {
            const int first = i32(brushes, brush * 12), count = i32(brushes, brush * 12 + 4), contents = i32(brushes, brush * 12 + 8);
            if ((contents & Player_Solid) == 0 || first < 0 || count <= 0 || static_cast<size_t>(first + count) > side_count) continue;
            scratch.clear();
            for (int side = first; side < first + count; ++side)
            {
                const size_t plane = u16(sides, side * 8);
                if (plane >= plane_count) continue;
                Map_Field_Plane value;
                for (int axis = 0; axis < 3; ++axis) value.N[axis] = f32(planes, plane * 20 + axis * 4);
                value.D = f32(planes, plane * 20 + 12);
                scratch.push_back(value);
            }
            if (!scratch.empty()) out.Add_Brush(scratch.data(), static_cast<int>(scratch.size()), offset);
        }
    };
    add_brushes(i32(models, 36), nullptr);

    // Solid brush entities from the entity text: { "key" "value" ... }
    {
        const char* text = reinterpret_cast<const char*>(entities.data());
        const size_t length = entities.size();
        size_t at = 0;
        auto token = [&](char* buffer, size_t size) -> int // 1 string, '{', '}', 0 end
        {
            while (at < length && text[at] != '"' && text[at] != '{' && text[at] != '}' && text[at] != 0) ++at;
            if (at >= length || text[at] == 0) return 0;
            if (text[at] != '"') return text[at++];
            ++at;
            size_t used = 0;
            while (at < length && text[at] != '"') { if (used + 1 < size) buffer[used++] = text[at]; ++at; }
            buffer[used] = 0; ++at;
            return 1;
        };
        char key[64], value[256], classname[64], model[16], origin[64], solidity[16];
        for (int kind = token(key, sizeof(key)); kind != 0; kind = token(key, sizeof(key)))
        {
            if (kind != '{') continue;
            classname[0] = model[0] = origin[0] = solidity[0] = 0;
            for (kind = token(key, sizeof(key)); kind == 1; kind = token(key, sizeof(key)))
            {
                if (token(value, sizeof(value)) != 1) break;
                if (std::strcmp(key, "classname") == 0) { std::strncpy(classname, value, sizeof(classname) - 1); classname[sizeof(classname) - 1] = 0; }
                else if (std::strcmp(key, "model") == 0) { std::strncpy(model, value, sizeof(model) - 1); model[sizeof(model) - 1] = 0; }
                else if (std::strcmp(key, "origin") == 0) { std::strncpy(origin, value, sizeof(origin) - 1); origin[sizeof(origin) - 1] = 0; }
                else if (std::strcmp(key, "Solidity") == 0) { std::strncpy(solidity, value, sizeof(solidity) - 1); solidity[sizeof(solidity) - 1] = 0; }
            }
            if (std::strncmp(classname, "info_player_", 12) == 0 && origin[0] != 0)
            {
                float spawn[3]{};
                if (std::sscanf(origin, "%f %f %f", &spawn[0], &spawn[1], &spawn[2]) == 3)
                    out.Spawns.insert(out.Spawns.end(), spawn, spawn + 3);
                continue;
            }
            if (model[0] != '*') continue;
            static const char* const Solid_Classes[] = {"func_wall", "func_wall_toggle", "func_brush", "func_breakable",
                "func_breakable_surf", "func_door", "func_door_rotating", "func_movelinear", "func_lod", "func_physbox",
                "func_physbox_multiplayer", "func_detail_blocker"};
            bool solid = false;
            for (const char* name : Solid_Classes) solid = solid || std::strcmp(classname, name) == 0;
            if (!solid || (std::strcmp(classname, "func_brush") == 0 && solidity[0] == '1')) continue;
            int index = 0;
            for (const char* digit = model + 1; *digit >= '0' && *digit <= '9'; ++digit) index = index * 10 + (*digit - '0');
            if (index <= 0 || static_cast<size_t>(index) >= model_count) continue;
            float offset[3]{};
            if (origin[0] != 0)
            {
                const char* cursor = origin;
                for (int axis = 0; axis < 3; ++axis)
                {
                    char* end = nullptr;
                    offset[axis] = std::strtof(cursor, &end);
                    if (end == cursor) { offset[axis] = 0.f; break; }
                    cursor = end;
                }
            }
            add_brushes(i32(models, index * 48 + 36), offset);
        }
    }

    // Displacements: the surface each one builds on its base face, as triangles
    std::vector<unsigned char> infos, verts, faces, vertexes, edges, surfedges;
    if (!load(26, 176, infos) || !load(33, 20, verts) || !load(7, 56, faces) || !load(3, 12, vertexes)
        || !load(12, 4, edges) || !load(13, 4, surfedges)) return true; // brushes alone are still a field
    for (size_t info = 0; info < infos.size() / 176; ++info)
    {
        const size_t base = info * 176;
        const int vert_start = i32(infos, base + 12), power = i32(infos, base + 20), contents = i32(infos, base + 32);
        const size_t face = u16(infos, base + 36);
        if (power < 2 || power > 4 || vert_start < 0 || face >= faces.size() / 56) continue;
        if (contents != 0 && (contents & Player_Solid) == 0) continue;
        const int first_edge = i32(faces, face * 56 + 4), edge_count = static_cast<int16_t>(u16(faces, face * 56 + 8));
        if (edge_count != 4 || first_edge < 0 || static_cast<size_t>(first_edge + 4) > surfedges.size() / 4) continue;
        float corners[4][3];
        bool good = true;
        for (int corner = 0; corner < 4 && good; ++corner)
        {
            const int edge = i32(surfedges, (first_edge + corner) * 4);
            const size_t edge_index = static_cast<size_t>(edge < 0 ? -edge : edge);
            if (edge_index >= edges.size() / 4) { good = false; break; }
            const size_t vertex = u16(edges, edge_index * 4 + (edge < 0 ? 2 : 0));
            if (vertex >= vertexes.size() / 12) { good = false; break; }
            for (int axis = 0; axis < 3; ++axis) corners[corner][axis] = f32(vertexes, vertex * 12 + axis * 4);
        }
        if (!good) continue;
        // The corner nearest the start position comes first
        int start = 0; float nearest = 1e30f;
        for (int corner = 0; corner < 4; ++corner)
        {
            float distance = 0.f;
            for (int axis = 0; axis < 3; ++axis) { const float delta = corners[corner][axis] - f32(infos, base + axis * 4); distance += delta * delta; }
            if (distance < nearest) { nearest = distance; start = corner; }
        }
        float surface[4][3];
        for (int corner = 0; corner < 4; ++corner) std::memcpy(surface[corner], corners[(start + corner) & 3], sizeof(surface[corner]));
        const int size = (1 << power) + 1;
        if (static_cast<size_t>(vert_start + size * size) > verts.size() / 20) continue;
        std::vector<float> points(static_cast<size_t>(size * size * 3));
        for (int row = 0; row < size; ++row)
        {
            const float t = static_cast<float>(row) / (size - 1);
            float left[3], right[3];
            for (int axis = 0; axis < 3; ++axis)
            {
                left[axis] = surface[0][axis] + (surface[1][axis] - surface[0][axis]) * t;
                right[axis] = surface[3][axis] + (surface[2][axis] - surface[3][axis]) * t;
            }
            for (int column = 0; column < size; ++column)
            {
                const float s = static_cast<float>(column) / (size - 1);
                const size_t vert = static_cast<size_t>(vert_start + row * size + column) * 20;
                const float dist = f32(verts, vert + 12);
                for (int axis = 0; axis < 3; ++axis)
                    points[(row * size + column) * 3 + axis] = left[axis] + (right[axis] - left[axis]) * s + f32(verts, vert + axis * 4) * dist;
            }
        }
        for (int row = 0; row + 1 < size; ++row)
            for (int column = 0; column + 1 < size; ++column)
            {
                const int a = row * size + column, b = a + 1, c = a + size, d = c + 1;
                const int tris[2][3] = {{a, b, d}, {a, d, c}};
                for (const auto& tri : tris)
                {
                    Map_Field_Geometry::Triangle triangle;
                    for (int corner = 0; corner < 3; ++corner)
                        for (int axis = 0; axis < 3; ++axis) triangle.P[corner][axis] = points[tri[corner] * 3 + axis];
                    out.Triangles.push_back(triangle);
                }
            }
    }
    return true;
}

struct Map_Field
{
    float Cell = 16.f, Origin[2]{}, Half_Width = 16.f, Height = 72.f;
    int Columns = 0, Rows = 0;
    std::vector<uint32_t> First;          // Columns * Rows + 1 offsets into Spans
    std::vector<Map_Field_Span> Spans;    // per column, sorted by Bottom, disjoint
    bool Ready() const { return Columns > 0 && Rows > 0; }

    bool Column(float x, float y, uint32_t& first, uint32_t& last) const
    {
        if (!Ready() || !std::isfinite(x) || !std::isfinite(y)) return false;
        const float fx = (x - Origin[0]) / Cell, fy = (y - Origin[1]) / Cell;
        if (fx < 0.f || fy < 0.f || fx >= static_cast<float>(Columns) || fy >= static_cast<float>(Rows)) return false;
        const size_t index = static_cast<size_t>(static_cast<int>(fy)) * Columns + static_cast<int>(fx);
        first = First[index]; last = First[index + 1];
        return true;
    }

    // The span that holds an origin at (x, y, z), or nullptr where the player fits. Outside the grid is solid.
    const Map_Field_Span* Hit(float x, float y, float z) const
    {
        static const Map_Field_Span Outside{-1e9f, 1e9f, 0.f};
        uint32_t first, last;
        if (!Column(x, y, first, last) || !std::isfinite(z)) return &Outside;
        // Columns are short (a few spans): a linear scan beats a search
        for (uint32_t span = first; span < last; ++span)
        {
            if (Spans[span].Bottom > z) return nullptr;
            if (z <= Spans[span].Top) return &Spans[span];
        }
        return nullptr;
    }

    // The highest floor top at or below z, and the headroom above it (to the next span's bottom). False with no floor.
    bool Floor(float x, float y, float z, float& top, float& normal_z, float& headroom) const
    {
        uint32_t first, last;
        if (!Column(x, y, first, last)) return false;
        bool found = false;
        for (uint32_t span = first; span < last && Spans[span].Top <= z + .5f; ++span)
        {
            top = Spans[span].Top; normal_z = Spans[span].Top_Normal_Z;
            headroom = span + 1 < last ? Spans[span + 1].Bottom - top : 1e9f;
            found = true;
        }
        return found;
    }
};

// Grid the geometry: each brush and displacement triangle adds, to every column whose centre its hull-expanded shape
// covers, the z range an origin cannot occupy; the column's ranges are then sorted and merged.
inline bool Map_Field_Build(const Map_Field_Geometry& geometry, Map_Field& field, float cell = 16.f,
    float half_width = 16.f, float height = 72.f)
{
    field = Map_Field{};
    if (!geometry.Bounded || cell < 4.f) return false;
    float mins[2], maxs[2];
    for (int axis = 0; axis < 2; ++axis)
    {
        mins[axis] = (std::max)(-16384.f, geometry.Mins[axis] - 64.f);
        maxs[axis] = (std::min)(16384.f, geometry.Maxs[axis] + 64.f);
        if (!(maxs[axis] > mins[axis])) return false;
    }
    // At most about 1.6 M columns (the game is a 32-bit process): huge maps (de_port, 2.9 M at 16 units) get coarser cells
    while ((maxs[0] - mins[0]) / cell * ((maxs[1] - mins[1]) / cell) > 1.6e6f) cell *= 1.5f;
    field.Cell = cell; field.Half_Width = half_width; field.Height = height;
    field.Origin[0] = mins[0]; field.Origin[1] = mins[1];
    field.Columns = static_cast<int>(std::ceil((maxs[0] - mins[0]) / cell));
    field.Rows = static_cast<int>(std::ceil((maxs[1] - mins[1]) / cell));
    struct Entry { uint32_t Column; Map_Field_Span Span; };
    std::vector<Entry> entries;
    entries.reserve(geometry.Brushes.size() * 32 + geometry.Triangles.size() * 4);
    auto cells = [&](float low_x, float high_x, float low_y, float high_y, auto visit)
    {
        const int x0 = (std::max)(0, static_cast<int>(std::ceil((low_x - field.Origin[0]) / cell - .5f)));
        const int x1 = (std::min)(field.Columns - 1, static_cast<int>(std::floor((high_x - field.Origin[0]) / cell - .5f)));
        const int y0 = (std::max)(0, static_cast<int>(std::ceil((low_y - field.Origin[1]) / cell - .5f)));
        const int y1 = (std::min)(field.Rows - 1, static_cast<int>(std::floor((high_y - field.Origin[1]) / cell - .5f)));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                visit(static_cast<uint32_t>(y * field.Columns + x),
                    field.Origin[0] + (x + .5f) * cell, field.Origin[1] + (y + .5f) * cell);
    };
    for (const auto& brush : geometry.Brushes)
    {
        cells(brush.Mins[0] - half_width, brush.Maxs[0] + half_width, brush.Mins[1] - half_width, brush.Maxs[1] + half_width,
            [&](uint32_t column, float x, float y)
            {
                float low = brush.Mins[2] - height, high = brush.Maxs[2], top_normal = 1.f;
                for (int side = brush.First; side < brush.First + brush.Count; ++side)
                {
                    const auto& plane = geometry.Planes[side];
                    // Minkowski sum with the hull: n.p <= d + w|nx| + w|ny| - min(0, h nz)
                    const float d = plane.D + half_width * (std::fabs(plane.N[0]) + std::fabs(plane.N[1]))
                        - (std::min)(0.f, height * plane.N[2]) - plane.N[0] * x - plane.N[1] * y;
                    if (std::fabs(plane.N[2]) < 1e-4f) { if (d < -.01f) return; continue; }
                    const float bound = d / plane.N[2];
                    if (plane.N[2] > 0.f) { if (bound < high) { high = bound; top_normal = plane.N[2]; } }
                    else low = (std::max)(low, bound);
                }
                if (high > low) entries.push_back({column, {low, high, top_normal}});
            });
    }
    for (const auto& triangle : geometry.Triangles)
    {
        float edge_a[3], edge_b[3], normal[3];
        for (int axis = 0; axis < 3; ++axis)
        { edge_a[axis] = triangle.P[1][axis] - triangle.P[0][axis]; edge_b[axis] = triangle.P[2][axis] - triangle.P[0][axis]; }
        normal[0] = edge_a[1] * edge_b[2] - edge_a[2] * edge_b[1];
        normal[1] = edge_a[2] * edge_b[0] - edge_a[0] * edge_b[2];
        normal[2] = edge_a[0] * edge_b[1] - edge_a[1] * edge_b[0];
        const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
        if (!(length > 1e-6f)) continue;
        for (float& value : normal) value /= length;
        if (normal[2] < 0.f) for (float& value : normal) value = -value;
        const float plane_d = normal[0] * triangle.P[0][0] + normal[1] * triangle.P[0][1] + normal[2] * triangle.P[0][2];
        float low_x = 1e30f, high_x = -1e30f, low_y = 1e30f, high_y = -1e30f, low_z = 1e30f, high_z = -1e30f;
        for (const auto& point : triangle.P)
        {
            low_x = (std::min)(low_x, point[0]); high_x = (std::max)(high_x, point[0]);
            low_y = (std::min)(low_y, point[1]); high_y = (std::max)(high_y, point[1]);
            low_z = (std::min)(low_z, point[2]); high_z = (std::max)(high_z, point[2]);
        }
        cells(low_x - half_width, high_x + half_width, low_y - half_width, high_y + half_width,
            [&](uint32_t column, float x, float y)
            {
                // The hull square around (x, y) must overlap the triangle: test the square's distance to it in 2D
                auto inside = [&](float px, float py)
                {
                    float sign[3];
                    for (int edge = 0; edge < 3; ++edge)
                    {
                        const float* a = triangle.P[edge]; const float* b = triangle.P[(edge + 1) % 3];
                        sign[edge] = (b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0]);
                    }
                    return (sign[0] >= 0.f && sign[1] >= 0.f && sign[2] >= 0.f) || (sign[0] <= 0.f && sign[1] <= 0.f && sign[2] <= 0.f);
                };
                bool touch = inside(x, y);
                for (int corner = 0; corner < 4 && !touch; ++corner)
                    touch = inside(x + (corner & 1 ? half_width : -half_width), y + (corner & 2 ? half_width : -half_width));
                for (int vertex = 0; vertex < 3 && !touch; ++vertex)
                    touch = std::fabs(triangle.P[vertex][0] - x) <= half_width && std::fabs(triangle.P[vertex][1] - y) <= half_width;
                if (!touch) return;
                float low = high_z, high = low_z;
                if (normal[2] > .05f)
                    for (int corner = 0; corner < 4; ++corner)
                    {
                        const float cx = x + (corner & 1 ? half_width : -half_width), cy = y + (corner & 2 ? half_width : -half_width);
                        const float z = std::clamp((plane_d - normal[0] * cx - normal[1] * cy) / normal[2], low_z, high_z);
                        low = (std::min)(low, z); high = (std::max)(high, z);
                    }
                else { low = low_z; high = high_z; }
                entries.push_back({column, {low - height, high, normal[2]}});
            });
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b)
    { return a.Column != b.Column ? a.Column < b.Column : a.Span.Bottom < b.Span.Bottom; });
    const size_t total = static_cast<size_t>(field.Columns) * field.Rows;
    field.First.assign(total + 1, 0u);
    field.Spans.reserve(entries.size() / 2 + 16);
    size_t at = 0;
    for (size_t column = 0; column < total; ++column)
    {
        field.First[column] = static_cast<uint32_t>(field.Spans.size());
        for (bool open = false; at < entries.size() && entries[at].Column == column; ++at)
        {
            const Map_Field_Span& span = entries[at].Span;
            if (open && span.Bottom <= field.Spans.back().Top + .01f)
            {
                auto& back = field.Spans.back();
                if (span.Top > back.Top) { back.Top = span.Top; back.Top_Normal_Z = span.Top_Normal_Z; }
                // The same top from two pieces: the flatter one carries the player
                else if (span.Top == back.Top) back.Top_Normal_Z = (std::max)(back.Top_Normal_Z, span.Top_Normal_Z);
            }
            else { field.Spans.push_back(span); open = true; }
        }
    }
    field.First[total] = static_cast<uint32_t>(field.Spans.size());
    field.Spans.shrink_to_fit();
    return true;
}
