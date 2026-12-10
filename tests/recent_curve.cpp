#include "../src/prediction/Recent_Curve.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
#include <iomanip>
#include <chrono>
int main(int argc, char** argv)
{
    if (argc == 3)
    {
        std::ifstream input(argv[1]); std::ofstream output(argv[2]);
        output << std::setprecision(9);
        int id, n, fit; float lead, vx, vy, turn, bx, by, tx, ty, interval;
        while (input >> id >> n >> lead >> vx >> vy >> turn >> fit >> bx >> by >> tx >> ty >> interval)
        {
            Recent_Curve curve;
            Motion_Arc reference;
            float previous_real = 0.f;
            for (int i = 0; i < n; ++i)
            {
                float sim, real, x, y; int ground;
                input >> sim >> real >> x >> y >> ground;
                if (i && (real < previous_real || real - previous_real > .32f)) curve.Reset();
                const float p[3] = {x, y, 0.f}; curve.Add(p, sim, ground != 0); previous_real = real;
                if (fit >= 5 && fit <= 8 && i >= n - fit) reference.Add(p, sim);
            }
            reference.Prepare();
            const float speed = std::hypot(vx, vy);
            const bool reconstructed = reference.Ready && std::fabs(reference.Turn - turn) < .1f
                && std::fabs(std::hypot(reference.Velocity[0], reference.Velocity[1]) - speed) < speed * .05f;
            if (reconstructed) { vx = reference.Velocity[0]; vy = reference.Velocity[1]; turn = reference.Turn; }
            const auto before = Recent_Curve::Curve{vx, vy, turn}; float v[3] = {vx, vy, 0.f};
            const bool applied = curve.Select(v, turn, interval, 1000.f);
            float old_point[2] = {0.f, 0.f}, new_point[2] = {0.f, 0.f};
            if (curve.Count)
            {
                Recent_Curve::Project(curve.History[curve.Count - 1], before, lead, old_point);
                Recent_Curve::Project(curve.History[curve.Count - 1], {v[0], v[1], turn}, lead, new_point);
            }
            const float nx = applied ? bx + new_point[0] - old_point[0] : bx;
            const float ny = applied ? by + new_point[1] - old_point[1] : by;
            output << id << ' ' << applied << ' ' << std::hypot(bx - tx, by - ty) << ' ' << std::hypot(nx - tx, ny - ty)
                << ' ' << curve.Checks << ' ' << curve.Legacy_Error << ' ' << curve.Recent_Error << ' ' << reconstructed << '\n';
        }
        return input.eof() && output.good() ? 0 : 1;
    }
    Recent_Curve curve;
    for (int i = 0; i < 16; ++i)
    {
        const float angle = i * .1f, p[3] = {300.f * std::cos(angle), 300.f * std::sin(angle), 0.f};
        curve.Add(p, 5.f + i * .03f, false);
    }
    Recent_Curve::Curve fitted;
    assert(curve.Fit_Recent(curve.Count - 1, fitted));
    assert(std::fabs(fitted.Turn - .1f / .03f) < .001f);
    assert(std::fabs(std::hypot(fitted.X, fitted.Y) - 1000.f) < .2f);
    float point[2]; Recent_Curve::Project(curve.History[curve.Count - 1], fitted, .12f, point);
    assert(std::hypot(point[0] - 300.f * std::cos(1.9f), point[1] - 300.f * std::sin(1.9f)) < .1f);
    curve.Prepare(); assert(!curve.Ready); // a clean longer arc must not be replaced for rounding noise
    const int count = curve.Count; const float duplicate[3] = {curve.History[count-1].X,curve.History[count-1].Y,0.f};
    curve.Add(duplicate, curve.History[count-1].Time, false); assert(curve.Count == count);
    curve.Add(duplicate, 7.f, true); assert(curve.Count == 1 && !curve.Ready);
    float invalid[3] = {__builtin_nanf(""), 0.f, 0.f}; curve.Add(invalid, 7.1f, false); assert(curve.Count == 0);
    Recent_Curve changing;
    float position[3] = {0.f,0.f,0.f}; double heading = 0.;
    for (int i = 0; i < 24; ++i)
    {
        if (i)
        {
            const double turn = 1.5 + 4. * (i * .03 - .015);
            position[0] += static_cast<float>(1000. * std::cos(heading + turn * .015) * .03);
            position[1] += static_cast<float>(1000. * std::sin(heading + turn * .015) * .03);
            heading += turn * .03;
        }
        changing.Add(position,10.f+i*.03f,false);
    }
    changing.Prepare(); assert(changing.Ready && changing.Checks >= 4 && changing.Wins * 3 >= changing.Checks * 2);
    Recent_Curve::Curve old;
    assert(changing.Fit_Legacy(changing.Count-1,old));
    float velocity[3] = {old.X,old.Y,42.f}; float turn=old.Turn;
    assert(changing.Select(velocity,turn,.01f,1000.f) && velocity[2]==42.f);
    const auto before=changing; changing.Prepare(); assert(changing.Candidate.Turn==before.Candidate.Turn && changing.Checks==before.Checks);
    float bad_turn = __builtin_nanf(""); const float unchanged_x = velocity[0];
    assert(!changing.Select(velocity,bad_turn,.01f,1000.f) && velocity[0] == unchanged_x);
    double total_ms = 0., maximum_ms = 0.;
    for (int i = 0; i < 1000; ++i)
    {
        auto sample = changing; sample.Dirty = true;
        const auto start = std::chrono::steady_clock::now(); sample.Prepare();
        const double ms = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        total_ms += ms; maximum_ms = (std::max)(maximum_ms,ms);
    }
    std::printf("Curve preparation: avg %.4f max %.4f ms over 1000 dirty observations; warm calls cached.\n",total_ms/1000.,maximum_ms);
    std::puts("Recent curve passed: endpoint tangent, analytical projection, clean-arc fallback, duplicates and discontinuities.");
    return 0;
}
