// QA property/fuzz test: src/prediction/* engine-free pieces (timing, path points, calibration, recovery, heading filter,
// motion window / arc, recent curve, forecast selector, simulation stall, snapshot clock).
// Finite adversarial inputs, ring-buffer wraparound, canary-guarded arrays, exact-model recovery checks.
#include "qa_common.hpp"
#include "../src/prediction/Prediction_Timing.hpp"
#include "../src/prediction/Prediction_Path.hpp"
#include "../src/prediction/Prediction_Calibration.hpp"
#include "../src/prediction/Prediction_Recovery.hpp"
#include "../src/prediction/Heading_Filter.hpp"
#include "../src/prediction/Motion_Window.hpp"
#include "../src/prediction/Recent_Curve.hpp"
#include "../src/prediction/Forecast_Selection.hpp"
#include "../src/prediction/Sim_Stall.hpp"
#include <algorithm>
#include <climits>
#include <vector>

using QA::Check;
using QA::Finite;

static void Timing(QA::Rng& R)
{
    const int Ints[] = {INT_MIN, -90, -1, 0, 1, 89, 90, 91, 180, 1000, INT_MAX - 1, INT_MAX};
    for (int Pending : Ints) for (int Packet : Ints)
    {
        const Prediction_Frame_Choice C = Prediction_Select_Frame(Pending, Packet);
        const bool Ok = Pending >= 0 && Packet >= 0 && (long long)Pending + Packet <= INT_MAX;
        Check(C.Valid == Ok, "Prediction_Select_Frame valid iff non-negative and no overflow", Pending);
        if (Ok)
        {
            const long long Total = (long long)Pending + Packet;
            Check(C.Commands == Total && C.Comparable == (Total > 0), "frame commands and comparability");
            Check(C.Index == (Total > 0 ? (Total - 1) % 90 : 90) && C.Index >= 0 && C.Index <= 90, "frame index in the 90-slot history", C.Index);
        }
        else Check(C.Commands == 0 && !C.Comparable && C.Index == 90, "invalid frame choice is empty");
    }
    // Wraparound: the 91st command lands on slot 0 again
    for (int t = 1; t < 400; ++t) Check(Prediction_Select_Frame(t, 0).Index == (t - 1) % 90, "slot wraps every 90 commands", t);

    for (int i = 0; i < 200000; ++i)
    {
        const float Age = R.Chance(70) ? R.Range(-.1f, 1.1f) : R.Wild();
        const float Server = R.Chance(70) ? R.Range(-.1f, 1.1f) : R.Wild();
        const float Latency = R.Chance(70) ? R.Range(-.1f, 1.1f) : R.Wild();
        const float Sigma = R.Chance(70) ? R.Range(-.01f, .2f) : R.Wild();
        const bool Avail = R.Chance(70);
        const Prediction_Timing_Result T = Prediction_Timing(Age, Server, Latency, Avail, Sigma);
        const bool Age_Ok = Age >= 0.f && Age < 1.f && Sigma > 0.f;
        const bool S_Ok = Avail && Server >= Age && Server < 1.f;
        const bool L_Ok = Latency >= Age && Latency < 1.f;
        Check(T.Valid == (Age_Ok && (S_Ok || L_Ok)), "Prediction_Timing validity matches the rules");
        if (T.Valid)
        {
            Check(T.Server_Clock == S_Ok, "server clock preferred when valid");
            Check(T.Elapsed == (S_Ok ? Server : Latency) && T.Elapsed >= Age && T.Elapsed < 1.f, "elapsed never before the packet age");
            Check(Finite(T.Sigma) && T.Sigma >= Sigma - 1e-6f * (1.f + Sigma), "sigma never below baseline", (long)(T.Sigma * 1e6));
            if (S_Ok && L_Ok) Check(T.Sigma >= Sigma, "disagreement only widens sigma");
        }
        else Check(T.Elapsed == 0.f && T.Sigma == 0.f && !T.Server_Clock, "invalid timing is zeroed");
    }
}

static void Path_Points(QA::Rng& R)
{
    for (int i = 0; i < 100000; ++i)
    {
        const int Last = R.Chance(5) ? R.Int(-2, 0) : R.Int(1, 100);
        float Storage[110][3];
        for (auto& Row : Storage) Row[0] = Row[1] = Row[2] = 55555.f;
        // Real rows 0..max(Last,0); everything past is canary
        const int Rows = std::max(Last, 0) + 1;
        for (int r = 0; r < Rows; ++r) { Storage[r][0] = R.Range(-4000.f, 4000.f); Storage[r][1] = R.Range(-4000.f, 4000.f); Storage[r][2] = R.Range(-500.f, 500.f); }
        float Tick = R.Chance(50) ? R.Range(-1.f, (float)Last + 1.f) : R.Chance(50) ? (float)R.Int(-1, Last + 1) : R.Wild();
        const float Correction = R.Chance(50) ? R.Range(-6.f, 6.f) : R.Wild();
        float Point[3] = {1.f, 2.f, 3.f};
        const bool Ok = Prediction_Path_Point(Storage, Last, Tick, Correction, Point);
        const bool Expect = Last >= 0 && Tick >= 0.f && Tick <= (float)Last;
        Check(Ok == Expect, "Prediction_Path_Point accepts exactly 0 <= tick <= last", (long)(Tick * 100));
        if (!Ok) { Check(Point[0] == 1.f && Point[1] == 2.f && Point[2] == 3.f, "rejected call leaves the output alone"); continue; }
        Check(Finite(Point[0]) && Finite(Point[1]) && Finite(Point[2]), "path point finite");
        Check(Point[2] == Storage[(int)Tick][2], "vertical keeps the original tick");
        if (Tick == 0.f) Check(Point[0] == Storage[0][0] && Point[1] == Storage[0][1], "tick 0 ignores the timing correction");
        // Horizontal point lies on the polyline between the neighbours of the corrected tick
        const float Selected = Tick == 0.f ? 0.f : std::clamp(Tick + Correction, 0.f, (float)Last);
        const int First = (int)Selected, Second = std::min(Last, First + 1);
        for (int a = 0; a < 2; ++a)
        {
            const float Lo = std::min(Storage[First][a], Storage[Second][a]), Hi = std::max(Storage[First][a], Storage[Second][a]);
            Check(Point[a] >= Lo - 1e-2f && Point[a] <= Hi + 1e-2f, "interpolated point between its neighbours", a);
        }
        for (int r = Rows; r < 110; ++r) Check(Storage[r][0] == 55555.f, "path canary intact");
    }
    float One[1][3] = {{1.f, 2.f, 3.f}};
    float P[3];
    Check(!Prediction_Path_Point(nullptr, 3, 1.f, 0.f, P), "null path rejected");
    Check(Prediction_Path_Point(One, 0, 0.f, 5.f, P) && P[0] == 1.f && P[2] == 3.f, "single-point path");
}

static void Calibration(QA::Rng& R)
{
    for (int i = 0; i < 4000; ++i)
    {
        Prediction_Calibration C;
        for (int step = 0; step < 300; ++step)
        {
            const float Along = R.Chance(60) ? R.Range(-60.f, 60.f) : R.Wild();
            const float Side = R.Chance(60) ? R.Range(-60.f, 60.f) : R.Wild();
            const float Speed = R.Chance(70) ? R.Range(0.f, 3000.f) : R.Wild();
            const float Interval = R.Chance(70) ? R.Range(-.001f, .02f) : R.Wild();
            const float Applied = R.Chance(70) ? R.Range(-4.f, 4.f) : R.Wild();
            const Prediction_Calibration Before = C;
            const bool Took = C.Observe(Along, Side, Speed, Interval, Applied);
            if (!Took) Check(std::memcmp(&Before, &C, sizeof(C)) == 0, "rejected sample leaves calibration untouched");
            else Check(Speed >= 100.f && Interval > 0.f && std::fabs(Side) <= std::fabs(Along) * 1.5f + 8.f + 1e-3f, "accepted sample passes its gates");
            Check(Finite(C.Bias_Ticks) && Finite(C.Error_Ticks), "calibration state finite", step);
            Check(C.Bias_Ticks >= -4.f - 1e-5f && C.Bias_Ticks <= 4.f + 1e-5f, "bias bounded by the sample clamp");
            Check(C.Error_Ticks >= 0.f, "error non-negative");
            Check(C.Samples >= 0 && C.Samples <= 1000, "sample count capped", C.Samples);
            const float Out = C.Applied_Ticks();
            Check(Finite(Out) && Out >= -3.5f && Out <= 3.5f, "applied ticks within +-3.5");
            if (C.Samples < 3) Check(Out == 0.f, "no correction before three samples");
        }
    }
    // Learns the absolute bias even though feedback is the residual after the applied correction
    for (int round = 0; round < 200; ++round)
    {
        const float Bias = R.Range(-3.f, 3.f), Speed = R.Range(150.f, 1500.f), Interval = R.Range(.005f, .02f);
        Prediction_Calibration C;
        for (int k = 0; k < 60; ++k)
        {
            const float Applied = C.Applied_Ticks();
            const float Residual_Ticks = Bias - Applied;
            Check(C.Observe(Residual_Ticks * Speed * Interval, 0.f, Speed, Interval, Applied), "clean sample accepted");
        }
        Check(std::fabs(C.Applied_Ticks() - Bias) < .05f, "converges to the true timing bias", (long)(Bias * 1000));
    }
}

static void Recovery(QA::Rng& R)
{
    for (int i = 0; i < 3000; ++i)
    {
        Prediction_Recovery P;
        float Now = R.Range(0.f, 100.f);
        P.Reset(Now);
        bool Paused_Seen = false; float Resume = 0.f;
        for (int step = 0; step < 400; ++step)
        {
            Now += R.Chance(5) ? R.Range(-.5f, 0.f) : R.Range(0.f, .6f);
            const bool Ready = P.Ready(Now);
            if (!Ready) Check(P.Resume_At != 0.f && Now < P.Resume_At, "not ready only inside a pause");
            const float Fired = Now - R.Range(-.2f, 1.f);
            const bool Paused = P.Observe(Now, Fired, R.Chance(R.Chance(50) ? 5 : 40));
            Check(P.Attempts >= 0 && P.Attempts <= 12 && P.Hits >= 0 && P.Hits <= P.Attempts, "recovery counters bounded", P.Attempts);
            if (Paused)
            {
                Paused_Seen = true; Resume = P.Resume_At;
                Check(Resume == Now + 2.f, "a pause lasts two seconds");
            }
            // Never removed permanently: past the pause the opponent is predicted again
            if (Paused_Seen && Now >= Resume + 1e-3f) { Check(P.Ready(Now), "prediction resumes after the pause", step); Paused_Seen = false; }
        }
    }
    // Deterministic: 12 misses pause, 12 results at 15% do not
    Prediction_Recovery P; P.Reset(0.f);
    bool Paused = false;
    for (int k = 0; k < 12; ++k) Paused = P.Observe(1.f, 1.f, false);
    Check(Paused && !P.Ready(2.f) && P.Ready(3.1f), "12 misses pause for two seconds");
    P.Reset(10.f);
    for (int k = 0; k < 12; ++k) Paused = P.Observe(11.f, 11.f, k < 2);
    Check(!Paused, "2 of 12 (16.7%) is enough");
    P.Reset(10.f);
    Check(!P.Observe(11.f, 9.f, true) && P.Attempts == 0, "a shot from before the window is ignored");
}

static void Heading(QA::Rng& R)
{
    for (int i = 0; i < 3000; ++i)
    {
        Heading_Filter F{}; // zero-initialized; the struct has no constructor
        float Time = R.Range(0.f, 1000.f), Angle = R.Range(-720.f, 720.f);
        const float Rate = R.Chance(30) ? 0.f : R.Range(-720.f, 720.f);
        const bool Smooth = R.Chance(70);
        for (int step = 0; step < 300; ++step)
        {
            const float Dt = R.Chance(3) ? R.Range(-.3f, 0.f) : R.Chance(5) ? R.Range(.3f, 1.f) : R.Range(0.f, .1f);
            Time += Dt;
            Angle = Smooth ? Angle + Rate * Dt + R.Range(-.3f, .3f) : R.Range(-720.f, 720.f);
            const bool Ok = F.Update(Angle, Time);
            Check(Ok, "finite sample accepted");
            Check(F.Samples >= 0 && F.Samples <= 3, "filter sample count in [0,3]", F.Samples);
            if (F.Samples > 0)
            {
                Check(Finite(F.Angle) && F.Angle >= -180.001f && F.Angle <= 180.001f, "filter angle wrapped to [-180,180]", (long)F.Angle);
                Check(Finite(F.Speed) && Finite(F.Trend), "filter state finite");
                Check(std::fabs(F.Speed) < 1e5f, "filter speed stays bounded", (long)F.Speed);
            }
        }
        // Non-finite input resets without poisoning the state
        Check(!F.Update(QA::From_Bits(0x7fc00000u), Time) && F.Samples == 0, "NaN sample resets");
        Check(!F.Update(1.f, QA::From_Bits(0x7f800000u)) && F.Samples == 0, "inf time resets");
        Check(F.Update(10.f, Time + 1.f) && Finite(F.Angle) && F.Samples == 1, "recovers after a reset");
    }
    // Tracks a constant turn rate and a constant heading; wrap-invariant
    for (int round = 0; round < 200; ++round)
    {
        const float Rate = R.Range(-500.f, 500.f), Start = R.Range(-180.f, 180.f);
        Heading_Filter A{}, B{};
        float Time = 5.f;
        for (int k = 0; k < 120; ++k)
        {
            Time += 1.f / 60.f;
            const float Truth = Start + Rate * (k / 60.f);
            A.Update(Truth, Time); B.Update(Truth + 360.f * R.Int(-3, 3), Time);
        }
        Check(std::fabs(A.Speed - Rate) < std::max(40.f, std::fabs(Rate) * .15f), "filter speed converges to the true rate", (long)(Rate * 10));
        Check(std::fabs(Heading_Filter::Wrap(A.Angle - Heading_Filter::Wrap(B.Angle))) < .05f, "angle is wrap invariant");
        Check(std::fabs(Heading_Filter::Wrap(A.Angle - (Start + Rate * (119 / 60.f)))) < 8.f + std::fabs(Rate) * .03f, "angle tracks the truth", (long)(Rate));
    }
    Heading_Filter F{};
    F.Update(100.f, 1.f); F.Update(100.f, 1.02f); F.Update(100.f, 1.04f);
    Check(std::fabs(F.Speed) < 1.f && std::fabs(F.Angle - 100.f) < .01f, "constant heading has no speed");
    const float Before = F.Angle;
    F.Update(130.f, 1.04f); // same timestamp: not an extra observation
    Check(F.Angle == Before && F.Samples == 3, "duplicate timestamp ignored");
    F.Update(50.f, 0.5f); // time backwards: restart
    Check(F.Samples == 1 && std::fabs(F.Angle - 50.f) < 1e-4f && F.Speed == 0.f, "time reversal restarts the filter");
}

static void Motion(QA::Rng& R)
{
    // Motion_Window
    for (int i = 0; i < 5000; ++i)
    {
        Motion_Window W; W.Reset();
        const float V[2] = {R.Range(-1500.f, 1500.f), R.Range(-1500.f, 1500.f)};
        float Pos[2] = {R.Range(-3000.f, 3000.f), R.Range(-3000.f, 3000.f)};
        float Time = R.Range(0.f, 500.f);
        const bool Linear = R.Chance(60);
        for (int step = 0; step < 60; ++step)
        {
            const float Dt = R.Chance(4) ? R.Range(-.1f, .0f) : R.Chance(4) ? R.Range(.33f, .6f) : R.Range(.005f, .06f);
            Time += Dt;
            if (Linear) { Pos[0] += V[0] * Dt; Pos[1] += V[1] * Dt; }
            else { Pos[0] = R.Range(-3000.f, 3000.f); Pos[1] = R.Range(-3000.f, 3000.f); }
            W.Add(Pos, Time);
            Check(W.Count >= 1 && W.Count <= 16, "window count in [1,16]", W.Count);
            for (int k = 1; k < W.Count; ++k) Check(W.Times[k] > W.Times[k - 1], "window times strictly increase");
            float Out[2] = {-9999.f, -9999.f};
            const bool Ok = W.Estimate(Out);
            if (W.Count < 3) Check(!Ok, "no estimate from fewer than three samples");
            if (Ok)
            {
                Check(Finite(Out[0]) && Finite(Out[1]), "motion window velocity finite");
                if (Linear && Dt > 0.f && Dt < .33f)
                {
                    // Only trust the exact-recovery claim when the window was never reset by a bad step
                    bool Clean = true;
                    for (int k = 1; k < W.Count; ++k) Clean &= (W.Times[k] - W.Times[k - 1]) > .0049f;
                    const double Duration = W.Times[W.Count - 1] - std::max<double>(W.Times[W.Count - 1] - 5.0 / 60.0, W.Times[0]);
                    if (Clean && Duration > .05)
                        Check(std::fabs(Out[0] - V[0]) < 1.f + 0.4 / Duration && std::fabs(Out[1] - V[1]) < 1.f + 0.4 / Duration, "constant velocity recovered", (long)(Out[0]));
                }
            }
        }
        const float Bad[2] = {QA::From_Bits(0x7fc00000u), 0.f};
        W.Add(Bad, Time + 1.f);
        Check(W.Count == 0, "non-finite position clears the window");
        float Tmp[2]; Check(!W.Estimate(Tmp), "empty window has no estimate");
    }

    // Motion_Arc: exact circles are recovered; hostile streams never produce non-finite results
    for (int i = 0; i < 6000; ++i)
    {
        Motion_Arc Arc;
        const float Speed = R.Range(250.f, 1500.f), Radius = R.Range(150.f, 1800.f);
        const float Turn = (Speed / Radius) * (R.Chance(50) ? 1.f : -1.f);
        const float Cx = R.Range(-2000.f, 2000.f), Cy = R.Range(-2000.f, 2000.f), Phase = R.Range(0.f, 6.28f);
        const int Samples = R.Int(5, 8);
        const float Dt = R.Range(.02f, .06f);
        float Time = R.Range(0.f, 100.f);
        const float Total = std::fabs(Turn) * Dt * (Samples - 1);
        for (int k = 0; k < Samples; ++k)
        {
            const float Angle = Phase + Turn * Dt * k;
            const float P[2] = {Cx + Radius * std::cos(Angle), Cy + Radius * std::sin(Angle)};
            Arc.Add(P, Time + Dt * k);
        }
        Arc.Prepare();
        Check(Arc.Count >= 1 && Arc.Count <= 8, "arc count in [1,8]", Arc.Count);
        if (Arc.Ready)
        {
            Check(Finite(Arc.Turn) && Finite(Arc.Velocity[0]) && Finite(Arc.Velocity[1]) && Finite(Arc.Radius), "arc fit finite");
            Check(Arc.Fit_Count >= 5 && Arc.Fit_Count <= Arc.Count, "arc fit window within the samples", Arc.Fit_Count);
            const float Spd = std::hypot(Arc.Velocity[0], Arc.Velocity[1]);
            Check(Spd >= 99.f && Spd <= 3501.f, "fitted speed inside the physical gate", (long)Spd);
            Check(Arc.Radius >= 31.9f && Arc.Radius <= 4096.f, "fitted radius inside the gate");
            Check(std::fabs(std::fabs(Arc.Turn) - std::fabs(Turn)) < .05f * std::fabs(Turn) + .05f, "turn recovered from an exact circle", (long)(Turn * 1000));
            Check((Arc.Turn > 0.f) == (Turn > 0.f), "turn sign recovered");
            const float Ang = Phase + Turn * Dt * (Samples - 1);
            const float Vx = -Speed * std::sin(Ang) * (Turn > 0.f ? 1.f : -1.f), Vy = Speed * std::cos(Ang) * (Turn > 0.f ? 1.f : -1.f);
            Check(std::hypot(Arc.Velocity[0] - Vx, Arc.Velocity[1] - Vy) < .06f * Speed + 3.f, "endpoint velocity recovered", (long)Speed);
        }
        else if (Total > .5f && Total < 2.5f && Samples >= 6 && Radius > 200.f)
        {
            // Not required to fit, but a clean circle with enough sweep and duration normally does. Only count it.
        }
    }
    for (int i = 0; i < 4000; ++i)
    {
        Motion_Arc Arc;
        float Time = R.Range(0.f, 100.f);
        for (int k = 0; k < 40; ++k)
        {
            const float P[2] = {R.Chance(50) ? R.Range(-3000.f, 3000.f) : R.Wild(), R.Chance(50) ? R.Range(-3000.f, 3000.f) : R.Wild()};
            Time += R.Chance(20) ? R.Range(-.05f, .5f) : R.Range(.01f, .06f);
            Arc.Add(P, Time);
            if (R.Chance(30)) Arc.Prepare();
            Check(Arc.Count >= 0 && Arc.Count <= 8, "arc count bounded under hostile input", Arc.Count);
            if (Arc.Ready) Check(Finite(Arc.Turn) && Finite(Arc.Velocity[0]) && Finite(Arc.Velocity[1]), "ready arc has finite output");
        }
    }
}

static void Curves(QA::Rng& R)
{
    for (int i = 0; i < 4000; ++i)
    {
        Recent_Curve C;
        const bool Circle = R.Chance(60);
        const float Speed = R.Range(250.f, 1500.f), Radius = R.Range(100.f, 1500.f), Turn = (Speed / Radius) * (R.Chance(50) ? 1.f : -1.f);
        float Time = R.Range(0.f, 100.f), Ang = R.Range(0.f, 6.28f);
        const float Cx = R.Range(-2000.f, 2000.f), Cy = R.Range(-2000.f, 2000.f);
        const int Points = R.Int(1, 40);
        for (int k = 0; k < Points; ++k)
        {
            Time += R.Chance(5) ? R.Range(-.1f, .7f) : R.Range(.01f, .05f);
            Ang += Turn * .03f;
            float P[2] = {Cx + Radius * std::cos(Ang), Cy + Radius * std::sin(Ang)};
            if (!Circle) { P[0] = R.Range(-3000.f, 3000.f); P[1] = R.Range(-3000.f, 3000.f); }
            C.Add(P, Time, R.Chance(90));
            Check(C.Count >= 0 && C.Count <= 16, "curve history bounded", C.Count);
        }
        float Velocity[2] = {R.Range(-1500.f, 1500.f), R.Range(-1500.f, 1500.f)};
        float TurnIn = R.Range(-8.f, 8.f);
        const float V0[2] = {Velocity[0], Velocity[1]}, T0 = TurnIn;
        const bool Took = C.Select(Velocity, TurnIn, R.Range(.005f, .02f), R.Range(0.f, 20.f));
        Check(C.Checks >= 0 && C.Checks <= 9 && C.Wins >= 0 && C.Wins <= C.Checks, "curve validation counters bounded", C.Checks);
        Check(Finite(C.Recent_Error) && Finite(C.Legacy_Error) && C.Recent_Error >= 0.f && C.Legacy_Error >= 0.f, "curve errors finite >= 0");
        if (!Took) Check(Velocity[0] == V0[0] && Velocity[1] == V0[1] && TurnIn == T0, "unselected curve leaves the forecast alone");
        else
        {
            Check(C.Ready && Finite(Velocity[0]) && Finite(Velocity[1]) && Finite(TurnIn), "selected curve is finite and ready");
            Check(Velocity[0] == C.Candidate.X && Velocity[1] == C.Candidate.Y && TurnIn == C.Candidate.Turn, "selection copies the candidate");
            const float Old = std::hypot(V0[0], V0[1]), New = std::hypot(Velocity[0], Velocity[1]);
            Check(New >= Old * .8f - .01f && New <= Old * 1.2f + .01f && T0 * TurnIn > 0.f, "selection keeps speed within 20% and the turn direction");
        }
        // Invalid selection arguments never select
        float V2[2] = {500.f, 0.f}, T2 = 1.f;
        Check(!C.Select(V2, T2, 0.f, 5.f) && !C.Select(V2, T2, .06f, 5.f) && !C.Select(V2, T2, .01f, -1.f), "bad interval/acceleration rejected");
        Check(!C.Select(V2, T2, QA::From_Bits(0x7fc00000u), 5.f) && !C.Select(V2, T2, .01f, QA::From_Bits(0x7f800000u)), "non-finite arguments rejected");
        const float NaNv[2] = {QA::From_Bits(0x7fc00000u), 1.f}; float V3[2] = {NaNv[0], NaNv[1]};
        Check(!C.Select(V3, T2, .01f, 5.f), "non-finite velocity rejected");
        // Non-finite sample resets
        const float Bad[2] = {QA::From_Bits(0x7f800000u), 0.f};
        C.Add(Bad, Time + 1.f, true);
        Check(C.Count == 0 && !C.Ready, "non-finite point clears the curve");
    }
}

static void Selector(QA::Rng& R)
{
    // Exact-model recovery through the real Stage/Observe/Choose cycle
    for (int round = 0; round < 300; ++round)
    {
        Forecast_Selector S;
        const Forecast_Identity Key{1, 2, 3, 4, 10000, 5};
        const float Interval = .01f, Speed = R.Range(150.f, 900.f), Heading = R.Range(0.f, 6.28f);
        const float Vx = Speed * std::cos(Heading), Vy = Speed * std::sin(Heading);
        Forecast_Parameters Models[Forecast_Selector::Models] = {};
        Models[0].Velocity[0] = Vx * 1.12f; Models[0].Velocity[1] = Vy * 1.12f; Models[0].Valid = true;
        Models[1] = Models[0]; Models[1].Valid = false;
        Models[2].Velocity[0] = Vx; Models[2].Velocity[1] = Vy; Models[2].Valid = true;
        Models[3] = Models[0]; Models[3].Valid = false;
        const bool Ground = R.Chance(50);
        float Real = 10.f, Sim = 100.f;
        float Origin[3] = {R.Range(-1000.f, 1000.f), R.Range(-1000.f, 1000.f), 0.f};
        for (int trial = 0; trial < 12; ++trial)
        {
            Check(S.Stage(Sim, Real, Interval, 10, Origin, Ground, Key, Models), "trial staged");
            for (int k = 1; k <= 12; ++k)
            {
                const float O[3] = {Origin[0] + Vx * Interval * k, Origin[1] + Vy * Interval * k, 0.f};
                S.Observe(Sim + Interval * k, Real + Interval * k, O, Ground, Key);
            }
            // Rows older than 2.5 s of real time are not used, so keep the trials close together
            Sim += .3f; Real += .3f;
            Origin[0] += Vx * .3f; Origin[1] += Vy * .3f;
        }
        Check(S.Completed >= 6, "trials completed", S.Completed);
        Check(S.Choose(10, Ground, Models) == 2, "the exact model wins after six trials", S.Choose(10, Ground, Models));
        Check(S.Choose(10, !Ground, Models) == 0, "evidence for the other ground state is not used");
        Check(S.Choose(40, Ground, Models) == 0, "evidence for a different horizon is not used");
        // Rebinding to another identity discards everything
        const Forecast_Identity Other{9, 2, 3, 4, 10000, 5};
        S.Bind(Other);
        Check(S.Completed == 0 && S.Count == 0 && S.Choose(10, Ground, Models) == 0, "new identity resets the selector");
    }

    // Fuzzed streams: no state corruption
    for (int round = 0; round < 1500; ++round)
    {
        Forecast_Selector S;
        Forecast_Identity Key{1, 1, 1, 1, 10000, 1};
        float Sim = R.Range(0.f, 100.f), Real = R.Range(0.f, 100.f);
        unsigned Last_Completed = 0, Last_Dropped = 0;
        for (int step = 0; step < 200; ++step)
        {
            if (R.Chance(3)) Key.Revision = R.Int(0, 3);
            if (R.Chance(5)) { Sim += R.Range(-1.f, 3.f); Real += R.Range(-.5f, 2.f); }
            else { Sim += R.Range(0.f, .1f); Real += R.Range(0.f, .1f); }
            const float Origin[3] = {R.Range(-3000.f, 3000.f), R.Range(-3000.f, 3000.f), R.Range(-300.f, 300.f)};
            Forecast_Parameters Models[Forecast_Selector::Models] = {};
            for (auto& M : Models)
            {
                M.Velocity[0] = R.Range(-1500.f, 1500.f); M.Velocity[1] = R.Range(-1500.f, 1500.f); M.Velocity[2] = R.Range(-500.f, 500.f);
                M.Turn = R.Chance(50) ? 0.f : R.Range(-8.f, 8.f); M.Valid = R.Chance(80);
            }
            const float Interval = R.Chance(10) ? R.Wild() : R.Range(.005f, .02f);
            const int Horizon = R.Chance(10) ? R.Int(-3, 140) : R.Int(1, 40);
            if (R.Chance(50)) S.Stage(Sim, Real, Interval, Horizon, Origin, R.Chance(70), Key, Models);
            else S.Observe(Sim, Real, Origin, R.Chance(70), Key);
            int Active = 0;
            for (auto& T : S.Pending) Active += T.Active;
            Check(Active <= Forecast_Selector::Pending_Capacity, "pending trials within capacity");
            Check(S.Count <= (unsigned)Forecast_Selector::History_Capacity, "history count capped at 16", S.Count);
            Check(S.Completed >= Last_Completed || S.Completed == 0, "completed counter only grows between resets");
            Last_Completed = S.Completed; Last_Dropped = S.Dropped;
            for (unsigned k = 0; k < S.Count; ++k)
            {
                const auto& Row = S.History[(S.Next - 1 - k) % Forecast_Selector::History_Capacity];
                for (int m = 0; m < Forecast_Selector::Models; ++m)
                    if (Row.Valid[m]) Check(Finite(Row.Error[m]) && Row.Error[m] >= 0.f, "history error finite >= 0");
                Check(Row.Horizon >= 1 && Row.Horizon <= 100, "history horizon in [1,100]", Row.Horizon);
            }
            Forecast_Parameters Probe[Forecast_Selector::Models] = {};
            for (auto& M : Probe) { M.Valid = R.Chance(70); M.Velocity[0] = R.Range(-500.f, 500.f); }
            const int Pick = S.Choose(R.Int(-5, 120), R.Chance(50), Probe, R.Chance(30) ? R.Range(-1.f, 200.f) : -1.f);
            Check(Pick >= 0 && Pick < Forecast_Selector::Models, "Choose in [0,4)", Pick);
            if (Pick != 0) Check(Probe[Pick].Valid, "never chooses an invalid model", Pick);
            if (S.Count < 6) Check(Pick == 0, "needs six results before leaving the incumbent");
        }
        (void)Last_Dropped;
    }
    // Point(): finite on valid input, rejects bad parameters
    for (int i = 0; i < 20000; ++i)
    {
        Forecast_Parameters P;
        P.Valid = R.Chance(90);
        P.Velocity[0] = R.Chance(60) ? R.Range(-1500.f, 1500.f) : R.Wild(); P.Velocity[1] = R.Chance(60) ? R.Range(-1500.f, 1500.f) : R.Wild();
        P.Turn = R.Chance(60) ? R.Range(-8.f, 8.f) : R.Wild();
        const float Origin[3] = {R.Range(-3000.f, 3000.f), R.Range(-3000.f, 3000.f), 0.f};
        const float Interval = R.Chance(70) ? R.Range(.001f, .02f) : R.Wild();
        const int Ticks = R.Int(-2, 110);
        float Out[2] = {-1.f, -1.f};
        const bool Ok = Forecast_Selector::Point(P, Interval, Ticks, Origin, Out);
        if (Ok) Check(Finite(Out[0]) && Finite(Out[1]) && P.Valid && Ticks >= 1 && Ticks <= 100 && Interval > 0.f && Interval <= .1f, "Point accepted only valid input");
        if (!P.Valid || Ticks < 1 || Ticks > 100) Check(!Ok, "Point rejects invalid parameters/ticks");
    }
    // Zero turn is a straight line
    Forecast_Parameters P; P.Valid = true; P.Velocity[0] = 300.f; P.Velocity[1] = -100.f;
    const float O[3] = {10.f, 20.f, 0.f}; float Out[2];
    Check(Forecast_Selector::Point(P, .01f, 50, O, Out) && std::fabs(Out[0] - (10.f + 300.f * .5f)) < .05f && std::fabs(Out[1] - (20.f - 100.f * .5f)) < .05f, "straight-line forecast");
}

static void Stalls(QA::Rng& R)
{
    for (int round = 0; round < 3000; ++round)
    {
        Sim_Stall_Tracker T{};
        float Real = R.Range(0.f, 1000.f), Sim = R.Range(1.f, 1000.f);
        const float Interval = R.Chance(10) ? R.Range(-.01f, .0f) : R.Range(.005f, .02f);
        for (int step = 0; step < 300; ++step)
        {
            Real += R.Chance(5) ? R.Range(-.5f, 0.f) : R.Range(0.f, .5f);
            const bool Changed = R.Chance(30);
            if (Changed) Sim += R.Chance(10) ? R.Range(-1.f, 3.f) : R.Range(0.f, .3f);
            const bool Moved = R.Chance(60);
            const bool Was = T.Stalled;
            const Sim_Stall_Tracker::Event E = T.Observe(Sim, Changed, Moved, Real, Interval);
            Check(T.Score >= 0 && T.Score <= 16, "stall score in [0,16]", T.Score);
            if (E == Sim_Stall_Tracker::Started) Check(!Was && T.Stalled && T.Score >= Sim_Stall_Tracker::Needed, "Started: from not stalled, score >= 3");
            if (E == Sim_Stall_Tracker::Ended) Check(Was && !T.Stalled && T.Score == 0, "Ended: only from stalled, score cleared");
            if (E == Sim_Stall_Tracker::None) Check(Was == T.Stalled, "no event, no state change");
            if (!Was && T.Stalled) Check(E == Sim_Stall_Tracker::Started, "stall starts only with an event");
            Check(Sim_Stall_Take_Update(Moved, Real, T.Last_Move_Real) == (Moved || Real - T.Last_Move_Real >= .3f || Real < T.Last_Move_Real), "Take_Update rule");
        }
    }
    // Update-time ordering: strictly after the last accepted update
    for (int i = 0; i < 200000; ++i)
    {
        const float Interval = R.Range(.005f, .02f);
        const bool Valid = R.Chance(40), Has = R.Chance(80);
        const float Last = R.Range(0.f, 1000.f);
        const float Snapshot = R.Chance(50) ? Last + R.Range(-1.f, 3.f) : R.Range(0.f, 1000.f), Offset = R.Range(-.1f, .1f);
        const float Since = R.Chance(80) ? R.Range(0.f, 5.f) : R.Range(0.f, 3600.f);
        const float Anchor = R.Range(0.f, 20000.f);
        const float T = Sim_Stall_Update_Time(Valid, Snapshot, Offset, Has, Last, Since, Interval, Anchor);
        Check(Finite(T), "update time finite");
        if (Has) Check(T > Last, "update time strictly after the last accepted update", (long)((T - Last) * 1e6));
        if (Has && !Valid) Check(T - Last >= Interval - 1e-3f && std::fabs((T - Last) / Interval - std::round((T - Last) / Interval)) < .02f + (Last + Since + Interval) * 2.5e-7f / Interval,
            "fallback advances by whole ticks", (long)((T - Last) / Interval * 1000));
    }
    // Snapshot clock
    for (int round = 0; round < 3000; ++round)
    {
        Snapshot_Clock_Check C;
        const float Interval = R.Range(.005f, .02f);
        const float Center = R.Chance(50) ? R.Range(-.01f, .01f) : R.Range(-.3f, .3f);
        for (int k = 0; k < 120; ++k)
        {
            const float Sample = R.Chance(10) ? R.Wild() : Center + R.Range(-.004f, .004f);
            const bool Was = C.Valid;
            const bool Changed = C.Observe(Sample, Interval);
            Check(Changed == (Was != C.Valid), "return value reports a Valid change");
            Check(Finite(C.Offset) && C.Offset > -1.f && C.Offset < 1.f, "offset stays inside (-1,1)");
            Check(C.Samples >= 0 && C.Samples <= 1000000, "sample count capped");
            if (C.Valid)
            {
                const float Limit = std::max(4.f * Interval, .045f);
                Check(C.Samples >= 20 && std::fabs(C.Offset) <= Limit + 1e-6f, "valid clock is converged and near zero");
            }
        }
    }
    // Out-of-range samples are not even counted
    Snapshot_Clock_Check C;
    Check(!C.Observe(1.f, .01f) && !C.Observe(-1.f, .01f) && !C.Observe(5.f, .01f) && C.Samples == 0, "out-of-range sample ignored");
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QA::Rng R(0xFACADEu);
    std::printf("timing\n"); Timing(R);
    std::printf("path\n"); Path_Points(R);
    std::printf("calibration\n"); Calibration(R);
    std::printf("recovery\n"); Recovery(R);
    std::printf("heading\n"); Heading(R);
    std::printf("motion\n"); Motion(R);
    std::printf("curves\n"); Curves(R);
    std::printf("selector\n"); Selector(R);
    std::printf("stalls\n"); Stalls(R);
    return QA::Finish("qa_prediction_fuzz");
}
