// r12.9.32 map field: the .bsp decoder, the hull-expanded column grid, the far circle forecast (landings on higher
// ground, ceiling bonks, the in-air duck over a lip) and the circle steering that uses them.
#include "../src/movement/Circle_Steering.hpp"
#include <cassert>
#include <cstdio>
#include <string>

namespace
{
// A minimal VBSP 20: one world brush, one func_wall brush placed by its origin key, one spawn
std::vector<unsigned char> Build_Bsp()
{
    std::vector<unsigned char> lumps[64];
    auto put = [](std::vector<unsigned char>& out, const void* data, size_t size)
    { out.insert(out.end(), static_cast<const unsigned char*>(data), static_cast<const unsigned char*>(data) + size); };
    auto box = [&](const float* mins, const float* maxs, int first_plane)
    {
        for (int axis = 0; axis < 3; ++axis)
            for (int sign : {1, -1})
            {
                float plane[4]{}; int type = axis;
                plane[axis] = static_cast<float>(sign);
                plane[3] = sign > 0 ? maxs[axis] : -mins[axis];
                put(lumps[1], plane, 16); put(lumps[1], &type, 4);
            }
        for (int side = 0; side < 6; ++side)
        { const uint16_t plane = static_cast<uint16_t>(first_plane + side); const int16_t zero[3]{}; put(lumps[19], &plane, 2); put(lumps[19], zero, 6); }
    };
    const float floor_mins[3] = {-512.f, -512.f, -64.f}, floor_maxs[3] = {512.f, 512.f, 0.f};
    const float wall_mins[3] = {0.f, 0.f, 0.f}, wall_maxs[3] = {32.f, 32.f, 40.f}; // moved to x 100..132 by its origin
    box(floor_mins, floor_maxs, 0); box(wall_mins, wall_maxs, 6);
    const int brushes[2][3] = {{0, 6, 1}, {6, 6, 1}};
    put(lumps[18], brushes, sizeof(brushes));
    // Leaf 0 holds the world brush, leaf 1 the func_wall's; the models' head nodes point straight at them
    for (int leaf = 0; leaf < 2; ++leaf)
    {
        unsigned char record[32]{};
        const uint16_t first = static_cast<uint16_t>(leaf), count = 1;
        std::memcpy(record + 24, &first, 2); std::memcpy(record + 26, &count, 2);
        put(lumps[10], record, 32);
        put(lumps[17], &first, 2);
    }
    for (int model = 0; model < 2; ++model)
    {
        const float bounds[9] = {-512.f, -512.f, -64.f, 512.f, 512.f, 64.f, 0.f, 0.f, 0.f};
        const int head = -1 - model, faces[2]{};
        put(lumps[14], bounds, sizeof(bounds)); put(lumps[14], &head, 4); put(lumps[14], faces, 8);
    }
    const std::string entities = "{\n\"classname\" \"worldspawn\"\n}\n{\n\"model\" \"*1\"\n\"origin\" \"100 0 0\"\n\"classname\" \"func_wall\"\n}\n"
        "{\n\"origin\" \"-200 0 40\"\n\"classname\" \"info_player_terrorist\"\n}\n";
    put(lumps[0], entities.c_str(), entities.size() + 1);
    std::vector<unsigned char> file(8 + 64 * 16 + 4, 0);
    std::memcpy(file.data(), "VBSP", 4);
    const int version = 20; std::memcpy(file.data() + 4, &version, 4);
    for (int index = 0; index < 64; ++index)
    {
        const int offset = static_cast<int>(file.size()), length = static_cast<int>(lumps[index].size());
        const int lump_version = index == 10 ? 1 : 0;
        std::memcpy(file.data() + 8 + index * 16, &offset, 4);
        std::memcpy(file.data() + 12 + index * 16, &length, 4);
        std::memcpy(file.data() + 16 + index * 16, &lump_version, 4);
        file.insert(file.end(), lumps[index].begin(), lumps[index].end());
    }
    return file;
}

// Geometry helpers: axis-aligned boxes as brushes
void Add_Box(Map_Field_Geometry& geometry, float x0, float y0, float z0, float x1, float y1, float z1)
{
    const Map_Field_Plane planes[6] = {{{1, 0, 0}, x1}, {{-1, 0, 0}, -x0}, {{0, 1, 0}, y1}, {{0, -1, 0}, -y0}, {{0, 0, 1}, z1}, {{0, 0, -1}, -z0}};
    geometry.Add_Brush(planes, 6);
}

Map_Field_Geometry Room(float half, float height = 512.f)
{
    Map_Field_Geometry geometry;
    geometry.Bounded = true;
    for (int axis = 0; axis < 3; ++axis) { geometry.Mins[axis] = -half - 64.f; geometry.Maxs[axis] = half + 64.f; }
    geometry.Maxs[2] = height;
    Add_Box(geometry, -half - 64.f, -half - 64.f, -64.f, half + 64.f, half + 64.f, 0.f);  // floor
    Add_Box(geometry, -half - 64.f, -half - 64.f, 0.f, -half, half + 64.f, height);        // walls
    Add_Box(geometry, half, -half - 64.f, 0.f, half + 64.f, half + 64.f, height);
    Add_Box(geometry, -half, -half - 64.f, 0.f, half, -half, height);
    Add_Box(geometry, -half, half, 0.f, half, half + 64.f, height);
    return geometry;
}

// A hull trace over the field (the test's stand-in for the engine's): march the segment, report the first solid point
// with a normal from which move (vertical or horizontal) entered it
struct Field_Trace
{
    const Map_Field* Field;
    int* Calls = nullptr;
    bool operator()(const float* from, const float* to, float height, float padding, Adaptive_Circle_Trace& hit) const
    {
        if (Calls) ++*Calls;
        // The field holds a 72-tall hull: a taller swept box is that hull at its bottom and at its top
        const float over = (std::max)(0.f, height - 72.f);
        auto column = [&](float x, float y, float z)
        { return Field->Hit(x, y, z) != nullptr || (over > 0.f && Field->Hit(x, y, z + over) != nullptr); };
        auto solid = [&](float x, float y, float z)
        {
            if (column(x, y, z)) return true;
            if (padding <= 0.f) return false;
            for (int corner = 0; corner < 4; ++corner)
                if (column(x + (corner & 1 ? padding : -padding), y + (corner & 2 ? padding : -padding), z)) return true;
            return false;
        };
        if (solid(from[0], from[1], from[2])) { hit.Solid = true; return true; }
        const float length = std::sqrt((to[0] - from[0]) * (to[0] - from[0]) + (to[1] - from[1]) * (to[1] - from[1]) + (to[2] - from[2]) * (to[2] - from[2]));
        const int steps = (std::max)(1, static_cast<int>(std::ceil(length * .5f)));
        float previous[3] = {from[0], from[1], from[2]};
        for (int step = 1; step <= steps; ++step)
        {
            const float t = static_cast<float>(step) / steps;
            const float point[3] = {from[0] + (to[0] - from[0]) * t, from[1] + (to[1] - from[1]) * t, from[2] + (to[2] - from[2]) * t};
            if (!solid(point[0], point[1], point[2])) { std::memcpy(previous, point, sizeof(point)); continue; }
            hit.Fraction = static_cast<float>(step - 1) / steps;
            if (!solid(previous[0], previous[1], point[2])) // the horizontal move entered it
            {
                const bool x_blocked = solid(point[0], previous[1], previous[2]);
                const float dx = to[0] - from[0], dy = to[1] - from[1];
                if (x_blocked) hit.Normal_X = dx > 0.f ? -1.f : 1.f; else hit.Normal_Y = dy > 0.f ? -1.f : 1.f;
                hit.Normal_Z = 0.f;
            }
            else hit.Normal_Z = to[2] < from[2] ? 1.f : -1.f;
            return true;
        }
        hit.Fraction = 1.f;
        return true;
    }
};

// One server tick of the circle strafe's own air model over the field: land and jump on a floor, slide along a wall
struct Flight { float Speed_Low = 1e9f, Speed_Average = 0.f; int Wall_Ticks = 0, Duck_Ticks = 0, Reversals = 0; };
bool Step(const Map_Field& field, Adaptive_Circle_Input& flight, const Adaptive_Circle_Control& control, bool duck)
{
    // The in-air duck lifts the feet 18 (Source's FinishDuck); it is let go on the ground
    if (duck && !flight.Grounded && flight.Height > 60.f) { flight.Height = 54.f; flight.Origin[2] += 18.f; }
    if (!duck && flight.Grounded) flight.Height = 72.f;
    float next[3] = {flight.Velocity[0], flight.Velocity[1], flight.Velocity[2]};
    if (flight.Grounded) next[2] = 301.993377f;
    Adaptive_Circle_Accelerate(flight, control, next);
    next[2] -= 400.f * flight.Interval;
    float end[3];
    for (int axis = 0; axis < 3; ++axis) end[axis] = flight.Origin[axis] + next[axis] * flight.Interval;
    next[2] -= 400.f * flight.Interval;
    flight.Grounded = false;
    bool wall = false;
    if (const Map_Field_Span* hit = field.Hit(end[0], end[1], end[2]))
    {
        if (hit->Top <= flight.Origin[2] + .5f && field.Hit(end[0], end[1], hit->Top + .03125f) == nullptr)
        { end[2] = hit->Top + .03125f; next[2] = 0.f; flight.Grounded = true; }
        else
        {
            wall = true;
            for (int axis = 0; axis < 2; ++axis)
            {
                float trial[3] = {flight.Origin[0], flight.Origin[1], end[2]};
                trial[axis] = end[axis];
                if (field.Hit(trial[0], trial[1], trial[2]) != nullptr) { end[axis] = flight.Origin[axis]; next[axis] = 0.f; }
            }
            if (field.Hit(end[0], end[1], end[2]) != nullptr) { end[2] = flight.Origin[2]; next[2] = (std::min)(next[2], 0.f); }
        }
    }
    for (int axis = 0; axis < 3; ++axis) { flight.Origin[axis] = end[axis]; flight.Velocity[axis] = next[axis]; }
    return wall;
}

// group: packet group length for the r12.9.34 side flip (Strafe.hpp Circle_Strafe_Group_Flip), 0 off
Flight Fly(const Map_Field& field, const Adaptive_Circle_Input& start, bool use_field, int ticks, float duck_lift = 18.f, int group = 0)
{
    Flight result;
    Adaptive_Circle_Input flight = start;
    Circle_Steering_State steering;
    const Field_Trace trace{&field};
    unsigned flip_seed = 0x9E3779B9u;
    int last_side = 0;
    for (int tick = 0; tick < ticks; ++tick)
    {
        if (group > 0 && tick % group == 0 && !flight.Grounded && !steering.Recovering && !steering.Duck_Held
            && std::hypot(flight.Velocity[0], flight.Velocity[1]) >= 400.f)
        {
            flip_seed = flip_seed * 1664525u + 1013904223u;
            if ((flip_seed >> 16) & 1u) steering.Side = -steering.Side;
        }
        const auto chosen = steering.Choose(flight, trace, tick * flight.Interval, false, 0u, use_field ? &field : nullptr, duck_lift);
        result.Reversals += tick > 0 && chosen.Path.Side != last_side;
        last_side = chosen.Path.Side;
        if (Step(field, flight, chosen.Control, chosen.Duck)) ++result.Wall_Ticks;
        result.Duck_Ticks += chosen.Duck;
        if (tick > ticks / 5)
        {
            const float speed = std::hypot(flight.Velocity[0], flight.Velocity[1]);
            result.Speed_Low = (std::min)(result.Speed_Low, speed);
            result.Speed_Average += speed / (ticks - ticks / 5 - 1);
        }
    }
    return result;
}
}

int main()
{
    // The decoder: a world brush, a func_wall moved by its origin, a spawn
    {
        const auto bytes = Build_Bsp();
        auto read = [&](uint32_t offset, uint32_t size, void* out)
        {
            if (static_cast<size_t>(offset) + size > bytes.size()) return false;
            std::memcpy(out, bytes.data() + offset, size); return true;
        };
        Map_Field_Geometry geometry;
        assert(Map_Field_Parse(read, geometry));
        assert(geometry.Brushes.size() == 2 && geometry.Spawns.size() == 3 && geometry.Spawns[0] == -200.f);
        Map_Field field;
        assert(Map_Field_Build(geometry, field));
        float top, normal, headroom;
        assert(field.Floor(-200.f, 0.f, 41.f, top, normal, headroom) && top == 0.f && normal == 1.f);
        assert(field.Hit(-200.f, 0.f, 1.f) == nullptr && field.Hit(-200.f, 0.f, -1.f) != nullptr);
        // The func_wall sits at x 100..132, y 0..32, top 40; the hull reaches 16 past it, the floor below it 72
        const Map_Field_Span* wall = field.Hit(124.f, 24.f, 20.f);
        assert(wall != nullptr && wall->Top == 40.f);
        assert(field.Hit(92.f, 24.f, 20.f) != nullptr);   // hull edge 8 units off the side
        assert(field.Hit(72.f, 24.f, 20.f) == nullptr);   // 28 units off
        assert(field.Hit(24.f, 24.f, 20.f) == nullptr);   // where the brush is in model space: moved away
        assert(field.Floor(124.f, 24.f, 100.f, top, normal, headroom) && top == 40.f);
        // Unreadable data is refused, not decoded
        auto short_read = [&](uint32_t, uint32_t, void*) { return false; };
        Map_Field_Geometry none;
        assert(!Map_Field_Parse(short_read, none));
    }

    // Far forecast: a crate the arc clears is a floor (land, jump again, higher ground); one a standing hull cannot
    // clear is cleared by the in-air duck; a tall wall ends the path; a ceiling bonk does not
    {
        Map_Field_Geometry geometry = Room(1024.f);
        Add_Box(geometry, 200.f, -400.f, 0.f, 600.f, 400.f, 40.f);   // a 40-unit step up, 400 deep
        Map_Field field; assert(Map_Field_Build(geometry, field));
        Adaptive_Circle_Input in;
        in.Air_Accelerate = 1000.f; in.Interval = .01f; in.Grounded = true; in.Velocity[0] = 500.f; in.Origin[2] = 0.f;
        auto straight = [&](const float*) { return Adaptive_Circle_Control{}; };
        const auto climb = Circle_Field_Forecast(field, in, 120, straight);
        assert(climb.Complete && climb.Landings >= 1 && climb.Climb > 39.f && !climb.Ducked);

        Map_Field_Geometry crate_geometry = Room(1024.f);
        Add_Box(crate_geometry, 200.f, -400.f, 0.f, 600.f, 400.f, 64.f);   // CS's crate: 64 tall, over a standing jump
        Map_Field crate; assert(Map_Field_Build(crate_geometry, crate));
        assert(!Circle_Field_Forecast(crate, in, 120, straight).Complete);
        const auto tucked = Circle_Field_Forecast(crate, in, 120, straight, 18.f);
        assert(tucked.Complete && tucked.Ducked && tucked.Climb > 63.f);

        Map_Field_Geometry wall_geometry = Room(1024.f);
        Add_Box(wall_geometry, 200.f, -400.f, 0.f, 600.f, 400.f, 200.f);
        Map_Field wall; assert(Map_Field_Build(wall_geometry, wall));
        const auto stopped = Circle_Field_Forecast(wall, in, 120, straight, 18.f);
        assert(!stopped.Complete && stopped.Clear_Time > .3f && stopped.Clear_Time < .45f); // the hull meets x 184 at ~.37 s

        Map_Field_Geometry low_geometry = Room(1024.f, 512.f);
        Add_Box(low_geometry, -1024.f, -1024.f, 100.f, 1024.f, 1024.f, 140.f); // a ceiling 100 up: 28 of headroom
        Map_Field low; assert(Map_Field_Build(low_geometry, low));
        const auto bonk = Circle_Field_Forecast(low, in, 120, straight);
        assert(bonk.Complete && bonk.Landings >= 2); // short hops, still moving
    }

    // Hull forecast: a ceiling bonk clips the vertical speed and the arc goes on (r12.9.32; it used to end the path)
    {
        Map_Field_Geometry geometry = Room(1024.f, 512.f);
        Add_Box(geometry, -1024.f, -1024.f, 100.f, 1024.f, 1024.f, 140.f);
        Map_Field field; assert(Map_Field_Build(geometry, field));
        Adaptive_Circle_Input in;
        in.Air_Accelerate = 1000.f; in.Interval = .01f; in.Grounded = true; in.Velocity[0] = 600.f; in.Origin[2] = .03125f;
        Adaptive_Circle_Budget budget; budget.Maximum_Traces = 400;
        Adaptive_Circle_Plan path;
        const Field_Trace trace{&field};
        Adaptive_Circle_Forecast(in, 60, [&](const float* velocity) { return Adaptive_Circle_Wish(in, velocity, 1, 1.f); }, trace, budget, path);
        assert(path.Complete && !path.Blocked && path.End_Position[2] < 29.f);
    }

    // The climb: airborne and rising toward a 64-unit crate. A standing hull hits its side; tucking the legs clears it
    // and lands on top, so the circle takes it at full gain instead of turning away
    {
        Map_Field_Geometry geometry = Room(1500.f);
        Add_Box(geometry, 120.f, -1400.f, 0.f, 700.f, 1400.f, 64.f);
        Map_Field field; assert(Map_Field_Build(geometry, field));
        Adaptive_Circle_Input in;
        in.Air_Accelerate = 1000.f; in.Interval = .01f; in.Origin[2] = 40.f; in.Velocity[0] = 1000.f; in.Velocity[2] = 150.f;
        int calls = 0;
        const Field_Trace trace{&field, &calls};
        const auto standing = Circle_Steering_Choose(in, 1, trace, false, 0u, nullptr, &field, 0.f);
        assert(!standing.Duck && (standing.Path.Strength > 1.f || standing.Path.Side != 1 || !standing.Path.Complete));
        const auto tuck = Circle_Steering_Choose(in, 1, trace, false, 0u, nullptr, &field, 18.f);
        assert(tuck.Duck && tuck.Path.Complete && tuck.Path.Strength == 1.f && tuck.Path.Traces <= 192);
        // Grounded, there is nothing to lift: no duck
        in.Grounded = true; in.Origin[2] = .03125f; in.Velocity[2] = 0.f;
        assert(!Circle_Steering_Choose(in, 1, trace, false, 0u, nullptr, &field, 18.f).Duck);
        // The state holds the duck from the tuck to the landing
        in.Grounded = false; in.Origin[2] = 40.f; in.Velocity[2] = 150.f;
        Circle_Steering_State state;
        assert(state.Choose(in, trace, 0.f, false, 0u, &field, 18.f).Duck);
        in.Height = 54.f; in.Origin[2] = 70.f; in.Velocity[2] = -50.f; in.Origin[0] = 140.f;
        assert(state.Choose(in, trace, .01f, false, 0u, &field, 18.f).Duck);
        in.Grounded = true; in.Origin[2] = 64.03125f; in.Velocity[2] = 0.f;
        assert(!state.Choose(in, trace, .02f, false, 0u, &field, 18.f).Duck);
    }

    // Closed loop in rooms the circle does not fit at its entry speed: with the map field it turns early and gently
    // and keeps more speed than the hull traces alone, and touches walls no more often
    {
        struct Case { float Half, Speed, Heading; bool Pillar; };
        const Case cases[] = {{350.f, 1100.f, 0.f, false}, {350.f, 1100.f, 135.f, false}, {450.f, 1200.f, 40.f, false},
            {600.f, 1300.f, -100.f, true}, {600.f, 900.f, 10.f, true}, {600.f, 1300.f, 60.f, true}, {450.f, 1000.f, 200.f, true},
            {800.f, 1500.f, 30.f, true}};
        for (const auto& room : cases)
        {
            Map_Field_Geometry geometry = Room(room.Half);
            if (room.Pillar) Add_Box(geometry, -80.f, 150.f, 0.f, 80.f, 310.f, 300.f);
            Map_Field field; assert(Map_Field_Build(geometry, field));
            Adaptive_Circle_Input start;
            start.Air_Accelerate = 1000.f; start.Interval = .01f; start.Friction = 1.f; start.Grounded = true;
            start.Origin[0] = -room.Half * .3f; start.Origin[1] = -room.Half * .3f; start.Origin[2] = .03125f;
            start.Velocity[0] = room.Speed * std::cos(room.Heading * .0174532925f);
            start.Velocity[1] = room.Speed * std::sin(room.Heading * .0174532925f);
            const Flight traces_only = Fly(field, start, false, 1000), with_field = Fly(field, start, true, 1000);
            std::printf("room %.0f speed %.0f heading %.0f%s: lowest speed %.0f -> %.0f, average %.0f -> %.0f, wall ticks %d -> %d\n",
                room.Half * 2.f, room.Speed, room.Heading, room.Pillar ? " pillar" : "",
                traces_only.Speed_Low, with_field.Speed_Low, traces_only.Speed_Average, with_field.Speed_Average,
                traces_only.Wall_Ticks, with_field.Wall_Ticks);
            std::fflush(stdout);
            assert(with_field.Wall_Ticks == 0 && traces_only.Wall_Ticks == 0);
            assert(with_field.Speed_Low >= traces_only.Speed_Low * .97f);
            assert(with_field.Speed_Average >= traces_only.Speed_Average * .98f); // bare rooms: within 1.5%
        }
    }
    // r12.9.34 side flip per packet in the open (a 6000-wide room): the path turns into random S-turns at the same speed
    {
        Map_Field_Geometry geometry = Room(3000.f);
        Map_Field field; assert(Map_Field_Build(geometry, field));
        Adaptive_Circle_Input start;
        start.Air_Accelerate = 1000.f; start.Interval = .01f; start.Friction = 1.f; start.Grounded = true;
        start.Origin[2] = .03125f; start.Velocity[0] = 1000.f;
        const Flight steady = Fly(field, start, true, 1000), flipped = Fly(field, start, true, 1000, 18.f, 5);
        std::printf("open room side flip: average speed %.0f -> %.0f, lowest %.0f -> %.0f, reversals %d -> %d, wall ticks %d -> %d\n",
            steady.Speed_Average, flipped.Speed_Average, steady.Speed_Low, flipped.Speed_Low,
            steady.Reversals, flipped.Reversals, steady.Wall_Ticks, flipped.Wall_Ticks);
        std::fflush(stdout);
        assert(steady.Reversals == 0 && flipped.Reversals >= 60); // about half of 200 packets flip: 96
        assert(flipped.Wall_Ticks == 0 && flipped.Speed_Average >= steady.Speed_Average * .99f);
    }
    // Cluttered rooms: seeded pillars (300 tall) and crates (40 and 64 tall). Three steerings: the old one (hull traces,
    // no duck), with the climb (in-air duck), and with the climb and the map field.
    {
        unsigned seed = 12345u;
        auto next = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; };
        double old_sum = 0., base_sum = 0., field_sum = 0., flip_sum = 0.; int old_walls = 0, base_walls = 0, field_walls = 0, flip_walls = 0, base_reversals = 0, flip_reversals = 0;
        for (int room = 0; room < 12; ++room)
        {
            const float half = 500.f + next() * 500.f;
            Map_Field_Geometry geometry = Room(half);
            const int pieces = 4 + static_cast<int>(next() * 6.f);
            for (int piece = 0; piece < pieces; ++piece)
            {
                const float x = (next() * 2.f - 1.f) * half * .8f, y = (next() * 2.f - 1.f) * half * .8f;
                const float w = 32.f + next() * 160.f, d = 32.f + next() * 160.f;
                const float kind = next();
                const float h = kind < .4f ? 300.f : kind < .7f ? 64.f : 40.f;
                if (std::fabs(x + half * .3f) < w + 60.f && std::fabs(y + half * .3f) < d + 60.f) continue; // keep the start clear
                Add_Box(geometry, x - w, y - d, 0.f, x + w, y + d, h);
            }
            Map_Field field; assert(Map_Field_Build(geometry, field));
            Adaptive_Circle_Input start;
            start.Air_Accelerate = 1000.f; start.Interval = .01f; start.Friction = 1.f; start.Grounded = true;
            start.Origin[0] = -half * .3f; start.Origin[1] = -half * .3f; start.Origin[2] = .03125f;
            const float speed = 700.f + next() * 700.f, heading = next() * 6.2831853f;
            start.Velocity[0] = speed * std::cos(heading); start.Velocity[1] = speed * std::sin(heading);
            const Flight o = Fly(field, start, false, 1000, 0.f), a = Fly(field, start, false, 1000), b = Fly(field, start, true, 1000);
            const Flight f = Fly(field, start, true, 1000, 18.f, 5);
            std::printf("  side flip per 5-command packet: average speed %.0f -> %.0f, lowest %.0f -> %.0f, wall ticks %d -> %d\n",
                b.Speed_Average, f.Speed_Average, b.Speed_Low, f.Speed_Low, b.Wall_Ticks, f.Wall_Ticks);
            flip_sum += f.Speed_Average; flip_walls += f.Wall_Ticks; base_reversals += b.Reversals; flip_reversals += f.Reversals;
            std::printf("clutter %d (%.0f wide, %d pieces, %.0f u/s): average speed %.0f / %.0f / %.0f, lowest %.0f / %.0f / %.0f, wall ticks %d / %d / %d\n",
                room, half * 2.f, pieces, speed, o.Speed_Average, a.Speed_Average, b.Speed_Average,
                o.Speed_Low, a.Speed_Low, b.Speed_Low, o.Wall_Ticks, a.Wall_Ticks, b.Wall_Ticks);
            std::fflush(stdout);
            old_sum += o.Speed_Average; base_sum += a.Speed_Average; field_sum += b.Speed_Average;
            old_walls += o.Wall_Ticks; base_walls += a.Wall_Ticks; field_walls += b.Wall_Ticks;
            assert(b.Wall_Ticks == 0);
        }
        std::printf("clutter total (old / climb / climb + map field): average speed %.0f / %.0f / %.0f, wall ticks %d / %d / %d\n",
            old_sum / 12., base_sum / 12., field_sum / 12., old_walls, base_walls, field_walls);
        assert(field_walls == 0 && base_walls <= old_walls);
        assert(field_sum > base_sum * 1.03 && base_sum >= old_sum); // 1137 -> 1190
        std::printf("clutter total with side flip per packet: average speed %.0f, wall ticks %d, side reversals %d -> %d\n",
            flip_sum / 12., flip_walls, base_reversals, flip_reversals);
        std::fflush(stdout);
        // r12.9.34: random S-turns (many more reversals) at no real cost in speed and no wall contact
        assert(flip_walls == 0 && flip_sum >= field_sum * .98);
    }
    std::puts("Circle map field: decoder, hull grid, far forecast landings, ceilings, duck climb and room flights passed");
    return 0;
}
