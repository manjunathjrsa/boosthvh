void* Original_Interpolate_Caller;

__int8 __thiscall Redirected_Interpolate(void* Entity, void* Unknown_Parameter)
{
	if (Interface_Smooth_Visuals.Integer == 1 || Entity == *(void**)607867332)
	{
		return (decltype(&Redirected_Interpolate)(Original_Interpolate_Caller))(Entity, Unknown_Parameter);
	}

	return 1;
}