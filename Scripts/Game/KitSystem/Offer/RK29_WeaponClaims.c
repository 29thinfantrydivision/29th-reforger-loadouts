//------------------------------------------------------------------------------------------------
//! Which gun takes which weapon slot on the body, for one offer and its picks.
//------------------------------------------------------------------------------------------------
class RK29_WeaponClaims
{
	ref map<int, ResourceName> m_mGuns = new map<int, ResourceName>();  // body slot -> the gun in it
	ref map<string, int> m_mSlotOfGun = new map<string, int>();         // weapon id -> its first slot
	ref map<string, int> m_mSlotOfGroup = new map<string, int>();       // weapon group id -> slot
	protected ref array<int> m_aTaken = {};
	ref array<string> m_aUnplaced = {};     // weapon ids no slot was left for
	ref array<string> m_aRepeated = {};     // weapon ids more than one group puts in the kit

	//------------------------------------------------------------------------------------------------
	void RK29_WeaponClaims(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsWeaponGroup())
				continue;

			string gun;
			ResourceName prefab = GunOf(RK29_GroupAnswer.ExclusiveAnswer(g, picks), setup, gun);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = ClaimSlot(prefab);
			if (slot < 0)
			{
				m_aUnplaced.Insert(gun);
				continue;
			}

			m_mGuns.Set(slot, prefab);
			m_mSlotOfGroup.Set(g.m_sId, slot);

			// everything bound by weapon id can mean only one of two groups that offer the same gun
			if (m_mSlotOfGun.Contains(gun))
				m_aRepeated.Insert(gun);
			else
				m_mSlotOfGun.Set(gun, slot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! For display only: a slot answered None keeps the caption of the body slot its guns would have taken.
	//! After every real claim, since no gun is in the kit for it.
	void AddBareGroups(notnull array<ref RK29_ResolvedGroup> groups, notnull RK29_KitSetup setup)
	{
		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsWeaponGroup() || !g.NoneAllowed() || m_mSlotOfGroup.Contains(g.m_sId))
				continue;

			string gun;
			ResourceName prefab = GunOf(g.FirstUnblockedEntry(), setup, gun);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = ClaimSlot(prefab);
			if (slot >= 0)
				m_mSlotOfGroup.Set(g.m_sId, slot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Slot 0 for a group no gun brings. False when its gun is not in the kit.
	bool SlotFor(notnull RK29_ResolvedGroup g, out int slot)
	{
		slot = 0;
		return g.m_sOwnerWeapon == "" || m_mSlotOfGun.Find(g.m_sOwnerWeapon, slot);
	}

	//------------------------------------------------------------------------------------------------
	protected static ResourceName GunOf(RK29_ResolvedEntry entry, notnull RK29_KitSetup setup,
		out string outGun)
	{
		if (!entry)
			return ResourceName.Empty;
		RK29_EntryWeapon weapon = RK29_EntryWeapon.Cast(entry.m_Def);
		if (!weapon)
			return ResourceName.Empty;

		outGun = weapon.m_sWeapon;
		return setup.WeaponPrefab(outGun);
	}

	//------------------------------------------------------------------------------------------------
	//! -1 when there is no slot left. A throwable is refused: grenades are item groups that the apply pass
	//! primes, so a weapon definition for one would be spawned twice.
	protected int ClaimSlot(ResourceName weapon)
	{
		string slotType = SlotTypeOf(weapon);
		if (slotType == "grenade" || slotType == "throwable")
		{
			RK29_Log.Once(string.Format("[RK29] config ERROR - weapon definition '%1' is a throwable;"
				+ " grenades are item groups, not weapon entries - it is not equipped",
				weapon), LogLevel.ERROR);
			return -1;
		}
		if (slotType != "secondary")
			slotType = "primary";

		int slot = RK29_GunFacts.FreeWeaponSlot(slotType, m_aTaken);
		if (slot >= 0)
			m_aTaken.Insert(slot);
		return slot;
	}

	//------------------------------------------------------------------------------------------------
	//! A prefab with no weapon component, or one that does not load, reads as primary.
	protected static string SlotTypeOf(ResourceName weapon)
	{
		string slotType = RK29_GunFacts.WeaponSlotTypeOf(weapon);
		if (slotType == "")
			return "primary";
		return slotType;
	}
}
