#include "../src/aim/Head_Point.hpp"
#include "../src/aim/Shot_Range.hpp"
#include "../src/aim/Hitbox_Ray.hpp"
#include <cassert>
#include <cstdio>
int main()
{
    float minimum[3] = {-2.f, -3.f, -7.f}, maximum[3] = {6.f, 5.f, 3.f}, point[3], matrix[3][4]{};
    for (int degrees = -180; degrees <= 180; degrees += 5)
    {
        const float pitch = degrees * .01745329252f, yaw = pitch * .7f;
        const float cp = std::cos(pitch), sp = std::sin(pitch), cy = std::cos(yaw), sy = std::sin(yaw);
        matrix[0][0] = cy * cp; matrix[0][1] = -sy; matrix[0][2] = cy * sp;
        matrix[1][0] = sy * cp; matrix[1][1] = cy; matrix[1][2] = sy * sp;
        matrix[2][0] = -sp; matrix[2][1] = 0.f; matrix[2][2] = cp;
        matrix[0][3] = 100.f; matrix[1][3] = -200.f; matrix[2][3] = 64.f;
        for (float height : {0.f, .5f, .9f, 1.f})
        {
            assert(Head_Vertical_Point(matrix, minimum, maximum, height, point));
            for (int local = 0; local < 3; ++local)
            {
                float position = 0.f;
                for (int world = 0; world < 3; ++world)
                    position += matrix[world][local] * (point[world] - matrix[world][3]);
                assert(position >= minimum[local] && position <= maximum[local]);
            }
        }
    }
    float eye[3] = {0.f, 0.f, 64.f}, far[3] = {1800.f, 0.f, 64.f};
    assert(Shot_Point_In_Range(eye, far, 8192.f, 0.f));
    assert(!Shot_Point_In_Range(eye, far, 8192.f, 1000.f));
    assert(!Shot_Point_In_Range(eye, far, 1500.f, 0.f));
    assert(!Shot_Point_In_Range(eye, far, 1500.f, 3000.f));
    float head_matrix[3][4]={{1.f,0.f,0.f,100.f},{0.f,1.f,0.f,0.f},{0.f,0.f,1.f,64.f}};
    float arm_matrix[3][4]={{1.f,0.f,0.f,50.f},{0.f,1.f,0.f,0.f},{0.f,0.f,1.f,65.6f}};
    float head_min[3]={-4.f,-4.f,-4.f},head_max[3]={4.f,4.f,4.f};
    float arm_min[3]={-1.f,-2.f,-.3f},arm_max[3]={1.f,2.f,.3f},points[5][3];
    const int count=Head_Vertical_Candidates(head_matrix,head_min,head_max,.9f,points);
    assert(count==5);
    float first_ray[3]={points[0][0]-eye[0],points[0][1]-eye[1],points[0][2]-eye[2]};
    float center_ray[3]={points[1][0]-eye[0],points[1][1]-eye[1],points[1][2]-eye[2]};
    const float blocked_head=Lag_Records_Ray_Box(eye,first_ray,head_matrix,head_min,head_max);
    const float blocking_arm=Lag_Records_Ray_Box(eye,first_ray,arm_matrix,arm_min,arm_max);
    assert(blocking_arm>=0.f && blocking_arm<blocked_head);
    assert(Lag_Records_Ray_Box(eye,center_ray,arm_matrix,arm_min,arm_max)<0.f);
    assert(Lag_Records_Ray_Box(eye,center_ray,head_matrix,head_min,head_max)>0.f);
    volatile unsigned incoming = 0x7fc00000u; const unsigned bits = incoming;
    std::memcpy(&far[0], &bits, sizeof(bits));
    assert(!Shot_Point_In_Range(eye, far, 8192.f, 0.f));
    std::memcpy(&matrix[0][0], &bits, sizeof(bits));
    assert(!Head_Vertical_Point(matrix, minimum, maximum, .9f, point));
    std::puts("Head targeting passed: pitched-box containment, actual default height, weapon/optional range and finite inputs");
}
