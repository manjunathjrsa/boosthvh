// QA tests that run the REAL anti-aim headers that cannot be built alone because they read game memory / interface
// variables: Anti_Bruteforce.hpp (Desync_Choked_Offset, state-history ring, learner books, Classic_Group_Begin) and
// Fakelag.hpp (Fakelag_Decide, classic and BOOST paths). See qa_aa_stack_fixture.hpp for how the chain is built.
#include "qa_aa_stack_fixture.hpp"

// ---------------------------------------------------------------------------------------------------------------
// Server feet-yaw model (base_playeranimstate.cpp ComputePoseParam_BodyYaw moving branch + ConvergeAngles), same as
// tests/anti_aim_desync.cpp, run against the real Desync_Choked_Offset

static float Wrap(float A)
{
    A = std::fmod(A, 360.f);
    if (A > 180.f) A -= 360.f;
    if (A < -180.f) A += 360.f;
    return A;
}

static void Converge(float Goal, float Rate, float Gap, float Time, float& Current)
{
    const float Difference = Wrap(Goal - Current);
    const float Absolute = std::fabs(Difference);
    float Scale = 1.f;
    if (Absolute <= 45.f) Scale = std::clamp(Absolute / 45.f, 0.01f, 1.f);
    float Move = Rate * Time * Scale;
    if (Absolute > Gap) Move = Absolute - Gap;
    if (Absolute < Move) Current = Goal;
    else Current += Difference > 0.f ? Move : -Move;
    Current = Wrap(Current);
}

// One packet group: Choked commands at the offset yaw, then the sent one. Returns feet - sent eye after the send.
static float Run_Group(float& Feet, float Eye, float Desync, int Choked, float Interval, float Drift, int Index_Shift = 0)
{
    for (int Index = 0; Index != Choked; ++Index)
        Converge(Wrap(Eye + Drift * Index + Desync_Choked_Offset(Desync, Interval, Index + Index_Shift)), 720.f, 90.f, Interval, Feet);
    const float Sent = Eye + Drift * Choked;
    Converge(Wrap(Sent), 720.f, 90.f, Interval, Feet);
    return Wrap(Feet - Sent);
}

static void Desync_Offset_Ranges()
{
    static const float Intervals[] = { .002f, .005f, .0066f, .01f, .0125f, .015f, .0303f, .05f, .1f };
    for (float Interval : Intervals)
        for (int Index = -2; Index <= 25; ++Index)
            for (float Desync = -200.f; Desync <= 200.f; Desync += .5f)
            {
                const float Offset = Desync_Choked_Offset(Desync, Interval, Index);
                QA_CHECK(qa::Is_Finite(Offset), "Desync_Choked_Offset(%g, %g, %d) not finite", Desync, Interval, Index);
                if (Desync > 0.f) QA_CHECK(Offset >= 0.f, "sign: Desync %g -> %g", Desync, Offset);
                if (Desync < 0.f) QA_CHECK(Offset <= 0.f, "sign: Desync %g -> %g", Desync, Offset);
                QA_CHECK(std::fabs(Offset) <= 200.f + 1e-3f, "|Offset| %g beyond 200 (Desync %g, interval %g, index %d)", Offset, Desync, Interval, Index);
                // Symmetric in the sign of the request
                QA_CHECK(Desync_Choked_Offset(-Desync, Interval, Index) == -Offset || Desync == 0.f, "asymmetric offset for +/-%g", Desync);
                // Never smaller than the wanted desync once Amount+Step is the formula (at least the request, clamped to 90)
                if (Index >= 3 && std::fabs(Desync) >= 45.f)
                    QA_CHECK(std::fabs(Offset) >= (std::min)(std::fabs(Desync), 90.f) - 1e-3f, "offset %g below the wanted %g (index %d, interval %g)", Offset, Desync, Index, Interval);
            }
    // Zero desync stays zero for the small-angle formula
    for (float Interval : Intervals)
        QA_CHECK(std::fabs(Desync_Choked_Offset(0.f, Interval, 5)) < 1e-3f || Interval >= .0625f, "zero desync gives offset %g at interval %g", Desync_Choked_Offset(0.f, Interval, 5), Interval);

    // Hostile requests: infinities clamp; a NaN request is reported (never crash, never UB)
    int Count = 0;
    const float* Nasty = qa::Nasty_Floats(Count);
    int Non_Finite = 0;
    for (int i = 0; i < Count; ++i)
        for (int Index = 0; Index < 5; ++Index)
        {
            const float Offset = Desync_Choked_Offset(Nasty[i], .01f, Index);
            if (!qa::Is_Finite(Offset)) ++Non_Finite;
            if (std::isinf(Nasty[i])) QA_CHECK(qa::Is_Finite(Offset) && std::fabs(Offset) <= 200.f, "infinite request gave %g", Offset);
        }
    std::printf("  Desync_Choked_Offset: %d of %d hostile requests came back non-finite (NaN request only)\n", Non_Finite, Count * 5);
}

static void Desync_Convergence()
{
    static const float Intervals[] = { .005f, .0066f, .01f, .0125f, .015f };

    // 1. +/-90 and the Classic_Choked_Desync_Mag set {84, 88, 90}: from every starting feet yaw, 3+ choked commands land
    //    on the wanted side; the sent command snaps the feet to the 90-degree cap.
    float Worst_Side = 0.f;
    for (float Interval : Intervals)
        for (float Magnitude : { 84.f, 88.f, 90.f })
            for (float Sign : { 1.f, -1.f })
                for (int Start = -180; Start < 180; ++Start)
                    for (int Choked = 3; Choked <= 21; ++Choked)
                    {
                        float Feet = static_cast<float>(Start);
                        const float Result = Run_Group(Feet, 37.f, Sign * Magnitude, Choked, Interval, 0.f);
                        QA_CHECK(Result * Sign > 0.f, "wrong side: wanted %+.0f got %.2f (interval %g, start %d, choked %d)", Sign * Magnitude, Result, Interval, Start, Choked);
                        // The offsets promise "at least the request, on the wanted side": the feet may sit further out (the cap
                        // snaps them to 90), never short of it; above 90 - Step the maximum-angle offsets land exactly on 90
                        const float Landed = Result * Sign;
                        const float Floor = Magnitude;
                        const bool Max_Angle = Magnitude > 90.f - 720.f * Interval;
                        const float Shortfall = Floor - Landed;
                        Worst_Side = (std::max)(Worst_Side, Shortfall);
                        QA_CHECK(Shortfall < .6f && Landed < 90.6f, "request %.0f landed %.2f (interval %g, start %d, choked %d)", Sign * Magnitude, Result, Interval, Start, Choked);
                        if (Max_Angle) QA_CHECK(std::fabs(Landed - 90.f) < .6f, "max-angle request %.0f landed %.2f, expected 90 (interval %g, start %d, choked %d)", Sign * Magnitude, Result, Interval, Start, Choked);
                    }
    std::printf("  desync convergence: worst shortfall below the request over +/-84/88/90, all starts, 3..21 choked: %.3f\n", Worst_Side);

    // 2. Random groups: carried feet, random sides each group, 3-9 choked, drifting and jumping eyes. 100,000 groups
    //    per interval; every one must land on the right side at 80+ (the claim of Desync_Choked_Offset's comment).
    for (float Interval : Intervals)
    {
        qa::Rng R(0xde5c + static_cast<unsigned>(Interval * 100000.f));
        float Feet = 0.f, Eye = 0.f, Worst = 0.f;
        int Misses = 0;
        const int Groups = 100000;
        for (int Group = 0; Group < Groups; ++Group)
        {
            const float Desync = (R.Coin() ? 1.f : -1.f) * ((R.Int(0, 2) == 0) ? 84.f : (R.Int(0, 1) ? 88.f : 90.f));
            const int Choked = R.Int(3, 9);
            const float Drift = R.Range(-1.f, 1.f);
            if (R.Coin(.05f)) Eye += R.Coin() ? 90.f : 180.f;
            const float Result = Run_Group(Feet, Eye, Desync, Choked, Interval, Drift);
            Eye += Drift * (Choked + 1);
            const float Landed = Result * (Desync < 0.f ? -1.f : 1.f);
            const float Error = (std::max)(std::fabs(Desync) - Landed, Landed - 90.f);
            Worst = (std::max)(Worst, Error);
            if (Error > 1.f) ++Misses;
        }
        std::printf("  interval %.4f: 100000 random groups, worst shortfall %.3f, misses >1 deg: %d\n", Interval, Worst, Misses);
        // 150/200 tick are not CS:S rates (66/100): printed above, not asserted (shortfall comes from the eye turning up to 100 deg/s)
        if (Interval >= .01f) QA_CHECK(Misses == 0, "interval %g: %d of %d groups missed the wanted desync by more than 1 degree (worst %.2f)", Interval, Misses, Groups, Worst);
    }

    // 3. Fewer than 3 choked commands (the BOOST floor is 4, the classic Minimum can be 0-2): record what lands.
    //    2 choked: right side with at least 52 (documented); 1 choked from the wanted side keeps 80.
    {
        float Worst_Two = 0.f;
        for (int Start = -180; Start < 180; ++Start)
            for (float Desync : { 90.f, -90.f })
            {
                float Feet = static_cast<float>(Start);
                const float Result = Run_Group(Feet, 0.f, Desync, 2, .01f, 0.f);
                Worst_Two = (std::max)(Worst_Two, std::fabs(Result - Desync));
                QA_CHECK(Result * Desync > 0.f && std::fabs(Result) >= 50.f, "2 choked from %d: wanted %+.0f landed %.2f", Start, Desync, Result);
            }
        std::printf("  2 choked commands: worst error %.2f\n", Worst_Two);
        float Feet = 90.f;
        QA_CHECK(Run_Group(Feet, 0.f, 90.f, 1, .01f, 0.f) > 80.f, "1 choked, already on side +90");
    }

    // 4. Smaller requested desync (the pattern layer asks for 65..90, other callers for less): how close the real
    //    offsets land after 3-9 choked commands from the feet where the previous group left them. Signed error is
    //    landed |desync| - requested |desync| (positive: overshoot, the feet sit further from the eyes than asked).
    {
        qa::Rng R(0x5a11);
        float Under[5] = {}, Over[5] = {};
        int Hit[5] = {}, Groups[5] = {};
        float Feet = 0.f;
        for (int Group = 0; Group < 400000; ++Group)
        {
            const float Amount = R.Range(0.f, 90.f);
            const float Desync = (R.Coin() ? 1.f : -1.f) * Amount;
            const int Choked = R.Int(3, 9);
            const float Result = Run_Group(Feet, 0.f, Desync, Choked, .01f, 0.f);
            const int Band = Amount < 15.f ? 0 : Amount < 45.f ? 1 : Amount < 65.f ? 2 : Amount < 82.8f ? 3 : 4;
            const float Landed = Result * (Desync < 0.f ? -1.f : 1.f);
            const float Error = Landed - Amount;
            Under[Band] = (std::min)(Under[Band], Error);
            Over[Band] = (std::max)(Over[Band], Error);
            Hit[Band] += std::fabs(Error) < 3.f;
            ++Groups[Band];
            QA_CHECK(std::fabs(Result) <= 90.01f, "landed desync %.2f beyond the 90 cap", Result);
            if (Amount >= 45.f) QA_CHECK(Landed > 0.f, "desync %.1f landed on the wrong side (%.2f, choked %d)", Desync, Result, Choked);
            // Above 90 - Step the offsets are the maximum-angle ones: the landing must be exactly 90
            if (Amount > 82.8f + .05f) QA_CHECK(std::fabs(Landed - 90.f) < .6f, "amount %.1f above 82.8 landed %.2f", Amount, Landed);
        }
        static const char* Names[5] = { "0-15", "15-45", "45-65", "65-82.8", "82.8-90" };
        for (int Band = 0; Band < 5; ++Band)
            std::printf("  partial desync %-8s: %6d groups, within 3 deg of the request %5.1f%%, undershoot %6.1f, overshoot %+6.1f\n",
                Names[Band], Groups[Band], 100.f * Hit[Band] / (std::max)(Groups[Band], 1), Under[Band], Over[Band]);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Anti_Bruteforce state history ring (64 entries) against a reference model

struct Ref_Entry { float Time; int State; };

static void State_History()
{
    qa::Rng R(0x7a7e);
    Interface_Structure Angles_Setting{};
    char Text[] = "90,-90,45,-45,30,-30";
    Angles_Setting.String = Text;
    Interface_Fake_Pitch.Integer = 1;
    Anti_Bruteforce_Set_Angles(&Angles_Setting);
    QA_CHECK(Anti_Bruteforce_Angles_Count == 6 && Anti_Aim_States() == 12, "angle parse: %d angles, %d states", Anti_Bruteforce_Angles_Count, Anti_Aim_States());

    for (int Scenario = 0; Scenario < 6; ++Scenario)
    {
        // Scenario 5 starts the counter just under the point where the ring index wraps a multiple of 64 many times
        Anti_Aim_State_History_Number = Scenario == 5 ? 64 * 1000000 - 3 : 0;
        std::memset(Anti_Aim_State_History, 0, sizeof(Anti_Aim_State_History));
        std::vector<Ref_Entry> Ref;
        const int Base = Anti_Aim_State_History_Number;
        float Time = 500.f;
        const int Changes = Scenario == 0 ? 10 : Scenario == 1 ? 63 : Scenario == 2 ? 64 : Scenario == 3 ? 65 : 700;
        for (int i = 0; i < Changes; ++i)
        {
            Time += R.Range(.3f, 1.2f);
            Globals->Real_Time = Time;
            Anti_Bruteforce_Index = R.Int(0, 5);
            Anti_Bruteforce_Pitch_Up = static_cast<__int8>(R.Int(0, 1));
            const int State = Anti_Aim_Current_State();
            QA_CHECK(State >= 0 && State < Anti_Aim_States(), "current state %d outside 0..%d", State, Anti_Aim_States() - 1);
            Anti_Aim_Note_State();
            if (Ref.empty() || Ref.back().State != State) Ref.push_back({ Time, State });
            QA_CHECK(Anti_Aim_State_History_Number - Base == static_cast<int>(Ref.size()), "history count %d != reference %zu", Anti_Aim_State_History_Number - Base, Ref.size());
        }
        const int Count = (std::min)(static_cast<int>(Ref.size()), 64);
        // Window of the newest 64 entries
        std::vector<Ref_Entry> Window(Ref.end() - Count, Ref.end());
        for (int i = 0; i < Count; ++i)
        {
            const auto& Entry = Anti_Aim_State_History[(Anti_Aim_State_History_Number - Count + i) % 64];
            QA_CHECK(Entry.Time == Window[i].Time && Entry.State == Window[i].State, "ring entry %d wrong after wrap (scenario %d)", i, Scenario);
        }
        // State_At
        for (int Probe = 0; Probe < 3000; ++Probe)
        {
            const float T = Probe % 7 == 0 ? Window.front().Time - R.Range(0.f, 5.f) : (Probe % 7 == 1 ? Window.back().Time + R.Range(0.f, 5.f) : R.Range(Window.front().Time, Window.back().Time));
            int Expected = Window.front().State;
            for (const auto& Entry : Window) if (Entry.Time <= T) Expected = Entry.State;
            QA_CHECK(Anti_Aim_State_At(T) == Expected, "State_At(%g) = %d, expected %d (scenario %d, %d entries)", T, Anti_Aim_State_At(T), Expected, Scenario, Count);
        }
        // Weights
        for (int Probe = 0; Probe < 3000; ++Probe)
        {
            const float Start = Probe % 5 == 0 ? Window.front().Time - R.Range(0.f, 3.f) : R.Range(Window.front().Time, Window.back().Time + 1.f);
            const float End = Start + R.Range(.01f, 1.5f);
            float Weights[Anti_Aim_Maximum_States];
            Anti_Aim_State_Weights(Start, End, Weights);
            float Reference[Anti_Aim_Maximum_States] = {};
            float Total = 0.f;
            for (int i = 0; i < Count; ++i)
            {
                const float Entry_Start = i == 0 ? -1e30f : Window[i].Time;
                const float Entry_End = i == Count - 1 ? 1e30f : Window[i + 1].Time;
                const float Overlap = (std::min)(End, Entry_End) - (std::max)(Start, Entry_Start);
                if (Overlap > 0.f) { Reference[Window[i].State] += Overlap; Total += Overlap; }
            }
            if (Total > 0.f) for (float& V : Reference) V /= Total;
            else Reference[Anti_Aim_State_At(Start)] = 1.f;
            float Sum = 0.f;
            for (int State = 0; State < Anti_Aim_Maximum_States; ++State)
            {
                Sum += Weights[State];
                QA_CHECK(Weights[State] >= 0.f && std::fabs(Weights[State] - Reference[State]) < 1e-3f, "weight[%d] %g vs reference %g (window %g..%g, scenario %d)", State, Weights[State], Reference[State], Start, End, Scenario);
            }
            QA_CHECK(std::fabs(Sum - 1.f) < 1e-3f, "weights sum to %g", Sum);
        }
    }

    // Learner books: weights, per-enemy and pool halving, odd enemy numbers, NaN times
    Anti_Aim_Forget_States();
    Anti_Aim_State_History_Number = 0;
    {
        float Time = 800.f;
        for (int i = 0; i < 40; ++i)
        {
            Time += .6f;
            Globals->Real_Time = Time;
            Anti_Bruteforce_Index = i % 6;
            Anti_Bruteforce_Pitch_Up = (i / 6) & 1;
            Anti_Aim_Note_State();
        }
        const int States = Anti_Aim_States();
        for (int Step = 0; Step < 60000; ++Step)
        {
            static const int Enemies[] = { 0, 1, 7, 64, 65, -1, INT_MIN, INT_MAX, 33 };
            const int Enemy = R.Coin(.3f) ? Enemies[R.Int(0, 8)] : R.Int(1, 64);
            const float When = R.Coin(.02f) ? qa::Quiet_Nan() : R.Range(790.f, 830.f);
            const float Head = R.Coin(.2f) ? 1.f : 0.f;
            Anti_Aim_Learn(Enemy, When, 1.f, Head);
            if (Step % 997 == 0)
                for (int Number = 0; Number < 65; ++Number)
                {
                    float Shots = 0.f;
                    for (int State = 0; State < Anti_Aim_Maximum_States; ++State)
                    {
                        QA_CHECK(Anti_Aim_State_Shots[Number][State] >= 0.f && Anti_Aim_State_Heads[Number][State] >= 0.f && qa::Is_Finite(Anti_Aim_State_Shots[Number][State]), "negative / non-finite book [%d][%d]", Number, State);
                        QA_CHECK(Anti_Aim_State_Heads[Number][State] <= Anti_Aim_State_Shots[Number][State] + 1e-2f, "heads %g above shots %g [%d][%d]", Anti_Aim_State_Heads[Number][State], Anti_Aim_State_Shots[Number][State], Number, State);
                        if (State >= States) QA_CHECK(Anti_Aim_State_Shots[Number][State] == 0.f || Number == 0 && Anti_Aim_Maximum_States > 0, "booked on state %d beyond the %d in use", State, States);
                        Shots += Anti_Aim_State_Shots[Number][State];
                    }
                    QA_CHECK(Shots <= (Number == 0 ? 301.f : 61.f), "book %d holds %g shots, above its halving threshold", Number, Shots);
                }
        }
        // States 0..States-1 only are ever booked
        for (int State = States; State < Anti_Aim_Maximum_States; ++State) QA_CHECK(Anti_Aim_State_Shots[5][State] == 0.f, "state %d beyond the in-use range was booked", State);
    }

    // Pick_State is always inside [0, States)
    for (int Learn : { 0, 1 })
    {
        Interface_Anti_Aim_Learn.Integer = Learn;
        for (int States : { 2, 3, 4, 12, 63, 64 })
            for (int Primary : { 0, 1, 64, 65, -1, INT_MIN })
            {
                Anti_Aim_Primary = Primary;
                for (int Draw = 0; Draw < 400; ++Draw)
                {
                    const int Pick = Anti_Aim_Pick_State(States);
                    QA_CHECK(Pick >= 0 && Pick < States, "Pick_State(%d) = %d (learn %d primary %d)", States, Pick, Learn, Primary);
                }
            }
    }
    Anti_Aim_Primary = 0;

    // Randomize / Switch keep index and pitch in range
    for (int Count : { 1, 2, 5, 32 })
    {
        char Many[256] = "";
        for (int i = 0; i < Count; ++i) std::snprintf(Many + std::strlen(Many), sizeof(Many) - std::strlen(Many), "%s%d", i ? "," : "", 10 + i * 5);
        Interface_Structure Setting{};
        Setting.String = Many;
        for (int Pitch : { 0, 1 })
        {
            Interface_Fake_Pitch.Integer = Pitch;
            Anti_Bruteforce_Set_Angles(&Setting);
            for (int i = 0; i < 300; ++i)
            {
                Anti_Bruteforce_Randomize();
                QA_CHECK(Anti_Bruteforce_Index >= 0 && Anti_Bruteforce_Index < Anti_Bruteforce_Angles_Count, "index %d outside %d angles", Anti_Bruteforce_Index, Anti_Bruteforce_Angles_Count);
                QA_CHECK(Anti_Aim_Current_State() >= 0 && Anti_Aim_Current_State() < Anti_Aim_States(), "current state outside range (angles %d, pitch %d)", Count, Pitch);
            }
        }
    }
    // Excess angles are cut at 32
    {
        char Long[512] = "1";
        for (int i = 2; i <= 50; ++i) std::snprintf(Long + std::strlen(Long), sizeof(Long) - std::strlen(Long), ",%d", i);
        Interface_Structure Setting{}; Setting.String = Long;
        Interface_Fake_Pitch.Integer = 1;
        Anti_Bruteforce_Set_Angles(&Setting);
        QA_CHECK(Anti_Bruteforce_Angles_Count == 32 && Anti_Aim_States() == 64, "50 angles: %d kept, %d states", Anti_Bruteforce_Angles_Count, Anti_Aim_States());
    }
    Interface_Fake_Pitch.Integer = 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Classic_Group_Begin: what a packet group latches

static void Group_Begin_Fuzz()
{
    qa::Rng R(0x6b09);
    Interface_Structure Angles{}; char Text[] = "90,-90"; Angles.String = Text;
    Interface_Fake_Pitch.Integer = 0;
    Anti_Bruteforce_Set_Angles(&Angles);
    static const int Targets[] = { 0, 1, 2, 63, 64, 65, -1, INT_MIN, INT_MAX };
    for (int Iter = 0; Iter < 60000; ++Iter)
    {
        Interface_Anti_Aim_Classic_Flip.Integer = R.Int(0, 2);
        Interface_Classic_Fake_Up.Integer = R.Int(0, 2);
        Interface_Classic_Pitch_Learner.Integer = R.Int(0, 1);
        Interface_Classic_Pitch_Mix.Integer = R.Int(0, 1);
        Interface_Classic_Adaptive_Yaw.Integer = R.Int(0, 1);
        Interface_Classic_Ground_Jitter.Integer = R.Int(0, 1);
        Interface_Angle_Y.Floating_Point = R.Coin(.8f) ? -135.f : R.Range(-180.f, 180.f);
        const int Target = R.Coin(.4f) ? Targets[R.Int(0, 8)] : R.Int(0, 64);
        const float Speed = R.Coin(.2f) ? 0.f : R.Range(0.f, 1400.f);
        const float Interval = R.Coin(.8f) ? .01f : (R.Coin(.5f) ? 0.f : R.Range(.0066f, .2f));
        const int Max_Choke = R.Int(-3, 40);
        const int Movement = R.Int(-1, 4);
        const int Cover = R.Int(-1, 1);
        if (R.Coin(.3f)) Anti_Aim_Classic_Pitches.Observe(Target, R.Coin(), R.Coin(.3f), R.Coin());
        if (R.Coin(.3f)) Anti_Aim_Classic_Sides.Observe(Target, R.Coin() ? 1.f : -1.f, R.Coin(.3f));
        Classic_Group_Begin(Target, Speed, Interval, Max_Choke, true, Movement, Cover);
        QA_CHECK(Classic_Group_Side == 1.f || Classic_Group_Side == -1.f, "group side %g", Classic_Group_Side);
        QA_CHECK(Classic_Choked_Desync_Side == 1.f || Classic_Choked_Desync_Side == -1.f, "choked desync side %g", Classic_Choked_Desync_Side);
        QA_CHECK(Classic_Choked_Desync_Mag == 84.f || Classic_Choked_Desync_Mag == 88.f || Classic_Choked_Desync_Mag == 90.f, "desync magnitude %g", Classic_Choked_Desync_Mag);
        QA_CHECK(std::fabs(Classic_Group_Sent_Offset) <= 180.f && qa::Is_Finite(Classic_Group_Sent_Offset), "sent offset %g", Classic_Group_Sent_Offset);
        QA_CHECK(std::fabs(Classic_Group_Yaw_Jitter) <= 22.001f, "yaw jitter %g", Classic_Group_Yaw_Jitter);
        QA_CHECK(Classic_Group_Pitch_Value == 179.9945f || Classic_Group_Pitch_Value == -180.0055f, "pitch value %g", Classic_Group_Pitch_Value);
        QA_CHECK(Classic_Group_Pitch_Value == (Classic_Group_Pitch_Down ? 179.9945f : -180.0055f), "pitch value disagrees with the pitch flag");
        if (Cover != 0) QA_CHECK(Classic_Choked_Desync_Side == (Cover > 0 ? 1.f : -1.f), "cover side not honoured");
        if (Interface_Anti_Aim_Classic_Flip.Integer == 0 && Cover == 0 && !Classic_Group_Pitch_Defended) QA_CHECK(Classic_Group_Side == 1.f, "Flip 0 must keep side +1");
        const float Side_For = Anti_Aim_Classic_Side_For(Target);
        QA_CHECK(Side_For == 1.f || Side_For == -1.f, "Side_For(%d) = %g", Target, Side_For);
        const bool Intact = Classic_Group_Intact;
        QA_CHECK(Intact == (Interval <= 0.f || Interval > .1f || Speed * Interval * static_cast<float>(std::clamp(Max_Choke, 0, 21) + 1) <= 64.f), "intact flag disagrees with the definition");
    }
    Interface_Anti_Aim_Classic_Flip.Integer = 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Fakelag_Decide

static void Fakelag_Classic_Grid()
{
    qa::Rng R(0xfa11);
    int Configs = 0;
    for (int Maximum : { 0, 1, 2, 3, 4, 5, 7, 8, 14, 20, 21, 25, -4 })
        for (int Minimum : { 0, 1, 2, 3, 6, 14, 21, 30, -2 })
            for (int Mid : { 0, 1 })
                for (int Hide : { 0, 1 })
                    for (int Jitter : { 0, 3 })
                    {
                        Fakelag_Config C;
                        C.Classic = 1; C.Minimum = Minimum; C.Maximum = Maximum; C.Mid_Choke = Mid; C.Hide_Shot = Hide; C.Jitter = Jitter;
                        C.Peek = Configs % 3 == 0 ? 1 : 0;
                        C.Break_Max = Configs % 5 == 0 ? 7 : (Configs % 11 == 0 ? 40 : 0);
                        ++Configs;
                        char Tag[96]; std::snprintf(Tag, sizeof(Tag), "classic min %d max %d mid %d hide %d jit %d", Minimum, Maximum, Mid, Hide, Jitter);
                        const Fakelag_Run Run = Simulate(C, 0.f, 1500, R, true, Tag);
                        QA_CHECK(Run.Groups > 0, "[%s] never sent in 1500 commands", Tag);
                        // fixed speeds
                        for (float Speed : { 0.f, 200.f, 310.f, 500.f, 900.f, 1300.f })
                        {
                            const Fakelag_Run Fixed = Simulate(C, Speed, 400, R, false, Tag);
                            QA_CHECK(Fixed.Groups > 0, "[%s] speed %.0f: never sent", Tag, Speed);
                        }
                    }
    std::printf("  classic Fakelag_Decide: %d configurations simulated\n", Configs);

    // Settings changed live, between commands of one group: nothing may choke past 21 or stick
    {
        Fakelag_Config C;
        qa::Rng Live(0x11fe);
        float Origin[3] = { 0.f, 0.f, 0.f }, Previous[3] = { 0.f, 0.f, 0.f }, Velocity[3] = { 300.f, 0.f, 0.f };
        Local_Networked_Origin[0] = Local_Networked_Origin[1] = Local_Networked_Origin[2] = 0.f;
        int Choked = 0;
        float* Player_Velocity = reinterpret_cast<float*>(Local_Player_Memory + 224);
        Player_Velocity[0] = 300.f; Player_Velocity[1] = 0.f;
        for (int Command = 0; Command < 200000; ++Command)
        {
            if (Command % 3 == 0)
            {
                C.Minimum = Live.Int(0, 21); C.Maximum = Live.Int(0, 21); C.Mid_Choke = Live.Int(0, 1); C.Hide_Shot = Live.Int(0, 1);
                C.Jitter = Live.Int(0, 6); C.Break_Max = Live.Coin(.3f) ? Live.Int(-5, 40) : 0;
                Apply(C);
            }
            Previous[0] = Origin[0];
            Velocity[0] = Live.Coin(.1f) ? Live.Range(0.f, 1300.f) : Velocity[0];
            Player_Velocity[0] = Velocity[0];
            Origin[0] += Velocity[0] * .01f;
            Globals->Real_Time += .01f;
            __int8 Send = 0, Force = 0;
            Fakelag_Structure Fakelag{};
            Fakelag_Decide(Local_Player_Memory, Origin, Previous, Velocity, Choked, Send, Force, &Fakelag);
            if (Send == 0) { ++Choked; QA_CHECK(Choked <= 21, "live settings: %d choked", Choked); }
            else Choked = 0;
        }
    }
}

static void Fakelag_Boost_Grid()
{
    qa::Rng R(0xb005);
    int Configs = 0;
    for (int Maximum : { 1, 2, 3, 4, 5, 7, 14, 21 })
        for (int Minimum : { 0, 1, 2, 4, 7, 14, 21 })
            for (int Alternative : { 0, 1 })
                for (int Hide : { 0, 1 })
                    for (int Exploit : { 0, 1 })
                        for (int Controller : { 0, 1 })
                            for (int Valid : { 0, 1 })
                            {
                                Fakelag_Config C;
                                C.Classic = 0; C.Minimum = Minimum; C.Maximum = Maximum; C.Alternative = Alternative; C.Hide_Shot = Hide;
                                C.Lag_Exploit = Exploit; C.Lag_Exploit_Minimum = Configs % 4 == 0 ? 3 : 14; C.Break_Jitter = Configs % 7;
                                C.Controller = Controller; C.Reactive_Move_Type = Controller ? 2 : 0; C.Network_Valid = Valid != 0;
                                C.Break_Max = Configs % 3 == 0 ? 0 : 7;
                                V7_Network.Raw_Outgoing = .2f;
                                V7_Last_Incoming = Globals->Real_Time - .3f;
                                ++Configs;
                                char Tag[128]; std::snprintf(Tag, sizeof(Tag), "boost min %d max %d alt %d hide %d exploit %d ctrl %d valid %d", Minimum, Maximum, Alternative, Hide, Exploit, Controller, Valid);
                                const Fakelag_Run Run = Simulate(C, 0.f, 1200, R, true, Tag);
                                QA_CHECK(Run.Groups > 0, "[%s] never sent", Tag);
                                // Group length: never more than max(Minimum, Maximum) (the Minimum can only lengthen a group
                                // when it is above the Maximum), and never below Minimum
                                if (Exploit == 0 && Run.Groups > 0)
                                {
                                    QA_CHECK(Run.Max_Length <= (std::max)(Minimum, Maximum), "[%s] a group of %d choked exceeds max(min %d, max %d)", Tag, Run.Max_Length, Minimum, Maximum);
                                    QA_CHECK(Run.Min_Length >= Minimum || Controller != 0, "[%s] a group of %d choked is below Minimum %d", Tag, Run.Min_Length, Minimum);
                                }
                            }
    std::printf("  BOOST Fakelag_Decide: %d configurations simulated\n", Configs);
}

int main()
{
    qa::Guard_Self_Test();
    Map_Game_Memory();
    Desync_Offset_Ranges();
    Desync_Convergence();
    State_History();
    Group_Begin_Fuzz();
    Fakelag_Classic_Grid();
    Fakelag_Boost_Grid();
    QA_EXPECT_NO_CROSSED_CLAMPS();
    QA_FINISH("qa_aa_stack");
}
