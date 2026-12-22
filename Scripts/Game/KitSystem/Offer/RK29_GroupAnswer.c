//------------------------------------------------------------------------------------------------
//! What a player's picks say about one group: the entry held, or the counts.
//------------------------------------------------------------------------------------------------
class RK29_GroupAnswer
{
	//------------------------------------------------------------------------------------------------
	static RK29_EFacePaint FacePaintAnswer(notnull RK29_ResolvedGroup g,
		array<ref RK29_ChoicePick> picks)
	{
		RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
		if (!chosen)
			return RK29_EFacePaint.NONE;

		RK29_EntryFacePaint def = RK29_EntryFacePaint.Cast(chosen.m_Def);
		if (!def)
			return RK29_EFacePaint.NONE;

		return def.m_ePattern;
	}

	//------------------------------------------------------------------------------------------------
	//! The answer as the apply reads it: the pick unless it is blocked, else the default. Null for a
	//! deliberate None where the group allows one.
	static RK29_ResolvedEntry ExclusiveAnswer(notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks)
	{
		RK29_ChoicePick bare = RK29_ChoicePicks.FindPick(picks, g.m_sId);
		if (g.NoneAllowed() && bare && bare.m_sEntry == "")
			return null;

		RK29_ResolvedEntry chosen = PickedEntry(g, picks);
		if (chosen && chosen.m_bBlocked)
			chosen = null;
		if (!chosen)
			chosen = g.DefaultEntry();
		return chosen;
	}

	//------------------------------------------------------------------------------------------------
	//! What an EXCLUSIVE group holds, picked or by default. Not PickedCount: an exclusive entry has no
	//! default count, so an untouched group would answer zero and its exclusions would not fire.
	static RK29_ResolvedEntry HeldAnswer(notnull RK29_ResolvedGroup g,
		array<ref RK29_ChoicePick> picks)
	{
		if (g.IsWeaponGroup())
			return ExclusiveAnswer(g, picks);
		return PickedEntry(g, picks);
	}

	//------------------------------------------------------------------------------------------------
	//! The pick even when it is blocked, else the default, null for a deliberate None. See ExclusiveAnswer.
	static RK29_ResolvedEntry PickedEntry(notnull RK29_ResolvedGroup group, array<ref RK29_ChoicePick> picks)
	{
		RK29_ChoicePick pick = RK29_ChoicePicks.FindPick(picks, group.m_sId);
		if (pick)
		{
			if (pick.m_sEntry == "" && group.NoneAllowed())
				return null;
			RK29_ResolvedEntry e = group.FindEntry(pick.m_sEntry);
			if (e)
				return e;
			// Trace, not a warning: this runs often, and a pick goes stale when its entry leaves the offer
			RK29_Log.Trace(string.Format("[RK29] pick '%1/%2' is not offered - using the default",
				group.m_sId, pick.m_sEntry));
		}
		return group.DefaultEntry();
	}

	//------------------------------------------------------------------------------------------------
	//! The pick clamped to the entry's bounds, else its default.
	static int PickedCount(notnull RK29_ResolvedGroup group, notnull RK29_ResolvedEntry entry,
		array<ref RK29_ChoicePick> picks)
	{
		// zero, so nothing is issued and two exclusions cannot keep triggering each other
		if (entry.m_bBlocked)
			return 0;

		int count = entry.m_iDefault;

		RK29_ChoicePick pick = null;
		if (picks)
		{
			foreach (RK29_ChoicePick p : picks)
			{
				if (p && p.m_sGroup == group.m_sId && p.m_sEntry == entry.m_sId)
				{
					pick = p;
					break;
				}
			}
		}
		if (pick && !PicksGoneAmmo(group, picks))
			count = pick.m_iCount;

		if (count < entry.m_iMin)
			count = entry.m_iMin;

		int ceiling = entry.Ceiling();
		if (count > ceiling)
			count = ceiling;

		if (count < 0)
			count = 0;
		return count;
	}

	//------------------------------------------------------------------------------------------------
	static bool PicksGoneAmmo(notnull RK29_ResolvedGroup group, array<ref RK29_ChoicePick> picks)
	{
		if (!group.m_bAmmo || !picks)
			return false;

		foreach (RK29_ChoicePick pick : picks)
		{
			if (pick && pick.m_sGroup == group.m_sId && pick.m_iCount > 0 && !group.FindEntry(pick.m_sEntry))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static int SpendOf(notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks)
	{
		int spend = 0;
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e)
				spend += PickedCount(g, e, picks) * e.m_iCost;
		}
		return spend;
	}

	//------------------------------------------------------------------------------------------------
	//! Index-aligned to g.m_aEntries: the picked counts, or every default when a BUDGETED group overspends.
	//! outOverspend is then what the picks would have spent, else 0.
	static void ResolveCounts(notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks,
		notnull array<int> outCounts, out int outOverspend)
	{
		outCounts.Clear();
		outOverspend = 0;

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			int c = 0;
			if (e)
				c = PickedCount(g, e, picks);
			outCounts.Insert(c);
		}

		int spend = SpendOf(g, picks);
		if (!g.OverBudget(spend))
			return;

		outOverspend = spend;

		// not the raw m_iDefault: PickedCount keeps a blocked row at zero and holds the ceiling
		outCounts.Clear();
		foreach (RK29_ResolvedEntry d : g.m_aEntries)
		{
			if (d)
				outCounts.Insert(PickedCount(g, d, null));
			else
				outCounts.Insert(0);
		}
	}
}
