#pragma once
#include <cstdint>
#include <cstring>

// Verified v34 animation inputs. Native layers/opaque animation objects are not
// copied: SetupBones evaluates these inputs without advancing UpdateAnimation.
struct Animation_Pose_Snapshot {
    uintptr_t Entity, State;
    float Poses[24], Eye[2], Playback, Feet = 0.f;
    int Sequence;
    Animation_Pose_Snapshot(void* entity, void* state) : Entity((uintptr_t)entity), State((uintptr_t)state) {
        std::memcpy(Poses, (void*)(Entity + 0x518), sizeof(Poses));
        std::memcpy(Eye, (void*)(Entity + 4124), sizeof(Eye));
        Sequence = *(int*)(Entity + 0x634); Playback = *(float*)(Entity + 0x48c);
        if (State) Feet = *(float*)(State + 64);
    }
    Animation_Pose_Snapshot(const Animation_Pose_Snapshot&) = delete;
    Animation_Pose_Snapshot& operator=(const Animation_Pose_Snapshot&) = delete;
    void Restore() const {
        std::memcpy((void*)(Entity + 0x518), Poses, sizeof(Poses));
        std::memcpy((void*)(Entity + 4124), Eye, sizeof(Eye));
        *(int*)(Entity + 0x634) = Sequence; *(float*)(Entity + 0x48c) = Playback;
        if (State) *(float*)(State + 64) = Feet;
        *(int*)(Entity + 0x4ac) = 0; // invalidate derived hitbox bones
    }
    ~Animation_Pose_Snapshot() { Restore(); }
};
