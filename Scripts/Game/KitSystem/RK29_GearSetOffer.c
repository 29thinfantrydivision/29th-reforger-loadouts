//------------------------------------------------------------------------------------------------
//! The groups a gear set brings with it, and the variants of one.
//------------------------------------------------------------------------------------------------
class RK29_GearSetOffer
{
	//------------------------------------------------------------------------------------------------
	//! The groups each picked gear set brings, pulled beside the weapons' and for the same reason:
	//! which variant and which groups exist depends on the pick. A set an override took out of the
	//! list left in ApplyContents.
	static void PullGearSetOwnedGroups(notnull array<RK29_Override> overrides,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld, array<ref RK29_ChoicePick> picks,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		// this pass only appends, so the groups before it stay put and what it adds is never walked
		int kitLevelCount = outGroups.Count();
		for (int i = 0; i < kitLevelCount; i++)
		{
			RK29_ResolvedGroup g = outGroups[i];
			if (!g || !g.IsGearSetPick())
				continue;

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
			if (!chosen)
				continue;
			RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(chosen.m_Def);
			if (!gearSet)
				continue;

			RK29_GearSetVariant variant = OfferGearSetVariants(overrides, setup, withheld, g,
				chosen.m_sId, gearSet, picks, factionKey, outGroups);
			OfferGearSetGroups(setup, withheld, g, chosen.m_sId, gearSet, variant, factionKey,
				outGroups);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Stamps a group as one gear set's: owned by it, so it is edited in that set's panel and never
	//! a tile of its own, and placed with the set's own group in the offer.
	protected static void OwnByGearSet(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedGroup host,
		string setId, notnull RK29_EntryGearSet gearSet)
	{
		g.m_sOwnerGearSet = setId;
		g.m_sOwnerGearSetLabel = gearSet.m_sDisplayName;
		if (g.m_sOwnerGearSetLabel == "")
			g.m_sOwnerGearSetLabel = setId;
		g.m_iPlace = host.m_iPlace;
	}

	//------------------------------------------------------------------------------------------------
	//! TryInsertGroup's duplicate-id rule, said aloud: a second gear set group offering the same set,
	//! or a set group id the kit already offers, would otherwise issue nothing silently.
	protected static void InsertGearSetGroup(notnull array<ref RK29_ResolvedGroup> outGroups,
		notnull RK29_ResolvedGroup g)
	{
		if (RK29_KitResolve.FindGroup(outGroups, g.m_sId))
		{
			RK29_KitResolve.ComplainOnce(string.Format("[RK29] config WARNING - gear set group '%1' offered twice,"
				+ " keeping the first", g.m_sId), LogLevel.WARNING);
			return;
		}
		outGroups.Insert(g);
	}

	//------------------------------------------------------------------------------------------------
	//! The variant pick, synthesized the way a loaded selector is - nothing authors it as a group -
	//! and answered here, because the variant's overrides are read from the answer. The kit's
	//! overrides reach it first for that reason: they may say which variant it starts on. Null when
	//! the set has no variant left: it is carried as its groups say.
	protected static RK29_GearSetVariant OfferGearSetVariants(notnull array<RK29_Override> overrides,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld, notnull RK29_ResolvedGroup host,
		string setId, notnull RK29_EntryGearSet gearSet, array<ref RK29_ChoicePick> picks,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!gearSet.m_aVariants || gearSet.m_aVariants.IsEmpty())
			return null;

		RK29_ResolvedGroup g = VariantPickOf(setup, withheld, host, setId, gearSet, factionKey);
		RK29_OverrideVerbs.ApplyContentsTo(g, overrides, setup, withheld, factionKey);
		if (g.m_aEntries.IsEmpty())
			return null;

		InsertGearSetGroup(outGroups, g);

		RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
		if (!chosen)
			return null;
		return RK29_GearSetVariant.Cast(chosen.m_Def);
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup VariantPickOf(notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld, notnull RK29_ResolvedGroup host, string setId,
		notnull RK29_EntryGearSet gearSet, string factionKey)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = RK29_KitResolve.GearSetVariantIdOf(setId);
		g.m_sDisplayName = gearSet.m_sVariantLabel;
		if (g.m_sDisplayName == "")
			g.m_sDisplayName = g.m_sId;
		g.m_eGroupType = RK29_EGroupType.GEAR_SET;
		OwnByGearSet(g, host, setId, gearSet);
		if (gearSet.m_aVariantDefaultList)
			g.m_aDefaultList.Copy(gearSet.m_aVariantDefaultList);

		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			RK29_ResolvedEntry e = RK29_GroupResolver.ResolveEntryFor(g, v, factionKey, setup, withheld);
			if (e && e.m_sId != "")
				g.m_aEntries.Insert(e);
		}
		RK29_KitResolve.PutDonorsLast(g);
		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! The set's own item groups, resolved like any kit-level group, then the picked variant's
	//! changes laid over them. Layered catalog -> variant -> kit: the kit's overrides come after,
	//! in FinalisePasses, exactly as for any other group.
	//!
	//! The variant's changes are handed these groups and nothing else, so a variant can never
	//! reach outside its own set - nor its own variant pick, which is not in the list.
	static void OfferGearSetGroups(notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld, notnull RK29_ResolvedGroup host, string setId,
		notnull RK29_EntryGearSet gearSet, RK29_GearSetVariant variant, string factionKey,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!gearSet.m_aGroups)
			return;

		array<ref RK29_ResolvedGroup> setGroups = {};
		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored)
				continue;

			RK29_ItemGroup def = GearSetGroupDefOf(setup, setId, authored);
			if (!def || RK29_KitResolve.IsParked(def))
				continue;

			RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(def, "", factionKey, setup, withheld);
			if (RK29_KitResolve.IsWhollyShed(g))
				continue;

			// the lint names a missing id; the group is still issued, under the fallback the menu's
			// reset and the lint both derive the same way
			g.m_sId = RK29_KitResolve.GearSetGroupIdOf(setId, authored);
			if (g.m_sDisplayName == "")
				g.m_sDisplayName = g.m_sId;

			OwnByGearSet(g, host, setId, gearSet);
			setGroups.Insert(g);
		}

		if (variant && variant.m_aContents)
		{
			foreach (RK29_OverrideContents change : variant.m_aContents)
			{
				if (change)
					RK29_OverrideVerbs.ApplyContentsChange(change, setup, withheld, factionKey, setGroups);
			}
		}

		if (variant && variant.m_aAdjust)
		{
			foreach (RK29_OverrideAdjust adj : variant.m_aAdjust)
			{
				if (adj)
					RK29_OverrideVerbs.ApplyAdjust(adj, setGroups);
			}
		}

		foreach (RK29_ResolvedGroup ownedGroup : setGroups)
		{
			InsertGearSetGroup(outGroups, ownedGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The definition behind one element of a set's group list: itself, or the catalog item group a
	//! reference names. Null, with a complaint, for a reference no catalog answers as an item group.
	protected static RK29_ItemGroup GearSetGroupDefOf(notnull RK29_KitSetup setup, string setId,
		notnull RK29_ItemGroup authored)
	{
		string refId = authored.RefId();
		if (refId == "")
			return authored;

		RK29_ItemGroup def = RK29_ItemGroup.Cast(setup.FindChoiceGroup(refId));
		if (!def)
			RK29_KitResolve.ComplainOnce(string.Format("[RK29] config ERROR - gear set '%1' names group '%2', which"
				+ " is not an item group in any catalog", setId, refId), LogLevel.ERROR);
		return def;
	}

	//------------------------------------------------------------------------------------------------
	//! The definition of a set offered by any gear set pick in this offer, by the set's id. Null when
	//! no pick offers it.
	static RK29_EntryGearSet GearSetDefIn(notnull array<ref RK29_ResolvedGroup> groups, string setId)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsGearSetPick())
				continue;
			RK29_ResolvedEntry e = g.FindEntry(setId);
			if (e)
				return RK29_EntryGearSet.Cast(e.m_Def);
		}
		return null;
	}
}
