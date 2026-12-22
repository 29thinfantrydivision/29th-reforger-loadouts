//------------------------------------------------------------------------------------------------
//! Why the kit on screen cannot be issued, a line for each reason.
//------------------------------------------------------------------------------------------------
class RK29_ApplyCheck
{
	protected static const int MAX_LINES = 8;

	//------------------------------------------------------------------------------------------------
	//! Every reason this kit cannot be issued, one line each, in the order a player would fix them:
	//! the pools that are short first - they are answered in the picker - then what the body could
	//! not carry. One item per line either way; a comma-joined list of six magazines is unreadable.
	static bool Reasons(notnull RK29_KitEdit edit, notnull array<ResourceName> dropped, notnull array<string> outReasons)
	{
		// by id: a kit carrying two grenade launchers offers their grenades twice, and picks are keyed
		// by group id, so both copies are the same shortfall said once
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

		// over the wire's caps the server refuses the whole list and issues every default in silence.
		// The list's length is the offer's, not the player's doing, so this is a config fault to report
		if (!RK29_ChoicePicks.WireFits(edit.Wire()))
			outReasons.Insert("This kit is too large to send - please report it to the mod team");

		// the dress the preview just ran is what answers this: anything it could not place is gear the
		// player would spawn without, which is exactly what the weight row goes red about
		array<string> droppedLines = {};
		RK29_MenuWords.DroppedLines(dropped, droppedLines);
		foreach (string line : droppedLines)
			outReasons.Insert("Does not fit: " + line);

		Trim(outReasons);
		return !outReasons.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! The band grows with its lines and stands over the columns, so a kit that drops a dozen items
	//! would bury the picker it is telling the player to go back to. The tail is counted instead;
	//! the weight row's own tip still names every one of them.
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
