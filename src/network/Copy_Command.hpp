#include <intrin.h>

#include "../prediction/Prediction_Timing.hpp"

#include "../anti_aim/Fakelag.hpp"

struct Command_Structure
{
	__int8 Additional_Bytes_1[4];

	__int32 Command_Number;

	__int32 Tick_Number;

	float Angles[3];

	float Move[3];

	__int32 Buttons;

	__int8 Additional_Bytes_2[1];

	__int32 Select;

	__int8 Additional_Bytes_3[4];

	__int32 Random_Seed;
};

Player_Data_Structure Previous_Recent_Player_Data;

// When I last fired (Real_Time), for the crosshair flash (Draw_Crosshair.hpp)

float Crosshair_Shot_Time;

#include "../core/V7_Features.hpp"
#include "../aim/V7_Spread.hpp"
#include "../aim/Aimbot.hpp"

void* Original_Copy_Command_Caller;

void __thiscall Redirected_Copy_Command(void* Unknown_Parameter, Command_Structure* Command)
{
    Combat_Bones_Begin_Command();
    const auto* work_globals = *(Global_Variables_Structure**)607726732;
    Combat_Frame_Work.Begin(work_globals->Frame_Count, V7_Session, Statistics_Perf_Now());
    V7_Command_Start = V7_Now_Ms();
    V7_Command = {Command->Command_Number, V7_Shift.In_Burst ? V7_Shift.Id : 0,
        V7_Shift.In_Burst ? V7_Shift.Ordinal : 0, 0, V7_Shift.In_Burst};
	double Perf_Start = Statistics_Perf_Now();
	// Pending events must also finish while dead; otherwise respawn drops them.
	Statistics_Update((*(Global_Variables_Structure**)607726732)->Time);

	void* Local_Player = *(void**)607867332;

	if (Local_Player != nullptr && *(__int8*)((unsigned __int32)Local_Player + 135) == 0)
	{
		__int8 Move_Type = *(__int8*)((unsigned __int32)Local_Player + 308);
        const bool V7_Manual_Move = std::fabs(Command->Move[0]) > 1.f || std::fabs(Command->Move[1]) > 1.f
            || (Command->Buttons & 2) != 0;
        V7_Update_Options(Local_Player);

		auto Angle_Vectors = [](float* Angles, float* Forward, float* Right, float* Up) -> void
		{
			using Angle_Vectors_Type = void(__cdecl*)(float* Angles, float* Forward, float* Right, float* Up);

			Angle_Vectors_Type(606384752)(Angles, Forward, Right, Up);
		};

		// Circle_Strafe (Strafe.hpp): while its key is held, hold jump for me (walking move type only, not on ladders or
		// in water); the strafer below then circles

		__int8 Circle_Strafe = Move_Type == 2 && *(unsigned char*)((unsigned int)Local_Player + 0x13E) < 2 && Circle_Strafe_Key_Down() == 1;

		if (Circle_Strafe == 1)
		{
			Command->Buttons |= 2;
		}
		else
		{
			// Released: the next press picks its side again

			Circle_Strafe_Was_Down = 0;
		}

		const bool Bhop_Held = (Command->Buttons & 2) != 0;
		const bool Bhop_Allowed = Move_Type == 2
			&& *(unsigned char*)((unsigned int)Local_Player + 0x13E) < 2;

		float Move_Angles[3] = { Command->Angles[0], Command->Angles[1] };

		float* Velocity = (float*)((unsigned __int32)Local_Player + 224);

		// v6.2 Space autostrafe (restored on request in place of the v7.6 velocity-relative controller): the mouse
		// turn since the last command picks the side; a slow turn strafes towards the view at the speed-optimal angle.
		static float Previous_Move_Angle_Y;

		if (Bhop_Held && Bhop_Allowed)
		{
			if (*(void**)((unsigned __int32)Local_Player + 456) == INVALID_HANDLE_VALUE)
			{
				Command->Buttons &= ~2;
			}
			else
			{
				Command->Buttons &= ~(*(__int32*)((unsigned __int32)Local_Player + 3420) & 2);
			}

            if (Circle_Strafe == 1)
            {
                Bhop_Strafe_Reset();
                auto* Circle_Globals = *reinterpret_cast<Global_Variables_Structure**>(607726732);
                Move_Angles[0] = Move_Angles[2] = 0.f;
                Move_Angles[1] = Circle_Strafe_Movement_Yaw(Local_Player,
                    reinterpret_cast<const float*>(reinterpret_cast<unsigned int>(Local_Player) + 668), Velocity,
                    Move_Angles[1], Circle_Globals->Interval_Per_Tick, Circle_Globals->Real_Time);
                Command->Move[0] = 0.f;
                Command->Move[1] = -450.f;
            }

            else
            {
                Bhop_Strafe_Reset();
                Command->Move[0] = 0.f;

                float Difference = __builtin_remainderf(Move_Angles[1] - Previous_Move_Angle_Y, 360.f);
                float Speed = __builtin_hypotf(Velocity[0], Velocity[1]);
                float Velocity_Yaw = __builtin_atan2f(Velocity[1], Velocity[0]) * 180.f / 3.1415927f;
                float Maximum_Speed = *(float*)((unsigned int)Local_Player + 0xDA0);
                float Wish_Speed = Combat_Angle_Finite(Maximum_Speed) && Maximum_Speed > 0.f
                    ? std::clamp(Maximum_Speed, 1.f, 450.f) : 250.f;

                if (__builtin_fabsf(Difference) < __builtin_atan2f(30.f, Speed) * 180.f / 3.1415927f)
                {
                    // Standing still the velocity has no direction (atan2 of 0, 0 is east): use the view instead
                    float Target_Yaw = Move_Angles[1];
                    float Base_Yaw = Speed < 1.f ? Target_Yaw : Velocity_Yaw;
                    float Side = __builtin_signbitf(__builtin_remainderf(Target_Yaw - Base_Yaw, 360.f)) == 0 ? 1.f : -1.f;
                    Command->Move[1] = -400.f * Side;
                    float Wish_Angle = Strafe_Optimal_Angle(Speed, (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick, Wish_Speed);
                    Move_Angles[1] = Base_Yaw + Side * (Wish_Angle - 90.f);
                }
                else
                {
                    Command->Move[1] = __builtin_signbitf(Difference) == 0 ? -400.f : 400.f;
                }
            }
		}
		else
		{
			Bhop_Strafe_Reset();
		}

		Previous_Move_Angle_Y = Command->Angles[1];

		// Micro_Move: standing still, the server only turns the feet in 90 degree jumps and snaps them back to the eyes after
		// mp_facefronttime (3 s), so the desync dies (in the log: standing got the highest share of head hits).
		// A tiny step against the current velocity keeps the speed above the 0.5 u/s "moving" threshold of the animation,
		// where the feet follow every command's eye yaw, without moving the player: each step cancels the previous one
		// (with sv_accelerate 5 and Micro_Move 40 the speed is 2 u/s, below what friction removes in one tick).

		if (Interface_Micro_Move.Floating_Point != 0.f)
		{
			if (Move_Type == 2)
			{
				if ((Command->Buttons & 2) == 0)
				{
					if (Command->Move[0] == 0.f)
					{
						if (Command->Move[1] == 0.f)
						{
							if (*(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE)
							{
								if (__builtin_hypotf(Velocity[0], Velocity[1]) < 5.f)
								{
									float Micro_Forward[3];

									Angle_Vectors(Move_Angles, Micro_Forward, nullptr, nullptr);

									if (Velocity[0] * Micro_Forward[0] + Velocity[1] * Micro_Forward[1] > 0.f)
									{
										Command->Move[0] = -Interface_Micro_Move.Floating_Point;
									}
									else
									{
										Command->Move[0] = Interface_Micro_Move.Floating_Point;
									}
								}
							}
						}
					}
				}
			}
		}

		// Movement statistics (PERF line): speed, time in the air, time circle strafing

		Statistics_On_Move_Tick(__builtin_hypotf(Velocity[0], Velocity[1]), *(void**)((unsigned __int32)Local_Player + 456) == INVALID_HANDLE_VALUE, Circle_Strafe);

        if (Move_Type == 2)
        {
            V7_Auto_Peek(Command, Local_Player, reinterpret_cast<float*>(reinterpret_cast<unsigned int>(Local_Player) + 668), Move_Angles[1], V7_Manual_Move || Bhop_Held);
            if (!Circle_Strafe && !Bhop_Held && V7_Effective.Stop && !Sorted_Target_List.empty() && !(Command->Buttons & 2)
                && *(void**)((unsigned int)Local_Player + 456) != INVALID_HANDLE_VALUE && !V7_Peek.Returning)
            {
                const float yaw = Move_Angles[1] * .0174532925f;
                Command->Move[0] = std::clamp(-(std::cos(yaw) * Velocity[0] + std::sin(yaw) * Velocity[1]) * 20.f, -450.f, 450.f);
                Command->Move[1] = std::clamp(-(std::sin(yaw) * Velocity[0] - std::cos(yaw) * Velocity[1]) * 20.f, -450.f, 450.f);
            }
        }
		else V7_Peek.Reset();

		float Desired_Move[3];

		float Desired_Move_Forward[3];

		float Desired_Move_Right[3];

		Angle_Vectors(Move_Angles, Desired_Move_Forward, Desired_Move_Right, nullptr);

		auto Vector_Normalize = [](float* Vector) -> float
		{
			using Vector_Normalize_Type = float(__thiscall*)(float* Vector);

			return Vector_Normalize_Type(606378096)(Vector);
		};

		auto Get_Ladder_Move = [&](float* Move, float* Forward, float Forward_Move, float* Right, float Side_Move) -> void
		{
			Move[0] = Forward[0] * Forward_Move + Right[0] * Side_Move;

			Move[1] = Forward[1] * Forward_Move + Right[1] * Side_Move;

			float* Ladder_Normal = (float*)((unsigned __int32)Local_Player + 3560);

			float Normal_Move = Move[0] * Ladder_Normal[0] + Move[1] * Ladder_Normal[1];

			Move[0] -= Ladder_Normal[0] * Normal_Move;

			Move[1] -= Ladder_Normal[1] * Normal_Move;

			float Cross[3] =
			{
				-Ladder_Normal[1],

				Ladder_Normal[0]
			};

			Vector_Normalize(Cross);

			Move[2] = (Forward[2] * Forward_Move + Right[2] * Side_Move) - (Ladder_Normal[0] * Cross[1] - Ladder_Normal[1] * Cross[0]) * Normal_Move;
		};

		if (Move_Type == 2)
		{
			Desired_Move_Forward[2] = 0.f;

			Vector_Normalize(Desired_Move_Forward);

			Desired_Move_Right[2] = 0.f;

			Vector_Normalize(Desired_Move_Right);

			Desired_Move[0] = Desired_Move_Forward[0] * Command->Move[0] + Desired_Move_Right[0] * Command->Move[1];

			Desired_Move[1] = Desired_Move_Forward[1] * Command->Move[0] + Desired_Move_Right[1] * Command->Move[1];
		}
		else
		{
			Get_Ladder_Move(Desired_Move, Desired_Move_Forward, std::clamp(Command->Move[0], -1.f, 1.f), Desired_Move_Right, std::clamp(Command->Move[1], -1.f, 1.f));
		}

		auto Correct_Movement = [&]() -> void
		{
			float Move_Forward[3];

			float Move_Right[3];

			Angle_Vectors(Command->Angles, Move_Forward, Move_Right, nullptr);

			if (Move_Type == 2)
			{
				Move_Forward[2] = 0.f;

				Vector_Normalize(Move_Forward);

				Move_Right[2] = 0.f;

				Vector_Normalize(Move_Right);

				float Divisor = Move_Forward[0] * Move_Right[1] - Move_Right[0] * Move_Forward[1];

				Command->Move[0] = (__int16)((Desired_Move[0] * Move_Right[1] - Move_Right[0] * Desired_Move[1]) / Divisor);

				Command->Move[1] = (__int16)((Move_Forward[0] * Desired_Move[1] - Desired_Move[0] * Move_Forward[1]) / Divisor);
			}
			else
			{
				static float Solutions[9][2] =
				{
					{ -1.f },

					{ 0.f, -1.f },

					{ },

					{ 1.f },

					{ 0.f, 1.f },

					{ -1.f, -1.f },

					{ -1.f, 1.f },

					{ 1.f, -1.f },

					{ 1.f, 1.f }
				};

				__int8 Solution_Number = 0;

				// Large finite value, not infinity: /fp:fast assumes finite math (as in Anti_Bruteforce_Bullet_Distance).
				// Solution starts at { 0, 0 } (no move), so a NaN deviation (a degenerate ladder normal) that never
				// compares lower can't leave it uninitialized and index Solutions out of bounds

				float Least_Deviation = 1e30f;

				__int8 Solution = 2;

				Traverse_Solutions_Label:
				{
					Get_Ladder_Move(Command->Move, Move_Forward, Solutions[Solution_Number][0], Move_Right, Solutions[Solution_Number][1]);

					float Deviation = __builtin_powf(Command->Move[0] - Desired_Move[0], 2.f) + __builtin_powf(Command->Move[1] - Desired_Move[1], 2.f) + __builtin_powf(Command->Move[2] - Desired_Move[2], 2.f);

					if (Deviation < Least_Deviation)
					{
						Least_Deviation = Deviation;

						Solution = Solution_Number;
					}

					Solution_Number += 1;

					if (Solution_Number != sizeof(Solutions) / sizeof(Solutions[0]))
					{
						goto Traverse_Solutions_Label;
					}
				}

				Command->Move[0] = Solutions[Solution][0];

				Command->Move[1] = Solutions[Solution][1];
			}

			Command->Buttons &= ~1560;

			if (Command->Move[0] != 0.f)
			{
				Command->Buttons |= 8 * (__builtin_signbitf(Command->Move[0]) + 1);
			}

			if (Command->Move[1] != 0.f)
			{
				Command->Buttons |= 512 * ((__builtin_signbitf(Command->Move[1]) ^ 1) + 1);
			}
		};


		Correct_Movement();

		void* Previous_Audio_Device = *(void**)542589456;

		*(void**)542589456 = nullptr;

		float Local_Previous_Origin[3];

		float* Local_Origin = (float*)((unsigned __int32)Local_Player + 668);

		Byte_Manager::Copy_Bytes(1, Local_Previous_Origin, sizeof(Local_Previous_Origin), Local_Origin);

		auto Predict = [&](__int8 Duck) -> void
		{
			Command->Buttons |= 4 * Duck;

			using Run_Command_Type = void(__thiscall*)(void* Prediction, void* Player, Command_Structure* Command, void* Move_Helper);

			Run_Command_Type(605207600)((void*)608163016, Local_Player, Command, (void*)607735532);
		};

		// Fake_Duck (Fake_Duck.hpp): it owns the duck button while it is on; the engine's choke counter is this
		// command's place in the packet group

		{
			Global_Variables_Structure* Fake_Duck_Globals = *(Global_Variables_Structure**)607726732;

			__int8 Fake_Duck_State = Fake_Duck_Decide(Local_Player, Move_Type, *(__int32*)540627872, Fake_Duck_Globals->Real_Time, Fake_Duck_Globals->Interval_Per_Tick);

			if (Fake_Duck_State != -1)
			{
				Command->Buttons = (Command->Buttons & ~4) | 4 * Fake_Duck_State;
			}
		}

		Predict(0);

		{
			// Anti_Bruteforce 3: remember where my head was, enemy bullets are compared against it later

			using Get_Eye_Position_Type = void(__thiscall*)(void* Entity, float* Eye_Position);

			float Eye_Position[3];

			Get_Eye_Position_Type(604058320)(Local_Player, Eye_Position);

			Anti_Bruteforce_Record_Eye((*(Global_Variables_Structure**)607726732)->Real_Time, Eye_Position);
		}

		*(void**)542589456 = Previous_Audio_Device;

		static __int8 Send_Packet;

		// Hide_Shot: the shot was choked, the next command must be sent

		static __int8 Force_Send_Packet;

		__int32 Choked_Commands = *(__int32*)540627872;

		// Fakelag.hpp: send or choke this command (forty-fifth round: moved out of here unchanged)

		Fakelag_Structure Fakelag;

		Fakelag_Decide(Local_Player, Local_Origin, Local_Previous_Origin, Velocity, Choked_Commands, Send_Packet, Force_Send_Packet, (Command->Buttons & 4) != 0, &Fakelag);

		__int8 Predicted_Send_Packet = Fakelag.Predicted_Send_Packet;

		__int8 Hide_Shot_Active = Fakelag.Hide_Shot_Active;
        if (V7_Shift.In_Burst) Hide_Shot_Active = 0;

		float* Previous_Networked_Origin = Fakelag.Previous_Networked_Origin;

		__int32 Entity_Number = 1;

		using Get_Latency_Type = float(__thiscall*)(void* Network_Channel, __int32 Type);

		void* Network_Channel = *(void**)540608912;

		float Latency = Network_Channel ? Get_Latency_Type(537919008)(Network_Channel, 0) : 0.f;
		float Incoming_Latency = Network_Channel ? Get_Latency_Type(537919008)(Network_Channel, 1) : 0.f;
        V7_Network.Sample((*(Global_Variables_Structure**)607726732)->Real_Time, Latency, Incoming_Latency);
        V7_Network.Event_RTT = Prediction_Time_Finite(Statistics_Event_Delay) ? std::clamp(Statistics_Event_Delay, 0.f, 2.f) : 0.f;

		using Get_Interpolation_Time_Type = float(__cdecl*)();

		float Interpolation_Time = Get_Interpolation_Time_Type(604530144)();


		Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

        void* Local_Animation_State = Lag_Records_Animation_State(Local_Player);
        Anti_Aim_Animation.Prepare((unsigned int)Command->Command_Number, V7_Session,
            Local_Animation_State ? *(float*)((unsigned int)Local_Animation_State + 64) : 0.f,
            Local_Animation_State && Move_Type == 2 && __builtin_hypotf(Velocity[0], Velocity[1]) > .5f,
            Global_Variables->Interval_Per_Tick);

		// The server's clock for this command (my tickbase), for the fire gate below

		Statistics_Fire_Clock_Update(Local_Player, Global_Variables);
        if (V7_Current_Weapon && Statistics_Last_Shot_Weapon && Statistics_Last_Shot_Server_Time > 0.f)
        {
            using Get_Weapon = void*(__thiscall*)(void*);
            if (Get_Weapon(604036352)(Local_Player) == Statistics_Last_Shot_Weapon)
            {
                const float cycle = *reinterpret_cast<float*>(reinterpret_cast<unsigned int>(Statistics_Last_Shot_Weapon) + 1720)
                    - Statistics_Last_Shot_Server_Time;
                if (Prediction_Time_Finite(cycle) && cycle > Global_Variables->Interval_Per_Tick * .5f && cycle < 2.f)
                    V7_Weapons[V7_Current_Weapon].Observed_Cycle = cycle;
            }
        }
        Combat_Current_Timing = {};
        Combat_Current_Timing.Outgoing = Latency;
        Combat_Current_Timing.Incoming = Incoming_Latency;
        Combat_Current_Timing.Interval = Global_Variables->Interval_Per_Tick;
        Combat_Current_Timing.Execution_Time = Statistics_Server_Time + Hide_Shot_Active * Global_Variables->Interval_Per_Tick;
        Combat_Current_Timing.Interpolation = Interpolation_Time;
        Combat_Current_Timing.Jitter = Interface_V7_Network_Auto.Integer ? V7_Network.Jitter : 0.f;
        Combat_Current_Timing.Observed_RTT = Statistics_Event_Delay;
        Combat_Current_Timing.Server_Clock = Statistics_Server_Time_Fallback == 0;
        Combat_Current_Timing.Valid = Network_Channel != nullptr && Prediction_Time_Finite(Latency) && Latency >= 0.f
            && Prediction_Time_Finite(Incoming_Latency) && Incoming_Latency >= 0.f
            && Prediction_Time_Finite(Combat_Current_Timing.Execution_Time)
            && Prediction_Time_Finite(Interpolation_Time) && Interpolation_Time >= 0.f
            && Prediction_Time_Finite(Global_Variables->Interval_Per_Tick) && Global_Variables->Interval_Per_Tick > 0.f;
        Combat_Block_Reason = "command delivery";
        static unsigned int Contract_Session = ~0u;
        if (Contract_Session != V7_Session) {
            Contract_Session = V7_Session;
            Statistics_Log("HVH CONTRACT -> client-only access | local binary build checked at load | remote binary/plugins unknown | authoritative remote hitboxes unavailable | pose forecasts are client estimates; hurt/fire events are server observations");
        }


		// The lead's turn limit follows sv_airaccelerate (Boost_Combat_Policy::Turn_Rate_Limit). When the replicated ConVar
		// can't be read, the limit is the largest any server allows (a push of 60 per command, sv_airaccelerate 24 and
		// up): it is only a cap on the measured turn, and on the boost server the measured turns went past the cap for
		// 10. Logged when it changes.

		float Lead_Air_Accelerate;

		{
			float Air_Accelerate = Strafe_Get_Air_Accelerate();

			Lead_Air_Accelerate = Strafe_Air_Accelerate_Read == 1 ? Air_Accelerate : 1000.f;

			static float Logged_Air_Accelerate = -1.f;
			static unsigned int Logged_Air_Bits = ~0u;
			static const char* Logged_Air_Status = nullptr;

			if (Lead_Air_Accelerate != Logged_Air_Accelerate || Logged_Air_Bits != Strafe_Air_Accelerate_Raw_Bits
				|| Logged_Air_Status != Strafe_Air_Accelerate_Status)
			{
				Logged_Air_Accelerate = Lead_Air_Accelerate;
				Logged_Air_Bits = Strafe_Air_Accelerate_Raw_Bits;
				Logged_Air_Status = Strafe_Air_Accelerate_Status;

				Statistics_Log("AIR ACCELERATE -> %s | read %d | raw %.3g (bits %08X), strafe input %.1f, lead cap input %.1f | turn limit %.0f deg/s at 1250 u/s, %.0f at 800",
					Strafe_Air_Accelerate_Status, Strafe_Air_Accelerate_Read, Strafe_Air_Accelerate_Raw,
					Strafe_Air_Accelerate_Raw_Bits, Air_Accelerate, Lead_Air_Accelerate,
					Boost_Combat_Policy::Turn_Rate_Limit(1250.f, Global_Variables->Interval_Per_Tick, Lead_Air_Accelerate) * 57.29578f,
					Boost_Combat_Policy::Turn_Rate_Limit(800.f, Global_Variables->Interval_Per_Tick, Lead_Air_Accelerate) * 57.29578f);
			}
		}

		Flush_Shots_At_Me();

		Anti_Bruteforce_Update();


		Sorted_Target_List.clear();

		Traverse_Entity_List_Label:
		{
			Player_Data_Structure* Player_Data = &Players_Data[Entity_Number];

			if (Player_Data->Priority != -1)
			{
				void* Entity = *(void**)((unsigned __int32)607973860 + ((Entity_Number - 4097) << 4));

				if (Entity != nullptr)
				{
					if (*(__int8*)((unsigned __int32)Entity + 135) == 0)
					{
						if (*(__int32*)((unsigned __int32)Entity + 144) != *(__int32*)((unsigned __int32)Local_Player + 144))
						{
							if (*(__int8*)((unsigned __int32)Entity + 320) == 0)
							{
								float Entity_Time = *(float*)((unsigned __int32)Entity + 104);

								// The record to ask the server for is his last accepted update (see Post_Data_Update), not whatever his
								// simulation time reads now

								if (Player_Data->Updated == 1)
								{
									Entity_Time = Player_Data->Update_Simulation_Time;
								}

								float* Entity_Origin = (float*)((unsigned __int32)Entity + 668);

								Target_Structure Target =
								{
									Player_Data->Priority == -2 ? 0 : Player_Data->Priority,

									Entity,

									(__int32)((Entity_Time + Interpolation_Time) / Global_Variables->Interval_Per_Tick + 0.5f),

									Combat_Current_Timing.Record_Valid(Entity_Time),

									__builtin_powf(Local_Origin[0] - Entity_Origin[0], 2.f) + __builtin_powf(Local_Origin[1] - Entity_Origin[1], 2.f) + __builtin_powf(Local_Origin[2] - Entity_Origin[2], 2.f),

									0.f
								};

                                const auto Weapon_Key = V7_Weapons[V7_Current_Weapon].Data;
                                const auto* Weapon_Result = Weapon_Aim_Results.Find(Weapon_Key, Entity_Number);
                                const Weapon_Aim_Result Unobserved;
                                Target.Value = Weapon_Aim_Target_Value(Weapon_Result ? *Weapon_Result : Unobserved,
                                    Headshot_Only_Active() != 0, Player_Data->Health, __builtin_sqrtf(Target.Distance));
                                Target.Threat = Combat_Threat.Recent(Entity_Number, Global_Variables->Real_Time);

								if (Interface_Target_On_Simulation.Integer != 0)
								{
									__int8 Usable = Player_Data->Simulated;

									// Target_On_Simulation 3: waiting for each update capped the fire rate at his fakelag cycle
									// (log: at most ~5 shots per second, against 8-11 for enemies). Between updates his last record
									// is still restored by the server, unless he breaks lag compensation (moves over 64 units in
									// one server tick) before my shot arrives. With his last update at 40 units or less, even a
									// jump (about 38 units up over 21 ticks) keeps him under 64, so his record stays usable.

									if (Usable == 0)
									{
										if (Interface_Target_On_Simulation.Integer == 3)
										{
											// Updated: no update recorded yet means Update_Distance is still its initial 0, not a measurement

											if (Player_Data->Updated == 1 && Player_Data->Update_Distance <= 40.f && Player_Data->Will_Break == 0)
											{
												Usable = 1;

												Target.Stale = 1;
											}
										}
									}

									Target.Valid *= Usable;
								}

								// v7.6.9 (Shoot_Frozen): a player whose simulation time hasn't moved for Shoot_Frozen seconds while
								// alive and sent to me isn't being simulated by the server. Insomnia's AirStuck sends tick_count
								// INT_MAX on every command but its shots (_references/insomnia-css-v34/CreateMove.cpp), the server
								// won't run commands that far ahead, and he hangs where he is while still firing. His simulation
								// time stays old, so the 200 ms window and the update checks rejected him on every scan.
								// 25 Nov 23:28-23:32: "BY Insomnia 3.0" fired 57 shots at me, I fired 0 at him, every scan
								// "valid records 0". The server has no newer record of him either, so he is shot where he is.

								{
									static float Frozen_Simulation_Time[65];

									static float Frozen_Since[65];

									static __int8 Frozen_Logged[65];

									float Frozen_Now = Global_Variables->Real_Time;

									float Current_Simulation_Time = *(float*)((unsigned __int32)Entity + 104);

									if (Current_Simulation_Time != Frozen_Simulation_Time[Entity_Number] || Frozen_Now < Frozen_Since[Entity_Number])
									{
										Frozen_Simulation_Time[Entity_Number] = Current_Simulation_Time;

										Frozen_Since[Entity_Number] = Frozen_Now;

										Frozen_Logged[Entity_Number] = 0;
									}

									float Frozen_For = Frozen_Now - Frozen_Since[Entity_Number];

									if (Interface_Shoot_Frozen.Floating_Point > 0.f && Frozen_For >= Interface_Shoot_Frozen.Floating_Point)
									{
										Target.Valid = 1;

										Target.Frozen = 1;

										if (Frozen_Logged[Entity_Number] == 0)
										{
											Frozen_Logged[Entity_Number] = 1;

											Statistics_Log("FROZEN     -> #%d | simulation time unchanged for %.2f s while alive and sent to me (long choke or AirStuck): the server keeps him there until his next packet", Entity_Number, Frozen_For);
										}
									}
								}

								// Resolver memory (Bruteforce.hpp): this slot's counters are this player's, by name

								Bruteforce_Bind_Name(Entity_Number);
                                auto* Context_Data = &Players_Data[Entity_Number];
                                int Context = Boost_Combat_Policy::Resolver_Context(Context_Data->Choked_Ticks,
                                    Context_Data->Network_Pitch, Context_Data->Movement_Context);
                                const bool Supported_State_Change = Context_Data->Memorized_Yaw_State != Context_Data->Yaw_State
                                    && Bruteforce_Yaw_Ready(Entity_Number, Context_Data->Yaw_State);
                                if (Context_Data->Memory_Tolerance != 0 && (Context_Data->Memorized_Context != Context || Supported_State_Change))
                                {
                                    Context_Data->Memory_Tolerance = 0;
                                    Context_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
                                    Context_Data->Shots_Fired = Bruteforce_Next_Angle(Entity_Number,
                                        Context_Data->Shots_Fired % Bruteforce_Angles_Count, 1);
                                }


								Sorted_Target_List.push_back(Target);
							}
						}
					}
				}
			}

			if (Entity_Number != Global_Variables->Maximum_Clients)
			{
				Entity_Number += 1;

				goto Traverse_Entity_List_Label;
			}
		}

		// Values are compared in steps of 0.01, then by distance. The old "closer than 0.01 counts as equal" wasn't
		// transitive (A ~ B and B ~ C with A > C), which std::sort doesn't allow: its unguarded insertion step could
		// run off the front of the list. Whole steps are an ordering it accepts.

		auto Target_List_Sort = [](const Target_Structure& X, const Target_Structure& Y) -> bool
		{
			if (X.Priority != Y.Priority)
			{
				return X.Priority > Y.Priority;
			}
            if (X.Threat != Y.Threat) return X.Threat;

			float X_Step = __builtin_floorf(X.Value * 100.f);

			float Y_Step = __builtin_floorf(Y.Value * 100.f);

			if (X_Step != Y_Step)
			{
				return X_Step > Y_Step;
			}

			return X.Distance < Y.Distance;
		};

		std::sort(Sorted_Target_List.begin(), Sorted_Target_List.end(), Target_List_Sort);

		// Build complete records within a separate cooperative budget. v7.6.24: the aimed target (the first valid one,
        // the one the aimbot scans first) is built first, then the rest longest waiting first (Combat_Record_Order).
        // A target whose new update has waited two commands takes the first visit when the aimed one was built last
        // command, so a single build that overruns the budget can no longer starve everyone behind it. Before, three
        // commands in four started at a cursor into a list that is re-sorted every command, so the budget could skip
        // the target being aimed at; 26 Nov 23:32: up to 481 deferred visits per 10 s, 3.3-5.5 ms per command at peak.

		__int8 Records_Enabled = (Interface_Backtrack.Integer == 1 || V7_Effective.Coverage != 0) && Lag_Records_Auto_Off == 0;

        static unsigned int Record_Deferred = 0, Record_Passes = 0, Record_Waiting_First = 0, Record_Wait_Max = 0;
        static unsigned char Record_Waited[65];
        static double Record_Total_Ms = 0., Record_Max_Ms = 0.;
        static float Record_Log_Time = 0.f;
        static unsigned int Record_Session = 0;
        if (Record_Session != V7_Session)
        {
            Record_Deferred = Record_Passes = Record_Waiting_First = Record_Wait_Max = 0;
            __builtin_memset(Record_Waited, 0, sizeof(Record_Waited));
            Record_Total_Ms = Record_Max_Ms = 0.;
            Record_Log_Time = 0.f;
            Record_Session = V7_Session;
        }
        if (Records_Enabled == 1 && !Sorted_Target_List.empty())
        {
            const double Start = Statistics_Perf_Now();
            const float Requested = Interface_Record_Budget_Ms.Floating_Point;
            const float Budget = Combat_Angle_Finite(Requested) ? std::clamp(Requested, 0.f, 8.f) : 1.5f;
            const int Count = (std::min)(static_cast<int>(Sorted_Target_List.size()), 64);
            const auto Number_Of = [&](int Index) { return *(__int32*)((unsigned __int32)Sorted_Target_List[Index].Self + 80); };
            const int Aimed = Combat_Record_Aimed(Count, [&](int Index) { return Sorted_Target_List[Index].Valid != 0; });
            int Order[64];
            const int Ordered = Combat_Record_Order(Count, Aimed, [&](int Index)
            {
                const int Number = Number_Of(Index);
                return Number > 0 && Number < 65 ? static_cast<int>(Record_Waited[Number]) : 0;
            }, [&](int Index)
            {
                const int Number = Number_Of(Index);
                return Number > 0 && Number < 65 ? Lag_Records_Last_Real_Time[Number] : 0.f;
            }, Order);
            Record_Waiting_First += Ordered > 1 && Order[0] != Aimed;
            int Visited = Ordered;
            for (int Visit = 0; Visit < Ordered; ++Visit)
            {
                if (Visit && Budget > 0.f && Statistics_Perf_Now() - Start >= Budget) { Visited = Visit; break; }
                Lag_Records_Store(Sorted_Target_List[Order[Visit]].Self, Number_Of(Order[Visit]));
            }
            // Only enemies with an update newer than their newest record are actually waiting; a visit, or no new
            // update, clears the count, and so does leaving the list.
            unsigned char Waited_Now[65] = {};
            for (int Rest = Visited; Rest < Ordered; ++Rest)
            {
                const int Number = Number_Of(Order[Rest]);
                if (!Lag_Records_Pending(Number)) continue;
                ++Record_Deferred;
                Waited_Now[Number] = Record_Waited[Number] < 255 ? Record_Waited[Number] + 1 : 255;
                Record_Wait_Max = (std::max)(Record_Wait_Max, static_cast<unsigned int>(Waited_Now[Number]));
            }
            __builtin_memcpy(Record_Waited, Waited_Now, sizeof(Record_Waited));
            const double Elapsed = Statistics_Perf_Now() - Start;
            Record_Total_Ms += Elapsed;
            Record_Max_Ms = (std::max)(Record_Max_Ms, Elapsed);
            ++Record_Passes;
        }
        else __builtin_memset(Record_Waited, 0, sizeof(Record_Waited));
        if (Global_Variables->Real_Time >= Record_Log_Time || Global_Variables->Real_Time < Record_Log_Time - 11.f)
        {
            Statistics_Log("ANIMATION WORK -> complete records %u | native hitbox bone calls %u failures %u | deferred new updates %u | longest wait %u commands | waiting target built first %u times | maintenance avg/max %.2f/%.2f ms | cooperative budget %.2f ms | hitbox bone mask 0x100 | aimed (first valid) target first",
                Lag_Records_Builds, Lag_Records_Bone_Calls, Lag_Records_Bone_Failures, Record_Deferred, Record_Wait_Max, Record_Waiting_First,
                Record_Passes ? Record_Total_Ms / Record_Passes : 0., Record_Max_Ms, Interface_Record_Budget_Ms.Floating_Point);
            Lag_Records_Builds = Lag_Records_Bone_Calls = Lag_Records_Bone_Failures = 0;
            Record_Deferred = Record_Passes = Record_Waiting_First = Record_Wait_Max = 0;
            Record_Total_Ms = Record_Max_Ms = 0.;
            const unsigned int Planner_State = Defense_Planner_Abstain - (std::min)(Defense_Planner_Abstain,
                Defense_Planner_No_Threat + Defense_Planner_Over_Budget);
            Statistics_Log("COMBAT PLANNER -> prepared %u reused %u | fire scans offered a prepared point %u, stale %u, failed current check %u | defense complete %u budget/state fallback %u (no threat %u, budget %u, state %u) | world traces %u | cooperative prepare/defense budgets .35/.60 ms | estimates, not server hitboxes",
                Aimbot_Prepared_Builds, Aimbot_Prepared_Uses, Aimbot_Prepared_Offered, Aimbot_Prepared_Stale, Aimbot_Prepared_Failed_Check,
                Defense_Planner_Complete, Defense_Planner_Abstain, Defense_Planner_No_Threat, Defense_Planner_Over_Budget, Planner_State,
                Autowall_Trace_Calls);
            Aimbot_Prepared_Builds = Aimbot_Prepared_Uses = Defense_Planner_Complete = Defense_Planner_Abstain = 0;
            Aimbot_Prepared_Offered = Aimbot_Prepared_Stale = Aimbot_Prepared_Failed_Check = 0;
            Defense_Planner_No_Threat = Defense_Planner_Over_Budget = 0;
            Statistics_Log("FORECAST POLICY -> low-confidence declines %u | last modeled chance %.1f%% minimum %.1f%% | configured minimum only; no precision or weapon-cycle floor; direct records keep native firing gates",
                Aimbot_Forecast_Declines,Aimbot_Last_Forecast_Chance*100.f,Aimbot_Last_Forecast_Minimum*100.f);
            Aimbot_Forecast_Declines = 0;
            Statistics_Log("FORECAST GEOMETRY -> compensated head-first rejects %u | active even with spread minimum 0 | forecast uses its source record/live pose translated to estimated feet; server pose unverified",
                Aimbot_Forecast_Geometry_Rejects);
            Aimbot_Forecast_Geometry_Rejects=0;
            Statistics_Log("FORECAST LIMITS -> configured range-rejected candidate checks %u (cap %.0f units, 0 no extra cap) | native weapon-range rejects %u | clock-rejected candidate checks %u (gap cap %.0f ms) | no added cooldown",
                Aimbot_Forecast_Range_Rejects, Interface_Extrapolate_Maximum_Distance.Floating_Point,
                Aimbot_Forecast_Weapon_Range_Rejects, Aimbot_Forecast_Clock_Rejects, Interface_Extrapolate_Clock_Gap.Floating_Point);
            Aimbot_Forecast_Range_Rejects=Aimbot_Forecast_Weapon_Range_Rejects=Aimbot_Forecast_Clock_Rejects=0;
            Statistics_Log("PRECISION TAP -> enabled %d | attacks %u duplicate input checks blocked %u | no recovery wait, no adjacent-input delay, no automatic confidence floor | native readiness, one attack per burst",
                Interface_One_Tap.Integer, Precision_Tap_Attacks, Precision_Tap_Duplicates);
            Precision_Tap_Attacks=Precision_Tap_Duplicates=0;
            Autowall_Trace_Calls = 0;
            Statistics_Log("COMBAT WORK -> native bone builds %u reused %u | optional work skipped %u pose sets trimmed %u | shared optional budget 2.0 ms of command-hook time per rendered frame | cache expires each command",
                Combat_Bone_Misses, Combat_Bone_Reused, Combat_Optional_Skips, Combat_Bone_Trims);
            Combat_Bone_Misses = Combat_Bone_Reused = Combat_Optional_Skips = Combat_Bone_Trims = 0;
            Record_Log_Time = Global_Variables->Real_Time + 10.f;
        }

		// The same time window as Target.Valid, for any of his records: the server would still move him back to it

		auto Record_Valid = [&](float Simulation_Time) -> __int8
		{
			return Combat_Current_Timing.Record_Valid(Simulation_Time);
		};

		auto Record_Tick = [&](float Simulation_Time) -> __int32
		{
			return (__int32)((Simulation_Time + Interpolation_Time) / Global_Variables->Interval_Per_Tick + 0.5f);
		};

        if (Records_Enabled && Headshot_Only_Active() && !V7_Shift.In_Burst) {
            using Prepare_Weapon_Type = void*(__thiscall*)(void*);
            void* prepare_weapon = Prepare_Weapon_Type(604036352)(Local_Player);
            // The native next-attack clocks are read only; no readiness learner side effects.
            // v7.6.32: prepare until the fire gate opens (Statistics_Fire_Ready: the later of the player's and the
            // weapon's next attack plus the fire margin). Stopping at the weapon clock alone left the margin ticks
            // with no preparation and no scan, so a prepared point was up to two ticks older at the shot.
            if (prepare_weapon && *(int*)((unsigned int)prepare_weapon + 1780) != -1
                && *(int*)((unsigned int)prepare_weapon + 1788) > 0)
            {
                const float Prepare_Ready_At = max(*(float*)((unsigned int)Local_Player + 2544),
                    *(float*)((unsigned int)prepare_weapon + 1720)) + Statistics_Fire_Margin_Ticks * Global_Variables->Interval_Per_Tick;
                if (Prepare_Ready_At > Statistics_Server_Time)
                    Aimbot_Prepare(Local_Player, prepare_weapon, Global_Variables->Real_Time, Record_Valid);
            }
        }

		auto Compress_Angle = [](float Value, __int32 Shift) -> float
		{
			return ((__int32)(Value / 360.f * Shift) & Shift - 1) * (360.f / Shift);
		};

		__int8 In_Attack = 0;
		__int8 Anti_Aim_Applied = 0;
        bool V7_Scope_Request = false;

		if (Command->Select == 0)
		{
			// Wait_For_Impact 1: after a shot, nothing fires until its bullet_impact is back or 0.5 s pass (then it counts as
			// unregistered and the bruteforce step is rolled back). At 200 ms ping that is about 5 shots per second, below a
			// rifle's own rate. 0: fire at the weapon's rate (its next-attack time and ammo checks still apply); shots whose
			// results overlap are logged UNKNOWN and left out of the statistics and Bruteforce_Adaptive.

			if (Interface_Wait_For_Impact.Integer == 0)
			{
				if (Shot_Time != 0.f)
				{
					if (__builtin_fabsf(Global_Variables->Time - Shot_Time) <= 0.5f)
					{
						goto Passed_Shot_Time_Check_Label;
					}
				}
			}

			if (__builtin_fabsf(Global_Variables->Time - Shot_Time) > 0.5f)
			{
				if (Shot_Time == 0.f)
				{
					Passed_Shot_Time_Check_Label:
					{
						if ((Command->Buttons & 2048) == 0)
						{
							__int8 Send_Packet_Sequence = (Send_Packet == 0) + (Predicted_Send_Packet == 1);

							if (Interface_Alternative.Integer == 1)
							{
								Send_Packet_Sequence = 2;
							}

							if (Send_Packet_Sequence == 2)
							{
								// Next-attack times are on the server's clock (tickbase), not curtime: see Statistics_Fire_Ready

								if (*(float*)((unsigned __int32)Local_Player + 2544) <= Statistics_Server_Time)
								{
									using Get_Weapon_Type = void*(__thiscall*)(void* Entity);

									void* Weapon = Get_Weapon_Type(604036352)(Local_Player);

									if (Weapon != nullptr)
									{
										if (*(__int32*)((unsigned __int32)Weapon + 1780) != -1)
										{
											if (*(__int32*)((unsigned __int32)Weapon + 1788) > 0)
											{
												if (Statistics_Fire_Ready(Local_Player, Weapon, Global_Variables) == 1)
												{
													// Aimbot.hpp: the target scan and the shot (forty-fifth round: moved out of here unchanged)

                                                    const char* Class = V7_Weapons[V7_Current_Weapon].Class;
                                                    const int Fov = *reinterpret_cast<int*>(reinterpret_cast<unsigned int>(Local_Player) + 0xd1c);
                                                    const bool Sniper = strstr(Class, "AWP") || strstr(Class, "Scout") || strstr(Class, "SCOUT")
                                                        || strstr(Class, "G3SG1") || strstr(Class, "SG550");
                                                    if ((!V7_Shift.In_Burst || !V7_Shift.Trial) && V7_Effective.Scope && Sniper && (Fov == 0 || Fov >= 80) && !Sorted_Target_List.empty())
                                                    {
                                                        static float Last_Scope = -100.f;
                                                        V7_Scope_Request = true;
                                                        if (Global_Variables->Real_Time - Last_Scope >= .5f || Global_Variables->Real_Time < Last_Scope)
                                                        { Command->Buttons |= 2048; Last_Scope = Global_Variables->Real_Time; }
                                                    }
                                                    else if (!V7_Shift.In_Burst || (!V7_Shift.Trial && V7_Shift.Burst_Shots < V7_Shift.Shot_Limit
                                                        && V7_Now_Ms() - V7_Shift.Scan_Start <= 4.))
                                                        Aimbot_Scan_And_Fire(Command, Local_Player, Weapon, Global_Variables, Local_Origin, Latency, Interpolation_Time, Lead_Air_Accelerate, Records_Enabled, Hide_Shot_Active, Previous_Networked_Origin, Send_Packet, Force_Send_Packet, In_Attack, Angle_Vectors, Vector_Normalize, Compress_Angle, Record_Valid, Record_Tick);
												}
											}
										}
									}
								}
							}
						}
					}
				}
				else
				{
					Shot_Time = 0.f;

					// Missing feedback cannot justify restoring old resolver state.

					goto Passed_Shot_Time_Check_Label;
				}
			}
		}

        if (In_Attack)
        {
            V7_Last_Shot = Global_Variables->Real_Time;
            const float cycle = V7_Weapons[V7_Current_Weapon].Observed_Cycle;
            const int second_ready = cycle > 0.f ? static_cast<int>(std::ceil(cycle / Global_Variables->Interval_Per_Tick))
                + Statistics_Fire_Margin_Ticks : -1;
            V7_Shift.Armed_Hold = V7_Shift.Armed ? Global_Variables->Real_Time - V7_Shift.Armed_Time : -1.f;
            if (!Hide_Shot_Active && !Statistics_Server_Time_Fallback
                && V7_Shift.Request_Shot(V7_Command.Input, V7_Command.Execution_Tick, Choked_Commands, second_ready))
            {
                V7_Command.Shift = V7_Shift.Id;
                V7_Shift.Scan_Start = V7_Command_Start;
                if (Statistics_Pending_Count() > 0)
                { auto* shot = Statistics_Pending_At(Statistics_Pending_Count() - 1); shot->Shift_Id = V7_Shift.Id; shot->Shift_Ordinal = 0; }
            }
            if (Interface_One_Tap.Integer && V7_Shift.In_Burst) V7_Shift.Shot_Limit = 1;
            if (V7_Shift.In_Burst) ++V7_Shift.Burst_Shots;
        }
        if (V7_Shift.In_Burst)
        {
            V7_Shift.Command(V7_Command.Input, V7_Command.Execution_Tick);
            Send_Packet = V7_Shift.Ordinal == V7_Shift.Extra ? 1 : 0;
            Force_Send_Packet = 0;
        }
		// Knife, grenades, C4 (no clip): the original cleared attack and attack 2 whenever the aimbot didn't fire, and its
		// fire path skips weapons without a clip, so they could never be used. Their buttons now go through, and the
		// anti-aim leaves the view angles alone while they are pressed and for 0.35 s after (a grenade is thrown 0.1 s
		// after the release, in the direction of the eyes at that moment). The same for +use (defusing, hostages).

		__int8 No_Clip_Weapon = 0;

		{
			using Get_Weapon_Type = void*(__thiscall*)(void* Entity);

			void* Active_Weapon = Get_Weapon_Type(604036352)(Local_Player);

			if (Active_Weapon != nullptr)
			{
				No_Clip_Weapon = *(__int32*)((unsigned __int32)Active_Weapon + 1780) == -1;
			}
		}

		static float No_Clip_Attack_Time;

		if (No_Clip_Weapon == 1 && (Command->Buttons & (1 | 2048)) != 0)
		{
			No_Clip_Attack_Time = Global_Variables->Real_Time;
		}

		float No_Clip_Attack_Age = Global_Variables->Real_Time - No_Clip_Attack_Time;

		__int8 Keep_View = (Command->Buttons & 32) != 0 || (No_Clip_Attack_Time != 0.f && No_Clip_Attack_Age >= 0.f && No_Clip_Attack_Age < 0.35f);

		if (No_Clip_Weapon == 0 && !V7_Scope_Request)
		{
			Command->Buttons &= ~2048;
		}

		if (In_Attack == 0)
		{
			if (No_Clip_Weapon == 0)
			{
				Command->Buttons &= ~1;
			}

			// Which way to face: Anti_Aim.hpp (all enemies, the last known one or the view when none is sent to me,
			// freestanding)

			Anti_Aim_Base_Structure Anti_Aim_Base;

			// This reference is held until send. Reuse it between group boundaries
			// instead of repeating visibility/penetration traces whose result is discarded.
			const bool Has_Anti_Aim_Base = Keep_View == 0 &&
				(Anti_Aim_Packet_Base.Read((unsigned int)Command->Command_Number, Choked_Commands,
					Anti_Aim_Base.Yaw, Anti_Aim_Base.Yaw_Offset) ||
				 Anti_Aim_Compute_Base(Local_Player, Local_Origin, Command->Angles[1], &Anti_Aim_Base) == 1);
			if (Combat_Apply_Anti_Aim(false, Keep_View != 0, Has_Anti_Aim_Base))
			{
				Anti_Aim_Applied = 1;
                if (V7_Manual_Direction)
                {
                    Anti_Aim_Base.Yaw = Move_Angles[1];
                    Anti_Aim_Base.Yaw_Offset = V7_Manual_Direction == 1 ? 90.f : V7_Manual_Direction == 2 ? -90.f : 180.f;
                    Anti_Aim_Freestand_Side = 0;
                }
				const float Pattern_Speed = __builtin_hypotf(Velocity[0], Velocity[1]);
				const bool Grounded = *(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE;
				const int Condition = Anti_Aim_Condition(Grounded, (Command->Buttons & 4) != 0, Pattern_Speed);
				int Overrides[4] = { Interface_Yaw_Standing.Integer, Interface_Yaw_Moving.Integer,
					Interface_Yaw_Ducking.Integer, Interface_Yaw_Air.Integer };
				Anti_Aim_Pattern_Config Pattern;
				Pattern.Yaw_Mode = std::clamp(Overrides[Condition] < 0 ? Interface_Yaw_Pattern.Integer : Overrides[Condition], 0, 11);
				Pattern.Yaw_Range = Interface_Condition_Yaw_Range[Condition].Floating_Point < 0.f
                    ? Interface_Yaw_Range.Floating_Point : Interface_Condition_Yaw_Range[Condition].Floating_Point;
				Pattern.Spin_Step = Interface_Yaw_Spin_Step.Floating_Point;
				Pattern.Desync_Mode = std::clamp(Interface_Desync_Pattern.Integer, 0, 5);
				Pattern.Minimum_Desync = Interface_Condition_Desync_Minimum[Condition].Floating_Point < 0.f
                    ? Interface_Desync_Minimum.Floating_Point : Interface_Condition_Desync_Minimum[Condition].Floating_Point;
				Pattern.Maximum_Desync = Interface_Condition_Desync_Maximum[Condition].Floating_Point < 0.f
                    ? Interface_Desync_Maximum.Floating_Point : Interface_Condition_Desync_Maximum[Condition].Floating_Point;
				// Preserve a selected cover-facing angle and non-walking movement.
				if (Move_Type != 2 || Anti_Aim_Freestand_Side != 0 || V7_Manual_Direction) Pattern.Yaw_Mode = 0;
				if (Move_Type != 2) Pattern.Desync_Mode = 0;
				const bool New_Pattern_Group = Anti_Aim_Pattern_State.Begins((unsigned int)Command->Command_Number, Choked_Commands);
                const unsigned int Group_Yaw_Sample = New_Pattern_Group ? Anti_Aim_Random_U32() : 0u;
                const unsigned int Group_Magnitude_Sample = New_Pattern_Group ? Anti_Aim_Random_U32() : 0u;
                const bool Joint_Side_Eligible = Interface_Anti_Aim_Side_Learn.Integer == 1 && Interface_Pose_Break.Integer == 1
                    && Interface_Anti_Bruteforce.Integer != 0 && Move_Type == 2 && Anti_Aim_Freestand_Side == 0
                    && Interface_Desync.Integer == 1 && Anti_Aim_Animation.Valid && !V7_Manual_Direction && !V7_Invert;
                if (New_Pattern_Group)
                {
                    Defense_Planner_Selected_Side = 0;
                    Anti_Aim_Pattern_State.Adaptive_Arm = -1;
                    Anti_Aim_Pattern_State.Adaptive_Family = 0;
                    if (Pattern.Yaw_Mode == 10)
                    {
                        const int Modes[4] = {6, 8, 9, 3};
                        int Arm = Adaptive_Pattern_Learner.Select(Anti_Aim_Primary, Condition, Anti_Aim_Random_U32());
                        Anti_Aim_Pattern_State.Adaptive_Arm = Arm;
                        Anti_Aim_Pattern_State.Adaptive_Family = 10;
                        Pattern.Yaw_Mode = Modes[Arm];
                    }
                    else if (Pattern.Yaw_Mode == 11)
                    {
                        const int Learned = Adaptive_Defense_Learner.Select(Anti_Aim_Primary, Condition, Anti_Aim_Random_U32());
                        const int Arm = Defense_Planner_Select(Local_Player, Local_Origin, Velocity,
                            Anti_Aim_Base.Yaw + Anti_Aim_Base.Yaw_Offset, Pattern, Condition, Learned,
                            Anti_Aim_Random_U32(), Global_Variables->Interval_Per_Tick, Group_Magnitude_Sample,
                            Joint_Side_Eligible, Anti_Aim_Pattern_State, (unsigned int)Command->Command_Number,
                            Choked_Commands, Send_Packet != 0, Group_Yaw_Sample, Fakelag.Planned_Choke,
                            Interface_Animation_Desync.Integer == 1);
                        Anti_Aim_Pattern_State.Adaptive_Arm = Arm;
                        Anti_Aim_Pattern_State.Adaptive_Family = 11;
                        Anti_Aim_Defense_Profile(Pattern, Arm, Global_Variables->Interval_Per_Tick);
                    }
                }
				Anti_Aim_Pattern_State.Update((unsigned int)Command->Command_Number, Choked_Commands,
					Send_Packet != 0, Condition, Pattern,
					Group_Yaw_Sample, Group_Magnitude_Sample);
				// The shift joins the base on the command that starts its held group. Keyed to the packet base's own
				// boundary (not the pattern state's), so a group whose base was recomputed always carries the shift.
				if (Anti_Aim_Packet_Base.Begins((unsigned int)Command->Command_Number, Choked_Commands))
					Anti_Aim_Base.Yaw_Offset += Anti_Aim_Pattern_State.Yaw_Shift;
				// Hold the desync reference until this packet group is sent.
				Anti_Aim_Packet_Base.Apply((unsigned int)Command->Command_Number, Choked_Commands,
					Send_Packet != 0, Anti_Aim_Base.Yaw, Anti_Aim_Base.Yaw_Offset);

				Command->Angles[0] = Interface_Angle_X.Floating_Point;

				// Experimental command roll; server model/hitbox support is unverified.
				// Leave ladder movement and disabled roll on their existing path.
				float Roll = Anti_Aim_Roll_Value(Interface_Anti_Aim_Roll.Floating_Point);
				if (Move_Type == 2 && Roll != 0.f) Command->Angles[2] = Roll;

				// Pose_Break: this group's desync side and pitch, drawn on its first choked command (Pose_Break.hpp)

				if (Send_Packet == 0 && New_Pattern_Group && Interface_Desync.Integer == 1)
				{
					Pose_Break_New_Group(Global_Variables->Real_Time);
				}
                if (New_Pattern_Group && Interface_Desync.Integer == 1)
                {
                    V7_Group_Manual = V7_Manual_Direction != 0;
                    V7_Group_Invert = V7_Invert;
                    float Target_Desync = Interface_Anti_Bruteforce.Integer != 0
                        ? Anti_Bruteforce_Angles[Anti_Bruteforce_Index] : 0.f;
                    Target_Desync = Anti_Aim_Pattern_State.Desync(Pose_Break_Apply(Target_Desync));
                    // Apply feedback to the final side after random mirroring.
                    // Explicit alternating/legacy pose modes retain their choices.
                    if (Interface_Anti_Aim_Side_Learn.Integer == 1 && Interface_Pose_Break.Integer == 1
                        && Interface_Anti_Bruteforce.Integer != 0 && Move_Type == 2 && Anti_Aim_Freestand_Side == 0
                        && !V7_Manual_Direction && !V7_Invert)
                        Target_Desync = Defense_Side_Results.Choose(Anti_Aim_Primary,
                            Anti_Aim_Pattern_State.Condition, Target_Desync, Anti_Aim_Random_U32());
                    if (Joint_Side_Eligible && Anti_Aim_Pattern_State.Adaptive_Family == 11 && Defense_Planner_Selected_Side)
                        Target_Desync = std::copysign(std::fabs(Target_Desync), (float)Defense_Planner_Selected_Side);
                    Anti_Aim_Pattern_State.Held_Desync = Target_Desync;
                    if (V7_Invert) Anti_Aim_Pattern_State.Held_Desync = -Anti_Aim_Pattern_State.Held_Desync;
                }

				// Fake_Pitch: one 16-bit step over 180 the server looks up instead of down, enemies receive the same value

				if (Interface_Angle_X.Floating_Point == 180.f && Interface_Fake_Pitch.Integer == 1)
				{
					if (Pose_Break_Pitch_Up(Anti_Bruteforce_Pitch_Up) == 1)
					{
						Command->Angles[0] += Anti_Bruteforce_Pitch_Up_Offset;
					}
				}

                if (New_Pattern_Group) Anti_Aim_Pattern_State.Held_Pitch = Command->Angles[0];
                else Command->Angles[0] = Anti_Aim_Pattern_State.Held_Pitch;

				// Freestanding replaces Angle_Y (the choked yaws of Desync 0 move with it)

				float Freestand_Shift = Anti_Aim_Base.Yaw_Offset - Interface_Angle_Y.Floating_Point;

				if (Send_Packet == 0)
				{
					float Desync_Angle = 0.f;

					if (Interface_Anti_Bruteforce.Integer != 0)
					{
						Desync_Angle = Anti_Bruteforce_Angles[Anti_Bruteforce_Index];
					}

					if (Interface_Desync.Integer == 1)
					{
						// Pose_Break: this group's side (drawn above)

						Desync_Angle = Anti_Aim_Pattern_State.Held_Desync;

						// Desync_Angle is the wanted server feet yaw relative to the sent eye yaw (see Desync_Choked_Offset).
						// The local phase restarts after a shot/use interrupt. The
                        // native-seeded guide starts after one continuous command.

                        const float Sent_Yaw = Anti_Aim_Base.Yaw + Anti_Aim_Base.Yaw_Offset;
                        float Offset = Desync_Choked_Offset(Desync_Angle, Global_Variables->Interval_Per_Tick, Anti_Aim_Pattern_State.Desync_Commands);
                        Anti_Aim_Pattern_State.Last_Choke_Guided = Interface_Animation_Desync.Integer == 1
                            && Anti_Aim_Animation.Ready();
                        if (Interface_Animation_Desync.Integer == 1)
                        {
                            const double Guide_Start = Statistics_Perf_Now();
                            Offset = Anti_Aim_Animation.Guide(Sent_Yaw, Desync_Angle, Global_Variables->Interval_Per_Tick, Offset,
                                Anti_Aim_Pattern_State.Desync_Commands, Fakelag.Planned_Choke - Choked_Commands);
                            const double Guide_Ms = Statistics_Perf_Now() - Guide_Start;
                            Anti_Aim_Guide_Total_Ms += Guide_Ms;
                            Anti_Aim_Guide_Max_Ms = (std::max)(Anti_Aim_Guide_Max_Ms, Guide_Ms);
                            ++Anti_Aim_Guide_Calls;
                        }
                        Command->Angles[1] = Sent_Yaw + Offset;
                        ++Anti_Aim_Pattern_State.Desync_Commands;
					}
					else if ((Command->Command_Number % 2) == 0)
					{
						Command->Angles[1] = Anti_Aim_Base.Yaw + Freestand_Shift + Interface_First_Choked_Angle_Y.Floating_Point + Desync_Angle;
					}
					else
					{
						Command->Angles[1] = Anti_Aim_Base.Yaw + Freestand_Shift + Interface_Second_Choked_Angle_Y.Floating_Point + Desync_Angle;
					}
				}
				else
				{
					Command->Angles[1] = Anti_Aim_Base.Yaw + Anti_Aim_Base.Yaw_Offset;
				}
			}

			Command->Angles[0] = Compress_Angle(Command->Angles[0], 65536);

			Command->Angles[1] = Compress_Angle(Command->Angles[1], 65536);

			Command->Angles[2] = Compress_Angle(Command->Angles[2], 256);
		}

		if (!Anti_Aim_Applied)
		{
			Anti_Aim_Pattern_State.Interrupt();
			Anti_Aim_Packet_Base.Active = false;
		}
        Anti_Aim_Animation.Advance(Command->Angles[1], Global_Variables->Interval_Per_Tick);
        // Counts actual application, not just configured angles. No per-tick disk IO.
		static unsigned int Defense_Counts[4];
		static float Defense_Log_Time;
		Defense_Counts[In_Attack ? 1 : Keep_View ? 2 : Anti_Aim_Applied ? 0 : 3] += 1;
		// Every 5 s (counts are summed over the interval); the second test catches a clock rewind
		if (Global_Variables->Real_Time >= Defense_Log_Time || Global_Variables->Real_Time < Defense_Log_Time - 6.f)
		{
			Statistics_Log("COMMAND DEFENSE -> applied %u | firing %u | preserve view %u | no base %u | last pitch %.2f yaw %.2f | local fire events %u impacts %u unmatched impacts %d | pending shots %d", Defense_Counts[0], Defense_Counts[1], Defense_Counts[2], Defense_Counts[3], Command->Angles[0], Command->Angles[1], Combat_Local_Fire_Events, Combat_Local_Impact_Events, Statistics_Unmatched_Impacts, Statistics_Pending_Count());
			__builtin_memset(Defense_Counts, 0, sizeof(Defense_Counts));
            Statistics_Log("DEFENSE GAME -> joint profile/side choices %u,%u %u,%u %u,%u %u,%u (+,- per profile) | last modeled worst loss %.1f ray coverage %.0f%% | projected head available %d | interval %.2f ms client-reported | observed body kills %d | authoritative head unavailable | learned profile kept %u",
                Defense_Game_Choices[0], Defense_Game_Choices[1], Defense_Game_Choices[2], Defense_Game_Choices[3],
                Defense_Game_Choices[4], Defense_Game_Choices[5], Defense_Game_Choices[6], Defense_Game_Choices[7],
                Defense_Game_Last_Worst, Defense_Game_Last_Cover * 100.f, Statistics_Last_Defense_Context.Estimated_Head_Valid,
                Global_Variables->Interval_Per_Tick * 1000.f, Headshot_Only_Body_Kills,Defense_Game_Learned_Kept);
            Statistics_Log("AA SAFE DIVERSITY -> enabled %d | 15%% independent mixture only among near-equal actions | modeled worst-loss increase bounded to .30; no server-hitbox guarantee",
                Interface_AA_Safe_Diversity.Integer);
            for (auto& count : Defense_Game_Choices) count = 0;
            Defense_Game_Learned_Kept = 0;
			Defense_Log_Time = Global_Variables->Real_Time + 5.f;
			Statistics_Log("AA PATTERN -> condition %d (0 standing 1 moving 2 duck 3 air) | held yaw shift %.1f | held desync magnitude %.1f (-1 inherited) | groups %u | configured yaw %d | applied yaw %d | adaptive arm %d (-1 inactive) | desync mode %d | roll requested %.1f (server effect unverified)", Anti_Aim_Pattern_State.Condition, Anti_Aim_Pattern_State.Yaw_Shift, Anti_Aim_Pattern_State.Desync_Magnitude, Anti_Aim_Pattern_State.Groups, Interface_Yaw_Pattern.Integer, Anti_Aim_Applied ? Anti_Aim_Pattern_State.Applied_Yaw_Mode : -1, Anti_Aim_Applied ? Anti_Aim_Pattern_State.Adaptive_Arm : -1, Interface_Desync_Pattern.Integer, Interface_Anti_Aim_Roll.Floating_Point);
            bool Side_Ready = false;
            const float Positive = Defense_Side_Results.Positive_Probability(Anti_Aim_Primary,
                Anti_Aim_Pattern_State.Condition, &Side_Ready);
            Statistics_Log("AA SIDE -> opponent #%d | intended signed desync %.1f held for %d choked commands | positive prior %.0f%% | evidence %s | side learn %d (joint defense may override prior)",
                Anti_Aim_Primary, Anti_Aim_Pattern_State.Held_Desync, Anti_Aim_Pattern_State.Desync_Commands,
                Positive * 100.f, Side_Ready ? "ready" : "sparse", Interface_Anti_Aim_Side_Learn.Integer);
            Statistics_Log("AA EXPOSURE -> selected low-speed cap %d (-1 inactive) | eligible below 300 u/s | learned caps 4-7; visible/incoming pressure may shorten to 4-5",
                Fakelag_Exposure_Arm >= 0 ? Fakelag_Exposure_Arm + 4 : -1);
            const float Submitted_Age=Statistics_Have_Submitted_Origin
                &&Global_Variables->Real_Time>=Statistics_Last_Defense_Context.Time
                ?(Global_Variables->Real_Time-Statistics_Last_Defense_Context.Time)*1000.f:-1.f;
            Statistics_Log("AA PRESSURE -> guard %d active %d | trimmed command decisions %u | actual last submission age %.0f ms | visible/incoming/post-shot pressure caps low-speed groups at 4-5; server history remains unknown",
                Interface_AA_Exposure_Guard.Integer,Fakelag_Pressure_Guarded,Fakelag_Pressure_Trims,Submitted_Age);
            Fakelag_Pressure_Trims=0;
            const auto& Submitted = Statistics_Last_Defense_Context;
            const bool Have_Model = Statistics_Have_Submitted_Origin && Submitted.Anti_Aim && Submitted.Animation_Valid;
            const float Error = Have_Model ? __builtin_fabsf(__builtin_remainderf(Submitted.Modeled_Desync - Submitted.Desired_Desync, 360.f)) : 0.f;
            Statistics_Log("AA ANIMATION -> model enabled %d valid %d ready %d after %d tracked commands | submitted known %d family %d arm %d | submitted desired %.1f modeled %.1f error %.1f | choked %d planned %d guided %d | native seed, 720 deg/s moving model",
                Interface_Animation_Desync.Integer, Anti_Aim_Animation.Valid, Anti_Aim_Animation.Ready(), Anti_Aim_Animation.Samples,
                Have_Model, Have_Model ? Submitted.Pattern_Family : -1, Have_Model ? Submitted.Pattern_Arm : -1,
                Have_Model ? Submitted.Desired_Desync : 0.f, Have_Model ? Submitted.Modeled_Desync : 0.f, Error,
                Have_Model ? Submitted.Choked : -1, Have_Model ? Submitted.Planned_Choke : -1, Have_Model && Submitted.Animation_Guided);
            Statistics_Log("AA GUIDE COST -> %u calls | avg/max %.3f/%.3f ms | planned choke %d",
                Anti_Aim_Guide_Calls, Anti_Aim_Guide_Calls ? Anti_Aim_Guide_Total_Ms / Anti_Aim_Guide_Calls : 0.,
                Anti_Aim_Guide_Max_Ms, Fakelag.Planned_Choke);
            Anti_Aim_Guide_Total_Ms = Anti_Aim_Guide_Max_Ms = 0.;
            Anti_Aim_Guide_Calls = 0;
		}
		Correct_Movement();

		if (Send_Packet == 0 && Network_Channel != nullptr)
		{
			__int32 Sequence_Number = *(__int32*)((unsigned __int32)Network_Channel + 8) = Redirected_Send_Datagram(Network_Channel, nullptr);

			Sequences[Sequence_Number % 90] = *(__int32*)540627868;
            V7_Sequences.Record(Sequence_Number, *reinterpret_cast<int*>(540627868));
		}
		else
		{
			Byte_Manager::Copy_Bytes(1, Update_Animation_Angles, sizeof(Update_Animation_Angles), Command->Angles);

            Defense_Context Context;
            Context.Time = Global_Variables->Real_Time;
            Context.Speed = __builtin_hypotf(Velocity[0], Velocity[1]);
            Context.Slow_Arm = Break_Lag_Arm;
            Context.Fast_Arm = Break_Lag_Fast_Arm;
            Context.Anti_Aim = Anti_Aim_Applied != 0;
            Context.Firing = In_Attack != 0;
            Context.Condition = Anti_Aim_Applied ? Anti_Aim_Pattern_State.Condition : -1;
            Context.Pattern_Arm = Anti_Aim_Applied ? Anti_Aim_Pattern_State.Adaptive_Arm : -1;
            Context.Pattern_Family = Anti_Aim_Applied ? Anti_Aim_Pattern_State.Adaptive_Family : 0;
            Context.Animation_Valid = Anti_Aim_Animation.Valid;
            Context.Modeled_Desync = Anti_Aim_Animation.Valid ? Anti_Aim_Animation.Desync(Command->Angles[1]) : 0.f;
            Context.Desired_Desync = Anti_Aim_Applied ? Anti_Aim_Pattern_State.Held_Desync : 0.f;
            Context.Animation_Guided = Anti_Aim_Applied && Anti_Aim_Pattern_State.Last_Choke_Guided;
            Context.Planned_Choke = Fakelag.Planned_Choke;
            Context.Sent_Yaw = Command->Angles[1]; Context.Sent_Pitch = Command->Angles[0];
            Context.Choked = Choked_Commands;
            Context.Desync_Commands = Anti_Aim_Applied && Interface_Desync.Integer == 1 && Move_Type == 2
                ? Anti_Aim_Pattern_State.Desync_Commands : 0;
            Context.Exposure_Arm = Fakelag_Exposure_Arm;
            Context.Send_Distance = Statistics_Last_Send_Distance;
            for (int axis = 0; axis < 3; ++axis) Context.Origin[axis] = Local_Origin[axis];
            Context.On_Ground = *(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE;
            Defense_Project_Submission(Context, Local_Player, Global_Variables->Real_Time);
            Context.Pose_Arm = Pose_Break_Active() ? Pose_Break_Arm : -1;
            if (Anti_Aim_Applied && Interface_Desync.Integer == 1 && Move_Type == 2
                && !V7_Group_Manual && !V7_Group_Invert
                && Choked_Commands >= 3 && Anti_Aim_Pattern_State.Desync_Commands >= 3
                && __builtin_fabsf(Anti_Aim_Pattern_State.Held_Desync) >= 45.f)
                Context.Desync_Side = Anti_Aim_Pattern_State.Held_Desync > 0.f ? 1 : 0;
            Defense_Submissions.Stage((unsigned int)V7_Command.Input, Context);
		}

		// The caller's send flag sits 20 bytes above this call's return-address slot (the old frame address + 24,
		// without depending on this function keeping a frame pointer). It is written only for the call site seen
		// first: a call from anywhere else has a different frame, and the write would corrupt its stack.
		{
			void** Return_Slot = (void**)_AddressOfReturnAddress();
			static void* Send_Flag_Caller = nullptr;
			static __int8 Send_Flag_Mismatch_Logged = 0;
			if (Send_Flag_Caller == nullptr)
			{
				Send_Flag_Caller = *Return_Slot;
			}
			if (*Return_Slot == Send_Flag_Caller)
			{
				*((__int8*)Return_Slot + 20) = Send_Packet;
			}
			else if (Send_Flag_Mismatch_Logged == 0)
			{
				Send_Flag_Mismatch_Logged = 1;
				Statistics_Log("SEND FLAG -> command hook called from %p instead of %p | send/choke choice not written for that caller", *Return_Slot, Send_Flag_Caller);
			}
		}
	}

	Combat_Frame_Work.End(Statistics_Perf_Now());
	Statistics_Perf_Add(Statistics_Perf_Copy_Command, Perf_Start);

	(decltype(&Redirected_Copy_Command)(Original_Copy_Command_Caller))(Unknown_Parameter, Command);
}
