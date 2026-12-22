//------------------------------------------------------------------------------------------------
//! Rules out attachments that need, or clash with, another one.
//------------------------------------------------------------------------------------------------
class RK29_AttachmentBlocks
{
	//------------------------------------------------------------------------------------------------
	//! What the gun carries once applied: its own fittings, minus those a group replaces, plus the picks.
	//! `skip` is the group about to be judged: a picked suppressor would otherwise rule out the flash hider
	//! it replaces.
	protected static array<string> EffectiveMountedTypes(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner,
		ResourceName weapon, RK29_ResolvedGroup skip)
	{
		// a copy: MountedTypesOf hands back its cache entry
		array<string> mounted = {};
		foreach (string t : RK29_GunFacts.MountedTypesOf(weapon))
			mounted.Insert(t);

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || g == skip || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
				continue;

			for (int i = mounted.Count() - 1; i >= 0; i--)
			{
				if (g.TakesMount(mounted[i]))
					mounted.RemoveOrdered(i);
			}

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.PickedEntry(g, picks);
			if (!chosen)
				continue;

			foreach (string t : chosen.MountTypes())
			{
				if (!mounted.Contains(t))
					mounted.Insert(t);
			}
		}
		return mounted;
	}

	//------------------------------------------------------------------------------------------------
	//! "" when none does. `only` narrows the search to one entry, null searches them all.
	protected static string EntryOfferingType(notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, string type, RK29_ResolvedEntry only)
	{
		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e || (only && e != only))
				continue;
			if (e.MountTypes().Contains(type))
				return e.m_sId;
		}
		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! Which group's pick puts this type on the gun. Empty when the type is the gun's own.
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

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.PickedEntry(g, picks);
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
	//! Which group could supply this type, picked or not. Empty when none does.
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
	//! PruneUnmountable sees the gun as it comes and not what one pick does to another: with the flash hider
	//! gone, the engine silently refuses the M9 bayonet. So this runs on the whole offer. It clears no pick:
	//! a blocked one counts again once the conflict is gone.
	static void EnforceAttachmentLegality(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup)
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
			ResourceName weapon = setup.WeaponPrefab(owner);
			if (weapon == ResourceName.Empty)
				continue;

			foreach (RK29_ResolvedGroup g : groups)
			{
				if (!g || !g.IsAttachmentGroup() || g.m_sOwnerWeapon != owner)
					continue;

				// per group, because each is judged with its own seat left out
				array<string> mounted = EffectiveMountedTypes(groups, picks, setup, owner, weapon, g);
				BlockIllegalEntries(g, mounted, groups, picks, setup, owner);

				g.DeriveSeatTypes();
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void BlockIllegalEntries(notnull RK29_ResolvedGroup g,
		notnull array<string> mounted, notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup, string owner)
	{
		foreach (RK29_ResolvedEntry entry : g.m_aEntries)
		{
			if (!entry)
				continue;
			if (entry.Mount() == ResourceName.Empty)
				continue;

			bool missing;
			string type;
			if (!RK29_GunFacts.AttachmentIllegalGiven(mounted, entry.Mount(), missing, type))
				continue;

			entry.m_bBlocked = true;
			entry.m_bBlockedMissing = missing;
			if (missing)
				FindOfferableTypeSource(groups, setup, owner, type,
					entry.m_sBlockedGroup, entry.m_sBlockedEntry);
			else
				FindPickedTypeSource(groups, picks, setup, owner, type,
					entry.m_sBlockedGroup, entry.m_sBlockedEntry);
			// no log: this runs on every pick change
		}
	}
}
