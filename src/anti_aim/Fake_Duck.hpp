#pragma once

// Fake_Duck: changes my duck state so the hitboxes the server traces his bullets against are not the ones his
// resolver aimed at. 0 off, 1 while Fake_Duck_Key is held (default Left Ctrl).
// The old value 2 also uses hold behavior for saved configurations.
//
// Why not CS:GO's fake duck: there the duck amount is a networked blend, so choked commands can stand while the sent
// one looks ducked. Here other players see me crouched only by FL_DUCKING (m_fFlags +0x2B4, bit 2), which on the
// ground is set only once a duck has finished (a few tenths of a second), so a packet group can't stand and look
// ducked at once. What this engine does allow is the gap Pose_Break uses (Pose_Break.hpp): lag compensation moves me
// back to a record's origin, mins / maxs and feet yaw, but the hitboxes come from my animation NOW, and the crouch
// sequence is part of the animation. So a duck change between his record and his shot moves my head about 18 units up
// or down from where he aims:
//   - record standing, now ducked: his shot at the standing head passes over the crouched one;
//   - record ducked, now standing: his shot at the crouched head lands on the standing neck / chest.
//
// In the air ducking is instant and keeps the head in place (the feet are pulled up 18 units, FinishDuck), so the
// state is drawn per packet group like Pose_Break: random with Pose_Break's random arm, otherwise alternating. On the
// ground it crouch-spams at the speed the duck itself allows: press duck until FL_DUCKING is set, release until it
// clears (no duck spam penalty in v34). Moving crouched is slower, which is why this is held on the ground, not always.
//
// Not tested in the game. It rests on the same reading of the SDK as Pose_Break (lag compensation keeps no
// animation). Shots at me while it is on are tagged "fake duck air" / "fake duck ground" in the log.

__int8 Fake_Duck_Flip;

// Real time span of the last stretch with Fake_Duck on, and whether that was on the ground (for the log)

float Fake_Duck_Since = -1.f;

float Fake_Duck_Last = -1.f;

__int8 Fake_Duck_On_Ground;

__int8 Fake_Duck_Key_Down()
{
	DWORD Foreground_Process = 0;

	GetWindowThreadProcessId(GetForegroundWindow(), &Foreground_Process);

	if (Foreground_Process != GetCurrentProcessId())
	{
		return 0;
	}

	__int32 Key = Interface_Fake_Duck_Key.Integer;

    // Earlier profiles used generic Ctrl. Keep that binding on Left Ctrl.
    if (Key == VK_CONTROL) Key = VK_LCONTROL;

	if (Key <= 0 || Key > 254)
	{
		return 0;
	}

	return (GetAsyncKeyState(Key) & 0x8000) != 0;
}

// -1: Fake_Duck is off for this command (the duck button is left as it is); 0 release duck; 1 hold duck

// Without engine reads (tests/fake_duck.cpp): Flags is m_fFlags

__int8 Fake_Duck_Decide_State(__int8 Key_Down, __int8 On_Ground, __int32 Flags, __int32 Choked_Commands, float Real_Time, float Interval)
{
	if (Interface_Fake_Duck.Integer == 0 || Key_Down == 0)
	{
		return -1;
	}

	if (Real_Time - Fake_Duck_Last > Interval * 2.f || Fake_Duck_Last > Real_Time)
	{
		Fake_Duck_Since = Real_Time;
	}

	Fake_Duck_Last = Real_Time;

	Fake_Duck_On_Ground = On_Ground;

	if (On_Ground == 0)
	{
		// First command of a packet group: this group's state, held for all its commands

		if (Choked_Commands == 0)
		{
			if (Pose_Break_Active() == 1 && Pose_Break_Arm == 0)
			{
				Fake_Duck_Flip = Anti_Aim_Random_U32() & 1;
			}
			else
			{
				Fake_Duck_Flip ^= 1;
			}
		}

		return Fake_Duck_Flip;
	}

	// On the ground: down until fully ducked, up until fully standing (FL_DUCKING stays set while standing up)

	return (Flags & 2) == 0;
}

__int8 Fake_Duck_Decide(void* Local_Player, __int8 Move_Type, __int32 Choked_Commands, float Real_Time, float Interval)
{
	if (Interface_Fake_Duck.Integer == 0 || Move_Type != 2)
	{
		return -1;
	}

	__int8 On_Ground = *(void**)((unsigned __int32)Local_Player + 456) != INVALID_HANDLE_VALUE;

	return Fake_Duck_Decide_State(Fake_Duck_Key_Down(), On_Ground, *(__int32*)((unsigned __int32)Local_Player + 692), Choked_Commands, Real_Time, Interval);
}

// For the log: was Fake_Duck on when he fired (Time: Statistics_Anti_Aim_Lag)

const char* Fake_Duck_Tag_At(float Time)
{
	if (Fake_Duck_Since < 0.f || Time < Fake_Duck_Since - 0.05f || Time > Fake_Duck_Last + 0.05f)
	{
		return "";
	}

	return Fake_Duck_On_Ground == 1 ? ", fake duck ground" : ", fake duck air";
}

// Standalone airborne crouch desync decoupled from Left Ctrl: in CS:S v34 air ducking is instant and shifts
// hitbox Z +18u without slowing horizontal speed, breaking enemy Z extrapolation on broken-LC hops.
inline __int8 Air_Crouch_Desync_Decide(bool Enabled, __int8 Move_Type, bool On_Ground,
    __int32 Choked_Commands, __int8& Flip_State, unsigned int Random_U32)
{
    if (!Enabled || Move_Type != 2 || On_Ground) return -1;
    if (Choked_Commands == 0)
    {
        Flip_State = (Random_U32 & 1u) ? 1 : 0;
    }
    return Flip_State;
}
