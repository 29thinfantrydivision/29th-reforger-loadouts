//------------------------------------------------------------------------------------------------
//! The checker's messages.
//------------------------------------------------------------------------------------------------
class RK29_LintReport
{
	//------------------------------------------------------------------------------------------------
	static void ComplainIfBadName(string name, string place, notnull array<string> said)
	{
		string lower = name;
		lower.ToLower();
		if (name == "" || lower != name || name.Contains(RK29_TagRules.FIELD_SEPARATOR)
			|| name.Contains(RK29_TagRules.RULE_SEPARATOR) || name.Contains(" "))
			Complain(place + " needs a lower case name without spaces, '" + RK29_TagRules.FIELD_SEPARATOR
				+ "' or '" + RK29_TagRules.RULE_SEPARATOR + "'", said);
	}

	//------------------------------------------------------------------------------------------------
	//! One complaint per id, naming the first reserved character found.
	static void ComplainIfReserved(string what, string id, string reserved, string where,
		notnull array<string> said)
	{
		for (int i = 0, n = reserved.Length(); i < n; i++)
		{
			string c = reserved.Get(i);
			if (id.IndexOf(c) < 0)
				continue;

			Complain(string.Format("%1 %2 '%3' holds '%4', which the pick wire"
				+ " reserves - saved kits and applies would split it", where, what, id, c), said);
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	static void Complain(string what, notnull array<string> said)
	{
		if (said.Contains(what))
			return;
		said.Insert(what);
		Print("[RK29] config ERROR - " + what, LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	static void Warn(string what, notnull array<string> said)
	{
		if (said.Contains(what))
			return;
		said.Insert(what);
		Print("[RK29] config WARNING - " + what, LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	static void TallyChange(string what, bool hit, notnull array<string> hits,
		notnull array<string> misses)
	{
		if (hit)
			hits.Insert(what);
		else if (!misses.Contains(what))
			misses.Insert(what);
	}
}
