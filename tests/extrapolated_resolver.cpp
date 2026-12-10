#include "../src/aim/Extrapolated_Resolver.hpp"
#include <cassert>
#include <cstdio>
int main()
{
    float attempts[5]{}, shots[5]{}, hits[5]{};
    int visits[5]{};
    for (int trial = 0; trial < 100; ++trial)
    {
        float total = 0.f; for (float count : attempts) total += count;
        int selected = 0; float best = -1.f;
        for (int i = 0; i < 5; ++i)
        {
            const float score = Extrapolated_Resolver_Score(shots[i],hits[i],0.f,0.f,i==0?.214f:.207f,attempts[i],total);
            if (score > best) { best = score; selected = i; }
        }
        ++visits[selected]; Extrapolated_Resolver_Attempt(attempts,5,selected);
    }
    for (int i = 0; i < 5; ++i) { assert(visits[i] > 0); assert(shots[i] == 0.f && hits[i] == 0.f); }
    assert(Extrapolated_Resolver_Score(10.f,8.f,0.f,0.f,.21f,20.f,100.f)
        > Extrapolated_Resolver_Score(10.f,0.f,0.f,0.f,.21f,20.f,100.f));
    for (int i = 0; i < 10000; ++i) Extrapolated_Resolver_Attempt(attempts,5,i%5);
    float total = 0.f;for (float count : attempts) total += count; assert(total <= 128.f);
    unsigned last_input = 0; bool seen = false; float trials[5]{};
    Extrapolated_Resolver_Trial(trials,5,1,100,last_input,seen);
    Extrapolated_Resolver_Trial(trials,5,1,100,last_input,seen); assert(trials[1]==1.f);
    Extrapolated_Resolver_Trial(trials,5,2,101,last_input,seen); assert(trials[2]==1.f);
    const float before = attempts[0];Extrapolated_Resolver_Attempt(attempts,5,-1);assert(attempts[0] == before);
    float stale_attempts[7]{}; int stale_visits[7]{};
    for (int trial = 0; trial < 49; ++trial)
    {
        float sum = 0.f; for (float count : stale_attempts) sum += count;
        int selected = -1; float best = -1.f;
        for (int i = 0; i < 7; ++i)
        {
            const float prior = i == 0 ? .214f : i < 3 ? .207f : i < 5 ? .145f : .116f;
            const float score = Extrapolated_Resolver_Score(0.f,0.f,i==5?100.f:0.f,i==5?90.f:0.f,
                prior,stale_attempts[i],sum);
            if (score > best) { best = score; selected = i; }
        }
        ++stale_visits[selected]; Extrapolated_Resolver_Attempt(stale_attempts,7,selected);
    }
    for (int visits : stale_visits) assert(visits >= 2 && visits < 25);
    assert(Extrapolated_Resolver_Mean(0.f,0.f,100.f,90.f,.116f) <= .237f);
    std::puts("Resolver exploration: trajectory misses diversify attempts without manufacturing pose outcomes");
}
