#include "qa_aa_stack_fixture.hpp"
int main()
{
    Map_Game_Memory();
    qa::Rng R(1);
    for (int Classic : {0, 1})
      for (int Alt : {0, 1})
        for (auto MM : { std::pair<int,int>{30,14}, {21,4}, {10,4}, {100,14}, {8,8}, {5,3}, {2, 1}, {2,0}, {0,0}, {-5,-3} })
        {
            Fakelag_Config C; C.Classic = Classic; C.Alternative = Alt; C.Minimum = MM.first; C.Maximum = MM.second;
            const Fakelag_Run Run = Simulate(C, 0.f, 600, R, false, "probe");
            std::printf("classic %d alt %d min %d max %d -> groups %d, length %d..%d\n", Classic, Alt, MM.first, MM.second, Run.Groups, Run.Min_Length, Run.Max_Length);
        }
    return 0;
}
