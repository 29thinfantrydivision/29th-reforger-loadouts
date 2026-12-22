//------------------------------------------------------------------------------------------------
//! The groups a gear set brings with it, and the variants of one.
//------------------------------------------------------------------------------------------------
class RK29_GearSetOffer
{
	//------------------------------------------------------------------------------------------------
	//! After the kit's own lists, because which variant and which groups there are depends on the pick.
	static void PullGearSetOwnedGroups(notnull RK29_OfferContext ctx, array<ref RK29_ChoicePick> picks,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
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

			RK29_GearSetVariant variant = OfferGearSetVariants(ctx, g, chosen.m_sId, gearSet, picks, outGroups);
			OfferGearSetGroups(ctx, g, chosen.m_sId, gearSet, variant, outGroups);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The group is then edited in that set's panel and is never a tile of its own.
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
	//! A repeated id keeps the first, with a message: the second would issue nothing.
	protected static void InsertGearSetGroup(notnull array<ref RK29_ResolvedGroup> outGroups,
		notnull RK29_ResolvedGroup g)
	{
		if (RK29_KitOffer.FindGroup(outGroups, g.m_sId))
		{
			RK29_Log.Once(string.Format("[RK29] config WARNING - gear set group '%1' offered twice,"
				+ " keeping the first", g.m_sId), LogLevel.WARNING);
			return;
		}
		outGroups.Insert(g);
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's overrides reach the variant pick before it is answered, since they may say which variant it
	//! starts on. Null when the set has no variant left.
	protected static RK29_GearSetVariant OfferGearSetVariants(notnull RK29_OfferContext ctx,
		notnull RK29_ResolvedGroup host, string setId, notnull RK29_EntryGearSet gearSet,
		array<ref RK29_ChoicePick> picks, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!gearSet.m_aVariants || gearSet.m_aVariants.IsEmpty())
			return null;

		RK29_ResolvedGroup g = VariantPickOf(ctx, host, setId, gearSet);
		RK29_OverrideVerbs.ApplyContentsTo(ctx, g);
		if (g.m_aEntries.IsEmpty())
			return null;

		InsertGearSetGroup(outGroups, g);

		RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
		if (!chosen)
			return null;
		return RK29_GearSetVariant.Cast(chosen.m_Def);
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup VariantPickOf(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup host,
		string setId, notnull RK29_EntryGearSet gearSet)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = RK29_EntryGearSet.VariantIdOf(setId);
		g.m_sDisplayName = gearSet.m_sVariantLabel;
		if (g.m_sDisplayName == "")
			g.m_sDisplayName = g.m_sId;
		g.m_eGroupType = RK29_EGroupType.GEAR_SET;
		OwnByGearSet(g, host, setId, gearSet);
		if (gearSet.m_aVariantDefaultList)
			g.m_aDefaultList.Copy(gearSet.m_aVariantDefaultList);

		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			RK29_ResolvedEntry e = RK29_GroupResolver.ResolveEntryFor(ctx, g, v);
			if (e && e.m_sId != "")
				g.m_aEntries.Insert(e);
		}
		g.PutDonorsLast();
		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! The picked variant's changes are handed this set's groups only, so they reach nothing else. The kit's
	//! own overrides come later, in FinalisePasses, and win.
	protected static void OfferGearSetGroups(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup host, string setId,
		notnull RK29_EntryGearSet gearSet, RK29_GearSetVariant variant,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!gearSet.m_aGroups)
			return;

		array<ref RK29_ResolvedGroup> setGroups = {};
		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored)
				continue;

			RK29_ItemGroup def = GearSetGroupDefOf(ctx, setId, authored);
			if (!def || !def.m_bEnabled)
				continue;

			RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(ctx, def, "");
			if (g.IsWhollyShed())
				continue;

			g.m_sId = RK29_EntryGearSet.GroupIdOf(setId, authored);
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
					RK29_OverrideVerbs.ApplyContentsChange(ctx, change, setGroups);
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
	//! Null, with a complaint, for a reference no catalog answers as an item group.
	protected static RK29_ItemGroup GearSetGroupDefOf(notnull RK29_OfferContext ctx, string setId,
		notnull RK29_ItemGroup authored)
	{
		string refId = authored.RefId();
		if (refId == "")
			return authored;

		RK29_ItemGroup def = RK29_ItemGroup.Cast(ctx.m_Setup.m_ChoiceGroups.Find(refId));
		if (!def)
			RK29_Log.Once(string.Format("[RK29] config ERROR - gear set '%1' names group '%2', which"
				+ " is not an item group in any catalog", setId, refId), LogLevel.ERROR);
		return def;
	}

	//------------------------------------------------------------------------------------------------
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
