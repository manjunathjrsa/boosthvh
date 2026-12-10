// QA property/fuzz test: src/prediction/Prediction_Poses.hpp (pose-aware head selection) with random lag records,
// timing distributions, yaw weights and policies. Uses the same global mocks as tests/prediction_poses.cpp.
#include "qa_common.hpp"
#include "../src/aim/Boost_Combat_Policy.hpp"
#include "../src/aim/Hitbox_Ray.hpp"
#include "../src/aim/Record_Validation.hpp"
#include <climits>
using std::min;
static Lag_Record_Structure Lag_Records[65][1];
int Lag_Records_Newest[65]{}, Lag_Records_Count[65]{};
Record_Validation Lag_Record_Validation[65];
struct Player { float Update_Simulation_Time = 10.f, Network_Pitch = 0.f; } Players_Data[65];
unsigned Bruteforce_Angles_Revision = 7;
int Bruteforce_Angles_Count = 8;
struct Option { int Integer = 2; float Floating_Point = .9f; } Interface_Aim_Height, Interface_Resolver_Extrapolated;
static float Weights[8] = {};
int Pitch_Arm_Current(Player*) { return 0; }
float Pitch_Arm_Candidate(float pitch, int) { return pitch; }
float Bruteforce_Extrapolated_Mean(int, int yaw) { return Weights[yaw & 7]; }
float Bruteforce_Resolver_Mean(int, int, int, int yaw) { return Weights[yaw & 7]; }
#include "../src/prediction/Prediction_Poses.hpp"

using QA::Check;
using QA::Finite;

static void Rotation(QA::Rng& R, float M[3][4])
{
    const float y = R.Range(-3.1416f, 3.1416f), p = R.Range(-1.5f, 1.5f), r = R.Range(-3.1416f, 3.1416f);
    const float cy = std::cos(y), sy = std::sin(y), cp = std::cos(p), sp = std::sin(p), cr = std::cos(r), sr = std::sin(r);
    const float Rot[3][3] = {{cp * cy, sr * sp * cy - cr * sy, cr * sp * cy + sr * sy},
        {cp * sy, sr * sp * sy + cr * cy, cr * sp * sy - sr * cy}, {-sp, sr * cp, cr * cp}};
    for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) M[a][b] = Rot[a][b];
}

static void Make_Record(QA::Rng& R, Lag_Record_Structure& Rec, int Count, int Boxes, bool Upright)
{
    std::memset(&Rec, 0, sizeof(Rec));
    Rec.Angles_Revision = 7; Rec.Simulation_Time = 10.f; Rec.Candidate_Count = Count; Rec.Hitbox_Count = Boxes;
    Rec.Aim_Pitch = Rec.Network_Pitch = 0.f;
    for (int a = 0; a < 3; ++a) Rec.Origin[a] = R.Range(-500.f, 500.f);
    const int Head = R.Int(0, Boxes - 1);
    for (int b = 0; b < Boxes; ++b) Rec.Group[b] = b == Head ? 1 : (R.Chance(10) ? -1 : R.Int(2, 7));
    for (int b = 0; b < Boxes; ++b)
        for (int a = 0; a < 3; ++a) { const float H = R.Range(1.5f, 8.f); Rec.Minimum[b][a] = -H; Rec.Maximum[b][a] = H * R.Range(.5f, 1.5f); }
    for (int y = 0; y < Count; ++y)
    {
        Rec.Candidate_Angle[y] = R.Range(-180.f, 180.f);
        Rec.Candidate_Prior[y] = R.Range(0.f, .3f);
        const float Yaw = R.Range(-3.1416f, 3.1416f);
        for (int b = 0; b < Boxes; ++b)
        {
            float (*M)[4] = Rec.Matrix[y][b];
            if (Upright) { M[0][0] = std::cos(Yaw); M[0][1] = -std::sin(Yaw); M[1][0] = std::sin(Yaw); M[1][1] = std::cos(Yaw); M[2][2] = 1.f; }
            else Rotation(R, M);
            M[0][3] = Rec.Origin[0] + R.Range(-20.f, 20.f); M[1][3] = Rec.Origin[1] + R.Range(-20.f, 20.f); M[2][3] = Rec.Origin[2] + R.Range(0.f, 72.f);
        }
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QA::Rng R(0x5EED5u);
    Interface_Resolver_Extrapolated.Integer = 2;
    int Built = 0, Aimed = 0, Searched = 0;
    for (int round = 0; round < 6000; ++round)
    {
        const int Number = R.Int(1, 64);
        auto& Rec = Lag_Records[Number][0];
        const int Count = R.Int(1, 8), Boxes = R.Int(1, 24);
        Make_Record(R, Rec, Count, Boxes, R.Chance(60));
        Lag_Records_Count[Number] = 1; Lag_Records_Newest[Number] = 0;
        for (int y = 0; y < 8; ++y) Weights[y] = R.Chance(15) ? 0.f : R.Range(0.f, 1.f);
        Bruteforce_Angles_Count = Count;
        Interface_Resolver_Extrapolated.Integer = R.Int(0, 3);
        Interface_Aim_Height.Floating_Point = R.Chance(80) ? R.Unit() : R.Wild();

        const int Ticks = R.Chance(8) ? R.Int(-2, 90) : R.Int(0, 80);
        float Path[91][3], Prob[91], Travel[91];
        float Mass = 0.f;
        for (int t = 0; t < 91; ++t)
        {
            Path[t][0] = Rec.Origin[0] + R.Range(-300.f, 300.f); Path[t][1] = Rec.Origin[1] + R.Range(-300.f, 300.f); Path[t][2] = Rec.Origin[2] + R.Range(-5.f, 5.f);
            Prob[t] = R.Chance(45) ? 0.f : R.Unit(); Mass += Prob[t];
            Travel[t] = t ? Travel[t - 1] + R.Range(0.f, 40.f) : 0.f;
        }
        if (Mass > 0.f) for (auto& P : Prob) P /= Mass;
        float Correction[3] = {R.Range(-3.f, 3.f), R.Range(-3.f, 3.f), R.Range(-3.f, 3.f)};
        float Motion[3] = {R.Range(-1.f, 1.f), R.Range(-1.f, 1.f), 0.f};
        const float Len = std::hypot(Motion[0], Motion[1]);
        if (Len > .01f) { Motion[0] /= Len; Motion[1] /= Len; } else { Motion[0] = 1.f; Motion[1] = 0.f; }
        Head_Point_Policy Policy;
        Policy.Search = R.Chance(60); Policy.Height = R.Chance(50) ? -1.f : R.Unit(); Policy.Arm = R.Int(-1, 2); Policy.Pitch_Class = R.Int(-1, 1);
        const bool Resolved = Count > 1 ? R.Chance(80) : false;
        const int Preferred = R.Chance(40) ? R.Int(-2, Count + 1) : -1;
        const float Eye[3] = {Rec.Origin[0] + R.Range(-600.f, 600.f), Rec.Origin[1] + R.Range(-600.f, 600.f), Rec.Origin[2] + R.Range(0.f, 100.f)};

        Prediction_Poses Poses;
        const bool Ok = Poses.Build(Number, Path, Prob, Ticks, Correction, Travel, Motion, Resolved, Preferred, Policy);
        const bool Layout_Ok = Ticks >= 0 && Ticks <= Boost_Combat_Policy::Arrival_Maximum_Ticks && (Resolved ? Count == std::min(Bruteforce_Angles_Count, 8) : Count == 1);
        if (!Layout_Ok) Check(!Ok, "Build rejects an inconsistent layout / out-of-range ticks", Ticks);
        if (!Ok) continue;
        ++Built;
        Check(Poses.Count >= 1 && Poses.Count <= 6, "pose timing slots in [1,6]", Poses.Count);
        Check(Poses.Head >= 0 && Poses.Head < Boxes && Rec.Group[Poses.Head] == 1, "head box found");
        float Wsum = 0.f;
        for (int y = 0; y < Count; ++y) { Check(Poses.Yaw_Weight[y] > 0.f && Finite(Poses.Yaw_Weight[y]), "yaw weight positive", y); Wsum += Poses.Yaw_Weight[y]; }
        Check(std::fabs(Wsum - 1.f) < 1e-4f, "yaw weights normalized", (long)(Wsum * 1e6));
        for (int y = 0; y < Count; ++y) Check(Poses.Point_Count[y] >= 1 && Poses.Point_Count[y] <= 5 && (Policy.Search || Poses.Point_Count[y] == 1), "point counts", Poses.Point_Count[y]);
        for (int k = 0; k < Poses.Count; ++k)
        {
            Check(Poses.Ticks[k] >= 0 && Poses.Ticks[k] <= Ticks && Prob[Poses.Ticks[k]] > 0.f, "slot ticks have mass", k);
            Check(Poses.Time_Weight[k] == Prob[Poses.Ticks[k]], "time weight is the tick probability");
            for (int j = 0; j < k; ++j) Check(Poses.Ticks[j] != Poses.Ticks[k] && Poses.Time_Weight[j] >= Poses.Time_Weight[k], "slots unique, most likely first");
        }
        // Every tick with mass that did not make the six best has no more mass than the sixth
        if (Poses.Count == 6)
            for (int t = 0; t <= Ticks; ++t)
            {
                bool In = false;
                for (int k = 0; k < 6; ++k) In |= Poses.Ticks[k] == t;
                if (!In) Check(Prob[t] <= Poses.Time_Weight[5] + 1e-9f, "no likelier tick was left out", t);
            }

        // Aim under several budgets
        int Budget_Mode = R.Int(0, 3), Calls = 0;
        const int Threshold = R.Int(0, 40);
        auto Over = [&]() { ++Calls; return Budget_Mode == 0 ? false : Budget_Mode == 1 ? true : Calls > Threshold; };
        float Point[3] = {1234.f, 1234.f, 1234.f};
        const float Score = Poses.Aim(Eye, Point, Over);
        Check(Finite(Score) && (Score < 0.f || Score <= 1.001f), "Aim score is -1 or at most one", (long)(Score * 1000));
        if (Score >= 0.f)
        {
            ++Aimed;
            Check(Poses.Selected_Point.Valid && Poses.Selected_Yaw >= 0 && Poses.Selected_Yaw < Count, "selected yaw in range", Poses.Selected_Yaw);
            Check(Poses.Selected >= 0 && Poses.Selected < Poses.Count, "selected timing slot in range", Poses.Selected);
            Check(Finite(Point[0]) && Finite(Point[1]) && Finite(Point[2]) && Point[0] != 1234.f, "aim point written and finite");
            Check(Poses.Selected_Point.Yaw == Poses.Selected_Yaw && Poses.Selected_Point.Path == Head_Point_Path::Mixture, "selected point bookkeeping");
            Check(Poses.Selected_Point.Timing_Tick == Poses.Ticks[Poses.Selected], "timing tick of the selected slot");
            Check(Poses.Selected_Point.Score == Score && Poses.Selected_Point.Clearance >= 0.f, "selected score/clearance");
            if (Policy.Search) ++Searched;
            // The score of the returned point's ray is reproducible through Score()
            float Ray[3] = {Point[0] - Eye[0], Point[1] - Eye[1], Point[2] - Eye[2]};
            const float L = std::sqrt(Ray[0] * Ray[0] + Ray[1] * Ray[1] + Ray[2] * Ray[2]);
            if (L > 1.f)
            {
                for (float& v : Ray) v /= L;
                const float Again = Poses.Score(Eye, Ray);
                Check(Finite(Again) && Again >= 0.f && Again <= 1.001f, "Score finite and bounded");
            }
        }
        else Check(!Poses.Selected_Point.Valid, "failed aim has no selected point");

        // Determinism and independence from previous state
        Prediction_Poses Other;
        Other.Build(Number, Path, Prob, Ticks, Correction, Travel, Motion, Resolved, Preferred, Policy);
        float Point2[3] = {};
        Budget_Mode = Budget_Mode == 3 ? 3 : Budget_Mode; Calls = 0;
        const float Score2 = Other.Aim(Eye, Point2, Over);
        Check(Score2 == Score && (Score < 0.f || (Point2[0] == Point[0] && Point2[1] == Point[1] && Point2[2] == Point[2])), "Aim deterministic");

        // A ray generator that rejects everything: nothing selected, no crash
        float Point3[3] = {};
        Check(Other.Aim(Eye, Point3, [] { return false; }, [](const float*, float*) { return false; }) < 0.f, "all rays rejected -> -1");

        // Random score probing with arbitrary unit directions (including straight up/down)
        for (int k = 0; k < 6; ++k)
        {
            float D[3] = {R.Range(-1.f, 1.f), R.Range(-1.f, 1.f), R.Chance(20) ? (R.Chance(50) ? 1.f : -1.f) : R.Range(-1.f, 1.f)};
            const float DL = std::sqrt(D[0] * D[0] + D[1] * D[1] + D[2] * D[2]);
            if (DL < .01f) continue;
            for (float& v : D) v /= DL;
            const float S = Poses.Score(Eye, D);
            Check(Finite(S) && S >= 0.f && S <= 1.001f, "random ray score in [0,1]", (long)(S * 1000));
        }
    }
    // Invalid players and states
    {
        Prediction_Poses Poses;
        float Path[1][3] = {{0, 0, 0}}, Prob[1] = {1.f}, Travel[1] = {0.f}, Corr[3] = {}, Motion[3] = {1.f, 0.f, 0.f};
        for (int Number : {INT_MIN, -1, 0, 65, 66, INT_MAX})
            Check(!Poses.Build(Number, Path, Prob, 0, Corr, Travel, Motion, false), "invalid player number rejected", Number);
        Lag_Records_Count[5] = 0;
        Check(!Poses.Build(5, Path, Prob, 0, Corr, Travel, Motion, false), "player without records rejected");
        auto& Rec = Lag_Records[5][0];
        QA::Rng Rb(3);
        Make_Record(Rb, Rec, 1, 4, true); Lag_Records_Count[5] = 1; Bruteforce_Angles_Count = 1;
        Check(Poses.Build(5, Path, Prob, 0, Corr, Travel, Motion, false), "baseline record builds");
        Lag_Record_Validation[5].Recovering = true;
        Check(!Poses.Build(5, Path, Prob, 0, Corr, Travel, Motion, false), "recovering record layout rejected");
        Lag_Record_Validation[5].Recovering = false;
        Players_Data[5].Update_Simulation_Time = 11.f;
        Check(!Poses.Build(5, Path, Prob, 0, Corr, Travel, Motion, false), "stale simulation time rejected");
        Players_Data[5].Update_Simulation_Time = 10.f;
        Rec.Angles_Revision = 6;
        Check(!Poses.Build(5, Path, Prob, 0, Corr, Travel, Motion, false), "stale angle revision rejected");
    }
    std::printf("built %d, aimed %d, searched %d\n", Built, Aimed, Searched);
    Check(Built > 500 && Aimed > 200, "the fuzz actually exercised Build and Aim", Aimed);
    return QA::Finish("qa_poses_fuzz");
}
