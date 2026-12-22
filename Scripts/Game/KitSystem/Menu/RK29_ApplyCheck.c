//------------------------------------------------------------------------------------------------
//! Why the kit on screen cannot be issued, a line for each reason.
//------------------------------------------------------------------------------------------------
class RK29_ApplyCheck
{
	protected static const int MAX_LINES = 8;

	//------------------------------------------------------------------------------------------------
	//! One item per line, in the order a player would fix them. `dropped` is what the preview dress could not
	//! place.
	static bool Reasons(notnull RK29_KitEdit edit, notnull array<ResourceName> dropped, notnull array<string> outReasons)
	{
		// a kit carrying two grenade launchers offers their group twice under one id
		array<string> named = {};
		foreach (RK29_ResolvedGroup g : edit.Groups())
		{
			if (!g || named.Contains(g.m_sId))
				continue;

			int spend = edit.SpendOf(g);
			if (!g.UnderMin(spend))
				continue;

			named.Insert(g.m_sId);
			outReasons.Insert(string.Format("%1: needs at least %2 supplies, has %3", g.m_sDisplayName,
				g.m_iBudgetMin, spend));
		}

		array<string> ordered = {};
		foreach (RK29_ResolvedGroup g : edit.Groups())
		{
			RK29_LoadOrderEdit order = RK29_LoadOrderEdit.Of(edit, g);
			if (!order || !order.m_bCustom || ordered.Contains(g.m_sId))
				continue;

			ordered.Insert(g.m_sId);
			array<string> shortLines = {};
			order.Shortfalls(shortLines);
			foreach (string shortLine : shortLines)
				outReasons.Insert("Load order: " + shortLine);
		}

		// over the cap the server issues every default without a word. The length is the offer's, not the
		// player's, so this is a config fault
		if (!RK29_ChoicePicks.WireFits(edit.Wire()))
			outReasons.Insert("This kit is too large to send - please report it to the mod team");

		array<string> droppedLines = {};
		RK29_MenuWords.DroppedLines(dropped, droppedLines);
		foreach (string line : droppedLines)
			outReasons.Insert("Does not fit: " + line);

		Trim(outReasons);
		return !outReasons.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! The band covers the columns, so a long list is cut and the rest counted. The weight row's tip names
	//! all.
	protected static void Trim(notnull array<string> reasons)
	{
		if (reasons.Count() <= MAX_LINES)
			return;

		int hidden = reasons.Count() - MAX_LINES;
		while (reasons.Count() > MAX_LINES)
			reasons.RemoveOrdered(reasons.Count() - 1);

		reasons.Insert(string.Format("...and %1 more", hidden));
	}
}
