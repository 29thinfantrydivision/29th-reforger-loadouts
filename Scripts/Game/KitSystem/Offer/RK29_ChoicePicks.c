//------------------------------------------------------------------------------------------------
//! A list of picks: finding one, adding one, and its text on the wire.
//------------------------------------------------------------------------------------------------
class RK29_ChoicePicks
{
	//! Caps on a pick wire, which arrives from a client. Over either one the whole wire is refused. The
	//! biggest kit sends about 50 picks.
	static const int WIRE_MAX_CHARS = 4096;
	static const int WIRE_MAX_PICKS = 128;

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
	//! A pick that deliberately names nothing. PickedEntry answers null for that and for no pick at all.
	static bool HasExplicitBarePick(array<ref RK29_ChoicePick> picks, string group)
	{
		RK29_ChoicePick pick = FindPick(picks, group);
		if (!pick)
			return false;

		return pick.m_sEntry == "";
	}

	//------------------------------------------------------------------------------------------------
	//! "group=entry:count;group=entry;group=" - an empty entry is a deliberate None.
	static string EncodePicks(array<ref RK29_ChoicePick> picks)
	{
		if (!picks)
			return "";
		// sorted, so that the same picks made in another order give the same text: presets are matched by it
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

				// a client's number: refuse the absurd here, PickedCount applies the entry's own ceiling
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

		if (clamped > 0)
			Print(string.Format("[RK29] %1 pick count(s) out of range - held to bounds", clamped),
				LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Ask before a save or an apply: the server refuses a wire over either cap and issues every default
	//! without a word to the player.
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
