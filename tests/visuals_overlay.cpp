#include "../src/render/Visuals_Overlay.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

static void Check(bool Ok, const char* Reason)
{
    if (!Ok)
    {
        std::printf("FAIL: %s\n", Reason);
        std::exit(1);
    }
}

// Built from bits at run time: the release flags (/fp:fast) let the compiler assume a constant NaN cannot exist.
static float From_Bits(unsigned Value)
{
    volatile unsigned Bits = Value;
    unsigned Copy = Bits;
    float Result;
    std::memcpy(&Result, &Copy, sizeof(Result));
    return Result;
}
static float Not_A_Number() { return From_Bits(0x7fc00000u); }
static float Infinity() { return From_Bits(0x7f800000u); }

static bool Contains(const wchar_t* Text, const wchar_t* Part)
{
    return std::wcsstr(Text, Part) != nullptr;
}

int main()
{
    // Console values outside the menu's range cannot pick a missing style
    Check(Visuals_Choice(-5, 2) == 0 && Visuals_Choice(7, 2) == 2 && Visuals_Choice(1, 2) == 1, "choice clamps to its range");

    // Health colour runs red -> amber -> green and never leaves the 0..255 range
    const Visuals_Rgb Dead = Visuals_Health_Color(0), Half = Visuals_Health_Color(50), Full = Visuals_Health_Color(100);
    Check(Dead.R == 255 && Dead.G < Half.G && Half.G < 220, "low health is red, half is amber");
    Check(Full.R < Half.R && Full.G > Half.G, "full health is greener than half");
    const Visuals_Rgb Over = Visuals_Health_Color(900), Under = Visuals_Health_Color(-30);
    Check(Over.R == Full.R && Over.G == Full.G && Under.R == Dead.R && Under.G == Dead.G, "health outside 0..100 clamps");
    for (int Health = 0; Health <= 100; ++Health)
    {
        const Visuals_Rgb C = Visuals_Health_Color(Health);
        Check(C.R >= 0 && C.R <= 255 && C.G >= 0 && C.G <= 255 && C.B >= 0 && C.B <= 255, "health colour channels stay in range");
    }
    // Continuity: neighbouring health values never jump by more than a few units per channel
    for (int Health = 0; Health < 100; ++Health)
    {
        const Visuals_Rgb A = Visuals_Health_Color(Health), B = Visuals_Health_Color(Health + 1);
        Check(std::abs(A.R - B.R) <= 4 && std::abs(A.G - B.G) <= 4 && std::abs(A.B - B.B) <= 4, "health colour is continuous");
    }

    Check(std::wcscmp(Visuals_Hitgroup_Name(1), L"head") == 0 && std::wcscmp(Visuals_Hitgroup_Name(7), L"right leg") == 0
        && std::wcscmp(Visuals_Hitgroup_Name(0), L"body") == 0 && std::wcscmp(Visuals_Hitgroup_Name(99), L"body") == 0, "hitgroup names");

    // Miss parsing: only a real "MISS (reason)" counts
    char Reason[32];
    Check(Visuals_Parse_Miss("MISS (prediction)", Reason) && std::strcmp(Reason, "prediction") == 0, "parses prediction miss");
    Check(Visuals_Parse_Miss("MISS (geometry/spread)", Reason) && std::strcmp(Reason, "geometry/spread") == 0, "parses spread miss");
    Check(!Visuals_Parse_Miss("HIT head, 109 dmg, KILL", Reason) && Reason[0] == 0, "a hit is not a miss");
    Check(!Visuals_Parse_Miss("UNKNOWN (I died before the server ran it; command serialized 1)", Reason), "unknown is not a miss");
    Check(!Visuals_Parse_Miss("MISS ()", Reason) && !Visuals_Parse_Miss("MISS (unterminated", Reason) && !Visuals_Parse_Miss(nullptr, Reason), "malformed miss text is rejected");
    Check(std::wcscmp(Visuals_Miss_Wording("prediction"), L"prediction error") == 0 && std::wcscmp(Visuals_Miss_Wording("resolver"), L"resolver") == 0
        && std::wcscmp(Visuals_Miss_Wording("anything else"), L"unknown") == 0 && std::wcscmp(Visuals_Miss_Wording(nullptr), L"unknown") == 0, "miss wording");

    // A miss line reads naturally
    Visuals_Event_Log Log;
    Log.Miss(2, L"lewai", "record timing", 10.f);
    Check(Contains(Log.Entries[0].Text, L"Missed lewai due to lag record timing"), "miss text");

    // A body hit and a head hit use different kinds so they can be coloured apart
    Log.Reset();
    Log.Hit(false, 2, L"lewai", 27, 2, 73, 20.f);
    Check(Log.Entries[0].Kind == Visuals_Log_Kind::Hit && Contains(Log.Entries[0].Text, L"Hit lewai in the chest for 27") && Contains(Log.Entries[0].Text, L"73 hp"), "chest hit text");
    Log.Hit(false, 2, L"lewai", 109, 1, 0, 21.f);
    Check(Log.Total == 2 && Log.Entries[1].Kind == Visuals_Log_Kind::Head, "head hit is its own kind");

    // Shotgun pellets inside 50 ms become one line with summed damage; a head pellet upgrades the line
    Log.Reset();
    Log.Hit(false, 3, L"x", 10, 2, 90, 30.f);
    Log.Hit(false, 3, L"x", 12, 1, 78, 30.02f);
    Log.Hit(false, 3, L"x", 8, 6, 70, 30.04f);
    Check(Log.Total == 1, "pellets merge into one entry");
    Check(Log.Entries[0].Damage == 30 && Log.Entries[0].Hitgroup == 1 && Log.Entries[0].Kind == Visuals_Log_Kind::Head && Log.Entries[0].Health == 70, "merged damage, head upgrade and latest health");
    Check(Contains(Log.Entries[0].Text, L"for 30"), "merged text is re-rendered");
    Log.Hit(false, 3, L"x", 5, 2, 65, 30.2f);
    Check(Log.Total == 2, "a hit after the merge window is a new line");
    Log.Hit(false, 4, L"y", 5, 2, 95, 30.21f);
    Check(Log.Total == 3, "a different player is a new line");
    Log.Hit(true, 4, L"y", 5, 2, 95, 30.22f);
    Check(Log.Total == 4, "damage taken never merges into damage dealt");
    Log.Hit(true, 4, L"y", 6, 2, 89, 30.24f);
    Check(Log.Total == 4 && Log.Entries[3].Damage == 11 && Log.Entries[3].Kind == Visuals_Log_Kind::Taken, "damage taken merges with damage taken");

    // The death event follows the hurt event: the hit becomes the kill, with no extra line
    Log.Reset();
    Log.Hit(false, 5, L"z", 109, 1, 0, 40.f);
    Log.Kill_By_Me(5, L"z", 40.01f);
    Check(Log.Total == 1 && Log.Entries[0].Kind == Visuals_Log_Kind::Kill && Log.Entries[0].Killed && Contains(Log.Entries[0].Text, L"Killed z  -  head, 109 dmg"), "hit turns into the kill");
    Log.Hit(false, 5, L"z", 20, 2, 80, 40.02f);
    Check(Log.Total == 2, "a hit after a kill is not merged into it");
    // A kill with no recent hit (grenade, a hit logged long ago) still gets a line
    Log.Kill_By_Me(9, L"w", 50.f);
    Check(Log.Total == 3 && Log.Entries[2].Kind == Visuals_Log_Kind::Kill && Contains(Log.Entries[2].Text, L"Killed w"), "kill without a hit still logs");
    // An old hit on the same player is not rewritten
    Log.Reset();
    Log.Hit(false, 6, L"v", 20, 2, 80, 60.f);
    Log.Kill_By_Me(6, L"v", 61.f);
    Check(Log.Total == 2 && Log.Entries[0].Kind == Visuals_Log_Kind::Hit && !Log.Entries[0].Killed, "stale hit is left alone");
    // Killing someone else must not consume another player's hit
    Log.Reset();
    Log.Hit(false, 7, L"a", 20, 2, 80, 70.f);
    Log.Kill_By_Me(8, L"b", 70.01f);
    Check(Log.Total == 2 && !Log.Entries[0].Killed, "kill of a different player keeps the other hit");

    // My death
    Log.Reset();
    Log.Death(2, L"lewai", true, 80.f);
    Check(Contains(Log.Entries[0].Text, L"Killed by lewai  -  headshot") && Log.Entries[0].Kind == Visuals_Log_Kind::Death, "death by headshot");
    Log.Death(2, L"lewai", false, 81.f);
    Check(std::wcscmp(Log.Entries[1].Text, L"Killed by lewai") == 0, "death without headshot");

    // Names that are missing or far too long cannot overflow or read garbage
    Log.Reset();
    Log.Hit(false, 1, nullptr, 5, 2, 50, 90.f);
    Check(Contains(Log.Entries[0].Text, L"Hit ? in the chest"), "missing name prints a placeholder");
    wchar_t Long_Name[200];
    for (int I = 0; I < 199; ++I) Long_Name[I] = L'A';
    Long_Name[199] = 0;
    Log.Hit(false, 1, Long_Name, 5, 2, 50, 91.f);
    Check(std::wcslen(Log.Entries[1].Name) == 39 && std::wcslen(Log.Entries[1].Text) < 112, "long name is truncated");

    // Nonfinite time or damage is ignored
    Log.Reset();
    Log.Hit(false, 1, L"n", 5, 2, 50, Not_A_Number());
    Log.Hit(false, 1, L"n", -5, 2, 50, 1.f);
    Log.Miss(1, L"n", "prediction", Infinity());
    Log.Death(1, L"n", false, Not_A_Number());
    Log.Kill_By_Me(1, L"n", Not_A_Number());
    Check(Log.Total == 0, "nonfinite time and negative damage add nothing");

    // Fade: solid, then fading, then gone; never negative; future entries are hidden
    Check(Visuals_Event_Log::Alpha(0.f, 6.f) == 255 && Visuals_Event_Log::Alpha(5.f, 6.f) == 255, "entry is solid for most of its life");
    Check(Visuals_Event_Log::Alpha(5.75f, 6.f) > 0 && Visuals_Event_Log::Alpha(5.75f, 6.f) < 255, "entry fades at the end");
    Check(Visuals_Event_Log::Alpha(6.f, 6.f) == 0 && Visuals_Event_Log::Alpha(7.f, 6.f) == 0, "expired entry is hidden");
    Check(Visuals_Event_Log::Alpha(-1.f, 6.f) == 0, "future entry is hidden");
    Check(Visuals_Event_Log::Alpha(1.f, 0.f) == 0 && Visuals_Event_Log::Alpha(1.f, Not_A_Number()) == 0
        && Visuals_Event_Log::Alpha(Infinity(), 6.f) == 0, "bad duration or age is hidden");
    float Previous = 256.f;
    for (float Age = 0.f; Age <= 6.f; Age += .01f)
    {
        const int Alpha = Visuals_Event_Log::Alpha(Age, 6.f);
        Check(Alpha >= 0 && Alpha <= 255 && Alpha <= Previous, "fade never rises and stays in range");
        Previous = static_cast<float>(Alpha);
    }

    // Collect returns oldest first, only live entries, newest kept when capped
    Log.Reset();
    for (int I = 0; I < 5; ++I) Log.Miss(1, L"p", "prediction", 100.f + I);
    const Visuals_Log_Entry* Shown[Visuals_Event_Log::Capacity];
    int Count = Log.Collect(104.5f, 6.f, 8, Shown);
    Check(Count == 5 && Shown[0]->Time == 100.f && Shown[4]->Time == 104.f, "collect is oldest first");
    Count = Log.Collect(104.5f, 6.f, 3, Shown);
    Check(Count == 3 && Shown[0]->Time == 102.f && Shown[2]->Time == 104.f, "collect keeps the newest when capped");
    // At 103.5 s with a 3 s lifetime: 100 s is 3.5 s old (expired), 101-103 are live, 104 s is still in the future
    Count = Log.Collect(103.5f, 3.f, 8, Shown);
    Check(Count == 3 && Shown[0]->Time == 101.f && Shown[2]->Time == 103.f, "expired and future entries are skipped");
    Check(Log.Collect(104.5f, 6.f, 0, Shown) == 0 && Log.Collect(104.5f, 6.f, 3, nullptr) == 0, "collect handles empty output");

    // The ring wraps: more than Capacity entries keeps the newest Capacity, in order, with no stale data
    Log.Reset();
    for (int I = 0; I < 40; ++I) Log.Miss(1, L"p", "resolver", 200.f + I * .1f);
    Count = Log.Collect(204.f, 100.f, 100, Shown);
    Check(Log.Total == 40 && Count == Visuals_Event_Log::Capacity, "ring keeps its capacity");
    for (int I = 1; I < Count; ++I) Check(Shown[I]->Time > Shown[I - 1]->Time, "wrapped ring stays ordered");
    Check(std::fabs(Shown[Count - 1]->Time - 203.9f) < .001f, "newest entry survives the wrap");

    // Kill conversion still finds the hit when the ring has wrapped
    Log.Reset();
    for (int I = 0; I < 30; ++I) Log.Miss(1, L"p", "resolver", 300.f + I * .001f);
    Log.Hit(false, 4, L"q", 50, 1, 50, 301.f);
    Log.Kill_By_Me(4, L"q", 301.02f);
    Check(Log.Newest()->Kind == Visuals_Log_Kind::Kill && Log.Newest()->Killed, "kill finds the newest hit after a wrap");

    // Indicators: nothing while dead
    Visuals_Indicator_Input In;
    Check(Visuals_Build_Indicators(In).Count == 0, "no indicators while dead");

    // LC reads BROKEN past 64 units and shows the distance otherwise
    In.Alive = true; In.Speed = 900.f; In.Send_Distance = 90.f; In.Choked = 12; In.Ping_Milliseconds = 188.f;
    Visuals_Indicator_List List = Visuals_Build_Indicators(In);
    Check(List.Count == 4 && std::wcscmp(List.Rows[0].Label, L"LC") == 0 && std::wcscmp(List.Rows[0].Value, L"BROKEN") == 0 && List.Rows[0].Tone == Visuals_Indicator_Tone::Good, "lag compensation broken is good");
    Check(std::wcscmp(List.Rows[1].Value, L"12 / 21") == 0 && std::fabs(List.Rows[1].Fraction - 12.f / 21.f) < 1e-5f, "choke row and bar");
    Check(List.Rows[2].Tone == Visuals_Indicator_Tone::Bad && Contains(List.Rows[2].Value, L"188"), "188 ms ping is flagged");
    In.Send_Distance = 40.f;
    List = Visuals_Build_Indicators(In);
    Check(List.Rows[0].Tone == Visuals_Indicator_Tone::Bad && Contains(List.Rows[0].Value, L"40u"), "fast with intact lag compensation is bad");
    In.Speed = 0.f;
    List = Visuals_Build_Indicators(In);
    Check(List.Rows[0].Tone == Visuals_Indicator_Tone::Warning, "standing with intact lag compensation is only a warning");
    Check(List.Rows[3].Fraction == 0.f && List.Rows[3].Tone == Visuals_Indicator_Tone::Neutral, "standing speed row is neutral and empty");
    In.Ping_Milliseconds = 30.f;
    Check(Visuals_Build_Indicators(In).Rows[2].Tone == Visuals_Indicator_Tone::Good, "low ping is good");
    In.Ping_Milliseconds = 120.f;
    Check(Visuals_Build_Indicators(In).Rows[2].Tone == Visuals_Indicator_Tone::Warning, "medium ping is a warning");

    // Optional rows appear in a fixed order after the base four
    In.Fake_Duck = true; In.Shift_Active = true; In.Shift_Charge = 14; In.Shift_Target = 14;
    List = Visuals_Build_Indicators(In);
    Check(List.Count == 6 && std::wcscmp(List.Rows[4].Label, L"FD") == 0 && std::wcscmp(List.Rows[5].Label, L"DT") == 0 && List.Rows[5].Tone == Visuals_Indicator_Tone::Good, "fake duck and double tap rows");
    In.Shift_Charge = 3;
    Check(Visuals_Build_Indicators(In).Rows[5].Tone == Visuals_Indicator_Tone::Warning, "partly charged shift is a warning");

    // Hostile inputs cannot divide by zero, overflow the bar or print NaN
    In = {};
    In.Alive = true; In.Speed = Not_A_Number(); In.Send_Distance = Infinity();
    In.Ping_Milliseconds = -4.f; In.Choked = 500; In.Maximum_Choke = 0;
    List = Visuals_Build_Indicators(In);
    Check(List.Count == 4 && List.Rows[0].Tone != Visuals_Indicator_Tone::Good, "nonfinite distance is not reported as a break");
    Check(List.Rows[1].Fraction >= 0.f && List.Rows[1].Fraction <= 1.f && std::wcscmp(List.Rows[1].Value, L"1 / 1") == 0, "choke clamps against a zero maximum");
    Check(std::wcscmp(List.Rows[3].Value, L"0") == 0 && List.Rows[3].Fraction == 0.f, "nonfinite speed reads as zero");
    for (int Row = 0; Row < List.Count; ++Row) Check(!Contains(List.Rows[Row].Value, L"nan") && !Contains(List.Rows[Row].Value, L"inf"), "no nan or inf text");

    // Row capacity is respected
    Visuals_Indicator_List Full_List;
    for (int I = 0; I < 20; ++I) Full_List.Push(L"A", L"B", Visuals_Indicator_Tone::Neutral);
    Check(Full_List.Count == Visuals_Indicator_List::Capacity, "indicator list is capped");

    const Visuals_Rgb Good = Visuals_Tone_Color(Visuals_Indicator_Tone::Good), Bad = Visuals_Tone_Color(Visuals_Indicator_Tone::Bad);
    Check(Good.G > Good.R && Bad.R > Bad.G, "good is green, bad is red");
    const Visuals_Rgb Head = Visuals_Log_Color(Visuals_Log_Kind::Head), Miss = Visuals_Log_Color(Visuals_Log_Kind::Miss);
    Check(Head.R > 200 && Head.G > 200 && Miss.R > Miss.G, "head is yellow, miss is red");

    std::puts("visuals_overlay: all checks passed");
    return 0;
}
