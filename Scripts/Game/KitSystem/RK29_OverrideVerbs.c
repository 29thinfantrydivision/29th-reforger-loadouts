//------------------------------------------------------------------------------------------------
//! What an override does to a group: change what it holds, or adjust a row.
//------------------------------------------------------------------------------------------------
class RK29_OverrideVerbs
{
	//============================================================================================
	// Override
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	static void ApplyContents(notnull array<RK29_Override> overrides,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld, string factionKey,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aContents)
				continue;

			foreach (RK29_OverrideContents change : step.m_aContents)
			{
				if (change)
					ApplyContentsChange(change, setup, withheld, factionKey, groups);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! For a list a gun or a gear set brings, which is not in the offer yet when the kit's own are done.
	static void ApplyContentsTo(notnull RK29_ResolvedGroup g,
		notnull array<RK29_Override> overrides, notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld, string factionKey)
	{
		array<ref RK29_ResolvedGroup> alone = {};
		alone.Insert(g);
		ApplyContents(overrides, setup, withheld, factionKey, alone);
	}

	//------------------------------------------------------------------------------------------------
	//! What went wrong is returned for RK29_KitLint, never printed here.
	static RK29_ContentsResult ApplyContentsChange(notnull RK29_OverrideContents change,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld, string factionKey,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		RK29_ContentsResult result = new RK29_ContentsResult();
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(change.m_sGroup, weaponId, groupId, entryId);
		if (entryId != "")
			return result;
		RK29_ResolvedGroup g = RK29_OfferPath.FindGroupOwnedBy(groups, weaponId, groupId);
		result.m_Group = g;
		if (!g)
			return result;

		if (change.m_aRemove)
		{
			foreach (string goneId : change.m_aRemove)
			{
				if (!RemoveFromGroup(goneId, groupId, g))
					result.m_aNotFound.Insert(goneId);
			}
		}

		// settled on what is left before anything is added, or an added row the list happens to name
		// would take over
		bool adds = change.m_aAdd && !change.m_aAdd.IsEmpty();
		if (adds && g.IsAttachmentGroup())
		{
			result.m_aFaults.Insert("what a gun can take comes from the attachment groups the side's"
				+ " roster names, so add it there");
			adds = false;
		}
		else if (adds && g.IsGearSetGroup() && !g.IsGearSetPick())
		{
			result.m_aFaults.Insert("a gear set's variants are written on the set itself");
			adds = false;
		}
		if (adds)
		{
			string startId = g.NamedStart();
			if (startId == "" && g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			{
				RK29_ResolvedEntry start = g.DefaultEntry();
				if (start)
					startId = start.m_sId;
				else if (g.m_bAllowEmpty)
					startId = RK29_KitResolve.NONE_ENTRY;
				g.m_sUnnamedStart = startId;
			}
			if (startId != "")
				g.StartOn(startId);
		}
		if (change.m_aDefaultList)
		{
			if (change.m_aDefaultList.Contains(g.m_sUnnamedStart))
				g.m_sUnnamedStart = "";
			for (int i = change.m_aDefaultList.Count() - 1; i >= 0; i--)
				g.StartOn(change.m_aDefaultList[i]);
		}

		if (!adds)
			return result;

		foreach (string what : change.m_aAdd)
			AddToGroup(what, setup, withheld, factionKey, g, result);
		RK29_KitResolve.PutDonorsLast(g);
		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool RemoveFromGroup(string entryId, string groupId, notnull RK29_ResolvedGroup g)
	{
		if (entryId == RK29_KitResolve.NONE_ENTRY)
		{
			if (g.m_sId != groupId)
				return false;
			bool allowed = g.m_bAllowEmpty;
			g.m_bAllowEmpty = false;
			return allowed;
		}

		RK29_ResolvedEntry e = g.FindEntry(entryId);
		if (!e || !RK29_OfferPath.TargetReaches(g, e, groupId, ""))
			return false;

		g.m_aEntries.RemoveOrdered(g.m_aEntries.Find(e));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddToGroup(string what, notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld, string factionKey, notnull RK29_ResolvedGroup g,
		notnull RK29_ContentsResult result)
	{
		if (what == RK29_KitResolve.NONE_ENTRY)
		{
			if (!RK29_KitResolve.CanOfferNone(g))
				result.m_aFaults.Insert("'none' only works in a list where one thing is picked");
			else if (g.m_bAllowEmpty)
				result.m_aFaults.Insert("'none' is already in the list");
			else
				result.m_iAdded++;
			g.m_bAllowEmpty = g.m_bAllowEmpty || RK29_KitResolve.CanOfferNone(g);
			return;
		}

		string weaponId, listId, entryId;
		RK29_OfferPath.SplitTarget(what, weaponId, listId, entryId);
		RK29_ChoiceGroup from = setup.FindChoiceGroup(listId);
		if (weaponId != "" || !from)
		{
			result.m_aFaults.Insert("'" + what + "' names no catalog list");
			return;
		}
		if (!RK29_KitResolve.ListFits(g, from))
		{
			result.m_aFaults.Insert("'" + what + "' is not the kind of thing this list holds");
			return;
		}
		if (RK29_KitResolve.IsParked(from))
			return;

		int matched = 0;
		int duplicates = 0;
		int added = 0;
		if (from.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : from.m_aEntries)
			{
				if (!e || RK29_EntryNone.Cast(e) || (entryId != "" && RK29_KitResolve.EntryIdOf(e) != entryId))
					continue;
				matched++;
				if (!RK29_KitResolve.EntryServesFaction(e, factionKey) || RK29_KitResolve.IsEntryParked(e))
					continue;
				if (g.FindEntry(RK29_KitResolve.EntryIdOf(e)))
				{
					duplicates++;
					continue;
				}
				if (RK29_GroupResolver.IsEntryLeftOut(e, g, factionKey, setup, withheld))
				{
					g.m_bShed = true;
					result.m_bShed = true;
					continue;
				}

				RK29_ResolvedEntry copy = RK29_KitResolve.ResolveEntry(e);
				copy.m_bDefault = false;
				copy.m_sFromGroup = from.m_sId;
				g.m_aEntries.Insert(copy);
				added++;
			}
		}

		if (matched == 0)
			result.m_aFaults.Insert("'" + what + "' names nothing in the catalog");
		else if (added == 0 && duplicates > 0)
			result.m_aFaults.Insert("'" + what + "' is already in the list");

		result.m_iAdded += added;
		if (added > 0 && !g.m_aIncludedGroups.Contains(from.m_sId))
			g.m_aIncludedGroups.Insert(from.m_sId);
	}

	//------------------------------------------------------------------------------------------------
	//! Doctrine in list order: adjusts assign rather than merge, so the last statement wins - which
	//! is the one nearest the kit.
	static void ApplyOverrides(notnull array<RK29_Override> overrides,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		foreach (RK29_Override p : overrides)
		{
			ApplyOverride(p, groups);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyOverride(notnull RK29_Override p, notnull array<ref RK29_ResolvedGroup> groups)
	{
		if (!p.m_aAdjust)
			return;

		foreach (RK29_OverrideAdjust adj : p.m_aAdjust)
		{
			if (adj)
				ApplyAdjust(adj, groups);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One adjustment over whatever groups it is handed - a kit's whole offer, or one gear set's
	//! own groups when a variant's adjustments run (OfferGearSetGroups).
	static void ApplyAdjust(notnull RK29_OverrideAdjust adj,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(adj.m_sTarget, weaponId, groupId, entryId);
		RK29_ResolvedGroup g = RK29_OfferPath.FindGroupOwnedBy(groups, weaponId, groupId);
		if (!g)
			return;

		if (entryId == "")
		{
			if (adj.m_iBudget >= 0)
				g.m_iBudget = adj.m_iBudget;
			// a kit that lowered the budget must not be left with a floor above it
			RK29_KitResolve.ClampBudgetMin(g);
			return;
		}

		RK29_ResolvedEntry e = g.FindEntry(entryId);
		if (!e)
			return;
		if (adj.m_iMin >= 0)
			e.m_iMin = adj.m_iMin;
		if (adj.m_iDefault >= 0)
			e.m_iDefault = adj.m_iDefault;
		if (adj.m_iMax >= 0)
			e.m_iMax = adj.m_iMax;
	}
}
