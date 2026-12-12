
__int32 Statistics_Pending_Count()
{
	return Statistics_Shot.Pending == 1 ? 1 + Statistics_Queue_Count : 0;
}

Statistics_Shot_Structure* Statistics_Pending_At(__int32 Index)
{
	return Index == 0 ? &Statistics_Shot : &Statistics_Shot_Queue[Index - 1];
}

__int8 Statistics_Has_Events(Statistics_Shot_Structure* Shot)
{
	return Shot->Impact == 1 || Shot->Damage != 0;
}

Statistics_Shot_Structure* Statistics_Find_Serial(__int32 Serial)
{
	if (Serial != 0)
	{
		for (__int32 Index = 0; Index < Statistics_Pending_Count(); Index += 1)
		{
			if (Statistics_Pending_At(Index)->Serial == Serial)
			{
				return Statistics_Pending_At(Index);
			}
		}
	}

	return nullptr;
}

__int8 Statistics_On_Ray(Statistics_Shot_Structure* Shot, float* Point, float* Along)
{
	if (Shot->Has_Ray == 0 || Statistics_Ray_Off == 1)
	{
		*Along = Shot->Last_Along + 2.f;

		return 1;
	}

	float Offset[3] =
	{
		Point[0] - Shot->Eye[0],

		Point[1] - Shot->Eye[1],

		Point[2] - Shot->Eye[2]
	};

	float Projection = Offset[0] * Shot->Direction[0] + Offset[1] * Shot->Direction[1] + Offset[2] * Shot->Direction[2];

	*Along = Projection;

	if (Projection < -16.f)
	{
		return 0;
	}

	float Across_Squared = Offset[0] * Offset[0] + Offset[1] * Offset[1] + Offset[2] * Offset[2] - Projection * Projection;

	float Limit = 32.f + 0.03f * max(Projection, 0.f);

	return Across_Squared <= Limit * Limit;
}

void Statistics_On_Local_Impact(float* Point)
{
	Combat_Local_Impact_Events += 1;
	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	for (__int32 Index = 0; Index < Statistics_Pending_Count(); Index += 1)
	{
		Statistics_Shot_Structure* Shot = Statistics_Pending_At(Index);

		__int8 Has_Events = Statistics_Has_Events(Shot);

		if (Has_Events == 1 && Shot->Event_Real_Time != Now)
		{
			continue;
		}

		float Along;

		if (Statistics_On_Ray(Shot, Point, &Along) == 0)
		{
			continue;
		}

		if (Has_Events == 1 && Along <= Shot->Last_Along + 1.f)
		{
			continue;
		}

		if (Has_Events == 0)
		{
			Shot->Event_Real_Time = Now;
		}

		Shot->Impact = 1;

		Shot->Last_Along = max(Shot->Last_Along, Along);

		Statistics_Last_Event_Serial = Shot->Serial;

		Statistics_Last_Event_Real_Time = Now;

		Statistics_Matched_Impacts += 1;

		return;
	}

	// An unmatched impact breaks the previous impact/hurt association, even in the same frame.
	Statistics_Last_Event_Serial = 0;
	Statistics_Last_Event_Real_Time = Now;

	if (Statistics_Pending_Count() != 0)
	{
		Statistics_Unmatched_Impacts += 1;

		if (Statistics_Ray_Off == 0 && Statistics_Unmatched_Impacts >= 20 && Statistics_Unmatched_Impacts > Statistics_Matched_Impacts)
		{
			Statistics_Ray_Off = 1;

			Statistics_Log("SHOT EVENTS -> ray matching off by itself: %d of %d impacts lay on no pending shot's ray; events go to the oldest open shot", Statistics_Unmatched_Impacts, Statistics_Unmatched_Impacts + Statistics_Matched_Impacts);
		}
	}
}

Statistics_Shot_Structure* Statistics_On_Local_Hurt(__int32 Victim, __int32 Hitgroup, __int32 Damage)
{
	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	Statistics_Shot_Structure* Shot = nullptr;

	if (Statistics_Last_Event_Real_Time == Now)
	{
		Shot = Statistics_Find_Serial(Statistics_Last_Event_Serial);

		if (Shot != nullptr)
		{
			if (Shot->Target != Victim || Shot->Damage != 0)
			{
				Shot = nullptr;
			}
		}
	}

	for (__int32 Index = 0; Shot == nullptr && Index < Statistics_Pending_Count(); Index += 1)
	{
		Statistics_Shot_Structure* Candidate = Statistics_Pending_At(Index);

		if (Statistics_Has_Events(Candidate) == 1 && Candidate->Event_Real_Time != Now)
		{
			continue;
		}

		if (Candidate->Target == Victim && Candidate->Damage == 0)
		{
			Shot = Candidate;
		}
	}

	if (Shot == nullptr)
	{
		return nullptr;
	}

	if (Statistics_Has_Events(Shot) == 0)
	{
		Shot->Event_Real_Time = Now;
	}

	// Keep fallback damage reportable, but never promote it back to verified feedback.
	Shot->Ambiguous |= Statistics_Last_Event_Real_Time == Now && Statistics_Last_Event_Serial == 0;

	Shot->Hitgroup = Hitgroup;

	Shot->Head |= Hitgroup == 1;

	Shot->Damage += Damage;

	Shot->Impact = 1;

	// Only a new matched impact or frame may clear unmatched-impact provenance.
	if (true)
	{
		Statistics_Last_Event_Serial = Shot->Serial;

		Statistics_Last_Event_Real_Time = Now;
	}

	return Shot->Ambiguous == 0 ? Shot : nullptr;
}

Statistics_Shot_Structure* Statistics_On_Local_Kill(__int32 Victim)
{
	float Now = (*(Global_Variables_Structure**)607726732)->Real_Time;

	Statistics_Shot_Structure* Shot = nullptr;

	if (Statistics_Last_Event_Real_Time == Now)
	{
		Shot = Statistics_Find_Serial(Statistics_Last_Event_Serial);
	}

	if (Shot == nullptr || Shot->Target != Victim || Shot->Damage == 0)
	{
		Shot = nullptr;

		for (__int32 Index = Statistics_Pending_Count() - 1; Shot == nullptr && Index >= 0; Index -= 1)
		{
			Statistics_Shot_Structure* Candidate = Statistics_Pending_At(Index);

			if (Candidate->Target == Victim && Candidate->Damage != 0 && Candidate->Event_Real_Time == Now)
			{
				Shot = Candidate;
			}
		}
	}

	if (Shot != nullptr)
	{
		Shot->Killed = 1;
	}

	return Shot != nullptr && Shot->Ambiguous == 0 ? Shot : nullptr;
}
void Statistics_Finalize_Shot()
{
	if (Statistics_Shot.Pending == 0)
	{
		return;
	}

	Statistics_Shot.Pending = 0;

	if (Statistics_Shot.Ambiguous == 1)
	{
		char Ambiguous_Name[132];

		Statistics_Get_Name(Statistics_Shot.Target, Ambiguous_Name);

		Statistics_Log("MY SHOT    -> %s (#%d) | aim %s | UNKNOWN (ambiguous event attribution, not counted)", Ambiguous_Name, Statistics_Shot.Target, Statistics_Shot.Body == 1 ? "BODY" : "head");

		return;
	}

	// Fire gate margin (Statistics_Fire_Learn). Only shots whose command really went out in a packet (Send_Move.hpp
	// marked them serialized) are evidence about the server's clock: one that never left the client says nothing
	// about the margin. The margin still never goes under Statistics_Fire_Margin_Floor (1).

	// Death receipt after firing does not establish server execution order.
	// Keep no-feedback shots in this window out of clock learning.

	__int8 No_Feedback = Statistics_Shot.Impact == 0 && Statistics_Shot.Damage == 0;

	__int8 Died_Before_Run = No_Feedback == 1 && Statistics_Local_Death_Real_Time != 0.f && Statistics_Local_Death_Real_Time >= Statistics_Shot.Fire_Real_Time;

	if (Statistics_Shot.Serialized == 1 && Died_Before_Run == 0)
	{
		Statistics_Fire_Learn(Statistics_Shot.Fire_Slack_Ticks, Statistics_Shot.Impact == 0 && Statistics_Shot.Damage == 0);
	}

	
}
void Test_Unknown_Result(int Died_Before_Run, char (&Result)[96]) {if (Died_Before_Run == 1)
			{
				snprintf(Result, sizeof(Result), "UNKNOWN (no matched feedback; death received at/after fire; command serialized %d)", Statistics_Shot.Serialized);
			}
			else
			{
				snprintf(Result, sizeof(Result), "UNKNOWN (no matched feedback; command serialized %d)", Statistics_Shot.Serialized);
			}

			
}

