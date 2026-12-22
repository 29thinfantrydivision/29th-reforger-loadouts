//------------------------------------------------------------------------------------------------
//! Verbosity switch for the kit system's per-item tracing: Trace() prints only when
//! m_bVerboseLogging is set in RK29_KitSetup.conf. Warnings and one-per-apply lines print
//! unconditionally - a briefing applies kits for the whole roster at once.
//------------------------------------------------------------------------------------------------
class RK29_Log
{
	//! set from RK29_KitSetup at manager init
	static bool s_bVerbose;

	protected static ref array<string> s_aOnce = {};

	//------------------------------------------------------------------------------------------------
	static void Trace(string msg)
	{
		if (s_bVerbose)
			Print(msg, LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Printed once a session: RK29_OfferBuilder.Build runs on every pick the menu takes. The message is the key,
	//! so include whatever distinguishes one instance of a fault from another.
	static void Once(string message, LogLevel level)
	{
		if (s_aOnce.Contains(message))
			return;

		s_aOnce.Insert(message);
		Print(message, level);
	}

	//------------------------------------------------------------------------------------------------
	static void ForgetOnce()
	{
		s_aOnce.Clear();
	}
}
