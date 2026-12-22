//------------------------------------------------------------------------------------------------
//! Logging for the kit system. Trace prints only with m_bVerboseLogging set in RK29_KitSetup.conf.
//------------------------------------------------------------------------------------------------
class RK29_Log
{
	static bool s_bVerbose;

	protected static ref array<string> s_aOnce = {};

	//------------------------------------------------------------------------------------------------
	static void Trace(string msg)
	{
		if (s_bVerbose)
			Print(msg, LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	//! Once a session. The message is the key, so include whatever tells one fault from another.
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
