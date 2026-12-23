//------------------------------------------------------------------------------------------------
//! Builds what a kit offers for a set of picks. The passes in BuildFor and FinalisePasses depend on their
//! order.
//------------------------------------------------------------------------------------------------
class RK29_OfferBuilder
{
	//------------------------------------------------------------------------------------------------
	//! The specialty is answered first, since it decides which kit file the rest is built from. `tagsOff` is
	//! for an offer under other tags than today's.
	static RK29_KitOffer Build(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, RK29_TagsOff tagsOff = null)
	{
		array<RK29_SideKit> played = sideKit.AsPlayed();
		if (played[0] == sideKit)
			return BuildFor(sideKit, setup, picks, tagsOff);

		RK29_ResolvedGroup specialties = SpecialtyPickOf(played, setup);
		RK29_EntrySpecialty chosen = RK29_EntrySpecialty.Cast(RK29_GroupAnswer.ExclusiveAnswer(specialties, picks).m_Def);
		RK29_KitOffer offer = BuildFor(chosen.m_Kit, setup, picks, tagsOff);
		// last, so that no override or exclusion above can touch the pick they were built from
		offer.m_aGroups.InsertAt(specialties, 0);
		return offer;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_ResolvedGroup SpecialtyPickOf(notnull array<RK29_SideKit> played,
		notnull RK29_KitSetup setup)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = SPECIALTY_GROUP;
		g.m_sDisplayName = "Specialty";
		g.m_eGroupType = RK29_EGroupType.SPECIALTY;
		g.m_eKind = RK29_EChoiceKind.EXCLUSIVE;
		g.m_iPlace = setup.PlaceOf(SPECIALTY_GROUP);
		foreach (RK29_SideKit sideKit : played)
		{
			RK29_EntrySpecialty made = new RK29_EntrySpecialty();
			made.m_sId = sideKit.m_Specialty.m_sId;
			made.m_sDisplayName = sideKit.m_Specialty.m_sDisplayName;
			made.m_bEnabled = true;
			made.m_Kit = sideKit;
			g.m_aEntries.Insert(RK29_ResolvedEntry.Make(made, setup, sideKit.FactionKey()));
		}
		return g;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_KitOffer BuildFor(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, RK29_TagsOff tagsOff)
	{
		RK29_KitOffer offer = new RK29_KitOffer(RK29_OfferContext.Of(sideKit, setup, tagsOff), picks);
		RK29_OfferContext ctx = offer.m_Context;
		array<ref RK29_ResolvedGroup> groups = offer.m_aGroups;

		CollectOwnGroups(ctx, groups);

		// before the pull: blocked after it, the gun's ammunition would already be in the offer. Only one of
		// the kit's own lists can trigger such an exclusion
		RK29_ExclusionBlocks.EnforceExclusions(groups, picks, ctx.m_Kit, true);

		RK29_GunOffer.PullWeaponOwnedGroups(ctx, picks, groups);
		RK29_GearSetOffer.PullGearSetOwnedGroups(ctx, picks, groups);

		FinalisePasses(ctx, picks, groups);
		RK29_GunOffer.ComplainOfLostFitStarts(groups);
		return offer;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's own lists with its overrides applied, before any gun or gear set brings more. The amounts
	//! are settled this early because an exclusion of a weapon may count them.
	static void CollectOwnGroups(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		CollectNamedGroups(ctx, outGroups);
		RK29_OverrideVerbs.ApplyContents(ctx, outGroups);
		RK29_OverrideVerbs.ApplyOverrides(ctx, outGroups);
	}

	//------------------------------------------------------------------------------------------------
	static void CollectNamedGroups(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		CollectKitLevelGroups(ctx, outGroups);
		CollectOverrideAdds(ctx, outGroups);
	}

	//------------------------------------------------------------------------------------------------
	//! A repeated id keeps the first: the apply walks the array and would issue the second copy too.
	protected static void TryInsertGroup(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> outGroups, notnull RK29_ChoiceGroup def)
	{
		if (RK29_KitOffer.FindGroup(outGroups, def.m_sId))
			return;

		RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(ctx, def, "");
		if (g.IsWhollyShed())
			return;

		outGroups.Insert(g);
	}

	//------------------------------------------------------------------------------------------------
	//! Every id, a slot's included, goes through substitution before its group is resolved, so that a
	//! swapped-in group is screened like any other.
	protected static void CollectKitLevelGroups(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!ctx.m_Kit)
			return;

		array<RK29_ChoiceGroup> slots = {};
		ctx.m_Kit.CollectSlots(slots);
		foreach (RK29_ChoiceGroup slot : slots)
		{
			if (!slot.m_bEnabled)
				continue;
			if (slot.m_sId == "")
			{
				RK29_Log.Once(string.Format("[RK29] config ERROR - slot without an id in %1's"
					+ " composition - skipped, it cannot be addressed", ctx.m_SideKit.m_sKitName), LogLevel.ERROR);
				continue;
			}

			string slotUseId;
			if (!ctx.ListInstead(null, slot.m_sId, slotUseId))
				continue;
			if (slotUseId == slot.m_sId)
				TryInsertGroup(ctx, outGroups, slot);
			else
				InsertCatalogGroup(ctx, outGroups, slotUseId, ctx.m_SideKit.m_sKitName);
		}

		array<string> names = {};
		ctx.m_Kit.CollectListNames(names);
		foreach (string listId : names)
		{
			string useId;
			if (ctx.ListInstead(null, listId, useId))
				InsertCatalogGroup(ctx, outGroups, useId, ctx.m_SideKit.m_sKitName);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void InsertCatalogGroup(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> outGroups, string groupId, string namedBy)
	{
		RK29_ChoiceGroup def = ctx.m_Setup.m_ChoiceGroups.Find(groupId);
		if (!def)
		{
			RK29_Log.Once(string.Format("[RK29] config ERROR - list '%1' named by %2 is not in any"
				+ " catalog", groupId, namedBy), LogLevel.ERROR);
			return;
		}
		if (def.m_bEnabled)
			TryInsertGroup(ctx, outGroups, def);
	}

	//------------------------------------------------------------------------------------------------
	//! Last of the kit's own lists, so that an added group never ranks above one the kit names itself.
	protected static void CollectOverrideAdds(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		foreach (RK29_Override step : ctx.m_aOverrides)
		{
			if (!step.m_aAddGroups)
				continue;
			foreach (string addId : step.m_aAddGroups)
			{
				string useAddId;
				if (ctx.ListInstead(null, addId, useAddId))
					InsertCatalogGroup(ctx, outGroups, useAddId,
						ctx.m_SideKit.m_sKitName + " override " + step.m_sId);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! ApplyOverrides runs again for the groups guns and gear sets brought. EnforceWornAreas runs again
	//! because an exclusion may have changed which garment is worn. DropEmptyGroups is the one place
	//! emptiness is judged, after everything that removes a row.
	protected static void FinalisePasses(notnull RK29_OfferContext ctx, array<ref RK29_ChoicePick> picks,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		RK29_OverrideVerbs.ApplyOverrides(ctx, outGroups);
		SettleShedFloors(outGroups);
		RK29_AttachmentBlocks.EnforceAttachmentLegality(outGroups, picks, ctx.m_Setup);
		RK29_WornBlocks.EnforceWornAreas(outGroups, picks);
		RK29_WornBlocks.EnforceGarmentSlots(ctx, outGroups, picks);
		RK29_GearRuleBlocks.EnforceGearRules(outGroups, picks, ctx.m_Setup);
		RK29_ExclusionBlocks.EnforceExclusions(outGroups, picks, ctx.m_Kit, false);
		RK29_WornBlocks.EnforceWornAreas(outGroups, picks);
		RK29_LoadedChamber.OfferLoadedSelectors(outGroups, ctx.m_Setup);
		DropEmptyGroups(outGroups);
		SortOfferByPlace(outGroups);
	}

	//! Also in RK29_KitSetup.m_aSectionOrder.
	static const string SPECIALTY_GROUP = "specialty";

	//------------------------------------------------------------------------------------------------
	//! Has to be stable: a loaded selector sits right after its ammo group, and both have the same place.
	protected static void SortOfferByPlace(notnull array<ref RK29_ResolvedGroup> groups)
	{
		for (int i = 1, n = groups.Count(); i < n; i++)
		{
			RK29_ResolvedGroup g = groups[i];
			if (!g)
				continue;

			int j = i - 1;
			while (j >= 0 && groups[j] && groups[j].m_iPlace > g.m_iPlace)
			{
				groups.Set(j + 1, groups[j]);
				j--;
			}
			groups.Set(j + 1, g);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Rows that were left out take their default spend with them, so the minimum comes down to what the rest
	//! spend, or every fresh kit would be refused. After the overrides, which would put it back; before the
	//! exclusions, so that a blocked row cannot lower it.
	protected static void SettleShedFloors(notnull array<ref RK29_ResolvedGroup> groups)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.m_bShed || g.m_eKind != RK29_EChoiceKind.BUDGETED)
				continue;
			if (g.m_iBudgetMin <= 0)
				continue;

			int standard = RK29_GroupAnswer.SpendOf(g, null);
			if (standard < g.m_iBudgetMin)
				g.m_iBudgetMin = standard;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void DropEmptyGroups(notnull array<ref RK29_ResolvedGroup> groups)
	{
		for (int i = groups.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedGroup g = groups[i];
			if (!g)
			{
				groups.RemoveOrdered(i);
				continue;
			}
			// a worn slot that only allows None stays: applying None clears what the body prefab wears. Not
			// NoneAllowed(): with None blocked, dropping the group would silently leave the slot dressed
			if (g.m_aEntries.IsEmpty() && !(g.m_sWornSlot != "" && g.m_bAllowEmpty))
				groups.RemoveOrdered(i);
		}
	}
}
