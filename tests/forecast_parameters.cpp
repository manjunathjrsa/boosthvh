#include "../src/prediction/Motion_Window.hpp"
#include "../src/prediction/Recent_Curve.hpp"
#include "../src/prediction/Forecast_Selection.hpp"
#include <cassert>
#include <cstdio>
struct {int Integer=0;} Interface_Extrapolate_Recent_Curve;
struct Player_Data_Structure
{
    int Choked_Ticks=0;
    float Update_Velocity[3]{},Update_Cycle_Time=0.f,Prediction_Turn_Rate=0.f,Previous_Turn_Rate=0.f,Turn_Rate=0.f;
    Motion_Window Prediction_Motion_Window{};Motion_Arc Prediction_Motion_Arc;Recent_Curve Prediction_Recent_Curve;
};
#include "../src/prediction/Forecast_Runtime.hpp"
int main()
{
    Player_Data_Structure data{};data.Update_Velocity[0]=100.f;data.Choked_Ticks=9;
    Forecast_Parameters models[4];bool arc=false,recent=false;
    Forecast_Build_Parameters(data,.01f,1000.f,models,arc,recent);
    assert(models[0].Valid && models[0].Velocity[0]==100.f && std::fabs(models[0].Velocity[2]+40.f)<.0001f);
    assert(!models[3].Valid && !arc && !recent);
    data.Update_Cycle_Time=.05f;
    Forecast_Build_Parameters(data,.01f,1000.f,models,arc,recent);
    assert(std::fabs(models[0].Velocity[2]+20.f)<.0001f);
    for(int i=0;i<3;++i){float position[3]={i*10.f,0.f,0.f};data.Prediction_Motion_Window.Add(position,1.f+i*.05f);}
    Forecast_Build_Parameters(data,.01f,1000.f,models,arc,recent);
    assert(std::fabs(models[0].Velocity[0]-200.f)<.001f && models[1].Velocity[0]==100.f);
    assert(std::fabs(models[0].Velocity[2]+20.f)<.0001f);
    data.Prediction_Motion_Window.Reset();data.Update_Velocity[0]=1000.f;data.Update_Cycle_Time=.1f;
    data.Prediction_Turn_Rate=data.Previous_Turn_Rate=data.Turn_Rate=.5f;
    Forecast_Build_Parameters(data,.01f,1000.f,models,arc,recent);
    assert(std::fabs(models[0].Velocity[1]-25.f)<.001f && std::fabs(models[0].Velocity[2]+40.f)<.0001f);
    // r12.9.11: fitted circles (recent arc / validated short arc) never replace the live chord-turn forecast
    {
        Player_Data_Structure circle{};Interface_Extrapolate_Recent_Curve.Integer=1;
        for(int i=0;i<16;++i)
        {
            const float angle=i*.05f,position[3]={300.f*std::sin(angle),300.f-300.f*std::cos(angle),0.f};
            circle.Prediction_Motion_Arc.Add(position,1.f+i*.05f);circle.Prediction_Recent_Curve.Add(position,1.f+i*.05f,false);
        }
        circle.Update_Velocity[0]=300.f;circle.Update_Cycle_Time=.05f;
        circle.Prediction_Turn_Rate=circle.Previous_Turn_Rate=circle.Turn_Rate=.8f;
        Forecast_Build_Parameters(circle,.01f,1000.f,models,arc,recent);
        assert(!arc && !recent && models[0].Valid && models[2].Valid);
        assert(models[0].Turn==models[2].Turn && models[0].Velocity[0]==models[2].Velocity[0] && models[0].Velocity[1]==models[2].Velocity[1]);
        Interface_Extrapolate_Recent_Curve.Integer=0;
    }
    volatile unsigned bits=0x7fc00000u;unsigned copy=bits;std::memcpy(&data.Update_Velocity[0],&copy,4);
    Forecast_Build_Parameters(data,.01f,1000.f,models,arc,recent);assert(!models[0].Valid);
    std::puts("forecast_parameters: cycle fallback, endpoint velocity, vertical preservation and finite validation passed");
}
