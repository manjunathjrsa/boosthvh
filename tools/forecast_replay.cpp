#define _CRT_SECURE_NO_WARNINGS
// Same parameter builder and selector as the application, with an engine-free
// observation record. No game DLL or server-authoritative claim is involved.
#include "../src/prediction/Motion_Window.hpp"
#include "../src/prediction/Recent_Curve.hpp"
#include "../src/prediction/Heading_Filter.hpp"
#include "../src/prediction/Forecast_Selection.hpp"
#include <cstdio>
struct {int Integer=1;} Interface_Extrapolate_Recent_Curve;
struct Player_Data_Structure
{
    int Choked_Ticks=0;
    float Update_Velocity[3]{},Update_Cycle_Time=0.f,Prediction_Turn_Rate=0.f,Previous_Turn_Rate=0.f,Turn_Rate=0.f;
    Motion_Window Prediction_Motion_Window;Motion_Arc Prediction_Motion_Arc;Recent_Curve Prediction_Recent_Curve;
};
#include "../src/prediction/Forecast_Runtime.hpp"
int main()
{
    int id,count,horizon;float interval,lead,fire_real,logged[3],truth[3];
    while(std::scanf("%d %d %d %f %f %f %f %f %f %f %f %f",&id,&count,&horizon,&interval,&lead,&fire_real,
        &logged[0],&logged[1],&logged[2],&truth[0],&truth[1],&truth[2])==12)
    {
        if(count<2 || count>32 || horizon<1 || horizon>100 || interval<=0.f)return 2;
        Player_Data_Structure data{};Forecast_Selector selector;Heading_Filter heading{};
        float previous[3]{},time=0.f,previous_real=0.f,dt=0.f;int previous_ground=-1;Forecast_Parameters models[4]{};
        for(int i=0;i<count;++i)
        {
            float simulation,real,position[3];int ground;
            if(std::scanf("%f %f %f %f %f %d",&simulation,&real,&position[0],&position[1],&position[2],&ground)!=6)return 3;
            if(i)
            {
                dt=simulation-time;if(dt<=0.f)return 4;
                float velocity[3];for(int a=0;a<3;++a)velocity[a]=(position[a]-previous[a])/dt;
                const float similarity=Boost_Combat_Policy::Velocity_Similarity(data.Update_Velocity,velocity);
                const float speed=std::hypot(velocity[0],velocity[1]);
                if(i==1 || similarity<.7f || previous_ground!=ground)selector.Reset();
                selector.Observe(simulation,real,position,ground!=0,{1,1,1});
                data.Previous_Turn_Rate=data.Turn_Rate;
                data.Turn_Rate=i>1 ? Boost_Combat_Policy::Turn_Rate(data.Update_Velocity,velocity,(data.Update_Cycle_Time+dt)*.5f):0.f;
                data.Prediction_Turn_Rate=data.Turn_Rate;
                heading.Update(std::atan2(velocity[1],velocity[0])*57.29578f,simulation-dt*.5f);
                const float filtered=heading.Speed/57.29578f;
                if(heading.Samples>=3 && filtered*data.Turn_Rate>0.f && data.Turn_Rate*data.Previous_Turn_Rate>0.f)
                    data.Prediction_Turn_Rate=filtered;
                if(i==1 || similarity<.7f || previous_ground!=ground)data.Prediction_Motion_Arc.Reset();
                if(!ground)data.Prediction_Motion_Arc.Add(position,simulation);
                data.Prediction_Recent_Curve.Add(position,simulation,ground!=0);
                if(previous_ground!=ground)data.Prediction_Motion_Window.Reset();
                data.Prediction_Motion_Window.Add(position,simulation);
                data.Update_Cycle_Time=dt;std::copy(velocity,velocity+3,data.Update_Velocity);
                bool arc=false,recent=false;Forecast_Build_Parameters(data,interval,1000.f,models,arc,recent);
                selector.Stage(simulation,real,interval,horizon,position,ground!=0,{1,1,1},models);
            }
            std::copy(position,position+3,previous);time=simulation;previous_real=real;previous_ground=ground;
        }
        const int chosen=selector.Choose(horizon,previous_ground!=0,models,fire_real);
        float before[2],after[2];
        const int ticks=static_cast<int>(lead/interval+.5f);
        if(!Forecast_Selector::Point(models[0],interval,(std::max)(1,ticks),previous,before)
            ||!Forecast_Selector::Point(models[chosen],interval,(std::max)(1,ticks),previous,after))return 5;
        const float bx=logged[0]-truth[0],by=logged[1]-truth[1],bz=logged[2]-truth[2];
        const float ax=bx+after[0]-before[0],ay=by+after[1]-before[1];
        std::printf("%d %d %.6f %.6f %u\n",id,chosen,std::sqrt(bx*bx+by*by+bz*bz),std::sqrt(ax*ax+ay*ay+bz*bz),selector.Completed);
        (void)previous_real;
    }
}
