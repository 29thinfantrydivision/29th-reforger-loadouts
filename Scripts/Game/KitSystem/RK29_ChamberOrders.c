//------------------------------------------------------------------------------------------------
//! What each gun is to be loaded with.
//------------------------------------------------------------------------------------------------
class RK29_ChamberOrders
{
	//------------------------------------------------------------------------------------------------
	//! One loader order per chamber: a second pool feeding it would load it twice, the last Seat winning.
	static bool HasLoaderOrder(notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags,
		int slot, bool underbarrel)
	{
		array<ref RK29_LoadedPick> forSlot = loadedMags.Get(slot);
		if (!forSlot)
			return false;
		foreach (RK29_LoadedPick pick : forSlot)
		{
			if (pick && pick.m_Loader && pick.m_bUnderbarrel == underbarrel)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! round = the prefab of the row loaded, for a Seat that reads its type; empty on a zero order.
	static RK29_LoadedPick AddLoaderOrder(notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags,
		int slot, notnull RK29_WeaponLoader loader, int rounds, bool underbarrel, ResourceName round)
	{
		RK29_LoadedPick order = new RK29_LoadedPick();
		order.m_Loader = loader;
		order.m_iRounds = rounds;
		order.m_bUnderbarrel = underbarrel;
		order.m_sPrefab = round;

		array<ref RK29_LoadedPick> forSlot = loadedMags.Get(slot);
		if (!forSlot)
		{
			forSlot = {};
			loadedMags.Set(slot, forSlot);
		}
		forSlot.Insert(order);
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
	static void ClearUnfedMuzzles(notnull array<ref RK29_ResolvedGroup> groups,
		notnull map<string, ResourceName> weaponPrefabs, notnull map<string, int> weaponSlots,
		notnull RK29_KitSetup setup, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		array<int> coveredSlots = {};
		foreach (RK29_ResolvedGroup g : groups)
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

			RK29_WeaponDef gun = setup.FindWeaponDef(weaponId);
			if (gun && gun.IsDisposable())
				continue;

			ResourceName prefab;
			if (weaponPrefabs.Find(weaponId, prefab) && RK29_GunFacts.PresentsNoWell(prefab))
				continue;

			RK29_WeaponLoader loader = RK29_KitResolve.LoaderOf(setup, weaponId);
			if (loader && loader.TakesOver(RK29_ELoadedSeat.OWN_MUZZLE))
			{
				if (!HasLoaderOrder(outLoadedMags, slot, false))
					AddLoaderOrder(outLoadedMags, slot, loader, 0, false, ResourceName.Empty);
				continue;
			}

			// an empty prefab and the gun's own muzzle: both fields already are that
			RK29_LoadedPick clear = new RK29_LoadedPick();

			array<ref RK29_LoadedPick> forSlot = outLoadedMags.Get(slot);
			if (!forSlot)
			{
				forSlot = {};
				outLoadedMags.Set(slot, forSlot);
			}
			forSlot.Insert(clear);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The chosen round for one weapon, against that weapon's body slot. Emits nothing into the kit
	//! - ApplyItemGroup has already taken this round off the ammo group's count.
	//!
	//! A chamber whose every row is at zero goes out with an empty prefab, since emitting no pick at
	//! all means "leave the prefab default" - the one case SeatedLoadedEntry has nowhere to move the
	//! mark to, and so the only way a kit fields an empty chamber. Appended,
	//! not assigned: an M203 rifle answers two loaded groups on the same weapon slot.
	static void ApplyLoadedGroup(notnull RK29_KitStruct kit, notnull RK29_ResolvedGroup g,
		notnull array<ref RK29_ResolvedGroup> groups, array<ref RK29_ChoicePick> picks,
		notnull RK29_KitSetup setup, ResourceName ownerPrefab,
		notnull map<string, int> weaponSlots, notnull map<int, ref array<ref RK29_LoadedPick>> outLoadedMags)
	{
		int slot;
		if (!weaponSlots.Find(g.m_sOwnerWeapon, slot))
			return;

		// a loader's chamber is ordered by ApplyCountedItemGroup, which hands it this mark
		RK29_WeaponLoader loader = RK29_KitResolve.LoaderOf(setup, g.m_sOwnerWeapon);
		if (loader && loader.TakesOver(g.m_eLoadedSeat))
			return;

		// SeatedLoadedEntry ends in the group's default and a synthesized selector never allows a
		// bare answer, so null means the selector has nothing left to chamber. It is also what moves
		// the mark off a row the kit stopped carrying, so the empty-chamber branch below is reached
		// only when every row feeding this chamber is at zero
		RK29_ResolvedEntry chosen = RK29_LoadedChamber.SeatedLoadedEntry(groups, g, picks);
		if (!chosen)
			return;

		RK29_EntryItem item = RK29_EntryItem.Cast(chosen.m_Def);
		if (!item)
			return;

		// The seat is asked of the round this entry names, whether or not any are carried: an empty
		// pick still has to name the muzzle it empties, and with no round to ask the seat fell to
		// none, sending a zero-count grenade pick at the rifle's own well instead of the launcher.
		// The group's own seat is the fallback for an entry naming no round at all.
		ResourceName round = RK29_KitResolve.ResolveItemPrefabFor(item, kit.m_sFactionKey, setup);
		RK29_ELoadedSeat seat = RK29_MagazineFacts.DeriveLoadedSeat(ownerPrefab, round);
		if (seat == RK29_ELoadedSeat.NONE)
			seat = g.m_eLoadedSeat;

		ResourceName prefab = ResourceName.Empty;
		if (RK29_LoadedChamber.CarriedCountOfLoaded(groups, g, chosen, picks) > 0)
		{
			prefab = round;
			// asked for but unresolvable - a config fault, so nothing is ordered and the weapon
			// keeps whatever its prefab spawned with
			if (prefab == ResourceName.Empty)
			{
				RK29_KitResolve.ComplainOnce(string.Format("[RK29] loaded magazine '%1' did not resolve for"
					+ " '%2' (%3)", chosen.m_sId, g.m_sOwnerWeapon, kit.m_sKitName),
					LogLevel.WARNING);
				return;
			}
		}
		else
		{
			// nothing chambers here, so there is no muzzle to empty and no order to give
			if (seat == RK29_ELoadedSeat.NONE)
				return;

			RK29_Log.Trace(string.Format("[RK29] '%1' is carried zero times - '%2' starts empty (%3)",
				chosen.m_sId, g.m_sOwnerWeapon, kit.m_sKitName));
		}

		RK29_LoadedPick decided = new RK29_LoadedPick();
		decided.m_sPrefab = prefab;
		decided.m_bUnderbarrel = seat == RK29_ELoadedSeat.UNDERBARREL;

		array<ref RK29_LoadedPick> forSlot = outLoadedMags.Get(slot);
		if (!forSlot)
		{
			forSlot = {};
			outLoadedMags.Set(slot, forSlot);
		}
		forSlot.Insert(decided);
	}

	//------------------------------------------------------------------------------------------------
	static void AddSequenceOrder(notnull RK29_KitStruct kit, notnull RK29_LoadContext ctx,
		notnull array<ref RK29_LoadRun> runs, int capacity, notnull RK29_WeaponLoader loader, int slot,
		bool underbarrel, notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags)
	{
		array<int> positions = {};
		RK29_LoadOrder.Plan(ctx, runs, capacity, positions);
		if (positions.IsEmpty())
			return;

		array<ResourceName> sequence = {};
		foreach (int entry : positions)
		{
			sequence.Insert(LoadedRoundOf(kit, ctx, entry));
		}

		RK29_LoadedPick order = AddLoaderOrder(loadedMags, slot, loader, sequence.Count(), underbarrel,
			sequence[0]);
		order.m_aSequence = sequence;
	}

	//------------------------------------------------------------------------------------------------
	static ResourceName LoadedRoundOf(notnull RK29_KitStruct kit, notnull RK29_LoadContext ctx,
		int entry)
	{
		if (!ctx.m_Group.m_aEntries.IsIndexValid(entry))
			return ResourceName.Empty;

		RK29_ResolvedEntry loadedEntry = ctx.m_Group.m_aEntries[entry];
		RK29_EntryItem loadedItem;
		if (loadedEntry)
			loadedItem = RK29_EntryItem.Cast(loadedEntry.m_Def);
		if (!loadedItem)
			return ResourceName.Empty;

		return RK29_KitResolve.ResolveItemPrefabFor(loadedItem, kit.m_sFactionKey, ctx.m_Setup);
	}
}
