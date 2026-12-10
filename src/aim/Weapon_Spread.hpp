#include "Combat_Angles.hpp"

// One instance per aim command/weapon. Candidate searches must not repeatedly
// enter PrimaryAttack just to obtain the same conditional spread value.
struct Weapon_Spread_Sample
{
    float Value = 0.f;
    bool Known = false;
    template <typename Read> float Get(bool cache, Read read)
    {
        if (!cache || !Known)
        {
            Value = read();
            Known = Combat_Angle_Finite(Value) && Value >= 0.f;
        }
        return Value;
    }
};

float Weapon_Spread;

void* Original_Weapon_Spread_Caller;

void* __thiscall Redirected_Weapon_Spread(void* Weapon)
{
	if (Weapon_Spread <= 0.f)
	{
		Weapon_Spread *= -1.f;

		return (decltype(&Redirected_Weapon_Spread)(Original_Weapon_Spread_Caller))(Weapon);
	}

	Weapon_Spread = *(float*)((unsigned __int32)__builtin_frame_address(0) + 72);

	return nullptr;
}
