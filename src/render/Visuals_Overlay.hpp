#pragma once

// Engine-free logic behind the r12.8 visuals: the on-screen event log, the health colour, and the local indicator rows.
// Nothing here touches the game or the surface; Visuals.hpp draws what these produce, tests/visuals_overlay.cpp checks them.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>

struct Visuals_Rgb
{
	int R, G, B;
};

// std::isfinite is not reliable under the build's /fp:fast (the compiler may assume NaN and infinity never occur), so
// the exponent bits are read, as Prediction_Time_Finite does.
inline bool Visuals_Finite(float Value)
{
	std::uint32_t Bits;
	std::memcpy(&Bits, &Value, sizeof(Bits));
	volatile std::uint32_t Observed = Bits;
	return (Observed & 0x7f800000u) != 0x7f800000u;
}

// A console value can be anything; the menu clamps, a typed command does not.
inline int Visuals_Choice(int Value, int Maximum)
{
	return Value < 0 ? 0 : (Value > Maximum ? Maximum : Value);
}

inline int Visuals_Round(float Value)
{
	return static_cast<int>(Value + (Value >= 0.f ? .5f : -.5f));
}

inline Visuals_Rgb Visuals_Lerp_Color(Visuals_Rgb From, Visuals_Rgb To, float Fraction)
{
	const float T = std::clamp(Fraction, 0.f, 1.f);
	return { From.R + Visuals_Round((To.R - From.R) * T), From.G + Visuals_Round((To.G - From.G) * T), From.B + Visuals_Round((To.B - From.B) * T) };
}

// Red at 0 through amber at 50 to green at 100, continuous (the old bar had three steps).
inline Visuals_Rgb Visuals_Health_Color(int Health)
{
	const int Clamped = std::clamp(Health, 0, 100);
	constexpr Visuals_Rgb Low{255, 100, 110}, Middle{248, 204, 123}, High{119, 223, 171};
	return Clamped < 50 ? Visuals_Lerp_Color(Low, Middle, Clamped / 50.f) : Visuals_Lerp_Color(Middle, High, (Clamped - 50) / 50.f);
}

inline const wchar_t* Visuals_Hitgroup_Name(int Hitgroup)
{
	switch (Hitgroup)
	{
		case 1: return L"head";
		case 2: return L"chest";
		case 3: return L"stomach";
		case 4: return L"left arm";
		case 5: return L"right arm";
		case 6: return L"left leg";
		case 7: return L"right leg";
		default: return L"body";
	}
}

enum class Visuals_Log_Kind : unsigned char
{
	Hit, Head, Miss, Taken, Kill, Death
};

struct Visuals_Log_Entry
{
	float Time = 0.f;
	Visuals_Log_Kind Kind = Visuals_Log_Kind::Hit;
	int Player = 0;
	int Damage = 0;
	int Hitgroup = 0;
	int Health = 0;
	bool Killed = false;
	wchar_t Name[40]{};
	wchar_t Reason[24]{};
	wchar_t Text[112]{};

	void Format()
	{
		const wchar_t* Who = Name[0] ? Name : L"?";
		switch (Kind)
		{
			case Visuals_Log_Kind::Hit:
			case Visuals_Log_Kind::Head:
				if (Killed) swprintf(Text, _countof(Text), L"Killed %ls  -  %ls, %d dmg", Who, Visuals_Hitgroup_Name(Hitgroup), Damage);
				else swprintf(Text, _countof(Text), L"Hit %ls in the %ls for %d  (%d hp left)", Who, Visuals_Hitgroup_Name(Hitgroup), Damage, Health);
				break;
			case Visuals_Log_Kind::Miss:
				swprintf(Text, _countof(Text), L"Missed %ls due to %ls", Who, Reason[0] ? Reason : L"unknown");
				break;
			case Visuals_Log_Kind::Taken:
				swprintf(Text, _countof(Text), L"%ls hit you in the %ls for %d", Who, Visuals_Hitgroup_Name(Hitgroup), Damage);
				break;
			case Visuals_Log_Kind::Kill:
				// A hit that turned into the kill keeps what it hit; a kill with no hit before it (grenade) has nothing to add
				if (Damage > 0) swprintf(Text, _countof(Text), L"Killed %ls  -  %ls, %d dmg", Who, Visuals_Hitgroup_Name(Hitgroup), Damage);
				else swprintf(Text, _countof(Text), L"Killed %ls", Who);
				break;
			case Visuals_Log_Kind::Death:
				swprintf(Text, _countof(Text), Hitgroup == 1 ? L"Killed by %ls  -  headshot" : L"Killed by %ls", Who);
				break;
		}
		Text[_countof(Text) - 1] = 0;
	}
};

// The wording of a miss: Statistics words it for the log file; the screen gets the plainer version.
inline const wchar_t* Visuals_Miss_Wording(const char* Reason)
{
	if (!Reason) return L"unknown";
	if (!std::strcmp(Reason, "prediction")) return L"prediction error";
	if (!std::strcmp(Reason, "record timing")) return L"lag record timing";
	if (!std::strcmp(Reason, "penetration")) return L"wall penetration";
	if (!std::strcmp(Reason, "resolver")) return L"resolver";
	if (!std::strcmp(Reason, "geometry/spread")) return L"spread";
	return L"unknown";
}

// "MISS (record timing)" -> "record timing". Anything else (HIT, UNKNOWN) is not a miss and returns false.
inline bool Visuals_Parse_Miss(const char* Result, char (&Reason)[32])
{
	Reason[0] = 0;
	if (!Result || std::strncmp(Result, "MISS (", 6) != 0) return false;
	const char* Start = Result + 6;
	const char* End = std::strchr(Start, ')');
	if (!End || End == Start) return false;
	const size_t Length = (std::min<size_t>)(static_cast<size_t>(End - Start), sizeof(Reason) - 1);
	std::memcpy(Reason, Start, Length);
	Reason[Length] = 0;
	return true;
}

// A short, newest-last list of what just happened. Fixed storage, no allocation, safe to call from any event handler.
struct Visuals_Event_Log
{
	static constexpr int Capacity = 12;
	static constexpr float Merge_Window = .05f;
	static constexpr float Kill_Window = .15f;

	Visuals_Log_Entry Entries[Capacity]{};
	int Total = 0;

	void Reset()
	{
		*this = {};
	}

	Visuals_Log_Entry* Newest()
	{
		return Total ? &Entries[(Total - 1) % Capacity] : nullptr;
	}

	Visuals_Log_Entry& Add(Visuals_Log_Kind Kind, int Player, const wchar_t* Name, float Now)
	{
		Visuals_Log_Entry& Entry = Entries[Total % Capacity];
		++Total;
		Entry = {};
		Entry.Time = Now;
		Entry.Kind = Kind;
		Entry.Player = Player;
		if (Name) wcsncpy(Entry.Name, Name, _countof(Entry.Name) - 1);
		return Entry;
	}

	// Shotgun pellets and one bullet through several hitboxes arrive as several events: one line, summed damage.
	void Hit(bool Taken, int Player, const wchar_t* Name, int Damage, int Hitgroup, int Health, float Now)
	{
		if (!Visuals_Finite(Now) || Damage < 0) return;
		if (Visuals_Log_Entry* Last = Newest())
		{
			const bool Same_Kind = Taken ? Last->Kind == Visuals_Log_Kind::Taken
				: (Last->Kind == Visuals_Log_Kind::Hit || Last->Kind == Visuals_Log_Kind::Head);
			if (Same_Kind && Last->Player == Player && !Last->Killed && Now - Last->Time >= 0.f && Now - Last->Time < Merge_Window)
			{
				Last->Damage += Damage;
				Last->Health = Health;
				if (Hitgroup == 1)
				{
					Last->Hitgroup = 1;
					if (!Taken) Last->Kind = Visuals_Log_Kind::Head;
				}
				Last->Format();
				return;
			}
		}
		Visuals_Log_Entry& Entry = Add(Taken ? Visuals_Log_Kind::Taken : (Hitgroup == 1 ? Visuals_Log_Kind::Head : Visuals_Log_Kind::Hit), Player, Name, Now);
		Entry.Damage = Damage;
		Entry.Hitgroup = Hitgroup;
		Entry.Health = Health;
		Entry.Format();
	}

	// The hurt event arrives just before the death event: turn that hit into the kill instead of listing both.
	void Kill_By_Me(int Player, const wchar_t* Name, float Now)
	{
		if (!Visuals_Finite(Now)) return;
		for (int Back = 1; Back <= (std::min)(Total, Capacity); ++Back)
		{
			Visuals_Log_Entry& Candidate = Entries[(Total - Back) % Capacity];
			if (Now - Candidate.Time > Kill_Window) break;
			if ((Candidate.Kind == Visuals_Log_Kind::Hit || Candidate.Kind == Visuals_Log_Kind::Head)
				&& Candidate.Player == Player && !Candidate.Killed && Now - Candidate.Time >= 0.f)
			{
				Candidate.Killed = true;
				Candidate.Kind = Visuals_Log_Kind::Kill;
				Candidate.Format();
				return;
			}
		}
		Add(Visuals_Log_Kind::Kill, Player, Name, Now).Format();
	}

	void Death(int Player, const wchar_t* Name, bool Headshot, float Now)
	{
		if (!Visuals_Finite(Now)) return;
		Visuals_Log_Entry& Entry = Add(Visuals_Log_Kind::Death, Player, Name, Now);
		Entry.Hitgroup = Headshot ? 1 : 0;
		Entry.Format();
	}

	void Miss(int Player, const wchar_t* Name, const char* Reason, float Now)
	{
		if (!Visuals_Finite(Now)) return;
		Visuals_Log_Entry& Entry = Add(Visuals_Log_Kind::Miss, Player, Name, Now);
		wcsncpy(Entry.Reason, Visuals_Miss_Wording(Reason), _countof(Entry.Reason) - 1);
		Entry.Format();
	}

	// Opacity of an entry: solid for most of its life, then a short fade; zero once it has expired or lies in the future.
	static int Alpha(float Age, float Duration)
	{
		if (!Visuals_Finite(Age) || !Visuals_Finite(Duration) || Duration <= 0.f || Age < 0.f || Age >= Duration) return 0;
		const float Fade = (std::min)(.5f, Duration * .25f);
		const float Left = Duration - Age;
		return Left >= Fade ? 255 : static_cast<int>(255.f * Left / Fade);
	}

	// Visible entries, oldest first, at most Maximum of them (the newest are kept when there are more).
	int Collect(float Now, float Duration, int Maximum, const Visuals_Log_Entry** Out) const
	{
		if (!Out || Maximum <= 0) return 0;
		const Visuals_Log_Entry* Found[Capacity];
		int Count = 0;
		for (int Back = 1; Back <= (std::min)(Total, Capacity); ++Back)
		{
			const Visuals_Log_Entry& Candidate = Entries[(Total - Back) % Capacity];
			if (Alpha(Now - Candidate.Time, Duration) > 0) Found[Count++] = &Candidate;
		}
		const int Shown = (std::min)(Count, (std::min)(Maximum, Capacity));
		for (int I = 0; I < Shown; ++I) Out[I] = Found[Shown - 1 - I];
		return Shown;
	}
};

inline Visuals_Rgb Visuals_Log_Color(Visuals_Log_Kind Kind)
{
	switch (Kind)
	{
		case Visuals_Log_Kind::Head: return { 255, 224, 110 };
		case Visuals_Log_Kind::Hit: return { 152, 230, 190 };
		case Visuals_Log_Kind::Miss: return { 255, 130, 130 };
		case Visuals_Log_Kind::Taken: return { 255, 168, 120 };
		case Visuals_Log_Kind::Kill: return { 120, 235, 130 };
		default: return { 255, 95, 105 };
	}
}

// ---- Local indicators ---------------------------------------------------------------------------------------------

struct Visuals_Indicator_Input
{
	bool Alive = false;
	float Speed = 0.f;           // horizontal units per second
	int Choked = 0;              // commands choked before the last sent packet
	int Maximum_Choke = 21;
	float Send_Distance = 0.f;   // units moved by the last sent packet
	float Ping_Milliseconds = 0.f;
	bool Fake_Duck = false;
	bool Shift_Active = false;
	int Shift_Charge = 0;
	int Shift_Target = 0;
	bool Clone_Active = false;
	float Clone_Desync_Gap = 0.f;
	float Clone_Origin_Separation = 0.f;
	bool Clone_Pitch_Up = false;
};

enum class Visuals_Indicator_Tone : unsigned char
{
	Good, Warning, Bad, Neutral
};

struct Visuals_Indicator_Row
{
	wchar_t Label[16]{};
	wchar_t Value[24]{};
	Visuals_Indicator_Tone Tone = Visuals_Indicator_Tone::Neutral;
	float Fraction = -1.f;       // 0..1 draws a bar under the row, negative none
};

struct Visuals_Indicator_List
{
	static constexpr int Capacity = 8;
	Visuals_Indicator_Row Rows[Capacity]{};
	int Count = 0;

	void Push(const wchar_t* Label, const wchar_t* Value, Visuals_Indicator_Tone Tone, float Fraction = -1.f)
	{
		if (Count >= Capacity) return;
		Visuals_Indicator_Row& Row = Rows[Count++];
		Row = {};
		wcsncpy(Row.Label, Label, _countof(Row.Label) - 1);
		wcsncpy(Row.Value, Value, _countof(Row.Value) - 1);
		Row.Tone = Tone;
		Row.Fraction = Fraction;
	}
};

// Lag compensation is broken when the last sent packet moved more than 64 units from the one before it. Standing still
// never breaks it, which is shown as a warning rather than an error: it is the state the anti-aim has to live with.
inline Visuals_Indicator_List Visuals_Build_Indicators(const Visuals_Indicator_Input& In)
{
	Visuals_Indicator_List List;
	if (!In.Alive) return List;

	const bool Finite = Visuals_Finite(In.Speed) && Visuals_Finite(In.Send_Distance) && Visuals_Finite(In.Ping_Milliseconds);
	const float Speed = Finite ? (std::max)(In.Speed, 0.f) : 0.f;
	const float Distance = Finite ? (std::max)(In.Send_Distance, 0.f) : 0.f;
	const float Ping = Finite ? (std::max)(In.Ping_Milliseconds, 0.f) : 0.f;
	const int Maximum = std::clamp(In.Maximum_Choke, 1, 64);
	const int Choked = std::clamp(In.Choked, 0, Maximum);

	wchar_t Value[24];
	if (Distance > 64.f) List.Push(L"LC", L"BROKEN", Visuals_Indicator_Tone::Good);
	else
	{
		swprintf(Value, _countof(Value), L"%.0fu", Distance);
		List.Push(L"LC", Value, Speed > 250.f ? Visuals_Indicator_Tone::Bad : Visuals_Indicator_Tone::Warning);
	}

	swprintf(Value, _countof(Value), L"%d / %d", Choked, Maximum);
	List.Push(L"CHOKE", Value, Choked >= 2 ? Visuals_Indicator_Tone::Good : Visuals_Indicator_Tone::Neutral, static_cast<float>(Choked) / static_cast<float>(Maximum));

	swprintf(Value, _countof(Value), L"%.0f ms", Ping);
	List.Push(L"PING", Value, Ping < 80.f ? Visuals_Indicator_Tone::Good : (Ping < 160.f ? Visuals_Indicator_Tone::Warning : Visuals_Indicator_Tone::Bad));

	swprintf(Value, _countof(Value), L"%.0f", Speed);
	List.Push(L"SPEED", Value, Speed >= 260.f ? Visuals_Indicator_Tone::Good : Visuals_Indicator_Tone::Neutral, std::clamp(Speed / 1500.f, 0.f, 1.f));

	if (In.Fake_Duck) List.Push(L"FD", L"ON", Visuals_Indicator_Tone::Good);
	if (In.Shift_Active)
	{
		swprintf(Value, _countof(Value), L"%d / %d", (std::max)(In.Shift_Charge, 0), (std::max)(In.Shift_Target, 0));
		List.Push(L"DT", Value, In.Shift_Target > 0 && In.Shift_Charge >= In.Shift_Target ? Visuals_Indicator_Tone::Good : Visuals_Indicator_Tone::Warning);
	}
	if (In.Clone_Active && Visuals_Finite(In.Clone_Origin_Separation) && Visuals_Finite(In.Clone_Desync_Gap))
	{
		if (In.Clone_Origin_Separation > 64.f)
			swprintf(Value, _countof(Value), L"%ls %.0fu", In.Clone_Pitch_Up ? L"UP" : L"DN", In.Clone_Origin_Separation);
		else
			swprintf(Value, _countof(Value), L"%ls %.0f\u00B0", In.Clone_Pitch_Up ? L"UP" : L"DN", In.Clone_Desync_Gap);
		const Visuals_Indicator_Tone Tone = (In.Clone_Origin_Separation > 64.f || In.Clone_Desync_Gap >= 45.f)
			? Visuals_Indicator_Tone::Good : Visuals_Indicator_Tone::Warning;
		List.Push(L"CLONE", Value, Tone, std::clamp(In.Clone_Desync_Gap / 90.f, 0.f, 1.f));
	}
	return List;
}

inline Visuals_Rgb Visuals_Tone_Color(Visuals_Indicator_Tone Tone)
{
	switch (Tone)
	{
		case Visuals_Indicator_Tone::Good: return { 140, 232, 170 };
		case Visuals_Indicator_Tone::Warning: return { 248, 204, 123 };
		case Visuals_Indicator_Tone::Bad: return { 255, 120, 125 };
		default: return { 214, 224, 240 };
	}
}
