//------------------------------------------------------------------------------------------------
//! What a player's picks say about one group: the entry held, or the counts.
//------------------------------------------------------------------------------------------------
class RK29_GroupAnswer
{
	//------------------------------------------------------------------------------------------------
	//! The pattern the face paint group answers with, NONE for the bare answer.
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
	//! An EXCLUSIVE, weapon or attachment group's answer as the apply reads it: the pick, unless it
	//! names a blocked entry (the kit has to agree with the greyed row the player was shown); else
	//! the default; null for a deliberate None where the group allows one. NONE is an answer and
	//! must be told apart from not having answered - PickedEntry returns null for both, and only the
	//! pick itself can say which. Shared by the apply and by every pass that must agree with it.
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
	//! An EXCLUSIVE group is held by its answer, picked or defaulted. PickedCount is the wrong
	//! question: an exclusive entry authors no default count, so with no pick yet made every gun
	//! answered zero and the exclusion slept until the tile was touched. A weapon group answers
	//! through ExclusiveAnswer, the same read the pull makes.
	static RK29_ResolvedEntry HeldAnswer(notnull RK29_ResolvedGroup g,
		array<ref RK29_ChoicePick> picks)
	{
		if (g.IsWeaponGroup())
			return ExclusiveAnswer(g, picks);
		return PickedEntry(g, picks);
	}

	//------------------------------------------------------------------------------------------------
	//! EXCLUSIVE resolution: the pick when it names a real entry, deliberate bare when the group
	//! allows it, else the default. A pick naming a removed entry falls back to the default.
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
			// Trace, not a warning: hot path, and a stale pick is the ordinary consequence of an
			// entry leaving the offer
			RK29_Log.Trace(string.Format("[RK29] pick '%1/%2' is not offered - using the default",
				group.m_sId, pick.m_sEntry));
		}
		return group.DefaultEntry();
	}

	//------------------------------------------------------------------------------------------------
	//! COUNTED/BUDGETED per-entry count: the pick clamped to the entry's bounds, else the authored
	//! default. The ceiling is CeilingOf - an unset m_iMax implies one, never waives it.
	static int PickedCount(notnull RK29_ResolvedGroup group, notnull RK29_ResolvedEntry entry,
		array<ref RK29_ChoicePick> picks)
	{
		// Blocked is zero, said once here: the row shows nothing carried, the emit issues nothing,
		// and an exclusion keyed on this entry sees nothing to fire on - which stops two exclusions looping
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

		int ceiling = RK29_KitResolve.CeilingOf(entry);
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
	//! What a group's picks cost against its budget - the one sum both sides use: the menu greys
	//! the plus button on it, and ResolveCounts resets the group to defaults when it overruns.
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
	//! Per-entry counts, index-aligned to g.m_aEntries: each pick clamped to its entry's bounds, or
	//! the authored defaults wholesale when a BUDGETED group's picks overspend. Shared so the ammo
	//! group and its loaded-round selector cannot disagree about how many of a row is carried.
	//! outOverspend is what the picks would have spent, 0 when within budget - reported rather than
	//! logged because the same group is resolved twice per apply.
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
		if (!RK29_KitResolve.OverBudget(g, spend))
			return;

		outOverspend = spend;

		// through PickedCount with no picks, not the raw m_iDefault: the fallback must still honour
		// blocked-is-zero and the ceiling, or an exclusion-blocked row would be issued anyway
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
