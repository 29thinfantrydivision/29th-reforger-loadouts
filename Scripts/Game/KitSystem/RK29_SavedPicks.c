//------------------------------------------------------------------------------------------------
//! Picks written out in full, for saved kits and for comparing against the standard kit.
//------------------------------------------------------------------------------------------------
class RK29_SavedPicks
{
	//============================================================================================
	// Saved kits
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! The full answer these picks give: one explicit pick per group of the offer, each exactly what
	//! the issue path reads for that group, so a moved default can never reach a kit saved from it.
	//! offer must be the one BuildOffer made from these same picks. Groups not in the offer (the other
	//! rifle's ammo the menu keeps inert) are not emitted.
	//!
	//! Explicit == absent rests on the three presence-sensitive reads and nothing else:
	//! ExclusiveAnswer's bare test, SeatedLoadedEntry's empty flag and HasExplicitBarePick. A new
	//! reader of FindPick/HasExplicitBarePick that treats a pick differently from its absence breaks
	//! every saved kit silently - add its branch here first.
	//!
	//! Attachment groups are the one place explicit and absent differ: no pick says NOTHING (the gun
	//! keeps what it has), "g=" EMPTIES THE SEAT (AttachmentOrderFor). An unanswered attachment group
	//! with no default is therefore left unwritten, never written bare, or it would strip sights.
	static void ExpandPicks(notnull array<ref RK29_ResolvedGroup> offer, array<ref RK29_ChoicePick> picks,
		notnull array<ref RK29_ChoicePick> outFull)
	{
		outFull.Clear();

		// "group" for one-answer groups, "group|entry" for counted rows: a kit carrying two grenade
		// launchers offers their grenades twice, and both copies read the same picks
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

				// the empty flag travels only on the row it was put on - SeatedLoadedEntry's own test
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
	//! A group type or kind ExpandPicks has no branch for is left out of every saved kit, so its
	//! default moving would reach them unannounced. Never skipped silently: types do get added
	//! (GARMENT_ATTACHMENT arrived with NVG).
	protected static void ComplainUnpinnable(notnull RK29_ResolvedGroup g)
	{
		RK29_KitResolve.ComplainOnce(string.Format("[RK29] saved kits cannot pin group '%1' (type %2, kind %3) - add"
			+ " its branch to RK29_SavedPicks.ExpandPicks", g.m_sId,
			typename.EnumToString(RK29_EGroupType, g.m_eGroupType),
			typename.EnumToString(RK29_EChoiceKind, g.m_eKind)), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	//! A one-answer group's answer, with None written bare only where None is an answer the group
	//! allows - elsewhere a null answer means every row is blocked, and bare would not say that.
	protected static void AddAnswer(notnull array<ref RK29_ChoicePick> outFull,
		notnull RK29_ResolvedGroup g, RK29_ResolvedEntry answer)
	{
		if (answer)
			RK29_ChoicePicks.AddPick(outFull, g.m_sId, answer.m_sId, 1);
		else if (g.NoneAllowed() && (g.FirstUnblockedEntry() != null || !g.WornBarred()))
			RK29_ChoicePicks.AddPick(outFull, g.m_sId, "", 1);
	}

	//------------------------------------------------------------------------------------------------
	//! A wire re-expanded under today's config: its own offer, its own answers, encoded. What a saved
	//! kit loads as - equal to the stored wire exactly when the kit is unchanged. "" with no kit or
	//! setup, which no caller may read as the defaults.
	static string ExpandedWire(RK29_SideKit sideKit, RK29_KitSetup setup, string wire)
	{
		if (!sideKit || !setup)
			return "";

		array<ref RK29_ChoicePick> picks = {};
		RK29_ChoicePicks.ParsePicks(wire, picks);

		array<ref RK29_ResolvedGroup> offer = {};
		RK29_OfferBuilder.BuildOffer(sideKit, setup, picks, offer);

		array<ref RK29_ChoicePick> full = {};
		ExpandPicks(offer, picks, full);
		return RK29_ChoicePicks.EncodePicks(full);
	}

	//------------------------------------------------------------------------------------------------
	//! ExpandedWire, cached per kit and wire for the session. "" is never cached: it is the answer
	//! with no kit or setup, and a later call may have both.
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
	//! The kit at its authored defaults, as a full list: what the Standard row stands for, and what
	//! an apply of it sends. The empty list is no longer that - every apply sends a full list.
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
	//! How many picks of a saved wire today's config would answer differently: the saved list against
	//! its own re-expansion. 0 is a kit that loads exactly as saved; -1 is no answer (no kit or
	//! setup), which callers must not read as either.
	//!
	//! outChanged gets the offer groups involved, once per id; outGone the number of distinct groups
	//! the offer no longer has. Pool minimums are deliberately not a term: Save does not check them,
	//! so a work-in-progress kit would read outdated the moment it was saved.
	static int ChangedCount(RK29_SideKit sideKit, RK29_KitSetup setup, string savedWire,
		notnull array<ref RK29_ResolvedGroup> outChanged, out int outGone)
	{
		outChanged.Clear();
		outGone = 0;

		if (!sideKit || !setup)
			return -1;

		array<ref RK29_ChoicePick> saved = {};
		RK29_ChoicePicks.ParsePicks(savedWire, saved);

		array<ref RK29_ResolvedGroup> offer = {};
		RK29_OfferBuilder.BuildOffer(sideKit, setup, saved, offer);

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
			RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(offer, groupId);
			if (g)
				outChanged.Insert(g);
			else
				outGone++;
		}

		return changed;
	}

	//------------------------------------------------------------------------------------------------
	//! One "group=entry:count" key per pick that issues something, deduplicated, with the group each
	//! key came from index-aligned. A zero count issues nothing. A bare pick of an offered group that
	//! is not an attachment issues nothing either - kept, a None-default slot added to the config would
	//! turn every kit outdated. A bare attachment pick empties a seat, and a bare pick of a group the
	//! offer lost is the change itself, so both stay.
	protected static void ComparisonKeys(notnull array<ref RK29_ResolvedGroup> offer,
		notnull array<ref RK29_ChoicePick> picks, notnull array<string> outKeys,
		notnull array<string> outGroups)
	{
		foreach (RK29_ChoicePick pick : picks)
		{
			if (!pick || pick.m_iCount == 0)
				continue;

			RK29_ResolvedGroup g = RK29_KitResolve.FindGroup(offer, pick.m_sGroup);
			if (pick.m_sEntry == "" && g && !g.IsAttachmentGroup())
				continue;

			// a loaded mark on its selector's default row says nothing a wire without one would not:
			// kept, a gun that gains a selector (a loader opting into the pick) outdates every kit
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
