#pragma once
#include "../diagnostics/Diagnostic_Geometry.hpp"

// Opt-in native head-box capture. Reads the bones the game already built;
// never sets an angle/pose, invalidates a cache, traces, or calls SetupBones.
// This witnesses the local native rig only, not the remote authoritative rig.
inline void AA_Native_Head_Probe(void* entity, void* state, unsigned input)
{
    if (Interface_AA_Model_Probe.Integer != 1 || !AA_Model.Valid || !state) return;
    static float next = 0.f;
    const float time = (*(Global_Variables_Structure**)607726732)->Real_Time;
    if (time < next && time > next - 2.f) return;
    next = time + .5f;
    const auto player = reinterpret_cast<unsigned>(entity);
    const int count = *reinterpret_cast<int*>(player + 0x67c);
    const auto matrices = *reinterpret_cast<unsigned*>(player + 0x670);
    const int frame = *reinterpret_cast<int*>(player + 0x498);
    if (count < 1 || count > 128 || !matrices || !V7_Readable(reinterpret_cast<void*>(matrices), count * 48)
        || frame != *reinterpret_cast<int*>(0x243b0a50) || (*reinterpret_cast<unsigned*>(player + 0x4ac) & 0x100u) == 0)
    { Statistics_Log("AA RIG -> no fresh native cached hitbox bones; no rebuild requested"); return; }
    Studio_Model_View model;
    if (!model.Read(entity) || model.Head < 0 || model.Head_Bone < 0 || model.Head_Bone >= count) return;
    const auto* matrix = reinterpret_cast<const float (*)[4]>(matrices + model.Head_Bone * 48);
    const auto* low = model.Minimum(model.Head); const auto* high = model.Maximum(model.Head);
    if (!Diagnostic_Bone_Matrix_Valid(matrix)) return;
    for (int i = 0; i < 3; ++i) if (!AA_Finite(low[i]) || !AA_Finite(high[i]) || low[i] >= high[i]) return;
    const auto native = reinterpret_cast<unsigned>(state);
    Statistics_Log("AA RIG JSON -> {\"kind\":\"native-client-cache\",\"input\":%u,\"time\":%.6f,\"frame\":%d,\"model\":%u,\"set\":%d,\"head_bone\":%d,\"eye\":%.6f,\"native_feet\":%.6f,\"processing_estimate\":%.6f,\"observer_estimate\":%.6f,\"min\":[%.6f,%.6f,%.6f],\"max\":[%.6f,%.6f,%.6f],\"matrix\":[%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f]}",
        input, time, frame, model.Header, model.Set_Index, model.Head_Bone,
        *reinterpret_cast<float*>(native + 24), *reinterpret_cast<float*>(native + 64),
        AA_Model.Processing[0].Feet, AA_Model.Observer[0].Feet,
        low[0], low[1], low[2], high[0], high[1], high[2],
        matrix[0][0], matrix[0][1], matrix[0][2], matrix[0][3],
        matrix[1][0], matrix[1][1], matrix[1][2], matrix[1][3],
        matrix[2][0], matrix[2][1], matrix[2][2], matrix[2][3]);
}
