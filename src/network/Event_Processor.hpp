#include "../anti_aim/Defense_Sampling.hpp"
extern __int8 Circle_Strafe_Was_Down;
float Shot_Time;
void Prediction_Check_Reset(int Number);
void Bhop_Strafe_Reset();
void Anti_Aim_Reset_Patterns();
void Anti_Aim_Reset_Player(int Number);
void Break_Lag_Forget_Enemy(int Number);

void Lag_Records_Reset_Player(int Number);
void Event_Reset_Incoming_Shot(int Number);
void Visuals_Add_Bullet_Tracer(const float* Start, const float* End, __int8 Is_Local);

// Joining_Name: the name in player_connect (nullptr when it can't be read). The slot's resolver memory still belongs to
// whoever had the slot before: only the same name reconnecting forgets it.
void Event_Reset_Connection(int Number, const char* Joining_Name)
{
    if (Number <= 0 || Number >= 65) return;
    char Joining[32] = {};
    if (Joining_Name != nullptr) __builtin_strncpy(Joining, Joining_Name, sizeof(Joining) - 1);
    const bool Same_Player = Joining[0] != 0 && __builtin_strncmp(Joining, Bruteforce_Slot_Name[Number], sizeof(Joining)) == 0;
    Opponent_Capture_Reset(Number);
    ++V7_Combat_Generation[Number];
    Anti_Aim_Hybrid.Reset_Enemy(Number);
	int Removed = Combat_Discard_Target(Statistics_Shot_Queue, Statistics_Queue_Count, Number);
	if (Statistics_Shot.Pending == 1 && Statistics_Shot.Target == Number)
	{
		++Removed;
		Statistics_Shot.Pending = 0;
		if (Statistics_Queue_Count > 0)
		{
			Statistics_Shot = Statistics_Shot_Queue[0];
			--Statistics_Queue_Count;
			for (int Index = 0; Index < Statistics_Queue_Count; ++Index)
				Statistics_Shot_Queue[Index] = Statistics_Shot_Queue[Index + 1];
		}
	}
	Bruteforce_Reset_Player_History(Number, Same_Player);
    ++V7_Model_Epoch[Number]; V7_Model_Headers[Number] = V7_Model_Sets[Number] = 0;
    Adaptive_Pattern_Learner.Reset_Enemy(Number);
    Defense_Side_Results.Reset_Enemy(Number);
    Anti_Aim_Forget_Enemy(Number);
    Break_Lag_Forget_Enemy(Number);
    Anti_Aim_Reset_Player(Number);
    if (Anti_Aim_Threat == Number) { Anti_Aim_Threat = 0; Anti_Aim_Threat_Time = 0.f; }
    Event_Reset_Incoming_Shot(Number);
	auto Priority = Players_Data[Number].Priority;
	const unsigned __int32 Next_Visuals_Epoch = Players_Data[Number].Visuals_Epoch + 1;
	Players_Data[Number] = {};
	Players_Data[Number].Priority = Priority;
	Players_Data[Number].Visuals_Epoch = Next_Visuals_Epoch;
	Players_Data[Number].Tolerance = Interface_Bruteforce_Tolerance.Integer;
	Weapon_Aim_Results.Reset_Player(Number);
	Combat_Waits[Number].Reset();
	Prediction_Check_Reset(Number);
	Lag_Records_Reset_Player(Number);
	Path_Log_Reset(Number);
	Enemy_Yaw_Reset(Number);
	if (Recent_Player_Data_Number == Number) Recent_Player_Data_Number = 0;
	Statistics_Log("OPPONENT RESET -> #%d connected: fresh resolver, pitch, motion and slot-bound defense history; discarded %d pending shots | remembered resolver counters %s",
		Number, Removed, Same_Player ? "reset (same name reconnected)" : "kept for the previous player");
}

// Commentator sounds on a thread of their own (forty-fourth round). PlaySoundW was called right here, inside the
// game's packet reading, on a 336 KB / 635 KB WAV in memory (Sounds.hpp). Even with SND_ASYNC the call can block the
// caller for tens of ms: it opens the audio device and, when a sound is still playing (a kill right after a death),
// stops it and waits for that. Now the event only stores which sound and wakes the thread; the thread calls
// PlaySoundW. A newer request replaces one not started yet, and a sound still playing is cut off by the next one,
// as before. The sounds are static arrays, so they stay valid while they play.

void* volatile Commentator_Sound_Request;

HANDLE Commentator_Sound_Wake;

// Longest PlaySoundW call on the sound thread (microseconds): what the game thread used to wait for. Read and reset
// by PERF PARTS (Move.hpp).
volatile LONG Commentator_Sound_Maximum_Us;

DWORD __stdcall Commentator_Sound_Thread(void* Unknown_Parameter)
{
	LARGE_INTEGER Frequency;

	QueryPerformanceFrequency(&Frequency);

	Wait_Label:
	{
		WaitForSingleObject(Commentator_Sound_Wake, INFINITE);

		void* Sound = InterlockedExchangePointer((void* volatile*)&Commentator_Sound_Request, nullptr);

		if (Sound != nullptr)
		{
			LARGE_INTEGER Start, End;

			QueryPerformanceCounter(&Start);

			PlaySoundW((wchar_t*)Sound, nullptr, SND_ASYNC | SND_MEMORY | SND_NODEFAULT);

			QueryPerformanceCounter(&End);

			LONG Elapsed_Us = (LONG)((End.QuadPart - Start.QuadPart) * 1000000 / Frequency.QuadPart);

            Diagnostic_Publish_Max(Commentator_Sound_Maximum_Us, Elapsed_Us);
		}

		goto Wait_Label;
	}
}

// Game thread: hand the sound to the sound thread (started on the first sound)

void Commentator_Play(unsigned __int8* Sound)
{
	if (Commentator_Sound_Wake == nullptr)
	{
		Commentator_Sound_Wake = CreateEventW(nullptr, 0, 0, nullptr);

		if (Commentator_Sound_Wake == nullptr)
		{
			return;
		}

		HANDLE Thread = CreateThread(nullptr, 0, Commentator_Sound_Thread, nullptr, 0, nullptr);

		if (Thread == nullptr)
		{
			CloseHandle(Commentator_Sound_Wake);

			Commentator_Sound_Wake = nullptr;

			return;
		}

		CloseHandle(Thread);
	}

	InterlockedExchangePointer((void* volatile*)&Commentator_Sound_Request, Sound);

	SetEvent(Commentator_Sound_Wake);
}

// r12.8 Hit_Sound: a short tone when one of my shots hurts someone, higher for the head. The two WAVs are built on the
// first hit into static buffers (PlaySoundW reads them from memory while they play) and go through the same sound
// thread, so the game thread never waits for the audio device. Kills are left to the commentator.

void Hit_Sound_Play(__int8 Head)
{
	if (Interface_Hit_Sound.Integer == 0)
	{
		return;
	}

	static unsigned __int8 Wave[2][4096];

	static __int8 Built;

	if (Built == 0)
	{
		Built = 1;

		if (Hit_Sound_Build(Wave[0], sizeof(Wave[0]), 800.f, 90, 0.45f) == 0 || Hit_Sound_Build(Wave[1], sizeof(Wave[1]), 1800.f, 90, 0.45f) == 0)
		{
			Built = -1;
		}
	}

	if (Built == 1)
	{
		Commentator_Play(Wave[Head != 0 ? 1 : 0]);
	}
}

// Enemy shots at me, collected per shooter while the events of a packet come in, and handled once on the next command.
// One shot can produce several events (penetration impacts, shotgun pellets, player_hurt), this counts it once,
// and a hit wins over a near miss of the same shot.

struct Shot_At_Me_Structure
{
	__int8 Pending;

	__int8 Hurt;

	float Distance;
    bool Head;
    bool Fatal;
    int Damage;
    float Feedback_Time;
    bool Packet_Known;
    Defense_Context Packet_Context;
    Defense_Side_Feedback Side_Feedback;
    Classic_Defense_Feedback Classic_Feedback;
};

Shot_At_Me_Structure Shots_At_Me[65];
Defense_Fire_Timeline Incoming_Fire[65];
struct Incoming_Impact
{
    float Time = -1.f, Position[3]{};
    unsigned Generation = 0;
};
Incoming_Impact Incoming_Impacts[65][8];
unsigned Incoming_Impact_Count[65]{};


void Event_Reset_Incoming_Shot(int Number)
{
    if (Number > 0 && Number < 65)
    { Shots_At_Me[Number] = {}; Incoming_Fire[Number].Reset(); Incoming_Impact_Count[Number] = 0; }
    Anti_Aim_Classic_Sides.Reset(Number);
    Anti_Aim_Classic_Reset_Shooter_Side(Number);
    Anti_Aim_Classic_Pitches.Reset(Number);
    Anti_Aim_Classic_Pitch_Defense.Reset_Enemy(Number);
    Classic_Defense_Results.Reset_Enemy(Number);
    Fake_Clone_State.Reset_Enemy(Number);
}

void Note_Shot_At_Me(__int32 Enemy, __int8 Hurt, float Distance, bool Head = false, int Damage = 0, bool Fatal = false, float Feedback_Time = -1.f)
{
    V7_Last_Incoming = (*(Global_Variables_Structure**)607726732)->Real_Time;
    if (Enemy <= 0 || Enemy >= 65) return;
	Shot_At_Me_Structure* Shot = &Shots_At_Me[Enemy];

	if (Shot->Pending == 0)
	{
		*Shot = {};
		Shot->Pending = 1;

		Shot->Hurt = 0;

		Shot->Distance = Distance;
        Shot->Feedback_Time = Prediction_Time_Finite(Feedback_Time) && Feedback_Time >= 0.f && Feedback_Time <= V7_Last_Incoming
            ? Feedback_Time : Statistics_Anti_Aim_Lag();
        Shot->Packet_Known = Defense_Packet_History.Find(Shot->Feedback_Time, Shot->Packet_Context, .25f);
        Shot->Side_Feedback.Capture(Defense_Packet_History, Shot->Feedback_Time, Defense_Configuration_State.Epoch);
        // Preserve the existing timestamp estimate; widen its uncertainty by
        // measured variation rather than treating our ping as the enemy's rewind.
        float Variation = (std::max)(Statistics_Event_Delay_Deviation, V7_Network.Valid ? V7_Network.Jitter : 0.f);
        if (!Prediction_Time_Finite(Variation)) Variation = 0.f;
        const float Extra = std::clamp(2.f * Variation, 0.f, .15f);
        Shot->Classic_Feedback.Capture(Defense_Packet_History, Shot->Feedback_Time - .15f - Extra,
            (std::min)(V7_Last_Incoming, Shot->Feedback_Time + .03f + Extra), Defense_Configuration_State.Epoch,
            Interface_Classic_Global_Command_Exposure.Integer != 0);
	}

	Shot->Hurt |= Hurt;
    Shot->Head |= Head;
    Shot->Fatal |= Fatal;
    Shot->Damage = min(1000, Shot->Damage + std::clamp(Damage, 0, 1000));

	if (Distance < Shot->Distance)
	{
		Shot->Distance = Distance;
	}
}

// Events in one packet may arrive in either order. Classify only after collecting
// its fire and impact events; missing/overlapping associations remain unknown.
void Flush_Incoming_Impacts()
{
    const float now = (*(Global_Variables_Structure**)607726732)->Real_Time;
    for (int enemy = 1; enemy < 65; ++enemy)
    {
        unsigned kept = 0;
        for (unsigned i = 0; i < Incoming_Impact_Count[enemy]; ++i)
        {
            const auto impact = Incoming_Impacts[enemy][i];
            if (impact.Generation != V7_Combat_Generation[enemy] || now < impact.Time || now - impact.Time > .12f) continue;
            Defense_Fire_Timeline::Entry fire;
            if (!Incoming_Fire[enemy].Match(impact.Time, impact.Generation, fire))
            { Incoming_Impacts[enemy][kept++] = impact; continue; }
            float variation = V7_Network.Valid ? V7_Network.Jitter : 0.f;
            if (!Prediction_Time_Finite(variation)) variation = 0.f;
            const float uncertainty = std::clamp(.04f + 2.f * variation, .04f, .15f);
            float end[3] = {impact.Position[0], impact.Position[1], impact.Position[2]};
            const float distance = Anti_Bruteforce_Bullet_Distance(now, fire.Eye, end, fire.Feedback, uncertainty);
            if (Prediction_Time_Finite(distance) && distance <= Interface_Anti_Bruteforce_Distance.Floating_Point)
                Note_Shot_At_Me(enemy, 0, distance, false, 0, false, fire.Feedback);
        }
        Incoming_Impact_Count[enemy] = kept;
    }
}

void Flush_Shots_At_Me()
{
    Flush_Incoming_Impacts();
	__int8 Any_Shot = 0;

	__int8 Any_Hurt = 0;

	// r6: the shooter of a head hit, for the classic side flip (0 none)

	__int32 Classic_Head_Shooter = 0;
    float Classic_Head_Side = 0.f;

	__int32 Enemy = 1;

	Traverse_Shots_Label:
	{
		Shot_At_Me_Structure* Shot = &Shots_At_Me[Enemy];

		if (Shot->Pending == 1)
		{
			Shot->Pending = 0;
            const float Head = Shot->Head ? 1.f : 0.f;
            if (Shot->Side_Feedback.Configuration == Defense_Configuration_State.Epoch)
                Defense_Side_Results.Observe(Enemy, Shot->Side_Feedback, Shot->Head, Shot->Fatal, Shot->Damage);
            // Book shot and outcome together on the context captured at the
            // first incoming event. A later pattern or choke change cannot
            // split the denominator and its result between different arms.
            if (Shot->Packet_Known && Shot->Packet_Context.Configuration == Defense_Configuration_State.Epoch)
            {
                const auto& Context = Shot->Packet_Context;
                const float Defense_Risk = Shot->Head || Shot->Fatal ? 1.f
                    : .35f * std::clamp(Shot->Damage / 100.f, 0.f, 1.f);
                Adaptive_Pattern_Learner.Observe(Enemy, Context.Condition, Context.Pattern_Arm, 1.f, Defense_Risk);
                if (Context.Anti_Aim && !Context.Firing && Context.Choked >= 3)
                {
                    Anti_Aim_Learn(Enemy, Shot->Feedback_Time, 1.f, Head);
                    const float Hit = Defense_Risk;
                    if (!Context.Packet_Controlled) Break_Lag_Learn_Enemy(Enemy, Shot->Feedback_Time, Context.Speed, 1.f, Hit,
                        Context.Slow_Arm, Context.Fast_Arm);
                    if (Context.Send_Distance <= 64.f && Context.Pose_Arm >= 0)
                        Pose_Break_Learn(Shot->Feedback_Time, 1.f, Head, Context.Pose_Arm);
                }
                if (Interface_Fake_Clone.Integer != 0 && !Context.Firing)
                {
                    const float Clone_Used_Side = Context.Classic ? Context.Classic_Side : Context.Clone_Side;
                    if (Fake_Clone_State.Observe_Shot(Enemy, Context.Clone_Pitch_Down, Clone_Used_Side, Shot->Head, Interface_Fake_Clone.Integer))
                    {
                        char Clone_Name[132]{};
                        Statistics_Get_Name(Enemy, Clone_Name);
                        Statistics_Log("CLONE PITCH -> %s (#%d) headshot on %s | switched default mask arm to %s (network still 179.91)",
                            Clone_Name, Enemy, Context.Clone_Pitch_Down ? "down" : "up", Context.Clone_Pitch_Down ? "up" : "down");
                    }
                }
            }
            Statistics_Log("DEFENSE FEEDBACK -> #%d | historical packet %s | choked %d | firing %d | side mass negative %.2f positive %.2f unknown %.2f | head %d fatal %d damage %d",
                Enemy, Shot->Packet_Known ? "matched" : "unknown", Shot->Packet_Known ? Shot->Packet_Context.Choked : -1,
                Shot->Packet_Known ? Shot->Packet_Context.Firing : -1,
                Shot->Side_Feedback.Weight[0][0] + Shot->Side_Feedback.Weight[1][0] + Shot->Side_Feedback.Weight[2][0] + Shot->Side_Feedback.Weight[3][0],
                Shot->Side_Feedback.Weight[0][1] + Shot->Side_Feedback.Weight[1][1] + Shot->Side_Feedback.Weight[2][1] + Shot->Side_Feedback.Weight[3][1],
                1.f - Shot->Side_Feedback.Known, Shot->Head, Shot->Fatal, Shot->Damage);

            if (Shot->Packet_Known && Shot->Packet_Context.AA_Model_Mode > 0)
            {
                const auto& Model = Shot->Packet_Context;
                Statistics_Log("AA MODEL OUTCOME -> mode %d valid %d guided packet %d movement %d firing %d | head %d hurt %d fatal %d | public yaw %.2f processing estimate %.2f observer estimate %.2f | intended target %.1f planned gap %.1f final fallback %d | configured %d mixed mode %d proposed %d | historical packet, timing estimated",
                    Model.AA_Model_Mode, Model.AA_Model_Valid, Model.AA_Model_Guided, Model.Movement, Model.Firing,
                    Shot->Head, Shot->Hurt, Shot->Fatal, Model.Eye_Angles[1], Model.AA_Model_Server_Feet,
                    Model.AA_Model_Observer_Feet, Model.AA_Model_Target, Model.AA_Model_Gap, Model.AA_Model_Fallback,
                    Model.AA_Model_Configured, Model.AA_Model_Mode_Mixed, Model.AA_Model_Proposed);
            }
			Statistics_On_Shot_At_Me(Enemy, Shot->Hurt, Shot->Distance);

			// This learner measures head placement. A fatal body hit is still
            // reported as a death, but must not be counted as a head hit.
			const bool Classic_Head = Shot->Hurt == 1 && Shot->Head;

			// A delayed result must not train whichever side/pitch is active now.
            const auto& Classic = Shot->Classic_Feedback;
            const bool Classic_Epoch = Classic.Configuration == Defense_Configuration_State.Epoch;
            if (Classic_Epoch && Classic_Global_Defense_Enabled() && Anti_Aim_Global_Defense.Observe(Classic, Classic_Head))
            {
                if(Interface_AA_Adaptation_Mode.Integer!=0)
                    Anti_Aim_Hybrid.Observe(Enemy,V7_Combat_Generation[Enemy],V7_Last_Incoming,Classic,Classic_Head);
                for (int movement = 0; movement < 4; ++movement)
                {
                    const auto& mass = Classic.Global_Rows[movement];
                    if (mass.Mass <= 0.f) continue;
                    float joint[4]; Anti_Aim_Global_Defense.Joint_Probabilities(movement, joint,
                        Interface_Classic_Global_Pitch_Recovery.Integer != 0);
                    Statistics_Log("GLOBAL JOINT -> movement %d enabled %d | eligible 00/01/10/11 %.3f/%.3f/%.3f/%.3f | next probabilities %.3f/%.3f/%.3f/%.3f | side/pitch duration, unknown mass excluded",
                        movement, Interface_Classic_Global_Joint.Integer,
                        mass.Joint[0][0],mass.Joint[0][1],mass.Joint[1][0],mass.Joint[1][1],joint[0],joint[1],joint[2],joint[3]);
                    Statistics_Log("GLOBAL DEFENSE -> shared %s | incoming head %d | eligible duration %.2f side negative %.2f positive %.2f pitch up %.2f down %.2f | next side %.0f down weight %.2f | unassigned time excluded, timing estimated",
                        Classic_Defense_Cohort_Name(static_cast<Classic_Defense_Cohort>(movement+1)), Classic_Head,
                        mass.Mass, mass.Side[0], mass.Side[1], mass.Pitch[0], mass.Pitch[1],
                        Anti_Aim_Global_Defense.Side(movement), Anti_Aim_Global_Defense.Down_Probability(movement,
                            Interface_Classic_Global_Pitch_Recovery.Integer != 0));
                    const auto& recovery = Anti_Aim_Global_Defense.Rows[movement];
                    Statistics_Log("GLOBAL RECOVERY -> movement %d groups %u | pitch enabled %d known %d | captured target down %.3f next down %.3f | command exposure %d | uncertainty mass retained",
                        movement,recovery.Recovery_Groups,Interface_Classic_Global_Pitch_Recovery.Integer,
                        recovery.Recovery_Pitch_Known,recovery.Recovery_Down,
                        Anti_Aim_Global_Defense.Down_Probability(movement,Interface_Classic_Global_Pitch_Recovery.Integer != 0),
                        Interface_Classic_Global_Command_Exposure.Integer);
                }
            }
            const bool Side_Learned = Interface_Anti_Aim_Classic.Integer == 1 && Classic_Epoch && Classic.Side_Known && !Classic_Global_Defense_Enabled();
            const int Pitch_Evidence = Classic_Epoch ? Classic_Pitch_Evidence(Classic, Shot->Packet_Known, Shot->Packet_Context,
                Defense_Configuration_State.Epoch) : -1;
            const bool Pitch_Learned = Interface_Anti_Aim_Classic.Integer == 1 && Classic_Epoch && Pitch_Evidence >= 0
                && Interface_Classic_Fake_Up.Integer == 1 && Interface_Classic_Pitch_Learner.Integer == 1 && !Classic_Global_Defense_Enabled();
            // r12.9.12: Classic_Pitch_Defense is retired (Anti_Bruteforce.hpp); its learner no longer observes
			if (Side_Learned)
			{
				Anti_Aim_Classic_Sides.Observe(Enemy, Classic.Side, Classic_Head);
			}

			// r12.9.16: his learned extra commands past the break (Anti_Bruteforce.hpp); broken: my packet when he
			// fired, else my last one

			if (Interface_Anti_Aim_Classic.Integer == 1 && Classic_Epoch)
			{
				const bool Broken = Shot->Packet_Known ? Shot->Packet_Context.Send_Distance > 64.f : Statistics_Last_Send_Distance > 64.f;

				Anti_Aim_Classic_Jitter_Observe(Enemy, Classic_Head, Broken);
			}

			if (Classic_Head && Side_Learned)
			{
				Classic_Head_Shooter = Enemy;
                Classic_Head_Side = Classic.Side;
			}

			// r11/r12 (Classic_Pitch_Learner + Classic_Pitch_Mix): his head hits on the pitch that was sent

			if (Pitch_Learned)
			{
				const bool Pitch_Was_Down = Pitch_Evidence != 0;

				const bool Pitch_Head = Shot->Hurt == 1 && Shot->Head;

				const int Pitch_Heads = Anti_Aim_Classic_Pitches.Recent_Heads(Enemy, Pitch_Was_Down) + (Pitch_Head ? 1 : 0);

				if (Anti_Aim_Classic_Pitches.Observe(Enemy, Pitch_Was_Down, Pitch_Head, Interface_Classic_Pitch_Mix.Integer == 1))
				{
					Classic_Pitch_Switches += 1;

					char Pitch_Name[132];

					Statistics_Get_Name(Enemy, Pitch_Name);

					Statistics_Log("PITCH SIDE -> %s (#%d) hit my head %d times in his last %d shots on pitch %s | now %s while facing him (sends %+.4f, network still 179.91) | switches %d",
						Pitch_Name, Enemy, Pitch_Heads, Classic_Pitch_Learner::Window, Pitch_Was_Down ? "down" : "up",
						Pitch_Was_Down ? "up" : "down", Pitch_Was_Down ? Classic_Fake_Up_Pitch : Classic_Fake_Down_Pitch, Classic_Pitch_Switches);
				}
			}

            if (Interface_Anti_Aim_Classic.Integer == 1)
            {
                const auto Cohort = Classic_Epoch ? Classic.Cohort : Classic_Defense_Cohort::Unknown;
                Classic_Defense_Results.Observe(Enemy, Cohort, Shot->Hurt != 0, Shot->Head, Shot->Damage, Side_Learned, Pitch_Learned);
                const auto& Row = Classic_Defense_Results.Rows[Enemy][static_cast<int>(Cohort)];
                Statistics_Log("CLASSIC DEFENSE -> #%d | cohort %s | epoch %u captured %u | window %.0f ms coverage %.2f | side %s pitch %s | observations %u hurt %u head %u deaths %u damage %llu | learned side %u pitch %u | client event bundles, estimated timing",
                    Enemy, Classic_Defense_Cohort_Name(Cohort), Defense_Configuration_State.Epoch, Classic.Configuration,
                    (Classic.End - Classic.Start) * 1000.f, Classic.Coverage,
                    Side_Learned ? (Classic.Side > 0.f ? "+1" : "-1") : "unknown/mixed",
                    Pitch_Learned ? (Pitch_Evidence != 0 ? "down" : "up") : "unknown/mixed",
                    Row.Observations, Row.Hurts, Row.Heads, Row.Deaths, static_cast<unsigned long long>(Row.Damage),
                    Row.Side_Learned, Row.Pitch_Learned);
            }
			Anti_Aim_Threat = Enemy;

			Anti_Aim_Threat_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

			// The break-lag arm is drawn for him while he is the threat (Pose_Break.hpp, forty-fourth round)

			Break_Lag_Set_Threat(Enemy, Anti_Aim_Threat_Time);

			Any_Shot = 1;

			Any_Hurt |= Shot->Hurt;
		}

		Enemy += 1;

		if (Enemy != sizeof(Shots_At_Me) / sizeof(Shots_At_Me[0]))
		{
			goto Traverse_Shots_Label;
		}
	}

	if (Any_Shot == 1)
	{
		Anti_Bruteforce_Pending_Shot_At_Me = 1;
	}

	// Classic anti-aim after a head hit: once per batch, so two head hits in the same packet don't cancel
	// out. Anti_Aim_Classic_Flip 1 (r6) always mirrors the offsets; 2 (r7) mirrors them only if the shooter's head
	// rate on the other side is no higher (Classic_Side_Learner), so a side that holds him off is kept. Misses and
	// body hits never change the side.

	if (Classic_Head_Shooter != 0 && Interface_Anti_Aim_Classic.Integer == 1 && Interface_Anti_Aim_Classic_Flip.Integer != 0)
	{
		// r12.9.16: learned mode (2) keeps a side per shooter (Anti_Bruteforce.hpp); his head hit decides only his own,
		// starting from the side he hit

		const bool Per_Shooter = Interface_Anti_Aim_Classic_Flip.Integer == 2;

		const float Before = !Per_Shooter ? Anti_Aim_Classic_Side
			: (Classic_Head_Side == -1.f || Classic_Head_Side == 1.f) ? Classic_Head_Side : Anti_Aim_Classic_Side_For(Classic_Head_Shooter);

		const float Rate_Before = Anti_Aim_Classic_Sides.Rate(Classic_Head_Shooter, Classic_Side_Learner::Index(Before));

		const float Rate_Other = Anti_Aim_Classic_Sides.Rate(Classic_Head_Shooter, 1 - Classic_Side_Learner::Index(Before));

		float After = !Per_Shooter
            ? (Before == Classic_Head_Side ? -Before : Before)
            : Anti_Aim_Classic_Sides.Choose(Classic_Head_Shooter, Before);

		if (Interface_Fake_Clone.Integer != 0)
		{
			if (After == Before)
			{
				if (++Fake_Clone_State.Classic_Keep_Heads[Classic_Head_Shooter] >= 2)
				{
					After = -Before;
					Fake_Clone_State.Classic_Keep_Heads[Classic_Head_Shooter] = 0;
				}
			}
			else
			{
				Fake_Clone_State.Classic_Keep_Heads[Classic_Head_Shooter] = 0;
			}
		}

		if (Per_Shooter)
		{
			Anti_Aim_Classic_Shooter_Side[Classic_Head_Shooter] = After;
		}
		else
		{
			Anti_Aim_Classic_Side = After;
		}

		if (After != Before)
		{
			Anti_Aim_Classic_Flips += 1;

			Statistics_Log("AA CLASSIC FLIP -> #%d head hit on me | side now %+.0f (sent %+.0f, choked %+.0f/%+.0f) | his head rate %.1f%% on %+.0f, %.1f%% on %+.0f | flips %d",
				Classic_Head_Shooter, After, After * Interface_Angle_Y.Floating_Point,
				After * Interface_First_Choked_Angle_Y.Floating_Point,
				After * Interface_Second_Choked_Angle_Y.Floating_Point,
				Rate_Before * 100.f, Before, Rate_Other * 100.f, -Before, Anti_Aim_Classic_Flips);
		}
		else
		{
			Statistics_Log("AA CLASSIC KEEP -> #%d head hit on me | side stays %+.0f | his head rate %.1f%% on it, %.1f%% on %+.0f",
				Classic_Head_Shooter, Before, Rate_Before * 100.f, Rate_Other * 100.f, -Before);
		}
	}

	if (Any_Hurt == 1)
	{
		if (Interface_Anti_Bruteforce.Integer == 1)
		{
			Anti_Bruteforce_Switch();
		}
	}
}

void Event_Processor_Handle(void* Event)
{
	void* Local_Player = *(void**)607867332;

	if (Local_Player != nullptr)
	{
		using Get_Name_Type = char*(__thiscall*)(void* Event);

		char* Name = Get_Name_Type(537579280)(Event);

		using Identifier_To_Number_Type = __int32(__thiscall*)(void* Engine, __int32 Identifier);

		using Get_Integer_Type = __int32(__thiscall*)(void* Event, char* Key, void* Unknown_Parameter);

		__int32 Local_Number = *(__int32*)((unsigned __int32)Local_Player + 80);
        Opponent_Capture_Event(Event, Name, Local_Number);
        if (std::strcmp(Name, "player_disconnect") == 0)
        {
            const int Number = Identifier_To_Number_Type(537020000)((void*)540435380,
                Get_Integer_Type(537579136)(Event, (char*)"userid", nullptr));
            Opponent_Capture_Reset(Number);
        }

		if (strcmp(Name, "player_connect") == 0)
		{
			int Number = Get_Integer_Type(537579136)(Event, (char*)"index", nullptr) + 1;
			// IGameEvent::GetString (vtable slot 8, 0x200ACEA0 as in Opponent_Capture_Event), only with slots 1 and 6 being
			// the GetName / GetInt used above
			const char* Joining_Name = nullptr;
			void** Connect_Table = *(void***)Event;
			if (Connect_Table[1] == (void*)537579280 && Connect_Table[6] == (void*)537579136 && Connect_Table[8] == (void*)537579168)
			{
				using Get_String_Type = const char*(__thiscall*)(void* Event, const char* Key, const char* Default);
				Joining_Name = Get_String_Type(Connect_Table[8])(Event, "name", "");
			}
			if (Number > 0 && Number < 65 && Number != Local_Number) Event_Reset_Connection(Number, Joining_Name);
			return;
		}

		auto Is_Enemy = [&](__int32 Number) -> __int8
		{
			if (Number > 0)
			{
				if (Number < 65)
				{
					if (Number != Local_Number)
					{
						void* Entity = *(void**)((unsigned __int32)607973860 + ((Number - 4097) << 4));

						if (Entity != nullptr)
						{
							return *(__int32*)((unsigned __int32)Entity + 144) != *(__int32*)((unsigned __int32)Local_Player + 144);
						}
					}
				}
			}

			return 0;
		};

		if (Name[0] == 'p')
		{
			__int32 Victim_Number = Identifier_To_Number_Type(537020000)((void*)540435380, Get_Integer_Type(537579136)(Event, (char*)"userid", nullptr));

			// Health / armor of every player, for Body_Aim_Lethal (player_hurt reports what is left after the hit)

			if (Victim_Number > 0)
			{
				if (Victim_Number < 65)
				{
					Player_Data_Structure* Victim_Data = &Players_Data[Victim_Number];

					if (Name[7] == 's')
					{
                        ++V7_Model_Epoch[Victim_Number];
						Victim_Data->Health = 100;
						Victim_Data->Health_Known = 0;

						Victim_Data->Dead = 0;

						Victim_Data->Visuals_Epoch += 1;

						Victim_Data->Body_Damage_Life = 0;

						Victim_Data->Armor_Known = 0;

						Victim_Data->Helmet_Known = 0;

						Victim_Data->Velocity_Samples = 0;

						Victim_Data->Movement_Heading.Reset();
						Victim_Data->Yaw_Flip_Streak = 0;
						Victim_Data->Yaw_Flip_Average = 0.f;
						Victim_Data->Cold_Wall_Side = 0;
						Victim_Data->Cold_Wall_Time = 0.f;
						Victim_Data->Prediction_Motion_Window.Reset();
						Victim_Data->Prediction_Motion_Arc.Reset();
                        Victim_Data->Prediction_Recent_Curve.Reset();
						Victim_Data->Prediction_Lead_Calibration.Reset();
						Prediction_Check_Reset(Victim_Number);
						Combat_Waits[Victim_Number].Reset();

						Victim_Data->Velocity_Similarity = 1.f;

						// Respawn invalidates movement and shot-record data from the previous life.
						Victim_Data->Updated = 0;
						Victim_Data->Simulated = 0;
						Victim_Data->Will_Break = 0;
						Victim_Data->Break_Ticks = 0;
						Victim_Data->Break_Real_Time = 0.f;
						Victim_Data->Move_Real_Time = 0.f;
						Victim_Data->Update_Real_Time = 0.f;
						Victim_Data->Update_Simulation_Time = 0.f;
						Victim_Data->Update_Distance = 0.f;
						Victim_Data->Choked_Ticks = 0;
						Victim_Data->Record_Break_Pending = 0;
						Victim_Data->No_Choke_Streak = 0;
						Victim_Data->Fire_Real_Time = 0.f;
						Lag_Records_Reset_Player(Victim_Number);
						Path_Log_Reset(Victim_Number);
						if (Victim_Number == Local_Number)
						{
							for (auto& Wait : Combat_Waits) Wait.Reset();
							Break_Lag_History.Reset();
                            Defense_Packet_History.Reset();
                            for (int i = 1; i < 65; ++i) { Incoming_Fire[i].Reset(); Incoming_Impact_Count[i] = 0; }
                            Defense_Submissions.Reset();
    Defense_Animation.Reset(); Defense_Packets.Reset(); AA_Model.Reset();
                            V7_Shift.Reset(false);
                            V7_Peek.Reset();
                            __builtin_memset(Shots_At_Me, 0, sizeof(Shots_At_Me));
							Anti_Aim_Reset_Patterns();
							Shot_Time = 0.f;
							Recent_Player_Data_Number = 0;
							Statistics_Shot.Pending = 0;
							Statistics_Queue_Count = 0;
							Statistics_Manual_Shot_Time = 0.f;
							Statistics_Last_Shot_Server_Time = 0.f;
							Statistics_Last_Event_Serial = 0;
							Circle_Strafe_Was_Down = 0;
							Bhop_Strafe_Reset();
							Statistics_Log("FIRE RESET -> local spawn: cleared pending feedback");
						}

						return;
					}

					if (Name[7] == 'h')
					{
						Victim_Data->Health = Get_Integer_Type(537579136)(Event, (char*)"health", nullptr);
						Victim_Data->Health_Known = 1;

						// Body = chest to legs (2-7). Hitgroup 0 (generic) is HE grenades, falls and the world: not a bullet
						// in the body, and a server with extra health would make it look like headshot-only

						__int32 Hurt_Group = Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr);

						if (Hurt_Group >= 2 && Hurt_Group <= 7)
						{
							Victim_Data->Body_Damage_Life += Get_Integer_Type(537579136)(Event, (char*)"dmg_health", nullptr);

							if (Victim_Data->Body_Damage_Life > Headshot_Only_Body_Damage && Headshot_Only_Detected == 0)
							{
								Headshot_Only_Detected = 1;

								wprintf(L"[ + ] Headshot_Only -> detected (player #%d took %d body damage in one life)\n", Victim_Number, Victim_Data->Body_Damage_Life);

								Statistics_Log("HEADSHOT ONLY -> detected: player #%d took %d body damage in one life; body aim, lethal body and body hitscan are off, Extrapolate leads the head%s", Victim_Number, Victim_Data->Body_Damage_Life, Interface_Headshot_Only.Integer == 2 ? "" : " (Headshot_Only is not 2, setting unchanged)");
							}
						}

						__int32 Armor_Before = Victim_Data->Armor_Known == 1 ? Victim_Data->Armor : 100;

						Victim_Data->Armor = Get_Integer_Type(537579136)(Event, (char*)"armor", nullptr);

						Victim_Data->Armor_Known = 1;

						// A head hit on an armored player only takes armor if he has a helmet (CCSPlayer::IsArmored)

						if (Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr) == 1)
						{
							if (Armor_Before > 0)
							{
								Victim_Data->Helmet = Get_Integer_Type(537579136)(Event, (char*)"dmg_armor", nullptr) > 0;

								Victim_Data->Helmet_Known = 1;
							}
						}
					}
					else if (Name[7] == 'd')
					{
						Victim_Data->Dead = 1;

						Victim_Data->Health = 0;
						Victim_Data->Health_Known = 0;
					}
				}
			}

			if (Name[7] == 's')
			{
				return;
			}

			__int32 Inflictor_Number = Identifier_To_Number_Type(537020000)((void*)540435380, Get_Integer_Type(537579136)(Event, (char*)"attacker", nullptr));

			// Body kills (Headshot_Only_Active): any player killed by another with a gun and no headshot. That only
			// happens where body damage counts, so Headshot_Only 1 / a detection stops blocking body aim on this server.
			// 23 Nov 22:12: a public server where 3 of my 6 deaths and 1 of my 3 kills were body shots, while the cheat
			// shot nothing whenever the head was hidden. The weapon is read with IGameEvent::GetString (vtable slot 8),
			// used only when slots 1 and 6 are the GetName and GetInt the code already calls, so a different layout
			// never calls anything. Knife and grenade kills don't count (allowed on many headshot-only servers).

			if (Name[7] == 'd' && Inflictor_Number > 0 && Inflictor_Number < 65 && Inflictor_Number != Victim_Number && Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr) == 0)
			{
				void** Event_Table = *(void***)Event;

				if (Event_Table[1] == (void*)537579280 && Event_Table[6] == (void*)537579136)
				{
					using Get_String_Type = const char*(__thiscall*)(void* Event, const char* Key, const char* Default);

					const char* Weapon = Get_String_Type(Event_Table[8])(Event, "weapon", "");

					if (Weapon != nullptr && Weapon[0] != 0 && strstr(Weapon, "knife") == nullptr && strstr(Weapon, "grenade") == nullptr && strstr(Weapon, "flashbang") == nullptr && strcmp(Weapon, "world") != 0 && strcmp(Weapon, "worldspawn") != 0 && strcmp(Weapon, "trigger_hurt") != 0 && strcmp(Weapon, "player") != 0)
					{
						Headshot_Only_Body_Kills += 1;

						if (Headshot_Only_Body_Kills == Headshot_Only_Body_Kills_Needed)
						{
							wprintf(L"[ + ] Headshot_Only -> body damage counts on this server (%d body kills)\n", Headshot_Only_Body_Kills);

							Statistics_Log("BODY COUNTS -> %d kills without a headshot (last: #%d by #%d with %s) | Headshot_Only %d: forced head policy stays authoritative; automatic policy may enable body aim", Headshot_Only_Body_Kills, Victim_Number, Inflictor_Number, Weapon, Interface_Headshot_Only.Integer);
						}
					}
				}
			}

			if (Victim_Number != Inflictor_Number)
			{
				if (Inflictor_Number != 0)
				{
					if (Victim_Number == Local_Number)
					{
						if (Name[7] == 'h')
						{
							Statistics_On_Hurt_By(Inflictor_Number, Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr), Get_Integer_Type(537579136)(Event, (char*)"dmg_health", nullptr));

							Hit_Marker_Add(1, Inflictor_Number, Get_Integer_Type(537579136)(Event, (char*)"dmg_health", nullptr), Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr), Get_Integer_Type(537579136)(Event, (char*)"health", nullptr));

							if (Inflictor_Number > 0)
							{
								if (Inflictor_Number < 65)
								{
									Note_Shot_At_Me(Inflictor_Number, 1, 0.f,
                                        Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr) == 1,
                                        Get_Integer_Type(537579136)(Event, (char*)"dmg_health", nullptr));
								}
							}
						}

						if (Name[7] == 'd')
						{
							// No more commands until I respawn: count the shot that killed me now

                            // Attach death to an unflushed hurt/impact bundle.
                            // A hurt already booked on a prior command must not
                            // become a second shot just because death arrived later.
                            const bool Pending_Hurt = Inflictor_Number > 0 && Inflictor_Number < 65
                                && Shots_At_Me[Inflictor_Number].Pending && Shots_At_Me[Inflictor_Number].Hurt;
                            auto Death_Cohort = Classic_Defense_Cohort::Unknown;
                            if (Pending_Hurt && Shots_At_Me[Inflictor_Number].Classic_Feedback.Configuration == Defense_Configuration_State.Epoch)
                                Death_Cohort = Shots_At_Me[Inflictor_Number].Classic_Feedback.Cohort;
                            if (Inflictor_Number > 0 && Inflictor_Number < 65 && Shots_At_Me[Inflictor_Number].Pending)
                                Note_Shot_At_Me(Inflictor_Number, 1, 0.f,
                                    Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr) != 0, 0, true);
							Flush_Shots_At_Me();
                            if (Interface_Anti_Aim_Classic.Integer == 1 && Inflictor_Number > 0 && Inflictor_Number < 65)
                            {
                                Classic_Defense_Results.Death(Inflictor_Number, Death_Cohort);
                                Statistics_Log("CLASSIC DEATH -> #%d | cohort %s | epoch %u | headshot %d | pending hurt %d; late/unmatched deaths remain unknown",
                                    Inflictor_Number, Classic_Defense_Cohort_Name(Death_Cohort), Defense_Configuration_State.Epoch,
                                    Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr) != 0, Pending_Hurt);
                            }

							Statistics_On_Killed_By(Inflictor_Number, Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr));

							Visuals_Log_Death(Inflictor_Number, Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr) != 0);

							if (Inflictor_Number > 0 && Inflictor_Number < 65)
							{
								Players_Data[Inflictor_Number].Memory_Tolerance = 0;
							}

							if (Interface_Commentator.Integer == 1)
							{
								Commentator_Play(Sounds_Laugh);
							}
						}
					}
					else
					{
						if (Inflictor_Number == Local_Number)
						{
							Statistics_Shot_Structure* Credited_Shot = nullptr;

							if (Name[7] == 'h')
							{
								Credited_Shot = Statistics_On_Local_Hurt(Victim_Number, Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr), Get_Integer_Type(537579136)(Event, (char*)"dmg_health", nullptr));

								Hit_Marker_Add(0, Victim_Number, Get_Integer_Type(537579136)(Event, (char*)"dmg_health", nullptr), Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr), Get_Integer_Type(537579136)(Event, (char*)"health", nullptr));

								Hit_Sound_Play(Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr) == 1);
							}
							else
							{
								Credited_Shot = Statistics_On_Local_Kill(Victim_Number);

								Hit_Marker_Kill(Victim_Number);

                                if (!Headshot_Only_Active() || Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr) != 0)
                                    Players_Data[Victim_Number].Head_Misses = 0;
							}

							// The shot these events were credited to (Statistics_On_Local_Hurt / Kill above, by the bullet's ray):
							// with several shots in flight it isn't the last one, and its angle is the one that hit

							__int8 Credited = Credited_Shot != nullptr && Credited_Shot->Angle_Index >= 0;

							// A successful body shot is not evidence that the head
							// resolver angle was correct. Require a matched head attempt.
							if (Credited_Shot != nullptr && Credited_Shot->Body == 0
								&& Credited_Shot->Resolver_Revision == Bruteforce_Angles_Revision
                                && Credited_Shot->Model_Epoch == V7_Model_Epoch[Victim_Number]
								&& (Victim_Number == Recent_Player_Data_Number || Credited == 1))
							{
								__int8 Revert = 1;

								Player_Data_Structure* Player_Data = &Players_Data[Victim_Number];

								if (Name[7] == 'h')
								{
                                    Revert = Weapon_Aim_Resolver_Success(Headshot_Only_Active() != 0,
                                        Interface_Aim_Intersection.Integer != 0,
                                        Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr) == 1);

									if (Revert == 1)
									{
										if (Credited_Shot->Extrapolated == 1 && Interface_Resolver_Extrapolated.Integer >= 2)
										{
											Bruteforce_Extrap_Index[Victim_Number] = (Credited == 1 ? Credited_Shot->Angle_Index : Bruteforce_Extrap_Index[Victim_Number]) % Bruteforce_Angles_Count;
										}
										else if (Player_Data->Memory_Tolerance == 0)
										{
											if (Player_Data->Tolerance == Interface_Bruteforce_Tolerance.Integer)
											{
												// Back to the angle that shot was fired with (with Bruteforce_Adaptive that isn't always the previous one in the list)

												Player_Data->Shots_Fired = (Credited == 1 ? Credited_Shot->Angle_Index : Bruteforce_Shot_Index[Victim_Number]) % Bruteforce_Angles_Count;
											}
											else
											{
												Player_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
											}
										}
									}
								}
								else
								{
									if (Interface_Bruteforce_Memory_Tolerance.Integer != 0)
									{
                                        Revert = Weapon_Aim_Resolver_Success(Headshot_Only_Active() != 0,
                                            Interface_Aim_Intersection.Integer != 0,
                                            Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr) == 1);

										if (Revert == 1)
										{
											if (Player_Data->Memory_Tolerance == 0)
											{
												Player_Data->Tolerance = 0;

												Player_Data->Memorized_Y = Credited_Shot->Has_Angle == 1
													? Credited_Shot->Angle : Bruteforce_Angles[Player_Data->Shots_Fired % Bruteforce_Angles_Count];
											}

											Player_Data->Memory_Tolerance = Interface_Bruteforce_Memory_Tolerance.Integer;
                                            Player_Data->Memorized_Yaw_State = Credited_Shot->Target_Yaw_State;
                                            Player_Data->Memorized_Context = Boost_Combat_Policy::Resolver_Context(
                                                Credited_Shot->Target_Choked_Ticks, Credited_Shot->Target_Pitch, Credited_Shot->Target_Movement_Context);
										}
									}
								}
							}

							if (Name[7] == 'd')
							{
								if (Interface_Commentator.Integer == 1)
								{
									Commentator_Play(Sounds_Exclamation);
								}
							}
						}
					}
				}
			}
		}
		else
		{
			__int32 Shooter_Number = Identifier_To_Number_Type(537020000)((void*)540435380, Get_Integer_Type(537579136)(Event, (char*)"userid", nullptr));

			if (Name[0] == 'b')
			{
				if (Shooter_Number == Local_Number)
				{
					// Where it hit: the shot it belongs to is the one whose ray passes there (Statistics.hpp)

					float Local_Impact[3] =
					{
						(float)Get_Integer_Type(537579136)(Event, (char*)"x", nullptr),

						(float)Get_Integer_Type(537579136)(Event, (char*)"y", nullptr),

						(float)Get_Integer_Type(537579136)(Event, (char*)"z", nullptr)
					};

					Statistics_On_Local_Impact(Local_Impact);

					using Get_Eye_Pos_Event_Type = void(__thiscall*)(void* Entity, float* Eye);
					float Local_Eye[3]{};
					Get_Eye_Pos_Event_Type(604058320)(Local_Player, Local_Eye);
					Visuals_Add_Bullet_Tracer(Local_Eye, Local_Impact, 1);
				}
				else
				{
					if (Is_Enemy(Shooter_Number) == 1)
					{
						// Bullet path: from his eyes (origin + ~60, standing / ducking in between) to the impact.
						// x, y, z are floats; GetInt truncates them, 1 unit is plenty here.

						float Impact[3] =
						{
							(float)Get_Integer_Type(537579136)(Event, (char*)"x", nullptr),

							(float)Get_Integer_Type(537579136)(Event, (char*)"y", nullptr),

							(float)Get_Integer_Type(537579136)(Event, (char*)"z", nullptr)
						};

						void* Shooter = *(void**)((unsigned __int32)607973860 + ((Shooter_Number - 4097) << 4));

						float* Shooter_Origin = (float*)((unsigned __int32)Shooter + 668);

						float Shooter_Eye[3] =
						{
							Shooter_Origin[0],

							Shooter_Origin[1],

							Shooter_Origin[2] + 60.f
						};

						if (*(__int8*)((unsigned __int32)Shooter + 320) == 0)
						{
							Visuals_Add_Bullet_Tracer(Shooter_Eye, Impact, 0);
						}

                        if (Defense_Vector_Valid(Impact))
                        {
                            auto& count = Incoming_Impact_Count[Shooter_Number];
                            if (count < 8)
                            {
                                auto& pending = Incoming_Impacts[Shooter_Number][count++];
                                pending.Time = (*(Global_Variables_Structure**)607726732)->Real_Time;
                                pending.Generation = V7_Combat_Generation[Shooter_Number];
                                for (int axis = 0; axis < 3; ++axis) pending.Position[axis] = Impact[axis];
                            }
                        }
					}
				}

				Shot_Time *= Shooter_Number != Local_Number;
			}
			else
			{
				if (Shooter_Number == Local_Number && strcmp(Name, "weapon_fire") == 0)
				{
					Combat_Local_Fire_Events += 1;
                    if (V7_Shift.Id && !V7_Shift.Trial && V7_Shift.Submitted > 0.f
                        && (*(Global_Variables_Structure**)607726732)->Real_Time - V7_Shift.Submitted >= 0.f
                        && (*(Global_Variables_Structure**)607726732)->Real_Time - V7_Shift.Submitted < 2.f)
                    {
                        ++V7_Shift.Event_Count;
                        Statistics_Log("SHIFT FIRE EVENT -> shift %d | observed event %d | not unique per-shot attribution", V7_Shift.Id, V7_Shift.Event_Count);
                    }
					Statistics_Log("SHOT FIRE EVENT -> local weapon_fire | pending %d", Statistics_Pending_Count());
					void** Table = *(void***)Event;
					if (Table[1] == (void*)537579280 && Table[6] == (void*)537579136)
					{
						using Get_String = const char*(__thiscall*)(void*, const char*, const char*);
						const char* Weapon_Name = Get_String(Table[8])(Event, "weapon", "unknown");
						Statistics_Log("WEAPON EVENT -> %s | server fire event (not per-shot attribution)", Weapon_Name ? Weapon_Name : "unknown");
					}
				}
				if (Is_Enemy(Shooter_Number) == 1)
				{
					Anti_Bruteforce_Pending_Switch = 1;

					// Resolver_On_Shot: the update that comes with this event shows his real aim angles

					if (Shooter_Number > 0 && Shooter_Number < 65)
					{
						Players_Data[Shooter_Number].Fire_Real_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;
                        void* shooter = *(void**)((unsigned)607973860 + ((Shooter_Number - 4097) << 4));
                        if (shooter)
                        {
                            float eye[3]{};
                            using Eye_Type = void(__thiscall*)(void*, float*);
                            Eye_Type(604058320)(shooter, eye);
                            Incoming_Fire[Shooter_Number].Note(Players_Data[Shooter_Number].Fire_Real_Time,
                                Statistics_Anti_Aim_Lag(), eye, V7_Combat_Generation[Shooter_Number]);
                        }
					}
				}
			}
		}
	}
}


// The game event listener (Entry_Point.cpp, Event_Listener_Table). Game events are fired while the game reads
// packets: the time in Event_Processor_Handle is counted in the packet reading split (Statistics.hpp).

void __stdcall Event_Processor(void* Event)
{
	double Hook_Start = Packet_Read_Hook_Start();

	Event_Processor_Handle(Event);

	Packet_Read_Hook_End(Hook_Start, &Packet_Read_Events);
}
