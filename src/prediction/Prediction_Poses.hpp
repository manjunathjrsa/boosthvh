#pragma once

// Included after the lag-record geometry helpers. Only bounded snapshot data is
// used here. Unselected timing hypotheses retain unknown mass rather than being
// renormalized into artificial confidence.
struct Prediction_Poses
{
    Lag_Record_Structure* Record = nullptr;
    float Feet[6][3]{};
    float Time_Weight[6]{};
    float Travel[6]{};
    float Motion[3]{};
    float Head_Center[Lag_Records_Maximum_Candidates][3]{};
    int Ticks[6]{};
    float Yaw_Weight[Lag_Records_Maximum_Candidates]{};
    int Count = 0;
    int Head = -1;
    int Selected = 0;
    int Selected_Yaw = -1;
    int Record_Index = -1;
    int Path_Kind[6]{};
    float Head_Minimum[3]{};
    float Head_Maximum[3]{};

    bool Build(int number, const float (*path)[3], const float* probability, int ticks,
        const float* correction, const float* travel, const float* motion, bool resolved, float now, unsigned epoch,
        const float (*alternative)[3] = nullptr, const float* alternative_travel = nullptr)
    {
        *this = {};
        if (number <= 0 || number >= 65 || Lag_Records_Count[number] == 0 || Lag_Records_Auto_Off) return false;
        auto* record = &Lag_Records[number][Lag_Records_Newest[number]];
        auto* data = &Players_Data[number];
        if (record->Angles_Revision != Bruteforce_Angles_Revision || record->Candidate_Count <= 0
            || record->Candidate_Count > Lag_Records_Maximum_Candidates
            || record->Candidate_Count != (resolved ? min(Bruteforce_Angles_Count, Lag_Records_Maximum_Candidates) : 1)
            || record->Hitbox_Count <= 0 || record->Hitbox_Count > Lag_Records_Maximum_Hitboxes
            || ticks < 0 || ticks > Boost_Combat_Policy::Arrival_Maximum_Ticks
            || record->Simulation_Time != data->Update_Simulation_Time
            || std::fabs(record->Aim_Pitch - Pitch_Arm_Candidate(data->Network_Pitch, Pitch_Arm_Current(data))) > .01f)
            return false;
        for (int box = 0; box < record->Hitbox_Count; ++box)
            if (record->Group[box] == 1) { Head = box; break; }
        if (Head < 0) return false;
        Record = record;
        Record_Index = Lag_Records_Newest[number];
        for (int axis = 0; axis < 3; ++axis) Motion[axis] = motion[axis];
        for (int axis = 0; axis < 3; ++axis)
        {
            float margin = min(1.f, (record->Maximum[Head][axis] - record->Minimum[Head][axis]) * .25f);
            Head_Minimum[axis] = record->Minimum[Head][axis] + margin;
            Head_Maximum[axis] = record->Maximum[Head][axis] - margin;
        }
        int context = Boost_Combat_Policy::Resolver_Context(record->Choked_Ticks, record->Network_Pitch, record->Movement_Context);
        auto& learner = Forecast_Learners[number];
        learner.Bind(epoch, Bruteforce_Angles_Revision);
        float total = 0.f;
        for (int yaw = 0; yaw < record->Candidate_Count; ++yaw)
        {
            if (!(record->Candidate_Mask & (1u << yaw))) continue;
            for (int axis = 0; axis < 3; ++axis)
            {
                Head_Center[yaw][axis] = record->Matrix[yaw][Head][axis][3];
                for (int local = 0; local < 3; ++local)
                    Head_Center[yaw][axis] += record->Matrix[yaw][Head][axis][local]
                        * (record->Minimum[Head][local] + record->Maximum[Head][local]) * .5f;
            }
            Yaw_Weight[yaw] = record->Candidate_Count == 1 ? 1.f
                : Bruteforce_Resolver_Mean(number, context, record->Yaw_State, yaw, record->Aim_Pitch)
                    * learner.Belief.Factor(record->Aim_Pitch, context, yaw,
                        now);
            total += Yaw_Weight[yaw];
        }
        if (total <= 0.f) return false;
        for (int yaw = 0; yaw < record->Candidate_Count; ++yaw) {
            if (!(record->Candidate_Mask & (1u << yaw)))
                total += Bruteforce_Resolver_Mean(number, context, record->Yaw_State, yaw, record->Aim_Pitch);
        }
        for (int yaw = 0; yaw < record->Candidate_Count; ++yaw) Yaw_Weight[yaw] /= total;
        // Fixed six-slot joint model: two path alternatives, three times each.
        // The alternative keeps only a 25% hedge; missing timing mass stays unknown.
        const int paths = alternative ? 2 : 1;
        const int times = alternative ? 3 : 6;
        for (int branch = 0; branch < paths; ++branch)
            for (int slot = 0; slot < times; ++slot) {
                int best = -1;
                for (int tick = 0; tick <= ticks; ++tick) {
                    bool used = false;
                    for (int previous = 0; previous < Count; ++previous)
                        used |= Path_Kind[previous] == branch && Ticks[previous] == tick;
                    if (!used && probability[tick] > 0.f && (best < 0 || probability[tick] > probability[best])) best = tick;
                }
                if (best < 0) break;
                Ticks[Count] = best; Path_Kind[Count] = branch;
                Time_Weight[Count] = probability[best] * (alternative ? (branch ? .25f : .75f) : 1.f);
                Travel[Count] = branch ? alternative_travel[best] : travel[best];
                for (int axis = 0; axis < 3; ++axis)
                    Feet[Count][axis] = (branch ? alternative[best][axis] : path[best][axis]) + correction[axis];
                ++Count;
            }
        return Count > 0;
    }

    float Score(const float* eye, const float* direction) const
    {
        float sum = 0.f;
        float endpoint[3] = {eye[0] + direction[0] * 8192.f, eye[1] + direction[1] * 8192.f,
            eye[2] + direction[2] * 8192.f};
        for (int time = 0; time < Count; ++time)
        {
            float translated_eye[3];
            for (int axis = 0; axis < 3; ++axis) translated_eye[axis] = eye[axis] + Record->Origin[axis] - Feet[time][axis];
            for (int yaw = 0; yaw < Record->Candidate_Count; ++yaw)
            {
                if (Yaw_Weight[yaw] <= 0.f) continue;
                float distance;
                float ray[3] = {direction[0], direction[1], direction[2]};
                // Most rays miss a yaw's head. Reject those before scanning its body.
                float minimum[3] = {Head_Minimum[0], Head_Minimum[1], Head_Minimum[2]};
                float maximum[3] = {Head_Maximum[0], Head_Maximum[1], Head_Maximum[2]};
                if (Lag_Records_Ray_Box(translated_eye, ray, Record->Matrix[yaw][Head], minimum, maximum) < 0.f) continue;
                if (!Lag_Records_Head_First(Record, yaw, translated_eye, ray, &distance)) continue;
                float head[1][3];
                for (int axis = 0; axis < 3; ++axis)
                    head[0][axis] = Head_Center[yaw][axis] + Feet[time][axis] - Record->Origin[axis];
                const float probability = 1.f;
                // Keep the existing travel-dependent motion uncertainty. Nominal
                // box overlap alone must not imply certainty about a future pose.
                float motion_score = Boost_Combat_Policy::Mixture_Hit(head, &Travel[time], &probability,
                    1, eye, endpoint, Motion, 4.5f);
                sum += Time_Weight[time] * Yaw_Weight[yaw] * motion_score;
            }
        }
        return sum;
    }

    template <typename Budget> float Aim(const float* eye, float* point, Budget over_budget)
    {
        int yaws[3] = {-1, -1, -1};
        for (int slot = 0; slot < 3; ++slot)
            for (int yaw = 0; yaw < Record->Candidate_Count; ++yaw)
                if (Yaw_Weight[yaw] > 0.f && yaw != yaws[0] && yaw != yaws[1] && yaw != yaws[2]
                    && (yaws[slot] < 0 || Yaw_Weight[yaw] > Yaw_Weight[yaws[slot]])) yaws[slot] = yaw;
        float best = -1.f;
        for (int time = 0; time < Count; ++time)
        {
            for (int yaw : yaws)
            {
                if (yaw < 0) continue;
                if (best >= 0.f && over_budget()) return best;
                float candidate[3], ray[3];
                float length = 0.f;
                for (int axis = 0; axis < 3; ++axis)
                {
                    candidate[axis] = Head_Center[yaw][axis] + Feet[time][axis] - Record->Origin[axis];
                    ray[axis] = candidate[axis] - eye[axis];
                    length += ray[axis] * ray[axis];
                }
                if (length <= 1e-6f) continue;
                length = std::sqrt(length);
                for (float& value : ray) value /= length;
                float score = Score(eye, ray);
                if (score > best)
                {
                    best = score;
                    Selected = time;
                    Selected_Yaw = yaw;
                    for (int axis = 0; axis < 3; ++axis) point[axis] = candidate[axis];
                }
            }
        }
        return best;
    }
};

// v7.6.38, for PREDICT CHECK (Post_Data_Update.hpp): the first hit group of the fired ray on each built yaw of the
// record that supplied a forecast shot, with that record moved to his true feet when the shot ran. Returns the
// candidate count, or 0 to abstain when no learning row waits for this serial, or the ring slot was overwritten or
// rebuilt since the shot (simulation time, angle layout or applied pitch differ).
int Forecast_Truth_Groups(int number, unsigned serial, const float* eye, const float* ray, const float* feet, signed char* groups)
{
    for (int yaw = 0; yaw < 8; ++yaw) groups[yaw] = -1;
    if (number <= 0 || number >= 65 || Lag_Records_Count[number] == 0) return 0;
    const auto* row = Forecast_Learners[number].Waiting(serial);
    if (row == nullptr || row->Record < 0 || row->Record >= Lag_Records_Maximum) return 0;
    auto* record = &Lag_Records[number][row->Record];
    if (record->Simulation_Time != row->Record_Time || record->Angles_Revision != Bruteforce_Angles_Revision
        || std::fabs(record->Aim_Pitch - row->Pitch) > .01f
        || record->Candidate_Count <= 0 || record->Candidate_Count > Lag_Records_Maximum_Candidates)
        return 0;
    float translated[3];
    if (!Combat_Inference::Forecast_Eye(eye, record->Origin, feet, translated)) return 0;
    const int count = (std::min)((int)record->Candidate_Count, 8);
    for (int yaw = 0; yaw < count; ++yaw)
    {
        float start[3] = {translated[0], translated[1], translated[2]};
        float direction[3] = {ray[0], ray[1], ray[2]};
        float distance;
        groups[yaw] = (signed char)Lag_Records_First_Group(record, yaw, start, direction, &distance);
    }
    return count;
}
