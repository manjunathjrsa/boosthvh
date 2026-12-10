#pragma once
#include "Prediction_Timing.hpp"
#include <algorithm>
#include <cmath>

struct Forecast_Identity
{
    unsigned Session = 0, Model = 0, Revision = 0, Clock = 0, Interval_Us = 0, Policy = 0;
    bool Matches(const Forecast_Identity& b) const
    { return Session == b.Session && Model == b.Model && Revision == b.Revision && Clock==b.Clock && Interval_Us==b.Interval_Us && Policy==b.Policy; }
};

// Four alternatives, including the exact incumbent. Horizontal free-path
// comparisons select parameters; the existing swept physics still builds the
// actual shot trajectory. Never treat this as an authoritative hitbox test.
struct Forecast_Parameters
{
    float Velocity[3]{}, Turn = 0.f;
    bool Valid = false;
};

struct Forecast_Selector
{
    static constexpr int Models = 4, Pending_Capacity = 8, History_Capacity = 16;
    struct Trial
    {
        bool Active = false, Ground = false, Valid[Models]{};
        float Base = 0.f, End = 0.f, Last = 0.f, Interval = 0.f, Real = 0.f;
        float Last_Position[2]{}, Position[Models][2]{};
        float Origin[3]{};
        Forecast_Parameters Parameters[Models]{};
        int Horizon = 0;
    } Pending[Pending_Capacity]{};
    struct Result
    {
        bool Ground = false, Valid[Models]{};
        int Horizon = 0;
        float Error[Models]{};
        float Real = 0.f;
    } History[History_Capacity]{};
    Forecast_Identity Identity{};
    unsigned Next = 0, Count = 0, Completed = 0, Dropped = 0;
    float Staged = -1.f;
    float Last_Observation=-1.f,Last_Real=-1.f;
    bool Initialized = false;

    void Reset() { *this = {}; Staged = -1.f; }
    void Bind(const Forecast_Identity& key)
    {
        if (!Initialized || !Identity.Matches(key)) { Reset(); Identity = key; Initialized = true; }
    }
    static bool Point(const Forecast_Parameters& p, float interval, int ticks, const float* origin, float* out)
    {
        if (!p.Valid || ticks < 1 || ticks > 100 || !Prediction_Time_Finite(interval) || interval <= 0.f || interval > .1f
            || !Prediction_Time_Finite(p.Turn)) return false;
        float vx = p.Velocity[0], vy = p.Velocity[1];
        if (!Prediction_Time_Finite(vx) || !Prediction_Time_Finite(vy) || !Prediction_Time_Finite(origin[0])
            || !Prediction_Time_Finite(origin[1])) return false;
        out[0] = origin[0]; out[1] = origin[1];
        const float c = std::cos(p.Turn*interval*.5f), s = std::sin(p.Turn*interval*.5f);
        for (int i = 0; i < ticks; ++i)
        {
            float x = vx*c-vy*s; vy = vx*s+vy*c; vx = x;
            out[0] += vx*interval; out[1] += vy*interval;
            x = vx*c-vy*s; vy = vx*s+vy*c; vx = x;
        }
        return Prediction_Time_Finite(out[0]) && Prediction_Time_Finite(out[1]);
    }
    void Observe(float simulation, float real, const float* origin, bool ground, const Forecast_Identity& key)
    {
        Bind(key);
        if (!Prediction_Time_Finite(simulation) || !Prediction_Time_Finite(real)
            || !Prediction_Time_Finite(origin[0]) || !Prediction_Time_Finite(origin[1])) return;
        if(simulation<Last_Observation || real<Last_Real) {Reset();Bind(key);}
        Last_Observation=simulation;Last_Real=real;
        for (auto& trial : Pending)
        {
            if (!trial.Active) continue;
            if (real < trial.Real || real-trial.Real > 1.5f || ground != trial.Ground || simulation < trial.Last)
            { trial.Active = false; ++Dropped; continue; }
            if (simulation == trial.Last) continue;
            // A gap beyond the verified packet span cannot establish an exact bracket.
            if (simulation-trial.Last > 24.f*trial.Interval+.0005f)
            { trial.Active = false; ++Dropped; continue; }
            if (simulation <= trial.End+.0005f)
            {
                trial.Last = simulation; trial.Last_Position[0] = origin[0]; trial.Last_Position[1] = origin[1];
                continue;
            }
            trial.Active = false;
            // Compare movement at the last OBSERVED simulation timestamp.
            // Comparing a continuous endpoint to a packet-held earlier origin
            // would teach a velocity/turn model to compensate for packet phase.
            const int observed_ticks=static_cast<int>((trial.Last-trial.Base)/trial.Interval+.5f);
            if(observed_ticks<1 || observed_ticks>100) {++Dropped;continue;}
            auto& row = History[Next++ % History_Capacity]; row = {};
            row.Horizon = trial.Horizon; row.Ground = ground;row.Real=real;
            for (int model = 0; model < Models; ++model)
            {
                float position[2];
                row.Valid[model] = trial.Valid[model] && Point(trial.Parameters[model],trial.Interval,
                    observed_ticks,trial.Origin,position);
                if(row.Valid[model]) row.Error[model] = std::hypot(position[0]-trial.Last_Position[0],
                    position[1]-trial.Last_Position[1]);
            }
            Count = (std::min)(Count+1u,static_cast<unsigned>(History_Capacity)); ++Completed;
        }
    }
    bool Stage(float simulation, float real, float interval, int horizon, const float* origin, bool ground,
        const Forecast_Identity& key, const Forecast_Parameters (&models)[Models])
    {
        Bind(key);
        if (!Prediction_Time_Finite(simulation) || !Prediction_Time_Finite(real) || simulation == Staged
            || !Prediction_Time_Finite(interval) || interval <= 0.f || interval > .1f || horizon < 1 || horizon > 100) return false;
        Trial* slot = nullptr;
        for (auto& entry : Pending) if (!entry.Active) { slot = &entry; break; }
        if (!slot) { ++Dropped; return false; } // No silent eviction of a live check.
        *slot = {}; slot->Base = slot->Last = simulation; slot->End = simulation + horizon*interval;
        slot->Real = real; slot->Interval = interval; slot->Horizon = horizon; slot->Ground = ground;
        std::copy(origin,origin+3,slot->Origin);
        std::copy(models,models+Models,slot->Parameters);
        slot->Last_Position[0] = origin[0]; slot->Last_Position[1] = origin[1];
        for (int i = 0; i < Models; ++i) slot->Valid[i] = Point(models[i],interval,horizon,origin,slot->Position[i]);
        slot->Active = slot->Valid[0]; Staged = simulation;
        return slot->Active;
    }
    int Choose(int horizon, bool ground, const Forecast_Parameters (&models)[Models], float real=-1.f) const
    {
        if(real<0.f)real=Last_Real;
        if(!Prediction_Time_Finite(real))return 0;
        int best = 0; float best_mean = 1e30f;
        for (int candidate = 1; candidate < Models; ++candidate)
        {
            if (!models[candidate].Valid) continue;
            int n = 0; float before = 0.f, after = 0.f, max_before = 0.f, max_after = 0.f;
            for (unsigned back = 1; back <= Count && n < 6; ++back)
            {
                const auto& row = History[(Next-back)%History_Capacity];
                if (real<row.Real || real-row.Real>2.5f || row.Ground != ground || std::abs(row.Horizon-horizon)>2
                    || !row.Valid[0] || !row.Valid[candidate]) continue;
                ++n; before += row.Error[0]; after += row.Error[candidate];
                max_before = (std::max)(max_before,row.Error[0]); max_after = (std::max)(max_after,row.Error[candidate]);
            }
            if (n == 6 && after+.0001f < before && max_after <= max_before * 1.15f + 4.f && after/6.f < best_mean)
            { best = candidate; best_mean = after/6.f; }
        }
        return best;
    }
};
