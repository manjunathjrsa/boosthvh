#pragma once
#include "Classic_Defense_Feedback.hpp"
#include <algorithm>

// Four shared movement rows. No opponent identifiers, slots or names select
// or own these decisions; every compatible incoming event feeds the same rows.
struct Classic_Global_Defense_Policy
{
    struct Evidence
    {
        float Shots[2]{}, Heads[2]{}, Recent_Shots[2]{}, Recent_Heads[2]{};
        void Observe(float first, float second, bool head)
        {
            const float weights[2] = {first, second};
            for (int arm = 0; arm < 2; ++arm)
            {
                Shots[arm] = Shots[arm] * .97f + weights[arm];
                Heads[arm] = Heads[arm] * .97f + (head ? weights[arm] : 0.f);
                Recent_Shots[arm] = Recent_Shots[arm] * .85f + weights[arm];
                Recent_Heads[arm] = Recent_Heads[arm] * .85f + (head ? weights[arm] : 0.f);
            }
        }
        float Risk(int arm) const
        {
            return ((Heads[arm] + .25f) / (Shots[arm] + 5.f)) / 3.f
                + ((Recent_Heads[arm] + .25f) / (Recent_Shots[arm] + 5.f)) * (2.f / 3.f);
        }
    };
    struct Row
    {
        Evidence Yaw, Pitch, Joint[2]; float Side = -1.f;
        float Recovery_Positive = .5f, Recovery_Down = .5f; unsigned Recovery_Groups = 0;
        bool Recovery_Side_Known = false, Recovery_Pitch_Known = false;
        void Head_Recovery(float negative, float positive, float up = 0.f, float down = 0.f)
        {
            // Preserve unassigned duration as neutral, rather than declaring
            // the dominant historical side to be the certain server pose.
            Recovery_Positive = std::clamp(.5f+.5f*(negative-positive),.15f,.85f);
            Recovery_Down = std::clamp(.5f+.5f*(up-down),.15f,.85f);
            Recovery_Side_Known = negative+positive > 0.f;
            Recovery_Pitch_Known = up+down > 0.f;
            Recovery_Groups = 3;
        }
    } Rows[4]{};
    void Reset() { *this = {}; }
    bool Observe(const Classic_Defense_Feedback& feedback, bool head)
    {
        if (feedback.Weighted_Capture)
        {
            if (!Prediction_Time_Finite(feedback.Coverage) || feedback.Coverage < .9999f || feedback.Coverage > 1.0001f) return false;
            float total = 0.f;
            // Validate every row before mutating any policy state.
            for (const auto& mass : feedback.Global_Rows)
            {
                if (!Prediction_Time_Finite(mass.Mass) || mass.Mass < 0.f || mass.Mass > 1.0001f) return false;
                for (int arm = 0; arm < 2; ++arm)
                    if (!Prediction_Time_Finite(mass.Side[arm]) || !Prediction_Time_Finite(mass.Pitch[arm])
                        || mass.Side[arm] < 0.f || mass.Pitch[arm] < 0.f) return false;
                if (mass.Side[0]+mass.Side[1] > mass.Mass+.0001f || mass.Pitch[0]+mass.Pitch[1] > mass.Mass+.0001f) return false;
                for (int side = 0; side < 2; ++side)
                {
                    for (int pitch = 0; pitch < 2; ++pitch)
                        if (!Prediction_Time_Finite(mass.Joint[side][pitch]) || mass.Joint[side][pitch] < 0.f) return false;
                    if (mass.Joint[side][0] + mass.Joint[side][1] > mass.Side[side] + .0001f
                        || mass.Joint[0][side] + mass.Joint[1][side] > mass.Pitch[side] + .0001f) return false;
                }
                total += mass.Mass;
            }
            if (total > 1.0001f) return false;
            bool learned = false;
            for (int movement = 0; movement < 4; ++movement)
            {
                const auto& mass = feedback.Global_Rows[movement];
                auto& row = Rows[movement];
                if (mass.Side[0]+mass.Side[1] > 0.f)
                {
                    row.Yaw.Observe(mass.Side[0],mass.Side[1],head);
                    const int current = row.Side > 0.f ? 1 : 0;
                    if (head && mass.Side[current] > 0.f && row.Yaw.Risk(1-current)+.00001f < row.Yaw.Risk(current)) row.Side = -row.Side;
                    learned = true;
                }
                if (mass.Pitch[0]+mass.Pitch[1] > 0.f)
                { row.Pitch.Observe(mass.Pitch[0],mass.Pitch[1],head); learned = true; }
                if (head && mass.Side[0]+mass.Side[1]+mass.Pitch[0]+mass.Pitch[1] > 0.f)
                    row.Head_Recovery(mass.Side[0],mass.Side[1],mass.Pitch[0],mass.Pitch[1]);
                if (mass.Joint[0][0]+mass.Joint[0][1]+mass.Joint[1][0]+mass.Joint[1][1] > 0.f)
                    for (int side = 0; side < 2; ++side)
                        row.Joint[side].Observe(mass.Joint[side][0], mass.Joint[side][1], head);
            }
            return learned;
        }
        const int movement = static_cast<int>(feedback.Cohort) - 1;
        if (movement < 0 || movement >= 4 || !feedback.Global_Only
            || !Prediction_Time_Finite(feedback.Coverage)
            || feedback.Coverage < .9999f || feedback.Coverage > 1.0001f) return false;
        const float up = feedback.Pitch_Weight[0], down = feedback.Pitch_Weight[1];
        if (!Prediction_Time_Finite(up) || !Prediction_Time_Finite(down) || up < 0.f || down < 0.f
            || up + down > 1.0001f) return false;
        auto& row = Rows[movement];
        bool learned = false;
        if (feedback.Side_Known && (feedback.Side == -1.f || feedback.Side == 1.f))
        {
            const int arm = feedback.Side > 0.f ? 1 : 0;
            row.Yaw.Observe(arm == 0 ? 1.f : 0.f, arm == 1 ? 1.f : 0.f, head);
            if (head && row.Side == feedback.Side && row.Yaw.Risk(1 - arm) <= row.Yaw.Risk(arm)) row.Side = -row.Side;
            learned = true;
        }
        if (up + down >= .9999f) { row.Pitch.Observe(up, down, head); learned = true; }
        if (head && learned)
            row.Head_Recovery(feedback.Side_Known && feedback.Side < 0.f ? 1.f : 0.f,
                feedback.Side_Known && feedback.Side > 0.f ? 1.f : 0.f,
                feedback.Pitch_Known ? up : 0.f,feedback.Pitch_Known ? down : 0.f);
        return learned;
    }
    float Side(int movement) const { return movement >= 0 && movement < 4 ? Rows[movement].Side : -1.f; }
    static float Recovery_Probability(float ordinary, float target)
    {
        // A partial timing window must never pull an already safer marginal
        // back toward the captured head-hit family. Equal mass has no direction.
        if (target > .5f) target = (std::max)(ordinary,target);
        else if (target < .5f) target = (std::min)(ordinary,target);
        else return ordinary;
        return .25f*ordinary+.75f*target;
    }
    float Positive_Probability(int movement) const
    {
        if (movement < 0 || movement >= 4) return .5f;
        const auto& yaw = Rows[movement].Yaw;
        const float ordinary = std::clamp(.5f + (yaw.Risk(0)-yaw.Risk(1))*3.75f,.30f,.70f);
        return Rows[movement].Recovery_Groups && Rows[movement].Recovery_Side_Known
            ? Recovery_Probability(ordinary,Rows[movement].Recovery_Positive) : ordinary;
    }
    void Consume_Recovery(int movement)
    {
        if (movement >= 0 && movement < 4 && Rows[movement].Recovery_Groups) --Rows[movement].Recovery_Groups;
    }
    float Choose_Side(int movement, unsigned random, bool consume = true)
    {
        const float probability = Positive_Probability(movement);
        if (consume) Consume_Recovery(movement);
        return static_cast<float>((random>>8)*(1.0/16777216.0)) < probability ? 1.f : -1.f;
    }
    float Down_Probability(int movement, bool pitch_recovery = false) const
    {
        if (movement < 0 || movement >= 4) return .5f;
        const auto& pitch = Rows[movement].Pitch;
        const float ordinary = std::clamp(.5f + (pitch.Risk(0) - pitch.Risk(1)) * 3.75f, .30f, .70f);
        return pitch_recovery && Rows[movement].Recovery_Groups && Rows[movement].Recovery_Pitch_Known
            ? Recovery_Probability(ordinary,Rows[movement].Recovery_Down) : ordinary;
    }
    bool Down(int movement, unsigned random, bool pitch_recovery = false) const
    { return static_cast<float>((random >> 8) * (1.0 / 16777216.0)) < Down_Probability(movement,pitch_recovery); }
    void Joint_Probabilities(int movement, float (&probabilities)[4], bool pitch_recovery = false) const
    {
        const float positive = Positive_Probability(movement), down = Down_Probability(movement,pitch_recovery);
        probabilities[0] = (1.f-positive)*(1.f-down);
        probabilities[1] = (1.f-positive)*down;
        probabilities[2] = positive*(1.f-down);
        probabilities[3] = positive*down;
        if (movement < 0 || movement >= 4) return;
        const auto& joint = Rows[movement].Joint;
        // Change correlation only. Preserve both existing marginals/recovery.
        const float delta = 3.75f*(joint[0].Risk(1)+joint[1].Risk(0)-joint[0].Risk(0)-joint[1].Risk(1))/4.f;
        const float floor = *(std::min_element)(probabilities, probabilities+4)/4.f;
        const float lower = (std::max)(floor-probabilities[0],floor-probabilities[3]);
        const float upper = (std::min)(probabilities[1]-floor,probabilities[2]-floor);
        const float adjustment = std::clamp(delta,lower,upper);
        probabilities[0] += adjustment; probabilities[3] += adjustment;
        probabilities[1] -= adjustment; probabilities[2] -= adjustment;
    }
    struct Choice { float Side = -1.f; bool Down = false; };
    Choice Choose_Pair(int movement, unsigned random, bool pitch_recovery = false)
    {
        float probability[4]; Joint_Probabilities(movement, probability,pitch_recovery);
        const double draw = (random >> 8)*(1.0/16777216.0);
        double cumulative = 0.; int selected = 3;
        for (int arm = 0; arm < 4; ++arm)
        { cumulative += probability[arm]; if (draw < cumulative) { selected = arm; break; } }
        Consume_Recovery(movement);
        return {selected >= 2 ? 1.f : -1.f, (selected&1) != 0};
    }
};

// Observe actual input numbers before the spread seed rewrites wire commands.
// Choices are held for a packet even when a shot interrupts its AA commands.
struct Classic_Global_Packet
{
    unsigned Serial = 0, Input = 0, Session = 0, Epoch = 0;
    bool Seen = false, Firing = false, Excluded = false, Reference_Seen = false;
    float Base = 0.f;
    void Reset() { *this = {}; }
    void Observe(unsigned input, int choked, unsigned session, unsigned epoch)
    {
        if (Seen && input == Input && session == Session && epoch == Epoch) return;
        if (!Seen || choked == 0 || input != Input + 1u || session != Session || epoch != Epoch)
        { ++Serial; Firing = Excluded = Reference_Seen = false; }
        Input = input; Session = session; Epoch = epoch; Seen = true;
    }
    float Hold_Base(float base)
    {
        if (!Reference_Seen) { Base = base; Reference_Seen = true; }
        return Base;
    }
    static int Phase_Command(unsigned input, unsigned phase) { return static_cast<int>((input ^ phase) & 1u); }
};

// Keep the advertised eye yaw independent of BOTH the hidden side and phase.
// Reflect the existing choked offsets around that fixed sent reference.
// This removes a direct formula leak, not every possible animation cue.
inline float Classic_Global_Yaw(float base, int phase, bool send, float first, float second, float sent, float hidden_side)
{
    if (send) return base+sent;
    const float chosen = (phase&1) == 0 ? first : second;
    return base+(hidden_side < 0.f ? std::remainder(2.f*sent-chosen,360.f) : chosen);
}
