//------------------------------------------------------------------------------------------------
//! Dresses a preview body, for the loadout menu (RK29_MannequinView) and the deploy screen
//! (RK29_LoadoutPreview). Everything is local: nothing is replicated or in anyone's inventory.
//------------------------------------------------------------------------------------------------
class RK29_MannequinDress
{
	//------------------------------------------------------------------------------------------------
	//! Puts the whole kit on the body. Every call needs a freshly spawned body: SelectPrimary leaves a
	//! binding the next strip cannot undo, so a second dress is refused slot 0 and stands there without its
	//! primary. Emptying the hands with TryEquipRightHandItem, dropping SelectPrimary and SetSlotWeapon(slot,
	//! null) were all tried and all failed.
	static void ApplyLoaded(notnull IEntity body, notnull RK29_ResolvedKit resolved, string subject,
		out array<ResourceName> outDropped = null)
	{
		RK29_KitStruct kit = resolved.m_Kit;
		array<ResourceName> dropped;
		outDropped = null;
		// quiet and local: the body has no replication, so the inventory manager's requests would go nowhere
		// and leave it naked. See RK29_DressPass.m_bLocal
		if (!RK29_KitApply.Place(body, resolved, dropped, true, true))
		{
			Print(string.Format("[RK29] %1: not a soldier - no inventory storage manager on the"
				+ " body", subject), LogLevel.WARNING);
			return;
		}

		RK29_FacePaint.Apply(body, kit.m_eFacePaint, true);

		IEntity primary;
		if (kit.m_mWeapons.Contains(0))
			primary = WeaponAt(body, 0);
		if (primary)
			SelectPrimary(body, primary);

		outDropped = dropped;
		ReportLoaded(subject, body, kit, dropped);
	}

	//------------------------------------------------------------------------------------------------
	//! Prints only when something was dropped or a weapon did not seat. Each weapon is looked up in its own
	//! slot, because a count alone can come out right with a gun missing.
	protected static void ReportLoaded(string subject, notnull IEntity body,
		notnull RK29_KitStruct kit, array<ResourceName> dropped)
	{
		// not OccupiedSlots: the weapon storage also holds the grenade
		int weaponsWanted = 0;
		int weaponsSeated = 0;
		string missing;
		foreach (int slotIdx, ResourceName weapon : kit.m_mWeapons)
		{
			if (weapon == ResourceName.Empty)
				continue;

			weaponsWanted++;

			ResourceName standing;
			IEntity seated = WeaponAt(body, slotIdx);
			if (seated)
			{
				EntityPrefabData epd = seated.GetPrefabData();
				if (epd)
					standing = epd.GetPrefabName();
			}
			if (standing == weapon)
			{
				weaponsSeated++;
				continue;
			}

			missing = missing + " slot" + slotIdx.ToString() + ":" + FilePath.StripPath("" + weapon);
		}

		bool anyDropped = dropped && !dropped.IsEmpty();
		if (missing == "" && !anyDropped)
			return;

		int dressed = OccupiedSlots(EquipedLoadoutStorageComponent.Cast(
			body.FindComponent(EquipedLoadoutStorageComponent)));

		string suffix = ", " + RK29_KitWeight.WeightLabel(RK29_KitWeight.LiveTotal(body));

		if (anyDropped)
			suffix = suffix + " | " + dropped.Count().ToString() + " DROPPED";

		if (missing != "")
			suffix = suffix + " | WEAPON NOT SEATED - the weight below is short by it:" + missing;

		Report(subject, dressed, kit.m_mClothing.Count(), weaponsSeated, weaponsWanted, "",
			suffix, LogLevel.WARNING);
	}

	//------------------------------------------------------------------------------------------------
	protected static int OccupiedSlots(BaseInventoryStorageComponent storage)
	{
		if (!storage)
			return 0;

		int filled = 0;
		for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = storage.GetSlot(i);
			if (slot && slot.GetAttachedEntity())
				filled++;
		}
		return filled;
	}

	//------------------------------------------------------------------------------------------------
	//! The weapon in this list position of the body's weapon storage, null for none. The dress writes by slot
	//! ID; the two are the same on every body prefab we use. If one ever differs, match on slot.GetID() here.
	static IEntity WeaponAt(notnull IEntity body, int slot)
	{
		EquipedWeaponStorageComponent weaponStorage = EquipedWeaponStorageComponent.Cast(
			body.FindComponent(EquipedWeaponStorageComponent));
		if (!weaponStorage || slot < 0 || slot >= weaponStorage.GetSlotsCount())
			return null;

		InventoryStorageSlot storageSlot = weaponStorage.GetSlot(slot);
		if (!storageSlot)
			return null;

		return storageSlot.GetAttachedEntity();
	}

	//------------------------------------------------------------------------------------------------
	static IEntity GarmentAt(notnull IEntity body, string slotName)
	{
		EquipedLoadoutStorageComponent loadoutStorage = EquipedLoadoutStorageComponent.Cast(
			body.FindComponent(EquipedLoadoutStorageComponent));
		if (!loadoutStorage)
			return null;

		return RK29_BodyStorages.GarmentIn(loadoutStorage, slotName);
	}

	//------------------------------------------------------------------------------------------------
	static BaseWorld PreviewWorld(ItemPreviewManagerEntity manager, ResourceName prefab)
	{
		if (!manager)
			return null;

		IEntity template = manager.ResolvePreviewEntityForPrefab(prefab);
		if (!template)
			return null;

		return template.GetWorld();
	}

	//------------------------------------------------------------------------------------------------
	//! Without this the rifle stays slung. The binding it leaves cannot be cleared from script: see
	//! ApplyLoaded.
	protected static void SelectPrimary(notnull IEntity body, notnull IEntity primary)
	{
		BaseWeaponManagerComponent weaponManager = BaseWeaponManagerComponent.Cast(
			body.FindComponent(BaseWeaponManagerComponent));
		if (!weaponManager)
			return;

		array<WeaponSlotComponent> weaponSlots = {};
		weaponManager.GetWeaponsSlots(weaponSlots);
		foreach (WeaponSlotComponent ws : weaponSlots)
		{
			if (ws && ws.GetWeaponEntity() == primary)
			{
				weaponManager.SelectWeapon(ws);
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void Report(string subject, int dressed, int dressWanted, int armed,
		int weaponsWanted, string unresolved, string suffix = "", LogLevel level = LogLevel.NORMAL)
	{
		string report = "[RK29] " + subject + ": " + dressed.ToString() + "/" + dressWanted.ToString()
			+ " garment(s), " + armed.ToString() + "/" + weaponsWanted.ToString() + " weapon(s)";
		if (unresolved != "")
			report = report + " | UNRESOLVED:" + unresolved;
		Print(report + suffix, level);
	}
}
