//------------------------------------------------------------------------------------------------
//! Puts a kit's clothes and equipment on a body, and the parts that ride on the clothes.
//------------------------------------------------------------------------------------------------
class RK29_WornPass
{
	//------------------------------------------------------------------------------------------------
	//! The watch and binocular slots. What the kit also names stays; the rest is emptied.
	static void DressEquipment(notnull RK29_DressPass pass)
	{
		// walk the entities: manager.GetStorages() does not list equipment storages
		array<BaseInventoryStorageComponent> storages = {};
		RK29_BodyStorages.CollectBodyStorages(pass.m_Body, storages);

		map<string, bool> satisfied = new map<string, bool>();
		BaseInventoryStorageComponent equipStorage;
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (!RK29_BodyStorages.IsManagedEquipmentStorage(storage, pass.m_Body))
				continue;
			equipStorage = storage;

			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot)
					continue;
				IEntity occupant = slot.GetAttachedEntity();
				if (!occupant)
					continue;

				ResourceName wanted;
				pass.m_Kit.m_mEquipment.Find(slot.GetSourceName(), wanted);

				if (wanted != ResourceName.Empty && RK29_PrefabName.Of(occupant) == wanted)
				{
					satisfied.Set(slot.GetSourceName(), true);
					continue;
				}

				RK29_Log.Trace("[RK29] equip-clear: " + RK29_PrefabName.FileOf(occupant) + " from " + slot.GetSourceName());
				pass.Doom(occupant, slot);
			}
		}

		pass.DeleteDoomed();

		if (!equipStorage)
		{
			if (!pass.m_Kit.m_mEquipment.IsEmpty())
				pass.Note("[RK29] no equipment storage - equipment skipped", LogLevel.WARNING);
			return;
		}

		foreach (string slotName, ResourceName prefab : pass.m_Kit.m_mEquipment)
		{
			if (satisfied.Contains(slotName))
				continue;
			if (!pass.SpawnInto(prefab, equipStorage, -1))
				pass.Note(string.Format("[RK29] equipment did not equip: %1", prefab),
					LogLevel.WARNING);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! What sits in a slot of a garment, like night vision on the helmet. After ReplaceClothing, so the
	//! garment is fresh from its prefab. If the slot is missing or disabled the item is not carried instead:
	//! night vision does nothing in a pouch.
	static void DressGarmentAttachments(notnull RK29_DressPass pass)
	{
		if (pass.m_Kit.m_mGarmentAttachments.IsEmpty())
			return;
		if (!pass.m_Loadout)
		{
			pass.Note("[RK29] no loadout storage - garment attachments skipped", LogLevel.WARNING);
			return;
		}

		foreach (string key, ResourceName prefab : pass.m_Kit.m_mGarmentAttachments)
		{
			string garmentSlot, slotName;
			if (!RK29_KitStruct.SplitGarmentSlotKey(key, garmentSlot, slotName))
			{
				pass.Note("[RK29] config ERROR - garment attachment key '" + key
					+ "' is not <loadout slot>/<slot on the garment>", LogLevel.ERROR);
				continue;
			}

			IEntity garment = RK29_BodyStorages.GarmentIn(pass.m_Loadout, garmentSlot);
			if (!garment)
			{
				pass.Note(string.Format("[RK29] garment attachment did not equip: nothing worn in %1 for %2",
					garmentSlot, FilePath.StripPath("" + prefab)), LogLevel.WARNING);
				continue;
			}

			// the base class also finds RHS's helmet storage, which is a subclass
			ClothNodeStorageComponent nodes = ClothNodeStorageComponent.Cast(garment.FindComponent(ClothNodeStorageComponent));
			int slotIdx = RK29_BodyStorages.EnabledSlotIndex(nodes, slotName);
			if (slotIdx < 0)
			{
				pass.Note(string.Format("[RK29] garment attachment did not equip: %1 has no enabled %2 slot for %3",
					RK29_PrefabName.FileOf(garment), slotName, FilePath.StripPath("" + prefab)), LogLevel.WARNING);
				continue;
			}

			InventoryStorageSlot seat = nodes.GetSlot(slotIdx);
			IEntity occupant;
			if (seat)
				occupant = seat.GetAttachedEntity();
			ResourceName displaced = RK29_PrefabName.Of(occupant);
			if (occupant && displaced == prefab)
				continue;
			if (occupant)
				pass.ForceDelete(occupant, seat);
			if (prefab == ResourceName.Empty)
				continue;

			if (pass.SpawnInto(prefab, nodes, slotIdx))
				continue;

			pass.Note(string.Format("[RK29] garment attachment did not equip: %1 refused %2 in %3",
				RK29_PrefabName.FileOf(garment), FilePath.StripPath("" + prefab), slotName), LogLevel.WARNING);
			if (displaced != ResourceName.Empty)
				pass.SpawnInto(displaced, nodes, slotIdx);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A garment whose slot name this body does not have is spawned with none named; the engine picks.
	static void ReplaceClothing(notnull RK29_DressPass pass)
	{
		if (!pass.m_Loadout)
		{
			pass.Note("[RK29] no loadout storage - clothing skipped", LogLevel.WARNING);
			return;
		}

		// list the old garments first: a spawn into slot i must not delete one spawned a step earlier
		int slotCount = pass.m_Loadout.GetSlotsCount();
		array<IEntity> oldGarments = {};
		for (int i = 0; i < slotCount; i++)
		{
			InventoryStorageSlot slot = pass.m_Loadout.GetSlot(i);
			if (slot)
				oldGarments.Insert(slot.GetAttachedEntity());
			else
				oldGarments.Insert(null);
		}

		// garments the kit also wears are replaced too, so nothing hidden in one survives. The disguise
		// system allows it only because Apply_S does it in one frame, with the score anchored and rebuilt
		for (int i = 0; i < slotCount; i++)
		{
			IEntity occupant = oldGarments[i];
			if (occupant)
				pass.ForceDelete(occupant, pass.m_Loadout.GetSlot(i));
		}

		map<string, bool> placed = new map<string, bool>();
		for (int i = 0; i < slotCount; i++)
		{
			InventoryStorageSlot slot = pass.m_Loadout.GetSlot(i);
			if (!slot)
				continue;

			ResourceName wanted;
			if (!pass.m_Kit.m_mClothing.Find(slot.GetSourceName(), wanted) || wanted == ResourceName.Empty)
				continue;

			if (pass.SpawnInto(wanted, pass.m_Loadout, i))
				placed.Set(slot.GetSourceName(), true);
			else
				pass.Note(string.Format("[RK29] clothing did not equip in slot %1: %2",
					slot.GetSourceName(), wanted), LogLevel.WARNING);
		}

		foreach (string slotName, ResourceName prefab : pass.m_Kit.m_mClothing)
		{
			if (prefab == ResourceName.Empty || placed.Contains(slotName))
				continue;
			if (pass.SpawnInto(prefab, pass.m_Loadout, -1))
				pass.Note(string.Format("[RK29] clothing slot '%1' not on this body - %2 routed by the"
					+ " engine", slotName, prefab), LogLevel.WARNING);
			else
				pass.Note(string.Format("[RK29] clothing did not equip: %1", prefab), LogLevel.WARNING);
		}
	}
}
