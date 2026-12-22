//------------------------------------------------------------------------------------------------
//! Turns an authored group into the one a player is offered: which rows it holds, and what is left out.
//------------------------------------------------------------------------------------------------
class RK29_GroupResolver
{
	//------------------------------------------------------------------------------------------------
	//! Is this entry content the session does not have - a prefab from a mod the server is not
	//! running? Treated as parked, silently: which optional mods run is the server's mod list, not
	//! a config mistake, and the boot lint (ReportUnloadedContent) lists every such prefab once.
	//! A prefab that resolves to nothing is not this question - an unresolved alias stays in the
	//! offer and is complained about where it always was.
	//!
	//! Asked through RK29_KitCompose.PrefabReadable, so each prefab is loaded once per session and
	//! the answer is a cache read after that. Server and client agree without a word on the wire:
	//! a client can only join with the server's mod set.
	static bool IsEntryUnloaded(notnull RK29_ChoiceEntryBase e, string factionKey,
		notnull RK29_KitSetup setup)
	{
		ResourceName prefab = RK29_KitResolve.EntryPrefabOf(e, factionKey, setup);
		if (prefab == ResourceName.Empty)
			return false;
		return !RK29_KitCompose.PrefabReadable(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Does this row carry a tag in `withheld`, the tags off for the kit being built (empty for a
	//! startup check, which reads every list whole)? `g` is the list it is copied into - whether a
	//! sight counts as magnified is the list's to say.
	protected static bool IsEntryWithheld(notnull RK29_ChoiceEntryBase e, notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld)
	{
		if (withheld.IsEmpty())
			return false;

		array<string> tags = {};
		RK29_KitTags.TagsOf(setup, g, e, tags);
		return withheld.Withholds(tags);
	}

	//------------------------------------------------------------------------------------------------
	//! Unloaded or withheld: either way the row is left out, and the list remembers it shed one.
	static bool IsEntryLeftOut(notnull RK29_ChoiceEntryBase e, notnull RK29_ResolvedGroup g,
		string factionKey, notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld)
	{
		return IsEntryUnloaded(e, factionKey, setup)
			|| IsEntryWithheld(e, g, setup, withheld);
	}

	//------------------------------------------------------------------------------------------------
	//! The part a gun comes with is gear like any other: a withheld one is not put back as the
	//! list's standard row.
	static bool IsPartWithheld(notnull RK29_KitSetup setup, RK29_ResolvedGroup g,
		ResourceName part, notnull RK29_TagsOff withheld)
	{
		if (withheld.IsEmpty())
			return false;

		RK29_AttachmentDef def = setup.FindAttachmentByPrefab(part);
		if (!def)
			return false;

		array<string> tags = {};
		RK29_KitTags.AttachmentTagsOf(def, g, tags);
		return withheld.Withholds(tags);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsPartRefused(notnull RK29_KitSetup setup, string weaponId,
		ResourceName part)
	{
		RK29_AttachmentDef def = setup.FindAttachmentByPrefab(part);
		if (!def)
			return false;

		return setup.FitRules().RefusingRule(def, setup.GunNames(weaponId)) != "";
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OffersNone(notnull RK29_ResolvedGroup g, notnull RK29_EntryNone noneEntry,
		string factionKey)
	{
		return RK29_KitResolve.CanOfferNone(g) && RK29_KitResolve.EntryServesFaction(noneEntry, factionKey) && !RK29_KitResolve.IsEntryParked(noneEntry);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsGarmentPartWithheld(notnull RK29_KitSetup setup, string slotOnGarment,
		ResourceName part, string factionKey, notnull RK29_TagsOff withheld)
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
				ResourceName prefab = RK29_KitResolve.ResolveItemPrefabFor(item, factionKey, setup);
				if (!RK29_KitCompose.SamePrefab(prefab, part))
					continue;

				listed = true;
				array<string> tags = {};
				RK29_KitTags.TagsOf(setup, null, item, tags);
				if (!withheld.Withholds(tags))
					return false;
			}
		}
		return listed;
	}

	//------------------------------------------------------------------------------------------------
	//! One authored entry copied for `g`, or null where it never makes the copy: wrong faction, parked,
	//! a twin of an id already copied, a prefab this session does not load, or a tag that is off. The
	//! one copy rule for a group's own rows and a gear set's variants; first wins, and
	//! the twin is usually not a typo - bare-brace arrays in a child conf merge with the parent's, so
	//! restating an entry to "override" it appends a second copy.
	static RK29_ResolvedEntry ResolveEntryFor(notnull RK29_ResolvedGroup g,
		RK29_ChoiceEntryBase e, string factionKey, notnull RK29_KitSetup setup,
		notnull RK29_TagsOff withheld)
	{
		if (!e || !RK29_KitResolve.EntryServesFaction(e, factionKey) || RK29_KitResolve.IsEntryParked(e))
			return null;

		string ownId = RK29_KitResolve.EntryIdOf(e);
		if (ownId != "" && g.FindEntry(ownId))
			return null;

		// after the twin test: a twin was never going to be offered, so it sheds nothing
		if (IsEntryLeftOut(e, g, factionKey, setup, withheld))
		{
			g.m_bShed = true;
			return null;
		}

		return RK29_KitResolve.ResolveEntry(e);
	}

	//------------------------------------------------------------------------------------------------
	//! Catalog group -> runtime view: entries copied, so the numbers become adjustable. Wrong-faction,
	//! parked and unloaded entries never make the copy, so nothing downstream can know they were
	//! authored.
	static RK29_ResolvedGroup ResolveGroup(notnull RK29_ChoiceGroup def, string ownerWeapon,
		string factionKey, notnull RK29_KitSetup setup, notnull RK29_TagsOff withheld)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = def.m_sId;
		g.m_sDisplayName = def.m_sDisplayName;
		if (g.m_sDisplayName == "")
			g.m_sDisplayName = def.m_sId;
		g.m_sOwnerWeapon = ownerWeapon;
		g.m_OwnerNames = setup.GunNames(ownerWeapon);
		g.m_iPlace = RK29_KitResolve.PlaceOf(setup, def.m_sId);
		g.m_eSort = def.m_eSort;

		RK29_KitResolve.CopyGroupShape(def, g);
		if (def.m_aDefaultList)
			g.m_aDefaultList.Copy(def.m_aDefaultList);

		if (def.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
			{
				RK29_EntryNone noneEntry = RK29_EntryNone.Cast(e);
				if (noneEntry)
				{
					if (OffersNone(g, noneEntry, factionKey))
						g.m_bAllowEmpty = true;
					continue;
				}

				RK29_ResolvedEntry copy = ResolveEntryFor(g, e, factionKey, setup, withheld);
				if (copy)
					g.m_aEntries.Insert(copy);
			}
		}

		RK29_KitResolve.PutDonorsLast(g);

		// last: the seat is read off the entries
		DeriveSeatTypes(g, setup);
		DeriveGroupLoadedSeat(g, setup, factionKey);

		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! A group's derived seat - the union of the mount types its entries' prefabs declare. Called at
	//! the three points the entry list is settled: end of ResolveGroup, end
	//! of PruneUnmountable (a group speaks for the seat its survivors fill), and after
	//! BlockIllegalEntries. Never per query.
	//!
	//! Non-attachment groups keep an empty list, which is what lets SharesSeatWith be asked of any
	//! pair of groups.
	static void DeriveSeatTypes(notnull RK29_ResolvedGroup g, notnull RK29_KitSetup setup)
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
	//! Does this group seat a round, and in which muzzle - asked of the weapon and the rounds rather
	//! than authored. A group chambers if any of its rounds does. Only a weapon-owned group can
	//! chamber anything; a kit-level group stays at NONE.
	protected static void DeriveGroupLoadedSeat(notnull RK29_ResolvedGroup g,
		notnull RK29_KitSetup setup, string factionKey)
	{
		g.m_eLoadedSeat = RK29_ELoadedSeat.NONE;
		if (g.m_sOwnerWeapon == "" || g.m_eGroupType != RK29_EGroupType.ITEM)
			return;

		ResourceName weapon = RK29_KitResolve.WeaponPrefabOfId(setup, g.m_sOwnerWeapon);
		if (weapon == ResourceName.Empty)
			return;

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			RK29_EntryItem item = RK29_EntryItem.Cast(e.m_Def);
			if (!item)
				continue;

			ResourceName round = RK29_KitResolve.ResolveItemPrefabFor(item, factionKey, setup);
			RK29_ELoadedSeat seat = RK29_KitCompose.DeriveLoadedSeat(weapon, round);
			if (seat != RK29_ELoadedSeat.NONE)
			{
				g.m_eLoadedSeat = seat;
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool IsFittedPartWithheld(notnull RK29_KitSetup setup,
		notnull array<ref RK29_ResolvedGroup> groups, string weaponId, int slot, ResourceName weaponPrefab,
		int at, ResourceName part, notnull RK29_TagsOff withheld)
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
}
