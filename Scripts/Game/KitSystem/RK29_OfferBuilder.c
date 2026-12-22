//------------------------------------------------------------------------------------------------
//! Builds what a kit offers for a set of picks. BuildKitOffer lists every pass, in the order they must run.
//------------------------------------------------------------------------------------------------
class RK29_OfferBuilder
{
	//============================================================================================
	// Offer
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! The groups a kit offers. Override runs over the kit-level set before weapons are chosen and
	//! again once weapon-owned groups are in: a step can only reach a group already in the offer.
	//!
	//! The pipeline is stated here and nowhere else - the passes below carry no numbering of their
	//! own. Call order:
	//!   CollectKitLevelGroups -> CollectOverrideAdds -> ApplyContents -> ApplyOverrides
	//!   -> EnforceExclusions (weapon targets only) -> PullWeaponOwnedGroups
	//!   -> PullGearSetOwnedGroups -> FinalisePasses
	//!   (ApplyOverrides, SettleShedFloors, EnforceAttachmentLegality, EnforceWornAreas,
	//!   EnforceGarmentSlots, EnforceGearRules, EnforceExclusions (the rest), EnforceWornAreas,
	//!   OfferLoadedSelectors, DropEmptyGroups, SortOfferByPlace).
	//!
	//! Content from a mod this session does not run is not a pass: ResolveGroup never copies an
	//! entry whose prefab does not load (IsEntryUnloaded), exactly as it never copies a parked one,
	//! so overrides and exclusions naming it find nothing and do nothing. Gear with a tag that is off
	//! for this kit is left out the same way (IsEntryWithheld). A group left with no entry by either
	//! is not offered (IsWhollyShed); SettleShedFloors is the one pass that
	//! answers for what was shed.
	//!
	//! What each kind of pass may do:
	//!   Add - ApplyContents puts rows into the kit's own groups, and a gear set's variant into that
	//!     set's (AddToGroup), never into a gun's; OfferStandardPart puts the gun's own part into its
	//!     attachment group.
	//!   Remove - PruneUnmountable drops entries (only over a weapon's attachment groups, in
	//!     OfferWeaponReferencedGroups); DropEmptyGroups drops whole groups; ApplyContents drops entries, from the
	//!     kit's own groups, a gun's attachment groups and a gear set's variant pick, and a variant from
	//!     its set's. Nothing else removes anything.
	//!   Mark only - EnforceAttachmentLegality, EnforceWornAreas and EnforceGarmentSlots set
	//!     m_bBlocked and leave the row on screen; EnforceGearRules and EnforceExclusions do the same for the gear rules and the kit's own rulings and stamp
	//!     m_aExcludes on the rows that cause them.
	//!   Reorder - PutDonorsLast wherever entries arrive (entries), SortOfferByPlace last (groups).
	//!
	//! Substitution rewrites each group reference - to what override says it draws from, or to nothing
	//! at all - before that group is resolved, so a swapped-in group is screened exactly as the
	//! authored one would have been. The numeric adjustments cannot move up to join it: they name
	//! entries, and which entries exist is not settled until the prunes have run.
	//!
	//! The ApplyOverrides before PullWeaponOwnedGroups is deliberate: it settles the amounts the kit
	//! starts on, which an exclusion of a weapon may count. It is idempotent, which is why
	//! FinalisePasses runs it again over the widened offer.
	//! An exclusion that blocks a WEAPON runs before the pull: blocked after it,
	//! the gun's ammo would already be in the offer and the substitute would spawn without any.
	//! Such an exclusion can only be triggered by a kit-level group - the lint refuses the other kind.
	//!
	//! DeriveSeatTypes runs four times on purpose, once after each point that changes a group's
	//! entries: end of ResolveGroup, in PruneUnmountable after the prune, in OfferStandardPart after
	//! the gun's own part is put in, and after BlockIllegalEntries.
	//!
	//! Emptiness is judged once, late, at DropEmptyGroups.
	//!
	//! Loaded selectors are synthesized once, late, and directly beside their ammo group, so no row
	//! can offer to chamber a round a later pass took away.
	//!
	//! Defaults are not a pass - DefaultEntry walks m_aEntries when asked, so an entry the owning
	//! weapon refuses is gone before anything can resolve to it.
	static void BuildOffer(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		array<RK29_SideKit> played = sideKit.AsPlayed();
		if (played[0] == sideKit)
		{
			BuildKitOffer(sideKit, setup, picks, outGroups);
			return;
		}

		RK29_ResolvedGroup specialties = SpecialtyPickOf(played, setup);
		RK29_EntrySpecialty chosen = RK29_EntrySpecialty.Cast(RK29_GroupAnswer.ExclusiveAnswer(specialties, picks).m_Def);
		BuildKitOffer(chosen.m_Kit, setup, picks, outGroups);
		// last, so that no override or exclusion above can touch the pick they were built from
		outGroups.InsertAt(specialties, 0);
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
		g.m_iPlace = RK29_KitResolve.PlaceOf(setup, SPECIALTY_GROUP);
		foreach (RK29_SideKit sideKit : played)
		{
			RK29_EntrySpecialty made = new RK29_EntrySpecialty();
			made.m_sId = sideKit.m_Specialty.m_sId;
			made.m_sDisplayName = sideKit.m_Specialty.m_sDisplayName;
			made.m_bEnabled = true;
			made.m_Kit = sideKit;
			g.m_aEntries.Insert(RK29_KitResolve.ResolveEntry(made));
		}
		return g;
	}

	//------------------------------------------------------------------------------------------------
	protected static void BuildKitOffer(notnull RK29_SideKit sideKit, notnull RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		string factionKey = sideKit.m_sSideFactionKey;

		RK29_KitComposition comp = sideKit.Composition();

		RK29_TagsOff withheld = new RK29_TagsOff();
		RK29_KitTags.CollectOff(setup, factionKey, RK29_KitTags.RoleOf(sideKit), withheld);

		// gathered once for the whole build. An exclusion naming nothing the kit offers is complained
		// about at boot, not here, where the answer depends on which weapon was picked
		array<RK29_Override> overrides = {};
		RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
		array<RK29_OverrideSubstitute> subs = {};
		RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);

		CollectKitOwnGroups(sideKit, comp, overrides, subs, setup, withheld, outGroups);
		RK29_OverrideVerbs.ApplyContents(overrides, setup, withheld, factionKey, outGroups);

		RK29_OverrideVerbs.ApplyOverrides(overrides, outGroups);

		// an exclusion that rules a WEAPON out: the pull below must not see it - see the header
		RK29_ExclusionBlocks.EnforceExclusions(outGroups, picks, comp, true);

		RK29_GunOffer.PullWeaponOwnedGroups(sideKit, RK29_KitResolve.LoadOf(comp), overrides, setup, withheld, subs, picks, factionKey,
			outGroups);
		RK29_GearSetOffer.PullGearSetOwnedGroups(overrides, setup, withheld, picks, factionKey, outGroups);

		FinalisePasses(comp, overrides, setup, picks, factionKey, withheld, outGroups);
		RK29_GunOffer.ComplainOfLostFitStarts(outGroups);
	}

	//------------------------------------------------------------------------------------------------
	static void CollectKitOwnGroups(notnull RK29_SideKit sideKit, RK29_KitComposition comp,
		notnull array<RK29_Override> overrides, notnull array<RK29_OverrideSubstitute> subs,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		CollectKitLevelGroups(sideKit, comp, setup, withheld, subs, sideKit.m_sSideFactionKey, outGroups);
		CollectOverrideAdds(sideKit, overrides, setup, withheld, subs, sideKit.m_sSideFactionKey, outGroups);
	}

	//------------------------------------------------------------------------------------------------
	//! A duplicate id keeps its first appearance: Apply walks the array, so a second copy would be
	//! issued twice while every by-id reader saw only the first.
	protected static void TryInsertGroup(notnull array<ref RK29_ResolvedGroup> outGroups,
		notnull RK29_ChoiceGroup def, string factionKey, notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld)
	{
		if (RK29_KitResolve.FindGroup(outGroups, def.m_sId))
			return;

		RK29_ResolvedGroup g = RK29_GroupResolver.ResolveGroup(def, "", factionKey, setup, withheld);
		if (RK29_KitResolve.IsWhollyShed(g))
			return;

		outGroups.Insert(g);
	}

	//------------------------------------------------------------------------------------------------
	//! What the composition states: its weapon and clothing slots, then the lists it names. Every id,
	//! a slot's included, goes through substitution.
	protected static void CollectKitLevelGroups(notnull RK29_SideKit sideKit, RK29_KitComposition comp,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld,
		notnull array<RK29_OverrideSubstitute> subs, string factionKey,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!comp)
			return;

		array<RK29_ChoiceGroup> slots = {};
		comp.CollectSlots(slots);
		foreach (RK29_ChoiceGroup slot : slots)
		{
			// parked before anything is asked of it: a shelved slot owes no id
			if (RK29_KitResolve.IsParked(slot))
				continue;
			if (slot.m_sId == "")
			{
				RK29_KitResolve.ComplainOnce(string.Format("[RK29] config ERROR - slot without an id in %1's"
					+ " composition - skipped, it cannot be addressed", sideKit.m_sKitName),
					LogLevel.ERROR);
				continue;
			}

			string slotUseId;
			if (!RK29_KitOverrides.SubstitutedGroupId(subs, null, slot.m_sId, slotUseId))
				continue;
			if (slotUseId == slot.m_sId)
				TryInsertGroup(outGroups, slot, factionKey, setup, withheld);
			else
				InsertCatalogGroup(outGroups, slotUseId, sideKit.m_sKitName, factionKey, setup, withheld);
		}

		array<string> names = {};
		comp.CollectListNames(names);
		foreach (string listId : names)
		{
			string useId;
			if (RK29_KitOverrides.SubstitutedGroupId(subs, null, listId, useId))
				InsertCatalogGroup(outGroups, useId, sideKit.m_sKitName, factionKey, setup, withheld);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void InsertCatalogGroup(notnull array<ref RK29_ResolvedGroup> outGroups,
		string groupId, string namedBy, string factionKey, notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld)
	{
		RK29_ChoiceGroup def = setup.FindChoiceGroup(groupId);
		if (!def)
		{
			RK29_KitResolve.ComplainOnce(string.Format("[RK29] config ERROR - list '%1' named by %2 is not in any"
				+ " catalog", groupId, namedBy), LogLevel.ERROR);
			return;
		}
		if (!RK29_KitResolve.IsParked(def))
			TryInsertGroup(outGroups, def, factionKey, setup, withheld);
	}

	//------------------------------------------------------------------------------------------------
	//! What the kit's overrides bring in, last of the kit-level groups, so an override-added
	//! group never out-ranks one the composition listed itself.
	protected static void CollectOverrideAdds(notnull RK29_SideKit sideKit,
		notnull array<RK29_Override> overrides, notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld, notnull array<RK29_OverrideSubstitute> subs,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aAddGroups)
				continue;
			foreach (string addId : step.m_aAddGroups)
			{
				string useAddId;
				if (RK29_KitOverrides.SubstitutedGroupId(subs, null, addId, useAddId))
					InsertCatalogGroup(outGroups, useAddId, sideKit.m_sKitName + " override " + step.m_sId,
						factionKey, setup, withheld);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The passes over a whole offer, in this order and no other. BuildOffer's header states the
	//! order and why ApplyOverrides repeats here.
	protected static void FinalisePasses(RK29_KitComposition comp,
		notnull array<RK29_Override> overrides, notnull RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, string factionKey, notnull RK29_TagsOff withheld,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		RK29_OverrideVerbs.ApplyOverrides(overrides, outGroups);
		SettleShedFloors(outGroups);
		RK29_AttachmentBlocks.EnforceAttachmentLegality(outGroups, picks, setup);
		RK29_WornBlocks.EnforceWornAreas(outGroups, picks, setup, factionKey);
		RK29_WornBlocks.EnforceGarmentSlots(outGroups, picks, setup, factionKey, withheld);
		RK29_GearRuleBlocks.EnforceGearRules(outGroups, picks, setup);
		RK29_ExclusionBlocks.EnforceExclusions(outGroups, picks, comp, false);
		RK29_WornBlocks.EnforceWornAreas(outGroups, picks, setup, factionKey);
		RK29_LoadedChamber.OfferLoadedSelectors(outGroups, setup);
		DropEmptyGroups(outGroups);
		SortOfferByPlace(outGroups);
	}

	//! The specialty pick's id, also in RK29_KitSetup.m_aSectionOrder.
	static const string SPECIALTY_GROUP = "specialty";

	//------------------------------------------------------------------------------------------------
	//! The only place m_iPlace is honoured for the offer. Stable by construction (a group moves only
	//! past a strictly greater place): a synthesized "<id>_loaded" selector sits directly after its
	//! ammo group, and an unstable sort would part them.
	static void SortOfferByPlace(notnull array<ref RK29_ResolvedGroup> groups)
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
	//! A BUDGETED floor is authored against every row the group holds, and the authored defaults
	//! must reach it or every fresh kit is refused (the lint holds the authoring to that). Rows shed
	//! as unloaded take their share of the defaults with them, so the floor comes down to what the
	//! surviving defaults spend - never further, and only on a group that shed something: a floor
	//! the full authoring cannot reach is the lint's to report, not this pass's to hide. After the
	//! overrides, whose budget adjusts would otherwise put it back; before the exclusions, so a
	//! ruling blocking a row cannot lower it.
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
	//! A group with nothing left in it is not offered.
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
			// an entry-less worn-slot group that allows None is not empty: None is its whole offer,
			// and applying it clears the slot the body prefab would otherwise dress.
			// m_bAllowEmpty as AUTHORED, not NoneAllowed(): such a group exists to state that the
			// slot goes empty, and a rule withholding its only answer is a config error the lint
			// names - dropping the group here would silently leave the slot dressed
			if (g.m_aEntries.IsEmpty() && !(g.m_sWornSlot != "" && g.m_bAllowEmpty))
				groups.RemoveOrdered(i);
		}
	}
}
