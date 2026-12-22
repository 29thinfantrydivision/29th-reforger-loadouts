//------------------------------------------------------------------------------------------------
//! Puts the chosen round or magazine into each gun.
//------------------------------------------------------------------------------------------------
class RK29_LoadedRoundPass
{
	//------------------------------------------------------------------------------------------------
	//! The loaded round is an entity in the muzzle's magazine slot: delete it and spawn the chosen one there.
	//! A pick with an empty prefab only deletes, because a fresh weapon arrives with its prefab's magazine.
	//! One gun can have two picks, the magazine and the underbarrel grenade.
	static void SeatLoadedMags(notnull RK29_DressPass pass,
		notnull map<int, ref array<ref RK29_LoadedPick>> loadedMags)
	{
		foreach (int slotIdx, array<ref RK29_LoadedPick> picks : loadedMags)
		{
			if (!picks)
				continue;

			IEntity weapon;
			if (!pass.m_mGuns.Find(slotIdx, weapon) || !weapon)
			{
				// the round is already off the spares, so only the log shows it
				pass.Note(string.Format("[RK29] loaded magazine skipped - no weapon in slot %1",
					slotIdx), LogLevel.WARNING);
				continue;
			}

			BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(
				weapon.FindComponent(BaseInventoryStorageComponent));
			if (!storage)
			{
				pass.Note(string.Format("[RK29] loaded magazine skipped - no storage on %1",
					RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
				continue;
			}

			foreach (RK29_LoadedPick pick : picks)
			{
				if (pick)
					SeatOnePick(pass, weapon, storage, pick);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! `storage` is the weapon's own, with its attachment slots and magazine wells; an underbarrel round
	//! usually goes into the launcher's.
	protected static void SeatOnePick(notnull RK29_DressPass pass, notnull IEntity weapon,
		notnull BaseInventoryStorageComponent storage, notnull RK29_LoadedPick pick)
	{
		bool clearOnly = pick.m_sPrefab == ResourceName.Empty && !pick.m_Loader;

		BaseInventoryStorageComponent destStorage = storage;
		InventoryStorageSlot magSlot;
		if (pick.m_bUnderbarrel)
			magSlot = FindUnderbarrelMuzzleSlot(storage, destStorage);
		else
			magSlot = FindOwnMuzzleSlot(weapon, storage);

		if (!magSlot)
		{
			if (clearOnly)
				return;
			if (pick.m_bUnderbarrel)
				pass.Note(string.Format(
					"[RK29] loaded grenade skipped - no underbarrel muzzle on %1",
					RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
			else
				pass.Note(string.Format(
					"[RK29] loaded magazine skipped - no magazine well on %1",
					RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
			return;
		}

		// the gun's own loader seats its order; nothing is deleted or spawned here
		if (pick.m_Loader)
		{
			RK29_SeatContext ctx = new RK29_SeatContext();
			ctx.m_Weapon = weapon;
			ctx.m_Seated = magSlot.GetAttachedEntity();
			ctx.m_Muzzle = BaseMuzzleComponent.Cast(magSlot.GetParentContainer());
			ctx.m_Order = pick;
			ctx.m_iPlayerId = pass.m_iPlayerId;
			if (!pick.m_Loader.Seat(ctx))
				pass.Note(string.Format("[RK29] %1 did not seat %2 round(s) in %3", pick.m_Loader.Type().ToString(),
					pick.m_iRounds, RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
			return;
		}

		IEntity seated = magSlot.GetAttachedEntity();
		// goes back in if the well refuses the new one, or the gun is empty and the spares one short
		ResourceName seatedPrefab = RK29_PrefabName.Of(seated);
		if (seated)
		{
			// never for a clear: an occupant with no prefab name must not read as a match
			if (!clearOnly && seatedPrefab == pick.m_sPrefab)
				return;

			pass.ForceDelete(seated, magSlot);
		}

		if (clearOnly)
			return;

		if (pass.SpawnInto(pick.m_sPrefab, destStorage, magSlot.GetID()))
			return;

		pass.Note(string.Format("[RK29] loaded magazine did not seat in %1: %2",
			RK29_PrefabName.FileOf(weapon), pick.m_sPrefab), LogLevel.WARNING);
		if (seatedPrefab != ResourceName.Empty
			&& pass.SpawnInto(seatedPrefab, destStorage, magSlot.GetID()))
			pass.Note(string.Format("[RK29] restored %1 into %2 instead",
				FilePath.StripPath("" + seatedPrefab), RK29_PrefabName.FileOf(weapon)), LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	//! The first slot whose container is a muzzle, which is vanilla's own test for a magazine well.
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
	//! The well whose muzzle the weapon itself owns. An M203 or GP-25 is an attached entity with its own
	//! muzzle, and a rifle magazine must not go into it.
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
	//! `outStorage` is usually the launcher's, not the weapon's. An integral launcher puts its chamber slot
	//! on the weapon, so that is tried first; else the first attachment with a muzzle.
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
