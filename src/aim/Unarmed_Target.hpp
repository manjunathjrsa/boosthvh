#pragma once

// r12.9.15: an enemy with no weapon in his hands. The "!ak!m3" plugin bug strips the primary and leaves nothing active,
// and the model then shows its reference T-pose on the server and on every client alike: the active weapon is
// networked, and both sides pick the animation from it. That pose has no aim pitch and no upper-body yaw, so the
// resolver's side and pitch guesses do not move his head. While he is unarmed:
//   - the head is aimed at its center (the learned aim heights were learned on animated heads);
//   - the bruteforce does not step to its next angle when I fire;
//   - the result of the shot trains no learner (resolver angle, aim height, pitch arms), so his anti-aim history is
//     still clean when he takes a weapon back out.
// He also cannot shoot until he switches to a weapon.

inline bool Unarmed_Target(int Number)
{
	if (Number <= 0 || Number >= 65)
	{
		return false;
	}

	void* Entity = *(void**)((unsigned __int32)607973860 + ((Number - 4097) << 4));

	if (Entity == nullptr || *(__int8*)((unsigned __int32)Entity + 135) != 0)
	{
		return false;
	}

	using Get_Active_Weapon_Type = void*(__thiscall*)(void* Entity);

	return Get_Active_Weapon_Type(604036352)(Entity) == nullptr;
}

// The head height for this enemy: the center while he is unarmed, else the height asked for

inline float Unarmed_Head_Height(int Number, float Height)
{
	return Unarmed_Target(Number) ? .5f : Height;
}
