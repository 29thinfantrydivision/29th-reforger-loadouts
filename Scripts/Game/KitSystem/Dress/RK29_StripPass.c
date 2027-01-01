//------------------------------------------------------------------------------------------------
//! Takes the old kit off a body.
//------------------------------------------------------------------------------------------------
class RK29_StripPass
{
	//------------------------------------------------------------------------------------------------
	static void UnlinkDropped(notnull RK29_DressPass pass)
	{
		if (pass.m_bLocal)
			return;

		RplComponent rpl = RplComponent.Cast(pass.m_Body.FindComponent(RplComponent));
		if (!rpl || !rpl.GetNode())
			return;

		array<RplNode> dropped = {};
		CollectDropped(rpl.GetNode(), pass.m_Body, dropped);
		foreach (RplNode node : dropped)
		{
			node.SetParent(null);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectDropped(notnull RplNode parent, notnull IEntity body,
		notnull array<RplNode> outDropped)
	{
		for (RplNode node = parent.GetChildren(); node; node = node.GetSibling())
		{
			BaseRplComponent rpl = BaseRplComponent.Cast(node.GetMainItem());
			if (rpl && rpl.GetEntity() && !RK29_BodyStorages.IsOnBody(rpl.GetEntity(), body))
				outDropped.Insert(node);
			else
				CollectDropped(node, body, outDropped);
		}
	}

	//------------------------------------------------------------------------------------------------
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
	//! The equipped-weapon storage does not list the throwable slot, so StripWeapons misses it.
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
	//! Empties every storage the cargo planner fills. Only what is built into a garment stays (IsBuiltIn).
	static void StripStorages(notnull RK29_DressPass pass)
	{
		// not manager.GetStorages(): it misses some, like the Lifchik GL grenade belt, and stray gear hides
		// there
		array<BaseInventoryStorageComponent> storages = {};
		RK29_BodyStorages.CollectBodyStorages(pass.m_Body, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (!RK29_BodyStorages.IsCargoStorage(storage, pass.m_Body))
				continue;

			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot)
					continue;
				IEntity occupant = slot.GetAttachedEntity();
				if (!occupant)
					continue;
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
	//! Deletes any loose item the strips could not reach, and logs where it was.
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
			// without one it is cosmetic cloth, not gear, like the ALICE AR vest's e-tool carrier
			if (!iic)
				continue;

			InventoryStorageSlot slot = iic.GetParentSlot();
			if (!slot)
				continue; // not slotted anywhere the inventory owns - leave it
			if (RK29_BodyStorages.IsBuiltIn(slot, item))
				continue;
			// not IsCargoStorage: this is the only pass that clears the hands and the gadget slot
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
