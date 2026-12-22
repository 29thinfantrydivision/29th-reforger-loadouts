//------------------------------------------------------------------------------------------------
//! In-place strip and re-dress of a character. Fails soft per item.
//! Apply_S is the server's - a living player's soldier, with perceived faction and role traits -
//! and refuses to run elsewhere. Place is the placement alone and runs anywhere: the F4
//! preview mannequin dresses through it so its weight can be read off the body.
//------------------------------------------------------------------------------------------------

//------------------------------------------------------------------------------------------------
//! Why RK29_Hands.IsBusy holds. An enum rather than text because it travels as a
//! notification param, which is an int; RK29_NotificationHandsBusy turns it back into words.
enum RK29_EHandsBusy
{
	NONE,
	RELOADING,
	CHANGING_ITEM,
	USING_ITEM,
	GESTURE,
	//! vanilla's inventory gate: in practice CanPlayItemGesture() is false (the engine decides
	//! when - ladder, swim, vault...). IsInventoryLocked() only spans one synchronous call
	ITEM_ACTIONS_UNAVAILABLE,
	VEHICLE_DOOR,
}

//------------------------------------------------------------------------------------------------
//! What one attachment order is arriving into - built only by RK29_AttachmentPass.DecideSeat. No seat
//! means the weapon has nowhere for this attachment, and every field below is then null or empty.
//! Says nothing about "already satisfied": both passes ask RK29_AttachmentPass.HasAttachment first.
class RK29_SeatDecision
{
	InventoryStorageSlot m_Seat;
	//! null for an empty seat
	IEntity m_Occupant;
	//! what goes back on when a replacement turns out not to fit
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
	//! Re-dress character as kit, then run the attachment orders. False only on hard failure.
	//!
	//! The placement itself is in Place; what stays here is only true of a real, server-owned,
	//! player-controlled body.
	static bool Apply_S(notnull IEntity character, notnull RK29_ResolvedKit resolved,
		out array<ResourceName> droppedItems, int playerId)
	{
		droppedItems = {};
		if (!Replication.IsServer())
			return false;

		// anchor the outfit-faction tally so the perceived faction cannot flip to unknown mid-apply
		// (garment swaps fire per-item recalcs). The rebuild below erases the anchor.
		SCR_CharacterFactionAffiliationComponent anchorAffiliation = SCR_CharacterFactionAffiliationComponent.Cast(
			character.FindComponent(SCR_CharacterFactionAffiliationComponent));
		if (anchorAffiliation && anchorAffiliation.GetAffiliatedFaction())
			anchorAffiliation.AddFactionOutfitValue(anchorAffiliation.GetAffiliatedFaction(), 100000, false);

		// Unconfirmed fix: adopted on vanilla's stated rule, never seen fail or succeed on a repro.
		// Hands empty first, without animation, so the strip never deletes the weapon the animation
		// graph is holding. Vanilla refuses plain storage ops against the weapon in hands ("it may
		// fail and cause desync" - SCR_InventoryStorageManagerComponent.EquipWeapon). Deliberate,
		// not Contextual: Contextual re-equips "when possible", chasing an about-to-die entity.
		SCR_ChimeraCharacter handsChar = SCR_ChimeraCharacter.Cast(character);
		if (handsChar)
		{
			CharacterControllerComponent handsCtrl = handsChar.GetCharacterController();
			if (handsCtrl)
				handsCtrl.TryEquipRightHandItem(null, EEquipItemType.EEquipTypeUnarmedDeliberate, true);
		}

		bool placed = Place(character, resolved, droppedItems, false, false, playerId);

		// full rebuild of the perceived-faction outfit scores - the strip can skip per-item remove
		// hooks and the score map is incremental. Through the mod's helper, never
		// InitPlayerOutfitFaction_S: vanilla runs that once per life and every extra call stacks
		// another world-scoped subscription. Runs on a refused Place too: the anchor above is
		// already in the tally and only this rebuild takes it out again.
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
	//! Every item of the kit onto a body and nothing else: strip, clothe, equip, arm, seat the chosen
	//! rounds, place the cargo, mount the attachments. Nothing here is player-, server- or
	//! replication-specific, which is what lets the preview mannequin share it.
	//!
	//! The passes, in this order and no other:
	//!   StripWeapons          - guns go wholesale; one carried over carries its state with it
	//!   StripGrenadeSlots     - the throwable slot, so PrimeGrenadeSlot can refill it
	//!   StripStorages         - before the clothing swap, or the outfit-faction score hits zero
	//!   ReplaceClothing       - slot by slot, for that same reason
	//!   StripStorages (again) - fresh garments arrive with prefab-authored slot spawns of their own
	//!   SweepRemaining        - whatever the storage strips could not reach
	//!   DressEquipment        - the kit's worn equipment
	//!   DressGarmentAttachments - what rides in a slot of a garment (night vision on the helmet)
	//!   DressWeapons          - guns into the weapon slots the orders name
	//!   SeatLoadedMags        - what each gun starts loaded with, already deducted from the cargo
	//!   DressItems            - the cargo solve; see the placement region below
	//!   ApplyAttachmentOrders - last, because the weapons must be fully spawned
	//!
	//! What stayed behind in Apply_S is exactly what a preview body must not run: Replication
	//! .IsServer() (the mannequin is a client), the perceived-faction anchor and rebuild,
	//! ApplyTraits_S, and emptying the hands through the character
	//! controller - safe to omit only because the caller hands over a body nothing was ever selected
	//! on. See RK29_MannequinDress.ApplyLoaded.
	//!
	//! `quiet` silences this pass's narration, for the preview alone - it re-runs on every pick
	//! change. `local` places past the inventory manager, for a body that has no replication - the
	//! preview again, and only ever the preview; see RK29_DressPass.m_bLocal. False only on hard failure: a body
	//! with no inventory storage manager, not a soldier.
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

		// weapons are replaced wholesale: carrying one over carries its state - a part-used magazine,
		// or an empty chamber the engine gives no way to re-seat (ClearChamber exists, no setter)
		RK29_StripPass.StripWeapons(pass);
		RK29_StripPass.StripGrenadeSlots(pass);

		// strip before clothing, then swap clothing slot-by-slot so the outfit-faction score never
		// hits zero (a full garment strip flips perceived faction to null = disguise popup)
		RK29_StripPass.StripStorages(pass);
		RK29_WornPass.ReplaceClothing(pass);

		// freshly spawned garments arrive with prefab-authored slot spawns (canteens, gadget straps)
		RK29_StripPass.StripStorages(pass);
		RK29_StripPass.SweepRemaining(pass);
		RK29_WornPass.DressEquipment(pass);
		RK29_WornPass.DressGarmentAttachments(pass);

		RK29_WeaponPass.DressWeapons(pass);

		// before the cargo pass: the loaded magazine is already deducted from DressItems' counts
		RK29_LoadedRoundPass.SeatLoadedMags(pass, resolved.m_mLoaded);

		RK29_CargoPlanner.DressItems(pass);

		// attachments last - the weapons must be fully spawned
		RK29_AttachmentPass.ApplyAttachmentOrders(pass, resolved.m_aOrders);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The kit's role qualifications as instance labels (vanilla reads these for the
	//! qualified-personnel speed bonus). Written on every apply, empty list included, so a re-kit
	//! never leaves the previous kit's traits behind, and the write marks the body kit-owned
	//! (RK29_CharacterLabels.c), which stops the prefab's own labels counting. Public because the
	//! spawn path calls it alone, without the re-dress, for stock spawns.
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

		// RK29_SetTraits_S, not the vanilla setter: it marks the body kit-owned, without which a
		// body could only ever gain traits. The kit index travels in the same bump as the labels.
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
