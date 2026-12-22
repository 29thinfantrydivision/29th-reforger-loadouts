//------------------------------------------------------------------------------------------------
//! Picks written out in full, for saved kits and for comparing against the standard kit.
//------------------------------------------------------------------------------------------------
class RK29_SavedPicks
{
	//------------------------------------------------------------------------------------------------
	//! One explicit pick per group of the offer, as the issue path reads it, so a moved default cannot reach
	//! a saved kit. The offer must be built from these same picks. Code that treats a pick differently from
	//! no pick (FindPick, HasExplicitBarePick) breaks every saved kit unless it gets a branch here.
	static void ExpandPicks(notnull array<ref RK29_ResolvedGroup> offer, array<ref RK29_ChoicePick> picks,
		notnull array<ref RK29_ChoicePick> outFull)
	{
		outFull.Clear();

		// "group", or "group|entry" for counted rows: two grenade launchers offer the same grenades twice
		array<string> emitted = {};

		foreach (RK29_ResolvedGroup g : offer)
		{
			if (!g)
				continue;

			bool counted = g.m_eKind == RK29_EChoiceKind.COUNTED || g.m_eKind == RK29_EChoiceKind.BUDGETED;
			if (counted && !g.m_bLoaded && !g.IsWeaponGroup() && !g.IsAttachmentGroup())
			{
				if (g.m_eGroupType != RK29_EGroupType.ITEM)
				{
					ComplainUnpinnable(g);
					continue;
				}

				array<int> counts = {};
				int overspend;
				RK29_GroupAnswer.ResolveCounts(g, picks, counts, overspend);
				foreach (int i, RK29_ResolvedEntry row : g.m_aEntries)
				{
					if (row && !emitted.Contains(g.m_sId + "|" + row.m_sId))
					{
						emitted.Insert(g.m_sId + "|" + row.m_sId);
						RK29_ChoicePicks.AddPick(outFull, g.m_sId, row.m_sId, counts[i]);
					}
				}
				RK29_LoadOrder.ExpandInto(g, picks, outFull);
				continue;
			}

			if (emitted.Contains(g.m_sId))
				continue;
			emitted.Insert(g.m_sId);

			if (g.m_bLoaded)
			{
				RK29_ResolvedEntry mark = RK29_GroupAnswer.PickedEntry(g, picks);
				if (!mark)
					continue;

				// the empty flag counts only on the row it was put on, as in SeatedLoadedEntry
				int flag = 1;
				RK29_ChoicePick held = RK29_ChoicePicks.FindPick(picks, g.m_sId);
				if (held && held.m_sEntry == mark.m_sId && held.m_iCount == RK29_LoadedChamber.LOADED_PICK_EMPTY)
					flag = RK29_LoadedChamber.LOADED_PICK_EMPTY;

				RK29_ChoicePicks.AddPick(outFull, g.m_sId, mark.m_sId, flag);
				continue;
			}

			if (g.IsWeaponGroup())
			{
				AddAnswer(outFull, g, RK29_GroupAnswer.ExclusiveAnswer(g, picks));
				continue;
			}

			if (g.IsAttachmentGroup())
			{
				// no pick leaves the gun as it is, a bare pick empties the seat: an unanswered group must
				// stay unwritten, or loading the kit would strip sights
				if (g.NoneAllowed() && RK29_ChoicePicks.HasExplicitBarePick(picks, g.m_sId))
				{
					RK29_ChoicePicks.AddPick(outFull, g.m_sId, "", 1);
					continue;
				}

				RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
				if (chosen)
					RK29_ChoicePicks.AddPick(outFull, g.m_sId, chosen.m_sId, 1);
				continue;
			}

			if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE && (g.m_eGroupType == RK29_EGroupType.ITEM
				|| g.IsClothingGroup() || g.IsGarmentAttachmentGroup() || g.IsFacePaintGroup()
				|| g.IsGearSetGroup() || g.IsSpecialtyGroup()))
			{
				AddAnswer(outFull, g, RK29_GroupAnswer.ExclusiveAnswer(g, picks));
				continue;
			}

			ComplainUnpinnable(g);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! For a group type or kind ExpandPicks has no branch for: its default could move under every saved kit,
	//! so it must not go unnoticed.
	protected static void ComplainUnpinnable(notnull RK29_ResolvedGroup g)
	{
		RK29_Log.Once(string.Format("[RK29] saved kits cannot pin group '%1' (type %2, kind %3) - add"
			+ " its branch to RK29_SavedPicks.ExpandPicks", g.m_sId,
			typename.EnumToString(RK29_EGroupType, g.m_eGroupType),
			typename.EnumToString(RK29_EChoiceKind, g.m_eKind)), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! None is written only where the group allows it: elsewhere no answer means every row is blocked.
	protected static void AddAnswer(notnull array<ref RK29_ChoicePick> outFull,
		notnull RK29_ResolvedGroup g, RK29_ResolvedEntry answer)
	{
		if (answer)
			RK29_ChoicePicks.AddPick(outFull, g.m_sId, answer.m_sId, 1);
		else if (g.NoneAllowed() && (g.FirstUnblockedEntry() != null || !g.WornBarred()))
			RK29_ChoicePicks.AddPick(outFull, g.m_sId, "", 1);
	}

	//------------------------------------------------------------------------------------------------
	//! What a saved kit loads as under today's config: equal to the stored wire exactly when nothing changed.
	//! "" without a kit or setup, which must not be read as the defaults.
	protected static string ExpandedWire(RK29_SideKit sideKit, RK29_KitSetup setup, string wire)
	{
		if (!sideKit || !setup)
			return "";

		array<ref RK29_ChoicePick> picks = {};
		RK29_ChoicePicks.ParsePicks(wire, picks);

		array<ref RK29_ResolvedGroup> offer = RK29_OfferBuilder.Build(sideKit, setup, picks).m_aGroups;

		array<ref RK29_ChoicePick> full = {};
		ExpandPicks(offer, picks, full);
		return RK29_ChoicePicks.EncodePicks(full);
	}

	//------------------------------------------------------------------------------------------------
	//! "" is never cached: a later call may have the kit and the setup.
	static string CachedExpandedWire(RK29_SideKit sideKit, RK29_KitSetup setup, string wire)
	{
		if (!sideKit)
			return "";

		string key = sideKit.m_sKitName + "|" + wire;
		string known;
		if (RK29_OfferCache.s_mExpandedWires.Find(key, known))
			return known;

		string expanded = ExpandedWire(sideKit, setup, wire);
		if (expanded != "")
			RK29_OfferCache.s_mExpandedWires.Set(key, expanded);
		return expanded;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's own defaults as a full list, which is what applying the Standard row sends.
	static string StandardWire(RK29_SideKit sideKit, RK29_KitSetup setup)
	{
		if (!sideKit)
			return "";

		string known;
		if (RK29_OfferCache.s_mStandardWires.Find(sideKit.m_sKitName, known))
			return known;

		string standard = ExpandedWire(sideKit, setup, "");
		if (standard != "")
			RK29_OfferCache.s_mStandardWires.Set(sideKit.m_sKitName, standard);
		return standard;
	}

	//------------------------------------------------------------------------------------------------
	//! How many picks today's config answers differently. 0 loads exactly as saved; -1 is no answer (no kit
	//! or setup). outGone counts groups no longer offered. Pool minimums are left out: Save does not check
	//! them, so an unfinished kit would read as outdated at once.
	static int ChangedCount(RK29_SideKit sideKit, RK29_KitSetup setup, string savedWire,
		notnull array<ref RK29_ResolvedGroup> outChanged, out int outGone)
	{
		outChanged.Clear();
		outGone = 0;

		if (!sideKit || !setup)
			return -1;

		array<ref RK29_ChoicePick> saved = {};
		RK29_ChoicePicks.ParsePicks(savedWire, saved);

		array<ref RK29_ResolvedGroup> offer = RK29_OfferBuilder.Build(sideKit, setup, saved).m_aGroups;

		array<ref RK29_ChoicePick> expanded = {};
		ExpandPicks(offer, saved, expanded);

		array<string> savedKeys = {};
		array<string> savedGroups = {};
		ComparisonKeys(offer, saved, savedKeys, savedGroups);

		array<string> expandedKeys = {};
		array<string> expandedGroups = {};
		ComparisonKeys(offer, expanded, expandedKeys, expandedGroups);

		int changed = 0;
		array<string> involved = {};
		foreach (int i, string key : savedKeys)
		{
			if (expandedKeys.Contains(key))
				continue;
			changed++;
			if (!involved.Contains(savedGroups[i]))
				involved.Insert(savedGroups[i]);
		}
		foreach (int j, string added : expandedKeys)
		{
			if (savedKeys.Contains(added))
				continue;
			changed++;
			if (!involved.Contains(expandedGroups[j]))
				involved.Insert(expandedGroups[j]);
		}

		foreach (string groupId : involved)
		{
			RK29_ResolvedGroup g = RK29_KitOffer.FindGroup(offer, groupId);
			if (g)
				outChanged.Insert(g);
			else
				outGone++;
		}

		return changed;
	}

	//------------------------------------------------------------------------------------------------
	//! One "group=entry:count" per pick that issues something; outGroups is index-aligned. A bare pick issues
	//! nothing, unless it empties an attachment seat or its group is no longer offered, which is a change in
	//! itself.
	protected static void ComparisonKeys(notnull array<ref RK29_ResolvedGroup> offer,
		notnull array<ref RK29_ChoicePick> picks, notnull array<string> outKeys,
		notnull array<string> outGroups)
	{
		foreach (RK29_ChoicePick pick : picks)
		{
			if (!pick || pick.m_iCount == 0)
				continue;

			RK29_ResolvedGroup g = RK29_KitOffer.FindGroup(offer, pick.m_sGroup);
			if (pick.m_sEntry == "" && g && !g.IsAttachmentGroup())
				continue;

			// a loaded mark on the default row says nothing: kept, a gun that gains a selector would make
			// every kit outdated
			if (g && g.m_bLoaded && pick.m_iCount == 1)
			{
				RK29_ResolvedEntry dflt = g.DefaultEntry();
				if (dflt && dflt.m_sId == pick.m_sEntry)
					continue;
			}

			string key = pick.m_sGroup + "=" + pick.m_sEntry + ":" + pick.m_iCount.ToString();
			if (outKeys.Contains(key))
				continue;

			outKeys.Insert(key);
			outGroups.Insert(pick.m_sGroup);
		}
	}
}
