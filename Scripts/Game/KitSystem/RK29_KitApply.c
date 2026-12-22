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
//! One placement solve's working state - index-aligned columns of one table, so the per-item steps
//! take one argument rather than a dozen arrays that could be sorted apart.
class RK29_PlacementState
{
	ref array<BaseInventoryStorageComponent> m_aContainers = {};
	ref array<int> m_aSlotIds = {};
	ref array<string> m_aKeys = {};
	ref array<string> m_aKinds = {};
	ref array<ResourceName> m_aItems = {};
	ref array<ref array<string>> m_aPrefs = {};
	ref array<int> m_aRanks = {};
	ref array<bool> m_aCargoOnly = {};
	ref array<ref array<int>> m_aEligible = {};
	ref array<bool> m_aPlaced = {};
	ref array<int> m_aHome = {};
	ref array<IEntity> m_aSpawned = {};
	//! the order items actually went in, so "placed last" means that and not "declared last"
	ref array<int> m_aSeq = {};
	int m_iNextSeq;
	ref map<ResourceName, int> m_mStackHome = new map<ResourceName, int>();
	//! items that gave way to something more important, tried once more at the end
	ref array<int> m_aDisplaced = {};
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
	//! `loadedMags` (weapon slot index -> picks) is what each gun starts loaded with; null leaves
	//! every weapon on its prefab-authored magazine. A pick with an empty prefab is the order to
	//! empty that muzzle - without it the authored magazine stands in for a round the kit does not
	//! carry. `orders` binds each attachment decision to the weapon slot of its owner; an empty
	//! prefab there empties the seat the probe names, the only way a None removes anything, since
	//! seating is additive. Either may be null for a caller with no choice groups behind it.
	//!
	//! The placement itself is in Place; what stays here is only true of a real, server-owned,
	//! player-controlled body.
	static bool Apply_S(notnull IEntity character, notnull RK29_KitStruct kit, out array<ResourceName> droppedItems, map<int, ref array<ref RK29_LoadedPick>> loadedMags, array<ref RK29_AttachmentOrder> orders, int playerId)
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

		bool placed = Place(character, kit, droppedItems, loadedMags, orders, false, false, playerId);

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

		ApplyTraits_S(character, kit);
		RK29_FacePaint.Apply(character, kit.m_eFacePaint, false);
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
	//! preview again, and only ever the preview; see s_bLocal. False only on hard failure: a body
	//! with no inventory storage manager, not a soldier.
	static bool Place(notnull IEntity character, notnull RK29_KitStruct kit, out array<ResourceName> droppedItems, map<int, ref array<ref RK29_LoadedPick>> loadedMags, array<ref RK29_AttachmentOrder> orders, bool quiet = false, bool local = false, int playerId = 0)
	{
		if (!droppedItems)
			droppedItems = {};

		RK29_DressPass.s_bQuiet = quiet;
		RK29_DressPass.s_bLocal = local;

		SCR_InventoryStorageManagerComponent manager = SCR_InventoryStorageManagerComponent.Cast(
			character.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!manager)
		{
			RK29_DressPass.Note("[RK29] apply FAILED - no inventory storage manager on character", LogLevel.ERROR);
			return false;
		}

		EquipedLoadoutStorageComponent loadoutStorage = EquipedLoadoutStorageComponent.Cast(
			character.FindComponent(EquipedLoadoutStorageComponent));
		EquipedWeaponStorageComponent weaponStorage = EquipedWeaponStorageComponent.Cast(
			character.FindComponent(EquipedWeaponStorageComponent));

		// weapons are replaced wholesale: carrying one over carries its state - a part-used magazine,
		// or an empty chamber the engine gives no way to re-seat (ClearChamber exists, no setter)
		RK29_StripPass.StripWeapons(manager, weaponStorage);
		RK29_StripPass.StripGrenadeSlots(manager, character);

		// strip before clothing, then swap clothing slot-by-slot so the outfit-faction score never
		// hits zero (a full garment strip flips perceived faction to null = disguise popup)
		RK29_StripPass.StripStorages(manager, character);
		RK29_WornPass.ReplaceClothing(manager, loadoutStorage, kit);

		// freshly spawned garments arrive with prefab-authored slot spawns (canteens, gadget straps)
		RK29_StripPass.StripStorages(manager, character);
		RK29_StripPass.SweepRemaining(manager, character);
		RK29_WornPass.DressEquipment(manager, character, kit);
		RK29_WornPass.DressGarmentAttachments(manager, loadoutStorage, kit);

		// keyed by the slot an order names; nothing in this pass speaks of "the primary"
		map<int, IEntity> weaponEntities;
		RK29_WeaponPass.DressWeapons(manager, weaponStorage, character, kit, weaponEntities);

		// before the cargo pass: the loaded magazine is already deducted from DressItems' counts
		if (loadedMags && !loadedMags.IsEmpty())
			RK29_LoadedRoundPass.SeatLoadedMags(manager, weaponEntities, loadedMags, playerId);

		RK29_CargoPlanner.DressItems(manager, weaponStorage, character, kit, droppedItems);

		// attachments last - the weapons must be fully spawned
		RK29_AttachmentPass.ApplyAttachmentOrders(manager, weaponEntities, orders);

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
		editable.RK29_SetTraits_S(labels, RK29_KitManager.KitIndexOf(kit.m_sKitName));
	}
}
