//------------------------------------------------------------------------------------------------
//! Reads a "gun:group/entry" target and finds what it means in an offer.
//------------------------------------------------------------------------------------------------
class RK29_OfferPath
{
	//------------------------------------------------------------------------------------------------
	//! Four spellings, one grammar: "group", "group/entry", "weapon:group", "weapon:group/entry" -
	//! ':' is the weapon axis, any of RK29_GunNames, '/' the entry axis, and an empty weaponId means "any weapon". Parsed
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
	//! `gun` is null for a kit's own list.
	static bool TargetsWeapon(string targetWeapon, RK29_GunNames gun)
	{
		return targetWeapon == "" || (gun && gun.Has(targetWeapon));
	}

	//------------------------------------------------------------------------------------------------
	//! FindGroup with the weapon axis honoured; an empty weaponId matches any owner. A target
	//! may also name a garment type a clothing slot takes, or a list an override added to another:
	//! the group holding it answers. The group's own id still wins. Public because the menu's
	//! exclusion note must land on the same group EnforceExclusions will block.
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
	//! Whether an exclusion path reaches this entry of the group FindGroupOwnedBy answered for it. The
	//! group's own id reaches every entry; a type's or an added list's id reaches only what came from
	//! it, so one family in a wider slot is blocked without its siblings. Public because the menu's
	//! note must name the same rows EnforceExclusions blocks.
	static bool TargetReaches(notnull RK29_ResolvedGroup g, notnull RK29_ResolvedEntry e,
		string groupId, string entryId)
	{
		if (entryId != "" && e.m_sId != entryId)
			return false;
		return g.m_sId == groupId || e.m_sFromGroup == groupId;
	}
}
