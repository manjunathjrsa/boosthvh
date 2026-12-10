#include "../src/prediction/Prediction_Path.hpp"
#include <cassert>
#include <cstdio>
int main()
{
    float path[21][3], point[3];
    for (int i=0;i<=20;++i) { path[i][0]=100.f*std::sin(i*.1f);path[i][1]=100.f*(1.f-std::cos(i*.1f));path[i][2]=i; }
    assert(Prediction_Path_Point(path,20,10.f,2.5f,point));
    assert(std::fabs(point[0]-(path[12][0]+path[13][0])*.5f)<.0001f);
    assert(std::fabs(point[1]-(path[12][1]+path[13][1])*.5f)<.0001f && point[2]==10.f);
    const float old_x=path[10][0]+25.f, old_y=path[10][1];
    assert(std::hypot(point[0]-old_x,point[1]-old_y)>20.f);
    assert(Prediction_Path_Point(path,20,0.f,2.5f,point) && point[0]==path[0][0] && point[1]==path[0][1]);
    assert(Prediction_Path_Point(path,20,1.f,-2.5f,point) && point[0]==path[0][0]);
    assert(Prediction_Path_Point(path,20,20.f,2.5f,point) && point[0]==path[20][0]);
    assert(!Prediction_Path_Point(path,20,21.f,0.f,point));
    for (int i=0;i<=20;++i) {path[i][0]=i*10.f;path[i][1]=i*5.f;}
    assert(Prediction_Path_Point(path,20,10.f,1.f,point) && point[0]==110.f && point[1]==55.f);
    std::puts("Prediction calibration follows traced curved/straight paths, preserves vertical phase and exact no-packet position");
}
