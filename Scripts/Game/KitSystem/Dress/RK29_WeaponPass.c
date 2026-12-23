//------------------------------------------------------------------------------------------------
//! Puts a kit's guns in their slots.
//------------------------------------------------------------------------------------------------
class RK29_WeaponPass
{
	//------------------------------------------------------------------------------------------------
	//! A weapon its slot refuses is skipped. Do not retry with slotId -1: the engine then puts it in any
	//! slot, and the rifle and the launcher end up in each other's.
	static void DressWeapons(notnull RK29_DressPass pass)
	{
		if (!pass.m_Weapons)
		{
			pass.Note("[RK29] no weapon storage - weapons skipped", LogLevel.WARNING);
			return;
		}

		foreach (int slotIdx, ResourceName prefab : pass.m_Kit.m_mWeapons)
		{
			IEntity spawned;
			if (!pass.SpawnInto(prefab, pass.m_Weapons, slotIdx, spawned))
			{
				// not through Note: this is a fault every time, and a preview would hide it
				Print(string.Format(
					"[RK29] weapon slot %1 refused %2 (%3) - weapon skipped, not rerouted",
					slotIdx, FilePath.StripPath("" + prefab), SlotOccupancy(pass.m_Body, slotIdx)),
					LogLevel.WARNING);
				continue;
			}

			// the manager's route may not return its entity (RK29_DressPass.SpawnInto)
			if (!spawned)
			{
				for (int s = 0, sn = pass.m_Weapons.GetSlotsCount(); s < sn; s++)
				{
					InventoryStorageSlot seat = pass.m_Weapons.GetSlot(s);
					if (seat && seat.GetID() == slotIdx)
					{
						spawned = seat.GetAttachedEntity();
						break;
					}
				}
			}
			if (spawned)
				pass.m_mGuns.Set(slotIdx, spawned);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Occupied means the strip failed; empty means the weapon does not fit. Not weaponStorage.GetSlot(id):
	//! that takes a list position, and a slot id is GetWeaponSlotIndex().
	protected static string SlotOccupancy(IEntity character, int slotId)
	{
		ChimeraCharacter chimera = ChimeraCharacter.Cast(character);
		if (!chimera || !chimera.GetCharacterController())
			return "occupancy unknown";
		BaseWeaponManagerComponent wm = chimera.GetCharacterController().GetWeaponManagerComponent();
		if (!wm)
			return "occupancy unknown";

		array<WeaponSlotComponent> slots = {};
		wm.GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent ws : slots)
		{
			if (!ws || ws.GetWeaponSlotIndex() != slotId)
				continue;
			IEntity occupant = ws.GetWeaponEntity();
			if (occupant)
				return "still occupied by " + RK29_PrefabName.FileOf(occupant);
			return "slot is empty - the weapon does not fit it";
		}
		return "no slot with that id on this body";
	}

	//------------------------------------------------------------------------------------------------
	//! The first frag, else the first grenade; Empty for none. Frags are named `Grenade_`, as vanilla's.
	static ResourceName GrenadeToPrime(notnull RK29_KitStruct kit)
	{
		ResourceName best;
		foreach (RK29_KitItemBatch batch : kit.m_aItems)
		{
			foreach (ResourceName prefab : batch.m_aPrefabs)
			{
				string path = "" + prefab;
				if (!path.Contains("/Grenades/"))
					continue;
				int slash = path.LastIndexOf("/");
				if (path.IndexOfFrom(slash + 1, "Grenade_") == slash + 1)
					return prefab;
				if (best == ResourceName.Empty)
					best = prefab;
			}
		}
		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Returns what it put in the slot, for the caller to leave out of the cargo. Do not take it out of the
	//! kit's batches instead: the kit can be the shared RK29_Kit.m_Standard, and every later apply would be a
	//! grenade short.
	static ResourceName PrimeGrenadeSlot(notnull RK29_DressPass pass)
	{
		if (!pass.m_Weapons)
			return ResourceName.Empty;

		CharacterGrenadeSlotComponent grenadeSlot = CharacterGrenadeSlotComponent.Cast(
			pass.m_Body.FindComponent(CharacterGrenadeSlotComponent));
		if (!grenadeSlot || grenadeSlot.GetWeaponEntity())
			return ResourceName.Empty; // no slot, or already occupied (kit-authored keep)

		ResourceName grenade = GrenadeToPrime(pass.m_Kit);
		if (grenade == ResourceName.Empty)
			return ResourceName.Empty;

		if (!pass.SpawnInto(grenade, pass.m_Weapons, -1))
			return ResourceName.Empty;

		RK29_Log.Trace("[RK29] primed grenade slot: " + FilePath.StripPath("" + grenade));
		return grenade;
	}
}
