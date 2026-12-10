// r12.9.18: the fakelag break margin from the size of the server's corrections of my origin
// (Post_Network_Data_Received.hpp, Prediction_Origin_Note / Prediction_Origin_Margin), copied engine-free.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

float Prediction_Origin_Error_Real_Time = -1000.f, Prediction_Origin_Error_Size, Prediction_Origin_Error_Snapshot_Size = -1.f;
unsigned int Prediction_Origin_Error_Unmeasured;

inline void Prediction_Origin_Note(float Real_Time, bool Corrected)
{
    if (Corrected)
    {
        float Size = Prediction_Origin_Error_Snapshot_Size;
        if (Size < 0.f) { Size = 16.f; Prediction_Origin_Error_Unmeasured += 1; }
        if (Size <= 32.f)
        {
            const float Age = Real_Time - Prediction_Origin_Error_Real_Time;
            const float Recent = Age >= 0.f && Age <= 8.f ? Prediction_Origin_Error_Size * std::pow(.5f, Age) : 0.f;
            Prediction_Origin_Error_Size = (std::max)(Recent, Size);
            Prediction_Origin_Error_Real_Time = Real_Time;
        }
    }
    Prediction_Origin_Error_Snapshot_Size = -1.f;
}

inline float Prediction_Origin_Margin(float Now)
{
    const float Age = Now - Prediction_Origin_Error_Real_Time;
    if (!(Age >= 0.f) || Age > 8.f) return .5f;
    const float Recent = Prediction_Origin_Error_Size * std::pow(.5f, Age);
    return std::clamp(Recent * 1.5f, .5f, 16.f);
}

int main()
{
    assert(Prediction_Origin_Margin(5.f) == .5f);                       // nothing known: half a unit
    Prediction_Origin_Error_Snapshot_Size = 2.f; Prediction_Origin_Note(10.f, true);
    assert(std::fabs(Prediction_Origin_Margin(10.f) - 3.f) < 1e-4f);      // 1.5 x a 2-unit correction
    assert(std::fabs(Prediction_Origin_Margin(11.f) - 1.5f) < 1e-4f);     // halves every second
    assert(Prediction_Origin_Margin(20.f) == .5f);                       // forgotten
    Prediction_Origin_Error_Snapshot_Size = .1f; Prediction_Origin_Note(10.5f, true);
    assert(std::fabs(Prediction_Origin_Margin(10.5f) - 1.5f * 2.f * std::pow(.5f, .5f)) < 1e-3f); // a small one keeps the recent peak
    Prediction_Origin_Error_Snapshot_Size = 50.f; Prediction_Origin_Note(10.6f, true);
    assert(Prediction_Origin_Margin(10.6f) < 3.f);                       // a teleport is not movement
    Prediction_Origin_Note(10.7f, true);                                  // flagged but unreadable: conservative
    assert(Prediction_Origin_Margin(10.7f) == 16.f && Prediction_Origin_Error_Unmeasured == 1);
    Prediction_Origin_Note(10.8f, false);                                 // no correction changes nothing
    assert(Prediction_Origin_Margin(10.8f) > 15.f);
    assert(Prediction_Origin_Margin(5.f) == .5f);                         // clock went back: no stale margin
    std::puts("Origin correction margin: size-scaled, halving per second, teleports skipped, unreadable conservative");
}
