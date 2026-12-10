#pragma once
#include "Motion_Window.hpp"
#include "../aim/Boost_Combat_Policy.hpp"

// A short endpoint curve is useful only after it predicts already observed
// positions better than the existing longer arc. No shot outcome or future
// update is used when choosing a forecast. Same rules for every target.
struct Recent_Curve
{
    struct Point { float X = 0.f, Y = 0.f, Time = 0.f; bool Ground = false; };
    struct Curve { float X = 0.f, Y = 0.f, Turn = 0.f; };
    Point History[16]{};
    int Count = 0, Checks = 0, Wins = 0;
    bool Dirty = false, Ready = false;
    float Recent_Error = 0.f, Legacy_Error = 0.f, Recent_Max = 0.f, Legacy_Max = 0.f;
    Curve Candidate{};
    void Reset() { Count = Checks = Wins = 0; Dirty = Ready = false; Recent_Error = Legacy_Error = Recent_Max = Legacy_Max = 0.f; }
    void Add(const float* position, float time, bool ground)
    {
        if (!Combat_Angle_Finite(time) || !Combat_Angle_Finite(position[0]) || !Combat_Angle_Finite(position[1]))
        { Reset(); return; }
        if (Count)
        {
            const auto& last = History[Count - 1];
            const float dt = time - last.Time, distance = std::hypot(position[0] - last.X, position[1] - last.Y);
            if (dt == 0.f && distance < .01f) return;
            if (dt < .005f || dt > .55f || distance < .1f || distance > 512.f || ground != last.Ground) Reset();
            else if (Count >= 2)
            {
                const auto& before = History[Count - 2];
                const float ax = last.X - before.X, ay = last.Y - before.Y;
                if (ax * (position[0] - last.X) + ay * (position[1] - last.Y)
                    < .7f * std::hypot(ax, ay) * distance) Reset();
            }
        }
        if (Count == 16)
        {
            for (int i = 1; i < Count; ++i) History[i - 1] = History[i];
            --Count;
        }
        History[Count++] = {position[0], position[1], time, ground}; Dirty = true; Ready = false;
    }
    static void Project(const Point& origin, const Curve& curve, float time, float* point)
    {
        const double angle = static_cast<double>(curve.Turn) * time;
        if (std::fabs(curve.Turn) < .0001f)
        { point[0] = origin.X + curve.X * time; point[1] = origin.Y + curve.Y * time; return; }
        const double sine = std::sin(angle), cosine = std::cos(angle);
        point[0] = static_cast<float>(origin.X + (curve.X * sine + curve.Y * (cosine - 1.)) / curve.Turn);
        point[1] = static_cast<float>(origin.Y + (curve.Y * sine + curve.X * (1. - cosine)) / curve.Turn);
    }
    bool Fit_Recent(int end, Curve& out) const
    {
        if (end < 2) return false;
        const auto& a = History[end - 2]; const auto& b = History[end - 1]; const auto& c = History[end];
        const double dt1 = b.Time - a.Time, dt2 = c.Time - b.Time;
        if (dt1 < .005 || dt2 < .005 || dt1 > .55 || dt2 > .55 || c.Time - a.Time > .65) return false;
        const double ax = a.X - c.X, ay = a.Y - c.Y, bx = b.X - c.X, by = b.Y - c.Y;
        const double det = 2. * (ax * by - ay * bx);
        const double aa = ax * ax + ay * ay, bb = bx * bx + by * by;
        if (std::fabs(det) < .0001 * (aa + bb)) return false;
        const double cx = (aa * by - bb * ay) / det, cy = (ax * bb - bx * aa) / det;
        const double radius = std::hypot(cx, cy);
        if (radius < 32. || radius > 4096.) return false;
        const double x1 = ax - cx, y1 = ay - cy, x2 = bx - cx, y2 = by - cy;
        const double d1 = std::atan2(x1 * y2 - y1 * x2, x1 * x2 + y1 * y2);
        const double d2 = std::atan2(x2 * -cy - y2 * -cx, x2 * -cx + y2 * -cy);
        if (d1 * d2 <= 0. || std::fabs(d1) > .9 || std::fabs(d2) > .9
            || std::fabs(d1 + d2) < .08 || std::fabs(d1 + d2) > 2.8) return false;
        // Fit phase against actual simulation intervals, not packet arrival time.
        const double times[3] = {-dt1 - dt2, -dt2, 0.};
        const double phase[3] = {0., d1, d1 + d2};
        const double mt = (times[0] + times[1]) / 3., mp = (phase[1] + phase[2]) / 3.;
        double tt = 0., tp = 0.;
        for (int i = 0; i < 3; ++i) { tt += (times[i] - mt) * (times[i] - mt); tp += (times[i] - mt) * (phase[i] - mp); }
        if (tt <= .000001) return false;
        const double turn = tp / tt, speed = std::fabs(turn) * radius;
        if (speed < 100. || speed > 3500. || std::fabs(turn) > 6.) return false;
        out = {static_cast<float>(cy * turn), static_cast<float>(-cx * turn), static_cast<float>(turn)};
        return Combat_Angle_Finite(out.X) && Combat_Angle_Finite(out.Y) && Combat_Angle_Finite(out.Turn);
    }
    bool Fit_Legacy(int end, Curve& out) const
    {
        Motion_Arc arc;
        for (int i = (std::max)(0, end - 7); i <= end; ++i)
        {
            const float p[3] = {History[i].X, History[i].Y, 0.f}; arc.Add(p, History[i].Time);
        }
        arc.Prepare();
        if (!arc.Ready) return false;
        out = {arc.Velocity[0], arc.Velocity[1], arc.Turn}; return true;
    }
    void Prepare()
    {
        if (!Dirty) return;
        Dirty = false; Ready = false; Checks = Wins = 0; Recent_Error = Legacy_Error = Recent_Max = Legacy_Max = 0.f;
        if (Count < 8 || !Fit_Recent(Count - 1, Candidate)) return;
        // Nine bounded out-of-sample forecasts, all ending on positions which
        // have already arrived. The fitted prefix never includes its target.
        for (int target = Count - 1; target >= (std::max)(0, Count - 3); --target)
            for (int gap = 2; gap <= 4; ++gap)
            {
                const int end = target - gap;
                if (end < 4) continue;
                const float dt = History[target].Time - History[end].Time;
                if (dt < .04f || dt > .3f) continue;
                Curve recent, legacy;
                if (!Fit_Recent(end, recent) || !Fit_Legacy(end, legacy)) continue;
                float a[2], b[2]; Project(History[end], recent, dt, a); Project(History[end], legacy, dt, b);
                const float recent_error = std::hypot(a[0] - History[target].X, a[1] - History[target].Y);
                const float legacy_error = std::hypot(b[0] - History[target].X, b[1] - History[target].Y);
                Recent_Error += recent_error; Legacy_Error += legacy_error;
                Recent_Max = (std::max)(Recent_Max, recent_error); Legacy_Max = (std::max)(Legacy_Max, legacy_error);
                Wins += recent_error < legacy_error; ++Checks;
            }
        if (Checks < 4) return;
        Recent_Error /= Checks; Legacy_Error /= Checks;
        Ready = Recent_Error + 1.f < Legacy_Error * .9f;
    }
    bool Select(float* velocity, float& turn, float interval, float acceleration)
    {
        if (!Combat_Angle_Finite(velocity[0]) || !Combat_Angle_Finite(velocity[1]) || !Combat_Angle_Finite(turn)
            || !Combat_Angle_Finite(interval) || interval <= 0.f || interval > .05f
            || !Combat_Angle_Finite(acceleration) || acceleration < 0.f) return false;
        Prepare();
        if (!Ready) return false;
        const float speed = std::hypot(velocity[0], velocity[1]);
        const float candidate_speed = std::hypot(Candidate.X, Candidate.Y);
        const float limit = Boost_Combat_Policy::Turn_Rate_Limit(candidate_speed, interval, acceleration);
        if (speed < 100.f || candidate_speed < speed * .8f || candidate_speed > speed * 1.2f
            || Candidate.Turn * turn <= 0.f || std::fabs(Candidate.Turn) > limit
            || std::fabs(Candidate.Turn - turn) > limit * .25f
            || Candidate.X * velocity[0] + Candidate.Y * velocity[1] < .94f * candidate_speed * speed) return false;
        velocity[0] = Candidate.X; velocity[1] = Candidate.Y; turn = Candidate.Turn;
        return true; // Vertical motion, gravity and collision simulation remain with the caller.
    }
};
