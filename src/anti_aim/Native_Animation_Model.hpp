#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// CS:S v34 client 4A9590E7 / server 4A959276. Verified against the native
// body-yaw routines by tests/native_animation_oracle.cpp. This is animation
// math, not an assertion about a remote server's tick schedule or hitboxes.
inline float AA_Wrap(float a)
{
    if (a >= -540.f && a <= 540.f)
    {
        if (a > 180.f) a -= 360.f;
        if (a < -180.f) a += 360.f;
        return a;
    }
    a = std::fmod(a, 360.f);
    if (a > 180.f) a -= 360.f;
    if (a < -180.f) a += 360.f;
    return a;
}
inline bool AA_Finite(float a)
{
    std::uint32_t bits; std::memcpy(&bits, &a, sizeof(bits));
    volatile std::uint32_t observed = bits;
    return (observed & 0x7f800000u) != 0x7f800000u;
}
struct AA_Animation_State
{
    float Eye = 0.f, Pitch = 0.f, Goal = 0.f, Feet = 0.f, Last_Turn = 0.f;
    float Max_Body = 90.f;
    int Leg_Mode = 0;
    bool Initialized = false;
    bool Valid() const
    {
        return AA_Finite(Eye) && AA_Finite(Pitch) && std::fabs(Pitch) <= 4096.f
            && AA_Finite(Goal) && AA_Finite(Feet) && AA_Finite(Last_Turn)
            && std::fabs(Eye) <= 4096.f && std::fabs(Goal) <= 4096.f && std::fabs(Feet) <= 4096.f
            && AA_Finite(Max_Body) && Max_Body > 0.f && Max_Body <= 180.f
            && Leg_Mode >= 0 && Leg_Mode <= 2;
    }
};
struct AA_Animation_Input
{
    float Eye = 0.f, Pitch = 0.f, X = 0.f, Y = 0.f, Time = 0.f, Dt = .015f;
    float Rate = 720.f, Face_Front = 3.f;
    bool Valid() const
    {
        return AA_Finite(Eye) && std::fabs(Eye) <= 4096.f && AA_Finite(Pitch) && std::fabs(Pitch) <= 4096.f
            && AA_Finite(X) && AA_Finite(Y)
            && std::fabs(X) < 10000.f && std::fabs(Y) < 10000.f && AA_Finite(Time)
            && AA_Finite(Dt) && Dt >= .001f && Dt <= .05f && AA_Finite(Rate)
            && Rate > 0.f && Rate <= 5000.f && AA_Finite(Face_Front) && Face_Front >= 0.f && Face_Front <= 60.f;
    }
};
inline float AA_Converge(float current, float goal, float rate, float gap, float dt)
{
    const float delta = AA_Wrap(goal - current), distance = std::fabs(delta);
    // The original x87 keeps scale*rate*dt in its register until the final
    // float store. Early SSE rounding can cross the strict max-gap branch.
    const double scale = std::clamp(static_cast<double>(distance) * static_cast<double>(.02222222276031971f),
        static_cast<double>(.01f), 1.0);
    float move = static_cast<float>(scale * static_cast<double>(rate) * static_cast<double>(dt));
    if (distance > gap) move = distance - gap;
    return AA_Wrap(distance < move ? goal : current + (delta > 0.f ? move : -move));
}
inline void AA_Animation_Step(AA_Animation_State& s, const AA_Animation_Input& in)
{
    s.Eye = in.Eye;
    s.Pitch = in.Pitch; // Carried for diagnostics; BodyYaw itself does not use pitch.
    if (!s.Initialized)
    {
        s.Initialized = true; s.Goal = s.Feet = in.Eye; s.Last_Turn = 0.f;
    }
    else if (std::hypot(in.X, in.Y) > .5f)
    {
        if (s.Leg_Mode == 0 || s.Leg_Mode == 1) s.Goal = in.Eye;
        else
        {
            s.Goal = std::atan2(in.Y, in.X) * (180.f / 3.14159265358979323846f);
            if (std::cos(AA_Wrap(in.Eye - s.Goal) * (.017453292519943295f)) < -.01f) s.Goal += 180.f;
        }
    }
    else if (in.Time - s.Last_Turn > in.Face_Front) s.Goal = in.Eye;
    else
    {
        const float delta = AA_Wrap(s.Goal - in.Eye);
        // v34 shifts the old goal by MaxBodyYaw, rather than assigning
        // eye +/- MaxBodyYaw. Do not substitute a newer SDK's idle rule.
        if (std::fabs(delta) > s.Max_Body) s.Goal += delta > 0.f ? -s.Max_Body : s.Max_Body;
    }
    s.Goal = AA_Wrap(s.Goal);
    if (s.Goal != s.Feet)
    {
        s.Feet = AA_Converge(s.Feet, s.Goal, in.Rate, s.Max_Body, in.Dt);
        s.Last_Turn = in.Time;
    }
}

inline int AA_Model_Effective_Mode(int configured, int air, int movement)
{
    if (configured < 0 || configured > 2 || movement < 0 || movement > 3) return 0;
    if (movement != 3) return configured;
    return air < 0 || air > 2 ? 0 : (std::min)(configured, air);
}

// No player IDs: one continuous model and four shared movement counters.
// Observer hypotheses see submitted eyes only; processing hypotheses receive
// every generated command, including firing and explicit view actions.
struct AA_Model_Controller
{
    static constexpr int Seeds = 8;
    AA_Animation_State Processing[Seeds]{}, Observer[Seeds]{};
    AA_Animation_Input Input{};
    unsigned Command = 0, Session = 0, Epoch = 0;
    float Observer_Time = 0.f, Last_Native_Time = 0.f, Previous_Eye = 0.f;
    float Desired = 0.f, Separation = 0.f, Baseline = 0.f, Error = 0.f, Candidate = 0.f;
    float Server_Feet = 0.f, Observer_Feet = 0.f;
    float Packet_Target = 0.f, Packet_Gap = 0.f;
    unsigned Solves[4]{}, Applied[4]{}, Fallbacks[6]{};
    bool Valid = false, Observer_Known = false, Duplicate = false, Guided = false, Previous_Guided = false;
    bool Packet_Guided = false;
    int Packet_Mode = -1;
    bool Packet_Mode_Mixed = false, Packet_Proposed = false;
    int Fallback = 1; // 0 selected, 1 state/profile, 2 no observer, 3 no gain, 4 budget, 5 ineligible
    void Reset()
    {
        Valid = Observer_Known = Duplicate = Guided = Previous_Guided = false;
        Command = Session = Epoch = 0; Fallback = 1;
        Desired = Separation = Baseline = Error = Candidate = Server_Feet = Observer_Feet = 0.f;
        Packet_Target = Packet_Gap = 0.f; Packet_Guided = false;
        Prefix_Baseline=Prefix_Candidate=0.f;
        Packet_Mode = -1; Packet_Mode_Mixed = Packet_Proposed = false;
    }
    void Prepare(unsigned command, unsigned session, unsigned epoch,
        const AA_Animation_State& seed, const AA_Animation_Input& input, bool profile)
    {
        Guided = false; Fallback = 5; Desired = Separation = Baseline = Error = 0.f;
        Duplicate = Valid && command == Command && session == Session && epoch == Epoch;
        if (!profile || !seed.Valid() || !input.Valid()) { Reset(); return; }
        if (Duplicate) return;
        if (!Valid || command != Command + 1u || Session != session || Epoch != epoch
            || input.Time < Last_Native_Time || input.Time - Last_Native_Time > .25f)
        {
            for (int i = 0; i < Seeds; ++i)
            {
                Processing[i] = Observer[i] = seed;
                Processing[i].Feet = Observer[i].Feet = AA_Wrap(seed.Feet + i * 45.f);
                Processing[i].Goal = Observer[i].Goal = AA_Wrap(seed.Goal + i * 45.f);
            }
            Input = input; Observer_Known = false; Observer_Time = input.Time;
            Previous_Eye = seed.Eye; Previous_Guided = false;
            Packet_Target = Packet_Gap = 0.f; Packet_Guided = false;
            Packet_Mode = -1; Packet_Mode_Mixed = Packet_Proposed = false;
        }
        else
        {
            // Advance on the command timeline, not render-frame cadence.
            const float time = Input.Time + input.Dt;
            Input = input; Input.Time = time;
        }
        Last_Native_Time = input.Time; Command = command; Session = session; Epoch = epoch; Valid = true;
    }
    struct Result
    {
        float Gap = 180.f, Error = 0.f, Change = 0.f, First = 0.f, Server = 0.f, Observer = 0.f;
        float Prefix_Gap = 180.f, Commands[15]{};
        bool Complete = true;
    };
    float Prefix_Baseline = 0.f, Prefix_Candidate = 0.f;
    unsigned Prefix_Checks = 0, Prefix_Timeouts = 0;
    void Observe_Mode(int mode)
    {
        if (!Valid || Duplicate) return;
        if (Packet_Mode < 0) Packet_Mode = mode;
        else Packet_Mode_Mixed |= Packet_Mode != mode;
    }
    Result Evaluate(float sent, float first, float second, unsigned phase, int side,
        int remaining, float desired, bool steer, double (*now)() = nullptr, double start = 0.) const
    {
        Result result; float commands[15]{};
        AA_Animation_State nominal = Processing[0];
        auto in = Input;
        for (int n = 0; n < remaining; ++n)
        {
            if (now && now() - start >= .25) { result.Complete = false; return result; }
            float eye = sent;
            if (n + 1 < remaining)
            {
                const float legacy = (phase + n) & 1u ? second : first;
                eye = AA_Wrap(sent + (side < 0 ? -legacy : legacy));
                if (steer)
                {
                    // Greedy exact-model search toward the feet needed after
                    // the final public command. The outer evaluator always
                    // checks the SAME sequence against all uncertain seeds.
                    float best = 1e9f, chosen = eye;
                    for (int k = 0; k < 12; ++k)
                    {
                        const float candidate = AA_Wrap(sent + k * 30.f);
                        auto trial = nominal; auto step = in; step.Eye = candidate;
                        AA_Animation_Step(trial, step);
                        auto final = step; final.Eye = sent; final.Time += final.Dt;
                        AA_Animation_Step(trial, final);
                        const float error = std::fabs(AA_Wrap(sent - trial.Feet - desired));
                        if (error < best) { best = error; chosen = candidate; }
                    }
                    eye = chosen;
                }
            }
            commands[n] = eye;
            result.Commands[n] = eye;
            if (!n) result.First = eye;
            result.Change += std::fabs(AA_Wrap(eye - (n ? commands[n - 1] : Previous_Eye)));
            in.Eye = eye; AA_Animation_Step(nominal, in); in.Time += in.Dt;
        }
        for (int i = 0; i < Seeds; ++i)
        {
            if (now && now() - start >= .25) { result.Complete = false; return result; }
            auto server = Processing[i], observer = Observer[i]; auto step = Input;
            for (int n = 0; n < remaining; ++n)
            { step.Eye = commands[n]; AA_Animation_Step(server, step); step.Time += step.Dt; }
            // Two plausible observation schedules: one update on receipt,
            // or continuous reconstruction at the previous public eye.
            for (int cadence = 0; cadence < 2; ++cadence)
            {
                auto obs = observer; auto observation = Input;
                // Integer-bounded sampling also works when float clock ULPs
                // exceed a small tick interval during a very long session.
                for (int tick = 1; cadence && tick <= 320; ++tick)
                {
                    const float time = Observer_Time + Input.Dt * tick;
                    if (time >= step.Time - Input.Dt * 1.5f) break;
                    if (now && !(tick & 31) && now() - start >= .25)
                    { result.Complete = false; return result; }
                    observation.Time = time; observation.Eye = obs.Eye;
                    AA_Animation_Step(obs, observation);
                }
                observation.Time = step.Time - Input.Dt; observation.Eye = sent;
                AA_Animation_Step(obs, observation);
                result.Gap = (std::min)(result.Gap, std::fabs(AA_Wrap(server.Feet - obs.Feet)));
                result.Error = (std::max)(result.Error, std::fabs(AA_Wrap(sent - server.Feet - desired)));
                if (!i && !cadence) { result.Server = server.Feet; result.Observer = obs.Feet; }
            }
        }
        return result;
    }
    bool Evaluate_Prefixes(Result& result, int remaining, double (*now)(), double start) const
    {
        if (remaining<2 || remaining>15) return false;
        result.Prefix_Gap=180.f;
        for(int seed=0;seed<Seeds;++seed)
        {
            auto server=Processing[seed],continuous=Observer[seed];
            int next_tick=1;
            for(int prefix=0;prefix<remaining;++prefix)
            {
                if(now && now()-start>=.25) return false;
                auto step=Input;step.Time+=prefix*Input.Dt;step.Eye=result.Commands[prefix];
                AA_Animation_Step(server,step);
                if(!prefix) continue;
                const float cutoff=step.Time-.5f*Input.Dt;
                while(next_tick<=320 && Observer_Time+next_tick*Input.Dt<cutoff)
                {
                    if(now && !(next_tick&31) && now()-start>=.25) return false;
                    auto tick=Input;tick.Time=Observer_Time+next_tick++*Input.Dt;tick.Eye=continuous.Eye;
                    AA_Animation_Step(continuous,tick);
                }
                for(int cadence=0;cadence<2;++cadence)
                {
                    auto observer=cadence ? continuous:Observer[seed];
                    // An early serialization publishes its actual last command.
                    AA_Animation_Step(observer,step);
                    result.Prefix_Gap=(std::min)(result.Prefix_Gap,std::fabs(AA_Wrap(server.Feet-observer.Feet)));
                }
            }
        }
        return true;
    }
    static bool Better(const Result& a, const Result& b, bool prefixes = false)
    {
        if(prefixes && std::fabs(a.Prefix_Gap-b.Prefix_Gap)>.05f) return a.Prefix_Gap>b.Prefix_Gap;
        if (std::fabs(a.Gap - b.Gap) > .05f) return a.Gap > b.Gap;
        if (std::fabs(a.Error - b.Error) > .05f) return a.Error < b.Error;
        return a.Change < b.Change;
    }
    float Plan(int mode, float legacy, float sent, float first_delta, float second_delta,
        unsigned phase, int side, int remaining, int movement, bool sending, double (*now)(), int prefix_mode = 0)
    {
        Guided = false;
        if (!mode || !Valid || movement < 0 || movement > 3) { Fallback = 1; return legacy; }
        if (Duplicate)
        {
            Guided = mode == 2 && Previous_Guided && !sending;
            Fallback = Guided ? 0 : 5;
            return Guided ? Previous_Eye : legacy;
        }
        if (!Observer_Known || Input.Time < Observer_Time || Input.Time - Observer_Time > .3f)
        { Fallback = 2; return legacy; }
        // Sending is never postponed or redirected to complete a sequence.
        if (sending) { Fallback = 5; return legacy; }
        const double start = now(); ++Solves[movement];
        remaining = std::clamp(remaining, 2, 15);
        const float targets[] = {60.f, 75.f, 89.f};
        const float desired = (side < 0 ? -1.f : 1.f) * (std::min)(75.f, Processing[0].Max_Body);
        Result baseline = Evaluate(sent, first_delta, second_delta, phase, side, remaining, desired, false, now, start);
        if (!baseline.Complete) { Fallback = 4; ++Fallbacks[4]; return legacy; }
        if(prefix_mode==2 && !Evaluate_Prefixes(baseline,remaining,now,start))
        { ++Prefix_Timeouts;Fallback=4;++Fallbacks[4];return legacy; }
        Result best = baseline; float target = desired;
        Baseline = baseline.Gap;
        for (float magnitude : targets)
        {
            if (now() - start >= .25) { Fallback = 4; ++Fallbacks[4]; return legacy; }
            const float proposed = (side < 0 ? -1.f : 1.f) * (std::min)(magnitude, Processing[0].Max_Body);
            Result trial = Evaluate(sent, first_delta, second_delta, phase, side, remaining, proposed, true, now, start);
            if (!trial.Complete) { Fallback = 4; ++Fallbacks[4]; return legacy; }
            if(prefix_mode==2 && !Evaluate_Prefixes(trial,remaining,now,start))
            { ++Prefix_Timeouts;Fallback=4;++Fallbacks[4];return legacy; }
            if (Better(trial, best,prefix_mode==2)) { best = trial; target = proposed; }
        }
        if (now() - start >= .25) { Fallback = 4; ++Fallbacks[4]; return legacy; }
        Desired = target; Separation = best.Gap; Error = best.Error; Candidate = best.First;
        Server_Feet = best.Server; Observer_Feet = best.Observer;
        // Target-error improvement alone cannot enable control: require an
        // actual increase in the conservative separation objective.
        if (prefix_mode==2 ? (best.Prefix_Gap<=baseline.Prefix_Gap+.25f || best.Gap<baseline.Gap)
            : best.Gap<=baseline.Gap+.25f) { Fallback = 3; ++Fallbacks[3]; return legacy; }
        // Shadow work consumes only the remaining solver budget. Its timeout
        // never replaces an already completed legacy decision.
        if(prefix_mode==1)
        {
            auto a=baseline,b=best;
            if(Evaluate_Prefixes(a,remaining,now,start) && Evaluate_Prefixes(b,remaining,now,start))
            { Prefix_Baseline=a.Prefix_Gap;Prefix_Candidate=b.Prefix_Gap;++Prefix_Checks; }
            else ++Prefix_Timeouts;
        }
        else if(prefix_mode==2)
        { Prefix_Baseline=baseline.Prefix_Gap;Prefix_Candidate=best.Prefix_Gap;++Prefix_Checks; }
        Packet_Proposed = true;
        Fallback = 0; Guided = mode == 2;
        if (Guided)
        {
            ++Applied[movement]; Packet_Guided = true;
            Packet_Target = target; Packet_Gap = best.Gap;
        }
        return Guided ? best.First : legacy;
    }
    void Advance(float eye, float pitch = 0.f)
    {
        if (!Valid) return;
        if (!AA_Finite(eye) || !AA_Finite(pitch)) { Reset(); return; }
        if (Duplicate) { if (AA_Wrap(eye - Previous_Eye) != 0.f) Reset(); return; }
        Input.Eye = eye; Input.Pitch = pitch;
        for (auto& s : Processing) AA_Animation_Step(s, Input);
        Previous_Eye = eye; Previous_Guided = Guided;
    }
    void Submit(bool known, float eye, float time, float x, float y)
    {
        if (!known || !Valid || !AA_Finite(time) || time < Observer_Time || time - Observer_Time > .3f)
        { Reset(); return; }
        if (Observer_Known && time == Observer_Time)
        {
            if (AA_Wrap(eye - Observer[0].Eye) != 0.f) Reset();
            return;
        }
        auto in = Input; in.Eye = eye; in.Time = time; in.X = x; in.Y = y;
        if (!in.Valid()) { Reset(); return; }
        for (auto& state : Observer) AA_Animation_Step(state, in);
        Observer_Time = time; Observer_Known = true;
        Packet_Target = Packet_Gap = 0.f; Packet_Guided = false;
        Packet_Mode = -1; Packet_Mode_Mixed = Packet_Proposed = false;
    }
};
