#include "../src/aim/Boost_Combat_Policy.hpp"
#include "../src/aim/Combat_Inference.hpp"
#include <cassert>
#include <cstdio>
using std::min;
constexpr int Lag_Records_Maximum_Candidates=8, Lag_Records_Maximum_Hitboxes=2, Lag_Records_Maximum=1;
struct Lag_Record_Structure {
    unsigned Angles_Revision=1, Candidate_Mask=4;
    int Candidate_Count=8,Hitbox_Count=1,Choked_Ticks=5,Movement_Context=2,Yaw_State=0;
    float Simulation_Time=1,Aim_Pitch=90,Network_Pitch=180,Origin[3]{};
    int Group[2]{1,2}; float Minimum[2][3]{{-3,-3,-3}},Maximum[2][3]{{3,3,3}};
    float Matrix[8][2][3][4]{};
} Lag_Records[65][1];
int Lag_Records_Count[65]{},Lag_Records_Newest[65]{};
bool Lag_Records_Auto_Off=false;
unsigned Bruteforce_Angles_Revision=1;
int Bruteforce_Angles_Count=8;
struct Data {float Update_Simulation_Time=1,Network_Pitch=180;} Players_Data[65];
int Pitch_Arm_Current(Data*) {return 0;}
float Pitch_Arm_Candidate(float,int) {return 90;}
float Bruteforce_Resolver_Mean(int,int,int,int,float) {return .1f;}
Combat_Inference::Forecast_Learner Forecast_Learners[65];
float Lag_Records_Ray_Box(float* eye,float* ray,float matrix[3][4],float*,float*) {
    if(ray[0]<=0)return -1;
    float t=(matrix[0][3]-eye[0])/ray[0];
    return t>=0 && std::fabs(eye[1]+ray[1]*t-matrix[1][3])<=3 ? t : -1;
}
bool Lag_Records_Head_First(Lag_Record_Structure* r,int yaw,float* eye,float* ray,float* d) {
    *d=Lag_Records_Ray_Box(eye,ray,r->Matrix[yaw][0],r->Minimum[0],r->Maximum[0]);return *d>=0;
}
// As the runtime helper: unbuilt candidates have no groups; head first, then the body box
int Lag_Records_First_Group(Lag_Record_Structure* r,int yaw,float* e,float* ray,float* d) {
    if(yaw<0||yaw>=r->Candidate_Count||!(r->Candidate_Mask&(1u<<yaw)))return -1;
    if(Lag_Records_Head_First(r,yaw,e,ray,d))return 1;
    *d=Lag_Records_Ray_Box(e,ray,r->Matrix[yaw][1],r->Minimum[1],r->Maximum[1]);
    return *d>=0?2:-1;
}
#include "../src/prediction/Prediction_Poses.hpp"
int main() {
    Lag_Records_Count[1]=1;auto& r=Lag_Records[1][0];
    r.Matrix[2][0][0][0]=r.Matrix[2][0][1][1]=r.Matrix[2][0][2][2]=1;
    r.Matrix[2][0][0][3]=100;r.Matrix[2][0][1][3]=20;
    float path[4][3]{{0,0,0},{10,0,0},{20,0,0},{30,0,0}}, alt[4][3]{{0,0,0},{10,3,0},{20,6,0},{30,9,0}};
    float probability[4]{.1f,.2f,.4f,.3f},travel[4]{0,10,20,30},correction[3]{},motion[3]{1,0,0};
    Prediction_Poses pose;
    assert(pose.Build(1,path,probability,3,correction,travel,motion,true,10,1,alt,travel));
    assert(pose.Count==6);
    assert(pose.Yaw_Weight[2]>.12f && pose.Yaw_Weight[2]<.13f); // unbuilt mass stays unknown
    for(int i=0;i<8;++i)if(i!=2)assert(pose.Yaw_Weight[i]==0);
    float sum=0;for(int i=0;i<pose.Count;++i)sum+=pose.Time_Weight[i];
    assert(std::fabs(sum-.9f)<.001f); // omitted tick zero stays unknown
    float eye[3]{},point[3]{};
    assert(pose.Aim(eye,point,[]{return false;})>0);
    assert(pose.Selected_Yaw==2 && point[1]>=20 && pose.Record_Index==0); // never reads poisoned/unbuilt yaw zero

    // v7.6.38: grade-time hit groups at his true feet. He really stood 10 units further along y than the record.
    // The fired ray toward (100, 30) meets yaw 2's head there and yaw 5's body; at the record's own position it
    // meets no pose at all, so the v7.6.37 capture (at the predicted feet, learning within 8 units) abstained.
    r.Candidate_Mask=4|32;
    r.Matrix[2][1][0][3]=100;r.Matrix[2][1][1][3]=-50; // yaw 2's body is out of the way
    r.Matrix[5][0][0][3]=100;r.Matrix[5][0][1][3]=40; // yaw 5's head is elsewhere...
    r.Matrix[5][1][0][3]=100;r.Matrix[5][1][1][3]=20; // ...and its body where yaw 2's head is
    r.Minimum[1][0]=r.Minimum[1][1]=r.Minimum[1][2]=-3;r.Maximum[1][0]=r.Maximum[1][1]=r.Maximum[1][2]=3;
    auto& learner=Forecast_Learners[1];
    learner.Bind(1,1);
    learner.Reserve(7,r.Aim_Pitch,0,0,r.Simulation_Time,10);
    float feet[3]{0,10,0},record_feet[3]{},ray[3]{100,30,0};
    const float length=std::sqrt(ray[0]*ray[0]+ray[1]*ray[1]+ray[2]*ray[2]);
    for(float& v:ray)v/=length;
    signed char truth[8],at_record[8];
    assert(Forecast_Truth_Groups(1,7,eye,ray,feet,truth)==8);
    assert(truth[2]==1 && truth[5]==2 && truth[0]==-1 && truth[7]==-1);
    assert(Forecast_Truth_Groups(1,7,eye,ray,record_feet,at_record)==8);
    for(int i=0;i<8;++i)assert(at_record[i]==-1);
    assert(Forecast_Truth_Groups(1,8,eye,ray,feet,at_record)==0); // no learning row for this serial
    r.Simulation_Time=2; // the ring slot now holds a newer record
    assert(Forecast_Truth_Groups(1,7,eye,ray,feet,at_record)==0 && at_record[2]==-1);
    r.Simulation_Time=1;r.Aim_Pitch=-89; // rebuilt with another pitch arm
    assert(Forecast_Truth_Groups(1,7,eye,ray,feet,at_record)==0);
    r.Aim_Pitch=90;
    assert(!learner.Grade(7,truth,8,10.2f)); // graded; the contact is not in yet
    assert(learner.Outcome(7,1,10.3f)); // a head hit at his true position: yaw 2, not yaw 5
    assert(learner.Belief.Factor(90,0,2,10.3f)>1 && learner.Belief.Factor(90,0,5,10.3f)<1);
    assert(Forecast_Truth_Groups(1,7,eye,ray,feet,at_record)==0); // graded rows are not graded again

    r.Candidate_Mask=0;
    assert(!pose.Build(1,path,probability,3,correction,travel,motion,true,10,1));
    std::puts("PASS actual forecast pose builder: sparse geometry, unknown mass, bounded joint paths, alternate yaw selection, true-position grade groups");
}
