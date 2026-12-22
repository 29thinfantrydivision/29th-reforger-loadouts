//------------------------------------------------------------------------------------------------
//! Which gun group takes which weapon slot on the body.
//------------------------------------------------------------------------------------------------
class RK29_WeaponClaims
{
	//------------------------------------------------------------------------------------------------
	//! Which body slot an optics group speaks for; false when it speaks for nothing. An ownerless
	//! group means slot 0, an owner that claimed no slot covers nothing, and the irons-only
	//! guarantee and the magnified tally must run on this one reading.
	static bool CoveredSlotOf(notnull RK29_ResolvedGroup g, notnull map<string, int> weaponIdSlots,
		out int slot)
	{
		slot = 0;
		if (g.m_sOwnerWeapon == "")
			return true;

		int ownerSlot;
		if (!weaponIdSlots.Find(g.m_sOwnerWeapon, ownerSlot))
			return false;

		slot = ownerSlot;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	static bool AnyWeaponClaimedSlot(notnull map<string, int> weaponSlots, int slot)
	{
		for (int i = 0, n = weaponSlots.Count(); i < n; i++)
		{
			if (weaponSlots.GetElement(i) == slot)
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Which body slot each weapon group claims, keyed by group id - the same walk ClaimWeaponSlots
	//! makes, for a caller that wants the answer without the kit. Deliberately not folded into it:
	//! that one also dresses the kit, keys by weapon id and logs, while this runs on every keystroke
	//! and must stay silent. outWeaponIdSlots optionally returns weapon id -> slot, first claim wins
	//! as Apply records it. A group is absent wherever Apply would have skipped it, unless
	//! includeBareAnswers says otherwise - see the second pass.
	static void BuildWeaponSlotMap(notnull array<ref RK29_ResolvedGroup> groups,
		array<ref RK29_ChoicePick> picks, notnull RK29_KitSetup setup,
		notnull map<string, int> outSlots, map<string, int> outWeaponIdSlots = null,
		bool includeBareAnswers = false)
	{
		array<int> claimed = {};

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsWeaponGroup())
				continue;

			RK29_ResolvedEntry chosen = RK29_GroupAnswer.ExclusiveAnswer(g, picks);
			if (!chosen)
				continue;

			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(chosen.m_Def);
			if (!weaponEntry)
				continue;

			ResourceName prefab = RK29_KitResolve.WeaponPrefabOfId(setup, weaponEntry.m_sWeapon);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = ClaimSlot(prefab, claimed);
			if (slot < 0)
				continue;

			outSlots.Set(g.m_sId, slot);

			if (outWeaponIdSlots && !outWeaponIdSlots.Contains(weaponEntry.m_sWeapon))
				outWeaponIdSlots.Set(weaponEntry.m_sWeapon, slot);
		}

		MapBareWeaponGroups(groups, setup, includeBareAnswers, claimed, outSlots);
	}

	//------------------------------------------------------------------------------------------------
	//! DISPLAY ONLY: the slot a group answering None still speaks for. A weapon group that allows
	//! None claims nothing when it is answered that way, which would cost the picker the caption
	//! naming the slot ("SIDEARM") and sort the row into the slotless sink at the bottom. The seat
	//! its own entries would have taken stands in.
	//!
	//! Runs after every real claim and never touches outWeaponIdSlots: no weapon is in the kit, so a
	//! bare group must not take the slot a gun actually fills, and nothing keyed by weapon id may
	//! learn of one that was never issued.
	protected static void MapBareWeaponGroups(notnull array<ref RK29_ResolvedGroup> groups,
		notnull RK29_KitSetup setup, bool includeBareAnswers, notnull array<int> claimed,
		notnull map<string, int> outSlots)
	{
		if (!includeBareAnswers)
			return;

		foreach (RK29_ResolvedGroup g : groups)
		{
			if (!g || !g.IsWeaponGroup() || !g.NoneAllowed())
				continue;
			if (outSlots.Contains(g.m_sId))
				continue;

			RK29_ResolvedEntry stand = g.FirstUnblockedEntry();
			if (!stand)
				continue;
			RK29_EntryWeapon weaponEntry = RK29_EntryWeapon.Cast(stand.m_Def);
			if (!weaponEntry)
				continue;

			ResourceName prefab = RK29_KitResolve.WeaponPrefabOfId(setup, weaponEntry.m_sWeapon);
			if (prefab == ResourceName.Empty)
				continue;

			int slot = ClaimSlot(prefab, claimed);
			if (slot < 0)
				continue;

			outSlots.Set(g.m_sId, slot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The body slot a weapon dresses, from its merged WeaponSlotType: "secondary" is the sidearm
	//! slot, "primary" takes the first unclaimed rifle slot (0 then 1) in offer order. Returns -1
	//! when there is nowhere to go.
	//!
	//! A throwable is not a weapon entry - grenades are issued through item groups and primed into
	//! the throwable slot by the apply pass. A throwable weapon definition claiming the grenade slot
	//! here got spawned a second time on top of the primed one; refused with a config error now.
	static int ClaimSlot(ResourceName weapon, notnull array<int> claimed)
	{
		string slotType = SlotTypeOf(weapon);
		if (slotType == "grenade" || slotType == "throwable")
		{
			// the message carries the weapon, so ComplainOnce's ledger keys per weapon
			RK29_KitResolve.ComplainOnce(string.Format("[RK29] config ERROR - weapon definition '%1' is a throwable;"
				+ " grenades are item groups, not weapon entries - it is not equipped",
				weapon), LogLevel.ERROR);
			return -1;
		}
		if (slotType != "secondary")
			slotType = "primary";

		int slot = RK29_KitCompose.FreeWeaponSlot(slotType, claimed);
		if (slot >= 0)
			claimed.Insert(slot);
		return slot;
	}

	//------------------------------------------------------------------------------------------------
	//! Merged WeaponSlotType off the weapon prefab (Weapon_Base authors "primary", handguns
	//! "secondary"); a prefab with no weapon component, or one that will not load, reads as primary.
	protected static string SlotTypeOf(ResourceName weapon)
	{
		string slotType = RK29_KitCompose.WeaponSlotTypeOf(weapon);
		if (slotType == "")
			return "primary";
		return slotType;
	}
}
