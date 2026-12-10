// QA probe: NaN / +-inf / hostile values reaching the aim and prediction guards at RUN TIME.
// The values are laundered through volatile memory so the optimizer cannot see (and fold) the constant: this is the
// situation in the game, where NaNs come from memory, not literals. Functions that claim a guard must keep state and outputs
// sane. Unguarded math is only listed as INFO (never fails): /fp:fast gives NaN no defined behavior there.
#include "qa_common.hpp"
#include "../src/aim/Boost_Combat_Policy.hpp"
#include "../src/aim/Combat_Delivery.hpp"
#include "../src/aim/Backtrack_Window.hpp"
#include "../src/aim/Record_Validation.hpp"
#include "../src/aim/Shot_Range.hpp"
#include "../src/aim/Head_Point.hpp"
#include "../src/aim/Head_Trace.hpp"
#include "../src/prediction/Prediction_Timing.hpp"
#include "../src/prediction/Prediction_Path.hpp"
#include "../src/prediction/Prediction_Calibration.hpp"
#include "../src/prediction/Heading_Filter.hpp"
#include "../src/prediction/Motion_Window.hpp"
#include "../src/prediction/Recent_Curve.hpp"
#include "../src/prediction/Forecast_Selection.hpp"
#include "../src/prediction/Sim_Stall.hpp"
#include <climits>
#include <vector>

using QA::Check;
using QA::Finite;

static float Opaque(float V) { volatile float Tmp = V; return Tmp; }
static int Info_Count = 0;
static void Info(const char* Text) { ++Info_Count; std::printf("INFO: %s\n", Text); }

static const std::uint32_t Bad_Bits[] = {0x7f800000u, 0xff800000u, 0x7fc00000u, 0xffc00000u, 0x7f800001u, 0x7fffffffu};
static float Bad(int Index) { return Opaque(QA::From_Bits(Bad_Bits[Index % 6])); }

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // Self check: the laundering really keeps a non-finite value non-finite
    Check(!Finite(Bad(0)) && !Finite(Bad(2)), "opaque NaN/inf stay non-finite");

    for (int B = 0; B < 6; ++B)
    {
        const float N = Bad(B), One = Opaque(1.f), Half = Opaque(.5f);

        // Prediction_Timing: any non-finite input must either be ignored (server/latency) or invalidate the result
        {
            const auto T1 = Prediction_Timing(N, Half, Half, true, .01f);
            Check(!T1.Valid, "timing: non-finite age invalid", B);
            const auto T2 = Prediction_Timing(.1f, N, Half, true, .01f);
            Check(T2.Valid && !T2.Server_Clock && T2.Elapsed == Half && Finite(T2.Sigma), "timing: non-finite server clock falls back to latency", B);
            const auto T3 = Prediction_Timing(.1f, Half, N, true, .01f);
            Check(T3.Valid && T3.Server_Clock && Finite(T3.Sigma) && Finite(T3.Elapsed), "timing: non-finite latency ignored", B);
            const auto T4 = Prediction_Timing(.1f, Half, Half, true, N);
            Check(!T4.Valid, "timing: non-finite sigma invalid", B);
            const auto T5 = Prediction_Timing(.1f, N, N, true, .01f);
            Check(!T5.Valid, "timing: no usable clock invalid", B);
        }
        // Path point
        {
            float Path[4][3] = {{0, 0, 0}, {10, 0, 0}, {20, 0, 0}, {30, 0, 0}}, P[3] = {7, 7, 7};
            Check(!Prediction_Path_Point(Path, 3, N, 0.f, P) && P[0] == 7.f, "path: non-finite tick rejected", B);
            Check(!Prediction_Path_Point(Path, 3, 1.f, N, P) && P[0] == 7.f, "path: non-finite correction rejected", B);
        }
        // Calibration: every parameter in turn, state must not move
        for (int Slot = 0; Slot < 5; ++Slot)
        {
            Prediction_Calibration C;
            for (int k = 0; k < 6; ++k) C.Observe(Opaque(3.f), 0.f, Opaque(500.f), Opaque(.01f), 0.f);
            const Prediction_Calibration Before = C;
            float A[5] = {Opaque(3.f), 0.f, Opaque(500.f), Opaque(.01f), 0.f};
            A[Slot] = N;
            Check(!C.Observe(A[0], A[1], A[2], A[3], A[4]), "calibration: non-finite argument rejected", Slot * 10 + B);
            Check(std::memcmp(&Before, &C, sizeof(C)) == 0 && Finite(C.Applied_Ticks()), "calibration: state untouched", Slot * 10 + B);
        }
        // Heading filter
        {
            Heading_Filter F{};
            F.Update(10.f, Opaque(1.f)); F.Update(12.f, Opaque(1.02f)); F.Update(14.f, Opaque(1.04f));
            Check(!F.Update(N, Opaque(1.06f)) && F.Samples == 0, "heading: non-finite sample resets", B);
            F.Update(10.f, Opaque(2.f)); F.Update(11.f, Opaque(2.02f));
            Check(!F.Update(Opaque(12.f), N) && F.Samples == 0, "heading: non-finite time resets", B);
            F.Update(10.f, Opaque(3.f)); F.Update(11.f, Opaque(3.02f));
            Check(Finite(F.Angle) && Finite(F.Speed) && Finite(F.Trend), "heading: state stays finite", B);
        }
        // Motion window / arc / curve
        {
            Motion_Window W; W.Reset();
            for (int k = 0; k < 6; ++k) { float P[2] = {Opaque(k * 5.f), 0.f}; W.Add(P, Opaque(1.f + k * .02f)); }
            Check(W.Count == 6, "window primed");
            float Bad_Pos[2] = {N, 0.f}, Bad_Pos2[2] = {0.f, N}, Ok_Pos[2] = {Opaque(40.f), 0.f};
            W.Add(Bad_Pos, Opaque(1.2f)); Check(W.Count == 0, "window: non-finite x clears", B);
            for (int k = 0; k < 4; ++k) { float P[2] = {Opaque(k * 5.f), 0.f}; W.Add(P, Opaque(2.f + k * .02f)); }
            W.Add(Bad_Pos2, Opaque(2.2f)); Check(W.Count == 0, "window: non-finite y clears", B);
            W.Add(Ok_Pos, N); Check(W.Count == 0, "window: non-finite time clears", B);

            Motion_Arc Arc;
            for (int k = 0; k < 6; ++k) { float P[2] = {Opaque(k * 10.f), Opaque(k * 3.f)}; Arc.Add(P, Opaque(1.f + k * .03f)); }
            Arc.Add(Bad_Pos, Opaque(1.3f)); Check(Arc.Count == 0 && !Arc.Ready, "arc: non-finite position clears", B);
            Arc.Add(Ok_Pos, N); Check(Arc.Count == 0, "arc: non-finite time clears", B);

            Recent_Curve C;
            for (int k = 0; k < 10; ++k) { float P[2] = {Opaque(k * 10.f), Opaque(k * 3.f)}; C.Add(P, Opaque(1.f + k * .03f), true); }
            C.Add(Bad_Pos2, Opaque(1.5f), true); Check(C.Count == 0 && !C.Ready, "curve: non-finite position clears", B);
            float V[2] = {Opaque(500.f), 0.f}, T = Opaque(1.f);
            Check(!C.Select(V, T, N, Opaque(5.f)), "curve: non-finite interval rejected", B);
            Check(!C.Select(V, T, Opaque(.01f), N), "curve: non-finite acceleration rejected", B);
            float VN[2] = {N, 0.f}; Check(!C.Select(VN, T, Opaque(.01f), Opaque(5.f)), "curve: non-finite velocity rejected", B);
            float TN = N; Check(!C.Select(V, TN, Opaque(.01f), Opaque(5.f)), "curve: non-finite turn rejected", B);
        }
        // Forecast selector
        {
            Forecast_Selector S; const Forecast_Identity Key{1, 1, 1, 1, 10000, 1};
            Forecast_Parameters M[4] = {}; for (auto& m : M) { m.Valid = true; m.Velocity[0] = Opaque(300.f); }
            float O[3] = {Opaque(0.f), Opaque(0.f), 0.f};
            Check(!S.Stage(N, Opaque(1.f), Opaque(.01f), 10, O, true, Key, M), "selector: non-finite simulation not staged", B);
            Check(!S.Stage(Opaque(1.f), N, Opaque(.01f), 10, O, true, Key, M), "selector: non-finite real time not staged", B);
            Check(!S.Stage(Opaque(1.f), Opaque(1.f), N, 10, O, true, Key, M), "selector: non-finite interval not staged", B);
            float ON[3] = {N, 0.f, 0.f};
            S.Stage(Opaque(1.f), Opaque(1.f), Opaque(.01f), 10, O, true, Key, M);
            const unsigned Done = S.Completed;
            S.Observe(Opaque(1.05f), Opaque(1.05f), ON, true, Key);
            S.Observe(N, Opaque(1.1f), O, true, Key);
            S.Observe(Opaque(1.12f), N, O, true, Key);
            Check(S.Completed == Done, "selector: non-finite observation ignored", B);
            Forecast_Parameters MB[4] = {}; for (auto& m : MB) { m.Valid = true; m.Velocity[0] = N; }
            const int Pick = S.Choose(10, true, MB, N);
            Check(Pick == 0, "selector: non-finite clock chooses the incumbent", B);
            Forecast_Parameters PN = M[0]; PN.Turn = N;
            float Out[2];
            Check(!Forecast_Selector::Point(PN, Opaque(.01f), 10, O, Out), "selector: non-finite turn rejected", B);
            PN = M[0]; PN.Velocity[1] = N;
            Check(!Forecast_Selector::Point(PN, Opaque(.01f), 10, O, Out), "selector: non-finite velocity rejected", B);
            Check(!Forecast_Selector::Point(M[0], N, 10, O, Out), "selector: non-finite interval rejected", B);
            Check(!Forecast_Selector::Point(M[0], Opaque(.01f), 10, ON, Out), "selector: non-finite origin rejected", B);
        }
        // Command timing
        {
            Combat_Command_Timing T;
            T.Valid = true; T.Interval = Opaque(.01f); T.Outgoing = Opaque(.05f); T.Incoming = Opaque(.05f);
            T.Interpolation = Opaque(.0152f); T.Execution_Time = Opaque(100.f); T.Observed_RTT = Opaque(.1f); T.Jitter = Opaque(.005f); T.Max_Unlag = Opaque(1.f);
            Check(T.Record_Valid(Opaque(99.9f)), "timing: baseline record valid");
            for (int F = 0; F < 8; ++F)
            {
                Combat_Command_Timing X = T;
                switch (F)
                {
                case 0: X.Interval = N; break; case 1: X.Outgoing = N; break; case 2: X.Incoming = N; break; case 3: X.Interpolation = N; break;
                case 4: X.Execution_Time = N; break; case 5: X.Observed_RTT = N; break; case 6: X.Jitter = N; break; default: X.Max_Unlag = N; break;
                }
                const float Rtt = X.Effective_RTT();
                Check(Finite(Rtt) && Rtt >= 0.f && Rtt <= 1.f, "timing: Effective_RTT sane with a non-finite field", F * 10 + B);
                const float Corr = X.Correction();
                Check(Finite(Corr) && (Corr == -1.f || (Corr >= 0.f && Corr <= 1.f)), "timing: Correction sane with a non-finite field", F * 10 + B);
                const float Ideal = X.Ideal_Record_Time();
                Check(Finite(Ideal), "timing: Ideal_Record_Time finite with a non-finite field", F * 10 + B);
                const float Timeout = X.Confirmation_Timeout();
                Check(Finite(Timeout) && Timeout >= .05f - 1e-6f && Timeout <= .75f, "timing: timeout bounded with a non-finite field", F * 10 + B);
                // Fields that decide validity: interval, outgoing, interpolation, execution time
                if (F == 0 || F == 1 || F == 3 || F == 4) Check(!X.Record_Valid(Opaque(99.9f)), "timing: record rejected when a validity field is non-finite", F * 10 + B);
                int Tick;
                Check(!X.Time_Tick(N, Tick), "timing: non-finite time has no tick", B);
            }
            Check(!T.Record_Valid(N), "timing: non-finite record time rejected", B);
            Check(Combat_Prediction_Timeout(N, Opaque(.01f)) == .5f && Combat_Prediction_Timeout(Opaque(.05f), N) == .5f, "delivery: non-finite timeout inputs fall back to .5", B);
        }
        // Backtrack window with non-finite times / ideal
        {
            float Times[24]; bool Compat[24], Brk[24];
            for (int a = 0; a < 24; ++a) { Times[a] = Opaque(100.f - a * .01f); Compat[a] = true; Brk[a] = false; }
            Times[1] = N; Times[3] = N;
            Backtrack_Record_Window W;
            W.Build(Times, Compat, Brk, 24, false, Opaque(99.9f), [](float t) { return t > 0.f; });
            for (int k = 0; k < W.Count; ++k) Check(W.Ages[k] != 1 && W.Ages[k] != 3, "backtrack: non-finite record time never selected", B);
            W.Build(Times, Compat, Brk, 24, false, N, [](float t) { return t > 0.f; });
            Check(W.Count <= 2, "backtrack: non-finite ideal keeps only the two newest", B);
        }
        // Record validation
        {
            Record_Validation V; V.Bind(1, 2, 3);
            Check(!V.Permit(N), "validation: non-finite clock refused", B);
            const Record_Validation C = V;
            Check(V.Observe(true, N, Opaque(1.f)) == Record_Validation::None && V.Observe(false, Opaque(1.f), N) == Record_Validation::None
                && std::memcmp(&C, &V, sizeof(V)) == 0, "validation: non-finite observation ignored", B);
        }
        // Shot range and head points
        {
            float Eye[3] = {Opaque(0.f), 0.f, 0.f}, Pt[3] = {Opaque(100.f), 0.f, 0.f};
            Check(Shot_Point_In_Range(Eye, Pt, Opaque(500.f), 0.f), "range: baseline in range");
            Check(!Shot_Point_In_Range(Eye, Pt, N, 0.f) && !Shot_Point_In_Range(Eye, Pt, Opaque(500.f), N), "range: non-finite limits rejected", B);
            float EyeN[3] = {N, 0.f, 0.f}, PtN[3] = {0.f, N, 0.f};
            Check(!Shot_Point_In_Range(EyeN, Pt, Opaque(500.f), 0.f) && !Shot_Point_In_Range(Eye, PtN, Opaque(500.f), 0.f), "range: non-finite points rejected", B);

            float M[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}, Min[3] = {-4, -4, -4}, Max[3] = {4, 4, 4}, P[3];
            for (auto& Row : M) for (float& v : Row) v = Opaque(v);
            for (float& v : Min) v = Opaque(v);
            for (float& v : Max) v = Opaque(v);
            Check(Head_Vertical_Point(M, Min, Max, Opaque(.5f), P), "head: baseline box");
            Check(!Head_Vertical_Point(M, Min, Max, N, P), "head: non-finite height rejected", B);
            for (int a = 0; a < 3; ++a)
            {
                float Save = Min[a]; Min[a] = N; Check(!Head_Vertical_Point(M, Min, Max, Opaque(.5f), P), "head: non-finite minimum rejected", B); Min[a] = Save;
                Save = Max[a]; Max[a] = N; Check(!Head_Vertical_Point(M, Min, Max, Opaque(.5f), P), "head: non-finite maximum rejected", B); Max[a] = Save;
                for (int c = 0; c < 4; ++c) { Save = M[a][c]; M[a][c] = N; Check(!Head_Vertical_Point(M, Min, Max, Opaque(.5f), P), "head: non-finite matrix rejected", B); M[a][c] = Save; }
            }
            float PN[3] = {N, 0.f, 0.f}; Head_Point_Choice Ch;
            Check(!Head_Point_Make(M, Min, Max, PN, Ch) && !Ch.Valid, "head: non-finite point rejected", B);
            Head_Point_Choice Bad_Choice; Bad_Choice.Valid = true; Bad_Choice.Score = N; Bad_Choice.Clearance = Opaque(1.f);
            Head_Point_Choice Inc;
            Check(!Head_Point_Better(Bad_Choice, Inc), "head: non-finite score never wins", B);
            Bad_Choice.Score = Opaque(1.f); Bad_Choice.Clearance = N;
            Check(!Head_Point_Better(Bad_Choice, Inc), "head: non-finite clearance never wins", B);
            // Ray trace
            float Ray[3] = {Opaque(1.f), 0.f, 0.f}, RayN[3] = {N, 0.f, 0.f};
            int Groups[1] = {1}; float Mins[1][3] = {{-4, -4, -4}}, Maxs[1][3] = {{4, 4, 4}}; float Mats[1][3][4] = {{{1, 0, 0, 10}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
            Check(!Head_Ray_Trace(Eye, RayN, Opaque(100.f), 1, Groups, Mins, Maxs, Mats).Valid, "ray: non-finite direction rejected", B);
            Check(!Head_Ray_Trace(Eye, Ray, N, 1, Groups, Mins, Maxs, Mats).Valid, "ray: non-finite range rejected", B);
            Check(!Head_Ray_Trace(EyeN, Ray, Opaque(100.f), 1, Groups, Mins, Maxs, Mats).Valid, "ray: non-finite eye rejected", B);
            Mats[0][1][1] = N; Check(!Head_Ray_Trace(Eye, Ray, Opaque(100.f), 1, Groups, Mins, Maxs, Mats).Valid, "ray: non-finite matrix rejected", B);
        }
        // Boost policy entry points that explicitly guard
        {
            using namespace Boost_Combat_Policy;
            Check(Takeoff_Minimum_Ticks(N, Opaque(290.f), Opaque(10.f), Opaque(250.f), Opaque(.01f)) == -1
                && Takeoff_Minimum_Ticks(Opaque(100.f), N, Opaque(10.f), Opaque(250.f), Opaque(.01f)) == -1
                && Takeoff_Minimum_Ticks(Opaque(100.f), Opaque(290.f), N, Opaque(250.f), Opaque(.01f)) == -1
                && Takeoff_Minimum_Ticks(Opaque(100.f), Opaque(290.f), Opaque(10.f), N, Opaque(.01f)) == -1
                && Takeoff_Minimum_Ticks(Opaque(100.f), Opaque(290.f), Opaque(10.f), Opaque(250.f), N) == -1, "policy: Takeoff_Minimum_Ticks rejects non-finite input", B);
            Check(Steady_Turn_Budget(N, Opaque(0.f), Opaque(500.f)) == 0.f && Steady_Turn_Budget(Opaque(0.f), N, Opaque(500.f)) == 0.f
                && Steady_Turn_Budget(Opaque(1.f), Opaque(0.f), N) == 0.f, "policy: Steady_Turn_Budget rejects non-finite input", B);
            Check(Rhythm_Phase(N, 5) == -1.f, "policy: Rhythm_Phase rejects non-finite input", B);
            Check(Rhythm_Phase_Budget(5, N) == 0.f, "policy: Rhythm_Phase_Budget rejects non-finite interval", B);
            // Index producers must stay in range whatever they are handed
            const int C = Resolver_Context(Opaque(5.f) > 0.f ? 5 : 0, N, 1);
            Check(C >= 0 && C < Resolver_Contexts, "policy: Resolver_Context index in range for a non-finite pitch", C);
            const int T = Choke_Target(N, Opaque(.01f), 21, 1, 7);
            Check(T >= 1 && T <= 21, "policy: Choke_Target in range for a non-finite speed", T);
            const int T2 = Choke_Target(Opaque(500.f), N, 21, 1, 7);
            Check(T2 >= 1 && T2 <= 21, "policy: Choke_Target in range for a non-finite interval", T2);
            Check(Finite(Opaque(1.f)), "sanity");
            // Report (not fail) the unguarded math
            if (!Finite(Turn_Rate_Limit(N, Opaque(.01f), 10.f))) Info("Turn_Rate_Limit(non-finite speed) is non-finite (unguarded)");
            if (!Finite(Adaptive_Point_Scale(Opaque(.8f), N, 3, Opaque(1.f), 0))) Info("Adaptive_Point_Scale(non-finite distance) is non-finite (unguarded)");
        }
        // Sim stall helpers
        {
            Snapshot_Clock_Check C; for (int k = 0; k < 30; ++k) C.Observe(Opaque(.001f), Opaque(.01f));
            const bool Was = C.Valid; const float Off = C.Offset;
            C.Observe(N, Opaque(.01f));
            if (!(Was == C.Valid && C.Offset == Off)) Info("Snapshot_Clock_Check.Observe(non-finite) changed state (comparison-based guard under /fp:fast)");
            Check(Finite(C.Offset), "snapshot clock: offset stays finite", B);
        }
    }
    std::printf("%d INFO line(s)\n", Info_Count);
    return QA::Finish("qa_nonfinite_probe");
}
