#pragma once
// Captured client-record geometry only. No SetupBones, world traces or pose
// writes. Bounded to two complete record sets per second for focused players.
inline void Head_Trace_Capture(const Statistics_Shot_Structure* shot,const Lag_Record_Structure* record,
    int candidate,const float* eye,const float* ray,float range)
{
    if(!shot || !record || Interface_Opponent_Capture.Integer!=1 || shot->Target<=0 || shot->Target>=65
        || !Opponent_Capture.Slots[shot->Target].Bound || !shot->Head_Ray.Valid || candidate<0
        || candidate>=record->Candidate_Count || record->Hitbox_Count<1 || record->Hitbox_Count>Lag_Records_Maximum_Hitboxes)return;
    const float now=(*(Global_Variables_Structure**)607726732)->Real_Time;
    static float window=-100.f,next_drop=0.f;static unsigned written=0,dropped=0;
    if(now<window || now>=window+1.f){window=now;written=0;}
    if(written>=2)
    {
        ++dropped;
        if(now>=next_drop){Statistics_Log("HEAD GEOMETRY DROPS -> %u sets omitted by two-per-second diagnostic budget",dropped);next_drop=now+10.f;}
        return;
    }
    ++written;
    static const unsigned long long run=[](){FILETIME time;GetSystemTimeAsFileTime(&time);return (static_cast<unsigned long long>(time.dwHighDateTime)<<32)|time.dwLowDateTime;}();
    for(int box=0;box<record->Hitbox_Count;++box)
    {
        const auto& m=record->Matrix[candidate][box];const auto* lo=record->Minimum[box];const auto* hi=record->Maximum[box];
        Statistics_Log("HEAD BOX JSON -> {\"version\":2,\"run\":\"%016llX\",\"session\":%u,\"serial\":%d,\"target\":%d,\"epoch\":%u,\"revision\":%u,\"box\":%d,\"group\":%d,\"min\":[%.9g,%.9g,%.9g],\"max\":[%.9g,%.9g,%.9g],\"matrix\":[%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g]}",
            run,V7_Session,shot->Serial,shot->Target,shot->Model_Epoch,shot->Resolver_Revision,box,record->Group[box],
            lo[0],lo[1],lo[2],hi[0],hi[1],hi[2],m[0][0],m[0][1],m[0][2],m[0][3],m[1][0],m[1][1],m[1][2],m[1][3],m[2][0],m[2][1],m[2][2],m[2][3]);
    }
    Statistics_Log("HEAD RAY JSON -> {\"version\":2,\"run\":\"%016llX\",\"session\":%u,\"serial\":%d,\"target\":%d,\"epoch\":%u,\"revision\":%u,\"boxes\":%d,\"simulation\":%.6f,\"candidate\":%d,\"input\":%d,\"eye\":[%.9g,%.9g,%.9g],\"ray\":[%.9g,%.9g,%.9g],\"range\":%.9g,\"provenance\":\"captured-client-record\",\"budget_drops\":%u}",
        run,V7_Session,shot->Serial,shot->Target,shot->Model_Epoch,shot->Resolver_Revision,record->Hitbox_Count,
        record->Simulation_Time,candidate,shot->Input_Command,eye[0],eye[1],eye[2],ray[0],ray[1],ray[2],range,dropped);
}
