//------------------------------------------------------------------------------------------------
//! Strips a character and dresses it as a kit. An item that fails is skipped and the rest go on. Apply_S is
//! for a player's body on the server; Place is the placement alone, which the preview shares.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! Why a body's hands are busy. An enum because it travels as a notification parameter, which is an int.
enum RK29_EHandsBusy
{
	NONE,
	RELOADING,
	CHANGING_ITEM,
	USING_ITEM,
	GESTURE,
	//! vanilla's inventory gate; in practice CanPlayItemGesture() is false (ladder, swimming, vaulting)
	ITEM_ACTIONS_UNAVAILABLE,
	VEHICLE_DOOR,
}

//------------------------------------------------------------------------------------------------
//! What an attachment order finds on the gun. No seat means the weapon has nowhere for it.
class RK29_SeatDecision
{
	InventoryStorageSlot m_Seat;
	IEntity m_Occupant;
	//! what goes back on when a replacement does not fit
	ResourceName m_sOccupant;
}

//------------------------------------------------------------------------------------------------
class RK29_KitApply
{
	//------------------------------------------------------------------------------------------------
	static void ClearCaches()
	{
		RK29_StorageFit.s_mDimCache.Clear();
		RK29_StorageFit.s_mVolumeCache.Clear();
		RK29_StorageFit.s_mMountFit.Clear();
		RK29_StorageFit.s_mLiveWeight.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! False only when the body could not be dressed at all: not the server, or no inventory manager.
	static bool Apply_S(notnull IEntity character, notnull RK29_ResolvedKit resolved,
		out array<ResourceName> droppedItems, int playerId)
	{
		droppedItems = {};
		if (!Replication.IsServer())
			return false;

		// holds the perceived faction while the garments are off: with no outfit score it turns null, which
		// shows the disguise popup. The rebuild below takes this weight out again
		SCR_CharacterFactionAffiliationComponent anchorAffiliation = SCR_CharacterFactionAffiliationComponent.Cast(
			character.FindComponent(SCR_CharacterFactionAffiliationComponent));
		if (anchorAffiliation && anchorAffiliation.GetAffiliatedFaction())
			anchorAffiliation.AddFactionOutfitValue(anchorAffiliation.GetAffiliatedFaction(), 100000, false);

		// empty the hands first, so the strip never deletes the weapon the animation graph holds: vanilla
		// warns it "may fail and cause desync" (SCR_InventoryStorageManagerComponent.EquipWeapon).
		// Deliberate, because Contextual re-equips when it can. Not confirmed on a repro
		SCR_ChimeraCharacter handsChar = SCR_ChimeraCharacter.Cast(character);
		if (handsChar)
		{
			CharacterControllerComponent handsCtrl = handsChar.GetCharacterController();
			if (handsCtrl)
				handsCtrl.TryEquipRightHandItem(null, EEquipItemType.EEquipTypeUnarmedDeliberate, true);
		}

		bool placed = Place(character, resolved, droppedItems, false, false, playerId);

		// the strip can skip the per-item hooks that keep the outfit scores, so work them out again. After a
		// refused Place too, or the weight added above stays in
		SCR_CharacterFactionAffiliationComponent affiliation = SCR_CharacterFactionAffiliationComponent.Cast(
			character.FindComponent(SCR_CharacterFactionAffiliationComponent));
		if (affiliation)
			affiliation.RK29_RebuildOutfitFaction_S();

		if (!placed)
			return false;

		ApplyTraits_S(character, resolved.m_Kit);
		RK29_FacePaint.Apply(character, resolved.m_Kit.m_eFacePaint, false);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The placement alone, shared with the preview, so nothing here may need a server or a player. `quiet`
	//! and `local` are for the preview only. The hands must be empty: Apply_S sees to it, a preview needs a
	//! fresh body (RK29_MannequinDress.ApplyLoaded). False when it has no inventory manager.
	static bool Place(notnull IEntity character, notnull RK29_ResolvedKit resolved,
		out array<ResourceName> droppedItems, bool quiet = false, bool local = false, int playerId = 0)
	{
		RK29_DressPass pass = new RK29_DressPass(character, resolved.m_Kit);
		pass.m_bQuiet = quiet;
		pass.m_bLocal = local;
		pass.m_iPlayerId = playerId;
		droppedItems = pass.m_aDropped;
		if (!pass.m_Manager)
		{
			pass.Note("[RK29] apply FAILED - no inventory storage manager on character", LogLevel.ERROR);
			return false;
		}

		RK29_StripPass.UnlinkDropped(pass);

		// a gun carried over would keep its part-used magazine, or an empty chamber nothing can fill again
		// (ClearChamber exists, no setter does)
		RK29_StripPass.StripWeapons(pass);
		RK29_StripPass.StripGrenadeSlots(pass);

		RK29_StripPass.StripStorages(pass);
		RK29_WornPass.ReplaceClothing(pass);

		// fresh garments arrive with items of their own (canteens, gadget straps)
		RK29_StripPass.StripStorages(pass);
		RK29_StripPass.SweepRemaining(pass);
		RK29_WornPass.DressEquipment(pass);
		RK29_WornPass.DressGarmentAttachments(pass);

		RK29_WeaponPass.DressWeapons(pass);

		// the loaded round is already off the counts the cargo is packed from
		RK29_LoadedRoundPass.SeatLoadedMags(pass, resolved.m_mLoaded);

		RK29_CargoPlanner.DressItems(pass);

		// last: the weapons must be fully spawned
		RK29_AttachmentPass.ApplyAttachmentOrders(pass, resolved.m_aOrders);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's qualifications as character labels, which vanilla reads for its speed bonus. Written even
	//! when empty, so a re-kit does not keep the last kit's. A spawn from a kit's own deploy row calls this
	//! without the dress.
	static void ApplyTraits_S(notnull IEntity character, notnull RK29_KitStruct kit)
	{
		SCR_EditableCharacterComponent editable = SCR_EditableCharacterComponent.Cast(
			character.FindComponent(SCR_EditableCharacterComponent));
		if (!editable)
		{
			if (kit.m_aTraits && !kit.m_aTraits.IsEmpty())
				Print("[RK29] traits skipped - no SCR_EditableCharacterComponent on the character", LogLevel.WARNING);
			return;
		}

		array<EEditableEntityLabel> labels = {};
		if (kit.m_aTraits)
		{
			foreach (RK29_ETrait trait : kit.m_aTraits)
			{
				EEditableEntityLabel label = RK29_Traits.LabelOf(trait);
				if (label == EEditableEntityLabel.NONE || labels.Contains(label))
					continue;
				labels.Insert(label);
			}
		}

		int kitIndex = -1;
		RK29_KitManager mgr = RK29_KitManager.GetInstance();
		if (mgr)
		{
			RK29_Kit known = mgr.Kits().Find(kit.m_sKitName);
			if (known)
				kitIndex = known.m_iIndex;
		}
		editable.RK29_SetTraits_S(labels, kitIndex);
	}
}
