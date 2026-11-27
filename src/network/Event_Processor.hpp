#include "../anti_aim/Defense_Game.hpp"

extern __int8 Circle_Strafe_Was_Down;
float Shot_Time;
void Prediction_Check_Reset(int Number);
void Bhop_Strafe_Reset();
void Anti_Aim_Reset_Patterns();

void Lag_Records_Reset_Player(int Number);
void Event_Reset_Incoming_Shot(int Number);

void Event_Reset_Connection(int Number)
{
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
	Bruteforce_Reset_Player_History(Number);
    ++V7_Model_Epoch[Number]; V7_Model_Headers[Number] = V7_Model_Sets[Number] = 0;
    Adaptive_Pattern_Learner.Reset_Enemy(Number);
    Adaptive_Defense_Learner.Reset_Enemy(Number);
    Adaptive_Exposure_Learner.Reset_Enemy(Number);
    if (Combat_Threat.Target == Number) Combat_Threat = {};
    Defense_Side_Results.Reset_Enemy(Number);
    Event_Reset_Incoming_Shot(Number);
	auto Priority = Players_Data[Number].Priority;
	Players_Data[Number] = {};
	Players_Data[Number].Priority = Priority;
	Players_Data[Number].Tolerance = Interface_Bruteforce_Tolerance.Integer;
	Weapon_Aim_Results.Reset_Player(Number);
	Combat_Waits[Number].Reset();
	Prediction_Check_Reset(Number);
	Lag_Records_Reset_Player(Number);
	Path_Log_Reset(Number);
	if (Recent_Player_Data_Number == Number) Recent_Player_Data_Number = 0;
	Statistics_Log("OPPONENT RESET -> #%d connected: fresh resolver, pitch and motion history; discarded %d pending shots", Number, Removed);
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

			if (Elapsed_Us > Commentator_Sound_Maximum_Us)
			{
				InterlockedExchange(&Commentator_Sound_Maximum_Us, Elapsed_Us);
			}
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
    Anti_Aim_Pattern_Feedback Pattern_Feedback;
    Anti_Aim_Pattern_Feedback Profile_Feedback;
    Anti_Aim_Pattern_Feedback Exposure_Feedback;
};

Shot_At_Me_Structure Shots_At_Me[65];

Combat_Fire_Cadence Enemy_Fire_Cadence[65];

void Event_Reset_Incoming_Shot(int Number)
{
    if (Number > 0 && Number < 65) { Shots_At_Me[Number] = {}; Enemy_Fire_Cadence[Number] = {}; }
}

void Note_Shot_At_Me(__int32 Enemy, __int8 Hurt, float Distance, bool Head = false, int Damage = 0, bool Fatal = false)
{
    V7_Last_Incoming = (*(Global_Variables_Structure**)607726732)->Real_Time;
    if (Enemy <= 0 || Enemy >= 65) return;
    if (Hurt && Damage > 0) Combat_Threat.Observe(Enemy, V7_Last_Incoming);
	Shot_At_Me_Structure* Shot = &Shots_At_Me[Enemy];

	if (Shot->Pending == 0)
	{
		*Shot = {};
		Shot->Pending = 1;

		Shot->Hurt = 0;

		Shot->Distance = Distance;
        Shot->Feedback_Time = Statistics_Anti_Aim_Lag();
        Shot->Packet_Known = Defense_Packet_History.Find(Shot->Feedback_Time, Shot->Packet_Context, .25f);
        Shot->Side_Feedback.Capture(Defense_Packet_History, Shot->Feedback_Time);
        Shot->Pattern_Feedback.Capture(Defense_Packet_History, Shot->Feedback_Time);
        Shot->Profile_Feedback.Capture(Defense_Packet_History, Shot->Feedback_Time, 11);
        Shot->Exposure_Feedback.Capture_Exposure(Defense_Packet_History, Shot->Feedback_Time);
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

void Flush_Shots_At_Me()
{
	__int8 Any_Shot = 0;

	__int8 Any_Hurt = 0;

	__int32 Enemy = 1;

	Traverse_Shots_Label:
	{
		Shot_At_Me_Structure* Shot = &Shots_At_Me[Enemy];

		if (Shot->Pending == 1)
		{
			Shot->Pending = 0;
            const bool Body_Damage_Counts = Defense_Body_Damage_Counts(Headshot_Only_Active() != 0, Headshot_Only_Body_Kills, Shot->Damage);
            const bool Failed = Defense_Failed(Shot->Head, Shot->Fatal, Shot->Hurt != 0, Body_Damage_Counts);
            const float Risk = Failed ? 1.f : 0.f;
            Defense_Side_Results.Observe(Enemy, Shot->Side_Feedback, Shot->Head, Shot->Fatal,
                Body_Damage_Counts ? Shot->Damage : 0);
            Adaptive_Pattern_Learner.Observe(Enemy, Shot->Pattern_Feedback, Failed);
            Adaptive_Defense_Learner.Observe(Enemy, Shot->Profile_Feedback, Failed);
            Adaptive_Exposure_Learner.Observe(Enemy, Shot->Exposure_Feedback, Failed);
            // Book shot and outcome together on the context captured at the
            // first incoming event. A later pattern or choke change cannot
            // split the denominator and its result between different arms.
            if (Shot->Packet_Known)
            {
                const auto& Context = Shot->Packet_Context;
                if (Context.Anti_Aim && !Context.Firing && Context.Choked >= 3)
                {
                    Anti_Aim_Learn(Enemy, Shot->Feedback_Time, 1.f, Risk);
                    Break_Lag_Learn_Enemy(Enemy, Shot->Feedback_Time, Context.Speed, 1.f, Risk,
                        Context.Slow_Arm, Context.Fast_Arm);
                    if (Context.Send_Distance <= 64.f && Context.Pose_Arm >= 0)
                        Pose_Break_Learn(Shot->Feedback_Time, 1.f, Risk, Context.Pose_Arm);
                }
            }
            Statistics_Log("DEFENSE FEEDBACK -> #%d | historical packet %s | choked %d | firing %d | side mass negative %.2f positive %.2f unknown %.2f | pattern known %.2f | head %d fatal %d damage %d | body damage counts %d | exposure known %.2f",
                Enemy, Shot->Packet_Known ? "matched" : "unknown", Shot->Packet_Known ? Shot->Packet_Context.Choked : -1,
                Shot->Packet_Known ? Shot->Packet_Context.Firing : -1,
                Shot->Side_Feedback.Weight[0][0] + Shot->Side_Feedback.Weight[1][0] + Shot->Side_Feedback.Weight[2][0] + Shot->Side_Feedback.Weight[3][0],
                Shot->Side_Feedback.Weight[0][1] + Shot->Side_Feedback.Weight[1][1] + Shot->Side_Feedback.Weight[2][1] + Shot->Side_Feedback.Weight[3][1],
                1.f - Shot->Side_Feedback.Known, Shot->Pattern_Feedback.Known, Shot->Head, Shot->Fatal, Shot->Damage, Body_Damage_Counts, Shot->Exposure_Feedback.Known);
            Statistics_Log("DEFENSE PROFILE -> #%d | profile mass %.2f | historical family %d arm %d | animation estimate valid %d desired %.1f modeled %.1f | head %d fatal %d | guide %d planned choke %d",
                Enemy, Shot->Profile_Feedback.Known, Shot->Packet_Known ? Shot->Packet_Context.Pattern_Family : -1,
                Shot->Packet_Known ? Shot->Packet_Context.Pattern_Arm : -1,
                Shot->Packet_Known && Shot->Packet_Context.Animation_Valid,
                Shot->Packet_Context.Desired_Desync, Shot->Packet_Context.Modeled_Desync, Shot->Head, Shot->Fatal,
                Shot->Packet_Context.Animation_Guided, Shot->Packet_Context.Planned_Choke);
            const auto& Packet = Shot->Packet_Context;
            const float Yaw_Error = __builtin_remainderf(Packet.Modeled_Desync - Packet.Desired_Desync, 360.f);
            const float Known_Mass = Packet.Pattern_Family == 11 ? Shot->Profile_Feedback.Known : Shot->Pattern_Feedback.Known;
            const auto Explanation = Defense_Game::Explain(Shot->Hurt != 0, Shot->Head, Shot->Packet_Known,
                Packet.Firing, Packet.Animation_Valid, Yaw_Error, Known_Mass);
            Statistics_Log("DEFENSE DIAG -> #%d | %s | projected head %d radius %.1f | submitted yaw %.1f pitch %.2f | client yaw error %.1f | historical mass %.2f | authoritative head unavailable; attribution approximate",
                Enemy, Defense_Game::Name(Explanation), Packet.Estimated_Head_Valid, Packet.Estimated_Head_Radius,
                Packet.Sent_Yaw, Packet.Sent_Pitch, Yaw_Error, Known_Mass);

			Statistics_On_Shot_At_Me(Enemy, Shot->Hurt, Shot->Distance, Shot->Packet_Known ? &Shot->Packet_Context : nullptr);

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

		if (strcmp(Name, "player_connect") == 0)
		{
			int Number = Get_Integer_Type(537579136)(Event, (char*)"index", nullptr) + 1;
			if (Number > 0 && Number < 65 && Number != Local_Number) Event_Reset_Connection(Number);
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

						Victim_Data->Body_Damage_Life = 0;

						Victim_Data->Armor_Known = 0;

						Victim_Data->Helmet_Known = 0;

						Victim_Data->Velocity_Samples = 0;

						Victim_Data->Movement_Heading.Reset();
						Victim_Data->Prediction_Motion_Window.Reset();
						Victim_Data->Prediction_Motion_Arc.Reset();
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
                            Combat_Threat = {};
							for (auto& Wait : Combat_Waits) Wait.Reset();
							Break_Lag_History.Reset();
                            Defense_Packet_History.Reset();
                            Defense_Submissions.Reset();
                            Statistics_Have_Submitted_Origin = false;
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
				}
			}

			if (Name[7] == 's')
			{
				return;
			}

			__int32 Inflictor_Number = Identifier_To_Number_Type(537020000)((void*)540435380, Get_Integer_Type(537579136)(Event, (char*)"attacker", nullptr));
            const char* Damage_Weapon = "";
            void** Damage_Event_Table = *(void***)Event;
            if (Damage_Event_Table[1] == (void*)537579280 && Damage_Event_Table[6] == (void*)537579136) {
                using Damage_String_Type = const char*(__thiscall*)(void*,const char*,const char*);
                Damage_Weapon = Damage_String_Type(Damage_Event_Table[8])(Event,"weapon","");
            }
            const bool Aim_Damage = Defense_Game::Aim_Damage(Damage_Weapon,
                Name[7] == 'h' ? Get_Integer_Type(537579136)(Event,(char*)"hitgroup",nullptr) : -1);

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

						// v7.6.33: which weapons kill without a headshot here (evidence only; Headshot_Only 1 stays forced)
						Statistics_Log("BODY KILL -> #%d by #%d with %s, no headshot | %d such kills on this server | Headshot_Only %d%s",
							Victim_Number, Inflictor_Number, Weapon, Headshot_Only_Body_Kills, Interface_Headshot_Only.Integer,
							Interface_Headshot_Only.Integer == 1 ? ": forced head-only, unchanged" : "");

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
                            if (!Aim_Damage) {
                                V7_Last_Incoming = (*(Global_Variables_Structure**)607726732)->Real_Time;
                                Combat_Threat.Observe(Inflictor_Number,V7_Last_Incoming);
                                Statistics_Log("DEFENSE DAMAGE EXCLUDED -> #%d | weapon %s group %d health damage %d | non-ballistic/generic damage logged without gun-AA attribution",
                                    Inflictor_Number,Damage_Weapon ? Damage_Weapon : "unknown",
                                    Get_Integer_Type(537579136)(Event,(char*)"hitgroup",nullptr),
                                    Get_Integer_Type(537579136)(Event,(char*)"dmg_health",nullptr));
                            }

							if (Inflictor_Number > 0)
							{
								if (Inflictor_Number < 65 && Aim_Damage)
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
                            if (Inflictor_Number > 0 && Inflictor_Number < 65 && Aim_Damage && Shots_At_Me[Inflictor_Number].Pending)
                                Note_Shot_At_Me(Inflictor_Number, 1, 0.f,
                                    Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr) != 0, 0, true);
							Flush_Shots_At_Me();

							Statistics_On_Killed_By(Inflictor_Number, Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr));

							Player_Data_Structure* Player_Data = &Players_Data[Inflictor_Number];

							Player_Data->Memory_Tolerance = 0;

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
							}
							else
							{
								Credited_Shot = Statistics_On_Local_Kill(Victim_Number);

								Hit_Marker_Kill(Victim_Number);

								Players_Data[Victim_Number].Head_Misses = 0;
							}

							// The shot these events were credited to (Statistics_On_Local_Hurt / Kill above, by the bullet's ray):
							// with several shots in flight it isn't the last one, and its angle is the one that hit

                            // Historical results still train their own tables in Statistics_Finalize_Shot.
                            // Only a confirmed head hit from the current state may change the live angle;
                            // intersection/body damage and no-choke hints do not prove a resolver hypothesis.
                            if (Credited_Shot != nullptr && Victim_Number > 0 && Victim_Number < 65
                                && Credited_Shot->Body == 0 && Credited_Shot->Has_Angle == 1
                                && Credited_Shot->Head == 1 && Credited_Shot->Damage > 0
                                && Credited_Shot->Ambiguous == 0 && Credited_Shot->Override == 0
                                && Credited_Shot->Resolver_Revision == Bruteforce_Angles_Revision
                                && Credited_Shot->Model_Epoch == V7_Model_Epoch[Victim_Number])
                            {
                                auto* Player_Data = &Players_Data[Victim_Number];
                                const int Shot_Context = Boost_Combat_Policy::Resolver_Context(
                                    Credited_Shot->Target_Choked_Ticks, Credited_Shot->Target_Pitch,
                                    Credited_Shot->Target_Movement_Context);
                                const int Current_Context = Boost_Combat_Policy::Resolver_Context(
                                    Player_Data->Choked_Ticks, Player_Data->Network_Pitch, Player_Data->Movement_Context);
                                const float Current_Pitch = Pitch_Arm_Candidate(Player_Data->Network_Pitch, Pitch_Arm_Current(Player_Data));
                                if (Combat_Resolver_Context_Matches(Shot_Context, Current_Context,
                                        Credited_Shot->Target_Yaw_State, Player_Data->Yaw_State)
                                    && Resolver_Pose_Evidence::Same_Pose(Credited_Shot->Target_Pitch_Used, Current_Pitch)
                                    && Combat_Resolver_Sequences[Victim_Number].Promote((unsigned int)Credited_Shot->Serial,
                                        Credited_Shot->Model_Epoch, Credited_Shot->Resolver_Revision))
                                {
                                    if (Name[7] == 'h')
                                    {
                                        if (Player_Data->Memory_Tolerance == 0)
                                        {
                                            if (Credited_Shot->Angle_Index >= 0 && Credited_Shot->Angle_Index < Bruteforce_Angles_Count)
                                                Player_Data->Shots_Fired = Credited_Shot->Angle_Index;
                                            Player_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
                                        }
                                    }
                                    else if (Interface_Bruteforce_Memory_Tolerance.Integer != 0)
                                    {
                                        Player_Data->Tolerance = 0;
                                        Player_Data->Memorized_Y = Credited_Shot->Angle;
                                        Player_Data->Memory_Tolerance = Interface_Bruteforce_Memory_Tolerance.Integer;
                                        Player_Data->Memorized_Yaw_State = Credited_Shot->Target_Yaw_State;
                                        Player_Data->Memorized_Context = Shot_Context;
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

						float Distance = Anti_Bruteforce_Bullet_Distance((*(Global_Variables_Structure**)607726732)->Real_Time, Shooter_Eye, Impact);

						if (Distance <= Interface_Anti_Bruteforce_Distance.Floating_Point)
						{
							Note_Shot_At_Me(Shooter_Number, 0, Distance);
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
				if (Is_Enemy(Shooter_Number) == 1 && strcmp(Name, "weapon_fire") == 0)
				{
					Anti_Bruteforce_Pending_Switch = 1;

					// Resolver_On_Shot: the update that comes with this event shows his real aim angles

					if (Shooter_Number > 0 && Shooter_Number < 65)
					{
                        const float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;
                        const float Previous = Players_Data[Shooter_Number].Fire_Real_Time;
                        const bool Has_Previous = Previous > 0.f && Now >= Previous;
                        const float Gap = Has_Previous ? (Now - Previous) * 1000.f : -1.f;
                        // v7.6.24: one summary per enemy per 10 s (Combat_Fire_Cadence); v7.6.23 wrote a line per
                        // shot, 275 lines in an 8-minute session against 35 shots at me.
                        auto& Cadence = Enemy_Fire_Cadence[Shooter_Number];
                        Cadence.Observe(Gap);
                        if (Cadence.Due(Now))
                        {
                            const char* Weapon_Name = "unknown";
                            void** Table = *(void***)Event;
                            if (Table[1] == (void*)537579280 && Table[6] == (void*)537579136)
                            {
                                using Get_String = const char*(__thiscall*)(void*, const char*, const char*);
                                const char* Read_Name = Get_String(Table[8])(Event, "weapon", "unknown");
                                if (Read_Name) Weapon_Name = Read_Name;
                            }
                            Statistics_Log("ENEMY FIRE CADENCE -> #%d | weapon %s | %d fire events: %d separate arrivals (min gap %.0f ms, mean %.0f ms), %d batched, %d first/reset | arrival timing is not server shot timing",
                                Shooter_Number, Weapon_Name, Cadence.Events, Cadence.Spaced, Cadence.Gap_Min, Cadence.Mean(),
                                Cadence.Batched, Cadence.First);
                            Cadence.Logged(Now);
                        }
                        Players_Data[Shooter_Number].Fire_Real_Time = Now;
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
