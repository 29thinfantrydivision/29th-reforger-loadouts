//------------------------------------------------------------------------------------------------
//! Reads a "gun:group/entry" target and finds what it means in an offer.
//------------------------------------------------------------------------------------------------
class RK29_OfferPath
{
	//------------------------------------------------------------------------------------------------
	//! "group", "group/entry", "weapon:group" or "weapon:group/entry". The weapon is any name in
	//! RK29_GunNames, and an empty weaponId means any weapon.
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
	//! `gun` is null for a kit's own list.
	static bool TargetsWeapon(string targetWeapon, RK29_GunNames gun)
	{
		return targetWeapon == "" || (gun && gun.Has(targetWeapon));
	}

	//------------------------------------------------------------------------------------------------
	//! A target may also name a garment type a slot takes, or a list an override added to another: the group
	//! holding it answers, unless a group has that id itself. The menu's exclusion note asks this too.
	static RK29_ResolvedGroup FindGroupOwnedBy(notnull array<ref RK29_ResolvedGroup> groups,
		string weaponId, string id)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g.m_sId != id)
				continue;
			if (!TargetsWeapon(weaponId, g.m_OwnerNames))
				continue;
			return g;
		}
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.m_aIncludedGroups.Contains(id))
				continue;
			if (!TargetsWeapon(weaponId, g.m_OwnerNames))
				continue;
			return g;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The group's own id reaches every entry; the id of a type or an added list only what came from it.
	static bool TargetReaches(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		string groupId, string entryId)
	{
		if (entryId != "" && e.m_sId != entryId)
			return false;
		return g.m_sId == groupId || e.m_sFromGroup == groupId;
	}
}
