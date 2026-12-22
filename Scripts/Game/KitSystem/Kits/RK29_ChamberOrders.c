//------------------------------------------------------------------------------------------------
//! What each gun is to be loaded with.
//------------------------------------------------------------------------------------------------
class RK29_ChamberOrders
{
	//------------------------------------------------------------------------------------------------
	//! round = the prefab of the row loaded, for a Seat that reads its type; empty on a zero order.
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
	//! The empty-chamber guarantee, per weapon slot: a gun whose offer names no ammunition gets an
	//! empty-prefab clearing pick on its own slot. A weapon prefab arrives with its authored
	//! MagazineTemplate seated, so silence is not "no magazine" but "the prefab's magazine" (the
	//! parade M21 spawned chambered without this).
	//!
	//! Coverage is a group speaking for the slot, not an answer arriving from one: a weapon owning
	//! an item group that chambers in its own muzzle (m_eLoadedSeat, derived from the metal) is
	//! left alone whatever that group resolves to - a picked row at zero is an authored empty
	//! chamber, handled there. A group that chambers nothing (an accessory pool) or only in the
	//! underbarrel (a UGL-only pool) does not cover: the pick emitted here empties the gun's own
	//! muzzle and nothing else, so only a pool feeding that muzzle can stand in for it. A gun with
	//! no magazine well at all is never cleared - the M72's rocket is not a magazine in a well
	//! (SCR_MuzzleInMagComponent) and must not be touched; a prefab that cannot be read is NOT
	//! taken as well-less, the guarantee holds and the clear runs. Nor is a disposable launcher ever
	//! cleared: the round its prefab holds is the only one it has. A gun whose loader takes over its
	//! chamber is emptied by that loader (a zero-round order): a plain clear deletes what it loads into.
	static void ClearUnfedMuzzles(notnull RK29_ResolvedKit resolved, notnull RK29_KitOffer offer)
	{
		RK29_KitSetup setup = offer.m_Context.m_Setup;
		map<string, int> weaponSlots = offer.Claims().m_mSlotOfGun;
		array<int> coveredSlots = {};
		foreach (RK29_ResolvedGroup g : offer.m_aGroups)
		{
			// an ownerless group is a kit-level statement and speaks for no gun's chamber
			if (!g || g.m_sOwnerWeapon == "")
				continue;
			// weapons and attachments are not ammunition; the "<id>_loaded" selector covers its
			// owner exactly as the totals group it stands over does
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

			// an empty prefab and the gun's own muzzle: both fields already are that
			resolved.Load(slot, new RK29_LoadedPick());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The chosen round for one weapon, against that weapon's body slot. Emits nothing into the kit
	//! - RK29_KitIssue has already taken this round off the ammo group's count.
	//!
	//! A chamber whose every row is at zero goes out with an empty prefab, since emitting no pick at
	//! all means "leave the prefab default" - the one case SeatedLoadedEntry has nowhere to move the
	//! mark to, and so the only way a kit fields an empty chamber. Appended,
	//! not assigned: an M203 rifle answers two loaded groups on the same weapon slot.
	static void ApplyLoadedGroup(notnull RK29_ResolvedKit resolved, notnull RK29_KitOffer offer,
		notnull RK29_ResolvedGroup g)
	{
		int slot;
		if (!offer.Claims().m_mSlotOfGun.Find(g.m_sOwnerWeapon, slot))
			return;

		// a loader's chamber is ordered by ApplyCountedItemGroup, which hands it this mark
		RK29_WeaponLoader loader = offer.m_Context.m_Setup.LoaderOf(g.m_sOwnerWeapon);
		if (loader && loader.TakesOver(g.m_eLoadedSeat))
			return;

		// SeatedLoadedEntry ends in the group's default and a synthesized selector never allows a
		// bare answer, so null means the selector has nothing left to chamber. It is also what moves
		// the mark off a row the kit stopped carrying, so the empty-chamber branch below is reached
		// only when every row feeding this chamber is at zero
		RK29_ResolvedEntry chosen = RK29_LoadedChamber.SeatedLoadedEntry(offer.m_aGroups, g, offer.m_aPicks);
		if (!chosen)
			return;

		if (!RK29_EntryItem.Cast(chosen.m_Def))
			return;

		// The seat is asked of the round this entry names, whether or not any are carried: an empty
		// pick still has to name the muzzle it empties, and with no round to ask the seat fell to
		// none, sending a zero-count grenade pick at the rifle's own well instead of the launcher.
		// The group's own seat is the fallback for an entry naming no round at all.
		ResourceName round = chosen.m_sPrefab;
		RK29_ELoadedSeat seat = RK29_MagazineFacts.DeriveLoadedSeat(offer.Claims().m_mGuns.Get(slot), round);
		if (seat == RK29_ELoadedSeat.NONE)
			seat = g.m_eLoadedSeat;

		ResourceName prefab = ResourceName.Empty;
		if (RK29_LoadedChamber.CarriedCountOfLoaded(offer.m_aGroups, g, chosen, offer.m_aPicks) > 0)
		{
			prefab = round;
			// asked for but unresolvable - a config fault, so nothing is ordered and the weapon
			// keeps whatever its prefab spawned with
			if (prefab == ResourceName.Empty)
			{
				RK29_Log.Once(string.Format("[RK29] loaded magazine '%1' did not resolve for"
					+ " '%2' (%3)", chosen.m_sId, g.m_sOwnerWeapon, resolved.m_Kit.m_sKitName), LogLevel.WARNING);
				return;
			}
		}
		else
		{
			// nothing chambers here, so there is no muzzle to empty and no order to give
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
