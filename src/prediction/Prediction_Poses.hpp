#pragma once
#include "../aim/Head_Point.hpp"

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
    Head_Point_Choice Head_Points[Lag_Records_Maximum_Candidates][5]{};
    int Point_Count[Lag_Records_Maximum_Candidates]{};
    Head_Point_Choice Selected_Point;
    Head_Point_Policy Policy;
    int Ticks[6]{};
    float Yaw_Weight[Lag_Records_Maximum_Candidates]{};
    int Count = 0;
    int Head = -1;
    int Selected = 0;
    int Selected_Yaw = 0;
    int Preferred_Yaw = -1;
    bool Resolved = false;
    float Head_Minimum[3]{};
    float Head_Maximum[3]{};

    bool Build(int number, const float (*path)[3], const float* probability, int ticks,
        const float* correction, const float* travel, const float* motion, bool resolved, int preferred = -1, const Head_Point_Policy& policy = {})
    {
        *this = {};
        Policy = policy;
        if (number <= 0 || number >= 65 || Lag_Records_Count[number] == 0 || Lag_Record_Validation[number].Recovering) return false;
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
        Resolved = resolved;
        if (resolved && preferred >= 0 && preferred < record->Candidate_Count) Preferred_Yaw = preferred;
        for (int axis = 0; axis < 3; ++axis) Motion[axis] = motion[axis];
        for (int axis = 0; axis < 3; ++axis)
        {
            float margin = min(1.f, (record->Maximum[Head][axis] - record->Minimum[Head][axis]) * .25f);
            Head_Minimum[axis] = record->Minimum[Head][axis] + margin;
            Head_Maximum[axis] = record->Maximum[Head][axis] - margin;
        }
        int context = Boost_Combat_Policy::Resolver_Context(record->Choked_Ticks, record->Network_Pitch, record->Movement_Context);
        const float aim_height = Policy.Height >= 0.f ? Policy.Height : std::clamp(Interface_Aim_Height.Floating_Point, 0.f, 1.f);
        Policy.Height = aim_height;
        float total = 0.f;
        for (int yaw = 0; yaw < record->Candidate_Count; ++yaw)
        {
            Point_Count[yaw] = Head_Vertical_Choices(record->Matrix[yaw][Head], Head_Minimum, Head_Maximum,
                Policy, Head_Points[yaw]);
            if (!Point_Count[yaw]) return false;
            if (!Policy.Search) Point_Count[yaw] = 1;
            std::copy(Head_Points[yaw][0].Point,Head_Points[yaw][0].Point+3,Head_Center[yaw]);
            // Motion uncertainty is centered on the anatomical box center;
            // changing a preferred height must not move the probability model.
            if (Policy.Search && !Head_Vertical_Point(record->Matrix[yaw][Head],Head_Minimum,Head_Maximum,.5f,Head_Center[yaw])) return false;
            if (record->Candidate_Count == 1)
                Yaw_Weight[yaw] = 1.f;
            else if (Interface_Resolver_Extrapolated.Integer >= 2)
                Yaw_Weight[yaw] = (std::max)(0.01f, Bruteforce_Extrapolated_Mean(number, yaw) + record->Candidate_Prior[yaw] * 0.5f);
            else
                Yaw_Weight[yaw] = (std::max)(0.01f, Bruteforce_Resolver_Mean(number, context, record->Yaw_State, yaw) + record->Candidate_Prior[yaw] * 0.5f);
            total += Yaw_Weight[yaw];
        }
        if (total <= 0.f) return false;
        for (int yaw = 0; yaw < record->Candidate_Count; ++yaw) Yaw_Weight[yaw] /= total;
        for (int slot = 0; slot < 6; ++slot)
        {
            int best = -1;
            for (int tick = 0; tick <= ticks; ++tick)
            {
                bool used = false;
                for (int previous = 0; previous < Count; ++previous) used |= Ticks[previous] == tick;
                if (!used && probability[tick] > 0.f && (best < 0 || probability[tick] > probability[best])) best = tick;
            }
            if (best < 0) break;
            Ticks[Count] = best;
            Time_Weight[Count] = probability[best];
            Travel[Count] = travel[best];
            for (int axis = 0; axis < 3; ++axis) Feet[Count][axis] = path[best][axis] + correction[axis];
            ++Count;
        }
        return Count > 0;
    }

    bool First_Head(int time, int yaw, const float* eye, const float* direction) const
    {
        if (!Record || time < 0 || time >= Count || yaw < 0 || yaw >= Record->Candidate_Count) return false;
        float translated[3], ray[3], distance;
        for (int axis=0;axis<3;++axis)
        { translated[axis]=eye[axis]+Record->Origin[axis]-Feet[time][axis]; ray[axis]=direction[axis]; }
        float minimum[3],maximum[3];
        std::copy(Head_Minimum,Head_Minimum+3,minimum); std::copy(Head_Maximum,Head_Maximum+3,maximum);
        return Lag_Records_Ray_Box(translated,ray,Record->Matrix[yaw][Head],minimum,maximum)>=0.f
            && Lag_Records_First_Group(Record,yaw,translated,ray,&distance)==1;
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
                float distance;
                float ray[3] = {direction[0], direction[1], direction[2]};
                // Most rays miss a yaw's head. Reject those before scanning its body.
                float minimum[3] = {Head_Minimum[0], Head_Minimum[1], Head_Minimum[2]};
                float maximum[3] = {Head_Maximum[0], Head_Maximum[1], Head_Maximum[2]};
                if (Lag_Records_Ray_Box(translated_eye, ray, Record->Matrix[yaw][Head], minimum, maximum) < 0.f) continue;
                if (Lag_Records_First_Group(Record, yaw, translated_eye, ray, &distance) != 1) continue;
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

    template <typename Budget, typename Ray> float Aim(const float* eye, float* point, Budget over_budget, Ray make_ray)
    {
        int yaws[Lag_Records_Maximum_Candidates];
        for (int& yaw : yaws) yaw = -1;
        float maximum_weight = 0.f;
        for (int yaw = 0; yaw < Record->Candidate_Count; ++yaw) maximum_weight = (std::max)(maximum_weight, Yaw_Weight[yaw]);
        const int preferred_first = Preferred_Yaw >= 0 && Yaw_Weight[Preferred_Yaw] >= maximum_weight*.9f ? Preferred_Yaw : -1;
        for (int slot = 0; slot < Record->Candidate_Count; ++slot)
            for (int yaw = 0; yaw < Record->Candidate_Count; ++yaw)
            {
                bool used = false;
                for (int previous = 0; previous < slot; ++previous) used |= yaws[previous] == yaw;
                if (!used && (yaws[slot] < 0 || yaw == preferred_first
                    || (yaws[slot] != preferred_first && Yaw_Weight[yaw] > Yaw_Weight[yaws[slot]]))) yaws[slot] = yaw;
            }
        Head_Point_Choice best, preferred_choice;
        int best_time = 0, preferred_time = 0;
        auto finish = [&]()
        {
            if (preferred_choice.Valid && preferred_choice.Score > 0.f && preferred_choice.Score >= best.Score*.9f)
            { best = preferred_choice; best_time = preferred_time; }
            Selected_Point = best;
            if (!best.Valid) return -1.f;
            Selected = best_time; Selected_Yaw = best.Yaw;
            std::copy(best.Point,best.Point+3,point);
            return best.Score;
        };
        for (int time = 0; time < Count; ++time)
        {
            if (time > 0 && over_budget()) return finish();
            const int limit = time == 0 ? Record->Candidate_Count : min(3,Record->Candidate_Count);
            for (int slot = 0; slot < limit; ++slot)
            {
                if (best.Valid && best.Score > 0.f && over_budget()) return finish();
                const int yaw = yaws[slot];
                for (int index = 0; index < Point_Count[yaw]; ++index)
                {
                    if (index > 1 && over_budget()) break;
                    if (index && best.Valid && best.Score > 0.f && over_budget()) return finish();
                    auto candidate = Head_Points[yaw][index];
                    for (int axis = 0; axis < 3; ++axis)
                        candidate.Point[axis] += Feet[time][axis]-Record->Origin[axis];
                    float ray[3];
                    if (!make_ray(candidate.Point,ray)) continue;
                    if (Policy.Search && !First_Head(time,yaw,eye,ray)) continue;
                    candidate.Score = Score(eye,ray);
                    candidate.Yaw = yaw; candidate.Timing_Tick = Ticks[time]; candidate.Path = Head_Point_Path::Mixture;
                    if (yaw == Preferred_Yaw && Head_Point_Better(candidate,preferred_choice))
                    { preferred_choice = candidate; preferred_time = time; }
                    if (Head_Point_Better(candidate,best)) { best = candidate; best_time = time; }
                }
            }
        }
        return finish();
    }
    template <typename Budget> float Aim(const float* eye, float* point, Budget over_budget)
    {
        return Aim(eye,point,over_budget,[&](const float* candidate,float* ray)
        {
            float length = 0.f;
            for (int axis = 0; axis < 3; ++axis)
            { ray[axis] = candidate[axis]-eye[axis]; length += ray[axis]*ray[axis]; }
            if (length <= 1e-6f) return false;
            length = std::sqrt(length);
            for (int axis = 0; axis < 3; ++axis) ray[axis] /= length;
            return true;
        });
    }
};
