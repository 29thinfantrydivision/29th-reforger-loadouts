//------------------------------------------------------------------------------------------------
//! Puts the chosen round or magazine into each gun.
//------------------------------------------------------------------------------------------------
class RK29_LoadedRoundPass
{
	//------------------------------------------------------------------------------------------------
	//! Seats the chosen loaded rounds. The loaded round is an ordinary entity in the muzzle's
	//! magazine-well slot (vanilla's arsenal swaps it exactly this way): delete what the prefab
	//! spawned, spawn the choice into the same slot. A pick with an empty prefab is the delete half
	//! alone - a freshly spawned weapon arrives with its authored magazine in the well, so doing
	//! nothing leaves a round behind; against an already-empty muzzle it is a no-op. One weapon can
	//! take two picks, each stating its own destination: the magazine and the underbarrel grenade.
	static void SeatLoadedMags(notnull SCR_InventoryStorageManagerComponent manager, notnull map<int, IEntity> slotEntities, notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags, int playerId)
	{
		foreach (int slotIdx, array<ref RK29_LoadedPick> picks : loadedMags)
		{
			if (!picks)
				continue;

			IEntity weapon;
			if (!slotEntities.Find(slotIdx, weapon) || !weapon)
			{
				// the resolve already took this round out of the spares - the log is the only witness
				RK29_DressPass.Note(string.Format("[RK29] loaded magazine skipped - no weapon in slot %1",
					slotIdx), LogLevel.WARNING);
				continue;
			}

			// a weapon's own storage holds both its attachment slots and its magazine wells
			BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(
				weapon.FindComponent(BaseInventoryStorageComponent));
			if (!storage)
			{
				RK29_DressPass.Note(string.Format("[RK29] loaded magazine skipped - no storage on %1",
					RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
				continue;
			}

			foreach (RK29_LoadedPick pick : picks)
			{
				if (pick)
					SeatOnePick(manager, weapon, storage, pick, playerId);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One pick into one muzzle: find the well the pick names, empty it, seat the choice. `storage`
	//! is the weapon's own, holding attachment slots and magazine wells alike; an underbarrel pick is
	//! usually answered by a storage on the launcher, so the destination is resolved per pick.
	protected static void SeatOnePick(notnull SCR_InventoryStorageManagerComponent manager,
		notnull IEntity weapon, notnull BaseInventoryStorageComponent storage, notnull RK29_LoadedPick pick, int playerId)
	{
		// "empty this muzzle", not "no instruction" - the targeting below is the same either way
		bool clearOnly = pick.m_sPrefab == ResourceName.Empty && !pick.m_Loader;

		BaseInventoryStorageComponent destStorage = storage;
		InventoryStorageSlot magSlot;
		if (pick.m_bUnderbarrel)
			magSlot = FindUnderbarrelMuzzleSlot(storage, destStorage);
		else
			magSlot = FindOwnMuzzleSlot(weapon, storage);

		if (!magSlot)
		{
			// an order to empty a muzzle this weapon does not have is already satisfied
			if (clearOnly)
				return;
			if (pick.m_bUnderbarrel)
				RK29_DressPass.Note(string.Format(
					"[RK29] loaded grenade skipped - no underbarrel muzzle on %1",
					RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
			else
				RK29_DressPass.Note(string.Format(
					"[RK29] loaded magazine skipped - no magazine well on %1",
					RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
			return;
		}

		// the gun's own loader seats its order its own way; nothing is deleted or spawned here
		if (pick.m_Loader)
		{
			RK29_SeatContext ctx = new RK29_SeatContext();
			ctx.m_Weapon = weapon;
			ctx.m_Seated = magSlot.GetAttachedEntity();
			ctx.m_Muzzle = BaseMuzzleComponent.Cast(magSlot.GetParentContainer());
			ctx.m_Order = pick;
			ctx.m_iPlayerId = playerId;
			if (!pick.m_Loader.Seat(ctx))
				RK29_DressPass.Note(string.Format("[RK29] %1 did not seat %2 round(s) in %3", pick.m_Loader.Type().ToString(),
					pick.m_iRounds, RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
			return;
		}

		IEntity seated = magSlot.GetAttachedEntity();
		// remembered so a replacement the well refuses does not leave the gun empty
		ResourceName seatedPrefab = RK29_PrefabName.Of(seated);
		if (seated)
		{
			// never asked of a clear: an occupant that cannot name itself must not read as a match
			if (!clearOnly && seatedPrefab == pick.m_sPrefab)
				return;

			RK29_DressPass.ForceDelete(manager, seated, magSlot);
		}

		if (clearOnly)
			return;

		IEntity unused;
		if (RK29_DressPass.SpawnInto(manager, pick.m_sPrefab, destStorage, magSlot.GetID(), unused))
			return;

		RK29_DressPass.Note(string.Format("[RK29] loaded magazine did not seat in %1: %2",
			RK29_PrefabName.FileOf(weapon), pick.m_sPrefab), LogLevel.WARNING);
		// the round it came with goes back: the spares are already short by one
		if (seatedPrefab != ResourceName.Empty
			&& RK29_DressPass.SpawnInto(manager, seatedPrefab, destStorage, magSlot.GetID(), unused))
			RK29_DressPass.Note(string.Format("[RK29] restored %1 into %2 instead",
				FilePath.StripPath("" + seatedPrefab), RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! The first slot whose container is a muzzle rather than an attachment point - vanilla's own
	//! test for a magazine well.
	protected static InventoryStorageSlot FindMuzzleSlot(BaseInventoryStorageComponent storage)
	{
		if (!storage)
			return null;

		for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = storage.GetSlot(i);
			if (!slot)
				continue;
			if (BaseMuzzleComponent.Cast(slot.GetParentContainer()))
				return slot;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The weapon's own magazine well. On an M203/GP-25 rifle the launcher is a separate attached
	//! entity with its own muzzle, so the rifle's well is the one whose muzzle component the rifle
	//! owns - which keeps a rifle magazine out of a 40mm tube. Falls back to the first muzzle slot.
	protected static InventoryStorageSlot FindOwnMuzzleSlot(notnull IEntity weapon, BaseInventoryStorageComponent storage)
	{
		if (!storage)
			return null;

		for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = storage.GetSlot(i);
			if (!slot)
				continue;
			BaseMuzzleComponent muzzle = BaseMuzzleComponent.Cast(slot.GetParentContainer());
			if (muzzle && muzzle.GetOwner() == weapon)
				return slot;
		}
		return FindMuzzleSlot(storage);
	}

	//------------------------------------------------------------------------------------------------
	//! The underbarrel launcher's chamber, and the storage owning it (`outStorage`, usually not the
	//! host's). An integral launcher registers its muzzle-in-magazine slot onto the host, so that is
	//! looked for first; otherwise the first attachment with a muzzle-parented slot - only a
	//! launcher has one.
	protected static InventoryStorageSlot FindUnderbarrelMuzzleSlot(
		notnull BaseInventoryStorageComponent weaponStorage, out BaseInventoryStorageComponent outStorage)
	{
		outStorage = weaponStorage;

		for (int i = 0, n = weaponStorage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = weaponStorage.GetSlot(i);
			if (!slot)
				continue;
			if (MuzzleInMagComponent.Cast(slot.GetParentContainer()))
				return slot;
		}

		for (int a = 0, an = weaponStorage.GetSlotsCount(); a < an; a++)
		{
			InventoryStorageSlot attachSlot = weaponStorage.GetSlot(a);
			if (!attachSlot)
				continue;
			IEntity attached = attachSlot.GetAttachedEntity();
			if (!attached)
				continue;

			BaseInventoryStorageComponent attachStorage = BaseInventoryStorageComponent.Cast(
				attached.FindComponent(BaseInventoryStorageComponent));
			InventoryStorageSlot found = FindMuzzleSlot(attachStorage);
			if (found)
			{
				outStorage = attachStorage;
				return found;
			}
		}

		outStorage = null;
		return null;
	}
}
