void* Original_Packet_Start_Caller;

// Lag_Exploit_Desync (NIGHT1717 technique): the value passed here is the command number this packet carries, which
// Redirected_Send_Datagram stored in the Sequences ring and which the engine writes as the on-wire outgoing
// sequence. Adding N * MULTIPLAYER_BACKUP jumps that wire sequence forward, so the server's record of my command
// timeline is offset from the real one, while my own prediction (which reads lastoutgoingcommand directly) is
// untouched. A constant forward bias, not NIGHT's per-command accumulation: the server still sees a monotonic
// stream, so it is less likely to drop packets outright, but the timeline offset is the same. Only with
// Alternative 1 (the choke model this rides on). Experimental; LAG DESYNC logs it.
constexpr __int32 V7_Multiplayer_Backup = 150;

inline __int32 V7_Lag_Exploit_Desync_Offset()
{
    if (Interface_Lag_Exploit_Desync.Integer <= 0 || Interface_Alternative.Integer != 1) return 0;
    const __int32 Steps = Interface_Lag_Exploit_Desync.Integer > 8 ? 8 : Interface_Lag_Exploit_Desync.Integer;
    return Steps * V7_Multiplayer_Backup;
}

void __thiscall Redirected_Packet_Start(void* Unknown_Parameter_1, void* Unknown_Parameter_2, __int32 Outgoing_Sequence_Number)
{
    int Command = 0;
    if (V7_Sequences.Find(Outgoing_Sequence_Number, Command)) V7_Shift.Observe_Ack(Command);
    const __int32 Wire_Command = Sequences[Outgoing_Sequence_Number % 90];
    const __int32 Desync_Offset = V7_Lag_Exploit_Desync_Offset();
    {
        static __int8 Desync_Logged = -1;
        if ((Desync_Offset != 0) != Desync_Logged)
        {
            Desync_Logged = Desync_Offset != 0;
            Statistics_Log("LAG DESYNC -> %s", Desync_Offset != 0
                ? "on: on-wire sequence jumped forward (NIGHT1717 technique); server timeline offset from real, test for rubber-banding"
                : (Interface_Lag_Exploit_Desync.Integer > 0 ? "off: needs Alternative 1" : "off"));
        }
    }
    (decltype(&Redirected_Packet_Start)(Original_Packet_Start_Caller))(Unknown_Parameter_1, Unknown_Parameter_2, Wire_Command + Desync_Offset);
}
