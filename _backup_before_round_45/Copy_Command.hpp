#include "Prediction_Timing.hpp"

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

void* Original_Copy_Command_Caller;

void __thiscall Redirected_Copy_Command(void* Unknown_Parameter, Command_Structure* Command)
{
	double Perf_Start = Statistics_Perf_Now();

	void* Local_Player = *(void**)607867332;

	if (*(__int8*)((unsigned __int32)Local_Player + 135) == 0)
	{
		__int8 Move_Type = *(__int8*)((unsigned __int32)Local_Player + 308);

		auto Angle_Vectors = [](float* Angles, float* Forward, float* Right, float* Up) -> void
		{
			using Angle_Vectors_Type = void(__cdecl*)(float* Angles, float* Forward, float* Right, float* Up);

			Angle_Vectors_Type(606384752)(Angles, Forward, Right, Up);
		};

		// Circle_Strafe (Strafe.hpp): while its key is held, hold jump for me (walking move type only, not on ladders or
		// in water); the strafer below then circles

		__int8 Circle_Strafe = Move_Type == 2 && Circle_Strafe_Key_Down() == 1;

		if (Circle_Strafe == 1)
		{
			Command->Buttons |= 2;
		}
		else
		{
			// Released: the next press picks its side again

			Circle_Strafe_Was_Down = 0;
		}

		__int32 Jump_State = (Command->Buttons & 2) + Move_Type;

		float Move_Angles[3] = { Command->Angles[0], Command->Angles[1] };

		static float Previous_Move_Angle_Y;

		float* Velocity = (float*)((unsigned __int32)Local_Player + 224);

		if (Jump_State == 4)
		{
			Command->Move[0] = 0.f;

			if (*(void**)((unsigned __int32)Local_Player + 456) == INVALID_HANDLE_VALUE)
			{
				Command->Buttons &= ~2;
			}
			else
			{
				Command->Buttons &= ~(*(__int32*)((unsigned __int32)Local_Player + 3420) & 2);
			}

			float Difference = __builtin_remainderf(Move_Angles[1] - Previous_Move_Angle_Y, 360.f);

			Previous_Move_Angle_Y = Move_Angles[1];

			float Speed = __builtin_hypotf(Velocity[0], Velocity[1]);

			float Velocity_Yaw = __builtin_atan2f(Velocity[1], Velocity[0]) * 180.f / 3.1415927f;

			// Strafe towards Target_Yaw: on the side that turns the velocity towards it, with the wish direction at the
			// angle that adds the most speed (see Strafe.hpp). Close to the target this alternates sides every tick,
			// which keeps the path straight while gaining speed.

			auto Strafe_Towards = [&](float Target_Yaw) -> void
			{
				// Standing still the velocity has no direction (atan2 of 0, 0 is east): use the target instead

				float Base_Yaw = Speed < 1.f ? Target_Yaw : Velocity_Yaw;

				float Side = __builtin_signbitf(__builtin_remainderf(Target_Yaw - Base_Yaw, 360.f)) == 0 ? 1.f : -1.f;

				Command->Move[1] = -400.f * Side;

				float Wish_Angle = Strafe_Optimal_Angle(Speed, (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick);

				Move_Angles[1] = Base_Yaw + Side * (Wish_Angle - 90.f);
			};

			if (Circle_Strafe == 1)
			{
				Global_Variables_Structure* Circle_Globals = *(Global_Variables_Structure**)607726732;

				if (Speed < 30.f)
				{
					// Too slow to have a direction to turn: run straight where I look until there is speed

					Circle_Strafe_Was_Down = 0;

					Command->Move[0] = 400.f;

					Command->Move[1] = 0.f;
				}
				else
				{
					// A target always 90 degrees to one side keeps the strafer on that side every tick: the velocity
					// turns continuously at the optimal angle, which is a circle that keeps gaining speed

					__int8 Side = Circle_Strafe_Choose_Side(Local_Player, (float*)((unsigned __int32)Local_Player + 668), Velocity_Yaw, Speed, Circle_Globals->Interval_Per_Tick, Circle_Globals->Real_Time);

					Circle_Strafe_Was_Down = 1;

					Strafe_Towards(Velocity_Yaw + Side * 90.f);
				}
			}
			else if (__builtin_fabsf(Difference) < __builtin_atan2f(30.f, Speed) * 180.f / 3.1415927f)
			{
				Strafe_Towards(Move_Angles[1]);
			}
			else
			{
				if (__builtin_signbitf(Difference) == 0)
				{
					Command->Move[1] = -400.f;
				}
				else
				{
					Command->Move[1] = 400.f;
				}
			}
		}
		else
		{
			Previous_Move_Angle_Y = Move_Angles[1];
		}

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

		__int8 Predicted_Send_Packet = 0;

		static float Local_Networked_Origin[3];

		__int32 Maximum_Choked_Commands = Interface_Maximum_Choked_Commands.Integer;

		// BOOST-only fakelag: a stationary 21-command choke leaves a perfectly
		// usable old position for almost a quarter second.  While moving, send as
		// soon as projected displacement clears the 64-unit lag-compensation limit.
		//
		// Twenty-third round, against fakelag predictors: a friend's cheat times my packets after a round (the log:
		// head hits per shot of an enemy rise from 6% over his first 40 shots at me in a session to 10-16% after 120).
		// With a fixed rule (send at the first command past 64 units, or at a fixed cap) the moment of every packet
		// follows from my speed. Each packet group draws its own length: Choke_Jitter 0-3 more commands in the short
		// window (4-7).
		//
		// Twenty-seventh round: the wait after the break is gone, and a break that needs more than Break_Lag_Maximum
		// commands isn't tried (Boost_Combat_Policy::Choke_Target has the numbers). Every command the server keeps
		// me on one spot is a command an enemy can shoot that spot: broken groups of 4-7 commands took 45 head hits
		// in 1,191 enemy shots (3.8%), groups of 8 and more 43 in 345 (12.5%). The wait turned a 6-7 command break
		// into 8-9. Choke_Jitter still varies the short (unbroken) groups.

		static __int32 Choke_Jitter;

		if (Choked_Commands == 0)
		{
			Choke_Jitter = Choke_Random_U32() % 4;
		}

		float* Choke_Velocity = (float*)((unsigned __int32)Local_Player + 224);
		float Choke_Speed = __builtin_hypotf(Choke_Velocity[0], Choke_Velocity[1]);
		Maximum_Choked_Commands = Boost_Combat_Policy::Choke_Target(Choke_Speed, (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick, Maximum_Choked_Commands, Choke_Jitter, Break_Lag_Current((*(Global_Variables_Structure**)607726732)->Real_Time, Choke_Speed));

		// Lag_Exploit (Alternative 1): every packet group as long as the engine can deliver. Send_Move.hpp puts at most
		// 15 new and 7 backup commands in one packet, so 21 choked is the ceiling; more would be lost (rubber-banding).
		// Between packets the server keeps me on the spot the last one left me, and moving I jump far past 64 units
		// at each packet, so the server can't move me back to an old record: an enemy has to predict where my next
		// packet puts me. The length is drawn per group from [Lag_Exploit_Minimum, Maximum_Choked_Commands], so a
		// predictor can't time my packets from a fixed cycle (his Packet_Phase-style confidence needs a steady
		// rhythm). There is no early send at 64 units and no Cover_Lag. A shot still goes out at once (the server
		// needs it): with Hide_Shot it is choked one command and sent with the next, which starts a new group.

		static __int32 Lag_Exploit_Target;

		__int8 Lag_Exploit_Active = Interface_Lag_Exploit.Integer == 1 && Interface_Alternative.Integer == 1;

		{
			static __int8 Lag_Exploit_Logged = -1;

			if (Lag_Exploit_Active != Lag_Exploit_Logged)
			{
				Lag_Exploit_Logged = Lag_Exploit_Active;

				Statistics_Log("LAG EXPLOIT -> %s", Lag_Exploit_Active == 1 ? "on: random packet groups, no early send at 64 units" : (Interface_Lag_Exploit.Integer == 1 ? "off: needs Alternative 1" : "off"));
			}
		}

		if (Lag_Exploit_Active == 1)
		{
			__int32 High = std::clamp(Interface_Maximum_Choked_Commands.Integer, 1, 21);

			__int32 Low = std::clamp(Interface_Lag_Exploit_Minimum.Integer, 1, High);

			if (Choked_Commands == 0 || Lag_Exploit_Target < Low || Lag_Exploit_Target > High)
			{
				Lag_Exploit_Target = Low + (__int32)(Choke_Random_U32() % (unsigned __int32)(High - Low + 1));
			}

			Maximum_Choked_Commands = Lag_Exploit_Target;
		}

		// Hide_Shot can turn this command's "send" back into a choke: the origin recorded as sent is then put back

		float Previous_Networked_Origin[3];

		Byte_Manager::Copy_Bytes(1, Previous_Networked_Origin, sizeof(Previous_Networked_Origin), Local_Networked_Origin);

		// Hide_Shot only chokes the shot if there is room left to choke one more command; otherwise the shot is sent
		// on its own and the server runs it one tick earlier, so the target tick must not be shifted either

		__int8 Hide_Shot_Active = (Interface_Alternative.Integer & Interface_Hide_Shot.Integer) == 1 && Choked_Commands < Maximum_Choked_Commands;

		// Cover_Lag (with Alternative 1). Between two packets the server keeps me where the last one put me, and an enemy
		// with a low ping shoots that spot directly (log: hit rate on me 50% at 300-800 u/s, where that is 80-210 ms).
		// Breaking lag compensation can't shorten it: the next packet has to be 64 units further on. What can be chosen
		// is where that spot is:
		// - hidden from every enemy now but in sight two ticks ahead: send now, so the server leaves me behind the cover;
		// - in sight now while the spot the server has me at is hidden: keep choking (up to Maximum_Choked_Commands)
		//   instead of sending at 64 units, so I cross the open ground while the server still has me behind the cover.
		// In the open (the last sent spot is in sight too) nothing changes. A shot still sends as before.

		__int8 Cover_Hold = 0;

		__int8 Cover_Send = 0;

		// Seen() costs up to 3 traces per enemy, twice. Its results are only read in the Alternative 1 branch below,
		// past the forced sends and within [Minimum, Maximum) choked commands: elsewhere the traces were thrown away.

		__int8 Cover_Needed = Lag_Exploit_Active == 0 && Interface_Alternative.Integer == 1 && Send_Packet != 2 && Force_Send_Packet == 0 && Choked_Commands >= Interface_Minimum_Choked_Commands.Integer && Choked_Commands < Maximum_Choked_Commands;

		if (Interface_Cover_Lag.Integer == 1 && Cover_Needed == 1)
		{
			auto Seen = [&](float* Origin) -> __int8
			{
				__int32 Enemy_Number = 1;

				Traverse_Enemies_Label:
				{
					void* Enemy = *(void**)((unsigned __int32)607973860 + ((Enemy_Number - 4097) << 4));

					if (Enemy != nullptr)
					{
						if (Enemy != Local_Player)
						{
							if (*(__int8*)((unsigned __int32)Enemy + 135) == 0)
							{
								if (*(__int32*)((unsigned __int32)Enemy + 144) != *(__int32*)((unsigned __int32)Local_Player + 144))
								{
									if (*(__int8*)((unsigned __int32)Enemy + 320) == 0)
									{
										float* Enemy_Origin = (float*)((unsigned __int32)Enemy + 668);

										float Enemy_Eye[3] = { Enemy_Origin[0], Enemy_Origin[1], Enemy_Origin[2] + 64.f };

										// My head, chest and shins

										float Heights[3] = { 60.f, 36.f, 10.f };

										for (float Height : Heights)
										{
											float Point[3] = { Origin[0], Origin[1], Origin[2] + Height };

											Autowall_Trace_Structure Trace;

											Autowall_Trace_Line(Enemy_Eye, Point, Enemy, &Trace);

											if (Trace.Fraction == 1.f || Trace.Entity == Local_Player)
											{
												return 1;
											}
										}
									}
								}
							}
						}
					}

					if (Enemy_Number != (*(Global_Variables_Structure**)607726732)->Maximum_Clients)
					{
						Enemy_Number += 1;

						goto Traverse_Enemies_Label;
					}
				}

				return 0;
			};

			if (Seen(Local_Origin) == 1)
			{
				Cover_Hold = Seen(Local_Networked_Origin) == 0;
			}
			else
			{
				float Ahead = (*(Global_Variables_Structure**)607726732)->Interval_Per_Tick * 2.f;

				float Next_Origin[3] = { Local_Origin[0] + Velocity[0] * Ahead, Local_Origin[1] + Velocity[1] * Ahead, Local_Origin[2] + Velocity[2] * Ahead };

				Cover_Send = Seen(Next_Origin);
			}
		}

		if (Interface_Alternative.Integer == 0)
		{
			Force_Send_Packet = 0;

			__int32 Predicted_Choked_Commands = Choked_Commands + 1;

			if (Choked_Commands < Interface_Minimum_Choked_Commands.Integer)
			{
				Send_Packet = 0;

				if (Predicted_Choked_Commands == Interface_Minimum_Choked_Commands.Integer)
				{
					Predicted_Send_Packet = 1;

					if (Predicted_Choked_Commands < Maximum_Choked_Commands)
					{
						Predicted_Send_Packet = __builtin_powf(Local_Networked_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Origin[2], 2.f) > 4096.f;
					}
				}
			}
			else
			{
				if (Choked_Commands >= Maximum_Choked_Commands)
				{
					goto Send_Packet_Label;
				}

				Send_Packet = __builtin_powf(Local_Networked_Origin[0] - Local_Previous_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Previous_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Previous_Origin[2], 2.f) > 4096.f;

				if (Send_Packet == 0)
				{
					Predicted_Send_Packet = __builtin_powf(Local_Networked_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Origin[2], 2.f) > 4096.f;

					if (Predicted_Choked_Commands == Maximum_Choked_Commands)
					{
						Predicted_Send_Packet = 1;
					}
				}
				else
				{
					Send_Packet_Label:
					{
						Byte_Manager::Copy_Bytes(1, Local_Networked_Origin, sizeof(Local_Networked_Origin), Local_Origin);

						Send_Packet = 1;
					}
				}
			}
		}
		else
		{
			if (Send_Packet == 2)
			{
				goto Send_Packet_Label;
			}

			if (Force_Send_Packet == 1)
			{
				Force_Send_Packet = 0;

				goto Send_Packet_Label;
			}

			if (Choked_Commands >= Interface_Minimum_Choked_Commands.Integer)
			{
				if (Choked_Commands >= Maximum_Choked_Commands)
				{
					goto Send_Packet_Label;
				}

				if (Cover_Send == 1)
				{
					goto Send_Packet_Label;
				}

				// Lag_Exploit: no send at 64 units, the group runs to its drawn length

				if (Cover_Hold == 0 && Lag_Exploit_Active == 0)
				{
					if (__builtin_powf(Local_Networked_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Local_Networked_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Local_Networked_Origin[2] - Local_Origin[2], 2.f) > 4096.f)
					{
						// Past the break: send at once (twenty-seventh round, no wait)

						goto Send_Packet_Label;
					}
				}
			}

			Send_Packet = 0;
		}

		__int32 Entity_Number = 1;

		using Get_Latency_Type = float(__thiscall*)(void* Network_Channel, __int32 Type);

		void* Network_Channel = *(void**)540608912;

		float Latency = Get_Latency_Type(537919008)(Network_Channel, 0);

		using Get_Interpolation_Time_Type = float(__cdecl*)();

		float Interpolation_Time = Get_Interpolation_Time_Type(604530144)();

		float Corrected_Latency = std::clamp(Latency + Interpolation_Time, 0.f, 1.f);

		Global_Variables_Structure* Global_Variables = *(Global_Variables_Structure**)607726732;

		Statistics_Update(Global_Variables->Time);

		// The server's clock for this command (my tickbase), for the fire gate below

		Statistics_Fire_Clock_Update(Local_Player, Global_Variables);

		// The lead's turn limit follows sv_airaccelerate (Boost_Combat_Policy::Turn_Rate_Limit). When the replicated ConVar
		// can't be read, the limit is the largest any server allows (a push of 60 per command, sv_airaccelerate 24 and
		// up): it is only a cap on the measured turn, and on the boost server the measured turns went past the cap for
		// 10. Logged when it changes.

		float Lead_Air_Accelerate;

		{
			float Air_Accelerate = Strafe_Get_Air_Accelerate();

			Lead_Air_Accelerate = Strafe_Air_Accelerate_Read == 1 ? Air_Accelerate : 1000.f;

			static float Logged_Air_Accelerate = -1.f;

			if (Lead_Air_Accelerate != Logged_Air_Accelerate)
			{
				Logged_Air_Accelerate = Lead_Air_Accelerate;

				Statistics_Log("AIR ACCELERATE -> %s: a strafer's lead turns at most %.0f deg/s at 1250 u/s, %.0f at 800", Strafe_Air_Accelerate_Read == 1 ? (Air_Accelerate >= 24.f ? "read from the server (24 or more)" : "read from the server") : "could not read sv_airaccelerate, using the highest limit any server allows", Boost_Combat_Policy::Turn_Rate_Limit(1250.f, Global_Variables->Interval_Per_Tick, Lead_Air_Accelerate) * 57.29578f, Boost_Combat_Policy::Turn_Rate_Limit(800.f, Global_Variables->Interval_Per_Tick, Lead_Air_Accelerate) * 57.29578f);

				if (Strafe_Air_Accelerate_Read == 1)
				{
					Statistics_Log("AIR ACCELERATE -> sv_airaccelerate %.0f", Air_Accelerate);
				}
			}
		}

		Flush_Shots_At_Me();

		Anti_Bruteforce_Update();

		struct Target_Structure
		{
			__int32 Priority;

			void* Self;

			__int32 Tick_Number;

			__int8 Valid;

			float Distance;

			float Value;

			// Target_On_Simulation 3: no fresh update this tick, shooting at his last record (see below)

			__int8 Stale;
		};

		static std::vector<Target_Structure> Sorted_Target_List;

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

									__builtin_fabsf(Corrected_Latency - (__int32)(Global_Variables->Tick_Number + (Interface_Alternative.Integer ^ 1) + Hide_Shot_Active + (Latency - Entity_Time) / Global_Variables->Interval_Per_Tick + 0.5f) * Global_Variables->Interval_Per_Tick) <= 0.2f,

									__builtin_powf(Local_Origin[0] - Entity_Origin[0], 2.f) + __builtin_powf(Local_Origin[1] - Entity_Origin[1], 2.f) + __builtin_powf(Local_Origin[2] - Entity_Origin[2], 2.f),

									0.f
								};

								Target.Value = Boost_Combat_Policy::Target_Value(Player_Data->Aim_Head_Shots, Player_Data->Aim_Head_Damage,
									Player_Data->Aim_Body_Shots, Player_Data->Aim_Body_Damage, Player_Data->Health, __builtin_sqrtf(Target.Distance));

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

								// Resolver memory (Bruteforce.hpp): this slot's counters are this player's, by name

								Bruteforce_Bind_Name(Entity_Number);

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

			float X_Step = __builtin_floorf(X.Value * 100.f);

			float Y_Step = __builtin_floorf(Y.Value * 100.f);

			if (X_Step != Y_Step)
			{
				return X_Step > Y_Step;
			}

			return X.Distance < Y.Distance;
		};

		std::sort(Sorted_Target_List.begin(), Sorted_Target_List.end(), Target_List_Sort);

		// Lag records: store every enemy's new update (Lag_Records.hpp), whether or not I can shoot this command

		__int8 Records_Enabled = (Interface_Backtrack.Integer == 1 || Interface_Safe_Point.Integer != 0) && Lag_Records_Auto_Off == 0;

		if (Records_Enabled == 1)
		{
			for (Target_Structure& Candidate : Sorted_Target_List)
			{
				Lag_Records_Store(Candidate.Self, *(__int32*)((unsigned __int32)Candidate.Self + 80));
			}
		}

		// The same time window as Target.Valid, for any of his records: the server would still move him back to it

		auto Record_Valid = [&](float Simulation_Time) -> __int8
		{
			return __builtin_fabsf(Corrected_Latency - (__int32)(Global_Variables->Tick_Number + (Interface_Alternative.Integer ^ 1) + Hide_Shot_Active + (Latency - Simulation_Time) / Global_Variables->Interval_Per_Tick + 0.5f) * Global_Variables->Interval_Per_Tick) <= 0.2f;
		};

		auto Record_Tick = [&](float Simulation_Time) -> __int32
		{
			return (__int32)((Simulation_Time + Interpolation_Time) / Global_Variables->Interval_Per_Tick + 0.5f);
		};

		auto Compress_Angle = [](float Value, __int32 Shift) -> float
		{
			return ((__int32)(Value / 360.f * Shift) & Shift - 1) * (360.f / Shift);
		};

		__int8 In_Attack = 0;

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
													size_t Target_Number = 0;

													using Get_Eye_Position_Type = void(__thiscall*)(void* Entity, float* Eye_Position);

													float Eye_Position[3];

													Get_Eye_Position_Type(604058320)(Local_Player, Eye_Position);

													auto Compensate_Angles = [&](float* Angles, float* Direction) -> void
													{
														Weapon_Spread = -1.f;

														using Primary_Attack_Type = void(__thiscall**)(void* Weapon);

														(*Primary_Attack_Type(*(unsigned __int32*)Weapon + 856))(Weapon);

														float Spread[3] =
														{
															-0.041726127f * Weapon_Spread,

															-0.015735209f * Weapon_Spread,

															1.f
														};

														Vector_Normalize(Spread);

														float Length = 1.f - __builtin_powf(Spread[0], 2.f);

														float Forward[3];

														Angle_Vectors(Angles, Forward, nullptr, nullptr);

														float Rotation[2] =
														{
															max(1e-45f, __builtin_sqrtf(Length - __builtin_powf(Forward[2], 2.f))),

															Forward[2] - (Forward[2] - __builtin_copysignf(__builtin_sqrtf(Length), Forward[2])) * (Rotation[0] == 1e-45f)
														};

														float* Recoil = (float*)((unsigned __int32)Local_Player + 2992);

														Angles[0] = Compress_Angle(180.f - __builtin_atan2f(Spread[1] * Rotation[0] - Spread[2] * Rotation[1], Spread[1] * Rotation[1] + Spread[2] * Rotation[0]) * 180.f / 3.1415927f - Recoil[0] * 2.f, 65536);

														Angles[1] = Compress_Angle(180.f + __builtin_atan2f(Spread[0] * Forward[0] + Forward[1] * Rotation[0], Forward[0] * Rotation[0] - Spread[0] * Forward[1]) * 180.f / 3.1415927f - Recoil[1] * 2.f, 65536);

														Angles[2] = Compress_Angle(180.f - Recoil[2] * 2.f, 256);

														if (Direction != nullptr)
														{
															float Bullet_Angles[3] =
															{
																Angles[0] + Recoil[0] * 2.f,

																Angles[1] + Recoil[1] * 2.f,

																Angles[2] + Recoil[2] * 2.f,
															};

															float Right[3];

															float Up[3];

															Angle_Vectors(Bullet_Angles, Forward, Right, Up);

															Direction[0] = Forward[0] + Spread[0] * Right[0] + Spread[1] * Up[0];

															Direction[1] = Forward[1] + Spread[0] * Right[1] + Spread[1] * Up[1];

															Direction[2] = Forward[2] + Spread[0] * Right[2] + Spread[1] * Up[2];
														}

														Weapon_Spread = 0.f;
													};

													using Get_Weapon_Data_Type = void*(__thiscall*)(void* Weapon);

													float Weapon_Range = *(float*)((unsigned __int32)Get_Weapon_Data_Type(604037872)(Weapon) + 2020);

													Recent_Player_Data_Number = 0;

													// Hitscan_Time_Limit (ms): once the scan has taken this long, the remaining targets only get
													// their main point tested (one trace), not Body_Aim_Lethal and the hitscan points (up to 20)

													double Scan_Start = Statistics_Perf_Now();

													auto Scan_Over_Limit = [&]() -> __int8
													{
														if (Interface_Hitscan_Time_Limit.Floating_Point <= 0.f)
														{
															return 0;
														}

														return Statistics_Perf_Now() - Scan_Start > Interface_Hitscan_Time_Limit.Floating_Point;
													};

													Traverse_Sorted_Target_List_Label:
													{
														if (Target_Number != Sorted_Target_List.size())
														{
															Target_Structure* Target = &Sorted_Target_List.at(Target_Number);

															if (Target->Valid == 1)
															{
																Redirected_Compute_Torso_Rotation((void*)(*(unsigned __int32*)((unsigned __int32)Target->Self + 3968) - 148));

																using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);

																float Bones[128][3][4];

																// Rebuilt, not the frame's cached bones: the torso rotation set just above (the resolver's angle)
																// is only in a fresh setup, as in Lag_Records_Setup_Bones

																Lag_Records_Force_Bones(Target->Self);

																if (Setup_Bones_Type(604209888)((void*)((unsigned __int32)Target->Self + 4), Bones, sizeof(Bones) / sizeof(Bones[0]), 524032, Global_Variables->Time) == 1)
																{
																	// Body aim: 1 = always, 2 = after Body_Aim_Misses head misses on this target (reset when I kill him).
																	// The body sits on the player's origin, so desync / resolver errors barely move it.

																	Player_Data_Structure* Aim_Player_Data = &Players_Data[*(__int32*)((unsigned __int32)Target->Self + 80)];

																	__int8 Aim_Body = 0;

																	if (Interface_Body_Aim.Integer == 1)
																	{
																		Aim_Body = 1;
																	}
																	else
																	{
																		if (Interface_Body_Aim.Integer == 2)
																		{
																			Aim_Body = Aim_Player_Data->Head_Misses >= Interface_Body_Aim_Misses.Integer;
																		}

																		// Body_Aim 3: per enemy, whichever of head and body took more health per registered
																		// shot. Log 20:40 (sexregation): head aim 14.1 per shot, body aim 23.8; against
																		// the AresWare players (ninth round) it was the other way round, so it is learned.
																		// Each side starts with a prior worth 2 shots (head 20 per shot, body 15), so a
																		// few early misses don't decide it and the head gets tried first.

																		if (Interface_Body_Aim.Integer == 3)
																		{
																			float Head_Average = (Aim_Player_Data->Aim_Head_Damage + 40.f) / (Aim_Player_Data->Aim_Head_Shots + 2.f);

																			float Body_Average = (Aim_Player_Data->Aim_Body_Damage + 30.f) / (Aim_Player_Data->Aim_Body_Shots + 2.f);

																			Aim_Body = Body_Average > Head_Average;
																		}

																		// Headshot_Only: body damage doesn't count on this server

																		if (Headshot_Only_Active() == 1)
																		{
																			Aim_Body = 0;
																		}
																	}

																	auto Perform_Trace = [&](float* Direction) -> __int8
																	{
																		struct alignas(4) Ray_Structure
																		{
																			__int8 Additional_Bytes[50];
																		};

																		struct Filter_Structure
																		{
																			void* Table;

																			void* Skip;

																			__int8 Additional_Bytes[4];
																		};

																		struct Trace_Structure
																		{
																			__int8 Additional_Bytes_1[68];

																			__int32 Group;

																			__int8 Additional_Bytes_2[4];

																			void* Entity;

																			__int8 Additional_Bytes_3[4];
																		};

																		using Perform_Trace_Type = void(__thiscall*)(void* Tracer, Ray_Structure* Ray, __int32 Mask, Filter_Structure* Filter, Trace_Structure* Trace);

																		using Initialize_Ray_Type = void(__thiscall*)(Ray_Structure* Ray, float* Start, float* End);

																		Ray_Structure Ray;

																		Vector_Normalize(Direction);

																		if (Interface_Autowall.Integer == 1)
																		{
																			// Run the game's own penetration logic along the real bullet path (spread included)

																			__int32 Autowall_Group;

																			__int8 Autowall_Penetrated;

																			float Autowall_Damage_Value = Autowall_Damage(Eye_Position, Direction, Local_Player, Weapon, Target->Self, &Autowall_Group, &Autowall_Penetrated);

																			if (Autowall_Damage_Value <= 0.f)
																			{
																				return 0;
																			}

																			Autowall_Damage_Value = Autowall_Apply_Armor(Autowall_Damage_Value, Autowall_Group, Weapon, Target->Self);

																			if (Autowall_Penetrated == 1)
																			{
																				if (Autowall_Damage_Value < Autowall_Required_Damage(Target->Self))
																				{
																					return 0;
																				}
																			}

																			if (Interface_Aim_Intersection.Integer == 0)
																			{
																				if (Aim_Body == 1)
																				{
																					// Body / hitscan: chest, stomach, arms, legs

																					if (Autowall_Group < 2 || Autowall_Group > 7)
																					{
																						return 0;
																					}
																				}
																				else
																				{
																					if (Autowall_Group != 1)
																					{
																						return 0;
																					}
																				}
																			}

																			Autowall_Last_Damage = Autowall_Damage_Value;

																			Autowall_Last_Penetrated = Autowall_Penetrated;

																			return 1;
																		}

																		Autowall_Last_Damage = 0.f;

																		Autowall_Last_Penetrated = 0;

																		float End[3]
																		{
																			Eye_Position[0] + Direction[0] * Weapon_Range,

																			Eye_Position[1] + Direction[1] * Weapon_Range,

																			Eye_Position[2] + Direction[2] * Weapon_Range
																		};

																		Initialize_Ray_Type(537380224)(&Ray, Eye_Position, End);

																		Filter_Structure Filter = { (void*)607282692, Local_Player };

																		Trace_Structure Trace;

																		Perform_Trace_Type(537565888)((void*)540446304, &Ray, 1174421515, &Filter, &Trace);

																		using Clip_Trace = void(__cdecl*)(float* Start, float* End, __int32 Mask, Filter_Structure* Filter, Trace_Structure* Trace);

																		End[0] += Direction[0] * 40.f;

																		End[1] += Direction[1] * 40.f;

																		End[2] += Direction[2] * 40.f;

																		Clip_Trace(605426672)(Eye_Position, End, 1174421515, &Filter, &Trace);

																		if (Trace.Entity == Target->Self)
																		{
																			if (Interface_Aim_Intersection.Integer == 0)
																			{
																				if (Aim_Body == 1)
																				{
																					// Same groups as the autowall path: chest, stomach, arms, legs

																					return Trace.Group >= 2 && Trace.Group <= 7;
																				}

																				return Trace.Group == 1;
																			}

																			return 1;
																		}

																		return 0;
																	};

																	using Get_Studio_Header_Type = void*(__thiscall*)(void* Entity);

																	void* Studio_Header = *(void**)Get_Studio_Header_Type(604188448)(Target->Self);

																	void* Hitbox_Set = (void*)((unsigned __int32)Studio_Header + *(__int32*)((unsigned __int32)Studio_Header + 176));

																	float* Hitbox_Minimum = (float*)((unsigned __int32)Hitbox_Set + 836);

																	float* Hitbox_Maximum = (float*)((unsigned __int32)Hitbox_Set + 848);

																	float Hitbox_Center[3]
																	{
																		(Hitbox_Minimum[0] + Hitbox_Maximum[0]) / 2.f,

																		(Hitbox_Minimum[1] + Hitbox_Maximum[1]) / 2.f,

																		(Hitbox_Minimum[2] + Hitbox_Maximum[2]) / 2.f
																	};

																	float Hitbox_Z_Vertices[8]
																	{
																		Bones[14][2][0] * Hitbox_Minimum[0] + Bones[14][2][1] * Hitbox_Minimum[1] + Bones[14][2][2] * Hitbox_Minimum[2],

																		Bones[14][2][0] * Hitbox_Maximum[0] + Bones[14][2][1] * Hitbox_Minimum[1] + Bones[14][2][2] * Hitbox_Minimum[2],

																		Bones[14][2][0] * Hitbox_Minimum[0] + Bones[14][2][1] * Hitbox_Maximum[1] + Bones[14][2][2] * Hitbox_Minimum[2],

																		Bones[14][2][0] * Hitbox_Minimum[0] + Bones[14][2][1] * Hitbox_Minimum[1] + Bones[14][2][2] * Hitbox_Maximum[2],

																		Bones[14][2][0] * Hitbox_Maximum[0] + Bones[14][2][1] * Hitbox_Maximum[1] + Bones[14][2][2] * Hitbox_Minimum[2],

																		Bones[14][2][0] * Hitbox_Maximum[0] + Bones[14][2][1] * Hitbox_Minimum[1] + Bones[14][2][2] * Hitbox_Maximum[2],

																		Bones[14][2][0] * Hitbox_Minimum[0] + Bones[14][2][1] * Hitbox_Maximum[1] + Bones[14][2][2] * Hitbox_Maximum[2],

																		Bones[14][2][0] * Hitbox_Maximum[0] + Bones[14][2][1] * Hitbox_Maximum[1] + Bones[14][2][2] * Hitbox_Maximum[2]
																	};

																	float* Hitbox_Z_Extremes[2];

																	std::tie(Hitbox_Z_Extremes[0], Hitbox_Z_Extremes[1]) = std::minmax_element(Hitbox_Z_Vertices, &Hitbox_Z_Vertices[sizeof(Hitbox_Z_Vertices) / sizeof(Hitbox_Z_Vertices[0])]);

																	float Target_Origin[3] =
																	{
																		Bones[14][0][0] * Hitbox_Center[0] + Bones[14][0][1] * Hitbox_Center[1] + Bones[14][0][2] * Hitbox_Center[2] + Bones[14][0][3],

																		Bones[14][1][0] * Hitbox_Center[0] + Bones[14][1][1] * Hitbox_Center[1] + Bones[14][1][2] * Hitbox_Center[2] + Bones[14][1][3],

																		*Hitbox_Z_Extremes[0] + (*Hitbox_Z_Extremes[1] - *Hitbox_Z_Extremes[0]) * Interface_Aim_Height.Floating_Point + Bones[14][2][3]
																	};

																	// World-space center of the hitbox of this group closest to the root bone; 0 if the model has none.
																	// Hitbox set: +4 count, +8 offset of the hitboxes; each hitbox is 68 bytes: bone, group, min[3], max[3], ...

																	auto Find_Group_Point = [&](__int32 Group, float* World_Point) -> __int8
																	{
																		__int32 Hitbox_Count = *(__int32*)((unsigned __int32)Hitbox_Set + 4);

																		unsigned __int32 Hitboxes = (unsigned __int32)Hitbox_Set + *(__int32*)((unsigned __int32)Hitbox_Set + 8);

																		unsigned __int32 Group_Hitbox = 0;

																		__int32 Group_Bone = sizeof(Bones) / sizeof(Bones[0]);

																		__int32 Hitbox_Number = 0;

																		Traverse_Hitboxes_Label:
																		{
																			if (Hitbox_Number < Hitbox_Count)
																			{
																				if (Hitbox_Number < 64)
																				{
																					unsigned __int32 Hitbox = Hitboxes + Hitbox_Number * 68;

																					__int32 Bone = *(__int32*)Hitbox;

																					if (*(__int32*)(Hitbox + 4) == Group)
																					{
																						if (Bone >= 0)
																						{
																							if (Bone < Group_Bone)
																							{
																								Group_Bone = Bone;

																								Group_Hitbox = Hitbox;
																							}
																						}
																					}

																					Hitbox_Number += 1;

																					goto Traverse_Hitboxes_Label;
																				}
																			}
																		}

																		if (Group_Hitbox == 0)
																		{
																			return 0;
																		}

																		float* Group_Minimum = (float*)(Group_Hitbox + 8);

																		float* Group_Maximum = (float*)(Group_Hitbox + 20);

																		float Group_Center[3] =
																		{
																			(Group_Minimum[0] + Group_Maximum[0]) / 2.f,

																			(Group_Minimum[1] + Group_Maximum[1]) / 2.f,

																			(Group_Minimum[2] + Group_Maximum[2]) / 2.f
																		};

																		World_Point[0] = Bones[Group_Bone][0][0] * Group_Center[0] + Bones[Group_Bone][0][1] * Group_Center[1] + Bones[Group_Bone][0][2] * Group_Center[2] + Bones[Group_Bone][0][3];

																		World_Point[1] = Bones[Group_Bone][1][0] * Group_Center[0] + Bones[Group_Bone][1][1] * Group_Center[1] + Bones[Group_Bone][1][2] * Group_Center[2] + Bones[Group_Bone][1][3];

																		World_Point[2] = Bones[Group_Bone][2][0] * Group_Center[0] + Bones[Group_Bone][2][1] * Group_Center[1] + Bones[Group_Bone][2][2] * Group_Center[2] + Bones[Group_Bone][2][3];

																		return 1;
																	};

																	// Body_Aim_Lethal: if a body shot is predicted to finish him, take it instead of the head.
																	// Health comes from player_hurt events; armor (unless he was seen with 0) scales the damage down.

																	__int8 Lethal = 0;

																	float Lethal_Damage = 0.f;

																	__int32 Target_Health = Aim_Player_Data->Health <= 0 ? 100 : Aim_Player_Data->Health;

																	if (Interface_Body_Aim_Lethal.Integer == 1 && Scan_Over_Limit() == 0 && Headshot_Only_Active() == 0)
																	{
																		if (Aim_Body == 0)
																		{
																			static __int32 Lethal_Groups[2] = { 3, 2 };

																			__int32 Lethal_Group_Number = 0;

																			Lethal_Groups_Label:
																			{
																				if (Lethal_Group_Number != sizeof(Lethal_Groups) / sizeof(Lethal_Groups[0]))
																				{
																					float Lethal_Point[3];

																					if (Find_Group_Point(Lethal_Groups[Lethal_Group_Number], Lethal_Point) == 1)
																					{
																						float Lethal_Direction[3] =
																						{
																							Lethal_Point[0] - Eye_Position[0],

																							Lethal_Point[1] - Eye_Position[1],

																							Lethal_Point[2] - Eye_Position[2]
																						};

																						Vector_Normalize(Lethal_Direction);

																						__int32 Lethal_Hit_Group;

																						__int8 Lethal_Penetrated;

																						float Point_Damage = Autowall_Damage(Eye_Position, Lethal_Direction, Local_Player, Weapon, Target->Self, &Lethal_Hit_Group, &Lethal_Penetrated);

																						Point_Damage = Autowall_Apply_Armor(Point_Damage, Lethal_Hit_Group, Weapon, Target->Self);

																						if (Lethal_Hit_Group < 2 || Lethal_Hit_Group > 7)
																						{
																							Point_Damage = 0.f;
																						}

																						if (Lethal_Penetrated == 1)
																						{
																							if (Interface_Autowall.Integer == 0)
																							{
																								Point_Damage = 0.f;
																							}
																						}

																						if (Point_Damage >= Target_Health)
																						{
																							if (Point_Damage > Lethal_Damage)
																							{
																								Lethal = 1;

																								Lethal_Damage = Point_Damage;

																								Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Lethal_Point);
																							}
																						}
																					}

																					Lethal_Group_Number += 1;

																					goto Lethal_Groups_Label;
																				}
																			}

																			Aim_Body = Lethal;
																		}
																	}

																	// Lag records (Backtrack, Safe_Point): head points on his usable records, tested against
																	// the boxes of every resolver angle. Found: that point and that record's tick. Not found:
																	// the code below tries his newest update as before, except that Safe_Point 2 lets it
																	// shoot the body only (hitscan fallback).

																	__int8 Record_Found = 0;

																	__int8 Record_Override = 0;

																	__int8 Head_Disallowed = 0;

																	Lag_Records_Aim_Structure Record_Aim;

																	__int32 Record_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

																	if (Records_Enabled == 1 && Aim_Body == 0 && Scan_Over_Limit() == 0)
																	{
																		__int32 Record_Resolver = Lag_Records_Resolver_Index(Target->Self, Record_Number, &Record_Override);

																		if (Record_Resolver >= 0)
																		{
															Record_Found = Lag_Records_Scan_Head(Target->Self, Record_Number, Eye_Position, Local_Player, Weapon, Record_Resolver, Record_Valid, &Record_Aim);

																			if (Record_Found == 1)
																			{
																				float Original_Point[3] = { Target_Origin[0], Target_Origin[1], Target_Origin[2] };
																				Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Record_Aim.Point);

																				// My hitbox math against the game's own trace, on his newest update: the bones the game has
																				// now are the ones stored for this angle. Logged in Get_Statistics.

																				if (Record_Aim.Age == 0 && Record_Override == 0)
																				{
																					float Check_Direction[3] = { Record_Aim.Point[0] - Eye_Position[0], Record_Aim.Point[1] - Eye_Position[1], Record_Aim.Point[2] - Eye_Position[2] };

																					Vector_Normalize(Check_Direction);

																					__int32 Check_Group;

																					__int8 Check_Penetrated;

																					float Check_Damage = Autowall_Damage(Eye_Position, Check_Direction, Local_Player, Weapon, Target->Self, &Check_Group, &Check_Penetrated);
																					if (Check_Damage <= 0.f || Check_Group != 1)
																					{
																						Record_Found = 0;
																						Head_Disallowed = Interface_Safe_Point.Integer == 2;
																						Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Original_Point);
																					}
																					if (Check_Damage > 0.f)
																					{
																						Statistics_Hitbox_Checks += 1;

																						Statistics_Hitbox_Agree += Check_Group == 1;

																						Lag_Records_On_Check(Check_Group == 1);
																					}
																				}
																			}
																			else
																			{
																				Head_Disallowed = Interface_Safe_Point.Integer == 2;
																			}
																		}
																	}

																	if (Aim_Body == 1)
																	{
																		if (Lethal == 0)
																		{
																			// Stomach (closest to the root bone, so desync barely moves it), chest if there is none

																			if (Find_Group_Point(3, Target_Origin) == 0)
																			{
																				if (Find_Group_Point(2, Target_Origin) == 0)
																				{
																					Aim_Body = 0;
																				}
																			}
																		}
																	}

																	// Hitscan (needs Autowall): if the chosen point can't be hit, even through walls, scan stomach, chest
																	// and legs and take the one that does the most damage. Without it a blocked head means no shot at all.

																	__int8 Skip_Target = 0;

																	if (Interface_Autowall.Integer == 1 && Record_Found == 0)
																	{
																		auto Scan_Point = [&](float* Point, __int32* Group) -> float
																		{
																			float Scan_Direction[3] =
																			{
																				Point[0] - Eye_Position[0],

																				Point[1] - Eye_Position[1],

																				Point[2] - Eye_Position[2]
																			};

																			Vector_Normalize(Scan_Direction);

																			__int8 Scan_Penetrated;

																			float Scan_Damage = Autowall_Damage(Eye_Position, Scan_Direction, Local_Player, Weapon, Target->Self, Group, &Scan_Penetrated);

																			Scan_Damage = Autowall_Apply_Armor(Scan_Damage, *Group, Weapon, Target->Self);

																			if (Scan_Penetrated == 1)
																			{
																				if (Scan_Damage < Autowall_Required_Damage(Target->Self))
																				{
																					return 0.f;
																				}
																			}

																			return Scan_Damage;
																		};

																		__int32 Chosen_Group;

																		float Chosen_Damage = Scan_Point(Target_Origin, &Chosen_Group);

																		__int8 Chosen_Ok = 0;

																		if (Chosen_Damage > 0.f)
																		{
																			if (Aim_Body == 0)
																			{
																				Chosen_Ok = Chosen_Group == 1;
																			}
																			else
																			{
																				Chosen_Ok = Chosen_Group >= 2 && Chosen_Group <= 7;
																			}
																		}

																		if (Chosen_Ok == 0)
																		{
																			Skip_Target = 1;

																			if (Interface_Hitscan.Integer == 1 && Scan_Over_Limit() == 0)
																			{
																				if (Aim_Body == 0)
																				{
																					// Head edge points: Hitscan_Point_Scale of the way from the center to each of the 6 faces
																					// and the 8 corners of the head box (corners reach around wall edges the faces miss)

																					float Point_Scale = std::clamp(Interface_Hitscan_Point_Scale.Floating_Point, 0.f, 1.f);

																					float Head_Extents[3] =
																					{
																						(Hitbox_Maximum[0] - Hitbox_Minimum[0]) / 2.f * Point_Scale,

																						(Hitbox_Maximum[1] - Hitbox_Minimum[1]) / 2.f * Point_Scale,

																						(Hitbox_Maximum[2] - Hitbox_Minimum[2]) / 2.f * Point_Scale
																					};

																					float Best_Head_Damage = 0.f;

																					float Best_Head_Point[3];

																					__int32 Point_Number = 0;

																					Head_Points_Label:
																					{
																						if (Point_Number != 14)
																						{
																							float Local_Point[3] = { Hitbox_Center[0], Hitbox_Center[1], Hitbox_Center[2] };

																							if (Point_Number < 6)
																							{
																								Local_Point[Point_Number / 2] += (Point_Number % 2 == 0 ? 1.f : -1.f) * Head_Extents[Point_Number / 2];
																							}
																							else
																							{
																								__int32 Corner = Point_Number - 6;

																								Local_Point[0] += ((Corner & 1) == 0 ? 1.f : -1.f) * Head_Extents[0];

																								Local_Point[1] += ((Corner & 2) == 0 ? 1.f : -1.f) * Head_Extents[1];

																								Local_Point[2] += ((Corner & 4) == 0 ? 1.f : -1.f) * Head_Extents[2];
																							}

																							float World_Point[3] =
																							{
																								Bones[14][0][0] * Local_Point[0] + Bones[14][0][1] * Local_Point[1] + Bones[14][0][2] * Local_Point[2] + Bones[14][0][3],

																								Bones[14][1][0] * Local_Point[0] + Bones[14][1][1] * Local_Point[1] + Bones[14][1][2] * Local_Point[2] + Bones[14][1][3],

																								Bones[14][2][0] * Local_Point[0] + Bones[14][2][1] * Local_Point[1] + Bones[14][2][2] * Local_Point[2] + Bones[14][2][3]
																							};

																							__int32 Point_Group;

																							float Point_Damage = Scan_Point(World_Point, &Point_Group);

																							if (Point_Group == 1)
																							{
																								if (Point_Damage > Best_Head_Damage)
																								{
																									Best_Head_Damage = Point_Damage;

																									Byte_Manager::Copy_Bytes(1, Best_Head_Point, sizeof(Best_Head_Point), World_Point);
																								}
																							}

																							Point_Number += 1;

																							goto Head_Points_Label;
																						}
																					}

																					if (Best_Head_Damage > 0.f)
																					{
																						Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Best_Head_Point);

																						Skip_Target = 0;

																						goto Hitscan_Done_Label;
																					}
																				}

																				// Headshot_Only: no body fallback, the target is skipped (Skip_Target is still 1)

																				if (Headshot_Only_Active() == 1)
																				{
																					goto Hitscan_Done_Label;
																				}

																				static __int32 Scan_Groups[4] = { 3, 2, 6, 7 };

																				float Best_Damage = 0.f;

																				float Best_Point[3];

																				__int32 Group_Number = 0;

																				Scan_Groups_Label:
																				{
																					if (Group_Number != sizeof(Scan_Groups) / sizeof(Scan_Groups[0]))
																					{
																						float Scan_World[3];

																						if (Find_Group_Point(Scan_Groups[Group_Number], Scan_World) == 1)
																						{
																							__int32 Scan_Group;

																							float Scan_Damage = Scan_Point(Scan_World, &Scan_Group);

																							if (Scan_Group >= 2)
																							{
																								if (Scan_Group <= 7)
																								{
																									if (Scan_Damage > Best_Damage)
																									{
																										Best_Damage = Scan_Damage;

																										Byte_Manager::Copy_Bytes(1, Best_Point, sizeof(Best_Point), Scan_World);
																									}
																								}
																							}
																						}

																						Group_Number += 1;

																						goto Scan_Groups_Label;
																					}
																				}

																				if (Best_Damage > 0.f)
																				{
																					Byte_Manager::Copy_Bytes(1, Target_Origin, sizeof(Target_Origin), Best_Point);

																					Aim_Body = 1;

																					Skip_Target = 0;
																				}
																			}
																		}
																	}

																	Hitscan_Done_Label:

																	// Safe_Point 2: no head shot without a safe point (a body point from the hitscan is fine)

																	if (Head_Disallowed == 1 && Aim_Body == 0)
																	{
																		Skip_Target = 1;
																	}

																	float Direction[3] =
																	{
																		Target_Origin[0] - Eye_Position[0],

																		Target_Origin[1] - Eye_Position[1],

																		Target_Origin[2] - Eye_Position[2]
																	};

																	float Angles[3] =
																	{
																		__builtin_atan2f(-Direction[2], __builtin_hypotf(Direction[0], Direction[1])) * 180.f / 3.1415927f,

																		__builtin_atan2f(Direction[1], Direction[0]) * 180.f / 3.1415927f
																	};

																	if (Skip_Target == 0)
																	{
																		Compensate_Angles(Angles, Direction);
																	}

																	// A record shot is checked with my hitbox math (the game's trace only knows where he is now),
																	// along the real bullet direction that Compensate_Angles returned

																	__int8 Can_Shoot = 0;

																	if (Skip_Target == 0)
																	{
																		if (Record_Found == 1)
																		{
																			Vector_Normalize(Direction);

																			Can_Shoot = Lag_Records_Verify(&Record_Aim, Eye_Position, Direction);

																			Autowall_Last_Damage = Record_Aim.Damage;

																			Autowall_Last_Penetrated = Record_Aim.Penetrated;
																		}
																		else
																		{
																			Can_Shoot = Perform_Trace(Direction);
																		}
																	}

																	if (Can_Shoot == 1)
																	{
																		__int32 Shot_Tick = Record_Found == 1 ? Record_Tick(Record_Aim.Simulation_Time) : Target->Tick_Number;

																		Command->Tick_Number = Shot_Tick;

																		Byte_Manager::Copy_Bytes(1, Command->Angles, sizeof(Command->Angles), Angles);

																		In_Attack = Command->Buttons |= 1;

																		{
																			__int32 Statistics_Target_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

																			Player_Data_Structure* Statistics_Player_Data = &Players_Data[Statistics_Target_Number];

																			__int8 Statistics_Has_Angle = 0;

																			float Statistics_Angle = 0.f;

																			__int8 Statistics_Memorized = 0;

																			if (Aim_Body == 0)
																			{
																				if (Interface_Bruteforce.Integer == 1)
																				{
																					if (Statistics_Player_Data->Priority != -2)
																					{
																						Statistics_Has_Angle = 1;

																						if (Statistics_Player_Data->Memory_Tolerance == 0)
																						{
																							Statistics_Angle = Bruteforce_Angles[Statistics_Player_Data->Shots_Fired];
																						}
																						else
																						{
																							Statistics_Angle = Statistics_Player_Data->Memorized_Y;

																							Statistics_Memorized = 1;
																						}
																					}
																				}
																			}

																			// Resolver_No_Choke: the angle came from the hint, not from the bruteforce

																			if (Record_Found == 1 && Record_Override == 1 && Statistics_Has_Angle == 1)
																			{
																				Statistics_Angle = Bruteforce_Angles[Record_Aim.Candidate];

																				Statistics_Memorized = 0;
																			}

																							Statistics_Shot_Structure* Recorded_Shot = Statistics_Record_Shot(Statistics_Target_Number, Aim_Body, Autowall_Last_Penetrated, Autowall_Last_Damage, Statistics_Has_Angle, Statistics_Angle, Statistics_Memorized, Global_Variables->Time, Latency, Interpolation_Time, Global_Variables->Tick_Number - Shot_Tick, __builtin_sqrtf(Target->Distance), Lethal, Lethal_Damage, Target_Health);

																			Recorded_Shot->Stale = Target->Stale;

																			Statistics_Set_Shot_Ray(Recorded_Shot, Eye_Position, Direction);

																			if (Statistics_Has_Angle == 1 && Statistics_Memorized == 0)
																			{
																				Recorded_Shot->Angle_Index = Record_Found == 1 && Record_Override == 1 ? Record_Aim.Candidate : Statistics_Player_Data->Shots_Fired;
																			}

																			if (Record_Found == 1)
																			{
																				Recorded_Shot->Record_Path = 1;

																				Recorded_Shot->Record_Age = Record_Aim.Age;

																				Recorded_Shot->Shot_Record = Record_Aim.Shot;

																				Recorded_Shot->Safe_Covered = (__int8)Record_Aim.Covered;

																				Recorded_Shot->Safe_Total = (__int8)Record_Aim.Total;

																				Recorded_Shot->Override = Record_Override;
																			}
																		}

																		// The resolver only learns from head shots: a body miss says nothing about his real angle.
																		// A shot on the no-choke hint leaves the bruteforce where it is (it didn't try its angle).

																		if (Interface_Bruteforce.Integer * (Aim_Body == 0) == 1 && Record_Override == 0)
																		{
																			__int32 Player_Data_Number = *(__int32*)((unsigned __int32)Target->Self + 80);

																			Player_Data_Structure* Player_Data = &Players_Data[Player_Data_Number];

																			if (Player_Data->Priority != -2)
																			{
																				Recent_Player_Data_Number = Player_Data_Number;

																				Byte_Manager::Copy_Bytes(1, &Previous_Recent_Player_Data, sizeof(Previous_Recent_Player_Data), Player_Data);

																				Bruteforce_Shot_Index[Player_Data_Number] = Player_Data->Shots_Fired;

																				if (Player_Data->Memory_Tolerance == 0)
																				{
																					if (Player_Data->Tolerance == 0)
																					{
																						// This shot is already pending and counts as a miss of its angle (Bruteforce_Next_Angle),
																						// so the angle only stays when it is clearly his best

																						Player_Data->Shots_Fired = Bruteforce_Next_Angle(Player_Data_Number, Player_Data->Shots_Fired, 1);

																						Player_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
																					}
																					else
																					{
																						Player_Data->Tolerance -= 1;
																					}
																				}
																				else
																				{
																					Player_Data->Memory_Tolerance -= 1;
																				}
																			}
																		}

																		goto Found_Target_Label;
																	}
																}
															}

															Target_Number += 1;

															goto Traverse_Sorted_Target_List_Label;

															Found_Target_Label:
															{

															}
														}
													}

													// Extrapolate: nobody could be shot at a record. A target whose last update moved him over 64
													// units broke lag compensation: the server won't move him back to the record, it keeps him where
													// his latest packet put him. His packets arrive one choke cycle apart, so when my shot arrives
													// (his update's age + my latency later) he is a whole number of cycles further along his path.
													// Aim at his pelvis moved along his path by that many cycles: gravity, his strafe arc, a bhop
													// where he lands, a slide along a wall (Boost_Combat_Policy::Simulate_Motion); see below for
													// how the number of cycles is chosen and when the shot waits for a clearer moment.

													// Headshot_Only: the head is led instead of the pelvis (a body hit does nothing there).
													// Log 22:14 (reed bhopping at 600-1300 u/s, breaking lag compensation on almost every
													// update): with this off nothing else could shoot him, 2 shots in 30 s. It grades itself
													// No per-opponent cooldown since the thirty-ninth round (see Statistics_Extrapolate_Result).

													if (In_Attack == 0 && Interface_Extrapolate.Integer == 1)
													{
														for (Target_Structure& Candidate : Sorted_Target_List)
														{
															__int32 Candidate_Number = *(__int32*)((unsigned __int32)Candidate.Self + 80);

															if (Candidate_Number <= 0 || Candidate_Number >= 65)
															{
																continue;
															}

															Player_Data_Structure* Candidate_Data = &Players_Data[Candidate_Number];

															if (Candidate_Data->Updated == 0 || Candidate_Data->Will_Break == 0)
															{
																continue;
															}

															// Headshot-only: no led head shots from far away (Extrapolate_Maximum_Distance)
															if (Headshot_Only_Active() == 1 && Interface_Extrapolate_Maximum_Distance.Floating_Point > 0.f)
															{
																float Far = Interface_Extrapolate_Maximum_Distance.Floating_Point;
																if (__builtin_powf(Candidate_Data->Update_Origin[0] - Local_Origin[0], 2.f) + __builtin_powf(Candidate_Data->Update_Origin[1] - Local_Origin[1], 2.f) + __builtin_powf(Candidate_Data->Update_Origin[2] - Local_Origin[2], 2.f) > Far * Far)
																{
																	continue;
																}
															}

															// Twenty-third round: when the server will next move him. It runs his choked commands only when the
															// packet carrying them arrives; until then he stands where his last packet left him. My shot meets him
															// after the update's age here plus my round trip: before his next packet (he is exactly at his update),
															// or a whole number of his cycles later. Log 23:01-23:51: the continuous lead hit the head 4 of 175
															// times; at 1.5 of his cycles (between two of his positions) 0 of 37.
															// His cycle: the mean of his choked updates (Post_Data_Update), or his last break's before there is one.

															float Interval = Global_Variables->Interval_Per_Tick;

															float Update_Cycle = Candidate_Data->Update_Cycle_Time > 0.f ? Candidate_Data->Update_Cycle_Time : (Candidate_Data->Choked_Ticks + 1) * Interval;

															float Cycle_Ticks = Candidate_Data->Cycle_Samples != 0 ? Candidate_Data->Cycle_Mean_Ticks : (float)max(1, Candidate_Data->Break_Ticks);

															float Cycle_Deviation = Candidate_Data->Cycle_Samples != 0 ? Candidate_Data->Cycle_Deviation_Ticks : 1.f;

															// Sending (almost) every command: there is no rhythm to time

															if (Cycle_Ticks < 2.f)
															{
																continue;
															}

															float Cycle = Cycle_Ticks * Interval;

															float Age = Global_Variables->Real_Time - Candidate_Data->Update_Real_Time;

															if (Age < 0.f)
															{
																continue;
															}

															if (Boost_Combat_Policy::Extrapolation_Reliable(Candidate_Data->Velocity_Similarity, Candidate_Data->Velocity_Samples) == 0)
															{
																continue;
															}

															// Thirty-ninth round: the time from his update to my shot on the server is measured on the server's
															// clock: my command's tickbase (Statistics_Server_Time, when the server runs this shot) minus his
															// simulation time (when the server ran his last packet). That is what PREDICT CHECK grades against.
															// Age + latency missed the snapshot interval, my frame and the jitter of GetLatency: paired with
															// their checks, the real time was +9 ms (median) later on 16 Nov and +100 ms on 18-19 Nov, so the
															// packet count came out one short (real - predicted: +1 in 24 of 62, right in 13). The old estimate
															// stays as the fallback when the tickbase isn't usable, and both go in the PREDICT line.

															float Elapsed_Latency = Age + Latency + Hide_Shot_Active * Interval;

															float Elapsed_Server = Statistics_Server_Time + Hide_Shot_Active * Interval - Candidate_Data->Update_Simulation_Time;

															// He can't have been processed later than I saw him: under Age (or over a second) the clocks disagree

															auto Timing = Prediction_Timing(Age, Elapsed_Server, Elapsed_Latency, Statistics_Server_Time_Fallback == 0, Boost_Combat_Policy::Packet_Sigma_Net(Interval));
															if (!Timing.Valid) continue;
															__int8 Server_Clock = Timing.Server_Clock;

															float Elapsed = Timing.Elapsed;

															float Sigma_Cycle = Boost_Combat_Policy::Packet_Sigma_Cycle(Cycle_Deviation, Interval);

													float Speed = __builtin_hypotf(Candidate_Data->Update_Velocity[0], Candidate_Data->Update_Velocity[1]);

													float Temporal_Speed = __builtin_sqrtf(Speed * Speed + Candidate_Data->Update_Velocity[2] * Candidate_Data->Update_Velocity[2]);

													float Lead_Calibration_Ticks = Candidate_Data->Prediction_Lead_Calibration.Applied_Ticks();

													__int8 Lead_Head = Headshot_Only_Active();

															// Extrapolate_Mode 2 (forty-third round): the distribution, once 8 of his packet groups are known.
															// Mode 1, and mode 2 before that: the single guess below.

															__int8 Distribution = Interface_Extrapolate_Mode.Integer == 2 && Candidate_Data->Cycle_History_Count >= 8;

															Boost_Combat_Policy::Packet_Phase_Result Phase = { 0, 0.f, 0, 0.f };

															float Temporal_Confidence = 0.f;

															float Lead = 0.f;

															if (Distribution == 0)
															{
																// Fire only where the number of his packets before my shot is fairly certain, and not when a clearer
																// moment comes within the next ticks (overdue updates give no confidence: he left his rhythm)

																float Minimum_Confidence = std::clamp(Interface_Extrapolate_Minimum_Confidence.Floating_Point, 0.f, 1.f);

																if (Boost_Combat_Policy::Packet_Phase_Fire_Now(Elapsed, Age, Cycle, Sigma_Cycle, Timing.Sigma, Interval, 0.f, &Phase) == 0)
																{
																	continue;
																}

																Temporal_Confidence = Boost_Combat_Policy::Temporal_Safe_Confidence(Phase, Temporal_Speed, Cycle, Lead_Head == 1 ? 5.f : 12.f);

																if (Temporal_Confidence < Minimum_Confidence)
																{
																	continue;
																}

																// How long he will have moved on the server: whole cycles of his commands

																Lead = max(0.f, Phase.Cycles * Cycle + Lead_Calibration_Ticks * Interval);

																if (Lead > 0.5f)
																{
																	continue;
																}
															}

															using Setup_Bones_Type = __int8(__thiscall*)(void* Entity, void* Bones, __int32 Maximum_Bones, __int32 Mask, float Time);

															float Bones[128][3][4];

															// Rebuilt at his current origin: a cached setup from before his last packet would put the head
															// where he was then, and the offset below would carry that error to the predicted feet

															Lag_Records_Force_Bones(Candidate.Self);

															if (Setup_Bones_Type(604209888)((void*)((unsigned __int32)Candidate.Self + 4), Bones, sizeof(Bones) / sizeof(Bones[0]), 524032, Global_Variables->Time) == 0)
															{
																continue;
															}

															// The point aimed at: the pelvis, or the head's center on headshot-only servers, as an offset from the
															// origin the bones were built at; it is carried to where his feet will be

															float Aim_Point[3] = { Bones[0][0][3], Bones[0][1][3], Bones[0][2][3] };

															if (Lead_Head == 1)
															{
																if (Lag_Records_Head_Center(Candidate.Self, Bones, Aim_Point) == 0)
																{
																	continue;
																}
															}

															float* Render_Origin = (float*)((unsigned __int32)Candidate.Self + 668);

															// His velocity when the update was made (heading half a cycle on, half a cycle of gravity), turning
															// along his arc when his last two turns agree, within what air acceleration allows

															float Turn = Boost_Combat_Policy::Usable_Turn_Rate(Candidate_Data->Prediction_Turn_Rate, Candidate_Data->Previous_Turn_Rate, Speed, Interval, Lead_Air_Accelerate);

															float Start_Velocity[3];

															Boost_Combat_Policy::Velocity_At_Update(Candidate_Data->Update_Velocity, Update_Cycle, Turn, Start_Velocity);
															// Stable straight movement uses the measured displacement window.
															// Curved movement retains the cycle-centered arc reconstruction above.
															if (__builtin_fabsf(Turn) < 0.001f)
															{
															    float Window_Velocity[2];
															    if (Candidate_Data->Prediction_Motion_Window.Estimate(Window_Velocity))
															    {
															        Start_Velocity[0] = Window_Velocity[0];
															        Start_Velocity[1] = Window_Velocity[1];
															    }
															}

															// His feet on the server: exactly his update's origin, then his path through the world (a bhopper
															// jumps again where he lands, a wall makes him slide)

															float Feet[3] = { Candidate_Data->Update_Origin[0], Candidate_Data->Update_Origin[1], Candidate_Data->Update_Origin[2] };

															__int32 Motion_Flags = 0;

															auto Motion_Trace = [&](float* Start, float* End, Boost_Combat_Policy::Motion_Trace_Result* Result) -> void
															{
																Autowall_Trace_Structure Path_Trace;

																Strafe_Trace(Start, End, Candidate.Self, &Path_Trace);

																Result->Fraction = Path_Trace.Fraction;

																Byte_Manager::Copy_Bytes(1, Result->Normal, sizeof(Result->Normal), Path_Trace.Normal);

																Result->Start_Solid = Path_Trace.Start_Solid;
															};

															float Mixture_Aim[3] = { 0.f, 0.f, 0.f };

															float Mixture_Chance = 0.f;

															float Mixture_None = 0.f;

															float Mixture_Tick_Share = 0.f;

															__int32 Mixture_Tick = 0;

															__int8 Mixture_Waited = 0;

															// Extrapolate_Sync (forty-fourth round): the chance a shot fired when his next update arrives
															// finds him still on it, and how long this shot was held for that (ms, -1 = not held)

															float Sync_Still = 0.f;

															float Sync_Held_Ms = -1.f;

															__int32 Mixture_Groups = min(Candidate_Data->Cycle_History_Count, 32);

															float Mixture_Mean_Group = 0.f;

															float Mixture_Short_Share = 0.f;

															if (Distribution == 1)
															{
																// Forty-third round (Boost_Combat_Policy: Cycle_Distribution, Last_Arrival, Mixture_Best_Aim): every tick his
																// last packet before my shot can come on, each a head point on his simulated path with its measured spread

																for (__int32 Group = 0; Group != Mixture_Groups; Group += 1)
																{
																	Mixture_Mean_Group += Candidate_Data->Cycle_History[Group];

																	Mixture_Short_Share += Candidate_Data->Cycle_History[Group] <= 2;
																}

																Mixture_Mean_Group /= max(Mixture_Groups, 1);

																Mixture_Short_Share /= max(Mixture_Groups, 1);

																constexpr __int32 Mixture_Wait_Ticks = 6;

																__int32 Elapsed_Ticks = (__int32)(Elapsed / Interval + 0.5f);

																if (Elapsed_Ticks < 1 || Elapsed_Ticks + Mixture_Wait_Ticks > Boost_Combat_Policy::Arrival_Maximum_Ticks)
																{
																	continue;
																}

																float Cycle_Chance[Boost_Combat_Policy::Arrival_Maximum_Cycle + 1];

																Boost_Combat_Policy::Cycle_Distribution(Candidate_Data->Cycle_History, Candidate_Data->Cycle_History_Count, Cycle_Chance);

																static float Path[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

																static float Head[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1][3];

																static float Travel[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

																__int32 Path_Ticks = Elapsed_Ticks + Mixture_Wait_Ticks;

																Motion_Flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin, Start_Velocity, Turn, Path_Ticks * Interval, Interval, Motion_Trace, Feet, Path, Path_Ticks + 1);

																if ((Motion_Flags & (Boost_Combat_Policy::Motion_Stuck | Boost_Combat_Policy::Motion_Wall)) != 0)
																{
																	continue;
																}

																for (__int32 Tick = 0; Tick <= Path_Ticks; Tick += 1)
																{
																	for (__int32 Axis = 0; Axis != 3; Axis += 1)
																	{
																		Head[Tick][Axis] = Path[Tick][Axis] + Aim_Point[Axis] - Render_Origin[Axis];
																	}

																	Travel[Tick] = Tick == 0 ? 0.f : Travel[Tick - 1] + __builtin_hypotf(Path[Tick][0] - Path[Tick - 1][0], Path[Tick][1] - Path[Tick - 1][1]);
																}

																float Motion[3] = { 1.f, 0.f, 0.f };

																float Horizontal = __builtin_hypotf(Start_Velocity[0], Start_Velocity[1]);

																if (Horizontal > 1.f)
																{
																	Motion[0] = Start_Velocity[0] / Horizontal;

																	Motion[1] = Start_Velocity[1] / Horizontal;
																}

																float Radius = Lead_Head == 1 ? 4.5f : 9.f;

																float Sigma_Net_Ticks = Timing.Sigma / Interval;

																float Last[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

																float Packets[9];

																Boost_Combat_Policy::Last_Arrival(Cycle_Chance, Age / Interval, Sigma_Net_Ticks, Elapsed_Ticks, Last, Packets);

																Mixture_Chance = Boost_Combat_Policy::Mixture_Best_Aim(Head, Travel, Last, Elapsed_Ticks + 1, Eye_Position, Motion, Radius, Mixture_Aim);

																// A clearly better moment within the next ticks (if his packet still hasn't come by then): wait for it, but
																// never more than Mixture_Wait_Ticks in a row for one target

																static float Mixture_Wait_Start[65];

																float Best_Later = 0.f;

																for (__int32 Wait = 1; Wait <= Mixture_Wait_Ticks; Wait += 1)
																{
																	float Later[Boost_Combat_Policy::Arrival_Maximum_Ticks + 1];

																	Boost_Combat_Policy::Last_Arrival(Cycle_Chance, Age / Interval + Wait, Sigma_Net_Ticks, Elapsed_Ticks + Wait, Later);

																	float Later_Aim[3];

																	Best_Later = max(Best_Later, Boost_Combat_Policy::Mixture_Best_Aim(Head, Travel, Later, Elapsed_Ticks + Wait + 1, Eye_Position, Motion, Radius, Later_Aim));
																}

																float Now = Global_Variables->Real_Time;

																if (Best_Later >= Mixture_Chance + 0.03f && Best_Later >= Mixture_Chance * 1.3f)
																{
																	if (Mixture_Wait_Start[Candidate_Number] == 0.f || Now - Mixture_Wait_Start[Candidate_Number] > 0.25f || Now < Mixture_Wait_Start[Candidate_Number])
																	{
																		Mixture_Wait_Start[Candidate_Number] = Now;
																	}

																	if (Now - Mixture_Wait_Start[Candidate_Number] < Mixture_Wait_Ticks * Interval)
																	{
																		continue;
																	}

																	Mixture_Waited = 1;
																}
																else if (Mixture_Wait_Start[Candidate_Number] != 0.f && Now - Mixture_Wait_Start[Candidate_Number] <= 0.25f)
																{
																	Mixture_Waited = 1;
																}

																// Extrapolate_Sync (Boost_Combat_Policy::Sync_Hold): if a shot fired the moment his next update
																// reaches me would most likely still find him on that spot (his groups outlast my round trip),
																// hold this guess for it. When the update comes, Last[0] is that same chance and the shot goes.

																static float Sync_Hold_Start[65];

																if (Sync_Hold_Start[Candidate_Number] != 0.f && (Now - Sync_Hold_Start[Candidate_Number] > 1.f || Now < Sync_Hold_Start[Candidate_Number]))
																{
																	Sync_Hold_Start[Candidate_Number] = 0.f;
																}

																Sync_Still = Boost_Combat_Policy::Group_Outlasts(Cycle_Chance, (Elapsed - Age) / Interval);

																if (Interface_Extrapolate_Sync.Integer == 1)
																{
																	float Sync_Waited = Sync_Hold_Start[Candidate_Number] == 0.f ? 0.f : Now - Sync_Hold_Start[Candidate_Number];

																	if (Boost_Combat_Policy::Sync_Hold(Last[0], Sync_Still, Sync_Waited, Boost_Combat_Policy::Sync_Wait_Limit(Mixture_Mean_Group, Interval)))
																	{
																		if (Sync_Hold_Start[Candidate_Number] == 0.f)
																		{
																			Sync_Hold_Start[Candidate_Number] = Now;
																		}

																		continue;
																	}
																}

																if (Mixture_Chance < std::clamp(Interface_Extrapolate_Minimum_Hit.Floating_Point, 0.f, 1.f))
																{
																	continue;
																}

																if (Sync_Hold_Start[Candidate_Number] != 0.f)
																{
																	Sync_Held_Ms = (Now - Sync_Hold_Start[Candidate_Number]) * 1000.f;

																	Sync_Hold_Start[Candidate_Number] = 0.f;
																}

																Mixture_Wait_Start[Candidate_Number] = 0.f;

																// For the log and PREDICT CHECK: the likeliest packet count and the likeliest last tick

																Mixture_None = Last[0];

																for (__int32 Count = 0; Count != 9; Count += 1)
																{
																	if (Packets[Count] > Packets[Phase.Cycles])
																	{
																		Phase.Cycles = Count;
																	}
																}

																Phase.Confidence = Packets[Phase.Cycles];

																for (__int32 Tick = 0; Tick <= Elapsed_Ticks; Tick += 1)
																{
																	if (Last[Tick] > Last[Mixture_Tick])
																	{
																		Mixture_Tick = Tick;
																	}
																}

																Mixture_Tick_Share = Last[Mixture_Tick];

																Lead = max(0.f, Mixture_Tick + Lead_Calibration_Ticks) * Interval;

																if (Lead_Calibration_Ticks != 0.f)
																{
																	float Correction = Lead_Calibration_Ticks * Interval;
																	Mixture_Aim[0] += Start_Velocity[0] * Correction;
																	Mixture_Aim[1] += Start_Velocity[1] * Correction;
																}

																Temporal_Confidence = Mixture_Chance;
															}
															else if (Phase.Cycles != 0)
															{
																Motion_Flags = Boost_Combat_Policy::Simulate_Motion(Candidate_Data->Update_Origin, Start_Velocity, Turn, Lead, Interval, Motion_Trace, Feet);

																if ((Motion_Flags & Boost_Combat_Policy::Motion_Stuck) != 0)
																{
																	continue;
																}

																// A path that slides along a wall: PREDICT CHECK 2026-11-16 21:58, his feet within 12 units
																// 0 of 74 times (no wall, no landing: 34 of 257). Wait for a better moment.

																if ((Motion_Flags & Boost_Combat_Policy::Motion_Wall) != 0)
																{
																	continue;
																}
															}

															float Predicted[3] =
															{
																Feet[0] + Aim_Point[0] - Render_Origin[0],

																Feet[1] + Aim_Point[1] - Render_Origin[1],

																Feet[2] + Aim_Point[2] - Render_Origin[2]
															};

															if (Distribution == 1)
															{
																Byte_Manager::Copy_Bytes(1, Predicted, sizeof(Predicted), Mixture_Aim);

																// For PREDICT CHECK: the feet under the point aimed at

																Feet[0] = Mixture_Aim[0] - (Aim_Point[0] - Render_Origin[0]);

																Feet[1] = Mixture_Aim[1] - (Aim_Point[1] - Render_Origin[1]);

																Feet[2] = Mixture_Aim[2] - (Aim_Point[2] - Render_Origin[2]);
															}

															// Line of fire: nothing in the way, or only his own model where I still see it

															Autowall_Trace_Structure Sight_Trace;

															Autowall_Trace_Line(Eye_Position, Predicted, Local_Player, &Sight_Trace);

															if (Sight_Trace.Fraction < 0.97f && Sight_Trace.Entity != Candidate.Self)
															{
																continue;
															}

															float Direction[3] =
															{
																Predicted[0] - Eye_Position[0],

																Predicted[1] - Eye_Position[1],

																Predicted[2] - Eye_Position[2]
															};

															float Angles[3] =
															{
																__builtin_atan2f(-Direction[2], __builtin_hypotf(Direction[0], Direction[1])) * 180.f / 3.1415927f,

																__builtin_atan2f(Direction[1], Direction[0]) * 180.f / 3.1415927f
															};

															Compensate_Angles(Angles, nullptr);

															Command->Tick_Number = Candidate.Tick_Number;

															Byte_Manager::Copy_Bytes(1, Command->Angles, sizeof(Command->Angles), Angles);

															In_Attack = Command->Buttons |= 1;

													Statistics_Shot_Structure* Recorded_Shot = Statistics_Record_Shot(Candidate_Number, Lead_Head ^ 1, 0, 0.f, 0, 0.f, 0, Global_Variables->Time, Latency, Interpolation_Time, Global_Variables->Tick_Number - Candidate.Tick_Number, __builtin_sqrtf(Candidate.Distance), 0, 0.f, Candidate_Data->Health <= 0 ? 100 : Candidate_Data->Health);

															Recorded_Shot->Extrapolated = 1;

															Statistics_Set_Shot_Ray(Recorded_Shot, Eye_Position, Direction);

															Recorded_Shot->Lead = Lead;

													Recorded_Shot->Extrapolation_Similarity = Candidate_Data->Velocity_Similarity;

															// Where he really was when this shot ran (PREDICT CHECK in the log, Post_Data_Update.hpp)

															Prediction_Check_Add(Candidate_Number, Candidate_Data->Update_Simulation_Time, Candidate_Data->Update_Origin, Feet, Start_Velocity, Phase.Cycles, Cycle, Statistics_Server_Time, Global_Variables->Real_Time, Eye_Position, Direction, Aim_Point[2] - Render_Origin[2]);

															// What the prediction assumed, next to the MY SHOT line, so the next log can tell timing
															// errors from path errors

															if (Distribution == 1)
															{
																// Extrapolate_Sync: the chance at his next update, and the hold if this shot waited for it

																char Sync_Text[96];

																snprintf(Sync_Text, sizeof(Sync_Text), Sync_Held_Ms >= 0.f ? " | sync: %.0f%% still at his next update, held %.0f ms for it" : " | sync: %.0f%% still at his next update", Sync_Still * 100.f, Sync_Held_Ms);

																Statistics_Log("PREDICT    -> #%d | distribution | his groups: %d seen, mean %.1f ticks, %.0f%% of 1-2 ticks | my shot %.0f ms after his update (%s; server clock %.0f, latency estimate %.0f) | no new packet %.0f%%, most likely %d packets (%.0f%%), last one most likely %d ticks after his update (%.0f%%) | aim chance %.1f%%%s%s | speed %.0f, turn %.0f deg/s%s", Candidate_Number, Mixture_Groups, Mixture_Mean_Group, Mixture_Short_Share * 100.f, Elapsed * 1000.f, Server_Clock == 1 ? "server clock" : "latency estimate", Elapsed_Server * 1000.f, Elapsed_Latency * 1000.f, Mixture_None * 100.f, Phase.Cycles, Phase.Confidence * 100.f, Mixture_Tick, Mixture_Tick_Share * 100.f, Mixture_Chance * 100.f, Mixture_Waited == 1 ? " (after waiting for a better moment)" : "", Sync_Text, Speed, Turn * 57.29578f, (Motion_Flags & Boost_Combat_Policy::Motion_Landed) != 0 ? " | lands" : "");
															}
															else
															{
																Statistics_Log("PREDICT    -> #%d | his cycle %.0f ms (+-%.0f) | my shot %.0f ms after his update (%s; server clock %.0f, latency estimate %.0f) | %d cycles (%.0f%% exact, %.0f%% temporal-safe; runner %d at %.0f%%) | speed %.0f, turn %.0f deg/s%s%s", Candidate_Number, Cycle * 1000.f, Sigma_Cycle * 1000.f, Elapsed * 1000.f, Server_Clock == 1 ? "server clock" : "latency estimate", Elapsed_Server * 1000.f, Elapsed_Latency * 1000.f, Phase.Cycles, Phase.Confidence * 100.f, Temporal_Confidence * 100.f, Phase.Runner_Up_Cycles, Phase.Runner_Up_Confidence * 100.f, Speed, Turn * 57.29578f, (Motion_Flags & Boost_Combat_Policy::Motion_Landed) != 0 ? " | lands" : "", (Motion_Flags & Boost_Combat_Policy::Motion_Wall) != 0 ? " | slides on a wall" : "");
															}

															break;
														}
													}

													Statistics_Perf_Add(Statistics_Perf_Scan, Scan_Start);

													// This point is reached only with a ready weapon and ammunition.
													static float Next_Wait_Log;
													// Only with an enemy to wait for, and every 10 s (it was every 2 s, also with nobody around)

													if (In_Attack == 0 && Sorted_Target_List.empty() == 0 && (Global_Variables->Real_Time >= Next_Wait_Log || Next_Wait_Log - Global_Variables->Real_Time > 11.f))
													{
												int Valid = 0, Breaking = 0;
														for (const Target_Structure& Candidate : Sorted_Target_List)
														{
															int Number = *(__int32*)((unsigned __int32)Candidate.Self + 80);
															if (Number <= 0 || Number >= 65) continue;
															Valid += Candidate.Valid != 0;
													Breaking += Players_Data[Number].Will_Break != 0;
														}
												Statistics_Log("AIM WAIT -> weapon ready | candidates %d | valid records %d | predicted breaks %d | extrapolate %d | record checks disabled %d | no accepted aim point", (int)Sorted_Target_List.size(), Valid, Breaking, Interface_Extrapolate.Integer, Lag_Records_Auto_Off);
														Next_Wait_Log = Global_Variables->Real_Time + 10.f;
													}

													if ((Command->Buttons & 1) == 1)
													{
														Command->Random_Seed = 32;

														Command->Command_Number = -2076434770;

														// The aimbot fired (not my own click): only those start a double tap

														__int8 Aimbot_Shot = In_Attack != 0;

														if (In_Attack == 0)
														{
															Compensate_Angles(Command->Angles, nullptr);

															Statistics_On_Manual_Shot(Global_Variables->Time);
														}

														In_Attack = 1;

														Send_Packet = Interface_Alternative.Integer * 2;

														if (Hide_Shot_Active == 1)
														{
															// Hide_Shot: choke the shot and send it with the next (anti-aim) command in one packet.
															// The networked eye angles never show the aim angles, and the server runs both commands
															// in the same tick, so the pose it ends that tick with is the anti-aim one.

															Send_Packet = 0;

															Force_Send_Packet = 1;

															// Nothing was sent from here: the fake-lag distance check keeps measuring
															// from the last origin that really went out

															Byte_Manager::Copy_Bytes(1, Local_Networked_Origin, sizeof(Local_Networked_Origin), Previous_Networked_Origin);
														}

														Shot_Time = Global_Variables->Time;

														Statistics_Last_Shot_Server_Time = Statistics_Server_Time;

														Crosshair_Shot_Time = Global_Variables->Real_Time;
													}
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

					// Wait_For_Impact 0: several shots are in flight and Shot_Time only follows the last one, so this
					// rollback would guess. Statistics_Finalize_Shot rolls back each unregistered shot on its own.

					if (Recent_Player_Data_Number == 0 || Interface_Wait_For_Impact.Integer == 0)
					{
						goto Passed_Shot_Time_Check_Label;
					}

					// The shot never registered: put back only the bruteforce state it changed. Everything else (health,
					// armor, updates, pitch...) was written by events after the shot and stays, so new fields in
					// Player_Data_Structure need nothing here.

					Player_Data_Structure* Player_Data = &Players_Data[Recent_Player_Data_Number];

					Player_Data->Memory_Tolerance = Previous_Recent_Player_Data.Memory_Tolerance;

					Player_Data->Tolerance = Previous_Recent_Player_Data.Tolerance;

					Player_Data->Shots_Fired = Previous_Recent_Player_Data.Shots_Fired;

					Player_Data->Memorized_Y = Previous_Recent_Player_Data.Memorized_Y;

					goto Passed_Shot_Time_Check_Label;
				}
			}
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

		if (No_Clip_Weapon == 0)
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

			if (Keep_View == 0 && Anti_Aim_Compute_Base(Local_Player, Local_Origin, Command->Angles[1], &Anti_Aim_Base) == 1)
			{
				// Hold the desync reference until this packet group is sent.
				Anti_Aim_Packet_Base.Apply((unsigned int)Command->Command_Number, Choked_Commands,
					Send_Packet != 0, Anti_Aim_Base.Yaw, Anti_Aim_Base.Yaw_Offset);

				Command->Angles[0] = Interface_Angle_X.Floating_Point;

				// Experimental command roll; server model/hitbox support is unverified.
				// Leave ladder movement and disabled roll on their existing path.
				float Roll = Anti_Aim_Roll_Value(Interface_Anti_Aim_Roll.Floating_Point);
				if (Move_Type == 2 && Roll != 0.f) Command->Angles[2] = Roll;

				// Pose_Break: this group's desync side and pitch, drawn on its first choked command (Pose_Break.hpp)

				if (Send_Packet == 0 && Choked_Commands == 0 && Interface_Desync.Integer == 1)
				{
					Pose_Break_New_Group(Global_Variables->Real_Time);
				}

				// Fake_Pitch: one 16-bit step over 180 the server looks up instead of down, enemies receive the same value

				if (Interface_Angle_X.Floating_Point == 180.f && Interface_Fake_Pitch.Integer == 1)
				{
					if (Pose_Break_Pitch_Up(Anti_Bruteforce_Pitch_Up) == 1)
					{
						Command->Angles[0] += Anti_Bruteforce_Pitch_Up_Offset;
					}
				}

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

						Desync_Angle = Pose_Break_Apply(Desync_Angle);

						// Desync_Angle is the wanted server feet yaw relative to the sent eye yaw (see Desync_Choked_Offset).
						// Choked_Commands is this command's place in the packet group: the first three lead the feet across
						// to the wanted side the short way.

						Command->Angles[1] = Anti_Aim_Base.Yaw + Anti_Aim_Base.Yaw_Offset + Desync_Choked_Offset(Desync_Angle, Global_Variables->Interval_Per_Tick, Choked_Commands);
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

		Correct_Movement();

		if (Send_Packet == 0)
		{
			__int32 Sequence_Number = *(__int32*)((unsigned __int32)Network_Channel + 8) = Redirected_Send_Datagram(Network_Channel, nullptr);

			Sequences[Sequence_Number % 90] = *(__int32*)540627868;
		}
		else
		{
			Byte_Manager::Copy_Bytes(1, Update_Animation_Angles, sizeof(Update_Animation_Angles), Command->Angles);

			Statistics_On_Send(Local_Origin, Choked_Commands);
		}

		*(__int8*)((unsigned __int32)__builtin_frame_address(0) + 24) = Send_Packet;
	}

	Statistics_Perf_Add(Statistics_Perf_Copy_Command, Perf_Start);

	(decltype(&Redirected_Copy_Command)(Original_Copy_Command_Caller))(Unknown_Parameter, Command);
}
