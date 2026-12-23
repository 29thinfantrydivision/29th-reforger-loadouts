//------------------------------------------------------------------------------------------------
//! Turns an authored group into the one a player is offered: which rows it holds, and what is left out.
//------------------------------------------------------------------------------------------------
class RK29_GroupResolver
{
	//------------------------------------------------------------------------------------------------
	//! Whether the entry's prefab is from a mod this session does not load. Left out silently, since the mod
	//! list is the server's choice; RK29_LintLists.ReportUnloadedContent lists each one once. An alias that
	//! resolves to nothing is not such a case and stays in.
	static bool IsEntryUnloaded(notnull RK29_ChoiceEntryBase e, string factionKey,
		notnull RK29_KitSetup setup)
	{
		ResourceName prefab = e.PrefabFor(setup, factionKey);
		if (prefab == ResourceName.Empty)
			return false;
		return !RK29_Prefabs.PrefabReadable(prefab);
	}

	//------------------------------------------------------------------------------------------------
	//! Whether a tag of this row is off for the kit. `g` is the list it goes into, which says whether a sight
	//! counts as magnified.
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
	static bool IsEntryLeftOut(notnull RK29_OfferContext ctx, notnull RK29_ChoiceEntryBase e,
		notnull RK29_ResolvedGroup g)
	{
		return IsEntryUnloaded(e, ctx.m_sFactionKey, ctx.m_Setup)
			|| IsEntryWithheld(ctx, e, g);
	}

	//------------------------------------------------------------------------------------------------
	//! A gun's own part with a tag that is off is not put back as the list's standard row.
	static bool IsPartWithheld(notnull RK29_OfferContext ctx, RK29_ResolvedGroup g, ResourceName part)
	{
		if (ctx.m_TagsOff.IsEmpty())
			return false;

		RK29_AttachmentDef def = ctx.m_Setup.FindAttachmentByPrefab(part);
		if (!def)
			return false;

		array<string> tags = {};
		def.CollectTags(g, tags);
		return ctx.m_TagsOff.Withholds(tags);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsPartRefused(notnull RK29_KitSetup setup, string weaponId,
		ResourceName part)
	{
		RK29_AttachmentDef def = setup.FindAttachmentByPrefab(part);
		if (!def)
			return false;

		RK29_GunNames names = setup.GunNames(weaponId);
		return setup.FitRules().RefusingRule(def, names) != "";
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
		foreach (RK29_ChoiceGroup def : ctx.m_Setup.m_ChoiceGroups.m_aAll)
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
	//! Null for a row that is left out. The first of two rows with one id wins: a child conf's rows join its
	//! parent's, so restating an entry there adds a second copy.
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

		g.DeriveSeatTypes();
		DeriveGroupLoadedSeat(ctx, g);

		return g;
	}

	//------------------------------------------------------------------------------------------------
	//! Read off the weapon and the rounds, not authored. Only a group a weapon brings can chamber a round.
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
