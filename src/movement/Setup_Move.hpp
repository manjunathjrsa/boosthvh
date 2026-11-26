void* Original_Setup_Move_Caller;

void __thiscall Redirected_Setup_Move(void* Unknown_Parameter_1, void* Player, void* Unknown_Parameter_2, void* Unknown_Parameter_3, void* Unknown_Parameter_4)
{
	// Native SetupMove copies the authoritative m_flMaxspeed (+0xDA0) to
	// CMoveData (+0x3C). Replacing it with weapon-script speed ignored server
	// movement modifiers and scoping, producing repeated prediction errors.
	// Preserve networked base velocity too (moving surfaces/server impulses).
	(decltype(&Redirected_Setup_Move)(Original_Setup_Move_Caller))(Unknown_Parameter_1, Player, Unknown_Parameter_2, Unknown_Parameter_3, Unknown_Parameter_4);
}
