//------------------------------------------------------------------------------------------------
//! What each gun is to be loaded with.
//------------------------------------------------------------------------------------------------
class RK29_ChamberOrders
{
	//------------------------------------------------------------------------------------------------
	//! `round` is what a loader's Seat reads the type from; it can be empty on an order for zero rounds.
	static RK29_LoadedPick AddLoaderOrder(notnull RK29_ResolvedKit resolved, int slot,
		notnull RK29_WeaponLoader loader, int rounds, bool underbarrel, ResourceName round)
	{
		RK29_LoadedPick order = new RK29_LoadedPick();
		order.m_Loader = loader;
		order.m_iRounds = rounds;
		order.m_bUnderbarrel = underbarrel;
		order.m_sPrefab = round;
		resolved.Load(slot, order);
		return order;
	}

	//------------------------------------------------------------------------------------------------
	//! Empties the chamber of every gun no ammunition group feeds, because a gun arrives with its prefab's
	//! magazine. A group that feeds the gun's own muzzle covers it even with every row at zero; an
	//! underbarrel one does not. Left alone: a gun with no well (the M72's rocket is not a magazine) and a
	//! disposable launcher, whose round is its only one. A loader's chamber is emptied by an order for zero
	//! rounds, since a plain clear deletes what the loader fills.
	static void ClearUnfedMuzzles(notnull RK29_ResolvedKit resolved, notnull RK29_KitOffer offer)
	{
		RK29_KitSetup setup = offer.m_Context.m_Setup;
		map<string, int> weaponSlots = offer.Claims().m_mSlotOfGun;
		array<int> coveredSlots = {};
		foreach (RK29_ResolvedGroup g : offer.m_aGroups)
		{
			if (!g || g.m_sOwnerWeapon == "")
				continue;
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

			RK29_WeaponDef gun = setup.m_Weapons.Find(weaponId);
			if (gun && gun.IsDisposable())
				continue;

			if (RK29_GunFacts.PresentsNoWell(offer.Claims().m_mGuns.Get(slot)))
				continue;

			RK29_WeaponLoader loader = setup.LoaderOf(weaponId);
			if (loader && loader.TakesOver(RK29_ELoadedSeat.OWN_MUZZLE))
			{
				if (!resolved.HasLoaderOrder(slot, false))
					AddLoaderOrder(resolved, slot, loader, 0, false, ResourceName.Empty);
				continue;
			}

			// a new pick is already an empty prefab for the gun's own muzzle
			resolved.Load(slot, new RK29_LoadedPick());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! RK29_KitIssue has already taken this round off the spares. A chamber left at zero gets a pick with an
	//! empty prefab, because no pick at all would leave the prefab's own magazine in it. An M203 rifle gets
	//! two picks on one slot.
	static void ApplyLoadedGroup(notnull RK29_ResolvedKit resolved, notnull RK29_KitOffer offer,
		notnull RK29_ResolvedGroup g)
	{
		int slot;
		if (!offer.Claims().m_mSlotOfGun.Find(g.m_sOwnerWeapon, slot))
			return;

		// RK29_KitIssue.HandToLoader orders a loader's chamber
		RK29_WeaponLoader loader = offer.m_Context.m_Setup.LoaderOf(g.m_sOwnerWeapon);
		if (loader && loader.TakesOver(g.m_eLoadedSeat))
			return;

		// this moves the mark off a row the kit no longer carries, so a count of zero below means the whole
		// chamber is at zero or the player left it empty on purpose
		RK29_ResolvedEntry chosen = RK29_LoadedChamber.SeatedLoadedEntry(offer.m_aGroups, g, offer.m_aPicks);
		if (!chosen)
			return;

		if (!RK29_EntryItem.Cast(chosen.m_Def))
			return;

		// asked of the round even when none are carried: the pick must still name the muzzle it empties, or a
		// grenade at zero would clear the rifle's own well
		ResourceName round = chosen.m_sPrefab;
		RK29_ELoadedSeat seat = RK29_MagazineFacts.DeriveLoadedSeat(offer.Claims().m_mGuns.Get(slot), round);
		if (seat == RK29_ELoadedSeat.NONE)
			seat = g.m_eLoadedSeat;

		ResourceName prefab = ResourceName.Empty;
		if (RK29_LoadedChamber.CarriedCountOfLoaded(offer.m_aGroups, g, chosen, offer.m_aPicks) > 0)
		{
			prefab = round;
			// a config fault: order nothing, and the gun keeps what its prefab spawned with
			if (prefab == ResourceName.Empty)
			{
				RK29_Log.Once(string.Format("[RK29] loaded magazine '%1' did not resolve for"
					+ " '%2' (%3)", chosen.m_sId, g.m_sOwnerWeapon, resolved.m_Kit.m_sKitName), LogLevel.WARNING);
				return;
			}
		}
		else
		{
			if (seat == RK29_ELoadedSeat.NONE)
				return;

			RK29_Log.Trace(string.Format("[RK29] '%1' is carried zero times - '%2' starts empty (%3)",
				chosen.m_sId, g.m_sOwnerWeapon, resolved.m_Kit.m_sKitName));
		}

		RK29_LoadedPick decided = new RK29_LoadedPick();
		decided.m_sPrefab = prefab;
		decided.m_bUnderbarrel = seat == RK29_ELoadedSeat.UNDERBARREL;
		resolved.Load(slot, decided);
	}

	//------------------------------------------------------------------------------------------------
	static void AddSequenceOrder(notnull RK29_ResolvedKit resolved, notnull RK29_LoadContext ctx,
		notnull array<ref RK29_LoadRun> runs, int capacity, notnull RK29_WeaponLoader loader, int slot,
		bool underbarrel)
	{
		array<int> positions = {};
		RK29_LoadOrder.Plan(ctx, runs, capacity, positions);
		if (positions.IsEmpty())
			return;

		array<ResourceName> sequence = {};
		foreach (int entry : positions)
		{
			sequence.Insert(LoadedRoundOf(ctx, entry));
		}

		RK29_LoadedPick order = AddLoaderOrder(resolved, slot, loader, sequence.Count(), underbarrel,
			sequence[0]);
		order.m_aSequence = sequence;
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName LoadedRoundOf(notnull RK29_LoadContext ctx, int entry)
	{
		if (!ctx.m_Group.m_aEntries.IsIndexValid(entry))
			return ResourceName.Empty;

		RK29_ResolvedEntry loadedEntry = ctx.m_Group.m_aEntries[entry];
		if (!loadedEntry || !RK29_EntryItem.Cast(loadedEntry.m_Def))
			return ResourceName.Empty;
		return loadedEntry.m_sPrefab;
	}
}
