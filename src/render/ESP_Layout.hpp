#pragma once
#include "../aim/Combat_Angles.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ESP_Layout {
struct Projection {
    float X=0.f,Y=0.f,Clip_X=0.f,Clip_Y=0.f,W=0.f;
    bool Valid=false,Front=false;
};
inline Projection Project(const float* matrix,const float* point,int width,int height) {
    Projection p;
    if(!matrix||!point||width<64||height<64)return p;
    for(int a=0;a<16;++a)if(!Combat_Angle_Finite(matrix[a]))return p;
    for(int a=0;a<3;++a)if(!Combat_Angle_Finite(point[a]))return p;
    p.Clip_X=matrix[0]*point[0]+matrix[1]*point[1]+matrix[2]*point[2]+matrix[3];
    p.Clip_Y=matrix[4]*point[0]+matrix[5]*point[1]+matrix[6]*point[2]+matrix[7];
    p.W=matrix[12]*point[0]+matrix[13]*point[1]+matrix[14]*point[2]+matrix[15];
    if(!Combat_Angle_Finite(p.Clip_X)||!Combat_Angle_Finite(p.Clip_Y)||!Combat_Angle_Finite(p.W))return p;
    p.Valid=true;p.Front=p.W>=.001f;
    if(p.Front){p.X=width*.5f+p.Clip_X/p.W*width*.5f;p.Y=height*.5f-p.Clip_Y/p.W*height*.5f;
        p.Valid=Combat_Angle_Finite(p.X)&&Combat_Angle_Finite(p.Y);}
    return p;
}
struct Box {int Left=0,Top=0,Right=0,Bottom=0;bool Valid=false;};
inline Box Readable_Box(const Projection& top,const Projection& feet,int width,int height) {
    Box b;
    if(!top.Valid||!feet.Valid||!top.Front||!feet.Front||width<64||height<64)return b;
    const float h=std::clamp(std::fabs(feet.Y-top.Y),18.f,(float)height*2.f);
    const float w=(std::max)(8.f,h*.5f),left=feet.X-w*.5f,right=feet.X+w*.5f;
    const float bottom=feet.Y,y=bottom-h;
    if(right<2.f||left>width-2.f||bottom<2.f||y>height-2.f)return b;
    b.Left=(int)std::clamp(left,2.f,(float)width-3.f);b.Right=(int)std::clamp(right,3.f,(float)width-2.f);
    b.Top=(int)std::clamp(y,2.f,(float)height-3.f);b.Bottom=(int)std::clamp(bottom,3.f,(float)height-2.f);
    b.Valid=b.Right>b.Left&&b.Bottom>b.Top;return b;
}
inline bool Edge_Marker(const Projection& p,int width,int height,float* out) {
    if(!p.Valid||width<64||height<64)return false;
    float dx=p.Clip_X*width,dy=-p.Clip_Y*height;
    if(std::fabs(dx)+std::fabs(dy)<.001f)dy=1.f; // directly behind the camera
    const float inset_x=(std::min)(100.f,width*.2f),inset_y=(std::min)(80.f,height*.2f);
    const float horizontal=width*.5f-inset_x,vertical=height*.5f-inset_y;
    float scale=1e20f;
    if(std::fabs(dx)>.00001f)scale=(std::min)(scale,horizontal/std::fabs(dx));
    if(std::fabs(dy)>.00001f)scale=(std::min)(scale,vertical/std::fabs(dy));
    out[0]=std::clamp(width*.5f+dx*scale,inset_x,width-inset_x);
    out[1]=std::clamp(height*.5f+dy*scale,inset_y,height-inset_y);
    return Combat_Angle_Finite(out[0])&&Combat_Angle_Finite(out[1]);
}
struct Observation {
    std::uintptr_t Entity=0;unsigned int Session=0,Epoch=0;
    float Time=-1.f,Origin[3]{};bool Known=false;
    bool Matches(std::uintptr_t entity,unsigned int session,unsigned int epoch)const{
        return Entity==entity&&Session==session&&Epoch==epoch;
    }
    void Reset(std::uintptr_t entity,unsigned int session,unsigned int epoch){*this={};Entity=entity;Session=session;Epoch=epoch;}
    bool Capture(const float* origin,float now){
        if(!Combat_Angle_Finite(now))return false;
        for(int a=0;a<3;++a)if(!Combat_Angle_Finite(origin[a]))return false;
        for(int a=0;a<3;++a)Origin[a]=origin[a];Time=now;Known=true;return true;
    }
    bool Recent(float now,float lifetime)const{
        return Known&&Combat_Angle_Finite(now)&&Combat_Angle_Finite(lifetime)&&lifetime>0.f&&now>=Time&&now-Time<=lifetime;
    }
};
struct Paint_Gate {
    int Frame=-1;unsigned int Session=0;
    bool Take(int frame,unsigned int session){
        if(frame<0||(frame==Frame&&session==Session))return false;
        Frame=frame;Session=session;return true;
    }
};
inline void Weapon_Label(const char* name,wchar_t* out,std::size_t count){
    if(!out||!count)return;
    const char* text="WEAPON ?";
    if(name&&name[0]){
        if(std::strcmp(name,"CHEGrenade")==0)text="HE GRENADE";
        else if(std::strcmp(name,"CSmokeGrenade")==0)text="SMOKE";
        else if(std::strncmp(name,"CWeapon",7)==0)text=name+7;
        else text=name[0]=='C'?name+1:name;
    }
    std::size_t i=0;for(;text[i]&&i+1<count;++i){const char c=text[i];out[i]=c>='a'&&c<='z'?c-'a'+'A':c=='_'?' ':c;}
    out[i]=0;
}
}
