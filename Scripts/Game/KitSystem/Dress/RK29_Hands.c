//------------------------------------------------------------------------------------------------
//! Whether a body's hands are free, so a kit may land on it.
//------------------------------------------------------------------------------------------------
class RK29_Hands
{
	//------------------------------------------------------------------------------------------------
	//! The tests vanilla makes before it moves an item, without those about the destination. IsUsingItem and
	//! IsPlayingGesture are stricter than vanilla, whose own item move runs as the gesture's callback. The
	//! callers handle a held gadget and aiming.
	static bool IsBusy(notnull SCR_ChimeraCharacter character)
	{
		return BusyReason(character) != RK29_EHandsBusy.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! Reloading first: a reload can raise the item-change and gesture flags too, and players know it.
	static RK29_EHandsBusy BusyReason(notnull SCR_ChimeraCharacter character)
	{
		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (!ctrl)
			return RK29_EHandsBusy.NONE;

		// vanilla refuses a body that is not ALIVE all inventory, and re-kitting a downed one is deliberate.
		// Both tests are needed: after the preround heal GetLifeState says ALIVE while IsUnconscious stays
		// true through the wake-up animation
		if (ctrl.GetLifeState() != ECharacterLifeState.ALIVE || ctrl.IsUnconscious())
			return RK29_EHandsBusy.NONE;

		if (ctrl.IsReloading())
			return RK29_EHandsBusy.RELOADING;
		if (ctrl.IsChangingItem())
			return RK29_EHandsBusy.CHANGING_ITEM;
		if (ctrl.IsUsingItem())
			return RK29_EHandsBusy.USING_ITEM;
		if (ctrl.IsPlayingGesture())
			return RK29_EHandsBusy.GESTURE;

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(
			ctrl.GetInventoryStorageManager());
		if (manager && (!manager.IsAnimationReady() || manager.IsInventoryLocked()))
			return RK29_EHandsBusy.ITEM_ACTIONS_UNAVAILABLE;

		CompartmentAccessComponent cac = character.GetCompartmentAccessComponent();
		if (cac && (cac.IsGettingIn() || cac.IsGettingOut()))
			return RK29_EHandsBusy.VEHICLE_DOOR;

		return RK29_EHandsBusy.NONE;
	}
}
