// Isolated LAN fixture plugin. Interface order follows the Episode One SDK,
// checked against the installed v34 interface strings and module signatures.
// This DLL is never loaded by Compitator_Ware or installed into normal cstrike.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstddef>
#include <cwchar>
#include <algorithm>

using Factory=void*(__cdecl*)(const char*,int*);
static void Breadcrumb(const char* text)
{
    char root[MAX_PATH]{},path[MAX_PATH]{};
    if(!GetEnvironmentVariableA("V34_OFFLINE_OUTPUT",root,MAX_PATH))return;
    std::snprintf(path,sizeof(path),"%s/fixture-load.txt",root);FILE* file=nullptr;
    if(!fopen_s(&file,path,"a")&&file){std::fprintf(file,"%s\n",text);std::fclose(file);}
}
struct Vec {float x,y,z;};
struct Bot_Command
{
    virtual ~Bot_Command()=default;
    int command=0,tick=0;Vec angles{};float forward=0,side=0,up=0;int buttons=0;
    unsigned char impulse=0;int weapon=0,subtype=0,seed=0;short dx=0,dy=0;bool predicted=false;
};
struct Ray {Vec start{},delta{},offset{},extent{};bool ray=true,swept=true;};
struct Trace
{
    Vec start{},end{},normal{};float plane_distance=0;unsigned char plane_type=0,sign=0,pad[2]{};
    float fraction=1;int contents=0;unsigned short displacement=0;bool all=false,solid=false;
    float left=0;const char* surface=nullptr;short props=0;unsigned short flags=0;
    int group=0;short bone=0;void* entity=nullptr;int hitbox=0;
};
static_assert(sizeof(Ray)==52 && offsetof(Trace,group)==68 && sizeof(Trace)==84);
static_assert(sizeof(Bot_Command)==64);
template<class F> static F Method(void* object,int index){return reinterpret_cast<F>((*static_cast<void***>(object))[index]);}
static bool Module(const wchar_t* name,unsigned stamp,unsigned size)
{
    auto module=reinterpret_cast<const unsigned char*>(GetModuleHandleW(name));if(!module)return false;
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(module);if(dos->e_magic!=IMAGE_DOS_SIGNATURE)return false;
    auto pe=reinterpret_cast<const IMAGE_NT_HEADERS*>(module+dos->e_lfanew);
    return pe->Signature==IMAGE_NT_SIGNATURE && pe->FileHeader.TimeDateStamp==stamp && pe->OptionalHeader.SizeOfImage==size;
}

class Fixture_Plugin
{
    void *Engine=nullptr,*Players=nullptr,*Bots=nullptr,*Entities=nullptr,*Tracer=nullptr,*Bot=nullptr;
    FILE* Output=nullptr;unsigned Frames=0,Scenario=0;bool Active=false;char Directory[MAX_PATH]{};
    void Log(const char* status)
    {if(Output){std::fprintf(Output,"{\"kind\":\"status\",\"status\":\"%s\"}\n",status);std::fflush(Output);}}
    void Command(const char* text)
    {Method<void(__thiscall*)(void*,const char*)>(Engine,36)(Engine,text);}
public:
    virtual bool Load(Factory engine,Factory game)
    {
        Breadcrumb("Load called");
        if(!std::wcsstr(GetCommandLineW(),L"-insecure") || !std::wcsstr(GetCommandLineW(),L"offline-v34"))return false;
        if(!Module(L"engine.dll",0x4b1867fc,0x5ef000) || !Module(L"server.dll",0x4a959276,0x642000))
        {Breadcrumb("module mismatch");return false;}
        Engine=engine("VEngineServer021",nullptr);Tracer=engine("EngineTraceServer003",nullptr);
        Players=game("PlayerInfoManager002",nullptr);Bots=game("BotManager001",nullptr);Entities=game("ServerGameEnts001",nullptr);
        if(!Engine||!Tracer||!Players||!Bots||!Entities){Breadcrumb("missing interface");return false;}
        Method<void(__thiscall*)(void*,char*,int)>(Engine,54)(Engine,Directory,MAX_PATH);
        Breadcrumb(Directory);
        if(!std::strstr(Directory,"offline-v34"))return false;
        char path[MAX_PATH];std::snprintf(path,sizeof(path),"%s/fixture.jsonl",Directory);
        if(fopen_s(&Output,path,"w") || !Output)return false;
        Log("loaded-version-checked");return true;
    }
    virtual void Unload(){if(Output){std::fclose(Output);Output=nullptr;}}
    virtual void Pause(){}
    virtual void UnPause(){}
    virtual const char* GetPluginDescription(){return "v34 isolated authoritative ray fixtures";}
    virtual void LevelInit(const char*){Frames=Scenario=0;Bot=nullptr;Active=true;}
    virtual void ServerActivate(void*,int,int){Active=true;Log("server-active");}
    virtual void GameFrame(bool simulating)
    {
        if(!Active||!simulating||!Output)return;
        ++Frames;
        if(Frames==50)
        {
            Command("sv_lan 1\nsv_cheats 1\nbot_quota 0\nmp_limitteams 0\nmp_autoteambalance 0\nmp_freezetime 0\nmp_roundtime 9\n");
            Bot=Method<void*(__thiscall*)(void*,const char*)>(Bots,1)(Bots,"V34 fixture");
            if(!Bot){Log("bot-create-failed");Command("quit\n");return;}
            auto info=Method<void*(__thiscall*)(void*,void*)>(Players,0)(Players,Bot);
            if(!info){Log("bot-info-failed");Command("quit\n");return;}
            Method<void(__thiscall*)(void*,int)>(info,4)(info,2);
            // Episode One's variadic method is __cdecl with explicit this.
            Method<void(__cdecl*)(void*,void*,const char*,...)>(Engine,38)(Engine,Bot,"joinclass 1");
            Command("mp_restartgame 1\n");Log("bot-created");
        }
        if(Frames<350||!Bot||Frames%4)return;
        auto info=Method<void*(__thiscall*)(void*,void*)>(Players,0)(Players,Bot);
        if(!info)return;
        if(Method<bool(__thiscall*)(void*)>(info,12)(info))
        {
            if(Frames>1800){Log("bot-remained-dead");Command("quit\n");Active=false;}
            return;
        }
        auto controller=Method<void*(__thiscall*)(void*,void*)>(Bots,0)(Bots,Bot);
        auto entity=Method<void*(__thiscall*)(void*,void*)>(Entities,5)(Entities,Bot);
        if(!controller||!entity){Log("bot-adapter-failed");Command("quit\n");Active=false;return;}
        constexpr float pitches[]={-180.0055f,179.9945f,-90.f,90.f};
        const float pitch=pitches[(Scenario/8)%4],yaw=(Scenario%8)*45.f;
        Bot_Command cmd;cmd.command=Frames;cmd.tick=Frames;cmd.angles={pitch,yaw,0};
        Method<void(__thiscall*)(void*,Bot_Command*)>(controller,10)(controller,&cmd);
        const Vec origin=Method<Vec(__thiscall*)(void*)>(info,15)(info);
        unsigned heads=0,bodies=0,misses=0;float minz=10000.f,maxz=-10000.f;
        for(int y=-20;y<=20;y+=2)for(int z=40;z<=86;z+=2)
        {
            Ray ray;ray.start={origin.x-128.f,origin.y+y,origin.z+z};ray.delta={256.f,0,0};Trace trace;
            Method<void(__thiscall*)(void*,const Ray&,unsigned,void*,Trace*)>(Tracer,2)(Tracer,ray,0x4600400bu,entity,&trace);
            if(trace.fraction<1.f && trace.group==1){++heads;minz=(std::min)(minz,float(z));maxz=(std::max)(maxz,float(z));}
            else if(trace.fraction<1.f)++bodies;else ++misses;
        }
        std::fprintf(Output,"{\"kind\":\"server-ray-fixture\",\"scenario\":%u,\"submitted_pitch\":%.6f,\"submitted_yaw\":%.3f,\"origin\":[%.3f,%.3f,%.3f],\"head_rays\":%u,\"body_rays\":%u,\"miss_rays\":%u,\"head_z_min\":%.3f,\"head_z_max\":%.3f,\"provenance\":\"native-server-ClipRayToEntity\"}\n",
            Scenario,pitch,yaw,origin.x,origin.y,origin.z,heads,bodies,misses,minz,maxz);
        std::fflush(Output);
        if(++Scenario==32){Log("complete");Active=false;Command("quit\n");}
    }
    virtual void LevelShutdown(){Active=false;}
    virtual void ClientActive(void*){}
    virtual void ClientDisconnect(void*){}
    virtual void ClientPutInServer(void*,const char*){}
    virtual void SetCommandClient(int){}
    virtual void ClientSettingsChanged(void*){}
    virtual int ClientConnect(bool*,void*,const char*,const char*,char*,int){return 0;}
    virtual int ClientCommand(void*){return 0;}
    virtual int NetworkIDValidated(const char*,const char*){return 0;}
    virtual void OnQueryCvarValueFinished(int,void*,int,const char*,const char*){}
} Plugin;
// Diagnostic: records an access violation of the engine (module, offset and the return addresses on the stack) to
// <V34_OFFLINE_OUTPUT>/fixture-crash.txt, so a startup crash of the isolated game can be placed
static LONG CALLBACK Crash_Logger(EXCEPTION_POINTERS* info)
{
    if(info->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION)return EXCEPTION_CONTINUE_SEARCH;
    char root[MAX_PATH]{},path[MAX_PATH]{};
    if(!GetEnvironmentVariableA("V34_OFFLINE_OUTPUT",root,MAX_PATH))return EXCEPTION_CONTINUE_SEARCH;
    std::snprintf(path,sizeof(path),"%s/fixture-crash.txt",root);FILE* file=nullptr;
    if(fopen_s(&file,path,"a")||!file)return EXCEPTION_CONTINUE_SEARCH;
    auto describe=[&](const void* address)
    {
        HMODULE module=nullptr;char name[MAX_PATH]="?";
        if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,static_cast<LPCSTR>(address),&module))GetModuleFileNameA(module,name,MAX_PATH);
        const char* base=std::strrchr(name,'\\');
        std::fprintf(file,"  %p %s+%x\n",address,base?base+1:name,static_cast<unsigned>(reinterpret_cast<const char*>(address)-reinterpret_cast<const char*>(module)));
    };
    std::fprintf(file,"access violation: write %lu address %p\n",static_cast<unsigned long>(info->ExceptionRecord->ExceptionInformation[0]),
        reinterpret_cast<void*>(info->ExceptionRecord->ExceptionInformation[1]));
    describe(info->ExceptionRecord->ExceptionAddress);
    const auto* stack=reinterpret_cast<const unsigned*>(info->ContextRecord->Esp);
    int shown=0;
    for(int slot=0;slot<512&&shown<24;++slot)
    {
        unsigned value=0;
        if(!ReadProcessMemory(GetCurrentProcess(),stack+slot,&value,sizeof(value),nullptr))break;
        MEMORY_BASIC_INFORMATION memory{};
        if(VirtualQuery(reinterpret_cast<void*>(static_cast<uintptr_t>(value)),&memory,sizeof(memory))&&memory.State==MEM_COMMIT
            &&(memory.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE))&&memory.Type==MEM_IMAGE){describe(reinterpret_cast<void*>(static_cast<uintptr_t>(value)));++shown;}
    }
    std::fclose(file);
    return EXCEPTION_CONTINUE_SEARCH;
}
extern "C" BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID)
{
    if(reason==DLL_PROCESS_ATTACH)
    {
        AddVectoredExceptionHandler(1,Crash_Logger);
        char root[MAX_PATH]{},path[MAX_PATH]{};FILE* file=nullptr;
        if(GetEnvironmentVariableA("V34_OFFLINE_OUTPUT",root,MAX_PATH)){std::snprintf(path,sizeof(path),"%s/fixture-crash.txt",root);
            if(!fopen_s(&file,path,"a")&&file){std::fprintf(file,"attached to pid %lu\n",GetCurrentProcessId());std::fclose(file);}}
    }
    return TRUE;
}
extern "C" __declspec(dllexport) void* CreateInterface(const char* name,int* code)
{
    Breadcrumb(name);
    const bool match=!std::strcmp(name,"ISERVERPLUGINCALLBACKS002")||!std::strcmp(name,"ISERVERPLUGINCALLBACKS001");
    if(code)*code=match?0:1;return match?&Plugin:nullptr;
}
