void* Original_Send_Datagram_Caller;

__int32 __thiscall Redirected_Send_Datagram(void* Network_Channel, void* Unknown_Parameter)
{
	__int32 Sequence_Number = (decltype(&Redirected_Send_Datagram)(Original_Send_Datagram_Caller))(Network_Channel, Unknown_Parameter);
    const int Wire_Sequence = Sequence_Number;
    if (Interface_Runtime_Diagnostics.Integer != 0)
    {
        Runtime_Diagnostics.Send_Calls.Observe(V7_Now_Ms());
        Runtime_Diagnostics.Nonpositive_Send_Returns += Sequence_Number <= 0;
    }

	if (Sequence_Number > 0 && __builtin_return_address(0) == (void*)537143027)
	{
		Sequence_Number = Sequences[Sequence_Number % 90] = *(__int32*)540627868 + *(__int32*)540627872 + 1;
        V7_Sequences.Record(Wire_Sequence, Sequence_Number);
	}

	return Sequence_Number;
}
