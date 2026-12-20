//------------------------------------------------------------------------------------------------
//! Choice resolution: expands a class's offered choice groups - the composition's plus whatever
//! the chosen weapons bring, with override applied - then lays validated picks (or the authored
//! defaults) over a composed kit. BuildOffer's pass order is load-bearing; read its note before
//! moving anything. Picks travel the wire as "group=entry:count;group=entry;group=".
//------------------------------------------------------------------------------------------------
class RK29_KitResolve
{
	//! "<kit>|<wire>" -> ExpandedWire, and kit -> the empty list's expansion. Only a tag switch changes
	//! them inside a session (ForgetOffers); each uncached answer builds a whole offer.
	protected static ref map<string, string> s_mExpandedWires = new map<string, string>();
	protected static ref map<string, string> s_mStandardWires = new map<string, string>();

	//! kit name -> MagnifiedCount at the authored defaults, the one magnified answer worth a
	//! session key. A pick wire is not worth one: it carries every count and face paint the class
	//! offers, so two players on the same scope key differently and nothing is ever shared.
	//! Repetition per PLAYER is RK29_KitManager's memo to answer, not this map.
	protected static ref map<string, int> s_mStandardMagnified = new map<string, int>();

	//! The sanity ceiling that cannot be forgotten in config: no request, however built, turns into
	//! an absurd number of entities. Config is exactly where a cap gets omitted.
	static const int COUNT_HARD_CEILING = 100;

	//! The door on a pick wire, which arrives from a client. Every apply and saved kit sends the FULL
	//! expanded list (ExpandPicks), estimated at ~50 picks for the biggest class. Over either cap the
	//! wire is refused whole, so a hostile string cannot buy log lines or picks in proportion to its
	//! length - which is also why the client checks WireFits before it sends or saves.
	static const int WIRE_MAX_CHARS = 4096;
	static const int WIRE_MAX_PICKS = 128;

	//! An unset m_iMax implies "about what this row already carries" - never unlimited. Two is the
	//! ratio the config itself uses where a cap is stated (the rifle ball row is 2/6/12).
	protected static const int COUNT_IMPLIED_FACTOR = 2;

	//! ...but a row with no default and no min would imply zero and become untakeable, which is a
	//! silent gear loss. Optional extras (the RPG's PG-7VL/VR rows) need this usable floor.
	protected static const int COUNT_IMPLIED_FLOOR = 4;

	//============================================================================================
	// Offer
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! The groups a class offers. Override runs over the kit-level set before weapons are chosen and
	//! again once weapon-owned groups are in: a step can only reach a group already in the offer.
	//!
	//! The pipeline is stated here and nowhere else - the passes below carry no numbering of their
	//! own. Call order:
	//!   CollectKitLevelGroups -> CollectOverrideAdds -> ApplyContents -> ApplyOverrides
	//!   -> EnforceExclusions (weapon targets only) -> PullWeaponOwnedGroups
	//!   -> PullGearSetOwnedGroups -> FinalisePasses
	//!   (ApplyOverrides, SettleShedFloors, EnforceAttachmentLegality, EnforceWornAreas,
	//!   EnforceGarmentSlots, EnforceExclusions (the rest), OfferLoadedSelectors, DropEmptyGroups,
	//!   SortOfferByPlace).
	//!
	//! Content from a mod this session does not run is not a pass: ResolveGroup never copies an
	//! entry whose prefab does not load (IsEntryUnloaded), exactly as it never copies a parked one,
	//! so overrides and exclusions naming it find nothing and do nothing. Gear with a tag that is off
	//! for this kit is left out the same way (IsEntryWithheld). A group left with no entry by either
	//! is not offered and evicts nothing (IsWhollyShed); SettleShedFloors is the one pass that
	//! answers for what was shed.
	//!
	//! What each kind of pass may do:
	//!   Add - ApplyContents puts rows into the kit's own groups, and a gear set's variant into that
	//!     set's (AddToGroup); OfferStandardPart puts the gun's own part into its attachment group.
	//!   Remove - PruneUnmountable and, through it, PruneMissingVariants drop entries (only over a
	//!     weapon's referenced groups, in OfferWeaponReferencedGroups); DropEmptyGroups drops
	//!     whole groups; ApplyContents drops either, from the kit's own groups, and a gear set's
	//!     variant from that set's. Nothing else removes anything.
	//!   Mark only - EnforceAttachmentLegality, EnforceWornAreas and EnforceGarmentSlots set
	//!     m_bBlocked and leave the row on screen; EnforceExclusions does the same for the kit's own rulings and stamps
	//!     m_sExcludes on the rows that cause them.
	//!   Reorder - PutDonorsLast wherever entries arrive (entries), SortOfferByPlace last (groups).
	//!
	//! Substitution rewrites each group reference - to what override says it draws from, or to nothing
	//! at all - before that group is resolved, so a swapped-in group is screened exactly as the
	//! authored one would have been. The numeric adjustments cannot move up to join it: they name
	//! entries, and which entries exist is not settled until the prunes have run.
	//!
	//! The ApplyOverrides before PullWeaponOwnedGroups is deliberate: it settles which gun the kit
	//! starts on, and so whose ammo and attachment groups are pulled in. It is idempotent, which is
	//! why FinalisePasses runs it again over the widened offer.
	//! An exclusion that blocks a WEAPON runs there too, for the same reason: blocked after the pull,
	//! the gun's ammo would already be in the offer and the substitute would spawn without any.
	//! Such an exclusion can only be triggered by a kit-level group - the lint refuses the other kind.
	//!
	//! DeriveSeatTypes runs four times on purpose, once after each point that changes a group's
	//! entries: end of ResolveGroup, in PruneUnmountable after the prune, in OfferStandardPart after
	//! the gun's own part is put in, and after BlockIllegalEntries.
	//!
	//! Same-slot eviction happens at insert (EvictSameSlot); emptiness is judged once, late, at
	//! DropEmptyGroups. Neither can do the other's job.
	//!
	//! Loaded selectors are synthesized once, late, and directly beside their ammo group, so no row
	//! can offer to chamber a round a later pass took away.
	//!
	//! Defaults are not a pass - DefaultEntry walks m_aEntries when asked, so an entry the owning
	//! weapon refuses is gone before anything can resolve to it.
	static void BuildOffer(notnull RK29_ClassSetup cls, notnull RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		string factionKey = cls.m_sSideFactionKey;

		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);

		array<string> withheld = {};
		RK29_KitTags.CollectOff(setup, factionKey, RK29_KitTags.RoleOf(cls), withheld);

		// gathered once for the whole build. An exclusion naming nothing the kit offers is complained
		// about at boot, not here, where the answer depends on which weapon was picked
		array<RK29_Override> overrides = {};
		CollectOverrides(cls, comp, setup, overrides);
		array<RK29_OverrideSubstitute> subs = {};
		CollectSubstitutions(cls, comp, setup, subs);

		CollectKitOwnGroups(cls, comp, overrides, subs, setup, withheld, outGroups);
		ApplyContents(overrides, setup, withheld, factionKey, outGroups);

		ApplyOverrides(overrides, outGroups);

		// an exclusion that rules a WEAPON out: the pull below must not see it - see the header
		EnforceExclusions(outGroups, picks, comp, true);

		PullWeaponOwnedGroups(cls, setup, withheld, subs, picks, factionKey, outGroups);
		PullGearSetOwnedGroups(overrides, setup, withheld, picks, factionKey, outGroups);

		FinalisePasses(comp, overrides, setup, picks, factionKey, withheld, outGroups);
		ComplainOfLostFitStarts(outGroups);
	}

	//------------------------------------------------------------------------------------------------
	static void CollectReachableGroupIds(notnull RK29_ClassSetup cls, notnull RK29_KitSetup setup,
		notnull array<string> outIds)
	{
		string factionKey = cls.m_sSideFactionKey;
		RK29_KitComposition comp = RK29_KitCompose.LoadComposition(cls.m_sComposition);

		array<string> withheld = {};
		array<RK29_Override> overrides = {};
		CollectOverrides(cls, comp, setup, overrides);
		array<RK29_OverrideSubstitute> subs = {};
		CollectSubstitutions(cls, comp, setup, subs);

		array<ref RK29_ResolvedGroup> kitLevel = {};
		CollectKitOwnGroups(cls, comp, overrides, subs, setup, withheld, kitLevel);
		ApplyContents(overrides, setup, withheld, factionKey, kitLevel);
		ApplyOverrides(overrides, kitLevel);
		AppendGroupIds(kitLevel, 0, outIds);

		foreach (RK29_ResolvedGroup g : kitLevel)
		{
			if (!g)
				continue;
			if (g.IsWeaponGroup())
				CollectGunReach(cls, g, setup, withheld, subs, factionKey, outIds);
			else if (g.IsGearSetPick())
				CollectGearSetReach(overrides, g, setup, withheld, factionKey, outIds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectGunReach(notnull RK29_ClassSetup cls, notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, notnull array<string> withheld,
		notnull array<RK29_OverrideSubstitute> subs, string factionKey, notnull array<string> outIds)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
			if (!gun)
				continue;
			RK29_WeaponDef def = setup.FindWeaponDef(gun.m_sWeapon);
			if (!def)
				continue;

			array<ref RK29_ResolvedGroup> pulled = {};
			OfferWeaponAmmoGroup(cls, def, setup, withheld, subs, factionKey, pulled);
			OfferWeaponReferencedGroups(cls, def, g.m_aAttachmentKinds, setup, withheld, subs,
				factionKey, pulled);
			AppendGroupIds(pulled, 0, outIds);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectGearSetReach(notnull array<RK29_Override> overrides,
		notnull RK29_ResolvedGroup host, notnull RK29_KitSetup setup, notnull array<string> withheld,
		string factionKey, notnull array<string> outIds)
	{
		foreach (RK29_ResolvedEntry setEntry : host.m_aEntries)
		{
			if (!setEntry)
				continue;

			array<ref RK29_ResolvedGroup> pulled = {};
			PullOneGearSet(overrides, host, setEntry.m_sId, "", "", setup, withheld, factionKey,
				pulled, outIds);

			RK29_ResolvedGroup variants = FindGroup(pulled, GearSetVariantIdOf(setEntry.m_sId));
			if (!variants)
				continue;
			foreach (RK29_ResolvedEntry variant : variants.m_aEntries)
			{
				if (!variant)
					continue;
				array<ref RK29_ResolvedGroup> pulledVariant = {};
				PullOneGearSet(overrides, host, setEntry.m_sId, variants.m_sId, variant.m_sId,
					setup, withheld, factionKey, pulledVariant, outIds);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void PullOneGearSet(notnull array<RK29_Override> overrides,
		notnull RK29_ResolvedGroup host, string setId, string variantGroupId, string variantId,
		notnull RK29_KitSetup setup, notnull array<string> withheld, string factionKey,
		notnull array<ref RK29_ResolvedGroup> pulled, notnull array<string> outIds)
	{
		array<ref RK29_ChoicePick> picks = {};
		AddPick(picks, host.m_sId, setId, 1);
		if (variantGroupId != "")
			AddPick(picks, variantGroupId, variantId, 1);

		pulled.Insert(host);
		PullGearSetOwnedGroups(overrides, setup, withheld, picks, factionKey, pulled);
		AppendGroupIds(pulled, 1, outIds);
	}

	//------------------------------------------------------------------------------------------------
	protected static void AppendGroupIds(notnull array<ref RK29_ResolvedGroup> groups, int from,
		notnull array<string> outIds)
	{
		for (int i = from; i < groups.Count(); i++)
		{
			RK29_ResolvedGroup g = groups[i];
			if (g && g.m_sId != "" && !outIds.Contains(g.m_sId))
				outIds.Insert(g.m_sId);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void CollectKitOwnGroups(notnull RK29_ClassSetup cls, RK29_KitComposition comp,
		notnull array<RK29_Override> overrides, notnull array<RK29_OverrideSubstitute> subs,
		notnull RK29_KitSetup setup, notnull array<string> withheld,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		CollectKitLevelGroups(cls, comp, setup, withheld, subs, cls.m_sSideFactionKey, outGroups);
		CollectOverrideAdds(cls, overrides, setup, withheld, subs, cls.m_sSideFactionKey, outGroups);
	}

	//------------------------------------------------------------------------------------------------
	//! The pattern the face paint group answers with, NONE for the bare answer.
	protected static RK29_EFacePaint FacePaintAnswer(notnull RK29_ResolvedGroup g,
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
	//! Parked authoring resolves as if never written, and silently - a deliberately switched-off
	//! group is not the missing reference a config complaint is about.
	protected static bool IsParked(RK29_ChoiceGroup def)
	{
		if (!def)
			return false;
		return !def.m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsEntryParked(RK29_ChoiceEntryBase e)
	{
		if (!e)
			return false;
		return !e.m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	//! Is this entry content the session does not have - a prefab from a mod the server is not
	//! running? Treated as parked, silently: which optional mods run is the server's mod list, not
	//! a config mistake, and the boot lint (ReportUnloadedContent) lists every such prefab once.
	//! A prefab that resolves to nothing is not this question - an unresolved alias or variant
	//! stays in the offer and is complained about where it always was.
	//!
	//! Asked through RK29_KitCompose.PrefabReadable, so each prefab is loaded once per session and
	//! the answer is a cache read after that. Server and client agree without a word on the wire:
	//! a client can only join with the server's mod set.
	static bool IsEntryUnloaded(notnull RK29_ChoiceEntryBase e, string ownerWeapon,
		string factionKey, notnull RK29_KitSetup setup)
	{
		ResourceName prefab = EntryPrefabOf(e, ownerWeapon, factionKey, setup);
		if (prefab == ResourceName.Empty)
			return false;
		return !RK29_KitCompose.PrefabReadable(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Does this row carry a tag in `withheld`, the tags off for the kit being built (empty for a
	//! startup check, which reads every list whole)? `g` is the list it is copied into - whether a
	//! sight counts as magnified is the list's to say.
	protected static bool IsEntryWithheld(notnull RK29_ChoiceEntryBase e, notnull RK29_ResolvedGroup g,
		string ownerWeapon, notnull RK29_KitSetup setup, notnull array<string> withheld)
	{
		if (withheld.IsEmpty())
			return false;

		array<string> tags = {};
		RK29_KitTags.TagsOf(setup, g, e, ownerWeapon, tags);
		foreach (string tag : tags)
		{
			if (withheld.Contains(tag))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Unloaded or withheld: either way the row is left out, and the list remembers it shed one.
	protected static bool IsEntryLeftOut(notnull RK29_ChoiceEntryBase e, notnull RK29_ResolvedGroup g,
		string ownerWeapon, string factionKey, notnull RK29_KitSetup setup,
		notnull array<string> withheld)
	{
		return IsEntryUnloaded(e, ownerWeapon, factionKey, setup)
			|| IsEntryWithheld(e, g, ownerWeapon, setup, withheld);
	}

	//------------------------------------------------------------------------------------------------
	//! The part a gun comes with is gear like any other: a withheld one is not put back as the
	//! list's standard row.
	protected static bool IsPartWithheld(notnull RK29_KitSetup setup, RK29_ResolvedGroup g,
		ResourceName part, notnull array<string> withheld)
	{
		if (withheld.IsEmpty())
			return false;

		RK29_AttachmentDef def = setup.FindAttachmentByPrefab(part);
		if (!def)
			return false;

		array<string> tags = {};
		RK29_KitTags.AttachmentTagsOf(def, g, tags);
		foreach (string tag : tags)
		{
			if (withheld.Contains(tag))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsPartRefused(notnull RK29_KitSetup setup, string weaponId,
		string weaponVersionOf, ResourceName part)
	{
		RK29_AttachmentDef def = setup.FindAttachmentByPrefab(part);
		if (!def)
			return false;

		return setup.FitRules().RefusingRule(def, weaponId, weaponVersionOf) != "";
	}

	//------------------------------------------------------------------------------------------------
	//! The prefab an entry issues, by the same precedence the emit path uses, or empty wherever
	//! that cannot be told here. Silent throughout: an unknown weapon or attachment id is
	//! complained about by the pass that reads it, not twice.
	protected static ResourceName EntryPrefabOf(notnull RK29_ChoiceEntryBase e, string ownerWeapon,
		string factionKey, notnull RK29_KitSetup setup)
	{
		RK29_EntryWeapon weapon = RK29_EntryWeapon.Cast(e);
		if (weapon)
		{
			// asked first because WeaponPrefabOfId complains about an unknown id
			if (!setup.FindWeaponDef(weapon.m_sWeapon))
				return ResourceName.Empty;
			return WeaponPrefabOfId(setup, weapon.m_sWeapon, factionKey);
		}

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e);
		if (att)
		{
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef)
				return ResourceName.Empty;
			return adef.m_sPrefab;
		}

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(e);
		if (garment)
			return GarmentPrefabOf(setup, garment);

		RK29_EntryItem item = RK29_EntryItem.Cast(e);
		if (!item)
			return ResourceName.Empty;
		if (item.m_sPrefab != ResourceName.Empty)
			return item.m_sPrefab;

		// a variant, or the gun's own magazine, resolves through the owning gun; a kit-level row
		// has none, and only its alias can be answered
		RK29_WeaponDef ownerDef = null;
		ResourceName ownerPrefab = ResourceName.Empty;
		if (ownerWeapon != "")
		{
			ownerDef = setup.FindWeaponDef(ownerWeapon);
			if (!ownerDef)
				return ResourceName.Empty;
			ownerPrefab = WeaponPrefabOfId(setup, ownerWeapon, factionKey);
			if (ownerPrefab == ResourceName.Empty)
				return ResourceName.Empty;
		}
		else if (item.m_sAlias == "")
		{
			return ResourceName.Empty;
		}

		return ResolveItemPrefabFor(item, ownerPrefab, ownerDef, factionKey, setup);
	}

	//------------------------------------------------------------------------------------------------
	//! A group that lost every entry to unloaded content or an off tag resolves as if parked: not
	//! offered, and it evicts nothing. Only the shed ones - an authored entry-less group (the worn slot that exists
	//! to go empty) keeps its meaning.
	protected static bool IsWhollyShed(notnull RK29_ResolvedGroup g)
	{
		return g.m_bShed && g.m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! The flagged default was shed and nothing surviving is flagged: the first row takes the flag.
	//! Without this a chamber would lose its standing round. Ammunition and attachments only: every
	//! other group has backups in m_aDefaultList. An override flagging a default later still wins; it runs after this.
	protected static void InheritShedDefault(notnull RK29_ResolvedGroup g)
	{
		if (HasFlaggedDefault(g))
			return;

		foreach (RK29_ResolvedEntry first : g.m_aEntries)
		{
			if (first)
			{
				first.m_bDefault = true;
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HasFlaggedDefault(notnull RK29_ResolvedGroup g)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && e.m_bDefault)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClearFlaggedDefaults(notnull RK29_ResolvedGroup g)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e)
				e.m_bDefault = false;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OffersNone(notnull RK29_ResolvedGroup g, notnull RK29_EntryNone noneEntry,
		string factionKey)
	{
		return CanOfferNone(g) && EntryServesFaction(noneEntry, factionKey) && !IsEntryParked(noneEntry);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool CanOfferNone(notnull RK29_ResolvedGroup g)
	{
		return g.m_eKind == RK29_EChoiceKind.EXCLUSIVE && !g.IsGearSetGroup();
	}

	//------------------------------------------------------------------------------------------------
	//! One group per worn slot: a later clothing group on the same slot replaces the earlier one.
	//! Kit-level groups are collected in authored order and weapon-owned groups after all of them,
	//! so a kit's own hat beats the shared hat it was written after - this is the only override
	//! mechanism for dress.
	protected static void EvictSameSlot(notnull array<ref RK29_ResolvedGroup> outGroups, notnull RK29_ChoiceGroup def)
	{
		RK29_ClothingGroup worn = RK29_ClothingGroup.Cast(def);
		if (!worn || worn.m_sSlot == "")
			return;

		for (int i = outGroups.Count() - 1; i >= 0; i--)
		{
			if (outGroups[i] && outGroups[i].m_sWornSlot == worn.m_sSlot)
				outGroups.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A duplicate id keeps its first appearance: Apply walks the array, so a second copy would be
	//! issued twice while every by-id reader saw only the first.
	protected static void TryInsertGroup(notnull array<ref RK29_ResolvedGroup> outGroups,
		notnull RK29_ChoiceGroup def, string factionKey, notnull RK29_KitSetup setup,
		notnull array<string> withheld)
	{
		if (FindGroup(outGroups, def.m_sId))
			return;

		// resolved before the eviction: a kit's own hat group whose every helmet is missing this
		// session must leave the shared hat it was written to replace in place
		RK29_ResolvedGroup g = ResolveGroup(def, "", factionKey, setup, withheld);
		if (IsWhollyShed(g))
			return;

		EvictSameSlot(outGroups, def);

		outGroups.Insert(g);
	}

	//------------------------------------------------------------------------------------------------
	//! The groups the composition states, in one walk over its four sections, authored
	//! order: a *Ref element resolves through the catalogs, anything else is the definition
	//! itself. That order is the eviction order - EvictSameSlot can only displace what is already
	//! in outGroups - so a group written later beats one written earlier on the same worn slot.
	//! Every id, inline ones included, goes through substitution.
	protected static void CollectKitLevelGroups(notnull RK29_ClassSetup cls, RK29_KitComposition comp,
		notnull RK29_KitSetup setup, notnull array<string> withheld,
		notnull array<RK29_OverrideSubstitute> subs, string factionKey,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!comp)
			return;

		array<RK29_ChoiceGroup> all = {};
		comp.Collect(all);

		foreach (RK29_ChoiceGroup g : all)
		{
			if (!g)
				continue;

			string refId = g.RefId();
			if (refId != "")
			{
				string useId;
				if (!SubstitutedGroupId(subs, "", refId, useId))
					continue;

				RK29_ChoiceGroup def = setup.FindChoiceGroup(useId);
				if (!def)
				{
					ComplainOnce(string.Format("[RK29] config ERROR - choice group '%1' referenced"
						+ " by %2 is not in any catalog", useId, cls.m_sKitName), LogLevel.ERROR);
					continue;
				}
				if (IsParked(def))
					continue;
				TryInsertGroup(outGroups, def, factionKey, setup, withheld);
				StampSlotKinds(outGroups, def.m_sId, RK29_WeaponGroupRef.Cast(g));
				continue;
			}

			// parked before anything is asked of it: a shelved inline group owes no id
			if (IsParked(g))
				continue;
			if (g.m_sId == "")
			{
				ComplainOnce(string.Format("[RK29] config ERROR - inline choice group without an"
					+ " id in %1's composition - skipped, it cannot be addressed",
					cls.m_sKitName), LogLevel.ERROR);
				continue;
			}

			string ownUseId;
			if (!SubstitutedGroupId(subs, "", g.m_sId, ownUseId))
				continue;
			if (ownUseId != g.m_sId)
			{
				RK29_ChoiceGroup swapped = setup.FindChoiceGroup(ownUseId);
				if (!swapped)
				{
					ComplainOnce(string.Format("[RK29] config ERROR - choice group '%1'"
						+ " substituted for '%2' in %3 is not in any catalog",
						ownUseId, g.m_sId, cls.m_sKitName), LogLevel.ERROR);
					continue;
				}
				if (IsParked(swapped))
					continue;
				TryInsertGroup(outGroups, swapped, factionKey, setup, withheld);
				continue;
			}

			TryInsertGroup(outGroups, g, factionKey, setup, withheld);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void StampSlotKinds(notnull array<ref RK29_ResolvedGroup> groups, string groupId,
		RK29_WeaponGroupRef slot)
	{
		if (!slot || !slot.m_aAttachments)
			return;

		RK29_ResolvedGroup g = FindGroup(groups, groupId);
		if (!g || !g.IsWeaponGroup() || !g.m_aAttachmentKinds.IsEmpty())
			return;

		g.m_aAttachmentKinds.Copy(slot.m_aAttachments);
	}

	//------------------------------------------------------------------------------------------------
	//! What the kit's overrides bring in, last of the kit-level groups, so an override-added
	//! group never out-ranks one the composition listed itself.
	protected static void CollectOverrideAdds(notnull RK29_ClassSetup cls,
		notnull array<RK29_Override> overrides, notnull RK29_KitSetup setup,
		notnull array<string> withheld, notnull array<RK29_OverrideSubstitute> subs,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aAddGroups)
				continue;
			foreach (string addId : step.m_aAddGroups)
			{
				string useAddId;
				if (!SubstitutedGroupId(subs, "", addId, useAddId))
					continue;
				RK29_ChoiceGroup added = setup.FindChoiceGroup(useAddId);
				if (!added)
				{
					ComplainOnce(string.Format("[RK29] config ERROR - choice group '%1' added by"
						+ " override '%2' for %3 is not in any catalog", useAddId, step.m_sId,
						cls.m_sKitName), LogLevel.ERROR);
					continue;
				}
				if (IsParked(added))
					continue;
				TryInsertGroup(outGroups, added, factionKey, setup, withheld);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The groups each chosen weapon brings: its inline ammo, then its m_aGroups. The bound is
	//! snapshotted before the walk - what this pass appends must not itself be walked.
	protected static void PullWeaponOwnedGroups(notnull RK29_ClassSetup cls,
		notnull RK29_KitSetup setup, notnull array<string> withheld,
		notnull array<RK29_OverrideSubstitute> subs, array<ref RK29_ChoicePick> picks,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		// a snapshot, not a count: OfferWeaponReferencedGroups can EvictSameSlot a kit-level dress
		// group mid-walk (a gun that brings its own rig), which shifts the rest down - an index walk
		// then skips a weapon group and, on a second eviction, reads past Count()
		array<ref RK29_ResolvedGroup> kitLevel = {};
		foreach (RK29_ResolvedGroup snap : outGroups)
			kitLevel.Insert(snap);
		foreach (RK29_ResolvedGroup g : kitLevel)
		{
			if (!g || !g.IsWeaponGroup())
				continue;

			RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
			if (!chosen)
				continue;
			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
			if (!weaponEntry)
				continue;

			RK29_WeaponDef def = setup.FindWeaponDef(weaponEntry.m_sWeapon);
			if (!def)
				continue;

			OfferWeaponAmmoGroup(cls, def, setup, withheld, subs, factionKey, outGroups);
			OfferWeaponReferencedGroups(cls, def, g.m_aAttachmentKinds, setup, withheld, subs,
				factionKey, outGroups);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One weapon's inline ammo group. A parked group takes its loaded-round selector with it:
	//! never inserted here, never walked by OfferLoadedSelectors, nothing to chamber.
	protected static void OfferWeaponAmmoGroup(notnull RK29_ClassSetup cls,
		notnull RK29_WeaponDef def, notnull RK29_KitSetup setup, notnull array<string> withheld,
		notnull array<RK29_OverrideSubstitute> subs, string factionKey,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		RK29_ChoiceGroup ammoDef = def.m_AmmoGroup;
		if (IsParked(ammoDef))
			return;

		if (ammoDef && ammoDef.m_sId != "")
		{
			string ammoUseId;
			if (!SubstitutedGroupId(subs, def.m_sId, ammoDef.m_sId, ammoUseId, def.m_sVersionOf,
				GunTypeId(def.m_eType)))
			{
				ammoDef = null;
			}
			else if (ammoUseId != ammoDef.m_sId)
			{
				ammoDef = setup.FindChoiceGroup(ammoUseId);
				if (!ammoDef)
					ComplainOnce(string.Format("[RK29] config ERROR - choice group '%1'"
						+ " substituted for weapon '%2's ammo is not in any catalog",
						ammoUseId, def.m_sId), LogLevel.ERROR);
			}
		}

		if (IsParked(ammoDef) || !ammoDef)
			return;

		RK29_ResolvedGroup ammoGroup = ResolveGroup(ammoDef, def.m_sId, factionKey, setup, withheld);
		if (IsWhollyShed(ammoGroup))
			return;
		if (ammoGroup.m_sId == "")
		{
			ammoGroup.m_sId = AmmoIdOf(def.m_sId);
			if (ammoGroup.m_sDisplayName == "")
				ammoGroup.m_sDisplayName = ammoGroup.m_sId;
			ammoGroup.m_iPlace = PlaceOf(setup, ammoGroup.m_sId);
		}

		// TryInsertGroup's duplicate-id rule, spelled out because the id is only settled above and
		// because the second weapon silently gets no magazines and no selector
		if (FindGroup(outGroups, ammoGroup.m_sId))
		{
			ComplainOnce(string.Format("[RK29] config WARNING - ammo group '%1' offered twice"
				+ " (%2), keeping the first - '%3' gets no magazines of its own",
				ammoGroup.m_sId, cls.m_sKitName, def.m_sId), LogLevel.WARNING);
			return;
		}

		outGroups.Insert(ammoGroup);
	}

	//------------------------------------------------------------------------------------------------
	//! The shared groups a picked gun brings: the lists its definition names, then the attachment
	//! lists of the kit slot it was picked in. Capability-screened against this weapon's own prefab.
	protected static void OfferWeaponReferencedGroups(notnull RK29_ClassSetup cls,
		notnull RK29_WeaponDef def, array<string> slotKinds, notnull RK29_KitSetup setup,
		notnull array<string> withheld, notnull array<RK29_OverrideSubstitute> subs,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		array<string> refIds = {};
		GunGroupIds(def, slotKinds, refIds);
		string ownerType = GunTypeId(def.m_eType);

		foreach (string gid : refIds)
		{
			// substitution before the duplicate check: the offer knows a group by the id it ends up
			// with, so two guns naming one id stop colliding once a substitution moves one
			string useId;
			if (!SubstitutedGroupId(subs, def.m_sId, gid, useId, def.m_sVersionOf, ownerType))
				continue;

			if (FindGroup(outGroups, useId))
			{
				ComplainOnce(string.Format("[RK29] config WARNING - group '%1' offered twice (%2),"
					+ " keeping the first", useId, cls.m_sKitName), LogLevel.WARNING);
				continue;
			}
			RK29_ChoiceGroup gdef = setup.FindChoiceGroup(useId);
			if (!gdef)
			{
				ComplainOnce(string.Format("[RK29] config ERROR - choice group '%1' referenced by"
					+ " weapon '%2' is not in any catalog",
					useId, def.m_sId), LogLevel.ERROR);
				continue;
			}
			if (IsParked(gdef))
				continue;
			RK29_ResolvedGroup weaponGroup = ResolveGroup(gdef, def.m_sId, factionKey, setup,
				withheld);
			if (IsWhollyShed(weaponGroup))
				continue;

			// what makes broad group refs safe to author: an M60 given the rifle optics group
			// simply shows no optic section
			if (!PruneUnmountable(weaponGroup,
				WeaponPrefabOfId(setup, def.m_sId, factionKey), factionKey, setup, withheld))
				continue;

			EvictSameSlot(outGroups, gdef);
			outGroups.Insert(weaponGroup);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void GunGroupIds(notnull RK29_WeaponDef def, array<string> slotKinds,
		notnull array<string> outIds)
	{
		if (def.m_aGroups)
		{
			foreach (string gid : def.m_aGroups)
			{
				if (!outIds.Contains(gid))
					outIds.Insert(gid);
			}
		}
		if (!slotKinds)
			return;

		foreach (string kind : slotKinds)
		{
			if (kind != "" && !outIds.Contains(kind))
				outIds.Insert(kind);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The groups each picked gear set brings, pulled beside the weapons' and for the same reason:
	//! which variant and which groups exist depends on the pick. A set an override took out of the
	//! list left in ApplyContents.
	protected static void PullGearSetOwnedGroups(notnull array<RK29_Override> overrides,
		notnull RK29_KitSetup setup, notnull array<string> withheld, array<ref RK29_ChoicePick> picks,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		// this pass only appends, so the groups before it stay put and what it adds is never walked
		int kitLevelCount = outGroups.Count();
		for (int i = 0; i < kitLevelCount; i++)
		{
			RK29_ResolvedGroup g = outGroups[i];
			if (!g || !g.IsGearSetPick())
				continue;

			RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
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
		if (FindGroup(outGroups, g.m_sId))
		{
			ComplainOnce(string.Format("[RK29] config WARNING - gear set group '%1' offered twice,"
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
		notnull RK29_KitSetup setup, notnull array<string> withheld, notnull RK29_ResolvedGroup host,
		string setId, notnull RK29_EntryGearSet gearSet, array<ref RK29_ChoicePick> picks,
		string factionKey, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		if (!gearSet.m_aVariants || gearSet.m_aVariants.IsEmpty())
			return null;

		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = GearSetVariantIdOf(setId);
		g.m_sDisplayName = gearSet.m_sVariantLabel;
		if (g.m_sDisplayName == "")
			g.m_sDisplayName = g.m_sId;
		g.m_eGroupType = RK29_EGroupType.GEAR_SET;
		OwnByGearSet(g, host, setId, gearSet);
		if (gearSet.m_aVariantDefaultList)
			g.m_aDefaultList.Copy(gearSet.m_aVariantDefaultList);

		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			bool shed;
			RK29_ResolvedEntry e = ResolveEntryFor(g, v, "", factionKey, setup, withheld, shed);
			if (e && e.m_sId != "")
				g.m_aEntries.Insert(e);
		}
		PutDonorsLast(g);

		array<ref RK29_ResolvedGroup> alone = {};
		alone.Insert(g);
		ApplyOverrides(overrides, alone);
		if (g.m_aEntries.IsEmpty())
			return null;

		InsertGearSetGroup(outGroups, g);

		RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
		if (!chosen)
			return null;
		return RK29_GearSetVariant.Cast(chosen.m_Def);
	}

	//------------------------------------------------------------------------------------------------
	//! The set's own item groups, resolved like any kit-level group, then the picked variant's
	//! changes laid over them. Layered catalog -> variant -> kit: the kit's overrides come after,
	//! in FinalisePasses, exactly as for any other group.
	//!
	//! The variant's changes are handed these groups and nothing else, so a variant can never
	//! reach outside its own set - nor its own variant pick, which is not in the list.
	protected static void OfferGearSetGroups(notnull RK29_KitSetup setup,
		notnull array<string> withheld, notnull RK29_ResolvedGroup host, string setId,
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
			if (!def || IsParked(def))
				continue;

			RK29_ResolvedGroup g = ResolveGroup(def, "", factionKey, setup, withheld);
			if (IsWhollyShed(g))
				continue;

			// the lint names a missing id; the group is still issued, under the fallback the menu's
			// reset and the lint both derive the same way
			g.m_sId = GearSetGroupIdOf(setId, authored);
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
					ApplyContentsChange(change, setup, withheld, factionKey, setGroups);
			}
		}

		if (variant && variant.m_aAdjust)
		{
			foreach (RK29_OverrideAdjust adj : variant.m_aAdjust)
			{
				if (adj)
					ApplyAdjust(adj, setGroups);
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
			ComplainOnce(string.Format("[RK29] config ERROR - gear set '%1' names group '%2', which"
				+ " is not an item group in any catalog", setId, refId), LogLevel.ERROR);
		return def;
	}

	//------------------------------------------------------------------------------------------------
	//! The passes over a whole offer, in this order and no other. BuildOffer's header states the
	//! order and why ApplyOverrides repeats here.
	protected static void FinalisePasses(RK29_KitComposition comp,
		notnull array<RK29_Override> overrides, notnull RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, string factionKey, notnull array<string> withheld,
		notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		ApplyOverrides(overrides, outGroups);
		SettleShedFloors(outGroups);
		EnforceAttachmentLegality(outGroups, picks, setup, factionKey);
		EnforceWornAreas(outGroups, picks, setup, factionKey);
		EnforceGarmentSlots(outGroups, picks, setup, factionKey, withheld);
		EnforceExclusions(outGroups, picks, comp, false);
		EnforceWornAreas(outGroups, picks, setup, factionKey);
		OfferLoadedSelectors(outGroups, setup);
		DropEmptyGroups(outGroups);
		SortOfferByPlace(outGroups);
	}

	//------------------------------------------------------------------------------------------------
	//! A garment attachment is refused by the garment, not by an exclusion: RHS night vision seats only in
	//! a helmet whose cloth-node NVG slot is enabled, and the vanilla PASGT under RHS declares it
	//! off. Asked of the picked garment's prefab, so it follows the hat pick on every rebuild, and
	//! marked rather than removed like every other legality block. Before the late exclusions, so a row
	//! the garment refuses cannot satisfy one. The culprit named is the garment answer itself - the
	//! row the player can go and change; no answer at all (None, or no group dressing the slot)
	//! leaves the entry empty and the menu says what is needed instead.
	protected static void EnforceGarmentSlots(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string factionKey,
		notnull array<string> withheld)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsGarmentAttachmentGroup())
				continue;

			string hostId, wornId;
			bool offered;
			ResourceName garment;
			RK29_ResolvedGroup host = FindWornSlotGroup(groups, g.m_sGarmentSlot);
			if (host)
			{
				hostId = host.m_sId;
				RK29_ResolvedEntry worn = ExclusiveAnswer(host, picks);
				if (worn)
				{
					wornId = worn.m_sId;
					garment = ResolveItemPrefabFor(RK29_EntryItem.Cast(worn.m_Def),
						ResourceName.Empty, null, factionKey, setup);
					offered = RK29_KitCompose.GarmentOffersSlot(garment, g.m_sSlotOnGarment);
				}
			}
			if (offered)
			{
				ResourceName part = RK29_KitCompose.GarmentSlotPart(garment, g.m_sSlotOnGarment);
				if (!IsGarmentPartWithheld(setup, g.m_sSlotOnGarment, part, factionKey, withheld))
					OfferGarmentPart(g, part, setup, factionKey);
				continue;
			}

			foreach (RK29_ResolvedEntry entry : g.m_aEntries)
			{
				if (!entry || entry.m_bBlocked)
					continue;
				entry.m_bBlocked = true;
				entry.m_bBlockedMissing = true;
				entry.m_sBlockedGroup = hostId;
				entry.m_sBlockedEntry = wornId;
				entry.m_iBlockedOver = -1;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void EnforceWornAreas(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string factionKey)
	{
		array<RK29_ResolvedGroup> worn = {};
		foreach (RK29_ResolvedGroup candidate : groups)
		{
			if (candidate && candidate.IsClothingGroup())
				worn.Insert(candidate);
		}
		if (worn.Count() < 2)
			return;

		foreach (RK29_ResolvedGroup host : worn)
		{
			foreach (RK29_ResolvedEntry offered : host.m_aEntries)
			{
				if (!offered || offered.m_bBlocked)
					continue;
				array<string> bars = RK29_KitCompose.BarredAreasOf(WornPrefabOf(offered, factionKey, setup));
				RK29_ResolvedGroup emptied = WornGroupEmptiedBy(worn, host, bars, factionKey, setup);
				if (emptied)
					BlockWorn(offered, emptied, null);
			}
		}

		array<RK29_ResolvedGroup> order = {};
		foreach (RK29_ResolvedGroup barring : worn)
		{
			if (HoldsBarringGarment(barring, factionKey, setup))
				order.Insert(barring);
		}
		foreach (RK29_ResolvedGroup plain : worn)
		{
			if (!order.Contains(plain))
				order.Insert(plain);
		}

		array<RK29_ResolvedGroup> settledGroups = {};
		array<RK29_ResolvedEntry> settled = {};
		foreach (RK29_ResolvedGroup g : order)
		{
			RK29_ResolvedEntry answer = ExclusiveAnswer(g, picks);
			while (answer)
			{
				int clash = SettledClash(answer, settled, factionKey, setup);
				if (clash < 0)
					break;
				BlockWorn(answer, settledGroups[clash], settled[clash]);
				answer = ExclusiveAnswer(g, picks);
			}
			if (!answer)
				continue;

			settledGroups.Insert(g);
			settled.Insert(answer);

			array<string> barred = RK29_KitCompose.BarredAreasOf(WornPrefabOf(answer, factionKey, setup));
			if (barred.IsEmpty())
				continue;

			foreach (RK29_ResolvedGroup other : order)
			{
				if (other == g || settledGroups.Contains(other))
					continue;
				foreach (RK29_ResolvedEntry e : other.m_aEntries)
				{
					if (e && !e.m_bBlocked && RK29_KitCompose.AreaBarred(barred,
						RK29_KitCompose.WornAreaOf(WornPrefabOf(e, factionKey, setup))))
						BlockWorn(e, g, answer);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsBarringGarment(notnull RK29_ResolvedGroup g, string factionKey,
		notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && !RK29_KitCompose.BarredAreasOf(WornPrefabOf(e, factionKey, setup)).IsEmpty())
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static int SettledClash(notnull RK29_ResolvedEntry answer,
		notnull array<RK29_ResolvedEntry> settled, string factionKey, notnull RK29_KitSetup setup)
	{
		ResourceName prefab = WornPrefabOf(answer, factionKey, setup);
		foreach (int i, RK29_ResolvedEntry worn : settled)
		{
			if (RK29_KitCompose.WornClash(prefab, WornPrefabOf(worn, factionKey, setup)))
				return i;
		}
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup WornGroupEmptiedBy(notnull array<RK29_ResolvedGroup> worn,
		RK29_ResolvedGroup host, notnull array<string> barred, string factionKey,
		notnull RK29_KitSetup setup)
	{
		if (barred.IsEmpty())
			return null;

		foreach (RK29_ResolvedGroup g : worn)
		{
			if (g == host || g.NoneAllowed())
				continue;

			int open = 0;
			bool kept = false;
			foreach (RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (!e || e.m_bBlocked)
					continue;
				open++;
				if (!RK29_KitCompose.AreaBarred(barred,
					RK29_KitCompose.WornAreaOf(WornPrefabOf(e, factionKey, setup))))
				{
					kept = true;
					break;
				}
			}
			if (open > 0 && !kept)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName WornPrefabOf(notnull RK29_ResolvedEntry e, string factionKey,
		notnull RK29_KitSetup setup)
	{
		return ResolveItemPrefabFor(RK29_EntryItem.Cast(e.m_Def), ResourceName.Empty, null,
			factionKey, setup);
	}

	//------------------------------------------------------------------------------------------------
	protected static void BlockWorn(notnull RK29_ResolvedEntry victim,
		notnull RK29_ResolvedGroup source, RK29_ResolvedEntry culprit)
	{
		victim.m_bBlocked = true;
		victim.m_bBlockedMissing = false;
		victim.m_sBlockedGroup = source.m_sId;
		victim.m_sBlockedEntry = "";
		if (culprit)
			victim.m_sBlockedEntry = culprit.m_sId;
		victim.m_iBlockedOver = -1;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsGarmentPartWithheld(notnull RK29_KitSetup setup, string slotOnGarment,
		ResourceName part, string factionKey, notnull array<string> withheld)
	{
		if (part == ResourceName.Empty || withheld.IsEmpty())
			return false;

		bool listed = false;
		foreach (RK29_ChoiceGroup def : setup.m_aChoiceGroups)
		{
			RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(def);
			if (!on || on.m_sSlot != slotOnGarment || !on.m_aEntries)
				continue;

			foreach (RK29_ChoiceEntryBase e : on.m_aEntries)
			{
				RK29_EntryItem item = RK29_EntryItem.Cast(e);
				if (!item)
					continue;
				ResourceName prefab = ResolveItemPrefabFor(item, ResourceName.Empty, null, factionKey, setup);
				if (!RK29_KitCompose.SamePrefab(prefab, part))
					continue;

				listed = true;
				array<string> tags = {};
				RK29_KitTags.TagsOf(setup, null, item, "", tags);
				bool off = false;
				foreach (string tag : tags)
				{
					if (withheld.Contains(tag))
						off = true;
				}
				if (!off)
					return false;
			}
		}
		return listed;
	}

	//------------------------------------------------------------------------------------------------
	protected static void OfferGarmentPart(notnull RK29_ResolvedGroup group, ResourceName part,
		notnull RK29_KitSetup setup, string factionKey)
	{
		if (part == ResourceName.Empty)
			return;

		group.m_bAllowEmpty = false;

		RK29_ResolvedEntry standard;
		foreach (RK29_ResolvedEntry e : group.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryItem item = RK29_EntryItem.Cast(e.m_Def);
			if (item && RK29_KitCompose.SamePrefab(
				ResolveItemPrefabFor(item, ResourceName.Empty, null, factionKey, setup), part))
				standard = e;
		}

		if (!standard)
		{
			RK29_EntryItem made = new RK29_EntryItem();
			made.m_sId = STANDARD_ENTRY;
			made.m_bEnabled = true;
			made.m_sPrefab = part;
			standard = ResolveEntry(made);
			group.m_aEntries.InsertAt(standard, 0);
		}

		int bare = group.m_aDefaultList.Find(NONE_ENTRY);
		if (bare >= 0)
			group.m_aDefaultList.Set(bare, standard.m_sId);

		if (!HasFlaggedDefault(group))
			standard.m_bDefault = true;
	}

	//------------------------------------------------------------------------------------------------
	//! The clothing group dressing that loadout slot, or null. One per slot: EvictSameSlot keeps it so.
	protected static RK29_ResolvedGroup FindWornSlotGroup(notnull array<ref RK29_ResolvedGroup> groups,
		string slot)
	{
		if (slot == "")
			return null;
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.IsClothingGroup() && g.m_sWornSlot == slot)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! An EXCLUSIVE, weapon or attachment group's answer as the apply reads it: the pick, unless it
	//! names a blocked entry (the kit has to agree with the greyed row the player was shown); else
	//! the default; null for a deliberate None where the group allows one. NONE is an answer and
	//! must be told apart from not having answered - PickedEntry returns null for both, and only the
	//! pick itself can say which. Shared by the apply and by every pass that must agree with it.
	static RK29_ResolvedEntry ExclusiveAnswer(notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks)
	{
		RK29_ChoicePick bare = FindPick(picks, g.m_sId);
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
	//! What the weapon will actually carry once applied: the prefab's own fittings, minus whatever
	//! the kit's groups replace (a group replaces a fitting when their types share a seat), plus
	//! what those groups picked. skip is the group about to be judged, and leaving it out is not an
	//! optimisation: its own alternatives replace each other, so picking the suppressor would
	//! otherwise prune the flash hider that would have taken its place.
	protected static array<string> EffectiveMountedTypes(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner,
		ResourceName weapon, RK29_ResolvedGroup skip)
	{
		// a copy: MountedTypesOf hands back its cache entry, and this pass edits what it gets
		array<string> mounted = {};
		foreach (string t : RK29_KitCompose.MountedTypesOf(weapon))
			mounted.Insert(t);

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g == skip || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
				continue;

			for (int i = mounted.Count() - 1; i >= 0; i--)
			{
				if (SharesSeatWithType(g, mounted[i]))
					mounted.RemoveOrdered(i);
			}

			RK29_ResolvedEntry chosen = PickedEntry(g, picks);
			if (!chosen)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(chosen.m_Def);
			if (!att)
				continue;
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef || adef.m_sPrefab == ResourceName.Empty)
				continue;

			foreach (string t : RK29_KitCompose.AttachTypesOf(adef.m_sPrefab))
			{
				if (!mounted.Contains(t))
					mounted.Insert(t);
			}
		}
		return mounted;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether one mount type sits in the seat this group speaks for. Both directions, because
	//! either side may be the broader type (AttachmentOpticsRIS1913Short vs ...Medium on one rail).
	//! RK29_ResolvedGroup.SharesSeatWith is this run over another group's seats - one body.
	static bool SharesSeatWithType(notnull RK29_ResolvedGroup g, string mountedType)
	{
		foreach (string seat : g.m_aSeatTypes)
		{
			if (RK29_KitCompose.MountFits(seat, mountedType)
				|| RK29_KitCompose.MountFits(mountedType, seat))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Entry id whose attachment declares `type`, or "". `only` narrows to a single entry (the
	//! group's current pick); null searches every entry.
	protected static string EntryOfferingType(notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, string type, RK29_ResolvedEntry only)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e || (only && e != only))
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e.m_Def);
			if (!att)
				continue;
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef || adef.m_sPrefab == ResourceName.Empty)
				continue;
			if (!RK29_KitCompose.AttachTypesOf(adef.m_sPrefab).Contains(type))
				continue;

			return e.m_sId;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Which of this weapon's groups put a type on the gun - the row an obstructed entry points the
	//! player at. Empty when the type came off the weapon prefab and no group speaks for it.
	protected static void FindPickedTypeSource(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner,
		string type, out string outGroup, out string outEntry)
	{
		outGroup = "";
		outEntry = "";

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
				continue;

			RK29_ResolvedEntry chosen = PickedEntry(g, picks);
			if (!chosen)
				continue;

			string entryId = EntryOfferingType(g, setup, type, chosen);
			if (entryId == "")
				continue;

			outGroup = g.m_sId;
			outEntry = entryId;
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Which of this weapon's groups could still supply a type - the row a missing prerequisite
	//! points at, picked or not. Empty when none offers it.
	protected static void FindOfferableTypeSource(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_KitSetup setup, string owner, string type,
		out string outGroup, out string outEntry)
	{
		outGroup = "";
		outEntry = "";

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
				continue;

			string entryId = EntryOfferingType(g, setup, type, null);
			if (entryId == "")
				continue;

			outGroup = g.m_sId;
			outEntry = entryId;
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! PruneUnmountable screens against the gun as authored and cannot see a conflict one pick
	//! creates for another (clear the muzzle and the M9 bayonet loses its required flash hider),
	//! which the engine then refuses at apply, silently. So this runs last, offer whole and every
	//! pick known. It clears no pick - a pick naming a blocked entry resolves to nothing on its own
	//! and comes back if the conflict does - and pick order does not decide the outcome.
	protected static void EnforceAttachmentLegality(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string factionKey)
	{
		array<string> owners = {};
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.IsAttachmentGroup() && g.m_sOwnerWeapon != ""
				&& !owners.Contains(g.m_sOwnerWeapon))
				owners.Insert(g.m_sOwnerWeapon);
		}

		foreach (string owner : owners)
		{
			ResourceName weapon = WeaponPrefabOfId(setup, owner, factionKey);
			if (weapon == ResourceName.Empty)
				continue;

			foreach (RK29_ResolvedGroup g : groups)
			{
				if (!g || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
					continue;

				// re-asked per group, because each is judged against a set that leaves its seat out
				array<string> mounted = EffectiveMountedTypes(groups, picks, setup, owner, weapon, g);
				BlockIllegalEntries(g, mounted, groups, picks, setup, owner);

				DeriveSeatTypes(g, setup);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Mark every entry of one group that cannot be taken alongside `mounted`, and name what stands
	//! in its way. Nothing is removed - the row stays on screen, greyed.
	protected static void BlockIllegalEntries(notnull RK29_ResolvedGroup g,
		notnull array<string> mounted, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner)
	{
		foreach (RK29_ResolvedEntry entry : g.m_aEntries)
		{
			if (!entry)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(entry.m_Def);
			if (!att)
				continue;
			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (!adef || adef.m_sPrefab == ResourceName.Empty)
				continue;

			bool missing;
			string type;
			if (!RK29_KitCompose.AttachmentIllegalGiven(mounted, adef.m_sPrefab, missing, type))
				continue;

			entry.m_bBlocked = true;
			entry.m_bBlockedMissing = missing;
			// an obstruction is owned by whichever group picked the offending type; a missing
			// prerequisite by whichever group could still supply it
			if (missing)
				FindOfferableTypeSource(groups, setup, owner, type,
					entry.m_sBlockedGroup, entry.m_sBlockedEntry);
			else
				FindPickedTypeSource(groups, picks, setup, owner, type,
					entry.m_sBlockedGroup, entry.m_sBlockedEntry);
			// no log: this runs on every pick change, and the menu already names the culprit
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's own rulings. Two calls: `weaponTargets` true runs before the weapon pull over the
	//! exclusions that block a WEAPON group (kit-level, so present), false runs late, after the attachment
	//! legality pass, over every other exclusion - a thing that pass blocked must not then satisfy an exclusion
	//! here. PickedCount answering zero for a blocked entry makes that true everywhere at once, and
	//! is why two exclusions pointing at each other terminate. Array order is priority.
	protected static void EnforceExclusions(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, RK29_KitComposition comp, bool weaponTargets)
	{
		if (!comp || !comp.m_aExclusions)
			return;

		foreach (RK29_Exclusion exclusion : comp.m_aExclusions)
		{
			if (!exclusion || exclusion.m_sWhen == "")
				continue;

			string whenWeapon, whenGroup, whenEntry;
			SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
			RK29_ResolvedGroup source = FindGroupOwnedBy(groups, whenWeapon, whenGroup);
			if (!source)
				continue;

			if (exclusion.m_aAllowOnly && !exclusion.m_aAllowOnly.IsEmpty())
				EnforceAllowOnly(exclusion, source, groups, picks, weaponTargets);
			else if (exclusion.m_sBlock != "")
				EnforceBlock(exclusion, source, groups, picks, weaponTargets);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void EnforceBlock(notnull RK29_Exclusion exclusion,
		notnull RK29_ResolvedGroup source, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, bool weaponTargets)
	{
		// the target decides which of the two calls this exclusion belongs to; one not in the offer
		// (a weapon-owned group before the pull) waits for the late call
		string blockWeapon, blockGroup, blockEntry;
		SplitTarget(exclusion.m_sBlock, blockWeapon, blockGroup, blockEntry);
		RK29_ResolvedGroup target = FindGroupOwnedBy(groups, blockWeapon, blockGroup);
		if (!target || target.IsWeaponGroup() != weaponTargets)
			return;

		// marked whether it fires or not: the warning is about what this choice would do
		MarkExcludes(exclusion, source, exclusion.m_sBlock);
		if (TriggerCount(exclusion, source, picks) <= exclusion.m_iOver)
			return;

		// None is withheld only when NAMED. A bare "<group>" block rules out the group's rows
		// and leaves the bare answer standing, which is what makes "force None" spellable as
		// blocking everything - and stops a blanket block from silently leaving a group with no
		// legal answer at all.
		if (blockEntry == NONE_ENTRY)
		{
			target.m_bNoneBlocked = true;
			return;
		}

		foreach (RK29_ResolvedEntry victim : target.m_aEntries)
		{
			if (victim && TargetReaches(target, victim, blockGroup, blockEntry))
				BlockByExclusion(victim, exclusion, source);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whatever is not named goes, None with it, in every list that is named.
	protected static void EnforceAllowOnly(notnull RK29_Exclusion exclusion,
		notnull RK29_ResolvedGroup source, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, bool weaponTargets)
	{
		// no MarkExcludes: the menu's note can name one thing, and this rules out several
		if (TriggerCount(exclusion, source, picks) <= exclusion.m_iOver)
			return;

		array<RK29_ResolvedGroup> held = {};
		foreach (string path : exclusion.m_aAllowOnly)
		{
			string weaponId, groupId, entryId;
			SplitTarget(path, weaponId, groupId, entryId);
			RK29_ResolvedGroup target = FindGroupOwnedBy(groups, weaponId, groupId);
			if (!target || target.IsWeaponGroup() != weaponTargets || held.Contains(target))
				continue;
			held.Insert(target);

			if (!AllowedByName(exclusion.m_aAllowOnly, groups, target, null))
				target.m_bNoneBlocked = true;

			foreach (RK29_ResolvedEntry victim : target.m_aEntries)
			{
				if (victim && !AllowedByName(exclusion.m_aAllowOnly, groups, target, victim))
					BlockByExclusion(victim, exclusion, source);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether an allow-only list names this entry of that group, a null entry asking for None.
	static bool AllowedByName(notnull array<string> allowed,
		notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_ResolvedGroup target,
		RK29_ResolvedEntry entry)
	{
		foreach (string path : allowed)
		{
			string weaponId, groupId, entryId;
			SplitTarget(path, weaponId, groupId, entryId);
			if (FindGroupOwnedBy(groups, weaponId, groupId) != target)
				continue;
			if (!entry && entryId == NONE_ENTRY)
				return true;
			if (entry && entryId != NONE_ENTRY && TargetReaches(target, entry, groupId, entryId))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! How much of what the exclusion watches the kit holds right now.
	protected static int TriggerCount(notnull RK29_Exclusion exclusion,
		notnull RK29_ResolvedGroup source, array<ref RK29_ChoicePick> picks)
	{
		string whenWeapon, whenGroup, whenEntry;
		SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);

		if (whenEntry == NONE_ENTRY)
		{
			// "the group is answering None". Asked of the same function the apply reads, so a
			// rule and the kit can never disagree about what was answered. A withheld None
			// makes the answer real, so this correctly stops firing.
			RK29_ResolvedEntry answered = ExclusiveAnswer(source, picks);
			if (!answered && source.NoneAllowed())
				return 1;
			return 0;
		}

		if (source.m_eKind == RK29_EChoiceKind.EXCLUSIVE || source.IsWeaponGroup())
		{
			// An EXCLUSIVE group is held by its answer, picked or defaulted. PickedCount is the
			// wrong question: an exclusive entry authors no default count, so with no pick yet
			// made every gun answered zero and the exclusion slept until the tile was touched. A
			// weapon group answers through ExclusiveAnswer, the same read the pull makes.
			RK29_ResolvedEntry chosen;
			if (source.IsWeaponGroup())
				chosen = ExclusiveAnswer(source, picks);
			else
				chosen = PickedEntry(source, picks);
			if (chosen && !chosen.m_bBlocked && TargetReaches(source, chosen, whenGroup, whenEntry))
				return 1;
			return 0;
		}

		int have = 0;
		foreach (RK29_ResolvedEntry candidate : source.m_aEntries)
		{
			if (candidate && TargetReaches(source, candidate, whenGroup, whenEntry))
				have += PickedCount(source, candidate, picks);
		}
		return have;
	}

	//------------------------------------------------------------------------------------------------
	//! First exclusion wins, matching the array-order priority the exclusions run under.
	protected static void MarkExcludes(notnull RK29_Exclusion exclusion,
		notnull RK29_ResolvedGroup source, string what)
	{
		string whenWeapon, whenGroup, whenEntry;
		SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
		foreach (RK29_ResolvedEntry trigger : source.m_aEntries)
		{
			if (trigger && trigger.m_sExcludes == ""
				&& TargetReaches(source, trigger, whenGroup, whenEntry))
				trigger.m_sExcludes = what;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void BlockByExclusion(notnull RK29_ResolvedEntry victim,
		notnull RK29_Exclusion exclusion, notnull RK29_ResolvedGroup source)
	{
		if (victim.m_bBlocked)
			return;

		string whenWeapon, whenGroup, whenEntry;
		SplitTarget(exclusion.m_sWhen, whenWeapon, whenGroup, whenEntry);
		victim.m_bBlocked = true;
		victim.m_bBlockedMissing = false;
		victim.m_sBlockedGroup = source.m_sId;
		victim.m_sBlockedEntry = whenEntry;
		victim.m_iBlockedOver = exclusion.m_iOver;
	}

	//------------------------------------------------------------------------------------------------
	//! The loaded-round selector each surviving totals group earns, built from its final
	//! entries. Late on purpose: a selector is a copy of its group's entries, so synthesizing it any
	//! earlier leaves a ghost row offering to chamber a round a later pass took away. Every pass that
	//! removes an entry has run by here - the two Enforce passes mark rows, they never remove them.
	//!
	//! Only a weapon-owned group can earn one: DeriveGroupLoadedSeat leaves a kit-level group at NONE
	//! (nothing to chamber into), and an EXCLUSIVE group states no total for a seated round to come
	//! out of - which is also what keeps a weapon's attachment points out. Nor does a chamber its
	//! gun's loader takes over (RK29_WeaponLoader.TakesOver), unless that loader still offers the
	//! pick (OffersLoadedPick) - its selector then never stands on an empty row (m_bNeverEmpty).
	//!
	//! Directly after its totals group, not appended: the pair shares an m_iPlace, so their array
	//! order is what the stable SortOfferByPlace preserves, and Apply emits in that same order.
	//!
	//! One selector per chamber, not per group: a later group feeding the same muzzle of the same
	//! gun (the 40mm smoke and flare pools after the explosive pool) adds its rows to the selector
	//! the first one earned, so three pools share one loaded mark, one seat order and one
	//! deduction. The selector keeps the first group's id and place; the lint holds every pool a
	//! gun owns to one entry-id space, which is what lets a row be found by id alone.
	protected static void OfferLoadedSelectors(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_KitSetup setup)
	{
		for (int i = 0; i < groups.Count(); i++)
		{
			RK29_ResolvedGroup g = groups[i];
			if (!g || g.m_bLoaded || g.m_eLoadedSeat == RK29_ELoadedSeat.NONE
				|| g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
				continue;

			RK29_WeaponLoader loader = LoaderOf(setup, g.m_sOwnerWeapon);
			bool loaderOwned = loader && loader.TakesOver(g.m_eLoadedSeat);
			g.m_bOffersLoadOrder = loaderOwned && loader.OffersLoadOrder(g.m_eLoadedSeat);
			if (loaderOwned && !loader.OffersLoadedPick(g.m_eLoadedSeat))
				continue;

			RK29_ResolvedGroup shared = FindLoadedSelector(groups, g.m_sOwnerWeapon, g.m_eLoadedSeat);
			if (shared)
			{
				AppendSelectorEntries(shared, g);
				continue;
			}

			// null when nothing is left to chamber - the group itself then goes to DropEmptyGroups
			RK29_ResolvedGroup loaded = SynthesizeLoadedGroup(g);
			if (!loaded || FindGroup(groups, loaded.m_sId))
				continue;
			loaded.m_bNeverEmpty = loaderOwned;

			// InsertAt's contract wants an index below Count(), so the last group appends instead
			if (i + 1 < groups.Count())
				groups.InsertAt(loaded, i + 1);
			else
				groups.Insert(loaded);

			// over the selector just inserted, which is no candidate of its own
			i++;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Drops the entries of an attachment group the given weapon cannot mount or a fit rule keeps
	//! off it. Returns FALSE when the group is left with no entry - the caller then skips it
	//! entirely.
	protected static bool PruneUnmountable(notnull RK29_ResolvedGroup group,
		ResourceName weaponPrefab, string factionKey, notnull RK29_KitSetup setup,
		notnull array<string> withheld)
	{
		if (weaponPrefab == ResourceName.Empty)
			return true;

		// Ammo is a capability too: a variant resolves against the owning weapon's well, so a well
		// without it means the gun cannot be issued that entry - a prune, not an emit-time config
		// error. Gated on the variant, not on the group being an ammo group: ammo groups resolve to
		// plain ITEM like any other, and the variant is what needs a well to mean anything.
		if (!PruneMissingVariants(group, weaponPrefab, factionKey, setup))
			return false;

		if (!group.IsAttachmentGroup())
			return true;

		RK29_FitRuleIndex fitRules = setup.FitRules();
		for (int i = group.m_aEntries.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedEntry entry = group.m_aEntries[i];
			if (!entry)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(entry.m_Def);
			if (!att)
				continue;

			RK29_AttachmentDef adef = setup.FindAttachmentDef(att.m_sAttachment);
			if (adef && adef.m_sPrefab != ResourceName.Empty
				&& !RK29_KitCompose.WeaponRejectsAttachment(weaponPrefab, adef.m_sPrefab))
			{
				string fitRule = fitRules.RefusingRule(adef, group.m_sOwnerWeapon,
					group.m_sOwnerVersionOf);
				if (fitRule == "")
					continue;
				if (entry.m_bDefault)
				{
					group.m_sFitRefusedStart = entry.m_sId;
					group.m_sFitRule = fitRule;
				}
			}

			// RemoveOrdered, not Remove: Remove swap-drops the last entry into the hole, and entry
			// order is the row order the player reads
			group.m_aEntries.RemoveOrdered(i);
		}

		if (group.m_sFitRefusedStart != "" && ShedStartFits(group, weaponPrefab, setup))
			InheritShedDefault(group);

		// the seat this group speaks for is the seat its survivors fill
		DeriveSeatTypes(group, setup);
		OfferStandardPart(group, weaponPrefab, setup, withheld);

		return !group.m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected static void NoteShedStart(notnull RK29_ResolvedGroup g, notnull RK29_ChoiceEntryBase e)
	{
		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e);
		if (att && att.m_sAttachment != "")
			g.m_aShedStarts.Insert(att.m_sAttachment);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ShedStartFits(notnull RK29_ResolvedGroup group, ResourceName weaponPrefab,
		notnull RK29_KitSetup setup)
	{
		foreach (string attachmentId : group.m_aShedStarts)
		{
			RK29_AttachmentDef def = setup.FindAttachmentDef(attachmentId);
			if (def && RK29_KitCompose.PrefabReadable(def.m_sPrefab)
				&& !RK29_KitCompose.WeaponRejectsAttachment(weaponPrefab, def.m_sPrefab)
				&& setup.FitRules().RefusingRule(def, group.m_sOwnerWeapon, group.m_sOwnerVersionOf) == "")
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainOfLostFitStarts(notnull array<ref RK29_ResolvedGroup> groups)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sFitRefusedStart == "" || HasFlaggedDefault(g) || g.NamedStart() != "")
				continue;

			ComplainOnce(string.Format("[RK29] config ERROR - fit rule '%1' takes start '%2' off gun"
				+ " '%3', and list '%4' has no other start that fits it - flag one with m_bDefault",
				g.m_sFitRule, g.m_sFitRefusedStart, g.m_sOwnerWeapon, g.m_sId), LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A seat the gun comes with filled starts on that part and has no None: None would strip it,
	//! and a muzzle without its flash hider is not something anyone means to pick. Not when a tag
	//! or a fit rule keeps that part off the gun.
	protected static void OfferStandardPart(notnull RK29_ResolvedGroup group,
		ResourceName weaponPrefab, notnull RK29_KitSetup setup, notnull array<string> withheld)
	{
		ResourceName part = RK29_KitCompose.StandardPartFor(weaponPrefab, group.m_aSeatTypes);
		if (part == ResourceName.Empty || IsPartWithheld(setup, group, part, withheld)
			|| IsPartRefused(setup, group.m_sOwnerWeapon, group.m_sOwnerVersionOf, part))
			return;

		group.m_bAllowEmpty = false;

		RK29_ResolvedEntry standard;
		foreach (RK29_ResolvedEntry e : group.m_aEntries)
		{
			if (!e)
				continue;
			RK29_AttachmentDef def = AttachmentDefOf(setup, e);
			if (def && RK29_KitCompose.SamePrefab(def.m_sPrefab, part))
				standard = e;
		}

		if (!standard)
		{
			RK29_EntryAttachment made = new RK29_EntryAttachment();
			made.m_sId = STANDARD_ENTRY;
			made.m_sAttachment = setup.StandardPartId(part);
			standard = ResolveEntry(made);
			group.m_aEntries.InsertAt(standard, 0);
			DeriveSeatTypes(group, setup);
		}

		if (!HasFlaggedDefault(group))
			standard.m_bDefault = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Ammo entries this weapon has no magazine for. An ammo group is shared across weapons whose
	//! wells differ (br_ammo spans the M14 and the SVD), so a row added to one is a bet that every
	//! well behind it has that variant; losing the bet would be a config error on every kit build.
	//! Entries carrying an explicit prefab or alias are left alone.
	protected static bool PruneMissingVariants(notnull RK29_ResolvedGroup group,
		ResourceName weaponPrefab, string factionKey, notnull RK29_KitSetup setup)
	{
		array<string> wells = RK29_KitCompose.WellsOf(weaponPrefab);
		if (!wells || wells.IsEmpty())
			return !group.m_aEntries.IsEmpty();

		for (int i = group.m_aEntries.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedEntry entry = group.m_aEntries[i];
			if (!entry)
				continue;
			RK29_EntryItem item = RK29_EntryItem.Cast(entry.m_Def);
			if (!item || item.m_sVariant == "")
				continue;
			if (setup.FindMagVariant(wells, item.m_sVariant, factionKey, weaponPrefab)
				!= ResourceName.Empty)
				continue;

			group.m_aEntries.RemoveOrdered(i);
		}

		return !group.m_aEntries.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! The suffix is stated here only - the selector's id, asked through LoadedIdOf. Never used to
	//! find a selector: LoadedSiblingOf goes by chamber.
	static const string LOADED_SUFFIX = "_loaded";

	//! Reserved entry id addressing a group's None answer from an exclusion - "<group>/none". No
	//! resolved entry ever carries it: None is not a row in m_aEntries, so a block against it sets
	//! RK29_ResolvedGroup.m_bNoneBlocked instead. Note the near-miss spelling: "optics_none" is a
	//! GROUP id (an entry-less placeholder substituted in to deny a seat), one character of
	//! punctuation from "optics/none", which is this. The lint refuses the id on a group that
	//! allows no None, so a typo cannot read as a working rule.
	static const string NONE_ENTRY = "none";

	//! The word in RK29_KitSetup.m_aSectionOrder that stands for the gun tiles.
	static const string GUN_SECTIONS = "guns";

	//! Added to the place of what sits above the guns: past RK29_MenuTileColumn.WEAPON_BAND.
	protected static const int ABOVE_GUNS = -100;

	//! Entry id of a gun's own part where its list does not name that part itself.
	static const string STANDARD_ENTRY = "standard";

	//! Item type of an attachment carried loose because its group answered None (m_bCarryWhenUnfitted).
	static const string STOWED_TYPE = "heavy_tools";

	//------------------------------------------------------------------------------------------------
	protected static string LoadedIdOf(string groupId)
	{
		return groupId + LOADED_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! The suffix is stated here only - the id a weapon's inline ammo group is addressed by when it
	//! authors none of its own. RK29_KitLint reads this constant rather than spelling it again.
	static const string AMMO_SUFFIX = "_ammo";

	//------------------------------------------------------------------------------------------------
	static string AmmoIdOf(string weaponId)
	{
		return weaponId + AMMO_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! The variant pick a set synthesizes is addressed by the set's id; its own groups carry the ids
	//! their author wrote, and only an unnamed one falls back to "<set>_items". Stated here only;
	//! the lint and the menu ask these.
	static const string GEAR_SET_VARIANT_SUFFIX = "_variant";
	static const string GEAR_SET_ITEMS_SUFFIX = "_items";

	//------------------------------------------------------------------------------------------------
	static string GearSetVariantIdOf(string setId)
	{
		return setId + GEAR_SET_VARIANT_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! The id one element of a set's group list is offered under: the catalog id a reference names,
	//! else the authored id, else the fallback.
	static string GearSetGroupIdOf(string setId, notnull RK29_ItemGroup authored)
	{
		string refId = authored.RefId();
		if (refId != "")
			return refId;
		if (authored.m_sId != "")
			return authored.m_sId;
		return setId + GEAR_SET_ITEMS_SUFFIX;
	}

	//------------------------------------------------------------------------------------------------
	//! Appends the ids of every group a set brings, read off the definition rather than the offer:
	//! a group the picked variant took away is not offered, and its pick must still go.
	//! Without the variant id it names only what a variant governs, which is what a variant switch
	//! clears.
	static void GearSetGroupIdsOf(notnull RK29_EntryGearSet gearSet, notnull array<string> outIds,
		bool withVariant = true)
	{
		if (gearSet.m_sId == "")
			return;

		if (withVariant)
			outIds.Insert(GearSetVariantIdOf(gearSet.m_sId));

		if (!gearSet.m_aGroups)
			return;

		foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
		{
			if (!authored)
				continue;
			string id = GearSetGroupIdOf(gearSet.m_sId, authored);
			if (!outIds.Contains(id))
				outIds.Insert(id);
		}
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

	//------------------------------------------------------------------------------------------------
	//! Null when the offer carries no selector for this group - its counts are then plain spares,
	//! or, where the gun's loader takes over the chamber, totals that loader fills the gun from.
	//! By chamber, not by name: the selector over a gun's muzzle is shared by every counted group
	//! feeding it, and only the first of them gave it its id.
	static RK29_ResolvedGroup LoadedSiblingOf(notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_ResolvedGroup g)
	{
		if (g.m_bLoaded || g.m_eKind == RK29_EChoiceKind.EXCLUSIVE
			|| g.m_eLoadedSeat == RK29_ELoadedSeat.NONE)
			return null;
		return FindLoadedSelector(groups, g.m_sOwnerWeapon, g.m_eLoadedSeat);
	}

	//------------------------------------------------------------------------------------------------
	//! The synthesized selector standing over one gun's muzzle, or null. The pair (owner, seat) is
	//! the chamber's identity; a rifle with a launcher has two.
	protected static RK29_ResolvedGroup FindLoadedSelector(notnull array<ref RK29_ResolvedGroup> groups,
		string owner, RK29_ELoadedSeat seat)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.m_bLoaded && g.m_sOwnerWeapon == owner && g.m_eLoadedSeat == seat)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The gun's own loader, or null for the standard loading steps (and for an ownerless group).
	protected static RK29_WeaponLoader LoaderOf(notnull RK29_KitSetup setup, string weaponId)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(weaponId);
		if (!def)
			return null;
		return def.m_Loader;
	}

	//------------------------------------------------------------------------------------------------
	//! One loader order per chamber: a second pool feeding it would load it twice, the last Seat winning.
	protected static bool HasLoaderOrder(notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags,
		int slot, bool underbarrel)
	{
		array<ref RK29_LoadedPick> forSlot = loadedMags.Get(slot);
		if (!forSlot)
			return false;
		foreach (RK29_LoadedPick pick : forSlot)
		{
			if (pick && pick.m_Loader && pick.m_bUnderbarrel == underbarrel)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! round = the prefab of the row loaded, for a Seat that reads its type; empty on a zero order.
	protected static RK29_LoadedPick AddLoaderOrder(notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags,
		int slot, notnull RK29_WeaponLoader loader, int rounds, bool underbarrel, ResourceName round)
	{
		RK29_LoadedPick order = new RK29_LoadedPick();
		order.m_Loader = loader;
		order.m_iRounds = rounds;
		order.m_bUnderbarrel = underbarrel;
		order.m_sPrefab = round;

		array<ref RK29_LoadedPick> forSlot = loadedMags.Get(slot);
		if (!forSlot)
		{
			forSlot = {};
			loadedMags.Set(slot, forSlot);
		}
		forSlot.Insert(order);
		return order;
	}

	//------------------------------------------------------------------------------------------------
	//! The one place this is decided - the menu's badge and the HUD's magnified tally both ask here.
	//! The catalog's m_bMagnified read through the point's exemption: an exempt point answers no
	//! whatever it wears.
	static bool IsMagnifiedEntry(notnull RK29_KitSetup setup, notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		if (g.m_bMagnifiedExempt)
			return false;

		RK29_AttachmentDef def = AttachmentDefOf(setup, e);
		if (!def)
			return false;
		return def.m_bMagnified;
	}

	//------------------------------------------------------------------------------------------------
	//! How many magnified optics a kit seats under these picks - a count, not a flag. Null picks
	//! are answered by the offered groups' defaults. Counted per weapon SLOT, not per group:
	//! several groups can offer glass for one seat, and OR-ing them onto the seat stops one rail
	//! counting twice. Whether a seat's glass counts is IsMagnifiedEntry's answer and only its.
	//!
	//! Pure but for the tags - cls and setup are loaded config, the picks are the caller's, and
	//! nothing body-side is read - which is what lets both callers cache the answer.
	//!
	//! The one runtime state BuildOffer reads is the kit tags, and a tag switch empties both caches
	//! (ForgetOffers, RK29_KitManager.OnTagsChanged). DO NOT make it read anything else at runtime -
	//! a live entity, a game mode setting: nothing else clears them, and a cache that lies is caught
	//! only by the verification sweep, and by nothing once it is off.
	//!
	//! outOffered says whether the class offered anything to count at all, and EVERY caller that
	//! keeps the answer must gate on it. False marks a nothing-to-count zero - no class, no setup,
	//! or an empty offer - which no cache may keep: an empty offer is also what a class whose
	//! composition failed to LOAD answers with, and RK29_KitCompose.LoadComposition caches
	//! successes only, so every other reader of that class retries and would see a later success
	//! while a frozen zero outlived the failure. True with a zero count is the honest "this kit
	//! seats no magnified glass" and is kept like any other answer.
	static int MagnifiedCount(RK29_ClassSetup cls, RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks, out bool outOffered)
	{
		outOffered = false;
		if (!cls || !setup)
			return 0;

		array<ref RK29_ResolvedGroup> offer = {};
		BuildOffer(cls, setup, picks, offer);
		if (offer.IsEmpty())
			return 0;

		outOffered = true;

		// an optics group names its owner by weapon id and a seat is a body slot, so both go
		// through one walk
		map<string, int> groupSlots = new map<string, int>();
		map<string, int> weaponIdSlots = new map<string, int>();
		BuildWeaponSlotMap(offer, picks, setup, cls.m_sSideFactionKey, groupSlots, weaponIdSlots);

		array<int> magnifiedSlots = {};
		foreach (RK29_ResolvedGroup g : offer)
		{
			if (!g || !g.m_bIsOpticsPoint)
				continue;

			int slot;
			if (!CoveredSlotOf(g, weaponIdSlots, slot))
				continue;
			if (magnifiedSlots.Contains(slot))
				continue;

			// the apply's read: a pick naming a blocked glass seats the default, not that glass
			RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
			if (!chosen)
				continue;

			if (IsMagnifiedEntry(setup, g, chosen))
				magnifiedSlots.Insert(slot);
		}

		return magnifiedSlots.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! MagnifiedCount at the authored defaults, cached per kit for the session - s_mStandardMagnified
	//! states why only this one is cached here. The answer for every player who never opened the
	//! picker, which is most of them on the first pass of a briefing.
	static int StandardMagnifiedCount(RK29_ClassSetup cls, RK29_KitSetup setup, out bool outOffered)
	{
		outOffered = false;
		if (!cls || !setup)
			return 0;

		int known;
		if (s_mStandardMagnified.Find(cls.m_sKitName, known))
		{
			// only an offered answer is ever cached, so a hit is one by construction
			outOffered = true;
			return known;
		}

		bool offered;
		int standard = MagnifiedCount(cls, setup, null, offered);
		outOffered = offered;
		if (offered)
			s_mStandardMagnified.Set(cls.m_sKitName, standard);

		return standard;
	}

	//------------------------------------------------------------------------------------------------
	//! The defaults re-derived with the cache bypassed, for the count sweep's verification pass.
	//! outCached is what the entry held, -1 where it held nothing; the entry is repaired to the
	//! fresh answer before this returns, so a poisoned kit heals on the very sweep that reports
	//! it. Says nothing itself - the caller is the half that knows which player this was asked
	//! for.
	static int VerifyStandardMagnified(RK29_ClassSetup cls, RK29_KitSetup setup, out int outCached,
		out bool outOffered)
	{
		outCached = -1;
		outOffered = false;
		if (!cls || !setup)
			return 0;

		int known;
		if (s_mStandardMagnified.Find(cls.m_sKitName, known))
			outCached = known;

		bool offered;
		int fresh = MagnifiedCount(cls, setup, null, offered);
		outOffered = offered;
		if (offered)
			s_mStandardMagnified.Set(cls.m_sKitName, fresh);

		return fresh;
	}

	//------------------------------------------------------------------------------------------------
	//! Which body slot an optics group speaks for; false when it speaks for nothing. An ownerless
	//! group means slot 0, an owner that claimed no slot covers nothing, and the irons-only
	//! guarantee and the magnified tally must run on this one reading.
	static bool CoveredSlotOf(notnull RK29_ResolvedGroup g, notnull map<string, int> weaponIdSlots,
		out int slot)
	{
		slot = 0;
		if (g.m_sOwnerWeapon == "")
			return true;

		int ownerSlot;
		if (!weaponIdSlots.Find(g.m_sOwnerWeapon, ownerSlot))
			return false;

		slot = ownerSlot;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! By payload id first, entry id only where the payload names nothing: reading the entry id
	//! alone misses an entry authoring an explicit m_sId, and an undefined scope reads as
	//! unmagnified. Null for an entry that is not an attachment.
	static RK29_AttachmentDef AttachmentDefOf(notnull RK29_KitSetup setup, notnull RK29_ResolvedEntry e)
	{
		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e.m_Def);
		if (!att)
			return null;

		if (att.m_sAttachment != "")
			return setup.FindAttachmentDef(att.m_sAttachment);
		return setup.FindAttachmentDef(e.m_sId);
	}

	//------------------------------------------------------------------------------------------------
	protected static ResourceName GarmentPrefabOf(notnull RK29_KitSetup setup, notnull RK29_EntryGarment garment)
	{
		RK29_GarmentDef def = setup.FindGarmentDef(garment.m_sGarment);
		if (!def)
			return ResourceName.Empty;

		return def.m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	protected static ref array<string> s_aComplained = {};

	//------------------------------------------------------------------------------------------------
	//! Printed once a session: BuildOffer runs on every pick the menu takes. The message is the key,
	//! so include whatever distinguishes one instance of a fault from another.
	protected static void ComplainOnce(string message, LogLevel level)
	{
		if (s_aComplained.Contains(message))
			return;

		s_aComplained.Insert(message);
		Print(message, level);
	}

	//------------------------------------------------------------------------------------------------
	//! The complaint ledger and the cached offers. Called at every world start beside
	//! RK29_KitCompose.ClearCaches, so a config fixed between sessions is read afresh.
	static void ClearSessionState()
	{
		s_aComplained.Clear();
		ForgetOffers();
	}

	//------------------------------------------------------------------------------------------------
	//! Every cached answer an offer build gave. A tag switch calls this: it changes what each kit
	//! offers.
	static void ForgetOffers()
	{
		s_mExpandedWires.Clear();
		s_mStandardWires.Clear();
		s_mStandardMagnified.Clear();
	}

	//------------------------------------------------------------------------------------------------
	static RK29_ResolvedGroup FindGroup(notnull array<ref RK29_ResolvedGroup> groups, string id)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.m_sId == id)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! One authored entry copied for `g`, or null where it never makes the copy: wrong faction, parked,
	//! a twin of an id already copied, a prefab this session does not load, or a tag that is off. The
	//! one copy rule for a group's own rows, its includes and a gear set's variants; first wins, and
	//! the twin is usually not a typo - bare-brace arrays in a child conf merge with the parent's, so
	//! restating an entry to "override" it appends a second copy. `outShedDefault` says the entry
	//! left out was the group's default.
	protected static RK29_ResolvedEntry ResolveEntryFor(notnull RK29_ResolvedGroup g,
		RK29_ChoiceEntryBase e, string ownerWeapon, string factionKey, notnull RK29_KitSetup setup,
		notnull array<string> withheld, out bool outShedDefault)
	{
		outShedDefault = false;
		if (!e || !EntryServesFaction(e, factionKey) || IsEntryParked(e))
			return null;

		string ownId = EntryIdOf(e);
		if (ownId != "" && g.FindEntry(ownId))
			return null;

		// after the twin test: a twin was never going to be offered, so it sheds nothing
		if (IsEntryLeftOut(e, g, ownerWeapon, factionKey, setup, withheld))
		{
			g.m_bShed = true;
			outShedDefault = e.m_bDefault;
			return null;
		}

		return ResolveEntry(e);
	}

	//------------------------------------------------------------------------------------------------
	//! Catalog group -> runtime view: entries copied, so the numbers become adjustable. Wrong-faction,
	//! parked and unloaded entries never make the copy, so nothing downstream can know they were
	//! authored.
	protected static RK29_ResolvedGroup ResolveGroup(notnull RK29_ChoiceGroup def, string ownerWeapon,
		string factionKey, notnull RK29_KitSetup setup, notnull array<string> withheld)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = def.m_sId;
		g.m_sDisplayName = def.m_sDisplayName;
		if (g.m_sDisplayName == "")
			g.m_sDisplayName = def.m_sId;
		g.m_sOwnerWeapon = ownerWeapon;
		g.m_sOwnerVersionOf = WeaponVersionOf(setup, ownerWeapon);
		g.m_sOwnerType = WeaponTypeOf(setup, ownerWeapon);
		g.m_iPlace = PlaceOf(setup, def.m_sId);
		g.m_eSort = def.m_eSort;

		CopyGroupShape(def, g);
		if (def.m_aDefaultList)
			g.m_aDefaultList.Copy(def.m_aDefaultList);

		bool shedDefault = false;
		bool startsOnNone = false;
		if (def.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
			{
				RK29_EntryNone noneEntry = RK29_EntryNone.Cast(e);
				if (noneEntry)
				{
					if (OffersNone(g, noneEntry, factionKey))
					{
						g.m_bAllowEmpty = true;
						if (noneEntry.m_bDefault && !HasFlaggedDefault(g))
							startsOnNone = true;
					}
					continue;
				}

				bool shed;
				RK29_ResolvedEntry copy = ResolveEntryFor(g, e, ownerWeapon, factionKey, setup,
					withheld, shed);
				if (shed)
				{
					shedDefault = true;
					NoteShedStart(g, e);
				}
				if (copy)
					g.m_aEntries.Insert(copy);
			}
		}

		if (MergeIncludedGroups(def, g, factionKey, setup, withheld))
			shedDefault = true;

		PutDonorsLast(g);

		// after donors, so the flag does not land on a donor row
		if (startsOnNone)
			ClearFlaggedDefaults(g);
		else if (shedDefault)
			InheritShedDefault(g);

		// last: the seat is read off the entries the includes have only just finished contributing
		DeriveSeatTypes(g, setup);
		DeriveGroupLoadedSeat(g, setup, factionKey);

		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! The one place the authored group class is read; the type it establishes is what every
	//! consumer downstream reads instead of guessing from the entries. The fallthrough is a bare
	//! RK29_ChoiceGroup, left at the inert reading (EXCLUSIVE, no budget, no seat) - unauthorable
	//! now that every list that holds groups is typed to a concrete subclass.
	protected static void CopyGroupShape(notnull RK29_ChoiceGroup def, notnull RK29_ResolvedGroup g)
	{
		RK29_ItemGroup itemDef = RK29_ItemGroup.Cast(def);
		RK29_AttachmentGroup attDef = RK29_AttachmentGroup.Cast(def);
		if (itemDef)
		{
			g.m_eGroupType = RK29_EGroupType.ITEM;

			// a clothing group is an item group and casts as one, so take the narrower reading first
			RK29_ClothingGroup wornDef = RK29_ClothingGroup.Cast(def);
			if (wornDef)
			{
				g.m_eGroupType = RK29_EGroupType.CLOTHING;
				g.m_sWornSlot = wornDef.m_sSlot;
			}
			// likewise a garment-attachment group; a sibling of the clothing class, never both
			RK29_GarmentAttachmentGroup onDef = RK29_GarmentAttachmentGroup.Cast(def);
			if (onDef)
			{
				g.m_eGroupType = RK29_EGroupType.GARMENT_ATTACHMENT;
				g.m_sGarmentSlot = onDef.m_sGarmentSlot;
				g.m_sSlotOnGarment = onDef.m_sSlot;
				g.m_bSignpostInLoadout = onDef.m_bSignpostInLoadout;
			}
			g.m_eKind = itemDef.m_eKind;
			g.m_iBudget = itemDef.m_iBudget;
			g.m_iBudgetMin = itemDef.m_iBudgetMin;
			ClampBudgetMin(g);
			// the seat is not copied - DeriveGroupLoadedSeat derives it once the entries are known
			return;
		}

		if (attDef)
		{
			g.m_eGroupType = RK29_EGroupType.ATTACHMENT;
			g.m_bIsOpticsPoint = attDef.m_bIsOpticsPoint;
			g.m_bCarryWhenUnfitted = attDef.m_bCarryWhenUnfitted;
			g.m_bMagnifiedExempt = attDef.m_bMagnifiedExempt;
			return;
		}

		if (RK29_FacePaintGroup.Cast(def))
		{
			g.m_eGroupType = RK29_EGroupType.FACE_PAINT;
			return;
		}

		// EXCLUSIVE with no None - the zero values - so the type is all a gear set group copies
		if (RK29_GearSetGroup.Cast(def))
		{
			g.m_eGroupType = RK29_EGroupType.GEAR_SET;
			return;
		}

		// EXCLUSIVE is already the zero value of m_eKind, so the type is all a weapon group copies
		if (RK29_WeaponGroup.Cast(def))
			g.m_eGroupType = RK29_EGroupType.WEAPON;
	}

	//------------------------------------------------------------------------------------------------
	//! Included catalog groups contribute their entries, and what they start on, after this group's
	//! own, each through ResolveEntryFor, so the first duplicate id wins. One level only - an include
	//! that itself includes is skipped with a complaint. True when an entry flagged as the default
	//! was left out - see ResolveGroup.
	protected static bool MergeIncludedGroups(notnull RK29_ChoiceGroup def,
		notnull RK29_ResolvedGroup g, string factionKey, notnull RK29_KitSetup setup,
		notnull array<string> withheld)
	{
		bool shedDefault = false;
		if (!def.m_aIncludeGroups)
			return shedDefault;

		foreach (string includeId : def.m_aIncludeGroups)
		{
			RK29_ChoiceGroup inc = setup.FindChoiceGroup(includeId);
			if (!inc)
			{
				ComplainOnce(string.Format("[RK29] config ERROR - include group '%1' of '%2'"
					+ " is not in any catalog", includeId, def.m_sId), LogLevel.ERROR);
				continue;
			}
			if (IsParked(inc))
				continue;
			if (inc.m_aIncludeGroups && !inc.m_aIncludeGroups.IsEmpty())
			{
				ComplainOnce(string.Format("[RK29] config ERROR - include group '%1' has"
					+ " includes of its own - nested includes are not resolved",
					includeId), LogLevel.ERROR);
				continue;
			}
			if (!inc.m_aEntries)
				continue;

			g.m_aIncludedGroups.Insert(inc.m_sId);
			if (inc.m_aDefaultList)
			{
				foreach (string startId : inc.m_aDefaultList)
				{
					if (startId != NONE_ENTRY)
						g.m_aDefaultList.Insert(startId);
				}
			}

			// its own copy loop, not a recursive ResolveGroup, with each row through ResolveEntryFor
			foreach (RK29_ChoiceEntryBase incEntry : inc.m_aEntries)
			{
				if (RK29_EntryNone.Cast(incEntry))
					continue;

				bool shed;
				RK29_ResolvedEntry merged = ResolveEntryFor(g, incEntry, g.m_sOwnerWeapon, factionKey,
					setup, withheld, shed);
				if (shed)
				{
					shedDefault = true;
					NoteShedStart(g, incEntry);
				}
				if (!merged)
					continue;
				merged.m_sFromGroup = inc.m_sId;
				g.m_aEntries.Insert(merged);
			}
		}
		return shedDefault;
	}

	//------------------------------------------------------------------------------------------------
	//! A group's derived seat - the union of the mount types its entries' prefabs declare. Called at
	//! the three points the entry list is settled: end of ResolveGroup (includes contributed), end
	//! of PruneUnmountable (a group speaks for the seat its survivors fill), and after
	//! BlockIllegalEntries. Never per query.
	//!
	//! Non-attachment groups keep an empty list, which is what lets SharesSeatWith be asked of any
	//! pair of groups.
	protected static void DeriveSeatTypes(notnull RK29_ResolvedGroup g, notnull RK29_KitSetup setup)
	{
		g.m_aSeatTypes.Clear();
		if (!g.IsAttachmentGroup())
			return;

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e.m_Def);
			if (!att)
				continue;

			RK29_AttachmentDef def = setup.FindAttachmentDef(att.m_sAttachment);
			if (!def || def.m_sPrefab == ResourceName.Empty)
				continue;

			// the cached array, read and never written - see AttachTypesOf
			array<string> types = RK29_KitCompose.AttachTypesOf(def.m_sPrefab);
			foreach (string t : types)
			{
				if (!g.m_aSeatTypes.Contains(t))
					g.m_aSeatTypes.Insert(t);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The round the weapon starts with, as an EXCLUSIVE group over the ammo group's entries. no
	//! counts of its own - the kit's stated total includes the loaded one, so ApplyItemGroup deducts
	//! the seated magazine from the ammo group. Null when the ammo group offers no items. The mark
	//! is never stored against a row - SeatedLoadedEntry derives which row wears it - so a pick here
	//! is a preference, not the answer. Reads the resolved ammo group, so it needs no faction or
	//! parked filtering of its own.
	protected static RK29_ResolvedGroup SynthesizeLoadedGroup(notnull RK29_ResolvedGroup ammoGroup)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = LoadedIdOf(ammoGroup.m_sId);
		g.m_sDisplayName = "Loaded magazine";
		g.m_eKind = RK29_EChoiceKind.EXCLUSIVE;
		// no authored group behind this one, so the type is stated rather than copied
		g.m_eGroupType = RK29_EGroupType.ITEM;
		g.m_bLoaded = true;
		// the destination travels with the selector: an underbarrel group's selector seats there
		g.m_eLoadedSeat = ammoGroup.m_eLoadedSeat;
		g.m_sOwnerWeapon = ammoGroup.m_sOwnerWeapon;
		g.m_sOwnerVersionOf = ammoGroup.m_sOwnerVersionOf;
		g.m_sOwnerType = ammoGroup.m_sOwnerType;
		// same place as the group it spends from, so the stable sort keeps it directly after it
		g.m_iPlace = ammoGroup.m_iPlace;

		AppendSelectorEntries(g, ammoGroup);

		if (g.m_aEntries.IsEmpty())
			return null;
		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! One ammo group's rows into a selector - the group's own at synthesis, and every later group
	//! on the same chamber's after it. A row already offered by id is not offered twice: the lint
	//! forbids that case, so this is the runtime's half of the same contract.
	protected static void AppendSelectorEntries(notnull RK29_ResolvedGroup loaded,
		notnull RK29_ResolvedGroup ammoGroup)
	{
		foreach (RK29_ResolvedEntry src : ammoGroup.m_aEntries)
		{
			if (!src || !RK29_EntryItem.Cast(src.m_Def) || loaded.FindEntry(src.m_sId))
				continue;

			// the payload only: the numbers stay with the ammo group this spends from. The block
			// travels: a round an exclusion took away cannot be offered as the one in the chamber
			RK29_ResolvedEntry e = new RK29_ResolvedEntry();
			e.m_sId = src.m_sId;
			e.m_bDefault = src.m_bDefault;
			e.m_Def = src.m_Def;
			e.m_bBlocked = src.m_bBlocked;
			e.m_bBlockedMissing = src.m_bBlockedMissing;
			e.m_sBlockedGroup = src.m_sBlockedGroup;
			e.m_sBlockedEntry = src.m_sBlockedEntry;
			e.m_iBlockedOver = src.m_iBlockedOver;
			e.m_iMin = 0;
			e.m_iDefault = 0;
			// -1, not 0: these numbers are inert here, and 0 now means zero
			e.m_iMax = -1;
			loaded.m_aEntries.Insert(e);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_ResolvedEntry ResolveEntry(notnull RK29_ChoiceEntryBase def)
	{
		RK29_ResolvedEntry e = new RK29_ResolvedEntry();
		e.m_sId = EntryIdOf(def);
		e.m_bDefault = def.m_bDefault;
		e.m_Def = def;

		RK29_EntryItem item = RK29_EntryItem.Cast(def);
		if (item)
		{
			e.m_iMin = item.m_iMin;
			e.m_iDefault = item.m_iDefault;
			e.m_iMax = item.m_iMax;
			e.m_iCost = item.m_iCost;
			if (e.m_iCost < 1)
				e.m_iCost = 1;
		}
		return e;
	}

	//------------------------------------------------------------------------------------------------
	//! An empty list is "everybody", not "nobody". A list rather than one key because factions
	//! overlap: a rifle two factions field is one entry naming both, not a copy per faction.
	static bool EntryServesFaction(notnull RK29_ChoiceEntryBase e, string factionKey)
	{
		if (!e.m_aFactionKeys || e.m_aFactionKeys.IsEmpty())
			return true;

		return e.m_aFactionKeys.Contains(factionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether two entries could ever reach the same class - what separates a genuine duplicate id
	//! from a faction pair (sniper_ammo states "ball" twice, once per faction). Either list empty
	//! answers to everyone and so overlaps with anything.
	static bool FactionsOverlap(notnull RK29_ChoiceEntryBase a, notnull RK29_ChoiceEntryBase b)
	{
		if (!a.m_aFactionKeys || a.m_aFactionKeys.IsEmpty())
			return true;
		if (!b.m_aFactionKeys || b.m_aFactionKeys.IsEmpty())
			return true;

		foreach (string key : a.m_aFactionKeys)
		{
			if (b.m_aFactionKeys.Contains(key))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Does this group seat a round, and in which muzzle - asked of the weapon and the rounds rather
	//! than authored. A group chambers if any of its rounds does. Only a weapon-owned group can
	//! chamber anything; a kit-level group stays at NONE.
	protected static void DeriveGroupLoadedSeat(notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, string factionKey)
	{
		g.m_eLoadedSeat = RK29_ELoadedSeat.NONE;
		if (g.m_sOwnerWeapon == "" || g.m_eGroupType != RK29_EGroupType.ITEM)
			return;

		ResourceName weapon = WeaponPrefabOfId(setup, g.m_sOwnerWeapon, factionKey);
		if (weapon == ResourceName.Empty)
			return;

		RK29_WeaponDef ownerDef = setup.FindWeaponDef(g.m_sOwnerWeapon);
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryItem item = RK29_EntryItem.Cast(e.m_Def);
			if (!item)
				continue;

			ResourceName round = ResolveItemPrefabFor(item, weapon, ownerDef, factionKey, setup);
			RK29_ELoadedSeat seat = RK29_KitCompose.DeriveLoadedSeat(weapon, round);
			if (seat != RK29_ELoadedSeat.NONE)
			{
				g.m_eLoadedSeat = seat;
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Where a group sits among the sections: 0 right under the guns, which is also where a group
	//! the list does not name goes. Positive sinks, negative is above the guns.
	protected static int PlaceOf(notnull RK29_KitSetup setup, string groupId)
	{
		if (!setup.m_aSectionOrder)
			return 0;

		int at = setup.m_aSectionOrder.Find(groupId);
		if (at < 0)
			return 0;

		int place = at - setup.m_aSectionOrder.Find(GUN_SECTIONS);
		if (place < 0)
			place += ABOVE_GUNS;
		return place;
	}

	//------------------------------------------------------------------------------------------------
	//! The only place m_iPlace is honoured for the offer. Stable by construction (a group moves only
	//! past a strictly greater place): a synthesized "<id>_loaded" selector sits directly after its
	//! ammo group, and an unstable sort would part them.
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
	//! Donor rows after the others, both keeping the order they arrived in. The one place that rule
	//! is held, for every list and every sort. The rest of the sorting is the menu's, as it draws
	//! (RK29_MenuDetailPanel.CollectRows): names differ per language and the other sorts read
	//! prefabs, while this order has to be the same on the server and every client.
	protected static void PutDonorsLast(notnull RK29_ResolvedGroup g)
	{
		array<ref RK29_ResolvedEntry> donors = {};
		for (int i = g.m_aEntries.Count() - 1; i >= 0; i--)
		{
			RK29_ResolvedEntry e = g.m_aEntries[i];
			if (!e || !e.m_Def || !e.m_Def.m_bDonorOnly)
				continue;

			donors.InsertAt(e, 0);
			g.m_aEntries.RemoveOrdered(i);
		}

		foreach (RK29_ResolvedEntry donor : donors)
			g.m_aEntries.Insert(donor);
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

			int standard = SpendOf(g, null);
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
			// names - dropping the group here would silently undo the eviction it was written for
			if (g.m_aEntries.IsEmpty() && !(g.m_sWornSlot != "" && g.m_bAllowEmpty))
				groups.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One resolved entry as an emit row, shared by the counted and exclusive paths. The slot comes
	//! from the group for a clothing or garment-attachment group; an equipment entry carries its
	//! own. The maps are not interchangeable - a garment routed to m_mEquipment simply never appears.
	protected static RK29_WeaponAmmo RowFor(notnull RK29_ResolvedEntry entry, int count,
		notnull RK29_ResolvedGroup g, notnull RK29_KitSetup setup)
	{
		RK29_EntryItem item = RK29_EntryItem.Cast(entry.m_Def);
		if (!item)
			return null;

		RK29_WeaponAmmo row = new RK29_WeaponAmmo();
		row.m_sAlias = item.m_sAlias;
		row.m_sVariant = item.m_sVariant;
		row.m_sPrefab = item.m_sPrefab;
		row.m_sType = item.m_sType;

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(item);
		if (garment)
			row.m_sPrefab = GarmentPrefabOf(setup, garment);
		row.m_iCount = count;

		RK29_EntryEquipment worn = RK29_EntryEquipment.Cast(entry.m_Def);
		if (worn)
			row.m_sSlot = worn.m_sSlot;

		if (g.m_sWornSlot != "")
		{
			row.m_sSlot = g.m_sWornSlot;
			row.m_bClothing = true;
		}
		else if (g.m_sGarmentSlot != "")
		{
			row.m_sSlot = g.m_sSlotOnGarment;
			row.m_sGarmentSlot = g.m_sGarmentSlot;
		}
		return row;
	}

	//------------------------------------------------------------------------------------------------
	//! The item a bare seat still issues, as cargo: the entry that would have been fitted - the
	//! flagged default, else the first that survived. An entry the legality pass blocked is not
	//! stowed: a bayonet the suppressor keeps off the rifle leaves the kit, so a blocked group
	//! here issues nothing.
	protected static void StowUnfitted(notnull RK29_KitStruct kit, notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, ResourceName ownerPrefab)
	{
		RK29_ResolvedEntry chosen = g.DefaultEntry();
		if (!chosen)
			chosen = g.FirstUnblockedEntry();
		if (!chosen)
			return;

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(chosen.m_Def);
		if (!att)
			return;
		RK29_AttachmentDef def = setup.FindAttachmentDef(att.m_sAttachment);
		if (!def || def.m_sPrefab == ResourceName.Empty)
			return;

		RK29_WeaponAmmo row = new RK29_WeaponAmmo();
		row.m_sPrefab = def.m_sPrefab;
		row.m_sType = STOWED_TYPE;
		row.m_iCount = 1;

		array<ref RK29_WeaponAmmo> single = {};
		single.Insert(row);
		RK29_KitCompose.EmitAmmo(kit, ownerPrefab, setup.FindWeaponDef(g.m_sOwnerWeapon),
			single, setup);
	}

	//------------------------------------------------------------------------------------------------
	//! The authored id, else one derived from the payload in the order below. An item entry stating
	//! both a prefab and an alias is addressed by the alias while the prefab supplies what is issued.
	static string EntryIdOf(notnull RK29_ChoiceEntryBase def)
	{
		if (RK29_EntryNone.Cast(def))
			return NONE_ENTRY;
		if (def.m_sId != "")
			return def.m_sId;

		RK29_EntryWeapon w = RK29_EntryWeapon.Cast(def);
		if (w)
			return w.m_sWeapon;
		RK29_EntryAttachment a = RK29_EntryAttachment.Cast(def);
		if (a)
			return a.m_sAttachment;
		RK29_EntryGarment gar = RK29_EntryGarment.Cast(def);
		if (gar)
			return gar.m_sGarment;
		RK29_EntryItem it = RK29_EntryItem.Cast(def);
		if (it)
		{
			if (it.m_sAlias != "")
				return it.m_sAlias;
			if (it.m_sVariant != "")
				return it.m_sVariant;
			if (it.m_sPrefab != ResourceName.Empty)
				return FilePath.StripPath(it.m_sPrefab);
		}
		return "";
	}

	//============================================================================================
	// Override
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	static void ApplyContents(notnull array<RK29_Override> overrides,
		notnull RK29_KitSetup setup, notnull array<string> withheld, string factionKey,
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
	//! What went wrong is returned for RK29_KitLint, never printed here.
	static RK29_ContentsResult ApplyContentsChange(notnull RK29_OverrideContents change,
		notnull RK29_KitSetup setup, notnull array<string> withheld, string factionKey,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		RK29_ContentsResult result = new RK29_ContentsResult();
		RK29_ResolvedGroup g = ContentsTarget(change, groups);
		result.m_Group = g;
		if (!g)
			return result;

		if (change.m_bRemoveAll)
		{
			RemoveAllContents(change, g, groups);
		}
		else if (change.m_aRemove)
		{
			foreach (string goneId : change.m_aRemove)
			{
				if (!RemoveFromGroup(goneId, change, g))
					result.m_aNotFound.Insert(goneId);
			}
		}

		if (change.m_bRemoveAll)
			return result;

		// settled on what is left before anything is added, or an added row the list happens to name
		// would take over
		bool adds = change.m_aAdd && !change.m_aAdd.IsEmpty();
		string startId = g.NamedStart();
		if (startId == "" && adds && g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
		{
			RK29_ResolvedEntry start = g.DefaultEntry();
			if (start)
				startId = start.m_sId;
			else if (g.m_bAllowEmpty)
				startId = NONE_ENTRY;
			g.m_sUnnamedStart = startId;
		}
		if (startId != "")
			g.StartOn(startId);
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
		PutDonorsLast(g);
		return result;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_ResolvedGroup ContentsTarget(notnull RK29_OverrideContents change,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		if (change.m_sSlot == "")
		{
			if (change.m_sGroup == "")
				return null;
			return FindGroupOwnedBy(groups, "", change.m_sGroup);
		}

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (g && g.m_sWornSlot == change.m_sSlot)
				return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool ContentsReach(notnull RK29_OverrideContents change,
		notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e)
	{
		return change.m_sSlot != "" || TargetReaches(g, e, change.m_sGroup, "");
	}

	//------------------------------------------------------------------------------------------------
	protected static void RemoveAllContents(notnull RK29_OverrideContents change,
		notnull RK29_ResolvedGroup g, notnull array<ref RK29_ResolvedGroup> groups)
	{
		if (change.m_sSlot != "" || g.m_sId == change.m_sGroup)
		{
			groups.RemoveOrdered(groups.Find(g));
			return;
		}

		for (int i = g.m_aEntries.Count() - 1; i >= 0; i--)
		{
			if (ContentsReach(change, g, g.m_aEntries[i]))
				g.m_aEntries.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool RemoveFromGroup(string entryId, notnull RK29_OverrideContents change,
		notnull RK29_ResolvedGroup g)
	{
		if (entryId == NONE_ENTRY)
		{
			if (change.m_sSlot == "" && g.m_sId != change.m_sGroup)
				return false;
			bool allowed = g.m_bAllowEmpty;
			g.m_bAllowEmpty = false;
			return allowed;
		}

		RK29_ResolvedEntry e = g.FindEntry(entryId);
		if (!e || !ContentsReach(change, g, e))
			return false;

		g.m_aEntries.RemoveOrdered(g.m_aEntries.Find(e));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddToGroup(string what, notnull RK29_KitSetup setup,
		notnull array<string> withheld, string factionKey, notnull RK29_ResolvedGroup g,
		notnull RK29_ContentsResult result)
	{
		if (what == NONE_ENTRY)
		{
			if (!CanOfferNone(g))
				result.m_aFaults.Insert("'none' only works in a list where one thing is picked");
			else if (g.m_bAllowEmpty)
				result.m_aFaults.Insert("'none' is already in the list");
			else
				result.m_iAdded++;
			g.m_bAllowEmpty = g.m_bAllowEmpty || CanOfferNone(g);
			return;
		}

		string weaponId, listId, entryId;
		SplitTarget(what, weaponId, listId, entryId);
		RK29_ChoiceGroup from = setup.FindChoiceGroup(listId);
		if (weaponId != "" || !from)
		{
			result.m_aFaults.Insert("'" + what + "' names no catalog list");
			return;
		}
		if (entryId == "" && from.m_aIncludeGroups && !from.m_aIncludeGroups.IsEmpty())
		{
			result.m_aFaults.Insert("'" + what + "' includes other lists - add those by name");
			return;
		}
		if (!ListFits(g, from))
		{
			result.m_aFaults.Insert("'" + what + "' is not the kind of thing this list holds");
			return;
		}
		if (IsParked(from))
			return;

		int matched = 0;
		int duplicates = 0;
		int added = 0;
		if (from.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : from.m_aEntries)
			{
				if (!e || RK29_EntryNone.Cast(e) || (entryId != "" && EntryIdOf(e) != entryId))
					continue;
				matched++;
				if (!EntryServesFaction(e, factionKey) || IsEntryParked(e))
					continue;
				if (NeedsAGun(e))
				{
					result.m_aFaults.Insert("'" + what + "' holds magazines only a gun can name");
					return;
				}
				if (g.FindEntry(EntryIdOf(e)))
				{
					duplicates++;
					continue;
				}
				if (IsEntryLeftOut(e, g, "", factionKey, setup, withheld))
				{
					g.m_bShed = true;
					result.m_bShed = true;
					continue;
				}

				RK29_ResolvedEntry copy = ResolveEntry(e);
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
	//! Garments, grenades and magazines are all RK29_EntryItem, so the list they come from is asked.
	protected static bool ListFits(notnull RK29_ResolvedGroup g, notnull RK29_ChoiceGroup from)
	{
		if (g.IsWeaponGroup())
			return RK29_WeaponGroup.Cast(from) != null;
		if (g.IsGearSetGroup())
			return RK29_GearSetGroup.Cast(from) != null;
		if (g.IsFacePaintGroup())
			return RK29_FacePaintGroup.Cast(from) != null;

		RK29_ClothingGroup worn = RK29_ClothingGroup.Cast(from);
		if (g.IsClothingGroup())
			return worn && worn.m_sSlot == g.m_sWornSlot;

		RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(from);
		if (g.IsGarmentAttachmentGroup())
			return on && on.m_sGarmentSlot == g.m_sGarmentSlot && on.m_sSlot == g.m_sSlotOnGarment;

		return RK29_ItemGroup.Cast(from) && !worn && !on;
	}

	//------------------------------------------------------------------------------------------------
	//! A magazine variant resolves through a gun, and the kit's own lists have none.
	static bool NeedsAGun(notnull RK29_ChoiceEntryBase e)
	{
		RK29_EntryItem item = RK29_EntryItem.Cast(e);
		return item && item.m_sVariant != "" && item.m_sAlias == ""
			&& item.m_sPrefab == ResourceName.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Doctrine in list order: adjusts assign rather than merge, so the last statement wins - which
	//! is the one nearest the kit.
	protected static void ApplyOverrides(notnull array<RK29_Override> overrides,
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
	protected static void ApplyAdjust(notnull RK29_OverrideAdjust adj,
		notnull array<ref RK29_ResolvedGroup> groups)
	{
		string weaponId, groupId, entryId;
		SplitTarget(adj.m_sTarget, weaponId, groupId, entryId);
		RK29_ResolvedGroup g = FindGroupOwnedBy(groups, weaponId, groupId);
		if (!g)
			return;

		if (entryId == "")
		{
			if (adj.m_iBudget >= 0)
				g.m_iBudget = adj.m_iBudget;
			if (adj.m_iBudgetMin >= 0)
				g.m_iBudgetMin = adj.m_iBudgetMin;
			// either number may have moved, and a kit that lowered only the budget must not be
			// left with a floor above it
			ClampBudgetMin(g);
			return;
		}

		if (entryId == NONE_ENTRY)
		{
			if (adj.m_bDefault && g.m_bAllowEmpty)
			{
				ClearFlaggedDefaults(g);
				g.StartOn(NONE_ENTRY);
			}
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

		if (!adj.m_bDefault)
			return;

		// ammunition goes by the flags, which its loaded selector copies; the first flagged one is
		// the round in the chamber
		ClearFlaggedDefaults(g);
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			g.StartOn(entryId);
		else
			e.m_bDefault = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Four spellings, one grammar: "group", "group/entry", "weapon:group", "weapon:group/entry" -
	//! ':' is the weapon axis, '/' the entry axis, and an empty weaponId means "any weapon". Parsed
	//! weapon-first because a group id may not contain ':' but an entry id might.
	static void SplitTarget(string path, out string weaponId, out string groupId, out string entryId)
	{
		weaponId = "";
		groupId = "";
		entryId = "";

		string rest = path;
		int colon = rest.IndexOf(":");
		if (colon >= 0)
		{
			weaponId = rest.Substring(0, colon);
			rest = rest.Substring(colon + 1, rest.Length() - colon - 1);
		}

		int slash = rest.IndexOf("/");
		if (slash >= 0)
		{
			entryId = rest.Substring(slash + 1, rest.Length() - slash - 1);
			rest = rest.Substring(0, slash);
		}

		groupId = rest;
	}

	//------------------------------------------------------------------------------------------------
	static bool TargetsWeapon(string targetWeapon, string weaponId, string weaponVersionOf,
		string weaponType = "")
	{
		return targetWeapon == "" || targetWeapon == weaponId
			|| (weaponVersionOf != "" && targetWeapon == weaponVersionOf)
			|| (weaponType != "" && targetWeapon == weaponType);
	}

	//------------------------------------------------------------------------------------------------
	static string WeaponTypeOf(notnull RK29_KitSetup setup, string weaponId)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(weaponId);
		if (!def)
			return "";

		return GunTypeId(def.m_eType);
	}

	//------------------------------------------------------------------------------------------------
	static string GunTypeId(RK29_EGunType type)
	{
		if (type == RK29_EGunType.NONE)
			return "";

		string id = typename.EnumToString(RK29_EGunType, type);
		id.ToLower();
		return id;
	}

	//------------------------------------------------------------------------------------------------
	static string WeaponVersionOf(notnull RK29_KitSetup setup, string weaponId)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(weaponId);
		if (!def)
			return "";

		return def.m_sVersionOf;
	}

	//------------------------------------------------------------------------------------------------
	//! FindGroup with the weapon axis honoured; an empty weaponId matches any owner. A target
	//! follows includes: when no offered group carries the id itself, the group that absorbed it
	//! through m_aIncludeGroups answers instead. The group's own id still wins. Public because the
	//! menu's exclusion note must land on the same group EnforceExclusions will block.
	static RK29_ResolvedGroup FindGroupOwnedBy(notnull array<ref RK29_ResolvedGroup> groups,
		string weaponId, string id)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sId != id)
				continue;
			if (!TargetsWeapon(weaponId, g.m_sOwnerWeapon, g.m_sOwnerVersionOf, g.m_sOwnerType))
				continue;
			return g;
		}
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.m_aIncludedGroups.Contains(id))
				continue;
			if (!TargetsWeapon(weaponId, g.m_sOwnerWeapon, g.m_sOwnerVersionOf, g.m_sOwnerType))
				continue;
			return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether an exclusion path reaches this entry of the group FindGroupOwnedBy answered for it. The
	//! group's own id reaches every entry; an included id reaches only what that include contributed,
	//! so a family merged into a wider slot is blocked without its siblings. Public because the menu's
	//! note must name the same rows EnforceExclusions blocks.
	static bool TargetReaches(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		string groupId, string entryId)
	{
		if (entryId != "" && e.m_sId != entryId)
			return false;
		return g.m_sId == groupId || e.m_sFromGroup == groupId;
	}

	//============================================================================================
	// Substitution
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! A kit's doctrine in the one order every verb reads it: its side's steps, then its own. The
	//! side only fills in what the kit leaves unsaid, so it is read first and the later step wins.
	static void CollectOverrides(notnull RK29_ClassSetup cls, RK29_KitComposition comp,
		RK29_KitSetup setup, notnull array<RK29_Override> outOverrides)
	{
		if (!comp)
			return;

		CollectSideOverrides(cls, comp, setup, outOverrides);
		CollectSteps(comp.m_aOverrides, setup, outOverrides);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectSideOverrides(notnull RK29_ClassSetup cls,
		notnull RK29_KitComposition comp, RK29_KitSetup setup,
		notnull array<RK29_Override> outOverrides)
	{
		array<RK29_Override> side = {};
		CollectSteps(cls.m_aSideOverrides, setup, side);
		foreach (RK29_Override step : side)
		{
			if (!OptsOutOfSide(comp, step.m_sId))
				outOverrides.Insert(step);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OptsOutOfSide(notnull RK29_KitComposition comp, string sideId)
	{
		return comp.m_aSideOptOuts && comp.m_aSideOptOuts.Contains(sideId);
	}

	//------------------------------------------------------------------------------------------------
	//! The one reader of an authored override list, in authored order - an inline step and a
	//! reference are ordered against each other by where they sit, not by their kind.
	//! Borrowed pointers: the catalog, the class and the composition all outlive the resolve.
	static void CollectSteps(array<ref RK29_OverrideStep> steps, RK29_KitSetup setup,
		notnull array<RK29_Override> outOverrides)
	{
		if (!steps)
			return;

		foreach (RK29_OverrideStep step : steps)
		{
			if (!step)
				continue;

			RK29_Override inlineStep = RK29_Override.Cast(step);
			if (inlineStep)
			{
				outOverrides.Insert(inlineStep);
				continue;
			}

			RK29_OverrideRef byName = RK29_OverrideRef.Cast(step);
			if (!byName || byName.m_sOverride == "" || !setup)
				continue;

			RK29_Override shared = setup.FindOverride(byName.m_sOverride);
			if (shared)
				outOverrides.Insert(shared);
			else
				ComplainOnce(string.Format("[RK29] a kit or side names override '%1', which is in no"
					+ " override catalog", byName.m_sOverride), LogLevel.ERROR);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every substitution this kit's overrides state, flattened in CollectOverrides' order.
	//! Borrowed pointers: read, never written, and outliving the resolve.
	static void CollectSubstitutions(notnull RK29_ClassSetup cls,
		RK29_KitComposition comp, RK29_KitSetup setup,
		notnull array<RK29_OverrideSubstitute> outSubs)
	{
		if (!comp)
			return;

		array<RK29_Override> overrides = {};
		CollectOverrides(cls, comp, setup, overrides);
		CollectFrom(overrides, outSubs);
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectFrom(array<RK29_Override> steps,
		notnull array<RK29_OverrideSubstitute> outSubs)
	{
		if (!steps)
			return;

		foreach (RK29_Override step : steps)
		{
			if (!step || !step.m_aSubstitute)
				continue;
			foreach (RK29_OverrideSubstitute sub : step.m_aSubstitute)
			{
				// an empty target would match the ammo group of any weapon whose group id is empty
				if (sub && sub.m_sTarget != "")
					outSubs.Insert(sub);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! True and the id to offer, or FALSE when a substitution removes the reference outright.
	//!
	//! Later wins, as for every other verb: the last step whose target covers this reference decides.
	//! A second substitution over the same reference, and an entry axis (ignored - a substitution
	//! swaps whole groups), are both named at boot by RK29_KitLint.VerifySubstitutions, never here.
	static bool SubstitutedGroupId(notnull array<RK29_OverrideSubstitute> subs,
		string ownerWeapon, string groupId, out string outGroupId, string ownerVersionOf = "",
		string ownerType = "")
	{
		outGroupId = groupId;
		bool offered = true;

		foreach (RK29_OverrideSubstitute sub : subs)
		{
			string subWeapon, subGroup, subEntry;
			SplitTarget(sub.m_sTarget, subWeapon, subGroup, subEntry);
			if (subEntry != "")
				continue;
			if (subGroup != groupId)
				continue;
			if (!TargetsWeapon(subWeapon, ownerWeapon, ownerVersionOf, ownerType))
				continue;

			outGroupId = sub.m_sReplaceWith;
			offered = sub.m_sReplaceWith != "";
		}

		return offered;
	}

	//============================================================================================
	// Picks
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	protected static RK29_ChoicePick FindPick(array<ref RK29_ChoicePick> picks, string group)
	{
		if (!picks)
			return null;
		foreach (RK29_ChoicePick p : picks)
		{
			if (p && p.m_sGroup == group)
				return p;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A pick that deliberately names nothing, as opposed to no pick at all. PickedEntry answers
	//! null for both; only the explicit one is an instruction, which is what lets several groups
	//! share one attachment seat without the unpicked ones clearing it.
	protected static bool HasExplicitBarePick(array<ref RK29_ChoicePick> picks, string group)
	{
		RK29_ChoicePick pick = FindPick(picks, group);
		if (!pick)
			return false;

		return pick.m_sEntry == "";
	}

	//------------------------------------------------------------------------------------------------
	//! EXCLUSIVE resolution: the pick when it names a real entry, deliberate bare when the group
	//! allows it, else the default. A pick naming a removed entry falls back to the default.
	static RK29_ResolvedEntry PickedEntry(notnull RK29_ResolvedGroup group, array<ref RK29_ChoicePick> picks)
	{
		RK29_ChoicePick pick = FindPick(picks, group.m_sId);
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
		if (pick)
			count = pick.m_iCount;

		if (count < entry.m_iMin)
			count = entry.m_iMin;

		int ceiling = CeilingOf(entry);
		if (count > ceiling)
			count = ceiling;

		if (count < 0)
			count = 0;
		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! The count an entry cannot be stepped below - a negative authored minimum means none.
	static int FloorOf(notnull RK29_ResolvedEntry entry)
	{
		if (entry.m_iMin < 0)
			return 0;
		return entry.m_iMin;
	}

	//------------------------------------------------------------------------------------------------
	//! Three rules in order: an authored m_iMax wins; an entry authoring none gets one implied from
	//! what it carries; the hard ceiling caps both. the one funnel every count passes through - the
	//! menu's steppers and the server's resolve both read it, so the two cannot disagree.
	static int CeilingOf(notnull RK29_ResolvedEntry entry)
	{
		int ceiling = entry.m_iMax;
		if (ceiling < 0)
		{
			int carried = entry.m_iDefault;
			if (entry.m_iMin > carried)
				carried = entry.m_iMin;

			ceiling = carried * COUNT_IMPLIED_FACTOR;
			if (ceiling < COUNT_IMPLIED_FLOOR)
				ceiling = COUNT_IMPLIED_FLOOR;
		}

		if (ceiling > COUNT_HARD_CEILING)
			ceiling = COUNT_HARD_CEILING;

		return ceiling;
	}

	//------------------------------------------------------------------------------------------------
	//! "group=entry:count;group=entry;group=" - empty entry means deliberately bare.
	static string EncodePicks(array<ref RK29_ChoicePick> picks)
	{
		if (!picks)
			return "";
		// One spelling per set of picks: presets are matched by comparing this string, so the same
		// kit reached by a different sequence of clicks must encode the same. Sorted; nothing reads
		// the wire in order
		array<string> parts = {};
		foreach (RK29_ChoicePick p : picks)
		{
			if (!p || p.m_sGroup == "")
				continue;
			string part = p.m_sGroup + "=" + p.m_sEntry;
			if (p.m_iCount != 1)
				part += ":" + p.m_iCount.ToString();
			parts.Insert(part);
		}
		parts.Sort();
		string s = "";
		foreach (string part : parts)
		{
			if (s != "")
				s += ";";
			s += part;
		}
		return s;
	}

	//------------------------------------------------------------------------------------------------
	static void ParsePicks(string wire, notnull array<ref RK29_ChoicePick> outPicks)
	{
		if (wire == "")
			return;

		if (wire.Length() > WIRE_MAX_CHARS)
		{
			Print(string.Format("[RK29] pick wire refused - %1 chars, cap %2", wire.Length(),
				WIRE_MAX_CHARS), LogLevel.WARNING);
			return;
		}

		array<string> parts = {};
		wire.Split(";", parts, true);
		if (parts.Count() > WIRE_MAX_PICKS)
		{
			Print(string.Format("[RK29] pick wire refused - %1 picks, cap %2", parts.Count(),
				WIRE_MAX_PICKS), LogLevel.WARNING);
			return;
		}

		int clamped = 0;
		foreach (string part : parts)
		{
			int eq = part.IndexOf("=");
			if (eq <= 0)
				continue;

			RK29_ChoicePick pick = new RK29_ChoicePick();
			pick.m_sGroup = part.Substring(0, eq);

			string rest = part.Substring(eq + 1, part.Length() - eq - 1);
			int colon = rest.IndexOf(":");
			if (colon >= 0)
			{
				pick.m_sEntry = rest.Substring(0, colon);

				// Bounded at the door: nothing about this string proves it came from the menu. The
				// entry's own ceiling is applied later by PickedCount, which needs the resolved
				// offer; this only refuses the absurd
				int asked = rest.Substring(colon + 1, rest.Length() - colon - 1).ToInt();
				pick.m_iCount = asked;
				if (pick.m_iCount < 0)
					pick.m_iCount = 0;
				if (pick.m_iCount > COUNT_HARD_CEILING)
					pick.m_iCount = COUNT_HARD_CEILING;
				if (asked != pick.m_iCount)
					clamped++;
			}
			else
			{
				pick.m_sEntry = rest;
			}
			outPicks.Insert(pick);
		}

		// one line per wire, not per pick: the content is the client's and is not echoed
		if (clamped > 0)
			Print(string.Format("[RK29] %1 pick count(s) out of range - held to bounds", clamped),
				LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! Would this wire pass ParsePicks' door? Over either cap the server refuses the whole list and
	//! issues every default without a word, so Save and Apply ask this first and refuse loudly.
	static bool WireFits(string wire)
	{
		if (wire.Length() > WIRE_MAX_CHARS)
			return false;

		array<string> parts = {};
		wire.Split(";", parts, true);
		return parts.Count() <= WIRE_MAX_PICKS;
	}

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

		// "group" for one-answer groups, "group|entry" for counted rows: a class carrying two grenade
		// launchers offers ugl_grenades twice, and both copies read the same picks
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
				ResolveCounts(g, picks, counts, overspend);
				foreach (int i, RK29_ResolvedEntry row : g.m_aEntries)
				{
					if (row && !emitted.Contains(g.m_sId + "|" + row.m_sId))
					{
						emitted.Insert(g.m_sId + "|" + row.m_sId);
						AddPick(outFull, g.m_sId, row.m_sId, counts[i]);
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
				RK29_ResolvedEntry mark = PickedEntry(g, picks);
				if (!mark)
					continue;

				// the empty flag travels only on the row it was put on - SeatedLoadedEntry's own test
				int flag = 1;
				RK29_ChoicePick held = FindPick(picks, g.m_sId);
				if (held && held.m_sEntry == mark.m_sId && held.m_iCount == LOADED_PICK_EMPTY)
					flag = LOADED_PICK_EMPTY;

				AddPick(outFull, g.m_sId, mark.m_sId, flag);
				continue;
			}

			if (g.IsWeaponGroup())
			{
				AddAnswer(outFull, g, ExclusiveAnswer(g, picks));
				continue;
			}

			if (g.IsAttachmentGroup())
			{
				if (g.NoneAllowed() && HasExplicitBarePick(picks, g.m_sId))
				{
					AddPick(outFull, g.m_sId, "", 1);
					continue;
				}

				RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
				if (chosen)
					AddPick(outFull, g.m_sId, chosen.m_sId, 1);
				continue;
			}

			if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE && (g.m_eGroupType == RK29_EGroupType.ITEM
				|| g.IsClothingGroup() || g.IsGarmentAttachmentGroup() || g.IsFacePaintGroup()
				|| g.IsGearSetGroup()))
			{
				AddAnswer(outFull, g, ExclusiveAnswer(g, picks));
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
		ComplainOnce(string.Format("[RK29] saved kits cannot pin group '%1' (type %2, kind %3) - add"
			+ " its branch to RK29_KitResolve.ExpandPicks", g.m_sId,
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
			AddPick(outFull, g.m_sId, answer.m_sId, 1);
		else if (g.NoneAllowed() && (g.FirstUnblockedEntry() != null || !g.WornBarred()))
			AddPick(outFull, g.m_sId, "", 1);
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddPick(notnull array<ref RK29_ChoicePick> outFull, string group, string entry,
		int count)
	{
		RK29_ChoicePick pick = new RK29_ChoicePick();
		pick.m_sGroup = group;
		pick.m_sEntry = entry;
		pick.m_iCount = count;
		outFull.Insert(pick);
	}

	//------------------------------------------------------------------------------------------------
	//! A wire re-expanded under today's config: its own offer, its own answers, encoded. What a saved
	//! kit loads as - equal to the stored wire exactly when the kit is unchanged. "" with no class or
	//! setup, which no caller may read as the defaults.
	static string ExpandedWire(RK29_ClassSetup cls, RK29_KitSetup setup, string wire)
	{
		if (!cls || !setup)
			return "";

		array<ref RK29_ChoicePick> picks = {};
		ParsePicks(wire, picks);

		array<ref RK29_ResolvedGroup> offer = {};
		BuildOffer(cls, setup, picks, offer);

		array<ref RK29_ChoicePick> full = {};
		ExpandPicks(offer, picks, full);
		return EncodePicks(full);
	}

	//------------------------------------------------------------------------------------------------
	//! ExpandedWire, cached per class and wire for the session. "" is never cached: it is the answer
	//! with no class or setup, and a later call may have both.
	static string CachedExpandedWire(RK29_ClassSetup cls, RK29_KitSetup setup, string wire)
	{
		if (!cls)
			return "";

		string key = cls.m_sKitName + "|" + wire;
		string known;
		if (s_mExpandedWires.Find(key, known))
			return known;

		string expanded = ExpandedWire(cls, setup, wire);
		if (expanded != "")
			s_mExpandedWires.Set(key, expanded);
		return expanded;
	}

	//------------------------------------------------------------------------------------------------
	//! The class at its authored defaults, as a full list: what the Standard row stands for, and what
	//! an apply of it sends. The empty list is no longer that - every apply sends a full list.
	static string StandardWire(RK29_ClassSetup cls, RK29_KitSetup setup)
	{
		if (!cls)
			return "";

		string known;
		if (s_mStandardWires.Find(cls.m_sKitName, known))
			return known;

		string standard = ExpandedWire(cls, setup, "");
		if (standard != "")
			s_mStandardWires.Set(cls.m_sKitName, standard);
		return standard;
	}

	//------------------------------------------------------------------------------------------------
	//! How many picks of a saved wire today's config would answer differently: the saved list against
	//! its own re-expansion. 0 is a kit that loads exactly as saved; -1 is no answer (no class or
	//! setup), which callers must not read as either.
	//!
	//! outChanged gets the offer groups involved, once per id; outGone the number of distinct groups
	//! the offer no longer has. Pool minimums are deliberately not a term: Save does not check them,
	//! so a work-in-progress kit would read outdated the moment it was saved.
	static int ChangedCount(RK29_ClassSetup cls, RK29_KitSetup setup, string savedWire,
		notnull array<ref RK29_ResolvedGroup> outChanged, out int outGone)
	{
		outChanged.Clear();
		outGone = 0;

		if (!cls || !setup)
			return -1;

		array<ref RK29_ChoicePick> saved = {};
		ParsePicks(savedWire, saved);

		array<ref RK29_ResolvedGroup> offer = {};
		BuildOffer(cls, setup, saved, offer);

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
			RK29_ResolvedGroup g = FindGroup(offer, groupId);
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

			RK29_ResolvedGroup g = FindGroup(offer, pick.m_sGroup);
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

	//============================================================================================
	// Apply
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	//! Lays the offer's resolution over a composed kit. Weapons first (their prefabs decide their
	//! body slots), then item counts, then one attachment order per answered attachment group.
	//!
	//! outLoadedMags: weapon slot index -> the rounds that start in that gun. A list per slot,
	//! because one weapon can seat two (a magazine in the rifle's well and a grenade in its
	//! underbarrel). An empty prefab is the order to empty that muzzle.
	//!
	//! outAttachmentOrders is one channel for everything that goes on a gun - mounts, optics and
	//! Nones alike - keyed on the owner's weapon slot, the same key space outLoadedMags uses.
	//!
	//! Every order carries a seat probe, never mounted and never carried: FindSeatFor answers which
	//! seat this group's contents would take, which is what still points at a seat on a None. A
	//! prefab, not a slot-type string, because one string cannot carry both a group's seat and its
	//! optics identity - the SMAW's MBS sits in RHS's AttachmentMBS, which descends from no optics
	//! class, so a group declaring "AttachmentOptics" could never empty it.
	//!
	//! outPreviewOptic is for the client preview alone - the primary's optics group and nothing
	//! else. Empty means irons.
	static void Apply(notnull RK29_KitStruct kit, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup,
		notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags,
		out array<ref RK29_AttachmentOrder> outAttachmentOrders, out ResourceName outPreviewOptic)
	{
		outAttachmentOrders = {};
		outPreviewOptic = ResourceName.Empty;

		map<string, ResourceName> weaponPrefabs = new map<string, ResourceName>();
		map<string, int> weaponSlots = new map<string, int>();

		ClaimWeaponSlots(kit, groups, picks, setup, weaponPrefabs, weaponSlots);

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.IsWeaponGroup())
				continue;

			// a group owned by a weapon that did not make it into the kit offers nothing
			ResourceName ownerPrefab;
			if (g.m_sOwnerWeapon != "" && !weaponPrefabs.Find(g.m_sOwnerWeapon, ownerPrefab))
				continue;

			// the loaded magazine is neither cargo nor an attachment: no batches, its own channel
			if (g.m_bLoaded)
			{
				ApplyLoadedGroup(kit, g, groups, picks, setup, ownerPrefab, weaponSlots, outLoadedMags);
				continue;
			}

			// nothing issued: the answer rides the kit to RK29_KitApply.ApplyFacePaint
			if (g.IsFacePaintGroup())
			{
				kit.m_eFacePaint = FacePaintAnswer(g, picks);
				continue;
			}

			// a gear set or variant pick issues nothing: the set's own item groups do
			if (g.IsGearSetGroup())
				continue;

			if (g.IsAttachmentGroup())
			{
				// several groups can speak for one gun's seat (a 1x tier and a magnified tier), so
				// they are read as competing answers: a tier naming an attachment takes the seat, a
				// tier deliberately set to None empties it, and a tier with no pick at all must say
				// nothing - otherwise the tier listed last silently unseats the one before it.
				RK29_AttachmentOrder order = AttachmentOrderFor(kit, g, picks, setup, ownerPrefab, weaponSlots);
				if (order)
				{
					outAttachmentOrders.Insert(order);

					// a named answer wins: each optics tier over one seat emits an order, and a
					// tier answering None says nothing about what another tier mounted. Mirrors the
					// apply pass, which runs every clear before any mount
					if (g.m_bIsOpticsPoint && order.m_iOwnerSlot == 0
						&& order.m_sPrefab != ResourceName.Empty)
						outPreviewOptic = order.m_sPrefab;
				}

				// nothing fitted, but the kit still carries it. No capability check on purpose: a
				// weapon that cannot seat this at all lost the whole group to PruneUnmountable, and
				// one that merely cannot fit it right now should still be given it to stow
				if (g.m_bCarryWhenUnfitted && (!order || order.m_sPrefab == ResourceName.Empty))
					StowUnfitted(kit, g, setup, ownerPrefab);
				continue;
			}
			ApplyItemGroup(kit, g, groups, picks, setup, ownerPrefab, weaponSlots, outLoadedMags);
		}

		string side = kit.m_sFactionKey;
		string role;
		RK29_ClassSetup cls = setup.FindClass(kit.m_sKitName);
		if (cls)
		{
			side = cls.m_sSideFactionKey;
			role = RK29_KitTags.RoleOf(cls);
		}
		array<string> withheld = {};
		RK29_KitTags.CollectOff(setup, side, role, withheld);
		ClearBarredFittedParts(kit, groups, setup, weaponSlots, withheld, outAttachmentOrders);
		if (!withheld.IsEmpty())
			ClearWithheldGarmentParts(kit, setup, side, withheld);
		ClearUnfedMuzzles(groups, weaponPrefabs, weaponSlots, setup, outLoadedMags);

		// Nothing is deducted from the kit's cargo for a mounted attachment: no kit authors an
		// attachment as cargo, so the attachment group is the only source of one.
	}

	//------------------------------------------------------------------------------------------------
	//! Every weapon group's pick into a body slot, plus the two maps the rest of Apply binds by:
	//! weapon id -> prefab, weapon id -> claimed slot. Also dresses the kit (m_mWeapons, the primary,
	//! the chosen weapon's blocks), which is why it is not a call to BuildWeaponSlotMap - see the
	//! note there.
	protected static void ClaimWeaponSlots(notnull RK29_KitStruct kit,
		notnull array<ref RK29_ResolvedGroup> groups, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, notnull map<string, ResourceName> outWeaponPrefabs,
		notnull map<string, int> outWeaponSlots)
	{
		array<int> claimed = {};

		foreach (RK29_ResolvedGroup wg : groups)
		{
			if (!wg || !wg.IsWeaponGroup())
				continue;

			RK29_ResolvedEntry chosen = ExclusiveAnswer(wg, picks);
			if (!chosen)
				continue;
			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
			if (!weaponEntry)
				continue;

			ResourceName prefab = WeaponPrefabOfId(setup, weaponEntry.m_sWeapon, kit.m_sFactionKey);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = ClaimSlot(prefab, claimed);
			if (slot < 0)
			{
				Print(string.Format("[RK29] config ERROR - no free weapon slot for '%1' (%2)",
					weaponEntry.m_sWeapon, kit.m_sKitName), LogLevel.ERROR);
				continue;
			}

			kit.m_mWeapons.Set(slot, prefab);
			if (slot == 0)
				kit.m_sPrimaryWeapon = prefab;
			outWeaponPrefabs.Set(weaponEntry.m_sWeapon, prefab);

			// First claim wins: two groups may offer the same weapon id and each claim a slot, but
			// everything binding by weapon id can only mean one of them - letting the second
			// overwrite would move that gun's orders and loaded rounds onto the other body slot
			if (outWeaponSlots.Contains(weaponEntry.m_sWeapon))
			{
				Print(string.Format("[RK29] weapon id '%1' is claimed by more than one group"
					+ " (%2) - attachment orders and loaded-round picks bind to the first claim. The"
					+ " second claim is in no weaponSlots entry, so ClearUnfedMuzzles never clears that"
					+ " gun's chamber and AttachmentOrderFor drops its orders",
					weaponEntry.m_sWeapon, kit.m_sKitName), LogLevel.WARNING);
			}
			else
			{
				outWeaponSlots.Set(weaponEntry.m_sWeapon, slot);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The empty-chamber guarantee, per weapon slot: a gun whose offer names no ammunition gets an
	//! empty-prefab clearing pick on its own slot. A weapon prefab arrives with its authored
	//! MagazineTemplate seated, so silence is not "no magazine" but "the prefab's magazine" (the
	//! parade M21 spawned chambered without this).
	//!
	//! Coverage is a group speaking for the slot, not an answer arriving from one: a weapon owning
	//! an item group that chambers in its own muzzle (m_eLoadedSeat, derived from the metal) is
	//! left alone whatever that group resolves to - a picked row at zero is an authored empty
	//! chamber, handled there. A group that chambers nothing (an accessory pool) or only in the
	//! underbarrel (a UGL-only pool) does not cover: the pick emitted here empties the gun's own
	//! muzzle and nothing else, so only a pool feeding that muzzle can stand in for it. A gun with
	//! no magazine well at all is never cleared - the M72's rocket is not a magazine in a well
	//! (SCR_MuzzleInMagComponent) and must not be touched; a prefab that cannot be read is NOT
	//! taken as well-less, the guarantee holds and the clear runs. A gun whose loader takes over its
	//! chamber is emptied by that loader (a zero-round order): a plain clear deletes what it loads into.
	protected static void ClearUnfedMuzzles(notnull array<ref RK29_ResolvedGroup> groups,
		notnull map<string, ResourceName> weaponPrefabs, notnull map<string, int> weaponSlots,
		notnull RK29_KitSetup setup, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		array<int> coveredSlots = {};
		foreach (RK29_ResolvedGroup g : groups)
		{
			// an ownerless group is a kit-level statement and speaks for no gun's chamber
			if (!g || g.m_sOwnerWeapon == "")
				continue;
			// weapons and attachments are not ammunition; the "<id>_loaded" selector covers its
			// owner exactly as the totals group it stands over does
			if (g.IsWeaponGroup() || g.IsAttachmentGroup())
				continue;
			if (g.m_eLoadedSeat != RK29_ELoadedSeat.OWN_MUZZLE)
				continue;

			int coveredSlot = 0;
			if (!weaponSlots.Find(g.m_sOwnerWeapon, coveredSlot))
				continue;
			if (!coveredSlots.Contains(coveredSlot))
				coveredSlots.Insert(coveredSlot);
		}

		foreach (string weaponId, int slot : weaponSlots)
		{
			if (coveredSlots.Contains(slot))
				continue;

			ResourceName prefab;
			if (weaponPrefabs.Find(weaponId, prefab) && RK29_KitCompose.PresentsNoWell(prefab))
				continue;

			RK29_WeaponLoader loader = LoaderOf(setup, weaponId);
			if (loader && loader.TakesOver(RK29_ELoadedSeat.OWN_MUZZLE))
			{
				if (!HasLoaderOrder(outLoadedMags, slot, false))
					AddLoaderOrder(outLoadedMags, slot, loader, 0, false, ResourceName.Empty);
				continue;
			}

			// an empty prefab and the gun's own muzzle: both fields already are that
			RK29_LoadedPick clear = new RK29_LoadedPick();

			array<ref RK29_LoadedPick> forSlot = outLoadedMags.Get(slot);
			if (!forSlot)
			{
				forSlot = {};
				outLoadedMags.Set(slot, forSlot);
			}
			forSlot.Insert(clear);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One attachment group's answer as an order, or NULL when the group did not answer. Answering
	//! is a named attachment the owner can mount, or a deliberate None (HasExplicitBarePick).
	//! Everything else says nothing, so groups sharing a seat cannot unseat each other.
	//!
	//! Bound to the owner's weapon slot; a group with no owner means the primary.
	protected static RK29_AttachmentOrder AttachmentOrderFor(notnull RK29_KitStruct kit,
		notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup,
		ResourceName ownerPrefab, notnull map<string, int> weaponSlots)
	{
		ResourceName prefab = ResolveAttachmentChoice(kit, g, picks, setup, ownerPrefab);
		if (prefab == ResourceName.Empty && !HasExplicitBarePick(picks, g.m_sId))
			return null;

		ResourceName probe = prefab;
		if (probe == ResourceName.Empty)
			probe = SeatProbeOf(g, setup);
		if (probe == ResourceName.Empty)
			return null;

		int slot = 0;
		if (g.m_sOwnerWeapon != "")
		{
			if (!weaponSlots.Find(g.m_sOwnerWeapon, slot))
				return null;
		}
		else if (!AnyWeaponClaimedSlot(weaponSlots, 0))
		{
			// no weapon in slot 0, so there is no gun for this kit-level statement to speak about;
			// bound anyway it would aim at whatever the apply pass happens to seat there
			ComplainOnce(string.Format("[RK29] ownerless attachment group '%1': no primary claimed"
				+ " slot 0 - dropping (%2)", g.m_sId, kit.m_sKitName), LogLevel.WARNING);
			return null;
		}

		RK29_AttachmentOrder order = new RK29_AttachmentOrder();
		order.m_sOwnerWeaponId = g.m_sOwnerWeapon;
		order.m_iOwnerSlot = slot;
		order.m_sPrefab = prefab;
		order.m_sProbe = probe;
		return order;
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClearBarredFittedParts(notnull RK29_KitStruct kit,
		notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_KitSetup setup,
		notnull map<string, int> weaponSlots, notnull array<string> withheld,
		notnull array<ref RK29_AttachmentOrder> outOrders)
	{
		foreach (int slot, ResourceName weaponPrefab : kit.m_mWeapons)
		{
			string weaponId;
			for (int i = 0, n = weaponSlots.Count(); i < n; i++)
			{
				if (weaponSlots.GetElement(i) == slot)
					weaponId = weaponSlots.GetKey(i);
			}

			array<ResourceName> parts = RK29_KitCompose.FilledPartsOf(weaponPrefab);
			if (!parts)
				continue;

			string weaponVersionOf = WeaponVersionOf(setup, weaponId);
			foreach (int at, ResourceName part : parts)
			{
				if (!IsPartRefused(setup, weaponId, weaponVersionOf, part) && (withheld.IsEmpty()
					|| !IsFittedPartWithheld(setup, groups, weaponId, slot, weaponPrefab, at, part, withheld)))
					continue;

				RK29_AttachmentOrder order = new RK29_AttachmentOrder();
				order.m_sOwnerWeaponId = weaponId;
				order.m_iOwnerSlot = slot;
				order.m_sPrefab = ResourceName.Empty;
				order.m_sProbe = part;
				outOrders.Insert(order);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClearWithheldGarmentParts(notnull RK29_KitStruct kit, notnull RK29_KitSetup setup,
		string factionKey, notnull array<string> withheld)
	{
		foreach (string wornSlot, ResourceName garment : kit.m_mClothing)
		{
			array<string> slots = RK29_KitCompose.EnabledClothSlotsOf(garment);
			foreach (string slotName : slots)
			{
				string key = RK29_KitStruct.GarmentSlotKey(wornSlot, slotName);
				if (kit.m_mGarmentAttachments.Contains(key))
					continue;
				ResourceName part = RK29_KitCompose.GarmentSlotPart(garment, slotName);
				if (IsGarmentPartWithheld(setup, slotName, part, factionKey, withheld))
					kit.m_mGarmentAttachments.Set(key, ResourceName.Empty);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsFittedPartWithheld(notnull RK29_KitSetup setup,
		notnull array<ref RK29_ResolvedGroup> groups, string weaponId, int slot, ResourceName weaponPrefab,
		int at, ResourceName part, notnull array<string> withheld)
	{
		bool covered = false;
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsAttachmentGroup())
				continue;
			bool ownGroup = weaponId != "" && g.m_sOwnerWeapon == weaponId;
			if (!ownGroup && (g.m_sOwnerWeapon != "" || slot != 0))
				continue;
			if (!RK29_KitCompose.MountsFitFilledSeat(weaponPrefab, g.m_aSeatTypes, at))
				continue;

			covered = true;
			if (!IsPartWithheld(setup, g, part, withheld))
				return false;
		}
		return covered || IsPartWithheld(setup, null, part, withheld);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool AnyWeaponClaimedSlot(notnull map<string, int> weaponSlots, int slot)
	{
		for (int i = 0, n = weaponSlots.Count(); i < n; i++)
		{
			if (weaponSlots.GetElement(i) == slot)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The chosen round for one weapon, against that weapon's body slot. Emits nothing into the kit
	//! - ApplyItemGroup has already taken this round off the ammo group's count.
	//!
	//! A chamber whose every row is at zero goes out with an empty prefab, since emitting no pick at
	//! all means "leave the prefab default" - the one case SeatedLoadedEntry has nowhere to move the
	//! mark to, and so the only way a kit fields an empty chamber. Appended,
	//! not assigned: an M203 rifle answers two loaded groups on the same weapon slot.
	protected static void ApplyLoadedGroup(notnull RK29_KitStruct kit, notnull RK29_ResolvedGroup g,
		notnull array<ref RK29_ResolvedGroup> groups, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, ResourceName ownerPrefab,
		notnull map<string, int> weaponSlots, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		int slot;
		if (!weaponSlots.Find(g.m_sOwnerWeapon, slot))
			return;

		// a loader's chamber is ordered by ApplyCountedItemGroup, which hands it this mark
		RK29_WeaponLoader loader = LoaderOf(setup, g.m_sOwnerWeapon);
		if (loader && loader.TakesOver(g.m_eLoadedSeat))
			return;

		// SeatedLoadedEntry ends in the group's default and a synthesized selector never allows a
		// bare answer, so null means the selector has nothing left to chamber. It is also what moves
		// the mark off a row the kit stopped carrying, so the empty-chamber branch below is reached
		// only when every row feeding this chamber is at zero
		RK29_ResolvedEntry chosen = SeatedLoadedEntry(groups, g, picks);
		if (!chosen)
			return;

		RK29_EntryItem item = RK29_EntryItem.Cast(chosen.m_Def);
		if (!item)
			return;

		// The seat is asked of the round this entry names, whether or not any are carried: an empty
		// pick still has to name the muzzle it empties, and with no round to ask the seat fell to
		// none, sending a zero-count grenade pick at the rifle's own well instead of the launcher.
		// The group's own seat is the fallback for an entry naming no round at all.
		ResourceName round = ResolveItemPrefabFor(item, ownerPrefab,
			setup.FindWeaponDef(g.m_sOwnerWeapon), kit.m_sFactionKey, setup);
		RK29_ELoadedSeat seat = RK29_KitCompose.DeriveLoadedSeat(ownerPrefab, round);
		if (seat == RK29_ELoadedSeat.NONE)
			seat = g.m_eLoadedSeat;

		ResourceName prefab = ResourceName.Empty;
		if (CarriedCountOfLoaded(groups, g, chosen, picks) > 0)
		{
			prefab = round;
			// asked for but unresolvable - a config fault, so nothing is ordered and the weapon
			// keeps whatever its prefab spawned with
			if (prefab == ResourceName.Empty)
			{
				ComplainOnce(string.Format("[RK29] loaded magazine '%1' did not resolve for"
					+ " '%2' (%3)", chosen.m_sId, g.m_sOwnerWeapon, kit.m_sKitName),
					LogLevel.WARNING);
				return;
			}
		}
		else
		{
			// nothing chambers here, so there is no muzzle to empty and no order to give
			if (seat == RK29_ELoadedSeat.NONE)
				return;

			RK29_Log.Trace(string.Format("[RK29] '%1' is carried zero times - '%2' starts empty (%3)",
				chosen.m_sId, g.m_sOwnerWeapon, kit.m_sKitName));
		}

		RK29_LoadedPick decided = new RK29_LoadedPick();
		decided.m_sPrefab = prefab;
		decided.m_bUnderbarrel = seat == RK29_ELoadedSeat.UNDERBARREL;

		array<ref RK29_LoadedPick> forSlot = outLoadedMags.Get(slot);
		if (!forSlot)
		{
			forSlot = {};
			outLoadedMags.Set(slot, forSlot);
		}
		forSlot.Insert(decided);
	}

	//------------------------------------------------------------------------------------------------
	//! One item entry's prefab, in the order RK29_KitCompose.EmitAmmo resolves an ammo row: literal
	//! prefab, else alias - the owning weapon's own ammo table first, the faction alias catalog only
	//! where that table does not name it - else magazine variant through the weapon's well, else the
	//! weapon's default magazine. An alias the weapon's table does name never reaches the catalog:
	//! that row's own prefab, variant or default is the answer. Takes a faction key rather than a
	//! composed kit, so the menu can ask before anything is composed.
	//!
	//! A second statement of the tail RK29_KitCompose.RoundFrom owns, kept apart because this one
	//! must stay silent about what it cannot resolve while the emit path logs a config error.
	static ResourceName ResolveItemPrefabFor(RK29_EntryItem item, ResourceName ownerPrefab,
		RK29_WeaponDef ownerDef, string factionKey, notnull RK29_KitSetup setup)
	{
		if (!item)
			return ResourceName.Empty;

		RK29_EntryGarment garment = RK29_EntryGarment.Cast(item);
		if (garment)
			return GarmentPrefabOf(setup, garment);

		if (item.m_sPrefab != ResourceName.Empty)
			return item.m_sPrefab;

		if (item.m_sAlias != "")
		{
			if (ownerDef && ownerDef.m_aAmmo)
			{
				foreach (RK29_WeaponAmmoDef declared : ownerDef.m_aAmmo)
				{
					if (!declared || declared.m_sAlias != item.m_sAlias)
						continue;
					if (declared.m_sPrefab != ResourceName.Empty)
						return declared.m_sPrefab;
					if (declared.m_sVariant != "")
						return setup.FindMagVariant(RK29_KitCompose.WellsOf(ownerPrefab),
							declared.m_sVariant, factionKey, ownerPrefab);
					return RK29_KitCompose.DefaultMagOf(ownerPrefab);
				}
			}
			return setup.ResolveAlias(item.m_sAlias, factionKey);
		}

		if (item.m_sVariant != "")
			return setup.FindMagVariant(RK29_KitCompose.WellsOf(ownerPrefab), item.m_sVariant,
				factionKey, ownerPrefab);

		return RK29_KitCompose.DefaultMagOf(ownerPrefab);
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
	//! Would this spend overrun the group's budget? False for anything that is not BUDGETED.
	static bool OverBudget(notnull RK29_ResolvedGroup g, int spend)
	{
		return g.m_eKind == RK29_EChoiceKind.BUDGETED && g.m_iBudget > 0 && spend > g.m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	//! Does this spend fall short of the group's floor? False for anything that is not BUDGETED and
	//! for a group that authored none.
	//!
	//! Not a clamp anywhere, and deliberately so: unlike overspending, a short group is left as the
	//! player set it - the counts stand, the preview wears them, and only Apply refuses (see
	//! RK29_LoadoutMenu.RefuseApply). Resetting it to defaults on the way through would fight the
	//! player mid-trade, since emptying one row to fill another passes through short.
	static bool UnderMin(notnull RK29_ResolvedGroup g, int spend)
	{
		return g.m_eKind == RK29_EChoiceKind.BUDGETED && g.m_iBudgetMin > 0
			&& spend < g.m_iBudgetMin;
	}

	//------------------------------------------------------------------------------------------------
	//! A floor above the ceiling is a group nothing could ever satisfy, so the ceiling wins. Said
	//! here once for both the authored pair and whatever an override leaves behind; the lint
	//! complains about the authoring separately, this only keeps the runtime answerable.
	static void ClampBudgetMin(notnull RK29_ResolvedGroup g)
	{
		if (g.m_iBudgetMin > g.m_iBudget)
			g.m_iBudgetMin = g.m_iBudget;
	}

	//------------------------------------------------------------------------------------------------
	//! The first group of this class's offer whose picks fall short of its floor, by id, or "" when
	//! every pool is satisfied. The server's own reading of what the picker refuses to send: the
	//! offer is rebuilt here from the class and the wire, so a hand-made request is measured against
	//! the same numbers the menu measured.
	static string FirstUnderMinGroup(RK29_ClassSetup cls, RK29_KitSetup setup,
		array<ref RK29_ChoicePick> picks)
	{
		if (!cls || !setup)
			return "";

		array<ref RK29_ResolvedGroup> offer = {};
		BuildOffer(cls, setup, picks, offer);
		foreach (RK29_ResolvedGroup g : offer)
		{
			if (g && UnderMin(g, SpendOf(g, picks)))
				return g.m_sId;
		}
		return "";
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
		if (!OverBudget(g, spend))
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

	//------------------------------------------------------------------------------------------------
	//! Which row of a chamber's selector the mark stands on - the one read by the menu, by the cargo
	//! deduction and by the seat order alike, so the three cannot disagree about what is in the gun.
	//!
	//! The picked row while the kit carries any of it. Carrying none of it moves the mark to the
	//! most-carried row on this chamber rather than sending the gun out empty beside full pouches;
	//! ties go to the row listed first. With every row on the chamber at zero there is nowhere to
	//! move, so the mark stays where it is and the chamber is empty - and it re-homes by itself the
	//! moment one of those rows is raised, because the answer is derived on every read and never
	//! written back as a pick.
	//!
	//! The exception is the chamber the player asked to leave empty - LOADED_PICK_EMPTY - which is
	//! never moved. Stored state cannot tell a mark PUT on an empty row from a mark the counts were
	//! emptied UNDER, and those are opposite instructions, so the menu decides it at the click and
	//! writes the answer into the pick.
	static RK29_ResolvedEntry SeatedLoadedEntry(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, array<ref RK29_ChoicePick> picks)
	{
		RK29_ResolvedEntry seated = PickedEntry(loadedGroup, picks);
		if (!seated)
			return null;

		if (CarriedCountOfLoaded(groups, loadedGroup, seated, picks) > 0)
			return seated;

		// read against the seated row's own id: a pick naming an entry the offer no longer has falls
		// back to the default, and the flag must not travel with it onto a row nobody marked
		RK29_ChoicePick pick = FindPick(picks, loadedGroup.m_sId);
		if (pick && pick.m_iCount == LOADED_PICK_EMPTY && pick.m_sEntry == seated.m_sId
			&& !loadedGroup.m_bNeverEmpty)
			return seated;

		RK29_ResolvedEntry fullest = FullestLoadedEntry(groups, loadedGroup, picks);
		if (fullest)
			return fullest;

		return seated;
	}

	//------------------------------------------------------------------------------------------------
	//! m_iCount is inert on an EXCLUSIVE group's pick, and a loaded selector spends it as a flag: 0
	//! is a mark the player put on a row carried zero times while the chamber had stock elsewhere -
	//! a chamber deliberately left empty, which SeatedLoadedEntry then never re-homes. It rides the
	//! wire, since EncodePicks writes any count that is not 1, so a preset keeps an empty chamber
	//! empty. Written by RK29_MenuDetailPanel.OnLoadedToggle and nowhere else.
	//!
	//! Only while that row is still at zero: stocking the row the flag names seats it like any
	//! other, and emptying it again leaves it empty again. The flag is about one row, not the gun.
	static const int LOADED_PICK_EMPTY = 0;

	//------------------------------------------------------------------------------------------------
	//! The most-carried row on one chamber, null when every row feeding it is at zero. Ties go to
	//! the row listed first: the selector's entry order is the row order the player reads. Also the
	//! menu's test for "this chamber has ammo somewhere", which is what separates a mark put on an
	//! empty row from a mark put on a chamber that is empty whatever it names.
	static RK29_ResolvedEntry FullestLoadedEntry(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, array<ref RK29_ChoicePick> picks)
	{
		RK29_ResolvedEntry fullest = null;
		int most = 0;
		foreach (RK29_ResolvedEntry e : loadedGroup.m_aEntries)
		{
			// a blocked row is carried zero times anyway, but CarriedCountOfLoaded answers 1 for a
			// row no group states a total for, and a blocked row must not take the chamber on that
			if (!e || e.m_bBlocked)
				continue;

			int carried = CarriedCountOfLoaded(groups, loadedGroup, e, picks);
			if (carried > most)
			{
				most = carried;
				fullest = e;
			}
		}

		return fullest;
	}

	//------------------------------------------------------------------------------------------------
	//! How many of the chambered row the kit carries, off whichever ammo group on this chamber
	//! offers that row. Zero means an empty chamber. Answers 1 when no group states a total for the
	//! row - nothing says the round is not carried, so it seats. Public for the menu's sake: the
	//! LOADED toggle has to know whether the row under the cursor is carried before it writes.
	static int CarriedCountOfLoaded(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_ResolvedGroup loadedGroup, notnull RK29_ResolvedEntry chosen,
		array<ref RK29_ChoicePick> picks)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || LoadedSiblingOf(groups, g) != loadedGroup)
				continue;

			array<int> counts = {};
			int overspend;
			ResolveCounts(g, picks, counts, overspend);
			foreach (int idx, RK29_ResolvedEntry e : g.m_aEntries)
			{
				if (e && e.m_sId == chosen.m_sId)
					return counts[idx];
			}
		}
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! One item group -> batches, through EmitAmmo so alias/variant/prefab resolution and container
	//! preferences stay one code path. Two shapes: an EXCLUSIVE item group is answered with one
	//! entry, and the counted path would emit nothing for it (an exclusive entry authors no default,
	//! so every count resolves to zero).
	protected static void ApplyItemGroup(notnull RK29_KitStruct kit, notnull RK29_ResolvedGroup g,
		notnull array<ref RK29_ResolvedGroup> groups, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, ResourceName ownerPrefab,
		notnull map<string, int> weaponSlots, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		if (g.m_eKind == RK29_EChoiceKind.EXCLUSIVE)
			ApplyExclusiveItemGroup(kit, g, picks, setup, ownerPrefab);
		else
			ApplyCountedItemGroup(kit, g, groups, picks, setup, ownerPrefab, weaponSlots, outLoadedMags);
	}

	//------------------------------------------------------------------------------------------------
	protected static void ApplyExclusiveItemGroup(notnull RK29_KitStruct kit,
		notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup,
		ResourceName ownerPrefab)
	{
		RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
		if (!chosen)
		{
			// None on a worn slot is a decision, not an absence: the slot is cleared, or the body
			// prefab's own garment would stay on under a picker that says None
			if (g.m_sWornSlot != "")
				kit.m_mClothing.Remove(g.m_sWornSlot);
			return;
		}

		RK29_WeaponAmmo one = RowFor(chosen, 1, g, setup);
		if (!one)
			return;

		array<ref RK29_WeaponAmmo> single = {};
		single.Insert(one);
		RK29_KitCompose.EmitAmmo(kit, ownerPrefab, setup.FindWeaponDef(g.m_sOwnerWeapon),
			single, setup);
	}

	//------------------------------------------------------------------------------------------------
	//! A COUNTED or BUDGETED group's per-entry counts, issued as batches. Takes the whole offer
	//! because a group with a loaded-magazine sibling states totals: the seated magazine comes off
	//! the cargo count here, when one is seated at all. A gun with its own loader takes its rounds
	//! off the count here too, and its order joins outLoadedMags for its Seat to carry out.
	protected static void ApplyCountedItemGroup(notnull RK29_KitStruct kit,
		notnull RK29_ResolvedGroup g, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, ResourceName ownerPrefab,
		notnull map<string, int> weaponSlots, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		array<int> counts = {};
		int overspend;
		ResolveCounts(g, picks, counts, overspend);
		if (overspend > 0)
			Print(string.Format("[RK29] picks for '%1' spend %2/%3 - using the defaults (%4)",
				g.m_sId, overspend, g.m_iBudget, kit.m_sKitName), LogLevel.WARNING);

		// the magazine in the gun is spent from this group, never added on top: a kit that says
		// seven magazines fields seven, one of them loaded. Read after the budget fallback inside
		// ResolveCounts, so the player is held to the total they asked for. The selector is shared
		// by every pool on this chamber; the loop below deducts only when the seated row is ours,
		// so one round leaves one pool. A chamber the gun's loader takes over gives up the loader's
		// rounds below instead, so nothing comes off here; the mark is only remembered for it
		RK29_WeaponLoader loader = LoaderOf(setup, g.m_sOwnerWeapon);
		bool loaderOwned = loader && loader.TakesOver(g.m_eLoadedSeat);
		int seatedIdx = -1;
		RK29_ResolvedGroup loadedGroup = LoadedSiblingOf(groups, g);
		if (loadedGroup)
		{
			RK29_ResolvedEntry seated = SeatedLoadedEntry(groups, loadedGroup, picks);
			if (seated)
			{
				foreach (int candidateIdx, RK29_ResolvedEntry candidate : g.m_aEntries)
				{
					if (candidate && candidate.m_sId == seated.m_sId)
					{
						seatedIdx = candidateIdx;
						break;
					}
				}
			}

			// a row the player took none of gives up nothing - an authored empty chamber - and the
			// guard also keeps the count off -1 with no spares to spend
			if (!loaderOwned && seatedIdx >= 0 && counts[seatedIdx] > 0)
				counts[seatedIdx] = counts[seatedIdx] - 1;
		}

		bool underbarrel = g.m_eLoadedSeat == RK29_ELoadedSeat.UNDERBARREL;
		int loaderSlot;
		if (loaderOwned && weaponSlots.Find(g.m_sOwnerWeapon, loaderSlot)
			&& !HasLoaderOrder(outLoadedMags, loaderSlot, underbarrel))
		{
			RK29_LoadContext ctx = new RK29_LoadContext();
			ctx.m_Setup = setup;
			ctx.m_sWeaponId = g.m_sOwnerWeapon;
			ctx.m_sWeapon = ownerPrefab;
			ctx.m_eSeat = g.m_eLoadedSeat;
			ctx.m_Group = g;
			ctx.m_aCounts = counts;
			ctx.m_iSeatedEntry = seatedIdx;

			// the core does the arithmetic: a loader can only move rounds the player picked
			array<ref RK29_LoadRun> runs = {};
			int capacity = RK29_LoadOrder.CapacityOf(ownerPrefab);
			if (capacity > 0 && RK29_LoadOrder.ReadRuns(g, picks, runs))
			{
				AddSequenceOrder(kit, ctx, runs, capacity, loader, loaderSlot, underbarrel, outLoadedMags);
			}
			else if (loader.PlanLoad(ctx) && counts.IsIndexValid(ctx.m_iEntry))
			{
				int rounds = Math.ClampInt(ctx.m_iRounds, 0, counts[ctx.m_iEntry]);
				counts[ctx.m_iEntry] = counts[ctx.m_iEntry] - rounds;

				// the round the loader's Seat reads its type off; empty when it cannot resolve
				ResourceName round = LoadedRoundOf(kit, ctx, ctx.m_iEntry);
				AddLoaderOrder(outLoadedMags, loaderSlot, loader, rounds, underbarrel, round);
			}
		}

		RK29_WeaponDef ownerDef = setup.FindWeaponDef(g.m_sOwnerWeapon);
		array<ref RK29_WeaponAmmo> ammo = {};
		foreach (int idx, RK29_ResolvedEntry entry : g.m_aEntries)
		{
			if (!entry || counts[idx] <= 0)
				continue;
			RK29_WeaponAmmo row = RowFor(entry, counts[idx], g, setup);
			if (row)
				ammo.Insert(row);
		}

		if (!ammo.IsEmpty())
			RK29_KitCompose.EmitAmmo(kit, ownerPrefab, ownerDef, ammo, setup);
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddSequenceOrder(notnull RK29_KitStruct kit, notnull RK29_LoadContext ctx,
		notnull array<ref RK29_LoadRun> runs, int capacity, notnull RK29_WeaponLoader loader, int slot,
		bool underbarrel, notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags)
	{
		array<int> positions = {};
		RK29_LoadOrder.Plan(ctx, runs, capacity, positions);
		if (positions.IsEmpty())
			return;

		array<ResourceName> sequence = {};
		foreach (int entry : positions)
		{
			sequence.Insert(LoadedRoundOf(kit, ctx, entry));
		}

		RK29_LoadedPick order = AddLoaderOrder(loadedMags, slot, loader, sequence.Count(), underbarrel,
			sequence[0]);
		order.m_aSequence = sequence;
	}

	//------------------------------------------------------------------------------------------------
	protected static ResourceName LoadedRoundOf(notnull RK29_KitStruct kit, notnull RK29_LoadContext ctx,
		int entry)
	{
		if (!ctx.m_Group.m_aEntries.IsIndexValid(entry))
			return ResourceName.Empty;

		RK29_ResolvedEntry loadedEntry = ctx.m_Group.m_aEntries[entry];
		RK29_EntryItem loadedItem;
		if (loadedEntry)
			loadedItem = RK29_EntryItem.Cast(loadedEntry.m_Def);
		if (!loadedItem)
			return ResourceName.Empty;

		return ResolveItemPrefabFor(loadedItem, ctx.m_sWeapon,
			ctx.m_Setup.FindWeaponDef(ctx.m_sWeaponId), kit.m_sFactionKey, ctx.m_Setup);
	}

	//------------------------------------------------------------------------------------------------
	//! The prefab one attachment group answers with, gated by what the group's own weapon accepts;
	//! an ownerless group gates against the primary. Empty for a deliberate None, an unresolvable
	//! pick, and anything the gun refuses alike - the caller cannot tell those apart.
	protected static ResourceName ResolveAttachmentChoice(notnull RK29_KitStruct kit,
		notnull RK29_ResolvedGroup g, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, ResourceName ownerPrefab)
	{
		// the menu greys a blocked row rather than removing it, so a stale pick can still name it.
		// It falls to the default, as ApplyExclusiveItemGroup's does: the menu drops the pick and
		// previews the default, so answering None here would clear a seat the player saw filled
		RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
		if (!chosen)
			return ResourceName.Empty;

		RK29_EntryAttachment att = RK29_EntryAttachment.Cast(chosen.m_Def);
		if (!att)
			return ResourceName.Empty;

		RK29_AttachmentDef def = setup.FindAttachmentDef(att.m_sAttachment);
		if (!def || def.m_sPrefab == ResourceName.Empty)
		{
			Print(string.Format("[RK29] config ERROR - attachment '%1' has no catalog prefab"
				+ " (%2)", att.m_sAttachment, kit.m_sKitName), LogLevel.ERROR);
			return ResourceName.Empty;
		}

		ResourceName gun = ownerPrefab;
		if (gun == ResourceName.Empty)
			gun = kit.m_sPrimaryWeapon;

		// WeaponRejectsAttachment answers all three refusals: no seat, obstructed, prerequisite
		// missing
		if (RK29_KitCompose.WeaponRejectsAttachment(gun, def.m_sPrefab))
		{
			Print(string.Format("[RK29] attachment '%1' dropped - %2 cannot mount it (%3)",
				att.m_sAttachment, RK29_ItemNames.Get(gun), kit.m_sKitName), LogLevel.WARNING);
			return ResourceName.Empty;
		}

		return def.m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! A prefab standing for this group's seat rather than for any answer to it: the first entry
	//! whose attachment definition resolves. Never mounted or carried - the apply pass asks
	//! FindSeatFor where it would go. Only a None needs it; a named attachment is its own probe.
	//!
	//! A prefab and not a declared slot-type string, because a string can be left empty, misspelt or
	//! pointed at the wrong family (smaw_optics did exactly that). Empty when the group offers no
	//! resolvable attachment, which callers read as "no seat to speak of".
	protected static ResourceName SeatProbeOf(notnull RK29_ResolvedGroup g, notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryAttachment att = RK29_EntryAttachment.Cast(e.m_Def);
			if (!att)
				continue;

			RK29_AttachmentDef def = setup.FindAttachmentDef(att.m_sAttachment);
			if (def && def.m_sPrefab != ResourceName.Empty)
				return def.m_sPrefab;
		}
		return ResourceName.Empty;
	}

	//============================================================================================
	// Weapon slots
	//============================================================================================

	//------------------------------------------------------------------------------------------------
	static ResourceName WeaponPrefabOfId(notnull RK29_KitSetup setup, string id, string factionKey)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(id);
		if (!def)
		{
			// ComplainOnce, not Print: the menu runs this per weapon group on every pick
			ComplainOnce(string.Format("[RK29] config ERROR - weapon id '%1' is not in the weapon"
				+ " catalog", id), LogLevel.ERROR);
			return ResourceName.Empty;
		}
		if (def.m_aPerFaction)
		{
			foreach (RK29_WeaponFactionPrefab entry : def.m_aPerFaction)
			{
				if (entry && RK29_KitSetup.NamesFaction(entry.m_aFactionKeys, factionKey))
					return entry.m_sPrefab;
			}
		}
		return def.m_sPrefab;
	}

	//------------------------------------------------------------------------------------------------
	//! Which body slot each weapon group claims, keyed by group id - the same walk ClaimWeaponSlots
	//! makes, for a caller that wants the answer without the kit. Deliberately not folded into it:
	//! that one also dresses the kit, keys by weapon id and logs, while this runs on every keystroke
	//! and must stay silent. outWeaponIdSlots optionally returns weapon id -> slot, first claim wins
	//! as Apply records it. A group is absent wherever Apply would have skipped it, unless
	//! includeBareAnswers says otherwise - see the second pass.
	static void BuildWeaponSlotMap(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string factionKey,
		notnull map<string, int> outSlots, map<string, int> outWeaponIdSlots = null,
		bool includeBareAnswers = false)
	{
		array<int> claimed = {};

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsWeaponGroup())
				continue;

			RK29_ResolvedEntry chosen = ExclusiveAnswer(g, picks);
			if (!chosen)
				continue;

			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
			if (!weaponEntry)
				continue;

			ResourceName prefab = WeaponPrefabOfId(setup, weaponEntry.m_sWeapon, factionKey);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = ClaimSlot(prefab, claimed);
			if (slot < 0)
				continue;

			outSlots.Set(g.m_sId, slot);

			if (outWeaponIdSlots && !outWeaponIdSlots.Contains(weaponEntry.m_sWeapon))
				outWeaponIdSlots.Set(weaponEntry.m_sWeapon, slot);
		}

		MapBareWeaponGroups(groups, picks, setup, factionKey, includeBareAnswers, claimed, outSlots);
	}

	//------------------------------------------------------------------------------------------------
	//! DISPLAY ONLY: the slot a group answering None still speaks for. A weapon group that allows
	//! None claims nothing when it is answered that way, which would cost the picker the caption
	//! naming the slot ("SIDEARM") and sort the row into the slotless sink at the bottom. The seat
	//! its own entries would have taken stands in.
	//!
	//! Runs after every real claim and never touches outWeaponIdSlots: no weapon is in the kit, so a
	//! bare group must not take the slot a gun actually fills, and nothing keyed by weapon id may
	//! learn of one that was never issued.
	protected static void MapBareWeaponGroups(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string factionKey,
		bool includeBareAnswers, notnull array<int> claimed, notnull map<string, int> outSlots)
	{
		if (!includeBareAnswers)
			return;

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsWeaponGroup() || !g.NoneAllowed())
				continue;
			if (outSlots.Contains(g.m_sId))
				continue;

			RK29_ResolvedEntry stand = g.FirstUnblockedEntry();
			if (!stand)
				continue;
			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(stand.m_Def);
			if (!weaponEntry)
				continue;

			ResourceName prefab = WeaponPrefabOfId(setup, weaponEntry.m_sWeapon, factionKey);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = ClaimSlot(prefab, claimed);
			if (slot < 0)
				continue;

			outSlots.Set(g.m_sId, slot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The body slot a weapon dresses, from its merged WeaponSlotType: "secondary" is the sidearm
	//! slot, "primary" takes the first unclaimed rifle slot (0 then 1) in offer order. Returns -1
	//! when there is nowhere to go.
	//!
	//! A throwable is not a weapon entry - grenades are issued through item groups and primed into
	//! the throwable slot by the apply pass. A throwable weapon definition claiming the grenade slot
	//! here got spawned a second time on top of the primed one; refused with a config error now.
	protected static int ClaimSlot(ResourceName weapon, notnull array<int> claimed)
	{
		string slotType = SlotTypeOf(weapon);
		if (slotType == "grenade" || slotType == "throwable")
		{
			// the message carries the weapon, so ComplainOnce's ledger keys per weapon
			ComplainOnce(string.Format("[RK29] config ERROR - weapon definition '%1' is a throwable;"
				+ " grenades are item groups, not weapon entries - it is not equipped",
				weapon), LogLevel.ERROR);
			return -1;
		}
		if (slotType != "secondary")
			slotType = "primary";

		int slot = RK29_KitCompose.FreeWeaponSlot(slotType, claimed);
		if (slot >= 0)
			claimed.Insert(slot);
		return slot;
	}

	//------------------------------------------------------------------------------------------------
	//! Merged WeaponSlotType off the weapon prefab (Weapon_Base authors "primary", handguns
	//! "secondary"); a prefab with no weapon component, or one that will not load, reads as primary.
	protected static string SlotTypeOf(ResourceName weapon)
	{
		string slotType = RK29_KitCompose.WeaponSlotTypeOf(weapon);
		if (slotType == "")
			return "primary";
		return slotType;
	}
}
