//------------------------------------------------------------------------------------------------
//! A list of picks: finding one, adding one, and its text on the wire.
//------------------------------------------------------------------------------------------------
class RK29_ChoicePicks
{
	//! The door on a pick wire, which arrives from a client. Every apply and saved kit sends the FULL
	//! expanded list (ExpandPicks), estimated at ~50 picks for the biggest kit. Over either cap the
	//! wire is refused whole, so a hostile string cannot buy log lines or picks in proportion to its
	//! length - which is also why the client checks WireFits before it sends or saves.
	static const int WIRE_MAX_CHARS = 4096;
	static const int WIRE_MAX_PICKS = 128;

	//============================================================================================
	// Picks
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	static RK29_ChoicePick FindPick(array<ref RK29_ChoicePick> picks, string group)
	{
		if (!picks)
			return null;
		foreach (RK29_ChoicePick p : picks)
		{
			if (p && p.m_sGroup == group)
				return p;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A pick that deliberately names nothing, as opposed to no pick at all. PickedEntry answers
	//! null for both; only the explicit one is an instruction, which is what lets several groups
	//! share one attachment seat without the unpicked ones clearing it.
	static bool HasExplicitBarePick(array<ref RK29_ChoicePick> picks, string group)
	{
		RK29_ChoicePick pick = FindPick(picks, group);
		if (!pick)
			return false;

		return pick.m_sEntry == "";
	}

	//------------------------------------------------------------------------------------------------
	//! "group=entry:count;group=entry;group=" - empty entry means deliberately bare.
	static string EncodePicks(array<ref RK29_ChoicePick> picks)
	{
		if (!picks)
			return "";
		// One spelling per set of picks: presets are matched by comparing this string, so the same
		// kit reached by a different sequence of clicks must encode the same. Sorted; nothing reads
		// the wire in order
		array<string> parts = {};
		foreach (RK29_ChoicePick p : picks)
		{
			if (!p || p.m_sGroup == "")
				continue;
			string part = p.m_sGroup + "=" + p.m_sEntry;
			if (p.m_iCount != 1)
				part += ":" + p.m_iCount.ToString();
			parts.Insert(part);
		}
		parts.Sort();
		string s = "";
		foreach (string part : parts)
		{
			if (s != "")
				s += ";";
			s += part;
		}
		return s;
	}

	//------------------------------------------------------------------------------------------------
	static void ParsePicks(string wire, notnull array<ref RK29_ChoicePick> outPicks)
	{
		if (wire == "")
			return;

		if (wire.Length() > WIRE_MAX_CHARS)
		{
			Print(string.Format("[RK29] pick wire refused - %1 chars, cap %2", wire.Length(),
				WIRE_MAX_CHARS), LogLevel.WARNING);
			return;
		}

		array<string> parts = {};
		wire.Split(";", parts, true);
		if (parts.Count() > WIRE_MAX_PICKS)
		{
			Print(string.Format("[RK29] pick wire refused - %1 picks, cap %2", parts.Count(),
				WIRE_MAX_PICKS), LogLevel.WARNING);
			return;
		}

		int clamped = 0;
		foreach (string part : parts)
		{
			int eq = part.IndexOf("=");
			if (eq <= 0)
				continue;

			RK29_ChoicePick pick = new RK29_ChoicePick();
			pick.m_sGroup = part.Substring(0, eq);

			string rest = part.Substring(eq + 1, part.Length() - eq - 1);
			int colon = rest.IndexOf(":");
			if (colon >= 0)
			{
				pick.m_sEntry = rest.Substring(0, colon);

				// Bounded at the door: nothing about this string proves it came from the menu. The
				// entry's own ceiling is applied later by PickedCount, which needs the resolved
				// offer; this only refuses the absurd
				int asked = rest.Substring(colon + 1, rest.Length() - colon - 1).ToInt();
				pick.m_iCount = asked;
				if (pick.m_iCount < 0)
					pick.m_iCount = 0;
				if (pick.m_iCount > RK29_ResolvedEntry.COUNT_HARD_CEILING)
					pick.m_iCount = RK29_ResolvedEntry.COUNT_HARD_CEILING;
				if (asked != pick.m_iCount)
					clamped++;
			}
			else
			{
				pick.m_sEntry = rest;
			}
			outPicks.Insert(pick);
		}

		// one line per wire, not per pick: the content is the client's and is not echoed
		if (clamped > 0)
			Print(string.Format("[RK29] %1 pick count(s) out of range - held to bounds", clamped),
				LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Would this wire pass ParsePicks' door? Over either cap the server refuses the whole list and
	//! issues every default without a word, so Save and Apply ask this first and refuse loudly.
	static bool WireFits(string wire)
	{
		if (wire.Length() > WIRE_MAX_CHARS)
			return false;

		array<string> parts = {};
		wire.Split(";", parts, true);
		return parts.Count() <= WIRE_MAX_PICKS;
	}

	//------------------------------------------------------------------------------------------------
	static void AddPick(notnull array<ref RK29_ChoicePick> outFull, string group, string entry,
		int count)
	{
		RK29_ChoicePick pick = new RK29_ChoicePick();
		pick.m_sGroup = group;
		pick.m_sEntry = entry;
		pick.m_iCount = count;
		outFull.Insert(pick);
	}

	//------------------------------------------------------------------------------------------------
	static void Copy(notnull array<ref RK29_ChoicePick> picks, notnull array<ref RK29_ChoicePick> outPicks)
	{
		foreach (RK29_ChoicePick pick : picks)
		{
			if (pick)
				AddPick(outPicks, pick.m_sGroup, pick.m_sEntry, pick.m_iCount);
		}
	}
}
