#include "../src/aim/Boost_Combat_Policy.hpp"
#include "../src/aim/Hitbox_Ray.hpp"
#include "../src/aim/Record_Validation.hpp"
#include <cassert>
#include <cstdio>
using std::min;
Lag_Record_Structure Lag_Records[65][1]{};
int Lag_Records_Newest[65]{}, Lag_Records_Count[65]{};
Record_Validation Lag_Record_Validation[65];
struct Player { float Update_Simulation_Time = 10.f, Network_Pitch = 0.f; } Players_Data[65];
unsigned Bruteforce_Angles_Revision = 7;
int Bruteforce_Angles_Count = 2;
struct Option { int Integer = 2; float Floating_Point = .9f; } Interface_Aim_Height, Interface_Resolver_Extrapolated;
float Weights[8] = {.1f, .9f};
int Pitch_Arm_Current(Player*) { return 0; }
float Pitch_Arm_Candidate(float pitch, int) { return pitch; }
float Bruteforce_Extrapolated_Mean(int, int yaw) { return Weights[yaw]; }
float Bruteforce_Resolver_Mean(int, int, int, int yaw) { return Weights[yaw]; }
#include "../src/prediction/Prediction_Poses.hpp"
void Box(Lag_Record_Structure& r, int yaw, int box, float x, float y, float z)
{
    for (int axis = 0; axis < 3; ++axis)
    { r.Minimum[box][axis] = -4.f; r.Maximum[box][axis] = 4.f; r.Matrix[yaw][box][axis][axis] = 1.f; }
    r.Matrix[yaw][box][0][3] = x; r.Matrix[yaw][box][1][3] = y; r.Matrix[yaw][box][2][3] = z;
}
int main()
{
    auto& r = Lag_Records[3][0];
    r.Angles_Revision = 7; r.Simulation_Time = 10.f; r.Candidate_Count = 2; r.Hitbox_Count = 2;
    r.Group[0] = 1; r.Group[1] = 2; r.Origin[0] = 100.f;
    r.Candidate_Angle[0] = 45.f; r.Candidate_Angle[1] = -90.f;
    for (int yaw = 0; yaw < 2; ++yaw)
    { Box(r, yaw, 0, 100.f, yaw ? 24.f : -24.f, 64.f); Box(r, yaw, 1, 100.f, 0.f, 35.f); }
    Lag_Records_Count[3] = 1;
    float path[1][3] = {{100.f, 0.f, 0.f}}, probability = 1.f, travel = 0.f;
    float correction[3]{}, motion[3] = {1.f, 0.f, 0.f}, eye[3] = {0.f, 0.f, 64.f}, point[3];
    Prediction_Poses poses;
    auto build = [&] { return poses.Build(3, path, &probability, 0, correction, &travel, motion, true); };
    assert(build() && poses.Aim(eye, point, [] { return false; }) > 0.f);
    assert(poses.Selected_Yaw == 1 && r.Candidate_Angle[poses.Selected_Yaw] == -90.f && poses.Resolved);
    // The highest-weight head is blocked; an expired budget still finds the other head.
    Box(r, 1, 1, 80.f, 19.2f, 64.f);
    assert(build() && poses.Aim(eye, point, [] { return true; }) > 0.f && poses.Selected_Yaw == 0);
    float blocked[3] = {100.f, 24.f, 0.f}, length = std::hypot(100.f, 24.f);
    for (float& value : blocked) value /= length;
    assert(poses.Score(eye, blocked) == 0.f);
    // Keep the clear low-weight head available even when another pose's body crosses its ray.
    Box(r, 1, 1, 80.f, 0.f, 64.f); r.Minimum[1][1] = -32.f; r.Maximum[1][1] = 32.f;
    assert(build() && poses.Aim(eye, point, [] { return true; }) > 0.f && poses.Selected_Yaw == 0);
    for (int yaw = 0; yaw < 2; ++yaw) Box(r,yaw,1,100.f,0.f,35.f);
    r.Minimum[1][1] = -4.f; r.Maximum[1][1] = 4.f;
    Weights[0] = .48f; Weights[1] = .52f;
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,0));
    const float exploration_score = poses.Aim(eye,point,[] { return false; });
    assert(exploration_score > 0.f && poses.Selected_Yaw == 0); // near-best preferred head survives pose-aware mode
    Box(r,0,1,80.f,-19.2f,64.f);
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,0));
    assert(poses.Aim(eye,point,[] { return true; }) > 0.f && poses.Selected_Yaw == 1); // blocked preferred head cannot delay a clear shot
    Box(r,0,1,100.f,0.f,35.f); Weights[0] = .1f; Weights[1] = .9f;
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,0));
    assert(poses.Aim(eye,point,[] { return true; }) > 0.f && poses.Selected_Yaw == 1); // budget fallback keeps a proven strong pose
    r.Candidate_Count = 1;
    assert(poses.Build(3, path, &probability, 0, correction, &travel, motion, false) && !poses.Resolved);
    r.Candidate_Count=2;
    Head_Point_Policy policy; policy.Search=true; policy.Height=.9f; policy.Arm=0; policy.Pitch_Class=1;
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,-1,policy));
    assert(poses.Aim(eye,point,[] {return false;})>.8f);
    assert(poses.Selected_Point.Valid && poses.Selected_Point.Yaw==poses.Selected_Yaw);
    assert(poses.Selected_Point.Height==.5f && poses.Selected_Point.Height_Arm==-1);
    assert(poses.Selected_Point.Timing_Tick==0 && poses.Selected_Point.Path==Head_Point_Path::Mixture);
    // A compensated preferred ray misses the inset. Search must rank the real
    // ray, not its uncompensated score, and retain a clear interior alternative.
    auto compensated = [&](const float* candidate,float* ray)
    {
        for(int axis=0;axis<3;++axis) ray[axis]=candidate[axis]-eye[axis];
        ray[2]+=2.f;
        const float length=std::sqrt(ray[0]*ray[0]+ray[1]*ray[1]+ray[2]*ray[2]);
        for(int axis=0;axis<3;++axis) ray[axis]/=length;
        return true;
    };
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,-1,policy));
    assert(poses.Aim(eye,point,[] {return false;},compensated)>.8f);
    float ray[3]; compensated(point,ray);
    assert(poses.First_Head(poses.Selected,poses.Selected_Yaw,eye,ray));
    assert(poses.Selected_Point.Height!=.9f && poses.Selected_Point.Height_Arm==-1);
    // With an expired budget, an arm can block the preferred point while the
    // same yaw's center is clear. No body fallback or extra wait is needed.
    Box(r,1,1,80.f,19.2f,66.f); r.Minimum[1][2]=-.35f; r.Maximum[1][2]=.35f;
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,-1,policy));
    assert(poses.Aim(eye,point,[] {return true;})>.8f && poses.Selected_Yaw==1);
    assert(poses.Selected_Point.Height==.5f);
    // An explicit obstruction/range rejection cannot become a high score.
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,-1,policy));
    assert(poses.Aim(eye,point,[] {return false;},[](const float*,float*) {return false;})<0.f);
    // Another yaw can give a ray positive mixture mass while the attributed
    // yaw is body-first. The new selector must attribute the clear yaw.
    for(int yaw=0;yaw<2;++yaw)
    { Box(r,yaw,0,100.f,0.f,64.f); Box(r,yaw,1,100.f,0.f,35.f); }
    Box(r,0,1,80.f,0.f,64.f); Weights[0]=.48f; Weights[1]=.52f;
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,0));
    assert(poses.Aim(eye,point,[] {return false;})>0.f && poses.Selected_Yaw==0); // Rollback behavior.
    assert(poses.Build(3,path,&probability,0,correction,&travel,motion,true,0,policy));
    assert(poses.Aim(eye,point,[] {return false;})>0.f && poses.Selected_Yaw==1);
    assert(poses.Selected_Point.Yaw==1 && poses.Selected_Point.Height_Arm==-1);
    std::puts("Pose regressions passed: shipped height, actual yaw attribution, body-first rejection and shot availability");
}
