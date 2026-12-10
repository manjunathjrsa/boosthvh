#include "../src/aim/Head_Point.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    float matrix[3][4]={{1.f,0.f,0.f,100.f},{0.f,1.f,0.f,0.f},{0.f,0.f,1.f,64.f}};
    float low[3]={-4.f,-4.f,-4.f},high[3]={4.f,4.f,4.f};
    Head_Point_Policy policy; policy.Search=true; policy.Height=.55f; policy.Arm=2; policy.Pitch_Class=1;
    Head_Point_Choice choices[5],best;
    const int count=Head_Vertical_Choices(matrix,low,high,policy,choices);
    assert(count==5 && choices[0].Height==.55f && choices[0].Height_Arm==2);
    for(int i=0;i<count;++i)
    {
        choices[i].Score=1.f;
        if(Head_Point_Better(choices[i],best)) best=choices[i];
        if(i) assert(choices[i].Height_Arm==-1);
    }
    assert(best.Height==.5f && best.Point_Index==1 && best.Clearance==4.f);
    auto higher_score=choices[0]; higher_score.Score=1.01f;
    assert(Head_Point_Better(higher_score,best)); // Clearance never inflates the head score.
    assert(!Head_Point_Better(best,best)); // Existing preferred order breaks exact ties.
    float outside[3]={100.f,0.f,70.f}; Head_Point_Choice rejected;
    assert(!Head_Point_Make(matrix,low,high,outside,rejected));
    policy.Height=.5f; assert(Head_Vertical_Choices(matrix,low,high,policy,choices)==4);
    assert(choices[0].Height_Arm==2 && choices[1].Height_Arm==-1 && choices[1].Point_Index==2);
    // Pitched/crouched transforms keep every selected point inside its own box.
    for(int angle=-180;angle<=180;angle+=5)
    {
        const float radians=angle*.01745329252f,c=std::cos(radians),s=std::sin(radians);
        matrix[0][0]=c; matrix[0][2]=s; matrix[2][0]=-s; matrix[2][2]=c;
        matrix[2][3]=46.f;
        assert(Head_Vertical_Choices(matrix,low,high,policy,choices)==4);
        for(int i=0;i<4;++i) assert(choices[i].Valid && choices[i].Clearance>=0.f);
    }
    assert(!Head_Height_Feedback_Relevant(true,false,true,true)); // Unknown outcome.
    assert(!Head_Height_Feedback_Relevant(true,true,false,true)); // Trajectory/body ambiguity.
    assert(Head_Height_Feedback_Relevant(true,true,true,false)); // Confirmed forecast head.
    assert(!Head_Height_Feedback_Relevant(false,true,false,false));
    assert(Head_Height_Feedback_Relevant(false,true,false,true)); // Qualified record failure only.
    volatile unsigned invalid_bits=0x7fc00000u; const unsigned bits=invalid_bits;
    std::memcpy(&outside[0],&bits,sizeof(bits));
    assert(!Head_Point_Make(matrix,low,high,outside,rejected));
    std::puts("Head choices: oriented containment, truthful arm/height, score priority and feedback boundaries passed");
}
