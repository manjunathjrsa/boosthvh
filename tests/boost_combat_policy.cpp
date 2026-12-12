#include "../src/aim/Boost_Combat_Policy.hpp"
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
	Check(!Boost_Combat_Policy::Pitch_Feedback_Relevant(true, false, 2), "extrapolated chest hit cannot switch pitch");
	Check(!Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 3), "penetrated stomach hit cannot switch pitch");
	Check(Boost_Combat_Policy::Pitch_Feedback_Relevant(true, true, 1), "confirmed head contact remains pitch evidence");
	Check(Boost_Combat_Policy::Pitch_Feedback_Relevant(false, false, 2), "direct chest contact remains pitch evidence");
	Check(!Boost_Combat_Policy::Pitch_Feedback_Relevant(false, false, 4), "limb contacts excluded from pitch evidence");
	Check(Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 2, true), "r10.3: chest through a wall on a record counts when enabled");
	Check(Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 3, true), "r10.3: stomach through a wall on a record counts when enabled");
	Check(!Boost_Combat_Policy::Pitch_Feedback_Relevant(true, true, 2, true), "r10.3: extrapolated wall hits still excluded");
	Check(!Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 4, true), "r10.3: arm through a wall still excluded");
	Check(!Boost_Combat_Policy::Pitch_Feedback_Relevant(false, true, 2, false), "r10.3: switched off is r10");
	Check(Boost_Combat_Policy::Record_Layout_Compatible(1, 1, 4, 5), "matching record layout accepts last candidate");
	Check(!Boost_Combat_Policy::Record_Layout_Compatible(1, 2, 0, 5), "changed angle list rejects old hitbox matrices");
	Check(!Boost_Combat_Policy::Record_Layout_Compatible(1, 1, 4, 1), "unavailable historical candidate rejected");
	Check(!Boost_Combat_Policy::Record_Layout_Compatible(1, 1, -1, 5), "negative historical candidate rejected");
	Check(!Boost_Combat_Policy::Record_Layout_Compatible(1, 1, 0, 0), "empty candidate list rejected");
	using namespace Boost_Combat_Policy;
    Check(Resolver_Context(14, 271.01f) != Resolver_Context(14, 88.99f), "pitch states learn independently");
    Check(Resolver_Context(14, -88.99f) == Resolver_Context(14, 271.01f), "pitch wrap preserves context");
	Check(!Resolver_Feedback_Relevant(false, false, Miss_Unknown, true, 5, 5), "full yaw coverage miss cannot penalize one angle");
	Check(Resolver_Feedback_Relevant(false, true, Miss_Unknown, true, 5, 5), "confirmed head hit remains evidence");
	Check(Resolver_Feedback_Relevant(false, false, Miss_Resolver, true, 2, 5), "partial yaw coverage retains resolver feedback");
	Check(!Resolver_Feedback_Relevant(false, false, Miss_Prediction, false, 0, 0), "prediction miss excluded from yaw learning");
	Check(!Resolver_Feedback_Relevant(false, false, Miss_Record_Timing, true, 2, 5), "timing miss excluded from yaw learning");
	Check(!Resolver_Feedback_Relevant(false, false, Miss_Penetration, true, 2, 5), "penetration miss excluded from yaw learning");
	Check(!Resolver_Feedback_Relevant(true, true, Miss_Unknown, false, 0, 0), "body aim excluded from yaw learning");
	Check(Resolver_Feedback_Relevant(false, false, Miss_Unknown, false, 0, 0), "legacy shots retain existing feedback");
	// An extrapolated head-aimed body contact cannot isolate yaw from prediction or pose errors.
	Check(!Resolver_Extrapolated_Relevant(false, true, false), "extrapolated body contact cannot penalize yaw");
	Check(Resolver_Extrapolated_Relevant(false, true, true), "extrapolated registered head remains positive yaw evidence");
	Check(!Resolver_Extrapolated_Relevant(false, false, false), "extrapolated plain miss stays out of yaw learning");
	Check(!Resolver_Extrapolated_Relevant(false, false, true), "unregistered head flag cannot train yaw");
	Check(!Resolver_Extrapolated_Relevant(true, true, true), "extrapolated body aim stays out of yaw learning");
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
	Check(Boost_Combat_Policy::Resolver_Context(0, 88.99f, 1) == 9, "moving context");
	Check(Boost_Combat_Policy::Resolver_Context(20, 180.f, 2) == 23, "air fake-pitch long-choke context");

	float Stable_Scale = Boost_Combat_Policy::Adaptive_Point_Scale(0.8f, 2.f, 1, 0.98f, 0);
	float Uncertain_Scale = Boost_Combat_Policy::Adaptive_Point_Scale(0.8f, 60.f, 18, 0.2f, 2);
	Check(Stable_Scale > 0.75f, "stable record keeps outer multipoints");
	Check(Uncertain_Scale < Stable_Scale && Uncertain_Scale >= 0.35f, "uncertain record pulls multipoints inward");

	Check(Boost_Combat_Policy::Target_Value(4.f, 160.f, 4.f, 80.f, 30, 1000.f) >
		Boost_Combat_Policy::Target_Value(4.f, 40.f, 4.f, 20.f, 100, 500.f), "learned damage and lethal target beat distance");
    Check(Boost_Combat_Policy::Target_Value(4.f,40.f,0.f,0.f,100,500.f,true)
        == Boost_Combat_Policy::Target_Value(4.f,40.f,1.f,10000.f,100,500.f,true),
        "body history cannot raise a head-only target's value");

	Check(Boost_Combat_Policy::Classify_Miss(1, 0, 0, 0, 0, 0, 0) == Boost_Combat_Policy::Miss_Prediction, "prediction miss classified");
	Check(Boost_Combat_Policy::Classify_Miss(0, 0, 0, 0, 1, 2, 5) == Boost_Combat_Policy::Miss_Resolver, "partial safe point miss classified resolver");
	Check(Boost_Combat_Policy::Classify_Miss(0, 0, 0, 1, 1, 5, 5) == Boost_Combat_Policy::Miss_Penetration, "wall miss classified penetration");
	Check(Boost_Combat_Policy::Classify_Miss(0, 1, 0, 0, 0, 0, 0) == Boost_Combat_Policy::Miss_Record_Timing, "stale record, movement unknown: timing");
	Check(Boost_Combat_Policy::Classify_Miss(0, 1, 0, 0, 0, 0, 0, 2.f) == Boost_Combat_Policy::Miss_Record_Timing, "stale record of a mover: timing");
	Check(Boost_Combat_Policy::Classify_Miss(0, 1, 0, 0, 0, 0, 0, 0.1f) == Boost_Combat_Policy::Miss_Unknown, "stale record of a standing target: resolver-relevant");
	Check(Boost_Combat_Policy::Classify_Miss(0, 1, 0, 0, 1, 2, 5, 0.f) == Boost_Combat_Policy::Miss_Resolver, "stale standing target with partial safe point: resolver");
	Check(Boost_Combat_Policy::Classify_Miss(0, 1, 2, 0, 1, 2, 5, 0.f) == Boost_Combat_Policy::Miss_Record_Timing, "older record stays timing");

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

	// Forty-fourth round: Extrapolate_Sync. His groups 22 ticks (noctorix) against my 19-tick round trip: a shot
	// fired at his next update finds him still there most of the time; 6-tick groups (ᴮ³™⁰): almost never.
	{
		unsigned __int8 Long_Groups[32];
		unsigned __int8 Short_Groups[32];
		for (int Index = 0; Index != 32; ++Index)
		{
			Long_Groups[Index] = 22;
			Short_Groups[Index] = 6;
		}
		float Long_C[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1];
		float Short_C[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1];
		Boost_Combat_Policy::Cycle_Distribution(Long_Groups, 32, Long_C);
		Boost_Combat_Policy::Cycle_Distribution(Short_Groups, 32, Short_C);

		// Recency: 24 old 22-tick groups followed by his 8 newest 6-tick groups (ring buffer wrapped, Count 40)
		// must already put most of the weight on 6, and flat-equal histories must stay normalised.
		{
			unsigned __int8 Ring[32];
			const int Count = 40;
			for (int Written = 0; Written != Count; ++Written)
				Ring[Written % 32] = Written >= Count - 8 ? 6 : 22;
			float Recent_C[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1];
			Boost_Combat_Policy::Cycle_Distribution(Ring, Count, Recent_C);
			float Near_Six = Recent_C[5] + Recent_C[6] + Recent_C[7];
			float Near_Long = Recent_C[21] + Recent_C[22] + Recent_C[23];
			Check(Near_Six > 0.7f && Near_Long < 0.25f, "recency: newest groups dominate the packet distribution");
			float Total = 0.f;
			for (int Length = 1; Length <= Boost_Combat_Policy::Arrival_Maximum_Cycle; ++Length) Total += Recent_C[Length];
			Check(Total > 0.999f && Total < 1.001f && Recent_C[0] == 0.f, "recency: distribution normalised");
			Check(Short_C[6] > 0.5f && Short_C[12] > 0.f, "recency: constant history keeps its peak and a floor");
		}

		float Long_Still = Boost_Combat_Policy::Group_Outlasts(Long_C, 19.f);
		float Short_Still = Boost_Combat_Policy::Group_Outlasts(Short_C, 19.f);
		Check(Long_Still > 0.8f, "sync: 22-tick groups outlast a 19-tick round trip");
		Check(Short_Still < 0.15f, "sync: 6-tick groups do not");
		Check(Boost_Combat_Policy::Group_Outlasts(Long_C, 0.f) > 0.99f, "sync: every group outlasts 0 ticks");
		Check(Boost_Combat_Policy::Group_Outlasts(Long_C, 30.f) == 0.f, "sync: none outlasts the 24-tick cap");
		float Previous = 2.f;
		bool Falling = true;
		for (float Ticks = 0.f; Ticks <= 25.f; Ticks += 0.25f)
		{
			float Value = Boost_Combat_Policy::Group_Outlasts(Long_C, Ticks);
			Falling = Falling && Value <= Previous + 1e-6f;
			Previous = Value;
		}
		Check(Falling, "sync: the chance only falls with a longer round trip");

		float Limit = Boost_Combat_Policy::Sync_Wait_Limit(22.f, 0.01f);
		Check(Limit > 0.26f && Limit < 0.28f, "sync: hold at most his group + 5 ticks");
		Check(Boost_Combat_Policy::Sync_Wait_Limit(60.f, 0.01f) == 0.35f, "sync: never over 0.35 s");
		Check(Boost_Combat_Policy::Sync_Hold(0.05f, Long_Still, 0.f, Limit), "sync: hold a guess for a likely still shot");
		Check(!Boost_Combat_Policy::Sync_Hold(Long_Still, Long_Still, 0.05f, Limit), "sync: the update came, fire");
		Check(!Boost_Combat_Policy::Sync_Hold(0.05f, Long_Still, Limit, Limit), "sync: the update is late, stop holding");
		Check(!Boost_Combat_Policy::Sync_Hold(0.0f, Short_Still, 0.f, Limit), "sync: short groups are never held");
	}

	// Forty-fourth round: safe-point coverage counts fully for a level head, not at all looking down
	Check(Boost_Combat_Policy::Coverage_Weight(0.f) == 1.f, "coverage: level head");
	Check(Boost_Combat_Policy::Coverage_Weight(-90.f) == 1.f, "coverage: looking up unchanged");
	Check(Boost_Combat_Policy::Coverage_Weight(89.f) == 0.f, "coverage: looking down");
	Check(Boost_Combat_Policy::Coverage_Weight(40.f) == 0.5f, "coverage: in between");

	// r10 Pitch_Close_Pass: wd40/Kaise close passes (bullet 2-8 units from the feet line, 0-8 over the aimed height)
	Check(Close_Pass_Pitch_Evidence(5.f, 57.f, 55.f, false, 2), "close chest pass at the aimed height is pitch evidence");
	Check(Close_Pass_Pitch_Evidence(8.f, 58.f, 58.f, false, 3), "stomach at exactly 8 units counts");
	Check(!Close_Pass_Pitch_Evidence(8.5f, 58.f, 58.f, false, 2), "past 8 units the position may be wrong");
	Check(!Close_Pass_Pitch_Evidence(5.f, 47.f, 55.f, false, 2), "a bullet passing low says nothing about the head");
	Check(!Close_Pass_Pitch_Evidence(5.f, 70.f, 58.f, false, 2), "a bullet passing over the aimed point is excluded");
	Check(!Close_Pass_Pitch_Evidence(3.f, 57.f, 55.f, true, 2), "through a wall excluded");
	Check(!Close_Pass_Pitch_Evidence(3.f, 57.f, 55.f, false, 4), "limb hits excluded");
	Check(!Close_Pass_Pitch_Evidence(3.f, 57.f, 55.f, false, 1), "head hits go the ordinary way");
	Check(!Close_Pass_Geometry(-1.f, 57.f, 55.f), "an unset distance is not a pass");
	// r10 Takeoff_Guard
	Check(!Takeoff_Guard_Blocks(0, true, 0.f, true), "mode 0 never holds");
	Check(Takeoff_Guard_Blocks(1, true, 99.f, true), "mode 1 holds a jump from 99 u/s in sight");
	Check(!Takeoff_Guard_Blocks(1, true, 100.f, true), "mode 1 lets a running takeoff go");
	Check(!Takeoff_Guard_Blocks(1, true, 0.f, false), "nobody sees me: no hold");
	Check(!Takeoff_Guard_Blocks(1, false, 0.f, true), "in the air: nothing to hold");
	Check(Takeoff_Guard_Blocks(2, true, 289.f, true), "mode 2 holds under 290");
	Check(!Takeoff_Guard_Blocks(2, true, 290.f, true), "a bhop chain landing at 290 is never held");
	// r10 TAKEOFF: 250 to 290 u/s at sv_airaccelerate 21 (add capped at 30, speed^2 +900 a command) is 24 commands
	Check(Takeoff_Minimum_Ticks(250.f, 290.f, 21.f, 250.f, .01f) == 24, "250 to 290 takes 24 commands at best");
	Check(Takeoff_Minimum_Ticks(210.f, 290.f, 21.f, 210.f, .01f) == 45, "210 to 290 takes 45 commands at best");
	Check(Takeoff_Minimum_Ticks(300.f, 290.f, 21.f, 250.f, .01f) == 0, "already fast");
	Check(Takeoff_Minimum_Ticks(250.f, 290.f, 0.f, 250.f, .01f) == -1, "no air acceleration: never");
	// r12.5 Resolver_Angle_Prior: after one miss at 0 (nothing else tried), 45 comes before 90 and 135 last; with the
	// old flat prior (0.5) every untried angle ties. A head hit on an angle still wins it back at once.
	{
		using Boost_Combat_Policy::Resolver_Score;
		using Boost_Combat_Policy::Resolver_Angle_Prior;
		const float Missed_0 = Resolver_Score(1.f, 0.f, 1.f, 0.f, 1.f, Resolver_Angle_Prior(0.f));
		const float Try_45 = Resolver_Score(0.f, 0.f, 0.f, 0.f, 1.f, Resolver_Angle_Prior(45.f));
		const float Try_90 = Resolver_Score(0.f, 0.f, 0.f, 0.f, 1.f, Resolver_Angle_Prior(-90.f));
		const float Try_135 = Resolver_Score(0.f, 0.f, 0.f, 0.f, 1.f, Resolver_Angle_Prior(135.f));
		Check(Try_45 > Try_90 && Try_90 > Try_135, "prior: 45 before 90 before 135");
		Check(Try_135 > Missed_0, "one miss still sends the resolver to an untried angle");
		Check(Resolver_Score(1.f, 1.f, 1.f, 1.f, 2.f, Resolver_Angle_Prior(135.f)) > Try_45, "a head hit beats any untried angle");
		Check(Resolver_Angle_Prior(-45.f) == Resolver_Angle_Prior(45.f) && Resolver_Angle_Prior(360.f) == Resolver_Angle_Prior(0.f), "prior is symmetric");
		Check(Resolver_Score(8.f, 4.f, 4.f, 3.f, 12.f) == Resolver_Score(8.f, 4.f, 4.f, 3.f, 12.f, 0.5f), "0.5 is the old prior");
	}
	{
		using Boost_Combat_Policy::On_Shot_Record_Eligible;
		Check(On_Shot_Record_Eligible(true, 1, 0), "on-shot accepts unchoked shot tick");
		Check(!On_Shot_Record_Eligible(false, 1, 0), "on-shot disabled rejects");
		Check(!On_Shot_Record_Eligible(true, 0, 0), "on-shot requires shot tick");
		Check(!On_Shot_Record_Eligible(true, 1, 1), "on-shot rejects choked Hide_Shot command");
	}
	std::printf("%d checks, %d failures\n", Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
