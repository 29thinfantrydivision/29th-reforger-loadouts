//------------------------------------------------------------------------------------------------
//! Takes the old kit off a body.
//------------------------------------------------------------------------------------------------
class RK29_StripPass
{
	//------------------------------------------------------------------------------------------------
	//! Deletes every weapon-slot occupant, same-prefab weapons included (rationale in Place).
	static void StripWeapons(notnull RK29_DressPass pass)
	{
		if (!pass.m_Weapons)
			return;

		for (int i = 0, n = pass.m_Weapons.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = pass.m_Weapons.GetSlot(i);
			if (!slot)
				continue;
			IEntity item = slot.GetAttachedEntity();
			if (!item)
				continue;

			pass.ForceDelete(item, slot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The throwable slot is a CharacterGrenadeSlotComponent, not enumerated by the equipped-weapon
	//! storage (proven empirically: a primed smoke survives every apply). Kits carry grenades as
	//! items only and the dress primes one from cargo, so every occupant goes.
	static void StripGrenadeSlots(notnull RK29_DressPass pass)
	{
		array<Managed> slots = {};
		pass.m_Body.FindComponents(CharacterGrenadeSlotComponent, slots);
		foreach (Managed m : slots)
		{
			CharacterGrenadeSlotComponent slot = CharacterGrenadeSlotComponent.Cast(m);
			if (!slot)
				continue;
			IEntity grenade = slot.GetWeaponEntity();
			if (!grenade)
				continue;

			RK29_Log.Trace("[RK29] strip: " + RK29_PrefabName.FileOf(grenade) + " from grenade slot");
			pass.ForceDelete(grenade, slot.GetSlotInfo());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One strip rule instead of per-category patches: walk every storage on the body and delete
	//! every slot occupant, except storages another pass owns and occupants that are structure. No
	//! item-category or slot-name knowledge - anything gear-like in a storage slot dies here and
	//! DressX rebuilds from config. Skipped domains: garment slots, weapon slots, storages on
	//! weapons, the managed equipment storage, medical/identity. Kept: containers and cloth pieces.
	static void StripStorages(notnull RK29_DressPass pass)
	{
		// entity-tree walk rather than manager.GetStorages(): the strip wants everything on the body,
		// managed or not - an unmanaged storage (the Lifchik GL grenade belt) hides stray gear
		array<BaseInventoryStorageComponent> storages = {};
		RK29_BodyStorages.CollectBodyStorages(pass.m_Body, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			// the whole skip list is IsCargoStorage - exactly the containers the cargo pass refills
			if (!RK29_BodyStorages.IsCargoStorage(storage, pass.m_Body))
				continue;

			// collect first, delete after (RK29_DressPass.Doom)
			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot)
					continue;
				IEntity occupant = slot.GetAttachedEntity();
				if (!occupant)
					continue;
				// The keep rule, with no item-type taxonomy: an occupant is structure iff the
				// slot's authored template spawned it and it is a container or a cloth piece.
				// Authored non-structure - the bayonet a scabbard auto-spawns, vest canteens - is
				// gear; BI's quirks (a shovel authored as clothing) cannot leak through.
				if (RK29_BodyStorages.IsBuiltIn(slot, occupant))
				{
					RK29_Log.Trace("[RK29] kept(authored): " + RK29_PrefabName.FileOf(occupant) + " @ " + RK29_PrefabName.OwnerFileOf(storage) + "/" + slot.GetSourceName());
					continue;
				}

				pass.Doom(occupant, slot);
				RK29_Log.Trace("[RK29] strip: " + RK29_PrefabName.FileOf(occupant) + " from " + RK29_PrefabName.OwnerFileOf(storage) + "/" + slot.GetSourceName());
			}
		}

		pass.DeleteDoomed();
	}

	//------------------------------------------------------------------------------------------------
	//! Enforcement backstop: after the strip, any loose item still on the body is unwanted. Logs
	//! where each survivor hid, then deletes it - what stops the stacking e-tool accumulating.
	static void SweepRemaining(notnull RK29_DressPass pass)
	{
		array<IEntity> items = {};
		pass.m_Manager.GetItems(items);
		foreach (IEntity item : items)
		{
			if (!item || item.FindComponent(WeaponComponent))
				continue;
			if (RK29_BodyStorages.IsInsideWeapon(item))
				continue; // a weapon owns its loaded mags/attachments

			InventoryItemComponent iic = InventoryItemComponent.Cast(item.FindComponent(InventoryItemComponent));
			// no InventoryItemComponent = not gear but cosmetic cloth on a garment's LoadoutSlotInfo
			// - the ALICE AR vest's e-tool carrier. With no parent slot every keep rule below is
			// unreachable for it, and it fell through: the AR lost the shovel pouch on every apply.
			if (!iic)
				continue;

			InventoryStorageSlot slot = iic.GetParentSlot();
			if (!slot)
				continue; // not slotted anywhere the inventory owns - leave it
			// same keep rule as the strip: authored and structural
			if (RK29_BodyStorages.IsBuiltIn(slot, item))
				continue;
			// Not IsCargoStorage: where that predicate refuses every storage the character entity
			// owns, this pass wants most of them - the hands and the gadget slot are what nothing
			// else clears (the auto-equipped compass). Only the named equipment domain is spared.
			BaseInventoryStorageComponent slotStorage = slot.GetStorage();
			if (slotStorage)
			{
				if (EquipedLoadoutStorageComponent.Cast(slotStorage))
					continue; // worn garment
				if (RK29_BodyStorages.IsManagedEquipmentStorage(slotStorage, pass.m_Body))
					continue; // DressEquipment's delta domain
				if (RK29_BodyStorages.IsBodyStateStorage(slotStorage))
					continue;
			}
			if (item.IsDeleted())
				continue; // went with a container deleted a step earlier
			string where;
			if (slotStorage)
				where = slotStorage.ClassName() + " on " + RK29_PrefabName.OwnerFileOf(slotStorage) + "/" + slot.GetSourceName();
			else
				where = "slot-without-storage/" + slot.GetSourceName();
			string parentName = "none";
			if (item.GetParent())
				parentName = RK29_PrefabName.FileOf(item.GetParent());
			pass.Note(string.Format("[RK29] UNSWEPT: %1 | %2 | parent=%3", RK29_PrefabName.FileOf(item),
				where, parentName), LogLevel.WARNING);

			pass.ForceDelete(item, slot);
		}
	}
}
