#include "../src/anti_aim/Native_Animation_Model.hpp"
#include "../src/anti_aim/Classic_Global_Defense.hpp"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
static double Clock() { return 0.; }
static double Slow_Clock() { static double time; return time += .3; }
static double Real_Clock()
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
int main()
{
    unsigned int inf_bits = 0x7f800000u, nan_bits = 0x7fc00000u;
    float inf_val = 0.f, nan_val = 0.f;
    std::memcpy(&inf_val, &inf_bits, sizeof(inf_val));
    std::memcpy(&nan_val, &nan_bits, sizeof(nan_val));
    CHECK(!AA_Finite(nan_val) && !AA_Finite(inf_val) && AA_Finite(123.5f));
    CHECK(AA_Model_Effective_Mode(2,1,3)==1 && AA_Model_Effective_Mode(2,1,0)==2);
    CHECK(AA_Model_Effective_Mode(1,2,3)==1 && AA_Model_Effective_Mode(0,2,3)==0);
    CHECK(AA_Model_Effective_Mode(2,2,3)==2 && AA_Model_Effective_Mode(2,0,3)==0);
    CHECK(AA_Model_Effective_Mode(2,9,3)==0 && AA_Model_Effective_Mode(2,1,-1)==0);
    AA_Animation_State seed; seed.Initialized = true;
    AA_Animation_Input in; in.Time = 5.f;
    AA_Model_Controller model;
    model.Prepare(1, 1, 1, seed, in, true);
    CHECK(model.Valid && !model.Observer_Known);
    CHECK(model.Plan(2, 46.f, -135.f, -179.f, -89.f, 0, 1, 5, 0, false, Clock) == 46.f);
    CHECK(model.Fallback == 2);
    model.Advance(-135.f); model.Submit(true, -135.f, model.Input.Time, 0.f, 0.f);
    CHECK(model.Observer_Known);
    const float feet = model.Processing[0].Feet, time = model.Input.Time;
    model.Prepare(1, 1, 1, seed, in, true); model.Advance(-135.f);
    CHECK(model.Duplicate && model.Processing[0].Feet == feet && model.Input.Time == time);
    unsigned improved[4]{};
    for (unsigned command = 2; command <= 402; ++command)
    {
        in.Time += in.Dt;
        int row = (command / 50) % 4;
        in.X = row == 0 ? 0.f : row == 1 ? 90.f : row == 2 ? 30.f : 250.f;
        model.Prepare(command, 1, 1, seed, in, true);
        const unsigned phase = command & 1u;
        const int side = command & 8u ? 1 : -1;
        const float sent = AA_Wrap(-135.f + (command / 7) * 5.f);
        const float legacy = Classic_Global_Yaw(AA_Wrap(sent + 135.f), phase, false, 46.f, 136.f, -135.f, static_cast<float>(side));
        const auto before = model;
        if (row == 3)
        {
            auto shadow = before; shadow.Observe_Mode(AA_Model_Effective_Mode(2,1,row));
            const unsigned applied = shadow.Applied[3];
            const bool previously_guided = shadow.Packet_Guided;
            CHECK(shadow.Plan(AA_Model_Effective_Mode(2,1,row),legacy,sent,-179.f,-89.f,phase,side,5,row,false,Clock)==legacy);
            CHECK(!shadow.Guided && shadow.Applied[3]==applied && shadow.Packet_Guided==previously_guided);
            shadow.Observe_Mode(2); CHECK(shadow.Packet_Mode_Mixed);
            shadow.Submit(true,sent,shadow.Input.Time,in.X,in.Y);
            CHECK(shadow.Packet_Mode==-1 && !shadow.Packet_Mode_Mixed && !shadow.Packet_Proposed);
        }
        const auto baseline = model.Evaluate(sent, -179.f, -89.f, phase, side, 5, 75.f, false);
        CHECK(std::fabs(AA_Wrap(baseline.First - legacy)) < .001f);
        float shadow = model.Plan(1, legacy, sent, -179.f, -89.f, phase, side, 5, row, false, Clock);
        CHECK(shadow == legacy && !model.Guided);
        model = before;
        const float chosen = model.Plan(2, legacy, sent, -179.f, -89.f, phase, side, 5, row, false, Clock);
        CHECK(AA_Finite(chosen));
        if (model.Guided)
        {
            CHECK(model.Separation > model.Baseline + .25f);
            CHECK(std::fabs(model.Desired) <= seed.Max_Body);
            ++improved[row];
        }
        else CHECK(chosen == legacy);
        if (model.Guided && command % 5 != 0)
        {
            auto duplicate = model;
            duplicate.Advance(chosen);
            duplicate.Prepare(command, 1, 1, seed, in, true);
            CHECK(duplicate.Plan(2, legacy, sent, -179.f, -89.f, phase, side, 5, row, false, Clock) == chosen);
            const float duplicate_feet = duplicate.Processing[0].Feet;
            duplicate.Advance(chosen); CHECK(duplicate.Processing[0].Feet == duplicate_feet);
            CHECK(duplicate.Plan(2, sent, sent, -179.f, -89.f, phase, side, 2, row, true, Clock) == sent);
            duplicate.Advance(sent); CHECK(duplicate.Valid == (AA_Wrap(sent - chosen) == 0.f));
        }
        if (command % 5 == 0)
        {
            // Forced/short final groups retain their exact public yaw. A shot
            // or use action goes straight to Advance with its real eye yaw.
            CHECK(model.Plan(2, sent, sent, -179.f, -89.f, phase, side, 2, row, true, Clock) == sent);
            const float firing_eye = 12.5f;
            model.Advance(firing_eye);
            model.Submit(true, firing_eye, model.Input.Time, in.X, in.Y);
            CHECK(model.Observer_Known && model.Observer[0].Eye == firing_eye);
        }
        else model.Advance(chosen);
    }
    for (int row = 0; row < 4; ++row) CHECK(improved[row] > 0);
    auto long_session = model;
    long_session.Input.Time = 65536.125f; long_session.Observer_Time = 65536.f; long_session.Input.Dt = .001f;
    CHECK(long_session.Evaluate(-135.f, -179.f, -89.f, 0, 1, 7, 75.f, true).Complete);
    CHECK(model.Plan(2, 46.f, -135.f, -179.f, -89.f, 0, 1, 5, 0, false, Slow_Clock) == 46.f);
    CHECK(model.Fallback == 4 && !model.Guided);
    double total = 0., maximum = 0.; unsigned budget = 0;
    for (int repeat = 0; repeat < 400; ++repeat)
    {
        const double start = Real_Clock();
        model.Plan(2, 46.f, -135.f, -179.f, -89.f, 0, 1, 7, 0, false, Real_Clock);
        const double elapsed = Real_Clock() - start;
        total += elapsed; maximum = (std::max)(maximum, elapsed); budget += model.Fallback == 4;
    }
    std::printf("Planner cost: avg %.4f max %.4f ms, %u/400 budget fallbacks (host scheduling included).\n", total / 400., maximum, budget);
    model.Submit(false, 0.f, 0.f, 0.f, 0.f); CHECK(!model.Valid && !model.Observer_Known);
    model.Prepare(500, 1, 1, seed, in, false); CHECK(!model.Valid);
    model.Prepare(500, 1, 1, seed, in, true); CHECK(model.Valid && !model.Observer_Known);
    model.Submit(true, 30.f, model.Input.Time, 0.f, 0.f);
    model.Prepare(501, 1, 2, seed, in, true); CHECK(model.Valid && !model.Observer_Known);
    model.Prepare(502, 1, 2, seed, in, true);
    const float legacy = 136.f;
    CHECK(model.Plan(0, legacy, -135.f, -179.f, -89.f, 0, 1, 5, 0, false, Clock) == legacy);
    in.Dt = .00001f; model.Prepare(503, 1, 2, seed, in, true); CHECK(!model.Valid);
    std::printf("PASS: conservative modeled improvements in rows %u/%u/%u/%u; shadow, send, reset and budget guards.\n",
        improved[0], improved[1], improved[2], improved[3]);
    return 0;
}
