//------------------------------------------------------------------------------------------------
//! What is on a body, and which step of a dress owns it.
//------------------------------------------------------------------------------------------------
class RK29_BodyStorages
{
	//------------------------------------------------------------------------------------------------
	static bool IsInsideWeapon(IEntity item)
	{
		IEntity p = item.GetParent();
		while (p)
		{
			if (p.FindComponent(WeaponComponent))
				return true;
			p = p.GetParent();
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Did the garment prefab put this occupant here (structure), or did something clip it in (gear)?
	static bool IsSlotAuthored(InventoryStorageSlot slot, IEntity occupant)
	{
		if (!slot || !occupant)
			return false;
		ResourceName tmpl = slot.GetSlotTemplate();
		if (tmpl == ResourceName.Empty)
			return false;

		return RK29_PrefabName.Of(occupant) == tmpl;
	}

	//------------------------------------------------------------------------------------------------
	//! Every storage on the character and all attached descendants; manager registration plays no part.
	static void CollectBodyStorages(IEntity entity, notnull array<BaseInventoryStorageComponent> outStorages)
	{
		WalkBodyStorages(entity, outStorages, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! The depth ceiling is the entity tree's, not the attachment walk's: a pouch on a vest on a body
	//! is three deep already.
	protected static void WalkBodyStorages(IEntity entity, notnull array<BaseInventoryStorageComponent> outStorages, int depth)
	{
		if (!entity || depth > 8)
			return;

		array<Managed> comps = {};
		entity.FindComponents(BaseInventoryStorageComponent, comps);
		foreach (Managed m : comps)
		{
			BaseInventoryStorageComponent storage = BaseInventoryStorageComponent.Cast(m);
			if (storage)
				outStorages.Insert(storage);
		}

		IEntity child = entity.GetChildren();
		while (child)
		{
			WalkBodyStorages(child, outStorages, depth + 1);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsOnWeapon(BaseInventoryStorageComponent storage)
	{
		IEntity e = storage.GetOwner();
		while (e)
		{
			if (e.FindComponent(WeaponComponent))
				return true;
			e = e.GetParent();
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The character-carried plain equipment storage (watch/binocular slots) DressEquipment manages.
	//! Garment strap storages are also SCR_EquipmentStorageComponent but belong to the item pass.
	//! RK29_QuickBarRestore.NoteRequest reads it too: a same-prefab occupant here survives a re-kit.
	static bool IsManagedEquipmentStorage(BaseInventoryStorageComponent storage, IEntity character)
	{
		if (!SCR_EquipmentStorageComponent.Cast(storage))
			return false;
		if (IsBodyStateStorage(storage))
			return false;
		return storage.GetOwner() == character;
	}

	//------------------------------------------------------------------------------------------------
	//! Applied tourniquets, saline, dogtags: condition and identity, never loadout - never written to.
	static bool IsBodyStateStorage(BaseInventoryStorageComponent storage)
	{
		return SCR_IdentityItemStorageComponent.Cast(storage)
			|| SCR_SalineStorageComponent.Cast(storage)
			|| SCR_TourniquetStorageComponent.Cast(storage);
	}

	//------------------------------------------------------------------------------------------------
	//! Is this storage one the cargo pass owns? Asked identically by the strip that empties them and
	//! the collect that fills them, or a container one sees and the other does not is either gear
	//! that survives an apply or gear that vanishes into it. What another pass owns is not cargo:
	//! garment slots, weapon slots, anything mounted on a weapon, the medical/identity storages.
	//! Nothing owned by the character entity is cargo either - those are the hands and the
	//! gadget/offhand slot, capacity 1 and accepting anything: the planner scored them like any
	//! container, each new item displaced the last, and the survivor was taken into the left hand on
	//! spawn - the auto-equipped compass. Slots on worn gear belong to the garment and are left
	//! alone. A garment's cloth-node storage (RHS helmet NVG/velcro/rail slots) is
	//! DressGarmentAttachments' domain: it accepts only cloth pieces, so as a container it could
	//! only waste probes, and it needs no strip - ReplaceClothing deletes and respawns the garment
	//! whole. RK29_CargoPlanner.CollectPlaces adds one exclusion of its own on top of this.
	static bool IsCargoStorage(BaseInventoryStorageComponent storage, IEntity character)
	{
		if (!storage)
			return false;
		if (EquipedLoadoutStorageComponent.Cast(storage)
			|| EquipedWeaponStorageComponent.Cast(storage)
			|| ClothNodeStorageComponent.Cast(storage))
			return false;
		if (IsBodyStateStorage(storage))
			return false;
		if (storage.GetOwner() == character)
			return false;

		return !IsOnWeapon(storage);
	}

	//------------------------------------------------------------------------------------------------
	//! The garment worn in the loadout slot of that source name - the key ReplaceClothing dresses by.
	//! Public because the menu asks it of the mannequin: RK29_MannequinDress.GarmentAt pictures a
	//! helmet with what is seated on it, and a second copy of this walk could disagree with the dress.
	static IEntity GarmentIn(notnull EquipedLoadoutStorageComponent loadoutStorage, string slotName)
	{
		for (int i = 0, n = loadoutStorage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = loadoutStorage.GetSlot(i);
			if (slot && slot.GetSourceName() == slotName)
				return slot.GetAttachedEntity();
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Index of the storage's enabled loadout slot of that source name, -1 for none. The index is what
	//! TrySpawnPrefabToStorage takes for a cloth-node storage - the same number RHS's own attach
	//! action passes, from a GetSlot(i) walk. A disabled slot is one the helmet declares but does
	//! not offer: the vanilla PASGT's NVG slot under RHS.
	static int EnabledSlotIndex(ClothNodeStorageComponent storage, string slotName)
	{
		if (!storage)
			return -1;
		for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
		{
			LoadoutSlotInfo slot = LoadoutSlotInfo.Cast(storage.GetSlot(i));
			if (slot && slot.IsEnabled() && slot.GetSourceName() == slotName)
				return i;
		}
		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! Part of the garment rather than gear in it: its prefab put it there, and it is a container or a
	//! piece of cloth. The bayonet a scabbard spawns with and a vest's canteens are gear.
	static bool IsBuiltIn(InventoryStorageSlot slot, notnull IEntity occupant)
	{
		return IsSlotAuthored(slot, occupant)
			&& (occupant.FindComponent(BaseInventoryStorageComponent)
				|| occupant.FindComponent(BaseLoadoutClothComponent));
	}
}
