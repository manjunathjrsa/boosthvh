float Shot_Time;

void Lag_Records_Reset_Player(int Number);

// Enemy shots at me, collected per shooter while the events of a packet come in, and handled once on the next command.
// One shot can produce several events (penetration impacts, shotgun pellets, player_hurt), this counts it once,
// and a hit wins over a near miss of the same shot.

struct Shot_At_Me_Structure
{
	__int8 Pending;

	__int8 Hurt;

	float Distance;
};

Shot_At_Me_Structure Shots_At_Me[65];

void Note_Shot_At_Me(__int32 Enemy, __int8 Hurt, float Distance)
{
	Shot_At_Me_Structure* Shot = &Shots_At_Me[Enemy];

	if (Shot->Pending == 0)
	{
		Shot->Pending = 1;

		Shot->Hurt = 0;

		Shot->Distance = Distance;
	}

	Shot->Hurt |= Hurt;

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

			Statistics_On_Shot_At_Me(Enemy, Shot->Hurt, Shot->Distance);

			Anti_Aim_Threat = Enemy;

			Anti_Aim_Threat_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;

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

void __stdcall Event_Processor(void* Event)
{
	void* Local_Player = *(void**)607867332;

	if (Local_Player != nullptr)
	{
		using Get_Name_Type = char*(__thiscall*)(void* Event);

		char* Name = Get_Name_Type(537579280)(Event);

		using Identifier_To_Number_Type = __int32(__thiscall*)(void* Engine, __int32 Identifier);

		using Get_Integer_Type = __int32(__thiscall*)(void* Event, char* Key, void* Unknown_Parameter);

		__int32 Local_Number = *(__int32*)((unsigned __int32)Local_Player + 80);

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
						Victim_Data->Health = 100;

						Victim_Data->Body_Damage_Life = 0;

						Victim_Data->Armor_Known = 0;

						Victim_Data->Helmet_Known = 0;

						Victim_Data->Velocity_Samples = 0;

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
						if (Victim_Number == Local_Number)
						{
							Shot_Time = 0.f;
							Recent_Player_Data_Number = 0;
							Statistics_Shot.Pending = 0;
							Statistics_Queue_Count = 0;
							Statistics_Manual_Shot_Time = 0.f;
							Statistics_Last_Shot_Server_Time = 0.f;
							Statistics_Last_Event_Serial = 0;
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
									Note_Shot_At_Me(Inflictor_Number, 1, 0.f);
								}
							}
						}

						if (Name[7] == 'd')
						{
							// No more commands until I respawn: count the shot that killed me now

							Flush_Shots_At_Me();

							Statistics_On_Killed_By(Inflictor_Number, Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr));

							Player_Data_Structure* Player_Data = &Players_Data[Inflictor_Number];

							Player_Data->Memory_Tolerance = 0;

							if (Interface_Commentator.Integer == 1)
							{
								PlaySoundW((wchar_t*)Sounds_Laugh, nullptr, SND_ASYNC | SND_MEMORY);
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

							__int8 Credited = Credited_Shot != nullptr && Credited_Shot->Angle_Index >= 0;

							if (Victim_Number == Recent_Player_Data_Number || Credited == 1)
							{
								__int8 Revert = 1;

								Player_Data_Structure* Player_Data = &Players_Data[Victim_Number];

								if (Name[7] == 'h')
								{
									if (Interface_Aim_Intersection.Integer == 0)
									{
										Revert = Get_Integer_Type(537579136)(Event, (char*)"hitgroup", nullptr);
									}

									if (Revert == 1)
									{
										if (Player_Data->Memory_Tolerance == 0)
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
										if (Interface_Aim_Intersection.Integer == 0)
										{
											Revert = Get_Integer_Type(537579136)(Event, (char*)"headshot", nullptr);
										}

										if (Revert == 1)
										{
											if (Player_Data->Memory_Tolerance == 0)
											{
												Player_Data->Tolerance = 0;

												Player_Data->Memorized_Y = Bruteforce_Angles[Player_Data->Shots_Fired];
											}

											Player_Data->Memory_Tolerance = Interface_Bruteforce_Memory_Tolerance.Integer;
										}
									}
								}
							}

							if (Name[7] == 'd')
							{
								if (Interface_Commentator.Integer == 1)
								{
									PlaySoundW((wchar_t*)Sounds_Exclamation, nullptr, SND_ASYNC | SND_MEMORY);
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
				if (Is_Enemy(Shooter_Number) == 1)
				{
					Anti_Bruteforce_Pending_Switch = 1;

					// Resolver_On_Shot: the update that comes with this event shows his real aim angles

					if (Shooter_Number > 0 && Shooter_Number < 65)
					{
						Players_Data[Shooter_Number].Fire_Real_Time = (*(Global_Variables_Structure**)607726732)->Real_Time;
					}
				}
			}
		}
	}
}
