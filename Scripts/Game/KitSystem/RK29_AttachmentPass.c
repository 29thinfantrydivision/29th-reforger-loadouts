//------------------------------------------------------------------------------------------------
//! Hangs the chosen attachments on the guns, and takes off what the kit ruled out.
//------------------------------------------------------------------------------------------------
class RK29_AttachmentPass
{
	//! How far both attachment walks descend into nested storages; slack, not a design.
	protected static const int ATTACHMENT_WALK_DEPTH = 3;

	// ====================================================================== attachments

	//------------------------------------------------------------------------------------------------
	//! Every attachment decision seated on the gun that owns it. `slotEntities` is DressWeapons'
	//! record of which weapon landed in which body slot; an order whose owner is not on the body is
	//! silently void - DressWeapons already said so.
	//!
	//! Clears before mounts, so a None on one tier cannot evict what another tier just seated.
	//! Order between mounts does not matter today: the prerequisites in play (Bayonet_M9 and
	//! RHS's Bayonet_OKC3S need AttachmentFlashHiderA2, RHS's Bayonet_6X9-1 needs
	//! AttachmentFlashHider6P20, refused outright by WeaponAttachmentsStorageComponent.CanStoreItem)
	//! are already satisfied by the gun's hard-authored Muzzle default. Two additions break that:
	//! a muzzle attachment evicting that hider (a semantic conflict no order saves); and RHS's
	//! Optic_Infratech1tws, which carries a live RIS1913-Short seat and would need
	//! mount-before-optic ordering.
	static void ApplyAttachmentOrders(notnull SCR_InventoryStorageManagerComponent manager,
		notnull map<int, IEntity> slotEntities, array<ref RK29_AttachmentOrder> orders)
	{
		if (!orders)
			return;

		for (int pass = 0; pass < 2; pass++)
		{
			foreach (RK29_AttachmentOrder order : orders)
			{
				if (!order)
					continue;
				bool clears = order.m_sPrefab == ResourceName.Empty;
				if (clears != (pass == 0))
					continue;

				IEntity owner;
				if (!slotEntities.Find(order.m_iOwnerSlot, owner) || !owner)
				{
					// an anomaly: orders are only emitted for slots the kit puts a weapon in
					RK29_DressPass.Note(string.Format(
						"[RK29] attachment order skipped - weapon slot %1 (%2) is empty",
						order.m_iOwnerSlot, order.m_sOwnerWeaponId), LogLevel.WARNING);
					continue;
				}

				ApplyAttachment(manager, owner, order.m_sPrefab, order.m_sProbe);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Attach or replace one attachment on a live weapon. An empty prefab is the order to take the
	//! sight off (None/irons). Which seat it lands in is SeatFor's answer - the same AttachmentType
	//! hierarchy walk that let the menu offer it, which a "first slot typed AttachmentOptics" test
	//! could never match for the SMAW. Delete-then-insert with the displaced attachment restored on
	//! failure. `probe` is the order's seat probe, any prefab the answering group offers, and is what
	//! an empty attachment has instead of a prefab - the only way a group removes anything at all.
	protected static bool ApplyAttachment(notnull SCR_InventoryStorageManagerComponent manager, notnull IEntity weapon, ResourceName attachment, ResourceName probe)
	{
		// Already there, anywhere on the gun: the weapon prefab may ship with the very thing this
		// order mounts, and nothing below notices - FindSeatFor prefers an empty seat to the
		// occupied one holding it, so the player carries two. Only the mount path asks; a clear
		// needs its seat walk to find what to evict.
		if (attachment != ResourceName.Empty && HasAttachment(weapon, attachment))
			return true;

		RK29_SeatDecision decision = DecideSeat(weapon, attachment, probe);
		if (decision.m_Occupant)
		{
			// off its seat before it dies, or the seat reads as occupied and the pick goes to irons
			RK29_DressPass.ForceDelete(manager, decision.m_Occupant, decision.m_Seat);
		}

		if (attachment == ResourceName.Empty)
			return true;

		if (!InsertAttachment(manager, weapon, attachment))
		{
			RK29_DressPass.Note(string.Format("[RK29] attachment did not fit weapon: %1", attachment),
				LogLevel.WARNING);
			// misconfiguration turns cosmetic: put the displaced attachment back instead of irons
			if (decision.m_sOccupant != ResourceName.Empty)
				InsertAttachment(manager, weapon, decision.m_sOccupant);
			return false;
		}
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The seat one attachment order speaks for and whoever is standing in it. Both the apply and
	//! the preview ask this, so neither can develop its own idea of which slot a choice group owns.
	static RK29_SeatDecision DecideSeat(notnull IEntity weapon, ResourceName attachment, ResourceName probe)
	{
		return DecideSeatAt(SeatFor(weapon, attachment, probe));
	}

	//------------------------------------------------------------------------------------------------
	//! The same for a caller that resolved the seat its own way - the preview, whose seat model has
	//! one extra last-resort rung (RK29_MannequinDress.SeatForProbe). Null seat = empty decision.
	static RK29_SeatDecision DecideSeatAt(InventoryStorageSlot seat)
	{
		RK29_SeatDecision decision = new RK29_SeatDecision();
		if (!seat)
			return decision;

		decision.m_Seat = seat;
		decision.m_Occupant = seat.GetAttachedEntity();
		decision.m_sOccupant = RK29_PrefabName.Of(decision.m_Occupant);
		return decision;
	}

	//------------------------------------------------------------------------------------------------
	//! The seat one attachment order speaks for, asked once so the apply and the preview cannot
	//! disagree about which slot a choice group owns. Four ways to name it, strongest first:
	//!  - a prefab was named and its seat is occupied: that occupant has to leave.
	//!  - a clear whose probe is on the gun: the seat holding it.
	//!  - the group sent a seat probe, one of its own prefabs: where the group's contents would go is
	//!    the point the group speaks for, and a probe on an empty seat evicts nothing. This rung is
	//!    the only removal path a non-optic group has (seating only inserts, so a bayonet set to
	//!    None came off nothing) and reaches seats a declared slot type cannot - RHS's AttachmentMBS.
	//!  - neither: the weapon's sight seat, all an unqualified None can mean (the KitManager's
	//!    irons-only order, the one with no group behind it). Limited to the AttachmentOptics
	//!    hierarchy by OpticsSeatByType, so glass seated outside it stays on the gun - that weapon
	//!    needs a group.
	static InventoryStorageSlot SeatFor(notnull IEntity weapon, ResourceName attachment, ResourceName probe)
	{
		if (attachment != ResourceName.Empty)
		{
			InventoryStorageSlot seat = FindSeatFor(weapon, attachment);
			if (seat && seat.GetAttachedEntity())
				return seat;
		}

		if (probe != ResourceName.Empty)
		{
			if (attachment == ResourceName.Empty)
			{
				InventoryStorageSlot holding = SeatHolding(weapon, probe);
				if (holding)
					return holding;
			}
			return FindSeatFor(weapon, probe);
		}

		return OpticsSeatByType(weapon);
	}

	//------------------------------------------------------------------------------------------------
	static InventoryStorageSlot FindSeatFor(notnull IEntity weapon, ResourceName attachment)
	{
		BaseInventoryStorageComponent ignored;
		return FindSeatFor(weapon, attachment, ignored);
	}

	//------------------------------------------------------------------------------------------------
	//! The slot on this weapon - or on anything already mounted to it - that accepts `attachment`, by
	//! the same hierarchy walk that let the menu offer it (RK29_KitCompose.MountFits). `outStorage`
	//! is the storage owning that slot, since seating is TrySpawnPrefabToStorage(prefab, storage,
	//! slot id) and a seat on a mounted rail belongs to the rail. An empty seat wins over an occupied
	//! one. Null means no declared mount type, an unreadable prefab, or no matching seat - callers
	//! answer all three by falling through to engine routing, never by dropping the attachment.
	//! It searches mounted sub-entities where the offer reads the prefab's merged tree: the apply
	//! may seat what the offer never promised, never refuse what it did.
	static InventoryStorageSlot FindSeatFor(notnull IEntity weapon, ResourceName attachment, out BaseInventoryStorageComponent outStorage)
	{
		outStorage = null;
		if (attachment == ResourceName.Empty)
			return null;

		array<string> attachTypes = RK29_KitCompose.AttachTypesOf(attachment);
		if (!attachTypes || attachTypes.IsEmpty())
			return null;

		array<BaseInventoryStorageComponent> storages = {};
		CollectAttachmentStorages(weapon, storages);

		InventoryStorageSlot taken;
		BaseInventoryStorageComponent takenStorage;

		foreach (BaseInventoryStorageComponent storage : storages)
		{
			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot || !SlotAccepts(slot, attachTypes))
					continue;

				if (!slot.GetAttachedEntity())
				{
					outStorage = storage;
					return slot;
				}

				if (!taken)
				{
					taken = slot;
					takenStorage = storage;
				}
			}
		}

		outStorage = takenStorage;
		return taken;
	}

	//------------------------------------------------------------------------------------------------
	//! Does this live slot take an attachment declaring any of these mount types? The slot's type is
	//! a typename off its AttachmentSlotComponent and the attachment's are class names off its
	//! prefab, so both are spelled out and meet in RK29_KitCompose.MountFits - the offer's own call.
	protected static bool SlotAccepts(notnull InventoryStorageSlot slot, notnull array<string> attachTypes)
	{
		AttachmentSlotComponent asc = AttachmentSlotComponent.Cast(slot.GetParentContainer());
		if (!asc)
			return false;
		BaseAttachmentType slotType = asc.GetAttachmentSlotType();
		if (!slotType)
			return false;

		string slotTypeName = slotType.Type().ToString();
		foreach (string attachType : attachTypes)
		{
			if (RK29_KitCompose.MountFits(attachType, slotTypeName))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Seat an attachment on the weapon or on anything mounted to it. FindSeatFor's seat is tried
	//! first by slot id; engine routing (slot id -1) stays behind it for attachments whose prefab
	//! declares no mount type - the offer cannot type-check those either, and refusing them here
	//! would only invent a new way to lose gear.
	protected static bool InsertAttachment(notnull SCR_InventoryStorageManagerComponent manager, notnull IEntity weapon, ResourceName prefab)
	{
		BaseInventoryStorageComponent seatStorage;
		InventoryStorageSlot seat = FindSeatFor(weapon, prefab, seatStorage);
		IEntity unused;
		if (seat && seatStorage && RK29_DressPass.SpawnInto(manager, prefab, seatStorage, seat.GetID(), unused))
			return true;

		array<BaseInventoryStorageComponent> storages = {};
		CollectAttachmentStorages(weapon, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			if (RK29_DressPass.SpawnInto(manager, prefab, storage, -1, unused))
				return true;
		}
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Every attachment storage reachable from the weapon, pre-order: its own first, then those
	//! carried by whatever is mounted to it. The single tree walk behind the seat search, the
	//! duplicate guard and the sight lookup. Typed on the engine class, not the SCR_ subclass: a
	//! modded weapon may use the base component.
	protected static void CollectAttachmentStorages(IEntity entity, notnull array<BaseInventoryStorageComponent> outStorages)
	{
		WalkAttachmentStorages(entity, outStorages, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static void WalkAttachmentStorages(IEntity entity, notnull array<BaseInventoryStorageComponent> outStorages, int depth)
	{
		if (!entity || depth > ATTACHMENT_WALK_DEPTH)
			return;

		WeaponAttachmentsStorageComponent attachStorage = WeaponAttachmentsStorageComponent.Cast(
			entity.FindComponent(WeaponAttachmentsStorageComponent));
		if (!attachStorage)
			return;

		outStorages.Insert(attachStorage);
		for (int i = 0, n = attachStorage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = attachStorage.GetSlot(i);
			if (slot)
				WalkAttachmentStorages(slot.GetAttachedEntity(), outStorages, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Is this exact prefab already mounted anywhere on the weapon - the duplicate guard, by prefab
	//! GUID. Wider than the seat search on purpose: that looks past an occupied seat to a free one,
	//! so a gun with two compatible seats gains a second copy. The preview asks it for that reason.
	static bool HasAttachment(IEntity entity, ResourceName prefab)
	{
		return SeatHolding(entity, prefab) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected static InventoryStorageSlot SeatHolding(IEntity entity, ResourceName prefab)
	{
		if (!entity || prefab == ResourceName.Empty)
			return null;

		array<BaseInventoryStorageComponent> storages = {};
		CollectAttachmentStorages(entity, storages);
		foreach (BaseInventoryStorageComponent storage : storages)
		{
			for (int i = 0, n = storage.GetSlotsCount(); i < n; i++)
			{
				InventoryStorageSlot slot = storage.GetSlot(i);
				if (!slot || !slot.GetAttachedEntity())
					continue;
				if (RK29_KitCompose.SamePrefab(RK29_PrefabName.Of(slot.GetAttachedEntity()), prefab))
					return slot;
			}
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The bare-seat fallback: the first slot typed AttachmentOptics, descending nested storages
	//! because a scope can sit on a mount. A guess, reached only when nothing better was said - no
	//! prefab, no probe; a group's None arrives with a probe and takes SeatFor's probe rung instead.
	static InventoryStorageSlot OpticsSeatByType(IEntity weapon)
	{
		return WalkOpticsSeat(weapon, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected static InventoryStorageSlot WalkOpticsSeat(IEntity entity, int depth)
	{
		if (!entity || depth > ATTACHMENT_WALK_DEPTH)
			return null;

		WeaponAttachmentsStorageComponent attachStorage = WeaponAttachmentsStorageComponent.Cast(
			entity.FindComponent(WeaponAttachmentsStorageComponent));
		if (!attachStorage)
			return null;

		for (int i = 0, n = attachStorage.GetSlotsCount(); i < n; i++)
		{
			InventoryStorageSlot slot = attachStorage.GetSlot(i);
			if (!slot)
				continue;

			if (IsOpticsSlot(slot))
				return slot;

			InventoryStorageSlot deeper = WalkOpticsSeat(slot.GetAttachedEntity(), depth + 1);
			if (deeper)
				return deeper;
		}
		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The sight seat by type alone: an AttachmentSlotComponent declaring an AttachmentOptics type.
	//! The bare-seat fallback's predicate and nothing else - what an attachment fits is MountFits'.
	protected static bool IsOpticsSlot(InventoryStorageSlot slot)
	{
		if (!slot)
			return false;

		AttachmentSlotComponent asc = AttachmentSlotComponent.Cast(slot.GetParentContainer());
		if (!asc || !asc.GetAttachmentSlotType())
			return false;

		return asc.GetAttachmentSlotType().Type().IsInherited(AttachmentOptics);
	}
}
