// Prediction check: where a target really was when my predicted shot ran on the server. At the shot (Copy_Command.hpp)
// the predicted feet, the number of his packets the prediction counted and the server time of my command (my tickbase)
// are kept; his packets are then followed until one is newer than that time. The last one before it is where the server
// had him, so the log tells a wrong packet count (timing) from a wrong spot with the right count (path).

struct Prediction_Check_Structure
{
	__int8 Active;

	float Fire_Real_Time;

	float Shot_Server_Time;

	float Base_Simulation_Time;

	float Last_Simulation_Time;

	float Last_Origin[3];

	float Predicted[3];

	float Direction[2];

	float Speed;
	float Applied_Correction;

	float Cycle;

	__int32 Predicted_Packets;

	__int32 Packets;

	// My bullet (eye and unit direction) and the head height above his feet it was aimed at

	float Eye[3];

	float Ray[3];

	float Aimed_Height;

	// v7.6.33: the shot's serial and the arrival shift the model applied (Arrival_Calibration.hpp)

	__int32 Serial;

	__int32 Arrival_Shift;
};

Prediction_Check_Structure Prediction_Checks[65];

// v7.6.33: every forecast shot's packet count, graded for the arrival shift (Arrival_Calibration.hpp)

Arrival_Grader Arrival_Graders[65];

void Prediction_Check_Reset(int Number)
{
	if (Number > 0 && Number < 65)
	{
		Prediction_Checks[Number].Active = 0;

		Arrival_Graders[Number].Reset();
	}
}

__int32 Prediction_Check_Count;

__int32 Prediction_Check_Packets_Right;

double Prediction_Check_Error_Sum;

// Returns 1 when this shot started a new check (0: another check at him is still open, or no valid target)

__int8 Prediction_Check_Add(__int32 Target, float Base_Simulation_Time, const float* Base_Origin, const float* Predicted, const float* Velocity, __int32 Predicted_Packets, float Cycle, float Shot_Server_Time, float Real_Time, const float* Eye, const float* Direction, float Aimed_Height, float Applied_Correction, __int32 Serial)
{
	if (Target <= 0 || Target >= 65)
	{
		return 0;
	}

	Prediction_Check_Structure* Check = &Prediction_Checks[Target];

	// One at a time per target: the first shot of a burst (the next ones are on the same packets)

	if (Check->Active == 1 && Real_Time - Check->Fire_Real_Time < 1.5f && Real_Time >= Check->Fire_Real_Time)
	{
		return 0;
	}

	float Speed = __builtin_hypotf(Velocity[0], Velocity[1]);

	Check->Active = 1;

	Check->Fire_Real_Time = Real_Time;

	Check->Shot_Server_Time = Shot_Server_Time;

	Check->Base_Simulation_Time = Base_Simulation_Time;

	Check->Last_Simulation_Time = Base_Simulation_Time;

	Byte_Manager::Copy_Bytes(1, Check->Last_Origin, sizeof(Check->Last_Origin), (void*)Base_Origin);

	Byte_Manager::Copy_Bytes(1, Check->Predicted, sizeof(Check->Predicted), (void*)Predicted);

	Check->Direction[0] = Speed > 1.f ? Velocity[0] / Speed : 1.f;

	Check->Direction[1] = Speed > 1.f ? Velocity[1] / Speed : 0.f;

	Check->Speed = Speed;
	Check->Applied_Correction = Applied_Correction;

	Check->Cycle = Cycle;

	Check->Predicted_Packets = Predicted_Packets;

	Check->Packets = 0;

	float Length = __builtin_sqrtf(Direction[0] * Direction[0] + Direction[1] * Direction[1] + Direction[2] * Direction[2]);

	for (__int32 Axis = 0; Axis != 3; Axis += 1)
	{
		Check->Eye[Axis] = Eye[Axis];

		Check->Ray[Axis] = Length > 0.f ? Direction[Axis] / Length : 0.f;
	}

	Check->Aimed_Height = Aimed_Height;

	Check->Serial = Serial;

	Check->Arrival_Shift = 0;

	return 1;
}

// Prediction_Poses.hpp (included after the lag records): forecast learning's hit groups at his true position

int Forecast_Truth_Groups(int number, unsigned serial, const float* eye, const float* ray, const float* feet, signed char* groups);

// Each accepted update of a player (below): a packet newer than the shot's server time ends the check

void Prediction_Check_On_Update(__int32 Number, float Simulation_Time, const float* Origin, __int8 Moved, float Real_Time)
{
	if (Number <= 0 || Number >= 65)
	{
		return;
	}

	// v7.6.33: grade every pending forecast shot at him for the arrival shift, then the logged check below
	Arrival_Graders[Number].On_Update(Simulation_Time, Real_Time, Players_Data[Number].Prediction_Arrival_Calibration);

	Prediction_Check_Structure* Check = &Prediction_Checks[Number];

	if (Check->Active == 0)
	{
		return;
	}

	if (Real_Time - Check->Fire_Real_Time > 1.5f || Real_Time < Check->Fire_Real_Time)
	{
		Check->Active = 0;

		return;
	}

	if (Simulation_Time <= Check->Last_Simulation_Time)
	{
		return;
	}

	if (Simulation_Time <= Check->Shot_Server_Time + 0.0005f)
	{
		// The renewal model counts accepted updates, including a packet which
		// leaves him stationary. Grade the same quantity that it predicts.
		Check->Packets += 1;

		Check->Last_Simulation_Time = Simulation_Time;

		Byte_Manager::Copy_Bytes(1, Check->Last_Origin, sizeof(Check->Last_Origin), (void*)Origin);

		return;
	}

	Check->Active = 0;

	float Error[3] = { Check->Last_Origin[0] - Check->Predicted[0], Check->Last_Origin[1] - Check->Predicted[1], Check->Last_Origin[2] - Check->Predicted[2] };

	float Along = Error[0] * Check->Direction[0] + Error[1] * Check->Direction[1];

	float Side = Error[1] * Check->Direction[0] - Error[0] * Check->Direction[1];

	float Size = __builtin_sqrtf(Error[0] * Error[0] + Error[1] * Error[1] + Error[2] * Error[2]);

    // v7.6.38: the forecast learner is graded with the hit groups at his true feet (Last_Origin: his last packet
    // before the shot ran), so a registered forecast contact teaches his yaw however far off the path was
    auto& forecast_learner = Forecast_Learners[Number];
    forecast_learner.Bind(V7_Model_Epoch[Number], Bruteforce_Angles_Revision);
    if (forecast_learner.Waiting((unsigned)Check->Serial) != nullptr) {
        signed char Truth_Groups[8];
        const int Truth_Count = Forecast_Truth_Groups(Number, (unsigned)Check->Serial, Check->Eye, Check->Ray, Check->Last_Origin, Truth_Groups);
        const bool Learned = forecast_learner.Grade((unsigned)Check->Serial, Truth_Groups, Truth_Count, Real_Time);
        Statistics_Log("FORECAST GRADE -> #%d serial %d | %s | true-position groups %d %d %d %d %d %d %d %d | feet %.0f units off",
            Number, Check->Serial, Truth_Count > 0 ? "record kept" : "record gone or rebuilt, abstained",
            Truth_Groups[0], Truth_Groups[1], Truth_Groups[2], Truth_Groups[3],
            Truth_Groups[4], Truth_Groups[5], Truth_Groups[6], Truth_Groups[7], Size);
        if (Learned) {
            Statistics_Log("FORECAST LEARN -> #%d serial %d | differential contact at his true position", Number, Check->Serial);
        }
    }

	Prediction_Check_Count += 1;

	Prediction_Check_Packets_Right += Check->Packets == Check->Predicted_Packets;

	Prediction_Check_Error_Sum += Size;

	Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

	// A different packet count changes the selected position. It is not a
	// clean measurement of a small bias along the reconstructed path.
	if (Check->Packets == Check->Predicted_Packets && Check->Predicted_Packets < 8)
		Players_Data[Number].Prediction_Lead_Calibration.Observe(Along, Side, Check->Speed,
			Global_Variables->Interval_Per_Tick, Check->Applied_Correction);

	const Arrival_Calibration& Arrival = Players_Data[Number].Prediction_Arrival_Calibration;

	// Where my bullet passed his real spot: the point of the ray closest (across) to the vertical line through his real
	// feet, how far from that line and how high above his feet, next to the head height it was aimed at. Hits give the
	// real head and chest heights on the server, so a head point that sits too low shows here.

	float Horizontal = Check->Ray[0] * Check->Ray[0] + Check->Ray[1] * Check->Ray[1];

	float Along_Ray = Horizontal > 0.0001f ? ((Check->Last_Origin[0] - Check->Eye[0]) * Check->Ray[0] + (Check->Last_Origin[1] - Check->Eye[1]) * Check->Ray[1]) / Horizontal : 0.f;

	float Passed[3] = { Check->Eye[0] + Check->Ray[0] * Along_Ray, Check->Eye[1] + Check->Ray[1] * Along_Ray, Check->Eye[2] + Check->Ray[2] * Along_Ray };

	float Bullet_Miss = __builtin_hypotf(Passed[0] - Check->Last_Origin[0], Passed[1] - Check->Last_Origin[1]);

	float Bullet_Height = Passed[2] - Check->Last_Origin[2];

	Statistics_Log("PREDICT CHECK -> #%d | his packets before my shot ran: predicted %d, real %d | his feet were %.0f units off (along his motion %+.0f, sideways %+.0f, up %+.0f) | my shot ran %.0f ms after his last packet before it, %.0f ms before the next | bullet passed %.0f units from his real spot, %.0f above his feet (aimed at %.0f) | lead calibration %+.2f ticks (%d samples, error %.2f) | so far %d checks, packet count right %d, mean error %.0f | serial %d | arrival shift %+d, next %+d (%d graded shots, log-score lead %.1f)",
		Number, Check->Predicted_Packets, Check->Packets, Size, Along, Side, Error[2], (Check->Shot_Server_Time - Check->Last_Simulation_Time) * 1000.f, (Simulation_Time - Check->Shot_Server_Time) * 1000.f, Bullet_Miss, Bullet_Height, Check->Aimed_Height, Players_Data[Number].Prediction_Lead_Calibration.Applied_Ticks(), Players_Data[Number].Prediction_Lead_Calibration.Samples, Players_Data[Number].Prediction_Lead_Calibration.Error_Ticks, Prediction_Check_Count, Prediction_Check_Packets_Right, (float)(Prediction_Check_Error_Sum / Prediction_Check_Count), Check->Serial, Check->Arrival_Shift, Arrival.Shift(), Arrival.Checks, Arrival.Margin());
}

void* Original_Post_Data_Update_Caller;

void __thiscall Redirected_Post_Data_Update(void* Entity, void* Unknown_Parameter)
{
	// This hook gets the networkable (player + 8): index +72 and origin +660 are player +80 and +668. The simulation
	// time is player +104 (what Copy_Command reads), so here it is +96, and the old simulation time +100. The original
	// +104 / +108 read player +112 / +116; since the sixteenth round that value was the tick asked from the server
	// (log 18:25: "first record tick delta 200821", 0 valid records). Found in the "Seg legend GPT" copy.

	// Players_Data has 65 entries (0 unused, 1-64 players): any other index would write past it into other globals
	// and corrupt them silently, so such an update is passed on to the game untouched

	double Hook_Start = Packet_Read_Hook_Start();

	__int32 Entity_Number = *(__int32*)((unsigned __int32)Entity + 72);

	// Resolver motion/history is never used for our own player. Local updates
	// are frequent and already have their separate native prediction path.
	if (Entity_Number > 0 && Entity_Number < 65
		&& (unsigned int)Entity != (unsigned int)*(void**)607867332 + 8
		&& *(float*)((unsigned __int32)Entity + 96) != *(float*)((unsigned __int32)Entity + 100))
	{
		Player_Data_Structure* Player_Data = &Players_Data[Entity_Number];

		Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

		float* Origin = (float*)((unsigned __int32)Entity + 660);

		float Simulation_Time = *(float*)((unsigned __int32)Entity + 96);

		// Everything is measured against the last update accepted here (Update_Origin, Update_Real_Time), not against the
		// entity's own "previous" fields. Log, fifteenth round: his simulation time also changes on updates that carry no
		// new position while he is choking. Those came out as "moved 0 units, choke 0, fresh record", so a moving, choking
		// enemy looked like a standing one, and 95 shots at such "records" (tick delta 0 and up) hit once.

		__int8 First = Player_Data->Updated == 0;

		float Real_Ticks_Exact = (Global_Variables->Real_Time - Player_Data->Update_Real_Time) / Global_Variables->Interval_Per_Tick;

		if (Real_Ticks_Exact < 0.f || Real_Ticks_Exact > 32.f)
		{
			// Not sent to me for a while (or a new map): nothing to measure against

			First = 1;
		}

		float Delta[3] = { 0.f, 0.f, 0.f };

		if (First == 0)
		{
			Delta[0] = Origin[0] - Player_Data->Update_Origin[0];

			Delta[1] = Origin[1] - Player_Data->Update_Origin[1];

			Delta[2] = Origin[2] - Player_Data->Update_Origin[2];
		}

		float Update_Distance_Squared = Delta[0] * Delta[0] + Delta[1] * Delta[1] + Delta[2] * Delta[2];

		__int8 Moved = Update_Distance_Squared > 0.01f;

		// Ticks since the last accepted update, from his simulation time: the server advances it by exactly the commands
		// it ran for him (choked + 1), whatever my frame rate or the network jitter. Rounds 14 and 16 moved to my own
		// clock because the simulation time "always showed choke 0" and "changed without a new position", but both
		// were read from the wrong field (+104 / +108, fixed in round 18). My clock moves once per frame: several
		// snapshots in one frame (the 11-13 fps sessions) gave Ticks 1 with several ticks of movement, so too high a
		// velocity. The clock is now only the fallback when the simulation time gives nothing sane.

		__int32 Simulation_Ticks = 0;

		if (First == 0)
		{
			Simulation_Ticks = (__int32)((Simulation_Time - Player_Data->Update_Simulation_Time) / Global_Variables->Interval_Per_Tick + 0.5f);

			if (Simulation_Ticks < 1 || Simulation_Ticks > 32)
			{
				Simulation_Ticks = 0;
			}
		}

		// Same position as the last accepted update. With a sane simulation-time step the server really ran his
		// commands and he really stood: accept it. Only on the clock fallback keep the old guard (he moved less than
		// 0.3 s ago: his next position just hasn't arrived).

		__int8 Accept = 1;

		if (First == 0)
		{
			if (Moved == 0)
			{
				if (Simulation_Ticks == 0)
				{
					if (Player_Data->Update_Distance > 0.f)
					{
						if (Global_Variables->Real_Time - Player_Data->Move_Real_Time < 0.3f)
						{
							Accept = 0;
						}
					}
				}
			}
		}

		if (Accept == 1)
		{
			Player_Data->Simulated = 1;

			// Ticks since the last accepted update: the simulation time (above), my clock if it gave nothing sane

			__int32 Clock_Ticks = max(1, (__int32)(Real_Ticks_Exact + 0.5f));

			__int32 Ticks = Simulation_Ticks != 0 ? Simulation_Ticks : Clock_Ticks;

			if (First == 1)
			{
				Ticks = 1;
			}

			Ticks = max(1, Ticks);

			// For the log: how often the clock would have agreed (within a tick) and how often the fallback ran

			if (First == 0)
			{
				static __int32 Choke_Source_Updates;

				static __int32 Choke_Source_Agree;

				static __int32 Choke_Source_Fallback;

				Choke_Source_Updates += 1;

				Choke_Source_Fallback += Simulation_Ticks == 0;

				Choke_Source_Agree += Simulation_Ticks != 0 && __builtin_abs(Simulation_Ticks - Clock_Ticks) <= 1;

				if (Choke_Source_Updates == 2000)
				{
					Statistics_Log("CHOKE SOURCE -> 2000 enemy updates: simulation time used %d, clock fallback %d; the clock agreed within a tick on %d of the simulation-time ones", Choke_Source_Updates - Choke_Source_Fallback, Choke_Source_Fallback, Choke_Source_Agree);

					Choke_Source_Updates = 0;

					Choke_Source_Agree = 0;

					Choke_Source_Fallback = 0;
				}
			}

			Player_Data->Choked_Ticks = Ticks - 1;

			Player_Data->Update_Distance = __builtin_sqrtf(Update_Distance_Squared);

			float Update_Time = Ticks * Global_Variables->Interval_Per_Tick;

			float New_Velocity[3] = { Delta[0] / Update_Time, Delta[1] / Update_Time, Delta[2] / Update_Time };

			float Horizontal_Speed = __builtin_hypotf(New_Velocity[0], New_Velocity[1]);

			__int32 Flags = *(__int32*)((unsigned __int32)Entity + 684);
			bool Was_Airborne = Player_Data->Movement_Context == 2;

			Player_Data->Movement_Context = (Flags & 1) == 0 ? 2 : (Horizontal_Speed >= 20.f ? 1 : 0);
			Player_Data->Prediction_Ducked = (Flags & 2) != 0;
            // Entity is the networkable (player + 8), hence eye yaw is +4120 here.
            Resolver_Observe_Yaw(*(float*)((unsigned int)Entity + 4120), First != 0,
                Player_Data->Observed_Yaw, Player_Data->Previous_Yaw_Delta,
                Player_Data->Yaw_State, Player_Data->Yaw_Observations);

			if (First == 1 || Player_Data->Velocity_Samples == 0)
			{
				Byte_Manager::Copy_Bytes(1, Player_Data->Previous_Update_Velocity, sizeof(Player_Data->Previous_Update_Velocity), New_Velocity);
				Player_Data->Velocity_Similarity = 1.f;
				Player_Data->Velocity_Samples = 1;

				Player_Data->Turn_Rate = 0.f;

				Player_Data->Previous_Turn_Rate = 0.f;
			}
			else
			{
				Byte_Manager::Copy_Bytes(1, Player_Data->Previous_Update_Velocity, sizeof(Player_Data->Previous_Update_Velocity), Player_Data->Update_Velocity);
				Player_Data->Velocity_Similarity = Boost_Combat_Policy::Velocity_Similarity(Player_Data->Previous_Update_Velocity, New_Velocity);
				Player_Data->Velocity_Samples = min(Player_Data->Velocity_Samples + 1, 1000000);

				// Turn of his velocity: the two average velocities belong to the middles of their updates, half of
				// each update apart (twenty-third round, for leading a strafer along his arc)

				Player_Data->Previous_Turn_Rate = Player_Data->Turn_Rate;

				Player_Data->Turn_Rate = Boost_Combat_Policy::Turn_Rate(Player_Data->Previous_Update_Velocity, New_Velocity, (Player_Data->Update_Cycle_Time + Update_Time) * 0.5f);
			}

			// Reset the displacement window when motion changes sharply. Never blend
			// a stopped or reversed update with the old movement direction.
			float Previous_Speed = __builtin_hypotf(Player_Data->Update_Velocity[0], Player_Data->Update_Velocity[1]);
			if (First == 1 || Simulation_Ticks == 0 || Horizontal_Speed < 100.f ||
				Player_Data->Velocity_Similarity < 0.70f || Was_Airborne != ((Flags & 1) == 0))
				Player_Data->Prediction_Motion_Arc.Reset();
			if (Simulation_Ticks != 0 && Horizontal_Speed >= 100.f)
				Player_Data->Prediction_Motion_Arc.Add(Origin, Simulation_Time);
			if (First == 1 || Player_Data->Velocity_Samples <= 1 || Simulation_Ticks == 0 ||
				Horizontal_Speed < 20.f || Previous_Speed < 20.f ||
				Player_Data->Velocity_Similarity < 0.95f ||
				Horizontal_Speed < Previous_Speed * 0.5f || Horizontal_Speed > Previous_Speed * 2.f)
			{
				Player_Data->Prediction_Motion_Window.Reset();
			}
			if (Simulation_Ticks != 0)
				Player_Data->Prediction_Motion_Window.Add(Origin, Simulation_Time);

			Player_Data->Prediction_Turn_Rate = Player_Data->Turn_Rate;

			// Velocity headings describe the middle of their accepted simulation interval.
			// Use simulation time so packet arrival jitter does not distort angular speed.
			if (First == 1 || Player_Data->Velocity_Samples <= 1 || Simulation_Ticks == 0 ||
				Horizontal_Speed < 100.f || Previous_Speed < 100.f ||
				Player_Data->Velocity_Similarity < 0.70f)
			{
				Player_Data->Movement_Heading.Reset();
			}
			if (First == 0 && Simulation_Ticks != 0 && Horizontal_Speed >= 100.f)
			{
				float Heading = __builtin_atan2f(New_Velocity[1], New_Velocity[0]) * 57.29578f;
				Player_Data->Movement_Heading.Update(Heading, Simulation_Time - Update_Time * 0.5f);
				float Filtered_Turn = Player_Data->Movement_Heading.Speed / 57.29578f;
				// Require agreement with the two raw turns before extending an arc.
				if (Player_Data->Movement_Heading.Samples >= 3 &&
					Filtered_Turn * Player_Data->Turn_Rate > 0.f &&
					Player_Data->Turn_Rate * Player_Data->Previous_Turn_Rate > 0.f)
				{
					Player_Data->Prediction_Turn_Rate = Filtered_Turn;
				}
			}

			Player_Data->Update_Cycle_Time = Update_Time;

			// Extrapolate_Mode 2: every group length the server's simulation time shows (not the clock fallback)

			if (First == 0 && Simulation_Ticks != 0 && Ticks <= 24)
			{
				// Longer gaps may include loss or clock discontinuities. Do not
				// turn a 25-32 tick observation into a fictitious 24-tick group.
				Player_Data->Cycle_History[Player_Data->Cycle_History_Count % 32] = (unsigned __int8)Ticks;

				Player_Data->Cycle_History_Count = min(Player_Data->Cycle_History_Count + 1, 1000000);
			}

			// His packet cycle (twenty-third round). Updates that choked 2 or more are his rhythm; the 1-2 command
			// packets he sends when he shoots are left out. Mean and mean absolute deviation, a quarter per update.

			if (Moved == 1 && Simulation_Ticks != 0 && Ticks >= 3 && Ticks <= 24)
			{
				if (Player_Data->Cycle_Samples == 0)
				{
					Player_Data->Cycle_Mean_Ticks = (float)Ticks;

					Player_Data->Cycle_Deviation_Ticks = 1.f;
				}
				else
				{
					float Deviation = __builtin_fabsf(Ticks - Player_Data->Cycle_Mean_Ticks);

					Player_Data->Cycle_Mean_Ticks += 0.25f * (Ticks - Player_Data->Cycle_Mean_Ticks);

					Player_Data->Cycle_Deviation_Ticks += 0.25f * (Deviation - Player_Data->Cycle_Deviation_Ticks);
				}

				Player_Data->Cycle_Samples = min(Player_Data->Cycle_Samples + 1, 1000000);
			}

			// His longest cycle within the last 2 s (at most 24 ticks: a longer gap is loss, not choke)

			if (Moved == 1)
			{
				if (Ticks >= Player_Data->Cycle_Maximum_Ticks || Global_Variables->Real_Time - Player_Data->Cycle_Maximum_Real_Time > 2.f || Global_Variables->Real_Time < Player_Data->Cycle_Maximum_Real_Time)
				{
					Player_Data->Cycle_Maximum_Ticks = min(Ticks, 24);

					Player_Data->Cycle_Maximum_Real_Time = Global_Variables->Real_Time;
				}
			}

			Byte_Manager::Copy_Bytes(1, Player_Data->Update_Velocity, sizeof(Player_Data->Update_Velocity), New_Velocity);

			Player_Data->Update_Real_Time = Global_Variables->Real_Time;

			if (Moved == 1)
			{
				Player_Data->Move_Real_Time = Global_Variables->Real_Time;
			}

			Player_Data->Update_Origin[0] = Origin[0];

			Player_Data->Update_Origin[1] = Origin[1];

			Player_Data->Update_Origin[2] = Origin[2];

			Player_Data->Update_Simulation_Time = Simulation_Time;

			Player_Data->Updated = 1;

			Prediction_Check_On_Update(Entity_Number, Simulation_Time, Origin, Moved, Global_Variables->Real_Time);

			// Will_Break: this update can't be shot at as a record.
			// - It moved him over 64 units: the server won't move him back across it.
			// - Or it is a short one (up to 3 ticks) from a player who broke lag compensation within the last second and
			//   is still fast enough to do it again within one of his cycles. He sends two commands in a row when he
			//   shoots, then chokes again until he is 64 units away, and the server refuses to go back past that jump,
			//   which comes long before my shot does. Log 20:17 (reed, sexregation): record shots after such updates
			//   (4+ units per tick, choke 0-2) hit 2 of 51; standing, slow and long-cycle updates hit 27 of 76.
			// Such a target is left to Extrapolate.

			Player_Data->Will_Break = 0;

			if (Update_Distance_Squared > 4096.f)
			{
				Player_Data->Will_Break = 1;

				Player_Data->Record_Break_Pending = 1;

				Player_Data->Break_Real_Time = Global_Variables->Real_Time;

				Player_Data->Break_Ticks = Ticks;
			}
			else
			{
				// Twenty-third round: any update (not only 1-3 ticks), against his longest cycle of the last 2 s as
				// well as the last break's. Log 23:01-23:51: records of enemies moving 4+ units per tick hit the head
				// 1 of 44 times (choke 0-2: 1 of 37, choke 3+: 0 of 7); whole log 6 of 465. Slower ones: 28 of 124.

				__int32 Capacity = Player_Data->Cycle_Maximum_Ticks;

				if (Player_Data->Break_Ticks != 0)
				{
					float Break_Age = Global_Variables->Real_Time - Player_Data->Break_Real_Time;

					if (Break_Age >= 0.f && Break_Age < 1.f)
					{
						Capacity = max(Capacity, Player_Data->Break_Ticks);
					}
				}

				Player_Data->Will_Break = Boost_Combat_Policy::Will_Break_Fast(Player_Data->Update_Distance, Ticks, Capacity);
			}

			if (Interface_Target_On_Simulation.Integer >= 2)
			{
				if (Player_Data->Will_Break == 1)
				{
					Player_Data->Simulated = 0;
				}
			}

			// Path_Log.hpp: his raw update, kept in memory, written only around my extrapolated shots at him

			Path_Log_Update(Entity_Number, Simulation_Time, Global_Variables->Real_Time, Ticks, Origin, (__int8)((Flags & 1) != 0), Player_Data->Will_Break);
		}
	}

	// One entity update read (Statistics.hpp, packet reading split); the original below is the game's part

	Packet_Read_Hook_End(Hook_Start, &Packet_Read_Entity_Updates);

	(decltype(&Redirected_Post_Data_Update)(Original_Post_Data_Update_Caller))(Entity, Unknown_Parameter);
}
