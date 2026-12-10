#pragma once
#include "Classic_Global_Defense.hpp"

// Combat identity is independent of diagnostic names/focus. Fixed storage is
// bounded by v34's active slots; no opponent files or global state borrowing.
struct Hybrid_Defense_Policy
{
    struct Slot
    {
        Classic_Global_Defense_Policy Policy;
        unsigned Generation = 0;
        float Last[4] = {-100.f,-100.f,-100.f,-100.f};
    } Slots[65]{};
    void Reset() { for (int i = 1; i < 65; ++i) Reset_Enemy(i); }
    void Reset_Enemy(int enemy)
    { if (enemy>0 && enemy<65) Slots[enemy] = {}; }
    bool Observe(int enemy, unsigned generation, float time, const Classic_Defense_Feedback& feedback, bool head)
    {
        if (enemy<=0 || enemy>=65 || !Prediction_Time_Finite(time)) return false;
        auto& slot = Slots[enemy];
        if (slot.Generation != generation) { slot = {}; slot.Generation = generation; }
        if (!slot.Policy.Observe(feedback,head)) return false;
        for (int row = 0; row < 4; ++row)
        {
            // Shared recovery is consumed once per packet. The personal
            // residual contributes learned risk only, never a sticky second
            // transient that could outlive the shared recovery window.
            slot.Policy.Rows[row].Recovery_Groups=0;
            if (feedback.Global_Rows[row].Mass>0.f) slot.Last[row] = time;
        }
        return true;
    }
    float Probabilities(int enemy, unsigned generation, int movement, int active_enemies, float time,
        const float (&shared)[4], float (&result)[4]) const
    {
        std::copy(shared,shared+4,result);
        if (enemy<=0 || enemy>=65 || movement<0 || movement>=4 || active_enemies!=1 || !Prediction_Time_Finite(time)) return 0.f;
        const auto& slot = Slots[enemy];
        if (slot.Generation != generation || time<slot.Last[movement] || time-slot.Last[movement]>10.f) return 0.f;
        const auto& joint = slot.Policy.Rows[movement].Joint;
        float total = 0.f;
        for (int side=0;side<2;++side) for (int pitch=0;pitch<2;++pitch)
        {
            const float exposure = joint[side].Shots[pitch];
            if (!Prediction_Time_Finite(exposure) || exposure<3.f) return 0.f;
            total += exposure;
        }
        if (total<12.f) return 0.f;
        const float alpha = .25f*std::clamp((total-12.f)/12.f,0.f,1.f);
        float personal[4]; slot.Policy.Joint_Probabilities(movement,personal,false);
        for (int i=0;i<4;++i) result[i] = (1.f-alpha)*shared[i]+alpha*personal[i];
        return alpha;
    }
    static Classic_Global_Defense_Policy::Choice Draw(const float (&probabilities)[4], unsigned random)
    {
        const double draw = (random>>8)*(1.0/16777216.0); double cumulative = 0.; int chosen = 3;
        for (int i=0;i<4;++i) { cumulative += probabilities[i]; if (draw<cumulative) { chosen=i; break; } }
        return {chosen>=2 ? 1.f:-1.f,(chosen&1)!=0};
    }
};
