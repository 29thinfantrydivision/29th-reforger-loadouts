//------------------------------------------------------------------------------------------------
//! Checks on tags, versions and ids.
//------------------------------------------------------------------------------------------------
class RK29_LintNames
{
	//------------------------------------------------------------------------------------------------
	//! The wire RK29_TagRules sends splits on ':' and ';', so neither may sit in a tag or a role.
	static void VerifyTags(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		array<string> seen = {};
		foreach (RK29_TagDef def : setup.m_Tags.m_aAll)
		{
			if (!def)
				continue;
			string place = "tag '" + def.m_sId + "'";
			if (seen.Contains(def.m_sId))
				RK29_LintReport.Complain(place + " is written twice in the tag catalog", said);
			seen.Insert(def.m_sId);
			RK29_LintReport.ComplainIfBadName(def.m_sId, place, said);
			if (!def.m_aAlsoReaches)
				continue;

			array<string> inside = {};
			if (def.m_aContains)
			{
				foreach (RK29_TagDef inner : def.m_aContains)
				{
					if (inner)
						RK29_KitTags.Expand(setup, inner.m_sId, inside);
				}
			}

			array<string> reached = {};
			foreach (string other : def.m_aAlsoReaches)
			{
				if (other == def.m_sId || !RK29_KitTags.IsKnown(setup, other))
				{
					RK29_LintReport.Complain(string.Format("%1 also reaches '%2', which is not another tag", place, other), said);
					continue;
				}
				if (inside.Contains(other))
					RK29_LintReport.Complain(string.Format("%1 also reaches '%2', which is inside it already", place, other), said);
				RK29_KitTags.Expand(setup, other, reached);
			}
			if (reached.Contains(def.m_sId))
				RK29_LintReport.Complain(place + " reaches itself again through the tags it also reaches", said);
		}

		array<string> carried = {};
		foreach (RK29_WeaponDef weapon : setup.m_Weapons.m_aAll)
		{
			if (weapon)
				ComplainIfUnknownTags(setup, weapon.m_aTags, "gun '" + weapon.m_sId + "'", carried, said);
		}
		foreach (RK29_AttachmentDef att : setup.m_Attachments.m_aAll)
		{
			if (att)
				ComplainIfUnknownTags(setup, att.m_aTags, "attachment '" + att.m_sId + "'", carried, said);
		}
		foreach (RK29_GarmentDef garment : setup.m_Garments.m_aAll)
		{
			if (garment)
				ComplainIfUnknownTags(setup, garment.m_aTags, "garment '" + garment.m_sId + "'", carried, said);
		}
		foreach (RK29_ItemAlias alias : setup.m_Aliases.m_aAll)
		{
			if (alias)
				ComplainIfUnknownTags(setup, alias.m_aTags, "item '" + alias.m_sAlias + "'", carried, said);
		}
		foreach (RK29_Magazine magazine : setup.m_Magazines.m_aAll)
		{
			if (magazine)
				ComplainIfUnknownTags(setup, magazine.m_aTags, "magazine '" + magazine.m_sId + "'",
					carried, said);
		}
		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfRowTagsUnknown(setup, g, where, carried, said);
		}

		foreach (RK29_TagDef unused : setup.m_Tags.m_aAll)
		{
			if (!unused || carried.Contains(unused.m_sId) || RK29_KitTags.IsBuiltIn(setup, unused.m_sId))
				continue;
			bool isGroup = (unused.m_aContains && !unused.m_aContains.IsEmpty())
				|| (unused.m_aAlsoReaches && !unused.m_aAlsoReaches.IsEmpty());
			if (!isGroup)
				RK29_LintReport.Warn(string.Format("tag '%1' is on no gear, so switching it"
					+ " does nothing", unused.m_sId), said);
		}

		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (!sideKit || sideKit.m_sComposition == ResourceName.Empty)
				continue;
			string role = sideKit.Role();
			if (role == "")
				RK29_LintReport.Complain(string.Format("kit '%1' has no m_sRole, so no tag switch for a role"
					+ " reaches it", sideKit.m_sKitName), said);
			else
				RK29_LintReport.ComplainIfBadName(role, "role '" + role + "'", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The rows of a list, a gear set's variants among them.
	protected static void ComplainIfRowTagsUnknown(notnull RK29_KitSetup setup, RK29_ChoiceGroup g,
		string where, notnull array<string> carried, notnull array<string> said)
	{
		if (!g || !g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (!e)
				continue;
			string place = string.Format("%1 list '%2' row '%3'", where, g.m_sId, e.Id());
			ComplainIfUnknownTags(setup, e.m_aTags, place, carried, said);

			RK29_EntryGearSet gearSet = RK29_EntryGearSet.Cast(e);
			if (!gearSet || !gearSet.m_aVariants)
				continue;
			foreach (RK29_GearSetVariant v : gearSet.m_aVariants)
			{
				if (v)
					ComplainIfUnknownTags(setup, v.m_aTags, place + " variant '" + v.m_sId + "'", carried, said);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ComplainIfUnknownTags(notnull RK29_KitSetup setup, array<string> tags,
		string place, notnull array<string> carried, notnull array<string> said)
	{
		if (!tags)
			return;

		foreach (string tag : tags)
		{
			if (!RK29_KitTags.IsKnown(setup, tag))
				RK29_LintReport.Complain(string.Format("%1 has the tag '%2', which is not a tag", place, tag), said);
			if (!carried.Contains(tag))
				carried.Insert(tag);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Authored ids ride the pick wire ("group=entry:count;...") and the saved-kit record
	//! ("format|kit|picks|name"), neither of which escapes them, so a reserved character in one
	//! splits a pick or a record in two and the kit silently loses it. Per position: kit names "|";
	//! group ids ";" "=" "|"; entry ids ";" ":" "|". Player-typed kit names are escaped, not linted.
	static void VerifyWireIds(notnull RK29_KitSetup setup,
		notnull array<RK29_ChoiceGroup> lists, notnull array<string> homes,
		notnull array<string> inlineWhere)
	{
		array<string> said = {};
		foreach (RK29_SideKit sideKit : setup.m_Kits.m_aAll)
		{
			if (sideKit)
				RK29_LintReport.ComplainIfReserved("kit name", sideKit.m_sKitName, "|", "roster", said);
		}

		foreach (int i, RK29_ChoiceGroup g : lists)
		{
			string where = inlineWhere[i];
			if (homes[i] == RK29_LintContext.HOME_CATALOG)
				where = "catalog";
			ComplainIfGroupReserved(g, where, said);
		}

		if (!said.IsEmpty())
			Print(string.Format("[RK29] config ERROR - %1 id(s) hold a character the pick wire"
				+ " reserves", said.Count()), LogLevel.ERROR);
	}

	//------------------------------------------------------------------------------------------------
	static void ComplainIfGroupReserved(RK29_ChoiceGroup g, string where,
		notnull array<string> said)
	{
		if (!g)
			return;

		RK29_LintReport.ComplainIfReserved("group id", g.m_sId, ";=|", where, said);
		if (g.m_sId.IndexOf(":") >= 0 || g.m_sId.IndexOf("/") >= 0)
			RK29_LintReport.Complain(string.Format("%1 group id '%2' holds ':' or '/', which a path like"
				+ " 'gun:list/entry' cuts on - no override or exclusion can name it", where, g.m_sId), said);
		if (!g.m_aEntries)
			return;

		foreach (RK29_ChoiceEntryBase e : g.m_aEntries)
		{
			if (e)
				RK29_LintReport.ComplainIfReserved("entry id", e.Id(), ";:|",
					where + " '" + g.m_sId + "'", said);
		}
	}

	//------------------------------------------------------------------------------------------------
	static void VerifyVersions(notnull RK29_KitSetup setup)
	{
		array<string> said = {};
		VerifyVersionFamilies(setup, setup.m_WeaponVersions.m_aAll, "weapon", said);
		VerifyVersionFamilies(setup, setup.m_AttachmentVersions.m_aAll, "attachment", said);
		VerifyVersionFamilies(setup, setup.m_GarmentVersions.m_aAll, "garment", said);
	}

	//------------------------------------------------------------------------------------------------
	protected static void VerifyVersionFamilies(notnull RK29_KitSetup setup,
		array<ref RK29_VersionFamily> families, string kind, notnull array<string> said)
	{
		if (!families)
			return;

		map<string, string> familyOf = new map<string, string>();
		foreach (RK29_VersionFamily family : families)
		{
			if (!family)
				continue;

			string main = family.m_sMain;
			if (main == "")
			{
				RK29_LintReport.Complain(string.Format("a %1 version family names no m_sMain", kind), said);
				continue;
			}

			string place = string.Format("the %1 versions of '%2'", kind, main);
			RK29_GearDef mainDef = RK29_Versions.FindGear(setup, kind, main);
			if (!mainDef)
				RK29_LintReport.Complain(string.Format("%1: the %2 catalog has no '%3'", place, kind, main), said);

			ClaimVersionId(kind, main, main, familyOf, said);
			if (!family.m_aVersions || family.m_aVersions.IsEmpty())
			{
				RK29_LintReport.Complain(place + " list no other version, so there is no pick", said);
				continue;
			}

			array<string> names = {};
			if (family.m_sMainName != "")
				names.Insert(family.m_sMainName);

			RK29_WeaponDef mainGun = RK29_WeaponDef.Cast(mainDef);
			foreach (RK29_Version version : family.m_aVersions)
			{
				if (!version)
					continue;

				string id = version.m_sId;
				if (id == "")
				{
					RK29_LintReport.Complain(place + " have a version with no m_sId", said);
					continue;
				}

				if (id == main)
				{
					RK29_LintReport.Complain(string.Format("%1 list '%2' as a version of itself", place, main), said);
					continue;
				}

				RK29_GearDef def = RK29_Versions.FindGear(setup, kind, id);
				if (!def)
					RK29_LintReport.Complain(string.Format("%1 list '%2', which the %3 catalog does not have", place, id,
						kind), said);

				ClaimVersionId(kind, id, main, familyOf, said);

				RK29_WeaponDef gun = RK29_WeaponDef.Cast(def);
				if (gun && mainGun && mainGun.m_eType != gun.m_eType)
					RK29_LintReport.Complain(string.Format("%1 list '%2', a different kind of gun - the list shows them"
						+ " as one row", place, id), said);

				if (version.m_sName == "")
					continue;

				if (names.Contains(version.m_sName))
					RK29_LintReport.Complain(string.Format("%1 call two versions '%2'", place, version.m_sName), said);
				else
					names.Insert(version.m_sName);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void ClaimVersionId(string kind, string id, string main,
		notnull map<string, string> familyOf, notnull array<string> said)
	{
		string holder;
		if (!familyOf.Find(id, holder))
		{
			familyOf.Insert(id, main);
			return;
		}

		RK29_LintReport.Complain(string.Format("%1 '%2' is in the versions of both '%3' and '%4' - a version cannot have"
			+ " versions, and the first one wins", kind, id, holder, main), said);
	}
}
