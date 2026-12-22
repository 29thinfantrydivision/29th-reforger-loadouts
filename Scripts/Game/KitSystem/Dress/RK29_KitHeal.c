//------------------------------------------------------------------------------------------------
//! Full heal when a kit lands on a living body. Only for kits given before the round: a re-kit mid-round must
//! not heal. There is no check here, the caller asks the phase.
//------------------------------------------------------------------------------------------------
class RK29_KitHeal
{
	//------------------------------------------------------------------------------------------------
	static void Heal_S(notnull IEntity character)
	{
		if (!Replication.IsServer())
			return;

		ChimeraCharacter chimera = ChimeraCharacter.Cast(character);
		if (!chimera)
			return;

		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(
			chimera.GetDamageManager());
		if (!damage || damage.GetState() == EDamageState.DESTROYED)
			return;

		// a tourniquet is an item, so no heal removes it, and its limb counts as 70% damaged
		RemoveTourniquets(character, damage);

		// not a walk over the hitzones: medical mods hook FullHeal (ACE Medical resets cardiac output)
		damage.FullHeal(false);

		// FullHeal skips a hitzone that still reads UNDAMAGED, at 75% Health or 70% on a limb; fill those up
		array<HitZone> hitZones = {};
		damage.GetAllHitZonesInHierarchy(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			if (hitZone && hitZone.GetHealthScaled() < 1)
				hitZone.SetHealthScaled(1);
		}

		// wake up here rather than trust a hitzone change to do it
		damage.UpdateConsciousness();
	}

	//------------------------------------------------------------------------------------------------
	//! A tourniquet is an item in a slot and a flag on the damage manager, and everything reads the flag. The
	//! flags are swept last, for one with no item behind it.
	protected static void RemoveTourniquets(notnull IEntity character,
		notnull SCR_CharacterDamageManagerComponent damage)
	{
		SCR_TourniquetStorageComponent storage = SCR_TourniquetStorageComponent.Cast(
			character.FindComponent(SCR_TourniquetStorageComponent));
		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(
			character.FindComponent(SCR_InventoryStorageManagerComponent));

		if (storage)
		{
			// these slots are fixed per hitzone and do not reshuffle, so deleting while walking them is safe
			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot)
					continue;
				IEntity tourniquet = slot.GetAttachedEntity();
				if (!tourniquet)
					continue;
				if (manager && manager.TryDeleteItem(tourniquet))
					continue;

				slot.DetachEntity();
				SCR_EntityHelper.DeleteEntityAndChildren(tourniquet);
			}
		}

		array<ECharacterHitZoneGroup> limbs = {};
		SCR_CharacterDamageManagerComponent.GetAllLimbs(limbs);
		foreach (ECharacterHitZoneGroup limb : limbs)
		{
			if (damage.GetGroupTourniquetted(limb))
				damage.SetTourniquettedGroup(limb, false);
		}
	}
}
