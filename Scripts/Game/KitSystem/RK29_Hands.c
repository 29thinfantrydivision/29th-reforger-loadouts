//------------------------------------------------------------------------------------------------
//! Whether a body's hands are free, so a kit may land on it.
//------------------------------------------------------------------------------------------------
class RK29_Hands
{
	//------------------------------------------------------------------------------------------------
	//! Is an item action in flight on this body. Vanilla's "is the character free" gates on moving an
	//! item, minus everything about the destination storage: CanMoveItem's IsAnimationReady and
	//! IsInventoryLocked, the weapon pickup's IsReloading, drop/unequip's IsChangingItem, and the
	//! inventory refusing to open while getting in or out of a seat. IsPlayingGesture and IsUsingItem
	//! are ours and stricter - vanilla counts a playing item gesture as ready because its inventory
	//! op is that gesture's callback; ours is not. The held gadget and ADS are left to the callers: the
	//! client clears both before asking, the server waits on them on top of this.
	static bool IsBusy(notnull SCR_ChimeraCharacter character)
	{
		return BusyReason(character) != RK29_EHandsBusy.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! HandsBusy with its reason, for the player's notification. Reloading is asked first: a reload
	//! can raise the item-change and gesture flags too, and it is the one players know.
	static RK29_EHandsBusy BusyReason(notnull SCR_ChimeraCharacter character)
	{
		CharacterControllerComponent ctrl = character.GetCharacterController();
		if (!ctrl)
			return RK29_EHandsBusy.NONE;

		// vanilla refuses a body that is not ALIVE all inventory, so its gates say nothing there, and
		// a downed or dead re-kit is deliberate. IsUnconscious as well as the life state: the
		// preround heal stands the body up the frame before this, and through the wake-up animation
		// GetLifeState already answers ALIVE while IsUnconscious stays true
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
