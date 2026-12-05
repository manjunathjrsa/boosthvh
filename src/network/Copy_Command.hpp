#include "../prediction/Prediction_Timing.hpp"

#include "../anti_aim/Fakelag.hpp"
#include "../anti_aim/Shot_Break_Hold.hpp"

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
    V7_Command_Start = V7_Now_Ms();
    V7_Command = {Command->Command_Number, V7_Shift.In_Burst ? V7_Shift.Id : 0,
        V7_Shift.In_Burst ? V7_Shift.Ordinal : 0, 0, V7_Shift.In_Burst};
	double Perf_Start = Statistics_Perf_Now();
	// Pending events must also finish while dead; otherwise respawn drops them.
	Statistics_Update((*(Global_Variables_Structure**)607726732)->Time);

	void* Local_Player = *(void**)607867332;

	if (*(__int8*)((unsigned __int32)Local_Player + 135) == 0)
	{
		__int8 Move_Type = *(__int8*)((unsigned __int32)Local_Player + 308);
        const bool V7_Manual_Move = std::fabs(Command->Move[0]) > 1.f || std::fabs(Command->Move[1]) > 1.f
            || (Command->Buttons & 2) != 0;
        V7_Update_Options(Local_Player);
        // r10: the pitch the anti-aim sends (Classic_Fake_Up changes it without changing Angle_X)
        const float Defense_Settings[] = {Interface_Anti_Aim_Classic.Integer == 1 ? Classic_Base_Pitch() : Interface_Angle_X.Floating_Point, Interface_Angle_Y.Floating_Point,
            Interface_Yaw_Range.Floating_Point, Interface_Desync_Minimum.Floating_Point,
            Interface_Desync_Maximum.Floating_Point, static_cast<float>(Interface_Fake_Pitch.Integer),
            static_cast<float>(Interface_Desync_Pattern.Integer), static_cast<float>(Interface_Yaw_Pattern.Integer), static_cast<float>(Interface_Defense_Controller.Integer),
            static_cast<float>(Interface_Anti_Aim_Classic.Integer), static_cast<float>(Interface_Classic_Ground_Jitter.Integer),
            static_cast<float>(Interface_Classic_Pitch_Mix.Integer), static_cast<float>(Interface_Anti_Aim_Classic_Flip.Integer),
            static_cast<float>(Interface_Classic_Fake_Up.Integer), static_cast<float>(Interface_Classic_Pitch_Learner.Integer),
            Interface_First_Choked_Angle_Y.Floating_Point, Interface_Second_Choked_Angle_Y.Floating_Point,
            static_cast<float>(Interface_Anti_Aim_Classic_Jitter.Integer), static_cast<float>(Interface_Classic_Mid_Choke.Integer),
            static_cast<float>(Interface_Classic_Peek_Send.Integer), static_cast<float>(Interface_Maximum_Choked_Commands.Integer),
            static_cast<float>(Interface_Minimum_Choked_Commands.Integer), Interface_Micro_Move.Floating_Point,
            static_cast<float>(Interface_Classic_Pitch_Defense.Integer)};
        if (Defense_Configuration_State.Update(Defense_Settings))
        {
            Defense_Side_Results.Reset();
            Adaptive_Pattern_Learner.Reset();
            Anti_Aim_Forget_States();
            Classic_Defense_Results.Reset();
            Anti_Aim_Classic_Pitch_Defense.Reset();
            for (int enemy = 1; enemy < 65; ++enemy)
            {
                Anti_Aim_Classic_Sides.Reset(enemy);
                Anti_Aim_Classic_Pitches.Reset(enemy);
            }
            Anti_Aim_State_History_Number = 0;
            Anti_Aim_Note_State();
            Statistics_Log("AA CONFIG -> epoch %u | pitch %.2f yaw %.2f | incompatible side/profile feedback discarded",
                Defense_Configuration_State.Epoch, Defense_Settings[0], Defense_Settings[1]);
        }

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

		// r10 (Takeoff_Guard, Boost_Combat_Policy.hpp): no jump from a slow takeoff while an enemy sees me. The TAKEOFF
		// line: how long each jump from the ground took to reach 290 u/s, where lag compensation can break.

		{
			static __int32 Takeoff_Guard_Held;

			static __int32 Takeoff_Guard_Who;

			static float Takeoff_Guard_Speed;

			static __int8 Takeoff_Active;

			static __int32 Takeoff_Air_Ticks;

			static __int32 Takeoff_Reached;

			static __int32 Takeoff_Minimum;

			static float Takeoff_Start_Speed;

			static __int32 Takeoff_Seen_By;

			static __int32 Takeoff_Ground_Wait;

			const bool Takeoff_On_Ground = *(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE;

			const float Takeoff_Speed = __builtin_hypotf(Velocity[0], Velocity[1]);

			const bool Takeoff_Jump = Move_Type == 2 && Takeoff_On_Ground && (Command->Buttons & 2) != 0;

			__int32 Guard_Who = 0;

			// The traces only when this mode would hold at this speed

			if (Takeoff_Jump && Boost_Combat_Policy::Takeoff_Guard_Blocks(Interface_Takeoff_Guard.Integer, true, Takeoff_Speed, true)
				&& V7_Enemy_Sees_Me(Local_Player, &Guard_Who))
			{
				Command->Buttons &= ~2;

				if (Takeoff_Guard_Held == 0)
				{
					Takeoff_Guard_Speed = Takeoff_Speed;

					Takeoff_Guard_Who = Guard_Who;
				}

				Takeoff_Guard_Held += 1;
			}
			else
			{
				if (Takeoff_Guard_Held != 0 && (Takeoff_Jump || !Takeoff_On_Ground || (Command->Buttons & 2) == 0))
				{
					Statistics_Log("TAKEOFF GUARD -> held the jump %d commands | %.0f u/s when first held, %.0f now | seen by #%d | %s",
						Takeoff_Guard_Held, Takeoff_Guard_Speed, Takeoff_Speed, Takeoff_Guard_Who, Takeoff_Jump ? "jumped" : "jump released");

					Takeoff_Guard_Held = 0;
				}

				// Landed (a bhop jumps again on this same command): log the flight first if it started under 290 u/s

				if (Takeoff_Active == 1 && Takeoff_On_Ground && (Takeoff_Air_Ticks > 0 || ++Takeoff_Ground_Wait > 2))
				{
					if (Takeoff_Air_Ticks > 0 && Takeoff_Start_Speed < 290.f)
					{
						char Reached_Text[64];

						if (Takeoff_Reached >= 0)
						{
							snprintf(Reached_Text, sizeof(Reached_Text), "290 u/s after %d commands", Takeoff_Reached);
						}
						else
						{
							snprintf(Reached_Text, sizeof(Reached_Text), "landed under 290 u/s");
						}

						char Seen_Text[16] = "none";

						if (Takeoff_Seen_By != 0)
						{
							snprintf(Seen_Text, sizeof(Seen_Text), "#%d", Takeoff_Seen_By);
						}

						Statistics_Log("TAKEOFF -> from %.0f u/s | %s (fastest possible %d) | %d commands in the air, landed at %.0f u/s | enemy in sight at takeoff: %s",
							Takeoff_Start_Speed, Reached_Text, Takeoff_Minimum, Takeoff_Air_Ticks, Takeoff_Speed, Seen_Text);
					}

					Takeoff_Active = 0;
				}

				if (Takeoff_Jump)
				{
					Global_Variables_Structure* Takeoff_Globals = *(Global_Variables_Structure**)607726732;

					const float Takeoff_Wish = *(float*)((unsigned int)Local_Player + 0xDA0);

					Takeoff_Active = 1;

					Takeoff_Air_Ticks = 0;

					Takeoff_Ground_Wait = 0;

					Takeoff_Reached = -1;

					Takeoff_Start_Speed = Takeoff_Speed;

					Takeoff_Minimum = Boost_Combat_Policy::Takeoff_Minimum_Ticks(Takeoff_Speed, 290.f, Strafe_Get_Air_Accelerate(),
						Combat_Angle_Finite(Takeoff_Wish) && Takeoff_Wish > 0.f ? Takeoff_Wish : 250.f, Takeoff_Globals->Interval_Per_Tick);

					Takeoff_Seen_By = 0;

					if (Takeoff_Speed < 290.f)
					{
						V7_Enemy_Sees_Me(Local_Player, &Takeoff_Seen_By);
					}
				}
				else if (Takeoff_Active == 1 && Takeoff_On_Ground == 0)
				{
					Takeoff_Air_Ticks += 1;

					if (Takeoff_Reached == -1 && Takeoff_Speed >= 290.f)
					{
						Takeoff_Reached = Takeoff_Air_Ticks;
					}
				}
			}
		}

		Previous_Move_Angle_Y = Command->Angles[1];

		// Micro_Move: standing still, the server only turns the feet in 90 degree jumps and snaps them back to the eyes after
		// mp_facefronttime (3 s), so the desync dies (in the log: standing got the highest share of head hits).
		// A tiny step against the current velocity keeps the speed above the 0.5 u/s "moving" threshold of the animation,
		// where the feet follow every command's eye yaw, without moving the player: each step cancels the previous one
		// (with sv_accelerate 5 and Micro_Move 40 the speed is 2 u/s, below what friction removes in one tick).

		// Not with legacy classic (no micro-move), unless Classic_Ground_Jitter is active so standing desync holds
		if (Interface_Micro_Move.Floating_Point != 0.f && (Interface_Anti_Aim_Classic.Integer == 0 || Interface_Classic_Ground_Jitter.Integer == 1))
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
            // V7_Auto_Stop_Wanted (V7_Features.hpp) is last: it traces, the other tests are reads
            if (!Circle_Strafe && !Bhop_Held && V7_Effective.Stop && !(Command->Buttons & 2)
                && *(void**)((unsigned int)Local_Player + 456) != INVALID_HANDLE_VALUE && !V7_Peek.Returning
                && V7_Auto_Stop_Wanted(Local_Player))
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

			// Not with the classic anti-aim: the old source has no fake duck, so the duck key crouches normally (r12
			// ran fake duck here too, which took over the Ctrl crouch).
			__int8 Fake_Duck_State = Interface_Anti_Aim_Classic.Integer == 1 ? -1 : Fake_Duck_Decide(Local_Player, Move_Type,
				*(__int32*)540627872, Fake_Duck_Globals->Real_Time, Fake_Duck_Globals->Interval_Per_Tick);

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

        const auto* Defense_Clock = *(Global_Variables_Structure**)607726732;
        void* Defense_Native_State = Interface_Defense_Controller.Integer == 1 ? Lag_Records_Animation_State(Local_Player) : nullptr;
        const bool Defense_Seed_Known = Defense_Native_State && V7_Readable(Defense_Native_State, 68)
            && *(void**)Local_Player == (void*)607350148;
        Defense_Animation.Prepare(static_cast<unsigned int>(Command->Command_Number), V7_Session,
            Defense_Configuration_State.Epoch,
            Defense_Seed_Known ? *(float*)((unsigned int)Defense_Native_State + 64) : 0.f,
            Interface_Defense_Controller.Integer == 1 && Defense_Seed_Known && Move_Type == 2
                && __builtin_hypotf(Velocity[0], Velocity[1]) > .5f, Defense_Clock->Interval_Per_Tick);
        bool Defense_Guided = false;
		Fakelag_Structure Fakelag;

		Fakelag_Decide(Local_Player, Local_Origin, Local_Previous_Origin, Velocity, Choked_Commands, Send_Packet, Force_Send_Packet, &Fakelag);

		// r12.5: my state each command while alive, for hits whose player_hurt arrives after I died (Statistics.hpp)

		Statistics_Remember_My_State(Defense_Clock->Real_Time);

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

								// r12.3 (Sim_Stall): no record shots at a stalled enemy (the server only has his current position)

								if (Player_Data->Sim_Stalled == 1 && Interface_Sim_Stall.Integer == 1)
								{
									Target.Valid = 0;
								}

								// r7.1 TARGET STUCK: no usable record and nothing for Extrapolate (its first check is Updated and
								// Will_Break) for over a second. Logs his simulation times, update acceptance and the server clock,
								// so a player whose updates never register (r7 log: MR.P.U.T.I.N, 0 shots in 1.5 min) shows why.
								{
									const float Stuck_Now = Global_Variables->Real_Time;

									if (Target.Valid != 0 || (Player_Data->Updated == 1 && Player_Data->Will_Break == 1))
									{
										Player_Data->Stuck_Since = 0.f;
									}
									else
									{
										if (Player_Data->Stuck_Since == 0.f || Stuck_Now < Player_Data->Stuck_Since)
										{
											Player_Data->Stuck_Since = Stuck_Now;
										}

										if (Stuck_Now - Player_Data->Stuck_Since >= 1.f && (Stuck_Now >= Player_Data->Stuck_Log_Time || Stuck_Now < Player_Data->Stuck_Log_Time - 6.f))
										{
											Player_Data->Stuck_Log_Time = Stuck_Now + 5.f;

											Statistics_Log("TARGET STUCK -> #%d | no record and no extrapolation for %.1f s | accepted update %d, last %.2f s ago, moved %.0f units, choke %d, will break %d | his sim %.3f (previous %.3f), last accepted %.3f, server %.3f | record time valid %d, simulated %d | updates with unchanged sim time %d, of which moved him %d | stalled %d",
												Entity_Number, Stuck_Now - Player_Data->Stuck_Since, Player_Data->Updated, Stuck_Now - Player_Data->Update_Real_Time,
												Player_Data->Update_Distance, Player_Data->Choked_Ticks, Player_Data->Will_Break,
												*(float*)((unsigned __int32)Entity + 104), *(float*)((unsigned __int32)Entity + 108), Player_Data->Update_Simulation_Time,
												Statistics_Server_Time, Combat_Current_Timing.Record_Valid(Entity_Time) ? 1 : 0, Player_Data->Simulated,
												Player_Data->Same_Time_Updates, Player_Data->Same_Time_Moves, Player_Data->Sim_Stalled);
										}
									}
								}

								// Resolver memory (Bruteforce.hpp): this slot's counters are this player's, by name

								Bruteforce_Bind_Name(Entity_Number);
                                auto* Context_Data = &Players_Data[Entity_Number];
                                int Context = Boost_Combat_Policy::Resolver_Context(Context_Data->Choked_Ticks,
                                    Context_Data->Network_Pitch, Context_Data->Movement_Context);
                                static int Last_Observed_Context[65];
                                static int Last_Observed_Yaw_State[65];
                                const bool Supported_State_Change = Context_Data->Memorized_Yaw_State != Context_Data->Yaw_State
                                    && Bruteforce_Yaw_Ready(Entity_Number, Context_Data->Yaw_State);
                                if (Context_Data->Memory_Tolerance != 0 && (Context_Data->Memorized_Context != Context || Supported_State_Change))
                                {
                                    Context_Data->Memory_Tolerance = 0;
                                    Context_Data->Tolerance = Interface_Bruteforce_Tolerance.Integer;
                                    Context_Data->Shots_Fired = Bruteforce_Next_Angle(Entity_Number,
                                        Context_Data->Shots_Fired % Bruteforce_Angles_Count, 1);
                                }
                                else if (Context_Data->Memory_Tolerance == 0 && Bruteforce_Angles_Count > 0
                                    && (Last_Observed_Context[Entity_Number] != Context
                                        || (Last_Observed_Yaw_State[Entity_Number] != Context_Data->Yaw_State && Bruteforce_Yaw_Ready(Entity_Number, Context_Data->Yaw_State))))
                                {
                                    Context_Data->Shots_Fired = Bruteforce_Next_Angle(Entity_Number,
                                        Context_Data->Shots_Fired % Bruteforce_Angles_Count, 1);
                                }
                                Last_Observed_Context[Entity_Number] = Context;
                                Last_Observed_Yaw_State[Entity_Number] = Context_Data->Yaw_State;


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

		__int8 Records_Enabled = Interface_Backtrack.Integer == 1 || V7_Effective.Coverage != 0;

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
			return Combat_Current_Timing.Record_Valid(Simulation_Time);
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
                                                    {
                                                        // r12.4 (Shot_Break_Hold): with the classic fakelag and Hide_Shot, the command after a
                                                        // shot is sent. If that packet would leave me under 64 units from my last one, and a
                                                        // few more commands get me past it, don't fire yet: the shot then goes out in a packet
                                                        // that breaks lag compensation.

                                                        static __int32 Shot_Hold_Commands;

                                                        static __int32 Shot_Hold_Logged;

                                                        __int32 Shot_Hold = 0;

                                                        if (Interface_Shot_Break_Hold.Integer > 0 && Interface_Anti_Aim_Classic.Integer == 1 && Hide_Shot_Active == 1
                                                            && Sorted_Target_List.empty() == 0)
                                                        {
                                                            Shot_Hold = Shot_Break_Hold_Ticks(Previous_Networked_Origin, Local_Origin, Velocity,
                                                                Global_Variables->Interval_Per_Tick, Choked_Commands, Fakelag.Planned_Choke,
                                                                (std::min)(Interface_Shot_Break_Hold.Integer, 8));
                                                        }

                                                        if (Shot_Hold > 0 && Shot_Hold_Commands < 8)
                                                        {
                                                            Shot_Hold_Commands += 1;
                                                        }
                                                        else
                                                        {
                                                            Aimbot_Scan_And_Fire(Command, Local_Player, Weapon, Global_Variables, Local_Origin, Latency, Interpolation_Time, Lead_Air_Accelerate, Records_Enabled, Hide_Shot_Active, Previous_Networked_Origin, Send_Packet, Force_Send_Packet, In_Attack, Angle_Vectors, Vector_Normalize, Compress_Angle, Record_Valid, Record_Tick);

                                                            if (In_Attack != 0 && Shot_Hold_Commands != 0)
                                                            {
                                                                Shot_Hold_Logged += 1;

                                                                if (Shot_Hold_Logged <= 40 || Shot_Hold_Logged % 20 == 0)
                                                                {
                                                                    Statistics_Log("SHOT HOLD -> held %d commands so the shot's packet breaks lag compensation | %.0f units from my last sent origin now, speed %.0f | choked %d of %d | held shots so far %d",
                                                                        Shot_Hold_Commands, __builtin_sqrtf((Local_Origin[0] - Previous_Networked_Origin[0]) * (Local_Origin[0] - Previous_Networked_Origin[0])
                                                                            + (Local_Origin[1] - Previous_Networked_Origin[1]) * (Local_Origin[1] - Previous_Networked_Origin[1])
                                                                            + (Local_Origin[2] - Previous_Networked_Origin[2]) * (Local_Origin[2] - Previous_Networked_Origin[2])),
                                                                        __builtin_hypotf(Velocity[0], Velocity[1]), Choked_Commands, Fakelag.Planned_Choke, Shot_Hold_Logged);
                                                                }
                                                            }

                                                            Shot_Hold_Commands = 0;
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
            if (!Hide_Shot_Active && !Statistics_Server_Time_Fallback
                && V7_Shift.Request_Shot(V7_Command.Input, V7_Command.Execution_Tick, Choked_Commands, second_ready))
            {
                V7_Command.Shift = V7_Shift.Id;
                V7_Shift.Scan_Start = V7_Command_Start;
                if (Statistics_Pending_Count() > 0)
                { auto* shot = Statistics_Pending_At(Statistics_Pending_Count() - 1); shot->Shift_Id = V7_Shift.Id; shot->Shift_Ordinal = 0; }
            }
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

		// The enemy the classic anti-aim faced last and where its direction came from (its 5 s log line)

		static __int32 Classic_Last_Target;

		static __int32 Classic_Last_Source;

		if (In_Attack != 0)
		{
			Classic_Post_Shot_Flip = true;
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

			bool Classic_Fake_Up_Sent = false;

			if (Interface_Anti_Aim_Classic.Integer == 1)
			{
				// Classic anti-aim (Anti_Aim_Classic.hpp, from the old Segregation source): pitch Angle_X, and from the
				// direction to the first enemy (priority, then distance) the choked yaws alternate by command number,
				// the sent one is Angle_Y. r6: with no enemy sent to me, the last one faced (10 s) or the view
				// (Anti_Aim_Always), and the offsets mirrored after a head hit (Anti_Aim_Classic_Side). Nothing while
				// +use / a knife, grenade or C4 needs the real view (Keep_View, kept from r4: the old source could not
				// throw grenades at all).

				float Classic_Base_Yaw = 0.f;

				if (Keep_View == 0 && Anti_Aim_Classic_Base(Local_Player, Local_Origin, Command->Angles[1], &Classic_Base_Yaw, &Classic_Last_Target, &Classic_Last_Source) == 1)
				{
					Anti_Aim_Applied = 1;

					// r10 (Classic_Fake_Up): -180.0055 instead of Angle_X, kept negative below. r11 (Classic_Pitch_Learner):
					// +179.9945 instead while facing an enemy who learned the up pitch. r12: latch group side/jitter/pitch
					// at group start so choked & sent commands agree and intact-lagcomp groups converge to +-90 desync.

					static bool Classic_Group_Open = false;
					static unsigned int Classic_Group_Last_Cmd = 0;
					const bool Classic_New_Group = !Classic_Group_Open || Choked_Commands == 0
						|| static_cast<unsigned int>(Command->Command_Number) != Classic_Group_Last_Cmd + 1u;
					const float Classic_Speed = __builtin_hypotf(Velocity[0], Velocity[1]);

					Classic_Pitch_Target = Classic_Last_Target;

					Classic_Group_Begin(Classic_Last_Target, Classic_Speed, Global_Variables->Interval_Per_Tick,
						Interface_Maximum_Choked_Commands.Integer, Classic_New_Group,
                        Classic_Defense_Movement(Move_Type == 2,
                            *(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE,
                            (*(__int32*)((unsigned __int32)Local_Player + 692) & 2) != 0, Classic_Speed));

					Classic_Group_Last_Cmd = static_cast<unsigned int>(Command->Command_Number);
					Classic_Group_Open = Send_Packet == 0;

					Command->Angles[0] = Classic_Sent_Pitch();

					Classic_Fake_Up_Sent = Interface_Classic_Fake_Up.Integer == 1;

					Classic_Pitch_Down_Sent = Classic_Fake_Up_Sent && Command->Angles[0] > 0.f;

					if (V7_Manual_Direction)
					{
						Classic_Base_Yaw = Move_Angles[1];
					}
					const float Effective_Side = Anti_Aim_Classic_Effective_Side();
					if (Interface_Classic_Ground_Jitter.Integer == 1)
					{
						const float Sent_Offset = V7_Manual_Direction == 1 ? 90.f : (V7_Manual_Direction == 2 ? -90.f : (V7_Manual_Direction == 3 ? 180.f : Effective_Side * Interface_Angle_Y.Floating_Point));
						const float Sent_Yaw = Classic_Base_Yaw + Sent_Offset + Classic_Group_Yaw_Jitter;
						if (Send_Packet != 0)
						{
							Command->Angles[1] = Sent_Yaw;
						}
						else
						{
							const float Desync_Sign = Classic_Choked_Desync_Side != 0.f ? Classic_Choked_Desync_Side : Effective_Side;
							Command->Angles[1] = Sent_Yaw + Desync_Choked_Offset(Desync_Sign * Classic_Choked_Desync_Mag,
								Global_Variables->Interval_Per_Tick, Classic_Group_Choked_Commands);
							++Classic_Group_Choked_Commands;
						}
					}
					else
					{
						Command->Angles[1] = Classic_Yaw(Classic_Base_Yaw, Command->Command_Number, Send_Packet != 0,
							Interface_First_Choked_Angle_Y.Floating_Point, Interface_Second_Choked_Angle_Y.Floating_Point,
							Interface_Angle_Y.Floating_Point, Effective_Side);
						if (Send_Packet == 0) ++Classic_Group_Choked_Commands;
					}
				}
			}
			else if (Combat_Apply_Anti_Aim(false, Keep_View != 0, Keep_View == 0 && Anti_Aim_Compute_Base(Local_Player, Local_Origin, Command->Angles[1], &Anti_Aim_Base) == 1))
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
				Pattern.Yaw_Mode = std::clamp(Overrides[Condition] < 0 ? Interface_Yaw_Pattern.Integer : Overrides[Condition], 0, 10);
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
                if (New_Pattern_Group)
                {
                    Anti_Aim_Pattern_State.Adaptive_Arm = -1;
                    if (Pattern.Yaw_Mode == 10)
                    {
                        const int Modes[4] = {6, 8, 9, 3};
                        int Arm = Adaptive_Pattern_Learner.Select(Anti_Aim_Primary, Condition, Anti_Aim_Random_U32());
                        Anti_Aim_Pattern_State.Adaptive_Arm = Arm;
                        Pattern.Yaw_Mode = Modes[Arm];
                    }
                }
				Anti_Aim_Pattern_State.Update((unsigned int)Command->Command_Number, Choked_Commands,
					Send_Packet != 0, Condition, Pattern,
					New_Pattern_Group ? Anti_Aim_Random_U32() : 0u,
					New_Pattern_Group ? Anti_Aim_Random_U32() : 0u);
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
                    {
                        Target_Desync = Defense_Side_Results.Choose(Anti_Aim_Primary,
                            Anti_Aim_Pattern_State.Condition, Target_Desync, Anti_Aim_Random_U32());
                        bool Side_Known = false;
                        const float Pos_Prob = Defense_Side_Results.Positive_Probability(Anti_Aim_Primary,
                            Anti_Aim_Pattern_State.Condition, &Side_Known);
                        if (!Side_Known || (Pos_Prob >= 0.38f && Pos_Prob <= 0.62f))
                        {
                            const int Cover_Sign = Anti_Aim_Hidden_Cover_Side(Local_Player, Local_Origin);
                            if (Cover_Sign != 0) Target_Desync = __builtin_fabsf(Target_Desync) * static_cast<float>(Cover_Sign);
                        }
                    }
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
                        // first three uninterrupted anti-aim commands guide the turn.

                        const float Sent_Yaw = Anti_Aim_Base.Yaw + Anti_Aim_Base.Yaw_Offset;
                        if (Fakelag.Controlled && Defense_Animation.Valid && !V7_Group_Manual && !V7_Group_Invert
                            && Combat_Angle_Finite(Sent_Yaw) && __builtin_fabsf(Sent_Yaw) < 4096.f
                            && Combat_Angle_Finite(Desync_Angle))
                        {
                            const double Solve_Start = Statistics_Perf_Now();
                            Command->Angles[1] = Defense_Animation.Plan(Sent_Yaw, Desync_Angle,
                                Global_Variables->Interval_Per_Tick, Fakelag.Planned_Choke - Choked_Commands);
                            const double Solve_Time = Statistics_Perf_Now() - Solve_Start;
                            ++Defense_Control_Calls;
                            Defense_Control_Time += Solve_Time;
                            Defense_Control_Max = (std::max)(Defense_Control_Max, Solve_Time);
                            Defense_Guided = true;
                        }
                        else Command->Angles[1] = Sent_Yaw + Desync_Choked_Offset(Desync_Angle,
                            Global_Variables->Interval_Per_Tick, Anti_Aim_Pattern_State.Desync_Commands);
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
                    const float Sent_Yaw = Anti_Aim_Base.Yaw + Anti_Aim_Base.Yaw_Offset;
                    if (Fakelag.Controlled && Defense_Animation.Valid && Interface_Desync.Integer == 1
                        && !V7_Group_Manual && !V7_Group_Invert && Anti_Aim_Freestand_Side == 0
                        && Combat_Angle_Finite(Sent_Yaw) && __builtin_fabsf(Sent_Yaw) < 4096.f
                        && Combat_Angle_Finite(Anti_Aim_Pattern_State.Held_Desync))
                    {
                        const double Solve_Start = Statistics_Perf_Now();
                        Command->Angles[1] = Defense_Animation.Finish(Sent_Yaw, Anti_Aim_Pattern_State.Held_Desync,
                            Global_Variables->Interval_Per_Tick);
                        const double Solve_Time = Statistics_Perf_Now() - Solve_Start;
                        ++Defense_Control_Calls; Defense_Control_Time += Solve_Time;
                        Defense_Control_Max = (std::max)(Defense_Control_Max, Solve_Time);
                        Defense_Guided = true;
                    }
                    else Command->Angles[1] = Sent_Yaw;
				}
			}

			// r10: the classic fake-up pitch keeps its sign (Compress_Angle_Signed, Combat_Angles.hpp); everything else wraps

			Command->Angles[0] = Classic_Fake_Up_Sent ? Compress_Angle_Signed(Command->Angles[0]) : Compress_Angle(Command->Angles[0], 65536);

			Command->Angles[1] = Compress_Angle(Command->Angles[1], 65536);

			Command->Angles[2] = Compress_Angle(Command->Angles[2], 256);
		}

        // Observe every generated command, including shots and explicit view
        // actions. An AA interruption must not erase the modeled feet state.
        Defense_Animation.Advance(Command->Angles[1], Global_Variables->Interval_Per_Tick);
		if (!Anti_Aim_Applied)
		{
			Anti_Aim_Pattern_State.Interrupt();
			Anti_Aim_Packet_Base.Active = false;
		}
        // Counts actual application, not just configured angles. No per-tick disk IO.
		static unsigned int Defense_Counts[4];
		static float Defense_Log_Time;
		Defense_Counts[In_Attack ? 1 : Keep_View ? 2 : Anti_Aim_Applied ? 0 : 3] += 1;
		// Every 5 s (counts are summed over the interval); the second test catches a clock rewind
		if (Global_Variables->Real_Time >= Defense_Log_Time || Global_Variables->Real_Time < Defense_Log_Time - 6.f)
		{
			Statistics_Log("COMMAND DEFENSE -> applied %u | firing %u | preserve view %u | no base %u | last pitch %.2f yaw %.2f | local fire events %u impacts %u unmatched impacts %d | pending shots %d", Defense_Counts[0], Defense_Counts[1], Defense_Counts[2], Defense_Counts[3], Command->Angles[0], Command->Angles[1], Combat_Local_Fire_Events, Combat_Local_Impact_Events, Statistics_Unmatched_Impacts, Statistics_Pending_Count());
			__builtin_memset(Defense_Counts, 0, sizeof(Defense_Counts));
			Defense_Log_Time = Global_Variables->Real_Time + 5.f;
			if (Interface_Anti_Aim_Classic.Integer == 1)
				Statistics_Log("AA CLASSIC -> facing #%d (%s) | side %+.0f, flips %d | pitch %.4f | choked yaw %+.0f (even) / %+.0f (odd), sent %+.0f | choke %d-%d plus 0-%d past 64 units, last group %d commands, moved %.0f units",
					Classic_Last_Target, Classic_Base_Name(Keep_View ? Classic_Base_None : Classic_Last_Source), Anti_Aim_Classic_Effective_Side(),
					Anti_Aim_Classic_Flips, Classic_Sent_Pitch(), Interface_First_Choked_Angle_Y.Floating_Point,
					Interface_Second_Choked_Angle_Y.Floating_Point, Interface_Angle_Y.Floating_Point,
					Interface_Minimum_Choked_Commands.Integer, Interface_Maximum_Choked_Commands.Integer, Interface_Anti_Aim_Classic_Jitter.Integer,
					Statistics_Last_Send_Choked + 1, Statistics_Last_Send_Distance);
			else
			{
			Statistics_Log("AA PATTERN -> condition %d (0 standing 1 moving 2 duck 3 air) | held yaw shift %.1f | held desync magnitude %.1f (-1 inherited) | groups %u | configured yaw %d | applied yaw %d | adaptive arm %d (-1 inactive) | desync mode %d | roll requested %.1f (server effect unverified)", Anti_Aim_Pattern_State.Condition, Anti_Aim_Pattern_State.Yaw_Shift, Anti_Aim_Pattern_State.Desync_Magnitude, Anti_Aim_Pattern_State.Groups, Interface_Yaw_Pattern.Integer, Anti_Aim_Applied ? Anti_Aim_Pattern_State.Applied_Yaw_Mode : -1, Anti_Aim_Applied ? Anti_Aim_Pattern_State.Adaptive_Arm : -1, Interface_Desync_Pattern.Integer, Interface_Anti_Aim_Roll.Floating_Point);
            bool Side_Ready = false;
            const float Positive = Defense_Side_Results.Positive_Probability(Anti_Aim_Primary,
                Anti_Aim_Pattern_State.Condition, &Side_Ready);
            Statistics_Log("AA SIDE -> opponent #%d | intended signed desync %.1f held for %d choked commands | positive probability %.0f%% | evidence %s | side learn %d (applies in random pose mode)",
                Anti_Aim_Primary, Anti_Aim_Pattern_State.Held_Desync, Anti_Aim_Pattern_State.Desync_Commands,
                Positive * 100.f, Side_Ready ? "weighted" : "none", Interface_Anti_Aim_Side_Learn.Integer);
			}
		}
		Correct_Movement();

		if (Send_Packet == 0)
		{
			__int32 Sequence_Number = *(__int32*)((unsigned __int32)Network_Channel + 8) = Redirected_Send_Datagram(Network_Channel, nullptr);

			Sequences[Sequence_Number % 90] = *(__int32*)540627868;
            V7_Sequences.Record(Sequence_Number, *reinterpret_cast<int*>(540627868));
		}
		else
		{
			Byte_Manager::Copy_Bytes(1, Update_Animation_Angles, sizeof(Update_Animation_Angles), Command->Angles);
        }

        // Stage every input, including a choke decision: the engine's rate
        // gate may make a different input the final command actually sent.
        Defense_Context Context;
        Context.Time = Global_Variables->Real_Time;
        Context.Configuration = Defense_Configuration_State.Epoch;
        Context.Packet_Controlled = Fakelag.Controlled;
        Context.Planned_Choke = Fakelag.Planned_Choke;
        Context.Animation_Valid = Defense_Animation.Valid;
        Context.Desired_Desync = Anti_Aim_Applied ? Anti_Aim_Pattern_State.Held_Desync : 0.f;
        Context.Modeled_Desync = Defense_Animation.Valid ? Defense_Animation.Desync(Command->Angles[1]) : 0.f;
        Context.Speed = __builtin_hypotf(Velocity[0], Velocity[1]);
        Context.Slow_Arm = Break_Lag_Arm;
        Context.Fast_Arm = Break_Lag_Fast_Arm;
        Context.Anti_Aim = Anti_Aim_Applied != 0;
        Context.Firing = In_Attack != 0;
        Context.Classic = Interface_Anti_Aim_Classic.Integer == 1;
        Context.Movement = Classic_Defense_Movement(Move_Type == 2,
            *(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE,
            (*(__int32*)((unsigned __int32)Local_Player + 692) & 2) != 0, Context.Speed);
        Context.Condition = Anti_Aim_Applied ? Anti_Aim_Pattern_State.Condition : -1;
        Context.Pattern_Arm = Anti_Aim_Applied ? Anti_Aim_Pattern_State.Adaptive_Arm : -1;
        Context.Choked = Choked_Commands;
        Context.Pose_Arm = Pose_Break_Active() ? Pose_Break_Arm : -1;
        if (Anti_Aim_Applied && Interface_Desync.Integer == 1 && Move_Type == 2
            && !V7_Group_Manual && !V7_Group_Invert
            && Choked_Commands >= 3 && Anti_Aim_Pattern_State.Desync_Commands >= 3
            && __builtin_fabsf(Anti_Aim_Pattern_State.Held_Desync) >= 45.f)
            Context.Desync_Side = Anti_Aim_Pattern_State.Held_Desync > 0.f ? 1 : 0;
        if (Fakelag.Controlled)
        {
            Context.Desync_Side = -1;
            if (Context.Anti_Aim && !Context.Firing && Interface_Desync.Integer == 1 && !V7_Group_Manual && !V7_Group_Invert
                && Context.Animation_Valid && __builtin_fabsf(Context.Modeled_Desync) >= 45.f
                && __builtin_fabsf(Defense_Wrap(Context.Modeled_Desync - Context.Desired_Desync)) <= 15.f)
                Context.Desync_Side = Context.Modeled_Desync > 0.f ? 1 : 0;
        }
        if (Interface_Anti_Aim_Classic.Integer == 1)
        {
            // Classic groups are not the r4 pipeline's states or arms: keep them out of its learners, so switching
            // back to Anti_Aim_Classic 0 finds them as they were. Record classic side/pitch for delayed feedback.
            if (Anti_Aim_Applied && !In_Attack && !V7_Manual_Direction && !V7_Invert)
            {
                Context.Classic_Side = Anti_Aim_Classic_Learned_Side();
                Context.Classic_Pitch_Down = Interface_Classic_Fake_Up.Integer == 1 ? (Classic_Pitch_Down_Now() ? 1 : 0) : -1;
            }
            Context.Anti_Aim = false;
            Context.Condition = Context.Pattern_Arm = Context.Desync_Side = Context.Pose_Arm = -1;
            Context.Desired_Desync = 0.f;
        }
        // r10.2: the real input number. A firing command's Command_Number is rewritten for spread seed 32 (Aimbot.hpp),
        // so Submit (Send_Move.hpp, which looks up the real final number) missed every packet ending on a shot: no
        // MY PATH, send distance or broken count for the packets where I fired.
        Defense_Submissions.Stage(static_cast<unsigned int>(V7_Command.Input), Context, Local_Origin);
        static float Next_Control_Log = 0.f;
        if (Global_Variables->Real_Time >= Next_Control_Log || Global_Variables->Real_Time < Next_Control_Log - 5.f)
        {
            Statistics_Log("DEFENSE CONTROL -> enabled %d seed %d continuous model %d guided %d | packet plan %d controlled %d | desired %.1f modeled %.1f | worst terminal error %.1f deg | client estimates, not server pose",
                Interface_Defense_Controller.Integer, Defense_Seed_Known, Defense_Animation.Valid, Defense_Guided,
                Fakelag.Planned_Choke, Fakelag.Controlled, Context.Desired_Desync, Context.Modeled_Desync,
                Defense_Animation.Last_Worst_Error);
            Statistics_Log("DEFENSE COST -> %u solves | avg/max %.3f/%.3f ms | no additional world traces or bone builds",
                Defense_Control_Calls, Defense_Control_Calls ? Defense_Control_Time / Defense_Control_Calls : 0., Defense_Control_Max);
            Defense_Control_Calls = 0; Defense_Control_Time = Defense_Control_Max = 0.;
            Next_Control_Log = Global_Variables->Real_Time + 5.f;
        }

		*(__int8*)((unsigned __int32)__builtin_frame_address(0) + 24) = Send_Packet;
	}

	Statistics_Perf_Add(Statistics_Perf_Copy_Command, Perf_Start);

	(decltype(&Redirected_Copy_Command)(Original_Copy_Command_Caller))(Unknown_Parameter, Command);
}
