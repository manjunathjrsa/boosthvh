#include "../src/anti_aim/Classic_Global_Defense.hpp"
#include <cassert>
#include <cstdio>

Defense_Context Command(bool firing=false,int movement=3,unsigned epoch=7)
{
    Defense_Context c;
    c.Configuration=epoch; c.Classic=true; c.Movement=movement;
    c.Firing=true; // Conservative packet tag: the group contains a shot.
    c.Classic_Global_Profile=false; // Packet-wide exclusion remains intact.
    c.Command_State_Known=true; c.Command_Firing=firing; c.Command_Global_Profile=!firing;
    c.Classic_Side=-1.f; c.Classic_Pitch_Down=0;
    return c;
}
int main()
{
    Defense_Submission_History pending;
    const float origin[3]={1.f,2.f,3.f};float submitted_origin[3];Defense_Context submitted;
    for(unsigned input=10;input<14;++input)pending.Stage(input,Command(input==11),origin);
    assert(pending.Submit(10,14,1.f,submitted,submitted_origin));
    assert(submitted.Firing && !submitted.Classic_Global_Profile); // No relabeling as a clean AA packet.
    assert(submitted.Packet_Known_Commands==4 && submitted.Packet_Commands==4);
    assert(submitted.Packet_Global_Rows[3].Mass==.75f && submitted.Packet_Firing_Mass==.25f);
    assert(submitted.Packet_Global_Rows[3].Joint[0][0]==.75f);
    Defense_History history;history.Record_Context(submitted);
    Classic_Defense_Feedback feedback,legacy;
    feedback.Capture(history,1.f,1.2f,7,true);legacy.Capture(history,1.f,1.2f,7,false);
    assert(std::fabs(feedback.Global_Rows[3].Mass-.75f)<.0001f && legacy.Global_Rows[3].Mass==0.f);
    assert(feedback.Cohort==Classic_Defense_Cohort::Firing && !feedback.Side_Known);
    Classic_Global_Defense_Policy policy;
    assert(policy.Observe(feedback,true));assert(std::fabs(policy.Rows[3].Joint[0].Shots[0]-.75f)<.0001f);
    // Missing/previously consumed backups keep their mass unassigned.
    pending.Stage(23,Command(),origin);
    assert(pending.Submit(20,24,2.f,submitted,submitted_origin));
    assert(submitted.Packet_Known_Commands==1 && submitted.Packet_Global_Rows[3].Mass==.25f);
    assert(!pending.Submit(20,24,2.1f,submitted,submitted_origin) && !submitted.Packet_Command_Summary);
    // Movement changes and another configuration cannot be assigned to a current row.
    pending.Stage(30,Command(false,0),origin);pending.Stage(31,Command(false,3,6),origin);
    auto manual=Command();manual.Command_Global_Profile=false;
    pending.Stage(32,manual,origin);pending.Stage(33,Command(false,3),origin);
    assert(pending.Submit(30,34,3.f,submitted,submitted_origin));
    assert(submitted.Packet_Known_Commands==3 && submitted.Packet_Global_Rows[0].Mass==.25f);
    assert(submitted.Packet_Global_Rows[3].Mass==.25f && submitted.Packet_Firing_Mass==0.f);
    // Unknown pitch can inform side exposure but cannot invent joint evidence.
    auto unknown_pitch=Command();unknown_pitch.Classic_Pitch_Down=-1;
    pending.Stage(40,unknown_pitch,origin);
    assert(pending.Submit(40,41,4.f,submitted,submitted_origin));
    assert(submitted.Packet_Global_Rows[3].Side[0]==1.f && submitted.Packet_Global_Rows[3].Joint[0][0]==0.f);
    // A missing terminal command never borrows earlier command evidence.
    pending.Stage(50,Command(),origin);
    assert(!pending.Submit(50,52,5.f,submitted,submitted_origin) && !submitted.Packet_Command_Summary);
    std::puts("Command exposure: mixed shots recover only AA mass; gaps, epochs and unknown terminal state stay unassigned");
}
