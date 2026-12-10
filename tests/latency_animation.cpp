#include "../src/anti_aim/Latency_Budget.hpp"
#include "../src/anti_aim/Defense_History.hpp"
#include <cassert>
#include <cstdio>

int main()
{
    for (unsigned draw = 0; draw < 1000; ++draw)
    {
        assert(Classic_Latency_Choke_Cap(0.f, .01f, 2, 21, .02f, .01f, 0.f, draw)
            == Classic_Mid_Choke_Cap(0.f, .01f, 2, 21, draw));
        const int fast = Classic_Latency_Choke_Cap(1250.f,.01f,2,21,.2f,0.f,.02f,draw);
        assert(fast >= 8 && fast <= 9);
        const int high = Classic_Latency_Choke_Cap(0.f, .01f, 2, 21, .18f, 0.f, 0.f, draw);
        assert(high >= 4 && high <= 5);
        assert(Classic_Latency_Choke_Cap(100.f, .01f, 2, 21, .215f, 0.f, 0.f, draw) == 4);
        assert(Classic_Latency_Choke_Cap(0.f, .01f, 2, 21, .09f, .09f, 0.f, draw) == high);
        assert(Classic_Latency_Choke_Cap(0.f, .01f, 2, 3, .2f, 0.f, 0.f, draw) <= 3);
        const int explicit_min = Classic_Latency_Choke_Cap(0.f, .01f, 10, 21, .2f, 0.f, 0.f, draw);
        assert(explicit_min >= 10 && explicit_min <= 21);
    }
    for (float interval : {.01f, 1.f / 64.f, .02f, .05f, 1e-30f})
    {
        const int cap = Classic_Latency_Choke_Cap(0.f, interval, 2, 21, .2f, 0.f, .02f, 100);
        assert(cap >= 4 && cap <= 7);
    }
    // A group begun at speed can stop at an object. Its new ceiling must
    // release the packet instead of keeping the old 21-command wait.
    const int fast_cap = Classic_Latency_Choke_Cap(1250.f,.01f,2,21,.2f,0.f,0.f,0);
    const int stopped_cap = Classic_Latency_Choke_Cap(0.f,.01f,2,21,.2f,0.f,0.f,0);
    const float origin[3]{}; float networked[3]{};
    assert(!Classic_Choke_Decide(6,2,21,origin,origin,networked).Send);
    assert(Classic_Choke_Decide(6,2,(std::min)(fast_cap,stopped_cap),origin,origin,networked).Send);
    assert(networked[0] == 0.f); // Releasing the group does not fabricate displacement.
    Defense_Submission_History pending;
    Defense_Context first, final, submitted;
    first.Eye_Angles_Known = final.Eye_Angles_Known = true;
    first.Eye_Angles[0] = -180.0055f; first.Eye_Angles[1] = 135.f;
    final.Eye_Angles[0] = 179.9945f; final.Eye_Angles[1] = -135.f;
    float submitted_origin[3], reference[2] = {10.f, 20.f};
    pending.Stage(10, first, origin); pending.Stage(11, final, origin);
    assert(reference[0] == 10.f); // Generated/send-intended commands do not commit the animation reference.
    final.Eye_Angles[0] = 0.f; // Staging captured the final command's original values.
    assert(pending.Submit(10, 12, 1.f, submitted, submitted_origin));
    assert(Defense_Commit_Animation(true, submitted, reference));
    assert(reference[0] == 179.9945f && reference[1] == -135.f);
    assert(!Defense_Commit_Animation(false, first, reference) && reference[1] == -135.f);
    first.Eye_Angles_Known = false;
    assert(!Defense_Commit_Animation(true, first, reference));
    volatile unsigned incoming = 0x7fc00000u; const unsigned bits = incoming;
    submitted.Eye_Angles[0] = 2.f; std::memcpy(&submitted.Eye_Angles[1], &bits, sizeof(bits));
    assert(!Defense_Commit_Animation(true, submitted, reference));
    assert(reference[0] == 179.9945f && reference[1] == -135.f);
    std::puts("Latency/animation passed: bounded high-ping queue, low-ping/fast-path preservation, submitted-final animation reference");
}
