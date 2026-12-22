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
	//! Asked through RK29_Prefabs.PrefabReadable, so each prefab is loaded once per session and
	//! the answer is a cache read after that. Server and client agree without a word on the wire:
	//! a client can only join with the server's mod set.
	static bool IsEntryUnloaded(notnull RK29_ChoiceEntryBase e, string factionKey,
		notnull RK29_KitSetup setup)
	{
		ResourceName prefab = e.PrefabFor(setup, factionKey);
		if (prefab == ResourceName.Empty)
			return false;
		return !RK29_Prefabs.PrefabReadable(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Does this row carry a tag that is off for the kit being built? `g` is the list it is copied into - whether a
	//! sight counts as magnified is the list's to say.
	protected static bool IsEntryWithheld(notnull RK29_OfferContext ctx, notnull RK29_ChoiceEntryBase e,
		notnull RK29_ResolvedGroup g)
	{
		if (ctx.m_TagsOff.IsEmpty())
			return false;

		array<string> tags = {};
		RK29_KitTags.TagsOf(ctx.m_Setup, g, e, tags);
		return ctx.m_TagsOff.Withholds(tags);
	}

	//------------------------------------------------------------------------------------------------
	//! Unloaded or withheld: either way the row is left out, and the list remembers it shed one.
	static bool IsEntryLeftOut(notnull RK29_OfferContext ctx, notnull RK29_ChoiceEntryBase e,
		notnull RK29_ResolvedGroup g)
	{
		return IsEntryUnloaded(e, ctx.m_sFactionKey, ctx.m_Setup)
			|| IsEntryWithheld(ctx, e, g);
	}

	//------------------------------------------------------------------------------------------------
	//! The part a gun comes with is gear like any other: a withheld one is not put back as the
	//! list's standard row.
	static bool IsPartWithheld(notnull RK29_OfferContext ctx, RK29_ResolvedGroup g, ResourceName part)
	{
		if (ctx.m_TagsOff.IsEmpty())
			return false;

		RK29_AttachmentDef def = ctx.m_Setup.FindAttachmentByPrefab(part);
		if (!def)
			return false;

		array<string> tags = {};
		RK29_KitTags.AttachmentTagsOf(def, g, tags);
		return ctx.m_TagsOff.Withholds(tags);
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
	protected static bool OffersNone(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup g,
		notnull RK29_EntryNone noneEntry)
	{
		return g.CanOfferNone() && noneEntry.ServesFaction(ctx.m_sFactionKey) && noneEntry.m_bEnabled;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsGarmentPartWithheld(notnull RK29_OfferContext ctx, string slotOnGarment, ResourceName part)
	{
		if (part == ResourceName.Empty || ctx.m_TagsOff.IsEmpty())
			return false;

		bool listed = false;
		foreach (RK29_ChoiceGroup def : ctx.m_Setup.m_aChoiceGroups)
		{
			RK29_GarmentAttachmentGroup on = RK29_GarmentAttachmentGroup.Cast(def);
			if (!on || on.m_sSlot != slotOnGarment || !on.m_aEntries)
				continue;

			foreach (RK29_ChoiceEntryBase e : on.m_aEntries)
			{
				RK29_EntryItem item = RK29_EntryItem.Cast(e);
				if (!item)
					continue;
				ResourceName prefab = item.PrefabFor(ctx.m_Setup, ctx.m_sFactionKey);
				if (!RK29_Prefabs.SamePrefab(prefab, part))
					continue;

				listed = true;
				array<string> tags = {};
				RK29_KitTags.TagsOf(ctx.m_Setup, null, item, tags);
				if (!ctx.m_TagsOff.Withholds(tags))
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
	static RK29_ResolvedEntry ResolveEntryFor(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup g,
		RK29_ChoiceEntryBase e)
	{
		if (!e || !e.ServesFaction(ctx.m_sFactionKey) || !e.m_bEnabled)
			return null;

		string ownId = e.Id();
		if (ownId != "" && g.FindEntry(ownId))
			return null;

		// after the twin test: a twin was never going to be offered, so it sheds nothing
		if (IsEntryLeftOut(ctx, e, g))
		{
			g.m_bShed = true;
			return null;
		}

		return RK29_ResolvedEntry.Make(e, ctx.m_Setup, ctx.m_sFactionKey);
	}

	//------------------------------------------------------------------------------------------------
	//! Catalog group -> runtime view: entries copied, so the numbers become adjustable. Wrong-faction,
	//! parked and unloaded entries never make the copy, so nothing downstream can know they were
	//! authored.
	static RK29_ResolvedGroup ResolveGroup(notnull RK29_OfferContext ctx, notnull RK29_ChoiceGroup def,
		string ownerWeapon)
	{
		RK29_ResolvedGroup g = new RK29_ResolvedGroup();
		g.m_sId = def.m_sId;
		g.m_sDisplayName = def.m_sDisplayName;
		if (g.m_sDisplayName == "")
			g.m_sDisplayName = def.m_sId;
		g.m_sOwnerWeapon = ownerWeapon;
		g.m_OwnerNames = ctx.m_Setup.GunNames(ownerWeapon);
		g.m_iPlace = ctx.m_Setup.PlaceOf(def.m_sId);
		g.m_eSort = def.m_eSort;

		def.FillShape(g);
		if (def.m_aDefaultList)
			g.m_aDefaultList.Copy(def.m_aDefaultList);

		if (def.m_aEntries)
		{
			foreach (RK29_ChoiceEntryBase e : def.m_aEntries)
			{
				RK29_EntryNone noneEntry = RK29_EntryNone.Cast(e);
				if (noneEntry)
				{
					if (OffersNone(ctx, g, noneEntry))
						g.m_bAllowEmpty = true;
					continue;
				}

				RK29_ResolvedEntry copy = ResolveEntryFor(ctx, g, e);
				if (copy)
					g.m_aEntries.Insert(copy);
			}
		}

		g.PutDonorsLast();

		// last: the seat is read off the entries
		g.DeriveSeatTypes();
		DeriveGroupLoadedSeat(ctx, g);

		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! Does this group seat a round, and in which muzzle - asked of the weapon and the rounds rather
	//! than authored. A group chambers if any of its rounds does. Only a weapon-owned group can
	//! chamber anything; a kit-level group stays at NONE.
	protected static void DeriveGroupLoadedSeat(notnull RK29_OfferContext ctx, notnull RK29_ResolvedGroup g)
	{
		g.m_eLoadedSeat = RK29_ELoadedSeat.NONE;
		if (g.m_sOwnerWeapon == "" || g.m_eGroupType != RK29_EGroupType.ITEM)
			return;

		ResourceName weapon = ctx.m_Setup.WeaponPrefab(g.m_sOwnerWeapon);
		if (weapon == ResourceName.Empty)
			return;

		foreach (RK29_ResolvedEntry e : g.m_aEntries)
		{
			if (!e)
				continue;
			if (!RK29_EntryItem.Cast(e.m_Def))
				continue;

			RK29_ELoadedSeat seat = RK29_MagazineFacts.DeriveLoadedSeat(weapon, e.m_sPrefab);
			if (seat != RK29_ELoadedSeat.NONE)
			{
				g.m_eLoadedSeat = seat;
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	static bool IsFittedPartWithheld(notnull RK29_OfferContext ctx,
		notnull array<ref RK29_ResolvedGroup> groups, string weaponId, int slot, ResourceName weaponPrefab,
		int at, ResourceName part)
	{
		bool covered = false;
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsAttachmentGroup())
				continue;
			bool ownGroup = weaponId != "" && g.m_sOwnerWeapon == weaponId;
			if (!ownGroup && (g.m_sOwnerWeapon != "" || slot != 0))
				continue;
			if (!RK29_GunFacts.MountsFitFilledSeat(weaponPrefab, g.m_aSeatTypes, at))
				continue;

			covered = true;
			if (!IsPartWithheld(ctx, g, part))
				return false;
		}
		return covered || IsPartWithheld(ctx, null, part);
	}
}
