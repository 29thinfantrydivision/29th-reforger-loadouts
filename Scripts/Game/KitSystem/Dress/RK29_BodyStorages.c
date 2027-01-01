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
	static bool IsOnBody(IEntity item, notnull IEntity body)
	{
		IEntity p = item.GetParent();
		while (p)
		{
			if (p == body)
				return true;
			p = p.GetParent();
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whether the garment's prefab put this occupant here.
	protected static bool IsSlotAuthored(InventoryStorageSlot slot, IEntity occupant)
	{
		if (!slot || !occupant)
			return false;
		ResourceName tmpl = slot.GetSlotTemplate();
		if (tmpl == ResourceName.Empty)
			return false;

		return RK29_PrefabName.Of(occupant) == tmpl;
	}

	//------------------------------------------------------------------------------------------------
	//! Every storage on the body, including those the inventory manager never registered.
	static void CollectBodyStorages(IEntity entity, notnull array<BaseInventoryStorageComponent> outStorages)
	{
		WalkBodyStorages(entity, outStorages, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! The depth is counted in entities: a pouch on a vest on a body is already three deep.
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
	//! The watch and binocular slots on the character itself. Straps on garments use the same class, but
	//! belong to the cargo.
	static bool IsManagedEquipmentStorage(BaseInventoryStorageComponent storage, IEntity character)
	{
		if (!SCR_EquipmentStorageComponent.Cast(storage))
			return false;
		if (IsBodyStateStorage(storage))
			return false;
		return storage.GetOwner() == character;
	}

	//------------------------------------------------------------------------------------------------
	//! Applied tourniquets, saline and dogtags are the body's own state: never strip or fill them.
	static bool IsBodyStateStorage(BaseInventoryStorageComponent storage)
	{
		return SCR_IdentityItemStorageComponent.Cast(storage)
			|| SCR_SalineStorageComponent.Cast(storage)
			|| SCR_TourniquetStorageComponent.Cast(storage);
	}

	//------------------------------------------------------------------------------------------------
	//! What the strip empties and the cargo planner fills. Both must ask this, or gear outlives an apply or
	//! vanishes in it. Nothing the character itself owns counts: those are the hands and the gadget slot,
	//! which accept anything, and an item spawned there ends up in the left hand. Cloth-node storages belong
	//! to DressGarmentAttachments and are replaced with their garment.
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
	//! The index is what TrySpawnPrefabToStorage takes for a cloth-node storage; -1 for none. A disabled slot
	//! is one the garment declares but does not offer, like the vanilla PASGT's NVG slot under RHS.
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
	//! Part of the garment, not gear in it: its prefab put it there, and it is a container or a piece of
	//! cloth. The bayonet a scabbard spawns with and a vest's canteens are gear.
	static bool IsBuiltIn(InventoryStorageSlot slot, notnull IEntity occupant)
	{
		return IsSlotAuthored(slot, occupant)
			&& (occupant.FindComponent(BaseInventoryStorageComponent)
				|| occupant.FindComponent(BaseLoadoutClothComponent));
	}
}
