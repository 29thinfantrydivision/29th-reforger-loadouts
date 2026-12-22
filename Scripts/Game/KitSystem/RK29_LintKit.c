//------------------------------------------------------------------------------------------------
//! What one kit reaches: its groups, its guns and its gear sets.
//------------------------------------------------------------------------------------------------
class RK29_LintKit
{
	//------------------------------------------------------------------------------------------------
	static void CollectSlotDefs(notnull RK29_KitSetup setup,
		notnull array<RK29_OverrideSubstitute> subs, notnull RK29_SlotGuns slot,
		notnull array<RK29_WeaponDef> outGuns)
	{
		string slotId;
		if (!RK29_KitOverrides.SubstitutedGroupId(subs, null, slot.m_sId, slotId))
			return;

		array<string> gunIds = {};
		RK29_LintContext.CollectWeaponIds(slot, gunIds);
		foreach (string gunId : gunIds)
		{
			RK29_WeaponDef wdef = setup.FindWeaponDef(gunId);
			if (wdef && !outGuns.Contains(wdef))
				outGuns.Insert(wdef);
		}
	}

	//------------------------------------------------------------------------------------------------
	static string SubstitutedOnGun(notnull RK29_KitSetup setup,
		notnull array<RK29_OverrideSubstitute> subs, notnull RK29_WeaponDef wdef, string groupId)
	{
		string useId;
		if (!RK29_KitOverrides.SubstitutedGroupId(subs, setup.GunNames(wdef.m_sId), groupId, useId))
			return "";
		return useId;
	}

	//------------------------------------------------------------------------------------------------
	//! Every gear set the kit can offer: those in the gear set lists it names, after substitution,
	//! and those its overrides add.
	static void CollectKitGearSets(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, notnull array<RK29_EntryGearSet> outSets)
	{
		RK29_KitComposition comp = sideKit.Composition();
		if (!comp)
			return;

		array<RK29_OverrideSubstitute> subs = {};
		RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);
		array<RK29_ChoiceGroup> groups = {};
		CollectKitGroups(setup, comp, subs, groups);
		foreach (RK29_ChoiceGroup def : groups)
		{
			if (!RK29_GearSetGroup.Cast(def) || !def.m_aEntries)
				continue;
			foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
			{
				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
				if (gearSet && gearSet.m_sId != "")
					outSets.Insert(gearSet);
			}
		}

		array<RK29_Override> overrides = {};
		RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
		array<RK29_ChoiceEntryBase> added = {};
		CollectAddedEntries(setup, overrides, added);
		foreach (RK29_ChoiceEntryBase addedEntry : added)
		{
			RK29_EntryGearSet addedSet = RK29_EntryGearSet.Cast(addedEntry);
			if (addedSet && addedSet.m_sId != "" && !outSets.Contains(addedSet))
				outSets.Insert(addedSet);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a target names the variant pick a gear set synthesizes, for some set this kit can
	//! offer. Such a group is in no catalog and no composition, like a gun's ammunition.
	static bool IsGearSetVariantGroup(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, string groupId)
	{
		array<RK29_EntryGearSet> sets = {};
		CollectKitGearSets(setup, sideKit, sets);
		foreach (RK29_EntryGearSet gearSet : sets)
		{
			if (gearSet.m_aVariants && !gearSet.m_aVariants.IsEmpty()
				&& RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId) == groupId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The inline group a gear set this kit can offer writes under this id, else null. A set's
	//! reference names a catalog group, which the catalog lookup answers for.
	protected static RK29_ChoiceGroup FindGearSetInlineGroup(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, string groupId)
	{
		array<RK29_EntryGearSet> sets = {};
		CollectKitGearSets(setup, sideKit, sets);
		foreach (RK29_EntryGearSet gearSet : sets)
		{
			if (!gearSet.m_aGroups)
				continue;
			foreach (RK29_ItemGroup authored : gearSet.m_aGroups)
			{
				if (authored && authored.RefId() == ""
					&& RK29_KitResolve.GearSetGroupIdOf(gearSet.m_sId, authored) == groupId)
					return authored;
			}
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	static void CollectKitGroups(notnull RK29_KitSetup setup, notnull RK29_KitComposition comp,
		notnull array<RK29_OverrideSubstitute> subs, notnull array<RK29_ChoiceGroup> outGroups)
	{
		array<RK29_ChoiceGroup> slots = {};
		comp.CollectSlots(slots);
		foreach (RK29_ChoiceGroup slot : slots)
		{
			string slotUseId;
			if (!RK29_KitOverrides.SubstitutedGroupId(subs, null, slot.m_sId, slotUseId))
				continue;
			RK29_ChoiceGroup slotDef = slot;
			if (slotUseId != slot.m_sId)
				slotDef = setup.FindChoiceGroup(slotUseId);
			if (slotDef)
				outGroups.Insert(slotDef);
		}

		array<string> names = {};
		comp.CollectListNames(names);
		foreach (string listId : names)
		{
			string useId;
			if (!RK29_KitOverrides.SubstitutedGroupId(subs, null, listId, useId))
				continue;
			RK29_ChoiceGroup def = setup.FindChoiceGroup(useId);
			if (def)
				outGroups.Insert(def);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The authored definition a target names: a catalog group, one of the kit's slots, or one a gear
	//! set the kit can offer declares inline. All are legal targets. Null when the kit offers no such
	//! group.
	static RK29_ChoiceGroup FindAuthoredGroup(notnull RK29_KitSetup setup,
		notnull RK29_SideKit sideKit, string groupId)
	{
		RK29_ChoiceGroup found = setup.FindChoiceGroup(groupId);
		if (found)
			return found;

		RK29_KitComposition comp = sideKit.Composition();
		if (!comp)
			return null;

		RK29_SlotClothes clothes = comp.FindClothes(groupId);
		if (clothes)
			return clothes;

		array<RK29_ChoiceGroup> slots = {};
		comp.CollectSlots(slots);
		foreach (RK29_ChoiceGroup slot : slots)
		{
			if (slot.m_sId == groupId)
				return slot;
		}
		return FindGearSetInlineGroup(setup, sideKit, groupId);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a target names something this kit can offer under some pick: in its own lists, in what
	//! any gun it fields brings, or in what any gear set it holds brings. True where content this
	//! session does not run leaves the answer open.
	static bool KitReaches(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull array<ref RK29_ResolvedGroup> own, notnull array<RK29_OverrideSubstitute> subs,
		string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);

		if (weaponId == "")
		{
			RK29_ResolvedGroup g = RK29_OfferPath.FindGroupOwnedBy(own, "", groupId);
			if (g)
				return OwnGroupHolds(g, groupId, entryId);
			if (IsListUnloaded(setup, sideKit, groupId))
				return true;
		}

		foreach (RK29_ResolvedGroup picks : own)
		{
			if (!picks.IsWeaponGroup() && !picks.IsGearSetGroup())
				continue;
			if (picks.m_bShed)
				return true;
			foreach (RK29_ResolvedEntry e : picks.m_aEntries)
			{
				RK29_EntryWeapon gun = RK29_EntryWeapon.Cast(e.m_Def);
				if (gun && RK29_OfferPath.TargetsWeapon(weaponId, setup.GunNames(gun.m_sWeapon))
					&& GunReaches(setup, sideKit, subs, gun.m_sWeapon, picks.m_aAttachmentKinds, groupId,
					entryId))
					return true;

				RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e.m_Def);
				if (gearSet && weaponId == "" && GearSetReaches(setup, gearSet, groupId, entryId)
					&& (groupId != RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId)
					|| !IsTakenOut(setup, sideKit, null, groupId, entryId)))
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Such a list is never offered, so nothing the kit resolves to tells it from one the kit lacks.
	protected static bool IsListUnloaded(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		string groupId)
	{
		string factionKey = sideKit.m_sSideFactionKey;
		RK29_ChoiceGroup def = FindAuthoredGroup(setup, sideKit, groupId);
		if (!def || !def.m_aEntries)
			return false;

		bool any = false;
		foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
		{
			if (!e || !e.m_bEnabled || RK29_EntryNone.Cast(e)
				|| !RK29_KitResolve.EntryServesFaction(e, factionKey))
				continue;
			if (!RK29_GroupResolver.IsEntryUnloaded(e, factionKey, setup))
				return false;
			any = true;
		}
		return any;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OwnGroupHolds(notnull RK29_ResolvedGroup g, string groupId, string entryId)
	{
		if (entryId == "" || g.m_bShed)
			return true;
		if (entryId == RK29_KitResolve.NONE_ENTRY)
			return g.m_bAllowEmpty;

		RK29_ResolvedEntry e = g.FindEntry(entryId);
		return e && RK29_OfferPath.TargetReaches(g, e, groupId, "");
	}

	//------------------------------------------------------------------------------------------------
	protected static bool GunReaches(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull array<RK29_OverrideSubstitute> subs, string gunId, array<string> slotKinds,
		string groupId, string entryId)
	{
		RK29_WeaponDef def = setup.FindWeaponDef(gunId);
		if (!def)
			return false;

		string load = RK29_KitResolve.LoadOf(sideKit.Composition());
		array<string> rows = {};
		RK29_AmmoOffer.RowsOf(setup, sideKit, def, rows);
		foreach (string row : rows)
		{
			if (RK29_AmmoRow.GroupIdOf(row) != groupId)
				continue;
			RK29_AmmoOffer offer = RK29_AmmoOffer.Make(setup, sideKit, def, row, load);
			if (offer && RK29_LintContext.DefinitionHolds(offer.m_Group, groupId, entryId, sideKit.m_sSideFactionKey))
				return true;
		}

		array<string> offered = {};
		RK29_LintContext.CollectNamed(slotKinds, offered);
		foreach (string refId : offered)
		{
			string useId;
			if (!RK29_KitOverrides.SubstitutedGroupId(subs, setup.GunNames(gunId), refId, useId))
				continue;
			RK29_ChoiceGroup g = setup.FindChoiceGroup(useId);
			if (g && g.m_bEnabled && RK29_LintContext.DefinitionHolds(g, groupId, entryId, sideKit.m_sSideFactionKey))
				return !IsTakenOut(setup, sideKit, setup.GunNames(gunId), groupId, entryId);
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the kit's m_aContents take that entry out of a list a gun or a gear set brings. Nothing
	//! can be added to those, so the order of the changes does not matter.
	protected static bool IsTakenOut(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		RK29_GunNames gun, string groupId, string entryId)
	{
		if (entryId == "")
			return false;

		array<RK29_Override> overrides = {};
		RK29_KitOverrides.CollectOverrides(sideKit, sideKit.Composition(), setup,
			overrides);
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aContents)
				continue;
			foreach (RK29_OverrideContents change : step.m_aContents)
			{
				if (!change || !change.m_aRemove || !change.m_aRemove.Contains(entryId))
					continue;
				string weaponId, changedId, noEntry;
				RK29_OfferPath.SplitTarget(change.m_sGroup, weaponId, changedId, noEntry);
				if (changedId == groupId && noEntry == "" && RK29_OfferPath.TargetsWeapon(weaponId, gun))
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool GearSetReaches(notnull RK29_KitSetup setup,
		notnull RK29_EntryGearSet gearSet, string groupId, string entryId)
	{
		array<string> ids = {};
		RK29_KitResolve.GearSetGroupIdsOf(gearSet, ids);
		if (!ids.Contains(groupId))
			return false;
		if (entryId == "")
			return true;
		if (groupId != RK29_KitResolve.GearSetVariantIdOf(gearSet.m_sId))
			return RK29_LintGearSets.SetGroupHasRow(setup, gearSet, groupId, entryId, true);
		if (!gearSet.m_aVariants)
			return false;

		foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
		{
			if (v && v.m_sId == entryId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! What the overrides' m_aContents put into lists, whichever side each entry is for.
	protected static void CollectAddedEntries(notnull RK29_KitSetup setup,
		notnull array<RK29_Override> overrides, notnull array<RK29_ChoiceEntryBase> outEntries)
	{
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aContents)
				continue;

			foreach (RK29_OverrideContents change : step.m_aContents)
			{
				if (!change || !change.m_aAdd)
					continue;

				foreach (string what : change.m_aAdd)
				{
					string weaponId, listId, entryId;
					RK29_OfferPath.SplitTarget(what, weaponId, listId, entryId);
					RK29_ChoiceGroup from = setup.FindChoiceGroup(listId);
					if (!from || !from.m_aEntries)
						continue;

					foreach (RK29_ChoiceEntryBase e : from.m_aEntries)
					{
						if (e && (entryId == "" || RK29_KitResolve.EntryIdOf(e) == entryId))
							outEntries.Insert(e);
					}
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static void CollectOwnGroups(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull RK29_KitComposition comp, notnull array<ref RK29_ResolvedGroup> outGroups)
	{
		array<RK29_Override> overrides = {};
		RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
		array<RK29_OverrideSubstitute> subs = {};
		RK29_KitOverrides.CollectSubstitutions(sideKit, comp, setup, subs);
		RK29_TagsOff withheld = new RK29_TagsOff();
		RK29_OfferBuilder.CollectKitOwnGroups(sideKit, comp, overrides, subs, setup, withheld, outGroups);
		RK29_OverrideVerbs.ApplyContents(overrides, setup, withheld, sideKit.m_sSideFactionKey, outGroups);
	}

	//------------------------------------------------------------------------------------------------
	static bool AnyoneCanWear(notnull RK29_ResolvedGroup g)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (e && e.m_Def && !e.m_Def.m_bDonorOnly)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static void LoadAncestors(ResourceName composition,
		notnull array<ref RK29_KitComposition> outComps, notnull array<ResourceName> outFiles)
	{
		Resource res = Resource.Load(composition);
		if (!res.IsValid())
			return;

		BaseContainer up = res.GetResource().ToBaseContainer().GetAncestor();
		while (up)
		{
			RK29_KitComposition comp = RK29_KitComposition.Cast(
				BaseContainerTools.CreateInstanceFromContainer(up));
			if (!comp)
				return;
			outComps.Insert(comp);
			outFiles.Insert(up.GetResourceName());
			up = up.GetAncestor();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every group reference a kit can make, spelled the way an override target spells it: "group"
	//! for a kit-level one, "weapon:group" for one a gun brings - the attachment lists of the slot
	//! offering it. Not chased: a weapon slot a substitution itself
	//! replaces.
	static void CollectGroupRefs(notnull RK29_KitSetup setup, notnull RK29_SideKit sideKit,
		notnull RK29_KitComposition comp, notnull array<string> outRefs)
	{
		array<string> weaponIds = {};
		map<string, ref array<string>> kindsByGun = new map<string, ref array<string>>();

		array<string> names = {};
		comp.CollectListNames(names);
		foreach (string listId : names)
		{
			if (!outRefs.Contains(listId))
				outRefs.Insert(listId);
		}

		array<RK29_ChoiceGroup> stated = {};
		comp.CollectSlots(stated);
		foreach (RK29_ChoiceGroup g : stated)
		{
			if (g.m_sId == "")
				continue;
			if (!outRefs.Contains(g.m_sId))
				outRefs.Insert(g.m_sId);

			RK29_SlotGuns slot = RK29_SlotGuns.Cast(g);
			if (!slot)
				continue;
			array<string> gunIds = {};
			RK29_LintContext.CollectWeaponIds(slot, gunIds);
			foreach (string gunId : gunIds)
			{
				if (!weaponIds.Contains(gunId))
					weaponIds.Insert(gunId);
				RK29_LintAttachments.AddKinds(gunId, slot.m_aAttachments, kindsByGun);
			}
		}

		array<RK29_Override> overrides = {};
		RK29_KitOverrides.CollectOverrides(sideKit, comp, setup, overrides);
		foreach (RK29_Override step : overrides)
		{
			if (!step.m_aAddGroups)
				continue;
			foreach (string addId : step.m_aAddGroups)
			{
				if (!outRefs.Contains(addId))
					outRefs.Insert(addId);
			}
		}

		foreach (string wid : weaponIds)
		{
			RK29_WeaponDef wdef = setup.FindWeaponDef(wid);
			if (!wdef)
				continue;

			array<string> named = {};
			RK29_LintContext.CollectNamed(kindsByGun.Get(wid), named);
			foreach (string gid : named)
			{
				AppendGroupRef(outRefs, wid, gid);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AppendGroupRef(notnull array<string> outRefs, string weaponId, string groupId)
	{
		string path = weaponId + ":" + groupId;
		if (!outRefs.Contains(path))
			outRefs.Insert(path);
	}
}
