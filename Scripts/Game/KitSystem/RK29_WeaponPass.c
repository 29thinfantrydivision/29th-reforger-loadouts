//------------------------------------------------------------------------------------------------
//! Puts a kit's guns in their slots.
//------------------------------------------------------------------------------------------------
class RK29_WeaponPass
{
	//------------------------------------------------------------------------------------------------
	//! Exact slot or nothing. A retry at slotId -1 lets the engine route a refused weapon anywhere in
	//! the weapon storage, which is how an apply comes out with the rifle and the launcher in each
	//! other's slots; vanilla never blind-routes into weapon storage either. A missing weapon is
	//! diagnosable, a scrambled loadout is not.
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
				// out from under the quiet gate deliberately, the one exception: a slot the kit
				// names refusing its weapon is a fault every time - it stayed silent while the F4
				// mannequin lost its slot-0 gun and the weight row read short. The occupancy string
				// separates "the strip left it there" from "the weapon does not fit that slot".
				Print(string.Format(
					"[RK29] weapon slot %1 refused %2 (%3) - weapon skipped, not rerouted",
					slotIdx, FilePath.StripPath("" + prefab), SlotOccupancy(pass.m_Body, slotIdx)),
					LogLevel.WARNING);
				continue;
			}

			// the manager's callback answers through replication, which a preview body may not have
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
	//! Occupancy of the weapon slot with this id, for the refusal log - occupied means the strip
	//! failed, empty means the weapon cannot go in that slot. Through the weapon manager, not
	//! weaponStorage.GetSlot(id): that takes a list position, and a slot ID means GetWeaponSlotIndex().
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
	//! Which of the kit's grenades PrimeGrenadeSlot puts in the slot: the first frag, else the first
	//! grenade, Empty for none. Pure, so RK29_QuickBar can leave that copy out of what a bar may use.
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
	//! If the throwable slot is empty and the kit carries grenades, put one there (frag preferred).
	//! Returns the prefab primed so the caller can leave it out of the cargo pass. "Frag" is read
	//! off the file name (a `Grenade_` prefix), which is vanilla's naming convention and not a rule:
	//! a grenade named otherwise is still primed, just without the preference. It must not be
	//! removed from the batches: the kit struct handed in can be a shared, session-lived object (the
	//! boot-composed RK29_Kit.m_Standard), and editing it loses the kit a grenade on every later apply.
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
