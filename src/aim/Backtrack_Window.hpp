#pragma once
#include <algorithm>
#include <cmath>
#include "../prediction/Prediction_Timing.hpp"

struct Backtrack_Record_Window
{
    static constexpr int Capacity = 4;
    int Ages[Capacity]{}, Count = 0;
    template <typename Valid> void Build(const float* times, const bool* compatible, const bool* breaks,
        int count, bool newest_only, float ideal, Valid valid)
    {
        *this = {};
        count = std::clamp(count, 0, 24);
        if (newest_only) count = (std::min)(count, 1);
        int available[24], total = 0;
        for (int age = 0; age < count; ++age)
        {
            if (compatible[age] && Prediction_Time_Finite(times[age]) && valid(times[age])) available[total++] = age;
            if (breaks[age]) break; // The record at the break may be usable; nothing older is.
        }
        // Preserve the two newest usable records and their existing priority.
        while (Count < 2 && Count < total) { Ages[Count] = available[Count]; ++Count; }
        if (!Prediction_Time_Finite(ideal) || ideal < 0.f) return;
        while (Count < Capacity && Count < total)
        {
            int best = -1;
            for (int i = 0; i < total; ++i)
            {
                const int age = available[i];
                bool used = false;
                for (int j = 0; j < Count; ++j) used |= Ages[j] == age;
                if (!used && (best < 0 || std::fabs(times[age] - ideal) < std::fabs(times[best] - ideal))) best = age;
            }
            if (best < 0) break;
            Ages[Count++] = best;
        }
    }
};

// Order of record head options before the world probes (Lag_Records_Scan_Head). std::sort needs a strict weak
// ordering: breaking ties by point only within one record made an option of another record "equal" to two ordered
// points of the same record, which is not transitive. Lexicographic: score, clearance, newer record, point.
inline bool Backtrack_Option_Before(float score_x, float clearance_x, int age_x, int point_x,
    float score_y, float clearance_y, int age_y, int point_y, bool search)
{
    if (score_x != score_y) return score_x > score_y;
    if (!search) return false;
    if (clearance_x != clearance_y) return clearance_x > clearance_y;
    if (age_x != age_y) return age_x < age_y;
    return point_x < point_y;
}

// All-newest points can otherwise consume the eight penetration probes before
// any older record is tried. Give each selected record one probe, then fill by score.
struct Backtrack_Probe_Order
{
    int Indices[8]{}, Count = 0;
    void Build(const int* sorted_ages, int options, const Backtrack_Record_Window& records)
    {
        *this = {};
        if (options <= 0) return;
        Indices[Count++] = 0;
        for (int r = 0; r < records.Count && Count < 8; ++r)
            for (int option = 0; option < options; ++option)
                if (sorted_ages[option] == records.Ages[r])
                {
                    bool used = false;
                    for (int i = 0; i < Count; ++i) used |= Indices[i] == option;
                    if (!used) Indices[Count++] = option;
                    break;
                }
        for (int option = 0; option < options && Count < 8; ++option)
        {
            bool used = false;
            for (int i = 0; i < Count; ++i) used |= Indices[i] == option;
            if (!used) Indices[Count++] = option;
        }
    }
};
