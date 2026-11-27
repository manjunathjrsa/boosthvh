// ESP uses the main HUD paint; the crosshair hook is a fallback only.
#include "ESP_Layout.hpp"
#include "../core/Frame_Work.hpp"

__int8 Visuals_World_To_Screen(float* matrix,float* point,int width,int height,float* screen) {
    const auto p=ESP_Layout::Project(matrix,point,width,height);
    if(!p.Valid||!p.Front)return 0;
    screen[0]=p.X;screen[1]=p.Y;return 1;
}
struct Visuals_Player_Sample {
    ESP_Layout::Observation Track;
    float Head_Time=-1.f,Visibility_Time=-1.f,Name_Time=-1.f,Weapon_Time=-1.f;
    float Offset[3]{},Visibility_Eye[3]{},Visibility_Head[3]{};
    bool Have_Head=false,Visible=false,Have_Health=false;
    int Health=100;
    wchar_t Name[64]{},Weapon[48]{};
};
Visuals_Player_Sample Visuals_Samples[65];
Visual_Work_Limiter Visuals_Work;
unsigned int Visuals_Bone_Builds=0,Visuals_Head_Reused=0,Visuals_Deferred=0,Visuals_Culled=0;
unsigned int Visuals_Boxes=0,Visuals_Edges=0,Visuals_Last_Seen=0,Visuals_Metadata=0,Visuals_Expired=0;
void Visuals_Draw_ESP_Players();
void Visuals_Draw_ESP() {
    if(Interface_ESP.Integer==0||!*(void**)607867332)return;
    const auto* globals=*(Global_Variables_Structure**)607726732;
    if(!globals)return;
    static ESP_Layout::Paint_Gate gate;
    if(!gate.Take(globals->Frame_Count,V7_Session))return;
    const double start=Statistics_Perf_Now();
    Visuals_Draw_ESP_Players();Statistics_Perf_Add(Statistics_Perf_Visuals,start);
}
void Visuals_Draw_ESP_Players() {
    void* local=*(void**)607867332;if(!local)return;
    void* engine=(void*)540435380;
    using Matrix_Type=float*(__thiscall**)(void*);
    float* matrix=(*Matrix_Type(*(unsigned int*)engine+38*4))(engine);if(!matrix)return;
    using Screen_Type=int(__cdecl*)(int*,int*);
    int width=0,height=0;Screen_Type(605442480)(&width,&height);if(width<64||height<64)return;
    void* surface=*(void**)608279384;if(!surface)return;
    auto method=[&](unsigned offset){return *(unsigned int*)surface+offset;};
    using Color_Type=void(__thiscall**)(void*,int,int,int,int);
    using Rect_Type=void(__thiscall**)(void*,int,int,int,int);
    using Font_Type=void(__thiscall**)(void*,unsigned);
    using Text_Pos_Type=void(__thiscall**)(void*,int,int);
    using Print_Type=void(__thiscall**)(void*,const wchar_t*,int,int);
    using Text_Size_Type=void(__thiscall**)(void*,unsigned,const wchar_t*,int*,int*);
    const unsigned font=Surface_Font();
    auto rect=[&](bool filled,int x0,int y0,int x1,int y1,int r,int g,int b,int alpha=255){
        if(x1<=x0||y1<=y0)return;
        (*Color_Type(method(0x2C)))(surface,r,g,b,alpha);
        (*Rect_Type(method(filled?0x30:0x38)))(surface,x0,y0,x1,y1);
    };
    auto text=[&](const wchar_t* value,int center,int y,int r,int g,int b,int alpha=255){
        if(!value||!value[0])return;
        int wide=0,tall=0;(*Text_Size_Type(method(0x120)))(surface,font,value,&wide,&tall);
        const int x=std::clamp(center-wide/2,4,(std::max)(4,width-wide-4));
        y=std::clamp(y,2,(std::max)(2,height-tall-2));
        const int length=(int)wcslen(value);
        (*Font_Type(method(0x44)))(surface,font);
        (*Color_Type(method(0x4C)))(surface,0,0,0,alpha);
        (*Text_Pos_Type(method(0x50)))(surface,x+1,y+1);(*Print_Type(method(0x58)))(surface,value,length,0);
        (*Color_Type(method(0x4C)))(surface,r,g,b,alpha);
        (*Text_Pos_Type(method(0x50)))(surface,x,y);(*Print_Type(method(0x58)))(surface,value,length,0);
    };
    auto* globals=*(Global_Variables_Structure**)607726732;
    const float now=globals->Real_Time;
    const float last_seen=Combat_Angle_Finite(Interface_ESP_Last_Seen.Floating_Point)
        ?std::clamp(Interface_ESP_Last_Seen.Floating_Point,0.f,15.f):8.f;
    const int count=std::clamp(globals->Maximum_Clients,0,64);
    float* local_origin=(float*)((unsigned int)local+668);
    using Eye_Type=void(__thiscall*)(void*,float*);
    float eye[3];Eye_Type(604058320)(local,eye);
    static Visual_Player_Order order;order.Begin(count);
    Visuals_Work.Begin(globals->Frame_Count,V7_Session,Statistics_Perf_Now());
    for(int visit=0;visit<count;++visit){
        const int number=order.At(visit,count);
        void* entity=*(void**)((unsigned int)607973860+((number-4097)<<4));
        auto& sample=Visuals_Samples[number];
        if(!entity||entity==local){sample={};continue;}
        if(!sample.Track.Matches((std::uintptr_t)entity,V7_Session,V7_Model_Epoch[number])){
            sample={};sample.Track.Reset((std::uintptr_t)entity,V7_Session,V7_Model_Epoch[number]);
        }
        if(*(unsigned char*)((unsigned int)entity+135)!=0
            ||*(int*)((unsigned int)entity+144)==*(int*)((unsigned int)local+144)) {sample={};continue;}
        const bool dormant=*(unsigned char*)((unsigned int)entity+320)!=0;
        if(!dormant){
            const float* origin=(float*)((unsigned int)entity+668);
            if(!sample.Track.Capture(origin,now))continue;
            sample.Have_Health=Players_Data[number].Health>0;
            sample.Health=std::clamp(Players_Data[number].Health,1,100);
            const bool name_due=sample.Name_Time<0||now<sample.Name_Time||now-sample.Name_Time>=.5f;
            const bool weapon_due=sample.Weapon_Time<0||now<sample.Weapon_Time||now-sample.Weapon_Time>=.2f;
            if((name_due||weapon_due)&&Visuals_Work.Take_Metadata(Statistics_Perf_Now())){
                order.Served(number,count);++Visuals_Metadata;
                if(name_due){char name[132]{};Statistics_Get_Name(number,name);
                    if(!MultiByteToWideChar(CP_UTF8,0,name,-1,sample.Name,64))sample.Name[0]=0;
                    sample.Name[63]=0;sample.Name_Time=now;}
                if(weapon_due){using Weapon_Type=void*(__thiscall*)(void*);
                    char name[48]{};V7_Read_Weapon_Class(Weapon_Type(604036352)(entity),name);
                    ESP_Layout::Weapon_Label(name,sample.Weapon,48);sample.Weapon_Time=now;}
            }
        }else if(!sample.Track.Recent(now,last_seen)) {++Visuals_Expired;continue;}
        if(!sample.Track.Known)continue;
        float origin[3];for(int a=0;a<3;++a)origin[a]=sample.Track.Origin[a];
        float head[3]={origin[0],origin[1],origin[2]+64.f};
        if(sample.Have_Head)for(int a=0;a<3;++a)head[a]=origin[a]+sample.Offset[a];
        float top[3]={origin[0],origin[1],head[2]+9.f};
        auto projected_top=ESP_Layout::Project(matrix,top,width,height);
        const auto projected_feet=ESP_Layout::Project(matrix,origin,width,height);
        auto box=ESP_Layout::Readable_Box(projected_top,projected_feet,width,height);
        if(!box.Valid&&Interface_ESP_Offscreen.Integer==0){++Visuals_Culled;continue;}
        bool has_head=!dormant&&sample.Have_Head&&now>=sample.Head_Time&&now-sample.Head_Time<=.15f;
        if(box.Valid&&!dormant){
            if(!sample.Have_Head||now<sample.Head_Time||now-sample.Head_Time>=1.f/30.f){
                if(Visuals_Work.Take(Statistics_Perf_Now())){
                    order.Served(number,count);Studio_Model_View model;
                    using Setup_Type=__int8(__thiscall*)(void*,void*,int,int,float);
                    static float bones[128][3][4];++Visuals_Bone_Builds;
                    if(model.Read(entity)&&model.Head>=0&&Setup_Type(604209888)((void*)((unsigned int)entity+4),bones,128,Studio_Bones_Hitbox,globals->Time)){
                        float center[3];for(int a=0;a<3;++a)center[a]=(model.Minimum(model.Head)[a]+model.Maximum(model.Head)[a])*.5f;
                        for(int a=0;a<3;++a){sample.Offset[a]=bones[model.Head_Bone][a][3]-origin[a];
                            for(int k=0;k<3;++k)sample.Offset[a]+=bones[model.Head_Bone][a][k]*center[k];}
                        sample.Have_Head=true;sample.Head_Time=now;
                    }
                }else ++Visuals_Deferred;
            }
            has_head=sample.Have_Head&&now>=sample.Head_Time&&now-sample.Head_Time<=.15f;
            if(has_head){for(int a=0;a<3;++a)head[a]=origin[a]+sample.Offset[a];++Visuals_Head_Reused;}
            top[2]=head[2]+9.f;projected_top=ESP_Layout::Project(matrix,top,width,height);
            box=ESP_Layout::Readable_Box(projected_top,projected_feet,width,height);
            float view_delta=0.f,head_delta=0.f;
            for(int a=0;a<3;++a){view_delta+=(eye[a]-sample.Visibility_Eye[a])*(eye[a]-sample.Visibility_Eye[a]);
                head_delta+=(head[a]-sample.Visibility_Head[a])*(head[a]-sample.Visibility_Head[a]);}
            if((sample.Visibility_Time<0||now<sample.Visibility_Time||now-sample.Visibility_Time>=1.f/30.f||view_delta>1.f||head_delta>1.f)
                &&Visuals_Work.Take_Trace(Statistics_Perf_Now())){
                Autowall_Trace_Structure trace;Autowall_Trace_Line(eye,head,local,&trace);
                sample.Visible=trace.Fraction==1.f||trace.Entity==entity;sample.Visibility_Time=now;
                __builtin_memcpy(sample.Visibility_Eye,eye,sizeof(eye));__builtin_memcpy(sample.Visibility_Head,head,sizeof(head));
            }
        }
        const bool visible=!dormant&&sample.Visible&&now>=sample.Visibility_Time&&now-sample.Visibility_Time<.15f;
        const int red=dormant?145:255,green=dormant?155:visible?40:210,blue=dormant?175:visible?40:0,alpha=dormant?185:255;
        float squared=0.f;for(int a=0;a<3;++a)squared+=(origin[a]-local_origin[a])*(origin[a]-local_origin[a]);
        const float distance=std::sqrt(squared)*.0254f;
        wchar_t fallback[64];swprintf_s(fallback,64,L"Enemy #%d",number);
        const wchar_t* name=sample.Name[0]?sample.Name:fallback;
        const wchar_t* weapon=sample.Weapon[0]?sample.Weapon:L"WEAPON ?";
        wchar_t info[96]{};
        if(dormant){swprintf_s(info,96,L"LAST SEEN %.1fs | %.0fm",now-sample.Track.Time,distance);++Visuals_Last_Seen;}
        else if(sample.Have_Health)swprintf_s(info,96,L"%d hp | %.0fm",sample.Health,distance);
        else swprintf_s(info,96,L"? hp | %.0fm",distance);
        if(box.Valid){
            ++Visuals_Boxes;
            rect(false,box.Left-1,box.Top-1,box.Right+1,box.Bottom+1,0,0,0,200);
            rect(false,box.Left,box.Top,box.Right,box.Bottom,red,green,blue,alpha);
            if(sample.Have_Health){const int bar=(box.Bottom-box.Top)*sample.Health/100;
                rect(true,box.Left-6,box.Top-1,box.Left-2,box.Bottom+1,0,0,0,200);
                rect(true,box.Left-5,box.Bottom-bar,box.Left-3,box.Bottom,255-sample.Health*255/100,sample.Health*255/100,0,alpha);}
            if(has_head){const auto dot=ESP_Layout::Project(matrix,head,width,height);
                if(dot.Valid&&dot.Front&&dot.X>=2&&dot.X<width-2&&dot.Y>=2&&dot.Y<height-2){
                    rect(true,(int)dot.X-2,(int)dot.Y-2,(int)dot.X+3,(int)dot.Y+3,0,0,0);
                    rect(true,(int)dot.X-1,(int)dot.Y-1,(int)dot.X+2,(int)dot.Y+2,255,255,255);}}
            const int center=(box.Left+box.Right)/2;text(name,center,box.Top-16,235,240,255,alpha);
            text(info,center,box.Bottom+3,red,green,blue,alpha);
            if(Interface_ESP_Weapon.Integer)text(weapon,center,box.Bottom+17,210,220,235,alpha);
        }else if(Interface_ESP_Offscreen.Integer){
            float edge[2];if(!ESP_Layout::Edge_Marker(projected_feet,width,height,edge))continue;
            ++Visuals_Edges;++Visuals_Culled;const int x=(int)edge[0],y=(int)edge[1];
            rect(true,x-5,y-5,x+6,y+6,0,0,0,200);rect(true,x-3,y-3,x+4,y+4,red,green,blue,alpha);
            text(name,x,y-21,220,230,245,alpha);text(info,x,y+9,red,green,blue,alpha);
            if(Interface_ESP_Weapon.Integer)text(weapon,x,y+23,210,220,235,alpha);
        }
    }
    order.End();
    static float next_log=-100.f;
    if(now>=next_log||now<next_log-11.f){
        Statistics_Log("RENDER WORK -> ESP head builds %u cached draws %u | refreshes deferred %u offscreen players skipped %u | metadata refreshes %u | box draws %u edge markers %u last-seen draws %u expired samples %u | max 1 bone, 4 traces and 2 metadata refreshes per frame; .30 ms cooperative budget",
            Visuals_Bone_Builds,Visuals_Head_Reused,Visuals_Deferred,Visuals_Culled,Visuals_Metadata,Visuals_Boxes,Visuals_Edges,Visuals_Last_Seen,Visuals_Expired);
        Visuals_Bone_Builds=Visuals_Head_Reused=Visuals_Deferred=Visuals_Culled=Visuals_Metadata=Visuals_Boxes=Visuals_Edges=Visuals_Last_Seen=Visuals_Expired=0;
        next_log=now+10.f;
    }
}
