//------------------------------------------------------------------------------------------------
//! The checker's messages.
//------------------------------------------------------------------------------------------------
class RK29_LintReport
{
	//! What this check of the config has said: a mistake several kits share is one line.
	protected static ref set<string> s_Said = new set<string>();

	//------------------------------------------------------------------------------------------------
	static void Begin()
	{
		s_Said.Clear();
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfBadName(string name, string place)
	{
		string lower = name;
		lower.ToLower();
		if (name == "" || lower != name || name.Contains(RK29_TagRules.FIELD_SEPARATOR)
			|| name.Contains(RK29_TagRules.RULE_SEPARATOR) || name.Contains(" "))
			Complain(place + " needs a lower case name without spaces, '" + RK29_TagRules.FIELD_SEPARATOR
				+ "' or '" + RK29_TagRules.RULE_SEPARATOR + "'");
	}

	//------------------------------------------------------------------------------------------------
	//! One complaint per id, naming the first reserved character found.
	static void ComplainIfReserved(string what, string id, string reserved, string where)
	{
		for (int i = 0, n = reserved.Length(); i < n; i++)
		{
			string c = reserved.Get(i);
			if (id.IndexOf(c) < 0)
				continue;

			Complain(string.Format("%1 %2 '%3' holds '%4', which the pick wire"
				+ " reserves - saved kits and applies would split it", where, what, id, c));
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	static void Complain(string what)
	{
		if (!s_Said.Insert(what))
			return;
		Print("[RK29] config ERROR - " + what, LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	static void Warn(string what)
	{
		if (!s_Said.Insert(what))
			return;
		Print("[RK29] config WARNING - " + what, LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! For a list whose names have to differ.
	static void ComplainIfTwice(string id, string place, notnull array<string> seen)
	{
		if (seen.Contains(id))
			Complain(place + " is written twice");
		seen.Insert(id);
	}
}

//------------------------------------------------------------------------------------------------
//! Mistakes that are only mistakes where no kit gets anything out of them: one override serves several sides.
class RK29_LintTally
{
	protected ref array<string> m_aHits = {};
	protected ref array<string> m_aMisses = {};

	//------------------------------------------------------------------------------------------------
	void Note(string what, bool hit)
	{
		if (hit)
			m_aHits.Insert(what);
		else if (!m_aMisses.Contains(what))
			m_aMisses.Insert(what);
	}

	//------------------------------------------------------------------------------------------------
	void Report()
	{
		foreach (string miss : m_aMisses)
		{
			if (!m_aHits.Contains(miss))
				RK29_LintReport.Complain(miss);
		}
	}
}
