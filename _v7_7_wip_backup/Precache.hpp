// Materials as they are loaded (CMaterial::Precache, MaterialSystem.dll):
//   - world textures ("World textures" group): see-through walls, Wall_Alpha opacity and Wall_Tint color;
//   - player models ("models/player/..."): Player_Chams draws them through walls (MATERIAL_VAR_IGNOREZ),
//     tinted by team (T orange, CT blue).
// The materials are remembered, so changing these settings applies at once. World materials are forgotten on
// disconnect (Redirected_Shutdown) because the next map loads its own; player model materials are used on every
// map, so they stay loaded and are kept.
// CMaterial vtable (MaterialSystem.dll 0x10078E40, v34): +0 GetName, +4 GetTextureGroupName, +116 AlphaModulate,
// +120 ColorModulate, +124 SetMaterialVarFlag.
//
// The hooked function (0x100068D0) is the inner step of CMaterial::Precache (0x100055E0), which sets the "precached"
// flag (+0x20 & 2) only after it returns. Player materials must not be touched inside the hook: SetMaterialVarFlag
// before it needs shader parameters that don't exist yet (null pointer crash), and ColorModulate after it calls
// Precache again, which re-enters the hook (endless recursion, stack overflow). So the hook only queues them, and
// Precache_Apply_Pending applies them on the next tick, once the material is marked precached.

struct Precache_Material_Structure
{
	void* Material;

	__int8 Team;

	__int8 Pending;

	// The material's vtable when it was queued (see Precache_Player_Team)

	void* Table;
};

__int8 Precache_Is_Ready(void* Material)
{
	return (*(unsigned __int16*)((unsigned __int32)Material + 32) & 2) != 0 && *(void**)((unsigned __int32)Material + 36) != nullptr;
}

// Player materials are kept across disconnects, but the engine may free one that the next map doesn't use, and the
// memory can be unmapped or reused. Before every use: the vtable must still be the one it was queued with and the name
// must still be a player model's. Returns the team from the name (2 T, 3 CT), or 0 if it is not a player material any
// more (the entry is then dropped; if the material is loaded again, the hook queues it again).

__int8 Precache_Player_Team(void* Material, void* Table)
{
	__try
	{
		if (*(void**)Material != Table)
		{
			return 0;
		}

		using Get_Name_Type = char*(__thiscall**)(void* Material);

		char* Name = (*Get_Name_Type(*(unsigned __int32*)Material + 0))(Material);

		if (Name == nullptr)
		{
			return 0;
		}

		if (_strnicmp(Name, "models/player/", 14) != 0)
		{
			return 0;
		}

		return _strnicmp(Name + 14, "ct_", 3) == 0 ? 3 : 2;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 0;
	}
}

// World materials are forgotten on disconnect, but a map change on the same server doesn't disconnect, and the engine
// frees the old map's materials that the new one doesn't use. So the same check as for player materials: same vtable
// as when it was remembered, and still in the "World textures" group, read under __try.

struct Precache_World_Structure
{
	void* Material;

	void* Table;
};

__int8 Precache_World_Valid(void* Material, void* Table)
{
	__try
	{
		if (*(void**)Material != Table)
		{
			return 0;
		}

		using Get_Group_Type = char*(__thiscall**)(void* Material);

		char* Group = (*Get_Group_Type(*(unsigned __int32*)Material + 4))(Material);

		return Group != nullptr && *(unsigned __int16*)Group == 'oW';
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return 0;
	}
}

std::vector<Precache_World_Structure> Precache_World_Materials;

std::vector<Precache_Material_Structure> Precache_Player_Materials;

// Some player material is waiting for Precache_Apply_Pending

__int8 Precache_Any_Pending;
size_t Precache_Pending_Cursor;

// My team (2 T, 3 CT) when the player materials were last applied; chams go on the other team's models only

__int32 Precache_Local_Team;

void Precache_Apply_World(void* Material)
{
	float Tint[3] = { 1.f, 1.f, 1.f };

	sscanf(Interface_Wall_Tint.String, "%f %f %f", &Tint[0], &Tint[1], &Tint[2]);

	using Alpha_Modulate_Type = void(__thiscall**)(void* Material, float Alpha);

	(*Alpha_Modulate_Type(*(unsigned __int32*)Material + 116))(Material, std::clamp(Interface_Wall_Alpha.Floating_Point, 0.f, 1.f));

	using Color_Modulate_Type = void(__thiscall**)(void* Material, float Red, float Green, float Blue);

	(*Color_Modulate_Type(*(unsigned __int32*)Material + 120))(Material, Tint[0], Tint[1], Tint[2]);
}

void Precache_Apply_Player(Precache_Material_Structure* Entry)
{
	// Freed or reused since it was queued: mark the entry for Precache_Drop_Dead

	__int8 Team = Precache_Player_Team(Entry->Material, Entry->Table);

	if (Team == 0)
	{
		Entry->Material = nullptr;

		Entry->Pending = 0;

		return;
	}

	Entry->Team = Team;

	// Not precached yet (see the top of this file): leave it for Precache_Apply_Pending

	if (Precache_Is_Ready(Entry->Material) == 0)
	{
		Entry->Pending = 1;

		return;
	}

	Entry->Pending = 0;

	// Enemy team only: the material is shared by everyone on a team, and drawing through walls (IGNOREZ) also draws a
	// model's far side through its near side, which made my own model and my teammates look transparent

	__int8 Enabled = Interface_Player_Chams.Integer != 0 && Entry->Team != Precache_Local_Team;

	using Set_Material_Var_Flag_Type = void(__thiscall**)(void* Material, __int32 Flag, __int8 On);

	(*Set_Material_Var_Flag_Type(*(unsigned __int32*)Entry->Material + 124))(Entry->Material, 32768, Enabled);

	using Color_Modulate_Type = void(__thiscall**)(void* Material, float Red, float Green, float Blue);

	if (Enabled == 0)
	{
		(*Color_Modulate_Type(*(unsigned __int32*)Entry->Material + 120))(Entry->Material, 1.f, 1.f, 1.f);
	}
	else
	{
		if (Entry->Team == 2)
		{
			(*Color_Modulate_Type(*(unsigned __int32*)Entry->Material + 120))(Entry->Material, 1.f, 0.45f, 0.1f);
		}
		else
		{
			(*Color_Modulate_Type(*(unsigned __int32*)Entry->Material + 120))(Entry->Material, 0.2f, 0.6f, 1.f);
		}
	}
}

// Entries Precache_Apply_Player found freed (after the loop over the list, never inside it)

void Precache_Drop_Dead()
{
	std::erase_if(Precache_Player_Materials, [](Precache_Material_Structure& Entry) -> bool
	{
		return Entry.Material == nullptr;
	});
}

// Change handler of Wall_Alpha, Wall_Tint and Player_Chams

void Precache_Apply_All()
{
	std::erase_if(Precache_World_Materials, [](Precache_World_Structure& Entry) -> bool
	{
		return Precache_World_Valid(Entry.Material, Entry.Table) == 0;
	});

	for (Precache_World_Structure& Entry : Precache_World_Materials)
	{
		Precache_Apply_World(Entry.Material);
	}

	for (Precache_Material_Structure& Entry : Precache_Player_Materials)
	{
		Entry.Pending = 1;
	}
	Precache_Any_Pending = !Precache_Player_Materials.empty();
	Precache_Pending_Cursor = 0;

	Precache_Drop_Dead();
}

// Called every tick (Redirected_Move): player materials queued by the hook, once the game has finished precaching them

void Precache_Apply_Pending()
{
	// Team changed (joined, switched sides): redo every player material for the new enemy team

	void* Local_Player = *(void**)607867332;

	if (Local_Player != nullptr)
	{
		__int32 Local_Team = *(__int32*)((unsigned __int32)Local_Player + 144);

		if (Local_Team != Precache_Local_Team)
		{
			Precache_Local_Team = Local_Team;

			for (Precache_Material_Structure& Entry : Precache_Player_Materials)
			{
				Entry.Pending = 1;
			}

			Precache_Any_Pending = 1;
			Precache_Pending_Cursor = 0;
		}
	}

	if (Precache_Any_Pending == 0)
	{
		return;
	}

	// A render frame may run several movement ticks. Share the budget across
	// them, rather than repeating an entire material setup burst every tick.
	static int Last_Frame = -1, Applied = 0;
	static double Spent = 0.;
	const int Frame = (*(Global_Variables_Structure**)607726732)->Frame_Count;
	if (Frame != Last_Frame) { Last_Frame = Frame; Applied = 0; Spent = 0.; }
	if (Applied >= 2 || Spent >= .25) return;
	const size_t Count = Precache_Player_Materials.size();
	for (size_t Visited = 0; Visited < Count && Applied < 2 && Spent < .25; ++Visited)
	{
		const size_t Index = Precache_Pending_Cursor++ % Count;
		if (!Precache_Player_Materials[Index].Pending) continue;
		// Material calls can re-enter the precache hook and grow this vector.
		// Keep the work item on the stack and reacquire its stored entry after.
		auto Work = Precache_Player_Materials[Index];
		void* Identity = Work.Material;
		Precache_Player_Materials[Index].Pending = 0;
		const double Start = V7_Now_Ms();
		Precache_Apply_Player(&Work);
		Spent += V7_Now_Ms() - Start;
		++Applied;
		if (Index < Precache_Player_Materials.size() && Precache_Player_Materials[Index].Material == Identity)
		{
			Precache_Player_Materials[Index].Material = Work.Material;
			Precache_Player_Materials[Index].Pending |= Work.Pending;
		}
	}
	Precache_Any_Pending = std::any_of(Precache_Player_Materials.begin(), Precache_Player_Materials.end(),
		[](const auto& Entry) { return Entry.Pending != 0; });

	Precache_Drop_Dead();
}

void* Original_Precache_Caller;

__int8 __thiscall Redirected_Precache(void* Material)
{
	if ((*(unsigned __int16*)((unsigned __int32)Material + 32) & 2) == 0)
	{
		static __int8 Precache;

		if (Precache == 0)
		{
			Precache = 1;

			using Get_Group_Type = char*(__thiscall**)(void* Material);

			using Get_Name_Type = char*(__thiscall**)(void* Material);

			if (*(unsigned __int16*)(*Get_Group_Type(*(unsigned __int32*)Material + 4))(Material) == 'oW')
			{
				Precache_Apply_World(Material);

				__int8 Known = 0;

				for (Precache_World_Structure& Existing : Precache_World_Materials)
				{
					if (Existing.Material == Material)
					{
						// The same address may now be a different material: take its current vtable

						Existing.Table = *(void**)Material;

						Known = 1;
					}
				}

				if (Known == 0)
				{
					Precache_World_Materials.push_back({ Material, *(void**)Material });
				}
			}
			else
			{
				char* Name = (*Get_Name_Type(*(unsigned __int32*)Material + 0))(Material);

				if (Name != nullptr)
				{
					if (_strnicmp(Name, "models/player/", 14) == 0)
					{
						// Only queued here (see the top of this file); a material loaded again is queued again

						__int8 Known = 0;

						for (Precache_Material_Structure& Existing : Precache_Player_Materials)
						{
							if (Existing.Material == Material)
							{
								Existing.Pending = 1;

								Known = 1;
							}
						}

						if (Known == 0)
						{
							Precache_Player_Materials.push_back({ Material, (__int8)(_strnicmp(Name + 14, "ct_", 3) == 0 ? 3 : 2), 1, *(void**)Material });
						}

						Precache_Any_Pending = 1;
					}
				}
			}

			Precache = 0;
		}
	}

	return (decltype(&Redirected_Precache)(Original_Precache_Caller))(Material);
}
