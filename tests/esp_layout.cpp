#include "../src/render/ESP_Layout.hpp"
#include "../src/core/Frame_Work.hpp"
#include <cstdio>
#include <cstdlib>
#include <cwchar>
void Check(bool ok,const char* reason){if(!ok){std::printf("FAIL %s\n",reason);std::exit(1);}}
__declspec(noinline) void Inject_NaN(float* value){volatile unsigned bits=0x7fc00000u;unsigned observed=bits;std::memcpy(value,&observed,4);}
int main(){
    using namespace ESP_Layout;
    float matrix[16]{};matrix[0]=1;matrix[6]=1;matrix[13]=1;
    for(int width : {640,800,1280,1920,3840}){
        const int height=width*9/16;
        float feet[3]{0,100000,0},head[3]{0,100000,73};
        const auto p=Project(matrix,feet,width,height),t=Project(matrix,head,width,height);
        auto b=Readable_Box(t,p,width,height);
        Check(b.Valid&&b.Bottom-b.Top>=18&&b.Right-b.Left>=8,"far enemy remains readable without an extra bone build");
        float side[3]{1000,100,0};auto off=Project(matrix,side,width,height);float edge[2];
        Check(!Readable_Box(off,off,width,height).Valid&&Edge_Marker(off,width,height,edge),"off-screen enemy gets an edge marker");
        Check(edge[0]>=0&&edge[0]<=width&&edge[1]>=0&&edge[1]<=height,"marker remains in viewport");
        float behind[3]{0,-100,0};auto rear=Project(matrix,behind,width,height);
        Check(rear.Valid&&!rear.Front&&Edge_Marker(rear,width,height,edge)&&edge[1]>height*.5f,"rear enemy is marked below center");
    }
    float point[3]{0,100,0};Inject_NaN(&point[0]);
    Check(!Project(matrix,point,1920,1080).Valid,"nonfinite network origin rejected under fast math");
    point[0]=0;Inject_NaN(&matrix[0]);Check(!Project(matrix,point,1920,1080).Valid,"nonfinite matrix rejected before projection");
    matrix[0]=1;Check(!Project(nullptr,point,1920,1080).Valid&&!Project(matrix,point,0,0).Valid,"unavailable projection inputs rejected");
    Observation seen;Check(!seen.Recent(1,8),"never-received enemy has no invented position");
    seen.Reset(123,1,2);Check(seen.Capture(point,10)&&seen.Recent(10.5f,8),"last received origin is retained");
    Check(seen.Matches(123,1,2)&&!seen.Matches(124,1,2)&&!seen.Matches(123,2,2)&&!seen.Matches(123,1,3),"entity/session/epoch identity is explicit");
    Check(!seen.Recent(19,8)&&!seen.Recent(9,8)&&!seen.Recent(10,0),"expired, rewound and disabled history is hidden");
    seen.Reset(124,1,2);Check(!seen.Known,"slot reuse clears old positions");
    wchar_t label[48];Weapon_Label("CWeaponScout",label,48);Check(std::wcscmp(label,L"SCOUT")==0,"scout label");
    Weapon_Label("CDEagle",label,48);Check(std::wcscmp(label,L"DEAGLE")==0,"deagle label");
    Weapon_Label("CHEGrenade",label,48);Check(std::wcscmp(label,L"HE GRENADE")==0,"grenade label");
    Weapon_Label(nullptr,label,48);Check(std::wcscmp(label,L"WEAPON ?")==0,"missing metadata stays unknown");
    wchar_t tiny[4];Weapon_Label("CWeaponG3SG1",tiny,4);Check(tiny[3]==0,"bounded weapon text is terminated");
    Paint_Gate gate;Check(gate.Take(1,1)&&!gate.Take(1,1)&&gate.Take(2,1)&&gate.Take(1,1)&&gate.Take(1,2),"paint renders once per frame, including rewind and session changes");
    Visual_Work_Limiter work;work.Begin(1,1,10);
    Check(work.Take_Metadata(10)&&work.Take_Metadata(10)&&!work.Take_Metadata(10),"metadata is bounded to two refreshes per frame");
    work.Begin(2,1,11);Check(!work.Take_Metadata(11.31),"metadata respects cosmetic deadline");
    std::puts("PASS ESP: five viewports, distant boxes, front/rear edge markers, unavailable inputs, stale-position identity/expiry, weapon labels, once-per-frame paint and metadata bounds.");
}
