//------------------------------------------------------------------------------------------------
//! Walks over the whole config that several checks share.
//------------------------------------------------------------------------------------------------
class RK29_LintContext
{
	//------------------------------------------------------------------------------------------------
	static void CollectNamed(array<string> ids, notnull array<string> outNamed)
	{
		if (!ids)
			return;

		foreach (string id : ids)
		{
			if (id != "" && !outNamed.Contains(id))
				outNamed.Insert(id);
		}
	}

	//------------------------------------------------------------------------------------------------
	static RK29_SideKit FirstKitOf(notnull RK29_KitSetup setup, string side)
	{
		foreach (RK29_SideKit sideKit : setup.m_aKits)
		{
			if (sideKit && sideKit.m_sSideFactionKey == side)
				return sideKit;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The definition behind an element of a gear set: the catalog group a *Ref names, else itself.
	static RK29_ChoiceGroup DefinitionOf(notnull RK29_KitSetup setup, RK29_ChoiceGroup g)
	{
		if (!g)
			return null;
		if (g.RefId() != "")
			return setup.FindChoiceGroup(g.RefId());
		return g;
	}

	//------------------------------------------------------------------------------------------------
	protected static RK29_EntryNone FindNoneEntry(notnull RK29_ChoiceGroup def, string factionKey)
	{
		RK29_ItemGroup item = RK29_ItemGroup.Cast(def);
		if (item && item.m_eKind != RK29_EChoiceKind.EXCLUSIVE)
			return null;
		if (!def.m_aEntries || RK29_GearSetGroup.Cast(def))
			return null;

		foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
		{
			RK29_EntryNone noneEntry = RK29_EntryNone.Cast(e);
			if (!noneEntry || !noneEntry.m_bEnabled)
				continue;
			if (RK29_KitResolve.EntryServesFaction(noneEntry, factionKey))
				return noneEntry;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	static bool HoldsId(notnull RK29_ChoiceGroup g, string id)
	{
		if (g.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
			{
				if (e && RK29_KitResolve.EntryIdOf(e) == id)
					return true;
			}
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Every list written down: the catalog's, then those written inline.
	static void CollectAllLists(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> outLists, notnull array<string> outHomes,
		notnull array<string> outInlineWhere)
	{
		foreach (RK29_ChoiceGroup g : setup.m_aChoiceGroups)
		{
			if (!g)
				continue;
			outLists.Insert(g);
			outHomes.Insert(HOME_CATALOG);
			outInlineWhere.Insert("");
		}

		array<RK29_ChoiceGroup> inlineGroups = {};
		array<string> inlineWhere = {};
		CollectInlineGroups(setup, inlineGroups, inlineWhere);
		foreach (int i, RK29_ChoiceGroup inlined : inlineGroups)
		{
			outLists.Insert(inlined);
			outHomes.Insert(HOME_INLINE);
			outInlineWhere.Insert(inlineWhere[i]);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Every group authored somewhere other than a catalog's top level, with where at the same index
	//! ("gear set 'tow'"): what a gear set writes inline. *Refs are skipped: they carry no entries and
	//! their targets are swept with the catalogs.
	protected static void CollectInlineGroups(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> outGroups, notnull array<string> outWhere)
	{
		foreach (RK29_ChoiceGroup catalogGroup : setup.m_aChoiceGroups)
			CollectGearSetInlineGroups(catalogGroup, outGroups, outWhere);
	}

	//------------------------------------------------------------------------------------------------
	//! The groups the gear sets of one gear set group write inline.
	protected static void CollectGearSetInlineGroups(RK29_ChoiceGroup g,
		notnull array<RK29_ChoiceGroup> outGroups, notnull array<string> outWhere)
	{
		if (!RK29_GearSetGroup.Cast(g) || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
			if (!gearSet || !gearSet.m_aGroups)
				continue;
			foreach (RK29_ItemGroup setGroup : gearSet.m_aGroups)
			{
				if (!setGroup || setGroup.RefId() != "")
					continue;
				outGroups.Insert(setGroup);
				outWhere.Insert("gear set '" + gearSet.m_sId + "'");
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Whether two names in front of a list can mean one gun.
	static bool SameGunAxis(notnull RK29_KitSetup setup, string a, string b)
	{
		if (a == b)
			return true;

		if (a == "" || b == "")
			return false;

		foreach (RK29_WeaponDef def : setup.m_aWeaponDefs)
		{
			if (!def)
				continue;
			RK29_GunNames names = setup.GunNames(def.m_sId);
			if (names && names.Has(a) && names.Has(b))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static bool SideHasRole(notnull RK29_KitSetup setup, string factionKey, string role)
	{
		if (role == "")
			return false;

		foreach (RK29_SideKit sideKit : setup.m_aKits)
		{
			if (sideKit && sideKit.m_sSideFactionKey == factionKey && RK29_KitTags.RoleOf(sideKit) == role)
				return true;
		}
		return false;
	}

	static const string HOME_CATALOG = "catalog";
	static const string HOME_INLINE = "inline";

	//------------------------------------------------------------------------------------------------
	static bool IsAmmoList(notnull RK29_KitSetup setup, string groupId)
	{
		foreach (RK29_AmmoRow row : setup.m_aAmmoRows)
		{
			if (row && RK29_AmmoRow.GroupIdOf(row.m_sId) == groupId)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the list of that id holds that entry for that side.
	static bool DefinitionHolds(notnull RK29_ChoiceGroup def, string groupId,
		string entryId, string factionKey)
	{
		if (def.m_sId != groupId)
			return false;
		if (entryId == "" || HoldsForSide(def, entryId, factionKey))
			return true;
		return entryId == RK29_KitResolve.NONE_ENTRY && FindNoneEntry(def, factionKey) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HoldsForSide(notnull RK29_ChoiceGroup def, string entryId, string factionKey)
	{
		if (!def.m_aEntries)
			return false;

		foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
		{
			if (e && e.m_bEnabled && !RK29_EntryNone.Cast(e)
				&& RK29_KitResolve.EntryIdOf(e) == entryId
				&& RK29_KitResolve.EntryServesFaction(e, factionKey))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	static string WhyMissed(notnull RK29_KitSetup setup, string path)
	{
		string weaponId, groupId, entryId;
		RK29_OfferPath.SplitTarget(path, weaponId, groupId, entryId);
		if (weaponId == "" || NamesAGun(setup, weaponId))
			return RK29_LintContents.NO_KIT_HAS_IT;
		return string.Format(", but '%1' is not a gun's name: %2", weaponId,
			WhyUnknown(setup, weaponId, RK29_LintAttachments.FIT_GUNS));
	}

	//------------------------------------------------------------------------------------------------
	static bool NamesAGun(notnull RK29_KitSetup setup, string name)
	{
		foreach (RK29_WeaponDef def : setup.m_aWeaponDefs)
		{
			if (!def)
				continue;
			RK29_GunNames names = setup.GunNames(def.m_sId);
			if (names && names.Has(name))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! What to write instead of a name nothing has, for a setting that wants FIT_GUNS, FIT_ATTACHMENTS
	//! or either.
	static string WhyUnknown(notnull RK29_KitSetup setup, string name, int wanted)
	{
		string asList = RK29_GunNames.LIST + name;
		if (setup.FitRules().IsList(asList)
			&& (wanted == RK29_LintAttachments.FIT_ONE_KIND || NamesAGun(setup, asList) == (wanted == RK29_LintAttachments.FIT_GUNS)))
			return string.Format("write '%1' for the list", asList);
		if (wanted != RK29_LintAttachments.FIT_GUNS && setup.FitRules().IsList(RK29_FitRuleIndex.GROUP + name))
			return string.Format("write '%1%2' for the attachment group", RK29_FitRuleIndex.GROUP, name);
		if (wanted != RK29_LintAttachments.FIT_ATTACHMENTS && NamesAGun(setup, RK29_GunNames.TAG + name))
			return string.Format("write '%1%2' for every gun with that tag or type", RK29_GunNames.TAG, name);
		if (setup.FitRules().IsList(name))
			return "no gun is in that list";
		if (name.StartsWith(RK29_GunNames.LIST))
			return "RK29_FitRules.conf has no such list";
		if (name.StartsWith(RK29_FitRuleIndex.GROUP))
			return "RK29_Attachments.conf has no such group";
		if (name.StartsWith(RK29_GunNames.TAG))
			return "no gun has that tag or type";
		if (wanted == RK29_LintAttachments.FIT_GUNS && setup.FindAttachmentDef(name))
			return "that is an attachment, not a gun";
		if (wanted == RK29_LintAttachments.FIT_GUNS)
			return "there is no gun with that id";
		if (wanted == RK29_LintAttachments.FIT_ATTACHMENTS)
			return "there is no attachment with that id";
		return "there is no gun or attachment with that id";
	}

	//------------------------------------------------------------------------------------------------
	static void CollectWeaponIds(notnull RK29_ChoiceGroup g, notnull array<string> outIds)
	{
		if (!g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			RK29_EntryWeapon w = RK29_EntryWeapon.Cast(e);
			if (!w || w.m_sWeapon == "")
				continue;
			if (!outIds.Contains(w.m_sWeapon))
				outIds.Insert(w.m_sWeapon);
		}
	}
}
