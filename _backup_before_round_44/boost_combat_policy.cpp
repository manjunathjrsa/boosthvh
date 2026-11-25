#include "../Boost_Combat_Policy.hpp"
#include <cstdio>

static int Checks;
static int Failures;

static void Check(bool Value, const char* Name)
{
	Checks += 1;
	if (!Value)
	{
		Failures += 1;
		std::printf("FAIL: %s\n", Name);
	}
}

int main()
{
	Check(Boost_Combat_Policy::Resolver_Context(0) == 0, "resolver no choke");
	Check(Boost_Combat_Policy::Resolver_Context(7) == 1, "resolver medium choke");
	Check(Boost_Combat_Policy::Resolver_Context(20) == 2, "resolver long choke");

	Check(Boost_Combat_Policy::Choke_Target(2.f, 0.01f, 21) == 4, "standing choke leaves room for the desync side change");
	Check(Boost_Combat_Policy::Choke_Target(2500.f, 0.01f, 21) == 4, "very fast choke keeps four commands");
	Check(Boost_Combat_Policy::Choke_Target(2.f, 0.01f, 2) == 2, "configured maximum still wins");
	Check(Boost_Combat_Policy::Choke_Target(1200.f, 0.01f, 21) == 6, "fast choke clears 64 units");
	Check(Boost_Combat_Policy::Choke_Target(600.f, 0.01f, 21) == 4, "a break that needs 11 commands is not tried");
	Check(Boost_Combat_Policy::Choke_Target(600.f, 0.01f, 21, 3) == 7, "no long break, longest jittered window");
	Check(Boost_Combat_Policy::Choke_Target(600.f, 0.01f, 21, 0, 21) == 11, "Break_Lag_Maximum 21: medium choke clears 64 units as before");
	Check(Boost_Combat_Policy::Choke_Target(1000.f, 0.01f, 21) == 7, "a 7 command break is still taken");
	Check(Boost_Combat_Policy::Choke_Target(900.f, 0.01f, 21) == 4, "an 8 command break is not");
	Check(Boost_Combat_Policy::Choke_Target(900.f, 0.01f, 21, 0, 8) == 8, "Break_Lag_Maximum 8 takes it");
	Check(Boost_Combat_Policy::Choke_Target(300.f, 0.01f, 21) == 4, "unreachable break avoids long choke");
	Check(Boost_Combat_Policy::Choke_Target(300.f, 0.01f, 21, 3) == 7, "unreachable break, longest jittered window");
	Check(Boost_Combat_Policy::Choke_Target(2.f, 0.01f, 21, 2) == 6, "standing jittered window");
	Check(Boost_Combat_Policy::Choke_Target(600.f, 0.01f, 21, 3, 21) == 14, "jitter leaves room past the break");
	Check(Boost_Combat_Policy::Choke_Target(600.f, 0.01f, 12, 3, 21) == 12, "jitter never passes the configured maximum");

	Check(Boost_Combat_Policy::Resolver_Context(0, 88.99f) == 0, "plain pitch keeps the choke context");
	Check(Boost_Combat_Policy::Resolver_Context(20, 0.7f) == 2, "flat pitch keeps the choke context");
	Check(Boost_Combat_Policy::Resolver_Context(0, 179.91f) == 3, "fake pitch has its own contexts");
	Check(Boost_Combat_Policy::Resolver_Context(20, 180.09f) == 5, "fake pitch, long choke");
	Check(Boost_Combat_Policy::Resolver_Context(20, 359.8f) == 2, "a pitch just under 360 is plain");
	Check(Boost_Combat_Policy::Resolver_Context(32, 180.f) < Boost_Combat_Policy::Resolver_Contexts, "contexts fit the tables");
	Check(Boost_Combat_Policy::Resolver_Context(0, 88.99f, 0) == 0, "standing context");
	Check(Boost_Combat_Policy::Resolver_Context(0, 88.99f, 1) == 6, "moving context");
	Check(Boost_Combat_Policy::Resolver_Context(20, 180.f, 2) == 17, "air fake-pitch long-choke context");

	float Stable_Scale = Boost_Combat_Policy::Adaptive_Point_Scale(0.8f, 2.f, 1, 0.98f, 0);
	float Uncertain_Scale = Boost_Combat_Policy::Adaptive_Point_Scale(0.8f, 60.f, 18, 0.2f, 2);
	Check(Stable_Scale > 0.75f, "stable record keeps outer multipoints");
	Check(Uncertain_Scale < Stable_Scale && Uncertain_Scale >= 0.35f, "uncertain record pulls multipoints inward");

	Check(Boost_Combat_Policy::Target_Value(4.f, 160.f, 4.f, 80.f, 30, 1000.f) >
		Boost_Combat_Policy::Target_Value(4.f, 40.f, 4.f, 20.f, 100, 500.f), "learned damage and lethal target beat distance");

	Check(Boost_Combat_Policy::Classify_Miss(1, 0, 0, 0, 0, 0, 0) == Boost_Combat_Policy::Miss_Prediction, "prediction miss classified");
	Check(Boost_Combat_Policy::Classify_Miss(0, 0, 0, 0, 1, 2, 5) == Boost_Combat_Policy::Miss_Resolver, "partial safe point miss classified resolver");
	Check(Boost_Combat_Policy::Classify_Miss(0, 0, 0, 1, 1, 5, 5) == Boost_Combat_Policy::Miss_Penetration, "wall miss classified penetration");

	// Shots in flight count as misses of their angle (Bruteforce_Next_Angle): a proven angle keeps a burst, an
	// unknown one gives way. The numbers are the 23:05 log's (fake pitch: 90 hit 16 of 31, 135 4 of 14).
	{
		auto Score = [](float Shots, float Hits, float Pending, float Total) -> float
		{
			return Boost_Combat_Policy::Resolver_Score(Shots + Pending, Hits, Shots + Pending, Hits, Total);
		};

		Check(Score(31.f, 16.f, 3.f, 66.f) > Score(14.f, 4.f, 0.f, 66.f), "proven angle keeps a burst of four");
		Check(Score(0.f, 0.f, 1.f, 1.f) < Score(0.f, 0.f, 0.f, 1.f), "unknown angle gives way after one shot");
		Check(Score(2.f, 1.f, 2.f, 6.f) < Score(0.f, 0.f, 0.f, 6.f), "one lucky hit does not hold a burst");
	}

	float Hold = Boost_Combat_Policy::Defense_Hold(0.20f, 0.01f, 6);
	Check(Hold >= 0.56f && Hold <= 0.58f, "hold spans feedback window");

	float Newest = Boost_Combat_Policy::Record_Score(2.f, 3, 5, 0, 0);
	float Older = Boost_Combat_Policy::Record_Score(3.f, 5, 5, 1, 1);
	Check(Newest > Older, "newest beats fully covered old record");

	float Previous[3] = { 1000.f, 0.f, 0.f };
	float Same[3] = { 900.f, 100.f, 0.f };
	float Turn[3] = { 0.f, 1000.f, 0.f };
	Check(Boost_Combat_Policy::Velocity_Similarity(Previous, Same) > 0.9f, "similar movement accepted");
	Check(Boost_Combat_Policy::Velocity_Similarity(Previous, Turn) < 0.1f, "hard turn detected");
	Check(Boost_Combat_Policy::Extrapolation_Reliable(0.8f, 2), "consistent extrapolation allowed");
	Check(!Boost_Combat_Policy::Extrapolation_Reliable(0.4f, 2), "turning extrapolation rejected");

	float Lead = Boost_Combat_Policy::Extrapolation_Lead(0.03f, 0.20f, 1.f, 0.01f);
	Check(Lead > 0.23f && Lead < 0.25f, "lead is continuous");
	Check(Boost_Combat_Policy::Extrapolation_Lead(0.3f, 0.2f, 1.f, 0.01f) == 0.35f, "lead is bounded");

	float Proven = Boost_Combat_Policy::Resolver_Score(8.f, 4.f, 4.f, 3.f, 12.f);
	float Losing = Boost_Combat_Policy::Resolver_Score(8.f, 0.f, 4.f, 0.f, 12.f);
	Check(Proven > Losing, "resolver favors contextual hits");

	std::printf("%d checks, %d failures\n", Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
